///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the decisions of AccessController.
///
///   vc.access.start     once the ZonePowerOptimize instances of the three zones are available, the
///                       Vehicle Computer takes over their power optimization: this starts the
///                       scenario on every node
///   vc.access.lock      the digital key locks at 60 s and unlocks at 95 s of every 120 s
///   vc.access.childLock a rear window that moves on its own switch while the child lock is engaged
///                       is stopped, once per switch press
///   vc.access.power     power optimize level 8 on every zone 10 s after a lock, level 0 at the unlock
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef ACCESSCONTROLLER_AA_APP_ACCESS_LOGIC_H
#define ACCESSCONTROLLER_AA_APP_ACCESS_LOGIC_H

#include "accesscontroller/aa/app/zonal_app.h"
#include "accesscontroller/aa/port/bodyhoodwestzone.h"
#include "accesscontroller/aa/port/bodylightseastzone.h"
#include "accesscontroller/aa/port/bodylightssouthzone.h"
#include "accesscontroller/aa/port/bodylightswestzone.h"
#include "accesscontroller/aa/port/bodymirroreastzone.h"
#include "accesscontroller/aa/port/bodymirrorwestzone.h"
#include "accesscontroller/aa/port/bodytrunkeastzone.h"
#include "accesscontroller/aa/port/bodytrunksouthzone.h"
#include "accesscontroller/aa/port/cabindooreastzone.h"
#include "accesscontroller/aa/port/cabindoorwestzone.h"
#include "accesscontroller/aa/port/cabinsunroofeastzone.h"
#include "accesscontroller/aa/port/cabinwindowchildlockwestzone.h"
#include "accesscontroller/aa/port/zonepoweroptimizeeastzone.h"
#include "accesscontroller/aa/port/zonepoweroptimizesouthzone.h"
#include "accesscontroller/aa/port/zonepoweroptimizewestzone.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace accesscontroller {
namespace aa {
namespace app {

namespace bcm = ::zonal::bcm;
using ::zonal::app::Bool;
using ::zonal::app::Clock;
using ::zonal::app::Command;
using ::zonal::app::ZoneInstance;

/// The scenario repeats every 120 s from its start (val.scenario).
constexpr std::chrono::seconds kScenarioPeriod{120};
/// The digital key requests a lock and an unlock at these seconds of every scenario period.
constexpr std::chrono::seconds kLockAt{60};
constexpr std::chrono::seconds kUnlockAt{95};
/// fn.lock: the hazard lights flash for this long as the lock confirmation.
constexpr std::chrono::seconds kLockConfirm{1};
/// fn.power: the time after a lock, and the power optimize level then.
constexpr std::chrono::seconds kPowerSaveAfterLock{10};
constexpr std::uint8_t kSecuredLevel{8};
/// How often the application says what it still waits for before the scenario starts.
constexpr std::chrono::seconds kWaitingLog{10};

/// The ports of AccessController.
struct AccessPorts
{
    port::CabinDoorWestZone& doorWest;
    port::CabinDoorEastZone& doorEast;
    port::BodyMirrorWestZone& mirrorWest;
    port::BodyMirrorEastZone& mirrorEast;
    port::BodyLightsWestZone& lightsWest;
    port::BodyLightsEastZone& lightsEast;
    port::BodyLightsSouthZone& lightsSouth;
    port::BodyTrunkEastZone& trunkFront;
    port::BodyTrunkSouthZone& trunkRear;
    port::BodyHoodWestZone& hood;
    port::CabinSunroofEastZone& sunroof;
    port::CabinWindowChildLockWestZone& childLock;
    port::ZonePowerOptimizeWestZone& powerWest;
    port::ZonePowerOptimizeEastZone& powerEast;
    port::ZonePowerOptimizeSouthZone& powerSouth;
};

inline const char* Text(bcm::MovableItemSwitchType value)
{
    switch (value)
    {
    case bcm::MovableItemSwitchType::INACTIVE:
        return "INACTIVE";
    case bcm::MovableItemSwitchType::CLOSE:
        return "CLOSE";
    case bcm::MovableItemSwitchType::OPEN:
        return "OPEN";
    case bcm::MovableItemSwitchType::ONE_SHOT_CLOSE:
        return "ONE_SHOT_CLOSE";
    case bcm::MovableItemSwitchType::ONE_SHOT_OPEN:
        return "ONE_SHOT_OPEN";
    }
    return "?";
}

inline const char* Text(bcm::DoorRowType row)
{
    return (row == bcm::DoorRowType::ROW1) ? "ROW1" : "ROW2";
}

inline const char* Text(bcm::PowerOptimizeBranchType branch)
{
    return (branch == bcm::PowerOptimizeBranchType::BODY) ? "BODY" : "CABIN";
}

class AccessLogic
{
public:
    explicit AccessLogic(const AccessPorts& p)
        : m_log(::zonal::app::AppLog("AccessController decisions"))
        , m_doorWest(p.doorWest, "CabinDoor WestZone")
        , m_doorEast(p.doorEast, "CabinDoor EastZone")
        , m_mirrorWest(p.mirrorWest, "BodyMirror WestZone")
        , m_mirrorEast(p.mirrorEast, "BodyMirror EastZone")
        , m_lightsWest(p.lightsWest, "BodyLights WestZone")
        , m_lightsEast(p.lightsEast, "BodyLights EastZone")
        , m_lightsSouth(p.lightsSouth, "BodyLights SouthZone")
        , m_trunkFront(p.trunkFront, "BodyTrunk EastZone")
        , m_trunkRear(p.trunkRear, "BodyTrunk SouthZone")
        , m_hood(p.hood, "BodyHood WestZone")
        , m_sunroof(p.sunroof, "CabinSunroof EastZone")
        , m_childLock(p.childLock, "CabinWindowChildLock WestZone")
        , m_powerWest(p.powerWest, "ZonePowerOptimize WestZone")
        , m_powerEast(p.powerEast, "ZonePowerOptimize EastZone")
        , m_powerSouth(p.powerSouth, "ZonePowerOptimize SouthZone")
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        m_doorWest.Attach();
        m_doorEast.Attach();
        m_mirrorWest.Attach();
        m_mirrorEast.Attach();
        m_lightsWest.Attach();
        m_lightsEast.Attach();
        m_lightsSouth.Attach();
        m_trunkFront.Attach();
        m_trunkRear.Attach();
        m_hood.Attach();
        m_sunroof.Attach();
        m_childLock.Attach();
        m_powerWest.Attach();
        m_powerEast.Attach();
        m_powerSouth.Attach();
        m_log.LogInfo() << "AccessController: 15 zone instances, a decision every 100 ms";
    }

