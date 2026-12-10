///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): what the applications of the ZONAL_ARCH Vehicle Computer share.
///
///   ZoneInstance  one required port of a zone service: the latest Status the zone published and
///                 whether the instance is available (vc.subscription); while it is unavailable the
///                 last Status received stands in for it
///   Command       a command to an available instance, logged with the zone's answer (vc.log)
///   Output        a value the application commands, sent only when its decision changes
///   AppLog        the log context APP of the application's decisions (vc.log)
///
/// Every application is a CMake project of its own with its own include directory, so each one
/// carries the same copy of this file.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef ZONAL_APP_ZONAL_APP_H
#define ZONAL_APP_ZONAL_APP_H

#include "ara/core/future.h"
#include "ara/log/logger.h"
#include "zonal/bcm/impl_type_commandresulttype.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>

namespace zonal {
namespace app {

using Clock = std::chrono::steady_clock;

/// The decision cycle of every application.
constexpr std::chrono::milliseconds kCycle{100};
/// A zone publishes every status at least every 200 ms (svc.status): an instance whose last status is
/// older than this is unavailable.
constexpr std::chrono::milliseconds kUnavailableAfter{1000};
/// How long a command waits for the zone's answer.
constexpr std::chrono::milliseconds kAnswerTimeout{500};
/// How long a zone may report another value than the one commanded before the command is sent again.
constexpr std::chrono::milliseconds kResend{2000};

/// The context of the application's own lines: its decisions, its commands with their answers and the
/// availability of its zone instances.
inline ara::log::Logger& AppLog(const char* description)
{
    return ara::log::CreateLogger("APP", description, ara::log::LogLevel::kInfo);
}

/// The generated application and port code logs into the context DFLT at info, a line per port and
/// poll ("GetNewSamples"), dozens a second. Its warnings and errors stay; its info lines are turned off.
inline void QuietGeneratedCode()
{
    ara::log::CreateLogger("DFLT", "SWC", ara::log::LogLevel::kInfo).SetThreshold(ara::log::LogLevel::kWarn);
}

inline const char* Text(bcm::CommandResultType value)
{
    switch (value)
    {
    case bcm::CommandResultType::ACCEPTED:
        return "ACCEPTED";
    case bcm::CommandResultType::REJECTED:
        return "REJECTED";
    case bcm::CommandResultType::NOT_SUPPORTED:
        return "NOT_SUPPORTED";
    case bcm::CommandResultType::OUT_OF_RANGE:
        return "OUT_OF_RANGE";
    }
    return "?";
}

inline const char* Bool(bool value)
{
    return value ? "true" : "false";
}

inline const char* OnOff(bool value)
{
    return value ? "on" : "off";
}

/// One required port of a zone service: the latest Status the zone published and its availability.
template <typename Port, typename Status>
class ZoneInstance
{
public:
    /// @param name the service and the zone, as the log names the instance ("CabinDoor WestZone")
    ZoneInstance(Port& port, std::string name) : m_port(port), m_name(std::move(name)) {}

    /// Keeps every Status the port receives (called by the thread that polls the port).
    void Attach()
    {
        m_port.RegistEventHandlerStatus([this](const Status& status) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_status = status;
            m_received = true;
            m_last = Clock::now();
        });
    }

    /// Takes the Status samples the port received since the last cycle.
    void Poll()
    {
        m_port.ReceiveEventStatusTriggered();
    }

    /// Judges the availability at the start of a cycle and logs a change (vc.subscription).
    void Track(ara::log::Logger& log, Clock::time_point now)
    {
        bool fresh = false;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            fresh = m_received && ((now - m_last) < kUnavailableAfter);
        }
        if (fresh != m_available)
        {
            m_available = fresh;
            log.LogInfo() << (m_name + (fresh ? " available" : " unavailable: no status for 1 s")).c_str();
        }
    }

    bool Available() const
    {
        return m_available;
    }

    /// Whether the zone has published a Status since the application started. A decision waits for the
    /// first Status of each instance it needs and then uses the latest one, the last received while
    /// the instance is unavailable (vc.subscription).
    bool Received() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_received;
    }

    /// The latest Status the zone published (a default one before the first).
    Status Latest() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_status;
    }

    Port& Target()
    {
        return m_port;
    }

    const std::string& Name() const
    {
        return m_name;
    }

private:
    Port& m_port;
    std::string m_name;
    mutable std::mutex m_mutex;
    Status m_status{};
    bool m_received{false};
    Clock::time_point m_last{};
    bool m_available{false};
};

/// Sends a command to an available instance and logs it with the zone's answer (vc.log). `call` gets
/// the port and returns the request's future; the answer is awaited for kAnswerTimeout at most.
/// @return whether the zone accepted the command
template <typename Instance, typename Call>
bool Command(ara::log::Logger& log, Instance& instance, const std::string& what, Call&& call)
{
    const std::string line = instance.Name() + " " + what;
    if (!instance.Available())
    {
        log.LogWarn() << (line + ": not sent, the instance is unavailable").c_str();
        return false;
    }
    auto future = call(instance.Target());
    if (future.wait_for(kAnswerTimeout) != ara::core::future_status::ready)
    {
        log.LogWarn() << (line + ": no answer within " + std::to_string(kAnswerTimeout.count()) + " ms").c_str();
        return false;
    }
    auto result = future.GetResult();
    if (!result.HasValue())
    {
        const ara::core::StringView message = result.Error().Message();
        log.LogWarn() << (line + ": " + std::string(message.data(), message.size())).c_str();
        return false;
    }
    const bcm::CommandResultType answer = result.Value().Result;
    log.LogInfo() << (line + ": " + Text(answer)).c_str();
    return answer == bcm::CommandResultType::ACCEPTED;
}

/// A value the application commands to one instance (a lamp, a wiper mode, a heater). It is sent when
/// the decided value differs from the one last commanded, so nothing is sent while the decision holds.
/// Before its first command it takes the value the zone reports, so a value already in place is not
/// sent. A zone that keeps reporting another value for kResend (a command it did not take) gets the
/// decided value once more.
template <typename T>
class Output
{
public:
    /// @param send sends a value to the zone (a Command)
    template <typename Send>
    void Drive(bool available, T reported, T decided, Clock::time_point now, Send&& send)
    {
        if (!available)
        {
            m_known = false;
            return;
        }
        if (!m_known)
        {
            m_known = true;
            m_commanded = reported;
            m_since = now;
        }
        if (decided != m_commanded)
        {
            send(decided);
            m_commanded = decided;
            m_since = now;
        }
        else if ((reported != m_commanded) && ((now - m_since) > kResend))
        {
            // the zone did not take the last command: the next cycle sends the decided value again
            m_commanded = reported;
            m_since = now;
        }
    }

private:
    bool m_known{false};
    T m_commanded{};
    Clock::time_point m_since{};
};

} // namespace app
} // namespace zonal

#endif // ZONAL_APP_ZONAL_APP_H
