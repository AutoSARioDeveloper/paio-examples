///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the vehicle body situation of BodyStateMonitor (vc.monitor, fn.situation).
///
///   attributes  the five attributes of VehicleBodyConfiguration, read once the West zone is available
///   situation   the doors, trunks, hood, windows and sunroof; locked; the low beam, parking and hazard
///               lights and the dome light; the rain and the exterior light; the front wipers; the
///               horn; the power optimize level of each zone. One line whenever it changes (the rain
///               and the light in steps of 10 %), and a summary every 10 s.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef BODYSTATEMONITOR_AA_APP_SITUATION_LOGIC_H
#define BODYSTATEMONITOR_AA_APP_SITUATION_LOGIC_H

#include "bodystatemonitor/aa/app/zonal_app.h"
#include "bodystatemonitor/aa/port/bodyhoodwestzone.h"
#include "bodystatemonitor/aa/port/bodyhornwestzone.h"
#include "bodystatemonitor/aa/port/bodylightseastzone.h"
#include "bodystatemonitor/aa/port/bodylightssouthzone.h"
#include "bodystatemonitor/aa/port/bodylightswestzone.h"
#include "bodystatemonitor/aa/port/bodymirroreastzone.h"
#include "bodystatemonitor/aa/port/bodymirrorwestzone.h"
#include "bodystatemonitor/aa/port/bodyrearmainspoilersouthzone.h"
#include "bodystatemonitor/aa/port/bodytrunkeastzone.h"
#include "bodystatemonitor/aa/port/bodytrunksouthzone.h"
#include "bodystatemonitor/aa/port/bodywindshieldeastzone.h"
#include "bodystatemonitor/aa/port/bodywindshieldsouthzone.h"
#include "bodystatemonitor/aa/port/cabinconvertiblesouthzone.h"
#include "bodystatemonitor/aa/port/cabindooreastzone.h"
#include "bodystatemonitor/aa/port/cabindoorwestzone.h"
#include "bodystatemonitor/aa/port/cabinlighteastzone.h"
#include "bodystatemonitor/aa/port/cabinlightwestzone.h"
#include "bodystatemonitor/aa/port/cabinrearshadesouthzone.h"
#include "bodystatemonitor/aa/port/cabinrearviewmirroreastzone.h"
#include "bodystatemonitor/aa/port/cabinsunroofeastzone.h"
#include "bodystatemonitor/aa/port/cabinwindowchildlockwestzone.h"
#include "bodystatemonitor/aa/port/rainlightsensoreastzone.h"
#include "bodystatemonitor/aa/port/vehiclebodyconfigurationwestzone.h"
#include "bodystatemonitor/aa/port/zonepoweroptimizeeastzone.h"
#include "bodystatemonitor/aa/port/zonepoweroptimizesouthzone.h"
#include "bodystatemonitor/aa/port/zonepoweroptimizewestzone.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace bodystatemonitor {
namespace aa {
namespace app {

namespace bcm = ::zonal::bcm;
using ::zonal::app::Clock;
using ::zonal::app::OnOff;
using ::zonal::app::ZoneInstance;

/// fn.situation: the period of the summary.
constexpr std::chrono::seconds kSummaryPeriod{10};
/// The horn sounds in pulses (fn.alarm): it counts as sounding for this long after its last pulse.
constexpr std::chrono::milliseconds kHornHold{1000};
/// How long to wait before the attributes are asked again after a failed read.
constexpr std::chrono::seconds kAttributeRetry{2};

/// The ports of BodyStateMonitor.
struct SituationPorts
{
    port::CabinDoorWestZone& doorWest;
    port::CabinDoorEastZone& doorEast;
    port::BodyMirrorWestZone& mirrorWest;
    port::BodyMirrorEastZone& mirrorEast;
    port::BodyLightsWestZone& lightsWest;
    port::BodyLightsEastZone& lightsEast;
    port::BodyLightsSouthZone& lightsSouth;
    port::BodyWindshieldEastZone& windshieldFront;
    port::BodyWindshieldSouthZone& windshieldRear;
    port::BodyTrunkEastZone& trunkFront;
    port::BodyTrunkSouthZone& trunkRear;
    port::BodyHoodWestZone& hood;
    port::BodyHornWestZone& horn;
    port::RainLightSensorEastZone& sensor;
    port::BodyRearMainSpoilerSouthZone& spoiler;
    port::CabinLightWestZone& cabinWest;
    port::CabinLightEastZone& cabinEast;
    port::CabinSunroofEastZone& sunroof;
    port::CabinRearShadeSouthZone& rearShade;
    port::CabinRearviewMirrorEastZone& rearviewMirror;
    port::CabinConvertibleSouthZone& convertible;
    port::CabinWindowChildLockWestZone& childLock;
    port::ZonePowerOptimizeWestZone& powerWest;
    port::ZonePowerOptimizeEastZone& powerEast;
    port::ZonePowerOptimizeSouthZone& powerSouth;
    port::VehicleBodyConfigurationWestZone& configuration;
};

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

inline const char* Text(bcm::DriverPositionType value)
{
    switch (value)
    {
    case bcm::DriverPositionType::LEFT:
        return "LEFT";
    case bcm::DriverPositionType::MIDDLE:
        return "MIDDLE";
    case bcm::DriverPositionType::RIGHT:
        return "RIGHT";
    }
    return "?";
}

/// "a, b and c" of a list of names.
inline std::string Join(const std::vector<std::string>& names)
{
    std::string text;
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        text += ((i == 0) ? "" : ((i + 1 == names.size()) ? " and " : ", ")) + names[i];
    }
    return text;
}

class SituationLogic
{
public:
    explicit SituationLogic(const SituationPorts& p)
        : m_log(::zonal::app::AppLog("BodyStateMonitor situation"))
        , m_doorWest(p.doorWest, "CabinDoor WestZone")
        , m_doorEast(p.doorEast, "CabinDoor EastZone")
        , m_mirrorWest(p.mirrorWest, "BodyMirror WestZone")
        , m_mirrorEast(p.mirrorEast, "BodyMirror EastZone")
        , m_lightsWest(p.lightsWest, "BodyLights WestZone")
        , m_lightsEast(p.lightsEast, "BodyLights EastZone")
        , m_lightsSouth(p.lightsSouth, "BodyLights SouthZone")
        , m_windshieldFront(p.windshieldFront, "BodyWindshield EastZone")
        , m_windshieldRear(p.windshieldRear, "BodyWindshield SouthZone")
        , m_trunkFront(p.trunkFront, "BodyTrunk EastZone")
        , m_trunkRear(p.trunkRear, "BodyTrunk SouthZone")
        , m_hood(p.hood, "BodyHood WestZone")
        , m_horn(p.horn, "BodyHorn WestZone")
        , m_sensor(p.sensor, "RainLightSensor EastZone")
        , m_spoiler(p.spoiler, "BodyRearMainSpoiler SouthZone")
        , m_cabinWest(p.cabinWest, "CabinLight WestZone")
        , m_cabinEast(p.cabinEast, "CabinLight EastZone")
        , m_sunroof(p.sunroof, "CabinSunroof EastZone")
        , m_rearShade(p.rearShade, "CabinRearShade SouthZone")
        , m_rearviewMirror(p.rearviewMirror, "CabinRearviewMirror EastZone")
        , m_convertible(p.convertible, "CabinConvertible SouthZone")
        , m_childLock(p.childLock, "CabinWindowChildLock WestZone")
        , m_powerWest(p.powerWest, "ZonePowerOptimize WestZone")
        , m_powerEast(p.powerEast, "ZonePowerOptimize EastZone")
        , m_powerSouth(p.powerSouth, "ZonePowerOptimize SouthZone")
        , m_configuration(p.configuration)
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        ForEach([](auto& instance) { instance.Attach(); });
        m_log.LogInfo() << "BodyStateMonitor: 25 zone instances with a status and the body configuration, "
                           "a decision every 100 ms";
    }