    /// One decision cycle.
    void Step(Clock::time_point now)
    {
        Observe(now);
        if (!m_started)
        {
            StartScenario(now);
            return;
        }
        const auto elapsed = now - m_start;
        const auto period = elapsed / kScenarioPeriod;
        const auto t = elapsed % kScenarioPeriod;
        if (period != m_period)
        {
            m_period = period;
            m_lockDone = false;
            m_unlockDone = false;
        }
        if (!m_lockDone && (t >= kLockAt))
        {
            m_lockDone = true;
            Lock(now);
        }
        if (!m_unlockDone && (t >= kUnlockAt))
        {
            m_unlockDone = true;
            Unlock();
        }
        if (m_hazardOffPending && (now >= m_hazardOffAt))
        {
            m_hazardOffPending = false;
            Hazard(false);
        }
        if (m_powerSavePending && (now >= m_powerSaveAt))
        {
            m_powerSavePending = false;
            m_log.LogInfo() << "power optimization: the vehicle is secured for 10 s, level 8 on every zone";
            PowerLevel(kSecuredLevel);
        }
        ChildLock();
    }

private:
    using DoorWest = ZoneInstance<port::CabinDoorWestZone, bcm::CabinDoorStatus>;
    using DoorEast = ZoneInstance<port::CabinDoorEastZone, bcm::CabinDoorStatus>;

