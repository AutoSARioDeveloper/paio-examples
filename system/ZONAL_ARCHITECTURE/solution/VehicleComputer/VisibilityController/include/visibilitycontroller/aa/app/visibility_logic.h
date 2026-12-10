///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the decisions of VisibilityController (vc.visibility).
///
///   fn.wiping     the front wipers follow the wiper stalk of the front windshield (East zone); in
///                 RAIN_SENSOR they wipe at the frequency the rain intensity selects and stop in their
///                 park position (STOP_HOLD) while it is dry; the rear wiper (South zone) wipes while
///                 the front wipers wipe at 40 cycles/min or more
///   fn.mirrorHeat the heaters of both exterior mirrors are on while it rains
///
/// Every 100 ms the states are decided again; a command goes out only when a decided state changes.
/// A state is decided from the zone instances it needs, the last status received standing in for an
/// instance that has become unavailable.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef VISIBILITYCONTROLLER_AA_APP_VISIBILITY_LOGIC_H
#define VISIBILITYCONTROLLER_AA_APP_VISIBILITY_LOGIC_H

#include "visibilitycontroller/aa/app/zonal_app.h"
#include "visibilitycontroller/aa/port/bodymirroreastzone.h"
#include "visibilitycontroller/aa/port/bodymirrorwestzone.h"
#include "visibilitycontroller/aa/port/bodywindshieldeastzone.h"
#include "visibilitycontroller/aa/port/bodywindshieldsouthzone.h"
#include "visibilitycontroller/aa/port/rainlightsensoreastzone.h"

#include <cstdint>
#include <string>

namespace visibilitycontroller {
namespace aa {
namespace app {

namespace bcm = ::zonal::bcm;
using ::zonal::app::Bool;
using ::zonal::app::Clock;
using ::zonal::app::Command;
using ::zonal::app::OnOff;
using ::zonal::app::Output;
using ::zonal::app::ZoneInstance;

/// fn.wiping, RAIN_SENSOR: from this rain intensity (%) the front wipers wipe at this frequency
/// (cycles/min), the first band that holds.
struct RainBand
{
    unsigned fromPercent;
    std::uint8_t frequency;
};
constexpr RainBand kRainBands[] = {{60, 60}, {30, 40}, {1, 20}};
/// fn.wiping: the frequencies of the manual wiper stalk positions (cycles/min).
constexpr std::uint8_t kIntervalFrequency{10};
constexpr std::uint8_t kSlowFrequency{30};
constexpr std::uint8_t kMediumFrequency{45};
constexpr std::uint8_t kFastFrequency{60};
/// fn.wiping: the rear wiper wipes at kRearFrequency while the front wipers wipe at kRearFromFrequency
/// or more.
constexpr std::uint8_t kRearFromFrequency{40};
constexpr std::uint8_t kRearFrequency{20};

/// The ports of VisibilityController.
struct VisibilityPorts
{
    port::BodyMirrorWestZone& mirrorWest;
    port::BodyMirrorEastZone& mirrorEast;
    port::BodyWindshieldEastZone& front;
    port::BodyWindshieldSouthZone& rear;
    port::RainLightSensorEastZone& sensor;
};

inline const char* Text(bcm::WipingModeType value)
{
    switch (value)
    {
    case bcm::WipingModeType::OFF:
        return "OFF";
    case bcm::WipingModeType::SLOW:
        return "SLOW";
    case bcm::WipingModeType::MEDIUM:
        return "MEDIUM";
    case bcm::WipingModeType::FAST:
        return "FAST";
    case bcm::WipingModeType::INTERVAL:
        return "INTERVAL";
    case bcm::WipingModeType::RAIN_SENSOR:
        return "RAIN_SENSOR";
    }
    return "?";
}

inline const char* Text(bcm::WiperSystemModeType value)
{
    switch (value)
    {
    case bcm::WiperSystemModeType::STOP_HOLD:
        return "STOP_HOLD";
    case bcm::WiperSystemModeType::WIPE:
        return "WIPE";
    case bcm::WiperSystemModeType::PLANT_MODE:
        return "PLANT_MODE";
    case bcm::WiperSystemModeType::EMERGENCY_STOP:
        return "EMERGENCY_STOP";
    }
    return "?";
}

/// A wiper system state: its mode and its frequency (0 while it does not wipe).
struct Wiping
{
    bcm::WiperSystemModeType mode{bcm::WiperSystemModeType::STOP_HOLD};
    std::uint8_t frequency{0};