    /// One decision cycle.
    void Step(Clock::time_point now)
    {
        ForEach([](auto& instance) { instance.Poll(); });
        ForEach([this, now](auto& instance) { instance.Track(m_log, now); });
        bool any = false;
        ForEach([&any](auto& instance) { any = any || instance.Available(); });

        if (m_horn.Available() && m_horn.Latest().IsActive)
        {
            m_hornHeardAt = now;
            m_hornHeard = true;
        }
        if (!m_attributesRead && m_doorWest.Available() && (now >= m_nextAttributeRead))
        {
            m_nextAttributeRead = now + kAttributeRetry;
            ReadAttributes();
        }
        if (any)
        {
            const std::string situation = Describe(false, now);
            if (situation != m_situation)
            {
                m_situation = situation;
                m_log.LogInfo() << ("situation: " + situation).c_str();
            }
        }
        if (now >= m_nextSummary)
        {
            m_nextSummary = now + kSummaryPeriod;
            m_log.LogInfo() << (any ? ("summary: " + Describe(true, now)) : std::string("summary: no zone instance available"))
                                   .c_str();
        }
    }

private:
    template <typename F>
    void ForEach(F&& f)
    {
        f(m_doorWest);
        f(m_doorEast);
        f(m_mirrorWest);
        f(m_mirrorEast);
        f(m_lightsWest);
        f(m_lightsEast);
        f(m_lightsSouth);
        f(m_windshieldFront);
        f(m_windshieldRear);
        f(m_trunkFront);
        f(m_trunkRear);
        f(m_hood);
        f(m_horn);
        f(m_sensor);
        f(m_spoiler);
        f(m_cabinWest);
        f(m_cabinEast);
        f(m_sunroof);
        f(m_rearShade);
        f(m_rearviewMirror);
        f(m_convertible);
        f(m_childLock);
        f(m_powerWest);
        f(m_powerEast);
        f(m_powerSouth);
    }