    void Observe(Clock::time_point now)
    {
        m_doorWest.Poll();
        m_doorEast.Poll();
        m_mirrorWest.Poll();
        m_mirrorEast.Poll();
        m_lightsWest.Poll();
        m_lightsEast.Poll();
        m_lightsSouth.Poll();
        m_trunkFront.Poll();
        m_trunkRear.Poll();
        m_hood.Poll();
        m_sunroof.Poll();
        m_childLock.Poll();
        m_powerWest.Poll();
        m_powerEast.Poll();
        m_powerSouth.Poll();
        m_doorWest.Track(m_log, now);
        m_doorEast.Track(m_log, now);
        m_mirrorWest.Track(m_log, now);
        m_mirrorEast.Track(m_log, now);
        m_lightsWest.Track(m_log, now);
        m_lightsEast.Track(m_log, now);
        m_lightsSouth.Track(m_log, now);
        m_trunkFront.Track(m_log, now);
        m_trunkRear.Track(m_log, now);
        m_hood.Track(m_log, now);
        m_sunroof.Track(m_log, now);
        m_childLock.Track(m_log, now);
        m_powerWest.Track(m_log, now);
        m_powerEast.Track(m_log, now);
        m_powerSouth.Track(m_log, now);
    }

    /// vc.access.start: the first power optimization request of the Vehicle Computer starts the
    /// scenario of every zone; the first command goes to the three zones first, so their clocks start
    /// within a few milliseconds of each other.
    void StartScenario(Clock::time_point now)
    {
        if (!(m_powerWest.Available() && m_powerEast.Available() && m_powerSouth.Available()))
        {
            if (now >= m_nextWaitingLog)
            {
                m_nextWaitingLog = now + kWaitingLog;
                std::string missing;
                for (const auto* name : {&m_powerWest.Name(), &m_powerEast.Name(), &m_powerSouth.Name()})
                {
                    missing += (missing.empty() ? "" : ", ") + *name;
                }
                m_log.LogInfo() << ("scenario: waiting for every ZonePowerOptimize instance (" + missing + ")").c_str();
            }
            return;
        }
        m_started = true;
        m_start = now;
        m_period = 0;
        m_log.LogInfo() << "scenario start: the Vehicle Computer takes over the power optimization of every zone; "
                           "the digital key locks at 60 s and unlocks at 95 s of every 120 s";
        for (const auto branch : {bcm::PowerOptimizeBranchType::BODY, bcm::PowerOptimizeBranchType::CABIN})
        {
            const std::string what = std::string("SetIsAutoPowerOptimize(") + Text(branch) + ", false)";
            Command(m_log, m_powerWest, what, [branch](auto& p) { return p.RequestSetIsAutoPowerOptimize(branch, false); });
            Command(m_log, m_powerEast, what, [branch](auto& p) { return p.RequestSetIsAutoPowerOptimize(branch, false); });
            Command(m_log, m_powerSouth, what, [branch](auto& p) { return p.RequestSetIsAutoPowerOptimize(branch, false); });
        }
        PowerLevel(0U);
    }

    /// The openings that refuse a lock: the doors, the trunks and the hood.
    std::string Openings() const
    {
        std::vector<const char*> open;
        if (m_doorWest.Available())
        {
            const bcm::CabinDoorStatus s = m_doorWest.Latest();
            if (s.Row1.IsOpen) open.push_back("driver door");
            if (s.Row2.IsOpen) open.push_back("rear left door");
        }
        if (m_doorEast.Available())
        {
            const bcm::CabinDoorStatus s = m_doorEast.Latest();
            if (s.Row1.IsOpen) open.push_back("front passenger door");
            if (s.Row2.IsOpen) open.push_back("rear right door");
        }
        if (m_trunkFront.Available() && m_trunkFront.Latest().IsOpen) open.push_back("front trunk");
        if (m_trunkRear.Available() && m_trunkRear.Latest().IsOpen) open.push_back("rear trunk");
        if (m_hood.Available() && m_hood.Latest().IsOpen) open.push_back("hood");
        std::string text;
        for (const char* name : open)
        {
            text += (text.empty() ? "" : ", ") + std::string(name);
        }
        return text;
    }