    bool operator==(const Wiping& other) const
    {
        return (mode == other.mode) && (frequency == other.frequency);
    }
    bool operator!=(const Wiping& other) const
    {
        return !(*this == other);
    }
    std::string ToString() const
    {
        return (mode == bcm::WiperSystemModeType::WIPE) ? ("WIPE " + std::to_string(frequency) + " cycles/min")
                                                         : std::string(Text(mode));
    }
};

inline Wiping Wipe(std::uint8_t frequency)
{
    return Wiping{bcm::WiperSystemModeType::WIPE, frequency};
}

class VisibilityLogic
{
public:
    explicit VisibilityLogic(const VisibilityPorts& p)
        : m_log(::zonal::app::AppLog("VisibilityController decisions"))
        , m_mirrorWest(p.mirrorWest, "BodyMirror WestZone")
        , m_mirrorEast(p.mirrorEast, "BodyMirror EastZone")
        , m_front(p.front, "BodyWindshield EastZone")
        , m_rear(p.rear, "BodyWindshield SouthZone")
        , m_sensor(p.sensor, "RainLightSensor EastZone")
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        m_mirrorWest.Attach();
        m_mirrorEast.Attach();
        m_front.Attach();
        m_rear.Attach();
        m_sensor.Attach();
        m_log.LogInfo() << "VisibilityController: 5 zone instances, a decision every 100 ms";
    }

    /// One decision cycle. A decision waits for the first Status of each zone instance it needs and then
    /// uses the latest one, the last received while an instance is unavailable: the manual wiper stalk
    /// positions need no rain sensor, and the mirror heaters need no wiper stalk. A command goes only to
    /// an available instance.
    void Step(Clock::time_point now)
    {
        Observe(now);
        const bcm::WindshieldStatus front = m_front.Latest();
        const bcm::WipingModeType stalk = front.Wiping.Mode;
        const bool sensorSeen = m_sensor.Received();
        const unsigned rain = m_sensor.Latest().Raindetection.Intensity;
        // the front wiping needs the wiper stalk, and in RAIN_SENSOR the rain sensor too
        const bool wipingSeen = m_front.Received() && ((stalk != bcm::WipingModeType::RAIN_SENSOR) || sensorSeen);

        // fn.wiping
        const Wiping frontWiping = Front(stalk, rain);
        const Wiping rearWiping =
            ((frontWiping.mode == bcm::WiperSystemModeType::WIPE) && (frontWiping.frequency >= kRearFromFrequency))
                ? Wipe(kRearFrequency)
                : Wiping{};
        // fn.mirrorHeat
        const bool heat = rain > 0U;

        std::string rainText = "rain " + std::to_string(rain) + " %";
        if (!m_sensor.Available())
        {
            rainText += " (last received)";
        }
        if (wipingSeen)
        {
            std::string why = std::string("wiper stalk ") + Text(stalk);
            if (!m_front.Available())
            {
                why += " (last received)";
            }
            if (sensorSeen)
            {
                why += ", " + rainText;
            }
            if (frontWiping != m_frontDecided)
            {
                m_frontDecided = frontWiping;
                m_log.LogInfo() << ("front wipers " + frontWiping.ToString() + ": " + why).c_str();
            }
            if (rearWiping != m_rearDecided)
            {
                m_rearDecided = rearWiping;
                m_log.LogInfo()
                    << ("rear wiper " + rearWiping.ToString() + ": the front wipers " + frontWiping.ToString()).c_str();
            }
            Drive(m_front, m_frontFrequency, m_frontMode, frontWiping, now);
            Drive(m_rear, m_rearFrequency, m_rearMode, rearWiping, now);
        }
        if (sensorSeen)
        {
            if (heat != m_heatDecided)
            {
                m_heatDecided = heat;
                m_log.LogInfo() << (std::string("mirror heaters ") + OnOff(heat) + ": " + rainText).c_str();
            }
            Heat(m_mirrorWest, m_heatWest, heat, now);
            Heat(m_mirrorEast, m_heatEast, heat, now);
        }
    }

private:
    void Observe(Clock::time_point now)
    {
        m_mirrorWest.Poll();
        m_mirrorEast.Poll();
        m_front.Poll();
        m_rear.Poll();
        m_sensor.Poll();
        m_mirrorWest.Track(m_log, now);
        m_mirrorEast.Track(m_log, now);
        m_front.Track(m_log, now);
        m_rear.Track(m_log, now);
        m_sensor.Track(m_log, now);
    }