    /// Waits for a getter's answer.
    template <typename Future>
    static bool Answered(Future& future)
    {
        return future.wait_for(::zonal::app::kAnswerTimeout) == ara::core::future_status::ready;
    }

    /// svc.attribute: the vehicle configuration, read once.
    void ReadAttributes()
    {
        auto bodyType = m_configuration.GetFieldBodyType();
        auto doorCount = m_configuration.GetFieldDoorCount();
        auto driverPosition = m_configuration.GetFieldDriverPosition();
        auto seatRowCount = m_configuration.GetFieldSeatRowCount();
        auto seatPosCount = m_configuration.GetFieldSeatPosCount();
        if (!(Answered(bodyType) && Answered(doorCount) && Answered(driverPosition) && Answered(seatRowCount) &&
              Answered(seatPosCount)))
        {
            m_log.LogWarn() << "VehicleBodyConfiguration WestZone: no answer to the attribute getters, asked again in 2 s";
            return;
        }
        auto type = bodyType.GetResult();
        auto doors = doorCount.GetResult();
        auto driver = driverPosition.GetResult();
        auto rows = seatRowCount.GetResult();
        auto seats = seatPosCount.GetResult();
        if (!(type.HasValue() && doors.HasValue() && driver.HasValue() && rows.HasValue() && seats.HasValue()))
        {
            m_log.LogWarn() << "VehicleBodyConfiguration WestZone: an attribute getter failed, asked again in 2 s";
            return;
        }
        m_attributesRead = true;
        std::string text;
        for (const std::uint8_t c : type.Value())
        {
            if (c == 0U)
            {
                break;
            }
            text += static_cast<char>(c);
        }
        const auto& perRow = seats.Value();
        std::vector<std::string> counts;
        const std::size_t rowCount = rows.Value();
        for (std::size_t row = 0U; (row < rowCount) && (row < perRow.size()); ++row)
        {
            counts.push_back(std::to_string(perRow[row]));
        }
        m_log.LogInfo() << ("vehicle configuration: body type " + text + ", " + std::to_string(doors.Value()) +
                            " doors, driver position " + Text(driver.Value()) + ", " + std::to_string(rows.Value()) +
                            " seat rows, " + Join(counts) + " seats per row")
                               .c_str();
    }