    /// vc.access.lock: locks the doors and trunks, closes the windows and the sunroof, folds the
    /// mirrors and flashes the hazard lights for 1 s; refused while a door, a trunk or the hood is open.
    void Lock(Clock::time_point now)
    {
        const std::string open = Openings();
        if (!open.empty())
        {
            m_log.LogWarn() << ("digital key: lock refused, open: " + open).c_str();
            return;
        }
        m_log.LogInfo() << "digital key: lock";
        for (const auto row : {bcm::DoorRowType::ROW1, bcm::DoorRowType::ROW2})
        {
            const std::string what = std::string("SetIsLocked(") + Text(row) + ", true)";
            Command(m_log, m_doorWest, what, [row](auto& p) { return p.RequestSetIsLocked(row, true); });
            Command(m_log, m_doorEast, what, [row](auto& p) { return p.RequestSetIsLocked(row, true); });
        }
        Command(m_log, m_trunkFront, "SetIsLocked(true)", [](auto& p) { return p.RequestSetIsLocked(true); });
        Command(m_log, m_trunkRear, "SetIsLocked(true)", [](auto& p) { return p.RequestSetIsLocked(true); });
        for (const auto row : {bcm::DoorRowType::ROW1, bcm::DoorRowType::ROW2})
        {
            const std::string what = std::string("SetWindowPosition(") + Text(row) + ", 0)";
            Command(m_log, m_doorWest, what, [row](auto& p) { return p.RequestSetWindowPosition(row, 0U); });
            Command(m_log, m_doorEast, what, [row](auto& p) { return p.RequestSetWindowPosition(row, 0U); });
        }
        Command(m_log, m_sunroof, "SetSwitch(CLOSE)",
                [](auto& p) { return p.RequestSetSwitch(bcm::SunroofSwitchType::CLOSE); });
        Command(m_log, m_mirrorWest, "SetIsFolded(true)", [](auto& p) { return p.RequestSetIsFolded(true); });
        Command(m_log, m_mirrorEast, "SetIsFolded(true)", [](auto& p) { return p.RequestSetIsFolded(true); });
        Hazard(true);
        m_hazardOffPending = true;
        m_hazardOffAt = Clock::now() + kLockConfirm;
        m_powerSavePending = true;
        m_powerSaveAt = now + kPowerSaveAfterLock;
        m_log.LogInfo() << "vehicle secured";
    }

    /// vc.access.lock, vc.access.power: unlocks the doors and trunks, unfolds the mirrors and gives the
    /// zones their loads back (level 0).
    void Unlock()
    {
        m_log.LogInfo() << "digital key: unlock";
        for (const auto row : {bcm::DoorRowType::ROW1, bcm::DoorRowType::ROW2})
        {
            const std::string what = std::string("SetIsLocked(") + Text(row) + ", false)";
            Command(m_log, m_doorWest, what, [row](auto& p) { return p.RequestSetIsLocked(row, false); });
            Command(m_log, m_doorEast, what, [row](auto& p) { return p.RequestSetIsLocked(row, false); });
        }
        Command(m_log, m_trunkFront, "SetIsLocked(false)", [](auto& p) { return p.RequestSetIsLocked(false); });
        Command(m_log, m_trunkRear, "SetIsLocked(false)", [](auto& p) { return p.RequestSetIsLocked(false); });
        Command(m_log, m_mirrorWest, "SetIsFolded(false)", [](auto& p) { return p.RequestSetIsFolded(false); });
        Command(m_log, m_mirrorEast, "SetIsFolded(false)", [](auto& p) { return p.RequestSetIsFolded(false); });
        m_powerSavePending = false;
        m_log.LogInfo() << "vehicle no longer secured: power optimize level 0 on every zone";
        PowerLevel(0U);
    }

    /// The power optimize level of both branches of every zone.
    void PowerLevel(std::uint8_t level)
    {
        for (const auto branch : {bcm::PowerOptimizeBranchType::BODY, bcm::PowerOptimizeBranchType::CABIN})
        {
            const std::string what =
                std::string("SetPowerOptimizeLevel(") + Text(branch) + ", " + std::to_string(level) + ")";
            Command(m_log, m_powerWest, what, [branch, level](auto& p) { return p.RequestSetPowerOptimizeLevel(branch, level); });
            Command(m_log, m_powerEast, what, [branch, level](auto& p) { return p.RequestSetPowerOptimizeLevel(branch, level); });
            Command(m_log, m_powerSouth, what, [branch, level](auto& p) { return p.RequestSetPowerOptimizeLevel(branch, level); });
        }
    }

