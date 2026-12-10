///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the anti-theft alarm of SecurityMonitor (vc.security, fn.alarm).
///
///   armed     2 s after all doors and both trunks report IsLocked true; disarmed when one of them
///             reports IsLocked false
///   alarm     an opening (a door, a trunk or the hood turning open) while armed: the horn sounds in
///             pulses of 500 ms and the hazard lights of the three zones flash, for 10 s or until the
///             alarm is disarmed
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef SECURITYMONITOR_AA_APP_ALARM_LOGIC_H
#define SECURITYMONITOR_AA_APP_ALARM_LOGIC_H

#include "securitymonitor/aa/app/zonal_app.h"
#include "securitymonitor/aa/port/bodyhoodwestzone.h"
#include "securitymonitor/aa/port/bodyhornwestzone.h"
#include "securitymonitor/aa/port/bodylightseastzone.h"
#include "securitymonitor/aa/port/bodylightssouthzone.h"
#include "securitymonitor/aa/port/bodylightswestzone.h"
#include "securitymonitor/aa/port/bodytrunkeastzone.h"
#include "securitymonitor/aa/port/bodytrunksouthzone.h"
#include "securitymonitor/aa/port/cabindooreastzone.h"
#include "securitymonitor/aa/port/cabindoorwestzone.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <string>

namespace securitymonitor {
namespace aa {
namespace app {

namespace bcm = ::zonal::bcm;
using ::zonal::app::Bool;
using ::zonal::app::Clock;
using ::zonal::app::Command;
using ::zonal::app::ZoneInstance;

/// fn.alarm: the alarm arms this long after the vehicle is locked.
constexpr std::chrono::seconds kArmDelay{2};
/// fn.alarm: how long the alarm sounds, and the length of a horn pulse.
constexpr std::chrono::seconds kAlarm{10};
constexpr std::chrono::milliseconds kHornPulse{500};

/// The ports of SecurityMonitor.
struct AlarmPorts
{
    port::CabinDoorWestZone& doorWest;
    port::CabinDoorEastZone& doorEast;
    port::BodyTrunkEastZone& trunkFront;
    port::BodyTrunkSouthZone& trunkRear;
    port::BodyHoodWestZone& hood;
    port::BodyHornWestZone& horn;
    port::BodyLightsWestZone& lightsWest;
    port::BodyLightsEastZone& lightsEast;
    port::BodyLightsSouthZone& lightsSouth;
};

class AlarmLogic
{
public:
    explicit AlarmLogic(const AlarmPorts& p)
        : m_log(::zonal::app::AppLog("SecurityMonitor decisions"))
        , m_doorWest(p.doorWest, "CabinDoor WestZone")
        , m_doorEast(p.doorEast, "CabinDoor EastZone")
        , m_trunkFront(p.trunkFront, "BodyTrunk EastZone")
        , m_trunkRear(p.trunkRear, "BodyTrunk SouthZone")
        , m_hood(p.hood, "BodyHood WestZone")
        , m_horn(p.horn, "BodyHorn WestZone")
        , m_lightsWest(p.lightsWest, "BodyLights WestZone")
        , m_lightsEast(p.lightsEast, "BodyLights EastZone")
        , m_lightsSouth(p.lightsSouth, "BodyLights SouthZone")
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        m_doorWest.Attach();
        m_doorEast.Attach();
        m_trunkFront.Attach();
        m_trunkRear.Attach();
        m_hood.Attach();
        m_horn.Attach();
        m_lightsWest.Attach();
        m_lightsEast.Attach();
        m_lightsSouth.Attach();
        m_log.LogInfo() << "SecurityMonitor: 9 zone instances, a decision every 100 ms";
    }