    /// The situation as one line; `exact` writes the measured percentages, else they are rounded to
    /// 10 % so that a ramp of the sensor does not make a line on every step.
    std::string Describe(bool exact, Clock::time_point now) const
    {
        std::vector<std::string> parts;

        // the openings
        const bcm::CabinDoorStatus dw = m_doorWest.Latest();
        const bcm::CabinDoorStatus de = m_doorEast.Latest();
        const bool doorsKnown = m_doorWest.Available() && m_doorEast.Available();
        if (doorsKnown)
        {
            std::vector<std::string> doors;
            std::vector<std::string> windows;
            if (dw.Row1.IsOpen) doors.push_back("driver");
            if (dw.Row2.IsOpen) doors.push_back("rear left");
            if (de.Row1.IsOpen) doors.push_back("front passenger");
            if (de.Row2.IsOpen) doors.push_back("rear right");
            if (dw.Row1.Window.IsOpen) windows.push_back("driver");
            if (dw.Row2.Window.IsOpen) windows.push_back("rear left");
            if (de.Row1.Window.IsOpen) windows.push_back("front passenger");
            if (de.Row2.Window.IsOpen) windows.push_back("rear right");
            parts.push_back(doors.empty() ? "doors closed" : ("doors open: " + Join(doors)));
            parts.push_back(windows.empty() ? "windows closed" : ("windows open: " + Join(windows)));
        }
        else
        {
            parts.push_back("doors ?");
            parts.push_back("windows ?");
        }
        const bcm::TrunkStatus tf = m_trunkFront.Latest();
        const bcm::TrunkStatus tr = m_trunkRear.Latest();
        const bool trunksKnown = m_trunkFront.Available() && m_trunkRear.Available();
        if (trunksKnown)
        {
            std::vector<std::string> trunks;
            if (tf.IsOpen) trunks.push_back("front");
            if (tr.IsOpen) trunks.push_back("rear");
            parts.push_back(trunks.empty() ? "trunks closed" : ("trunk open: " + Join(trunks)));
        }
        else
        {
            parts.push_back("trunks ?");
        }
        parts.push_back(m_hood.Available() ? (m_hood.Latest().IsOpen ? "hood open" : "hood closed") : "hood ?");
        if (m_sunroof.Available())
        {
            const int position = m_sunroof.Latest().Position;
            parts.push_back((position == 0) ? "sunroof closed" : ((position > 0) ? "sunroof open" : "sunroof tilted"));
        }
        else
        {
            parts.push_back("sunroof ?");
        }

        // locked: every door row and both trunks
        if (doorsKnown && trunksKnown)
        {
            const int locked = int(dw.Row1.IsLocked) + int(dw.Row2.IsLocked) + int(de.Row1.IsLocked) +
                               int(de.Row2.IsLocked) + int(tf.IsLocked) + int(tr.IsLocked);
            parts.push_back((locked == 6) ? "locked" : ((locked == 0) ? "unlocked" : "partly locked"));
        }
        else
        {
            parts.push_back("lock ?");
        }

        // the lights
        if (m_lightsWest.Available() && m_lightsEast.Available() && m_lightsSouth.Available())
        {
            const bcm::LightsStatus w = m_lightsWest.Latest();
            const bcm::LightsStatus e = m_lightsEast.Latest();
            const bcm::LightsStatus s = m_lightsSouth.Latest();
            parts.push_back(std::string("low beam ") + OnOff(w.Beam.Low.IsOn || e.Beam.Low.IsOn) + ", parking " +
                            OnOff(w.Parking.IsOn || e.Parking.IsOn || s.Parking.IsOn) + ", hazard " +
                            OnOff(w.Hazard.IsSignaling || e.Hazard.IsSignaling || s.Hazard.IsSignaling));
        }
        else
        {
            parts.push_back("lights ?");
        }
        parts.push_back(m_cabinEast.Available() ? (std::string("dome light ") + OnOff(m_cabinEast.Latest().IsDomeOn))
                                                : std::string("dome light ?"));

        // the weather and the wipers
        if (m_sensor.Available())
        {
            const bcm::RainLightSensorStatus s = m_sensor.Latest();
            const int rain = exact ? int(s.Raindetection.Intensity) : int((s.Raindetection.Intensity + 5U) / 10U * 10U);
            const int light = exact ? int(std::lround(s.Exterior.LightIntensity))
                                    : int(std::lround(s.Exterior.LightIntensity / 10.0F)) * 10;
            parts.push_back("rain " + std::to_string(rain) + " %, exterior light " + std::to_string(light) + " %");
        }
        else
        {
            parts.push_back("rain ?, exterior light ?");
        }
        if (m_windshieldFront.Available())
        {
            const bcm::WiperSystemStatus w = m_windshieldFront.Latest().Wiping.System;
            parts.push_back((w.Mode == bcm::WiperSystemModeType::WIPE)
                                ? ("front wipers WIPE " + std::to_string(w.Frequency) + " cycles/min")
                                : (std::string("front wipers ") + Text(w.Mode)));
        }
        else
        {
            parts.push_back("front wipers ?");
        }
        if (m_horn.Available())
        {
            const bool sounding = m_hornHeard && ((now - m_hornHeardAt) < kHornHold);
            parts.push_back(sounding ? "horn sounding" : "horn off");
        }
        else
        {
            parts.push_back("horn ?");
        }

        // the power optimize level of each zone (body/cabin)
        std::string power = "power level";
        const auto level = [](bool available, const bcm::ZonePowerOptimizeStatus& s) {
            return available ? (std::to_string(s.Body.PowerOptimizeLevel) + "/" + std::to_string(s.Cabin.PowerOptimizeLevel))
                             : std::string("?");
        };
        power += " West " + level(m_powerWest.Available(), m_powerWest.Latest());
        power += ", East " + level(m_powerEast.Available(), m_powerEast.Latest());
        power += ", South " + level(m_powerSouth.Available(), m_powerSouth.Latest()) + " (body/cabin)";
        parts.push_back(power);

        std::string text;
        for (const std::string& part : parts)
        {
            text += (text.empty() ? "" : "; ") + part;
        }
        return text;
    }