    /// fn.wiping: the front wiping the stalk and the rain select.
    static Wiping Front(bcm::WipingModeType stalk, unsigned rain)
    {
        switch (stalk)
        {
        case bcm::WipingModeType::RAIN_SENSOR:
            for (const RainBand& band : kRainBands)
            {
                if (rain >= band.fromPercent)
                {
                    return Wipe(band.frequency);
                }
            }
            return Wiping{};
        case bcm::WipingModeType::INTERVAL:
            return Wipe(kIntervalFrequency);
        case bcm::WipingModeType::SLOW:
            return Wipe(kSlowFrequency);
        case bcm::WipingModeType::MEDIUM:
            return Wipe(kMediumFrequency);
        case bcm::WipingModeType::FAST:
            return Wipe(kFastFrequency);
        case bcm::WipingModeType::OFF:
            return Wiping{};
        }
        return Wiping{};
    }

    /// The frequency goes first, so the wipers never start at the frequency they had before.
    template <typename Windshield>
    void Drive(Windshield& windshield, Output<std::uint8_t>& frequency, Output<bcm::WiperSystemModeType>& mode,
               const Wiping& decided, Clock::time_point now)
    {
        const bool available = windshield.Available();
        const bcm::WiperSystemStatus reported = windshield.Latest().Wiping.System;
        frequency.Drive(available, reported.Frequency, decided.frequency, now, [this, &windshield](std::uint8_t value) {
            Command(m_log, windshield, "SetWiperSystemFrequency(" + std::to_string(value) + ")",
                    [value](auto& p) { return p.RequestSetWiperSystemFrequency(value); });
        });
        mode.Drive(available, reported.Mode, decided.mode, now, [this, &windshield](bcm::WiperSystemModeType value) {
            Command(m_log, windshield, std::string("SetWiperSystemMode(") + Text(value) + ")",
                    [value](auto& p) { return p.RequestSetWiperSystemMode(value); });
        });
    }

    template <typename Mirror>
    void Heat(Mirror& mirror, Output<bool>& heater, bool on, Clock::time_point now)
    {
        heater.Drive(mirror.Available(), mirror.Latest().IsHeatingOn, on, now, [this, &mirror](bool value) {
            Command(m_log, mirror, std::string("SetIsHeatingOn(") + Bool(value) + ")",
                    [value](auto& p) { return p.RequestSetIsHeatingOn(value); });
        });
    }

    ara::log::Logger& m_log;
    ZoneInstance<port::BodyMirrorWestZone, bcm::MirrorStatus> m_mirrorWest;
    ZoneInstance<port::BodyMirrorEastZone, bcm::MirrorStatus> m_mirrorEast;
    ZoneInstance<port::BodyWindshieldEastZone, bcm::WindshieldStatus> m_front;
    ZoneInstance<port::BodyWindshieldSouthZone, bcm::WindshieldStatus> m_rear;
    ZoneInstance<port::RainLightSensorEastZone, bcm::RainLightSensorStatus> m_sensor;

    Wiping m_frontDecided{};
    Wiping m_rearDecided{};
    bool m_heatDecided{false};

    Output<std::uint8_t> m_frontFrequency;
    Output<bcm::WiperSystemModeType> m_frontMode;
    Output<std::uint8_t> m_rearFrequency;
    Output<bcm::WiperSystemModeType> m_rearMode;
    Output<bool> m_heatWest;
    Output<bool> m_heatEast;
};

} // namespace app
} // namespace aa
} // namespace visibilitycontroller

#endif // VISIBILITYCONTROLLER_AA_APP_VISIBILITY_LOGIC_H