    /// One decision cycle.
    void Step(Clock::time_point now)
    {
        Observe(now);
        const bcm::CabinDoorStatus dw = m_doorWest.Latest();
        const bcm::CabinDoorStatus de = m_doorEast.Latest();
        const bcm::TrunkStatus tf = m_trunkFront.Latest();
        const bcm::TrunkStatus tr = m_trunkRear.Latest();
        const bool lockKnown =
            m_doorWest.Available() && m_doorEast.Available() && m_trunkFront.Available() && m_trunkRear.Available();
        const bool allLocked = lockKnown && dw.Row1.IsLocked && dw.Row2.IsLocked && de.Row1.IsLocked &&
                               de.Row2.IsLocked && tf.IsLocked && tr.IsLocked;
        std::string unlocked;
        if (m_doorWest.Available() && !(dw.Row1.IsLocked && dw.Row2.IsLocked))
        {
            unlocked = "a door of the WestZone";
        }
        else if (m_doorEast.Available() && !(de.Row1.IsLocked && de.Row2.IsLocked))
        {
            unlocked = "a door of the EastZone";
        }
        else if (m_trunkFront.Available() && !tf.IsLocked)
        {
            unlocked = "the front trunk";
        }
        else if (m_trunkRear.Available() && !tr.IsLocked)
        {
            unlocked = "the rear trunk";
        }

        // armed 2 s after the vehicle is locked, disarmed when it is unlocked
        if ((m_armed || m_arming) && !unlocked.empty())
        {
            if (m_armed)
            {
                m_log.LogInfo() << ("alarm disarmed: " + unlocked + " is unlocked").c_str();
            }
            m_armed = false;
            m_arming = false;
            if (m_sounding)
            {
                Silence("disarmed");
            }
        }
        if (!m_armed && !m_arming && allLocked)
        {
            m_arming = true;
            m_armAt = now + kArmDelay;
            m_log.LogInfo() << "all doors and both trunks are locked: the alarm arms in 2 s";
        }
        if (m_arming && (now >= m_armAt))
        {
            m_arming = false;
            m_armed = true;
            m_log.LogInfo() << "alarm armed";
        }

        // an opening while armed starts the alarm
        const std::array<std::pair<bool, bool>, kOpenings> openings{{
            {m_doorWest.Available(), dw.Row1.IsOpen},
            {m_doorWest.Available(), dw.Row2.IsOpen},
            {m_doorEast.Available(), de.Row1.IsOpen},
            {m_doorEast.Available(), de.Row2.IsOpen},
            {m_trunkFront.Available(), tf.IsOpen},
            {m_trunkRear.Available(), tr.IsOpen},
            {m_hood.Available(), m_hood.Latest().IsOpen},
        }};
        for (std::size_t i = 0; i < kOpenings; ++i)
        {
            if (!openings[i].first)
            {
                m_openKnown[i] = false;
                continue;
            }
            const bool open = openings[i].second;
            if (m_openKnown[i] && open && !m_open[i] && m_armed && !m_sounding)
            {
                Sound(kOpeningNames[i], now);
            }
            m_open[i] = open;
            m_openKnown[i] = true;
        }

        // the horn pulses until the alarm ends
        if (m_sounding)
        {
            if (now >= m_alarmEnd)
            {
                Silence("10 s over");
            }
            else if (now >= m_nextPulse)
            {
                m_hornOn = !m_hornOn;
                m_nextPulse += kHornPulse;
                Horn(m_hornOn);
            }
        }
    }

private:
    static constexpr std::size_t kOpenings{7};
    static constexpr std::array<const char*, kOpenings> kOpeningNames{
        {"the driver door", "the rear left door", "the front passenger door", "the rear right door",
         "the front trunk", "the rear trunk", "the hood"}};

    void Observe(Clock::time_point now)
    {
        m_doorWest.Poll();
        m_doorEast.Poll();
        m_trunkFront.Poll();
        m_trunkRear.Poll();
        m_hood.Poll();
        m_horn.Poll();
        m_lightsWest.Poll();
        m_lightsEast.Poll();
        m_lightsSouth.Poll();
        m_doorWest.Track(m_log, now);
        m_doorEast.Track(m_log, now);
        m_trunkFront.Track(m_log, now);
        m_trunkRear.Track(m_log, now);
        m_hood.Track(m_log, now);
        m_horn.Track(m_log, now);
        m_lightsWest.Track(m_log, now);
        m_lightsEast.Track(m_log, now);
        m_lightsSouth.Track(m_log, now);
    }

    void Sound(const char* opening, Clock::time_point now)
    {
        m_sounding = true;
        m_alarmEnd = now + kAlarm;
        m_log.LogWarn() << (std::string("ALARM: ") + opening + " opened while the alarm is armed: "
                                                                "horn pulses and hazard lights for 10 s")
                               .c_str();
        Hazard(true);
        m_hornOn = true;
        m_nextPulse = now + kHornPulse;
        Horn(true);
    }

    void Silence(const char* why)
    {
        m_sounding = false;
        m_log.LogInfo() << (std::string("alarm off: ") + why).c_str();
        m_hornOn = false;
        Horn(false);
        Hazard(false);
    }

    void Horn(bool on)
    {
        Command(m_log, m_horn, std::string("SetIsActive(") + Bool(on) + ")",
                [on](auto& p) { return p.RequestSetIsActive(on); });
    }

    void Hazard(bool on)
    {
        const std::string what = std::string("SetHazardIsSignaling(") + Bool(on) + ")";
        Command(m_log, m_lightsWest, what, [on](auto& p) { return p.RequestSetHazardIsSignaling(on); });
        Command(m_log, m_lightsEast, what, [on](auto& p) { return p.RequestSetHazardIsSignaling(on); });
        Command(m_log, m_lightsSouth, what, [on](auto& p) { return p.RequestSetHazardIsSignaling(on); });
    }

    ara::log::Logger& m_log;
    ZoneInstance<port::CabinDoorWestZone, bcm::CabinDoorStatus> m_doorWest;
    ZoneInstance<port::CabinDoorEastZone, bcm::CabinDoorStatus> m_doorEast;
    ZoneInstance<port::BodyTrunkEastZone, bcm::TrunkStatus> m_trunkFront;
    ZoneInstance<port::BodyTrunkSouthZone, bcm::TrunkStatus> m_trunkRear;
    ZoneInstance<port::BodyHoodWestZone, bcm::MovableItemStatus> m_hood;
    ZoneInstance<port::BodyHornWestZone, bcm::HornStatus> m_horn;
    ZoneInstance<port::BodyLightsWestZone, bcm::LightsStatus> m_lightsWest;
    ZoneInstance<port::BodyLightsEastZone, bcm::LightsStatus> m_lightsEast;
    ZoneInstance<port::BodyLightsSouthZone, bcm::LightsStatus> m_lightsSouth;

    bool m_arming{false};
    Clock::time_point m_armAt{};
    bool m_armed{false};
    bool m_sounding{false};
    Clock::time_point m_alarmEnd{};
    Clock::time_point m_nextPulse{};
    bool m_hornOn{false};
    std::array<bool, kOpenings> m_open{};
    std::array<bool, kOpenings> m_openKnown{};
};

} // namespace app
} // namespace aa
} // namespace securitymonitor

#endif // SECURITYMONITOR_AA_APP_ALARM_LOGIC_H