    ara::log::Logger& m_log;
    ZoneInstance<port::CabinDoorWestZone, bcm::CabinDoorStatus> m_doorWest;
    ZoneInstance<port::CabinDoorEastZone, bcm::CabinDoorStatus> m_doorEast;
    ZoneInstance<port::BodyMirrorWestZone, bcm::MirrorStatus> m_mirrorWest;
    ZoneInstance<port::BodyMirrorEastZone, bcm::MirrorStatus> m_mirrorEast;
    ZoneInstance<port::BodyLightsWestZone, bcm::LightsStatus> m_lightsWest;
    ZoneInstance<port::BodyLightsEastZone, bcm::LightsStatus> m_lightsEast;
    ZoneInstance<port::BodyLightsSouthZone, bcm::LightsStatus> m_lightsSouth;
    ZoneInstance<port::BodyWindshieldEastZone, bcm::WindshieldStatus> m_windshieldFront;
    ZoneInstance<port::BodyWindshieldSouthZone, bcm::WindshieldStatus> m_windshieldRear;
    ZoneInstance<port::BodyTrunkEastZone, bcm::TrunkStatus> m_trunkFront;
    ZoneInstance<port::BodyTrunkSouthZone, bcm::TrunkStatus> m_trunkRear;
    ZoneInstance<port::BodyHoodWestZone, bcm::MovableItemStatus> m_hood;
    ZoneInstance<port::BodyHornWestZone, bcm::HornStatus> m_horn;
    ZoneInstance<port::RainLightSensorEastZone, bcm::RainLightSensorStatus> m_sensor;
    ZoneInstance<port::BodyRearMainSpoilerSouthZone, bcm::RearMainSpoilerStatus> m_spoiler;
    ZoneInstance<port::CabinLightWestZone, bcm::CabinLightStatus> m_cabinWest;
    ZoneInstance<port::CabinLightEastZone, bcm::CabinLightStatus> m_cabinEast;
    ZoneInstance<port::CabinSunroofEastZone, bcm::SunroofStatus> m_sunroof;
    ZoneInstance<port::CabinRearShadeSouthZone, bcm::MovableItemStatus> m_rearShade;
    ZoneInstance<port::CabinRearviewMirrorEastZone, bcm::RearviewMirrorStatus> m_rearviewMirror;
    ZoneInstance<port::CabinConvertibleSouthZone, bcm::ConvertibleStatus> m_convertible;
    ZoneInstance<port::CabinWindowChildLockWestZone, bcm::WindowChildLockStatus> m_childLock;
    ZoneInstance<port::ZonePowerOptimizeWestZone, bcm::ZonePowerOptimizeStatus> m_powerWest;
    ZoneInstance<port::ZonePowerOptimizeEastZone, bcm::ZonePowerOptimizeStatus> m_powerEast;
    ZoneInstance<port::ZonePowerOptimizeSouthZone, bcm::ZonePowerOptimizeStatus> m_powerSouth;
    port::VehicleBodyConfigurationWestZone& m_configuration;

    bool m_attributesRead{false};
    Clock::time_point m_nextAttributeRead{};
    std::string m_situation;
    Clock::time_point m_nextSummary{};
    bool m_hornHeard{false};
    Clock::time_point m_hornHeardAt{};
};

} // namespace app
} // namespace aa
} // namespace bodystatemonitor

#endif // BODYSTATEMONITOR_AA_APP_SITUATION_LOGIC_H