    void Hazard(bool on)
    {
        const std::string what = std::string("SetHazardIsSignaling(") + Bool(on) + ")";
        Command(m_log, m_lightsWest, what, [on](auto& p) { return p.RequestSetHazardIsSignaling(on); });
        Command(m_log, m_lightsEast, what, [on](auto& p) { return p.RequestSetHazardIsSignaling(on); });
        Command(m_log, m_lightsSouth, what, [on](auto& p) { return p.RequestSetHazardIsSignaling(on); });
    }

    /// vc.access.childLock: while the West zone reports the window child lock engaged, a Row2 window
    /// its own switch moves is stopped, once per switch press.
    void ChildLock()
    {
        const bool engaged = m_childLock.Available() && m_childLock.Latest().IsWindowChildLockEngaged;
        if (engaged != m_childLockEngaged)
        {
            m_childLockEngaged = engaged;
            m_log.LogInfo() << (engaged ? "window child lock engaged: the rear windows do not move on their own switches"
                                        : "window child lock disengaged");
        }
        StopRearWindow(m_doorWest, m_rearWindowStoppedWest, engaged);
        StopRearWindow(m_doorEast, m_rearWindowStoppedEast, engaged);
    }

    template <typename Door>
    void StopRearWindow(Door& door, bool& stopped, bool engaged)
    {
        if (!door.Available())
        {
            return;
        }
        const bcm::MovableItemSwitchType moving = door.Latest().Row2.Window.SwitchState;
        if (moving == bcm::MovableItemSwitchType::INACTIVE)
        {
            stopped = false;
            return;
        }
        if (engaged && !stopped)
        {
            stopped = true;
            m_log.LogInfo() << (door.Name() + ": the Row2 window moves on its own switch (" + Text(moving) +
                                ") while the window child lock is engaged: stop it")
                                   .c_str();
            Command(m_log, door, "SetWindowSwitch(ROW2, INACTIVE)", [](auto& p) {
                return p.RequestSetWindowSwitch(bcm::DoorRowType::ROW2, bcm::MovableItemSwitchType::INACTIVE);
            });
        }
    }

    ara::log::Logger& m_log;
    DoorWest m_doorWest;
    DoorEast m_doorEast;
    ZoneInstance<port::BodyMirrorWestZone, bcm::MirrorStatus> m_mirrorWest;
    ZoneInstance<port::BodyMirrorEastZone, bcm::MirrorStatus> m_mirrorEast;
    ZoneInstance<port::BodyLightsWestZone, bcm::LightsStatus> m_lightsWest;
    ZoneInstance<port::BodyLightsEastZone, bcm::LightsStatus> m_lightsEast;
    ZoneInstance<port::BodyLightsSouthZone, bcm::LightsStatus> m_lightsSouth;
    ZoneInstance<port::BodyTrunkEastZone, bcm::TrunkStatus> m_trunkFront;
    ZoneInstance<port::BodyTrunkSouthZone, bcm::TrunkStatus> m_trunkRear;
    ZoneInstance<port::BodyHoodWestZone, bcm::MovableItemStatus> m_hood;
    ZoneInstance<port::CabinSunroofEastZone, bcm::SunroofStatus> m_sunroof;
    ZoneInstance<port::CabinWindowChildLockWestZone, bcm::WindowChildLockStatus> m_childLock;
    ZoneInstance<port::ZonePowerOptimizeWestZone, bcm::ZonePowerOptimizeStatus> m_powerWest;
    ZoneInstance<port::ZonePowerOptimizeEastZone, bcm::ZonePowerOptimizeStatus> m_powerEast;
    ZoneInstance<port::ZonePowerOptimizeSouthZone, bcm::ZonePowerOptimizeStatus> m_powerSouth;

    bool m_started{false};
    Clock::time_point m_start{};
    Clock::time_point m_nextWaitingLog{};
    long long m_period{0};
    bool m_lockDone{false};
    bool m_unlockDone{false};
    bool m_hazardOffPending{false};
    Clock::time_point m_hazardOffAt{};
    bool m_powerSavePending{false};
    Clock::time_point m_powerSaveAt{};
    bool m_childLockEngaged{false};
    bool m_rearWindowStoppedWest{false};
    bool m_rearWindowStoppedEast{false};
};

} // namespace app
} // namespace aa
} // namespace accesscontroller

#endif // ACCESSCONTROLLER_AA_APP_ACCESS_LOGIC_H
