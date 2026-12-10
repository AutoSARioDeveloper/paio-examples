///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the decisions of LightingController (vc.light).
///
///   fn.exterior  the exterior lights follow the light switch of the West zone; in AUTO the low beam
///                follows the exterior light and the rain the East zone's sensor measures
///   fn.unlock    the welcome light: parking and ambient lights for 10 s after an unlock
///   fn.interior  the dome light: on while a door is open and 10 s after the last door closed, off at
///                once when the vehicle is locked
///
/// Every 100 ms the states are decided again; a command goes out only when a decided state changes.
/// A state is decided from the zone instances it needs, the last status received standing in for an
/// instance that has become unavailable: a lost door status stops nothing but what needs the doors.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef LIGHTINGCONTROLLER_AA_APP_LIGHTING_LOGIC_H
#define LIGHTINGCONTROLLER_AA_APP_LIGHTING_LOGIC_H

#include "lightingcontroller/aa/app/zonal_app.h"
#include "lightingcontroller/aa/port/bodylightseastzone.h"
#include "lightingcontroller/aa/port/bodylightssouthzone.h"
#include "lightingcontroller/aa/port/bodylightswestzone.h"
#include "lightingcontroller/aa/port/cabindooreastzone.h"
#include "lightingcontroller/aa/port/cabindoorwestzone.h"
#include "lightingcontroller/aa/port/cabinlighteastzone.h"
#include "lightingcontroller/aa/port/cabinlightwestzone.h"
#include "lightingcontroller/aa/port/rainlightsensoreastzone.h"

#include <chrono>
#include <cmath>
#include <string>

namespace lightingcontroller {
namespace aa {
namespace app {

namespace bcm = ::zonal::bcm;
using ::zonal::app::Bool;
using ::zonal::app::Clock;
using ::zonal::app::Command;
using ::zonal::app::OnOff;
using ::zonal::app::Output;
using ::zonal::app::ZoneInstance;

/// fn.exterior, AUTO: the low beam goes on below this exterior light intensity or from this rain
/// intensity, and off again above this exterior light intensity with the rain below this one (%).
constexpr float kAutoOnBelowPercent{20};
constexpr float kAutoOffAbovePercent{30};
constexpr unsigned kRainOnPercent{50};
constexpr unsigned kRainOffPercent{30};
/// fn.unlock: how long the welcome light stays on after an unlock.
constexpr std::chrono::seconds kWelcome{10};
/// fn.interior: how long the dome light stays on after the last door closed.
constexpr std::chrono::seconds kDomeAfterClose{10};

/// The ports of LightingController.
struct LightingPorts
{
    port::CabinDoorWestZone& doorWest;
    port::CabinDoorEastZone& doorEast;
    port::BodyLightsWestZone& lightsWest;
    port::BodyLightsEastZone& lightsEast;
    port::BodyLightsSouthZone& lightsSouth;
    port::RainLightSensorEastZone& sensor;
    port::CabinLightWestZone& cabinWest;
    port::CabinLightEastZone& cabinEast;
};

inline const char* Text(bcm::LightSwitchType value)
{
    switch (value)
    {
    case bcm::LightSwitchType::OFF:
        return "OFF";
    case bcm::LightSwitchType::POSITION:
        return "POSITION";
    case bcm::LightSwitchType::DAYTIME_RUNNING_LIGHTS:
        return "DAYTIME_RUNNING_LIGHTS";
    case bcm::LightSwitchType::AUTO:
        return "AUTO";
    case bcm::LightSwitchType::BEAM:
        return "BEAM";
    }
    return "?";
}

/// A percentage as the log writes it.
inline std::string Percent(float value)
{
    return std::to_string(static_cast<int>(std::lround(value))) + " %";
}

class LightingLogic
{
public:
    explicit LightingLogic(const LightingPorts& p)
        : m_log(::zonal::app::AppLog("LightingController decisions"))
        , m_doorWest(p.doorWest, "CabinDoor WestZone")
        , m_doorEast(p.doorEast, "CabinDoor EastZone")
        , m_lightsWest(p.lightsWest, "BodyLights WestZone")
        , m_lightsEast(p.lightsEast, "BodyLights EastZone")
        , m_lightsSouth(p.lightsSouth, "BodyLights SouthZone")
        , m_sensor(p.sensor, "RainLightSensor EastZone")
        , m_cabinWest(p.cabinWest, "CabinLight WestZone")
        , m_cabinEast(p.cabinEast, "CabinLight EastZone")
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        m_doorWest.Attach();
        m_doorEast.Attach();
        m_lightsWest.Attach();
        m_lightsEast.Attach();
        m_lightsSouth.Attach();
        m_sensor.Attach();
        m_cabinWest.Attach();
        m_cabinEast.Attach();
        m_log.LogInfo() << "LightingController: 8 zone instances, a decision every 100 ms";
    }

    /// One decision cycle. A decision waits for the first Status of each zone instance it needs and then
    /// uses the latest one, the last received while an instance is unavailable: a decision whose inputs
    /// stop arriving holds what it was while the others go on, so the low beam follows the light switch
    /// whatever the doors report (fn.exterior). A command goes only to an available instance.
    void Step(Clock::time_point now)
    {
        Observe(now);

        // the inputs
        const bool switchSeen = m_lightsWest.Received();
        const bcm::LightsStatus west = m_lightsWest.Latest();
        const bcm::LightSwitchType lightSwitch = west.LightSwitch;
        const bool sensorSeen = m_sensor.Received();
        const bcm::RainLightSensorStatus sensor = m_sensor.Latest();
        const unsigned rain = sensor.Raindetection.Intensity;
        const float light = sensor.Exterior.LightIntensity;
        const bool doorsSeen = m_doorWest.Received() && m_doorEast.Received();
        const bcm::CabinDoorStatus dw = m_doorWest.Latest();
        const bcm::CabinDoorStatus de = m_doorEast.Latest();
        const bool anyOpen = doorsSeen && (dw.Row1.IsOpen || dw.Row2.IsOpen || de.Row1.IsOpen || de.Row2.IsOpen);
        const bool allLocked =
            doorsSeen && dw.Row1.IsLocked && dw.Row2.IsLocked && de.Row1.IsLocked && de.Row2.IsLocked;
        const bool allUnlocked =
            doorsSeen && !dw.Row1.IsLocked && !dw.Row2.IsLocked && !de.Row1.IsLocked && !de.Row2.IsLocked;

        // fn.exterior: the low beam follows the light switch; in AUTO it needs the sensor too
        const bool exteriorSeen = switchSeen && ((lightSwitch != bcm::LightSwitchType::AUTO) || sensorSeen);
        if (exteriorSeen && (lightSwitch == bcm::LightSwitchType::AUTO))
        {
            if (!m_autoLow && ((light < kAutoOnBelowPercent) || (rain >= kRainOnPercent)))
            {
                m_autoLow = true;
            }
            else if (m_autoLow && (light > kAutoOffAbovePercent) && (rain < kRainOffPercent))
            {
                m_autoLow = false;
            }
        }
        else if (switchSeen)
        {
            m_autoLow = false;
        }
        const bool lowBeam = (lightSwitch == bcm::LightSwitchType::BEAM) ||
                             ((lightSwitch == bcm::LightSwitchType::AUTO) && m_autoLow);
        const bool highBeam = lowBeam && west.IsHighBeamSwitchOn;

        // fn.unlock: the welcome light after the doors were all locked and are all unlocked again
        if (allLocked)
        {
            m_lockedSeen = true;
        }
        else if (allUnlocked && m_lockedSeen)
        {
            m_lockedSeen = false;
            m_welcomeUntil = now + kWelcome;
            m_log.LogInfo() << "unlocked: welcome light, the parking and ambient lights on for 10 s";
        }
        const bool welcome = now < m_welcomeUntil;

        // the parking lights need the light switch unless the welcome light turns them on; the daytime
        // running lights need the doors unless the parking lights turn them off
        const bool parking =
            (exteriorSeen && ((lightSwitch == bcm::LightSwitchType::POSITION) || lowBeam)) || welcome;
        const bool parkingSeen = exteriorSeen || welcome;
        const bool licensePlate = lowBeam;
        const bool running = !allLocked && !parking;
        const bool runningSeen = parkingSeen && (parking || doorsSeen);

        // fn.interior: the dome light
        if (anyOpen)
        {
            m_domeUntil = now + kDomeAfterClose;
        }
        if (allLocked)
        {
            m_domeUntil = now;
        }
        const bool dome = anyOpen || (now < m_domeUntil);

        // the decisions, logged when they change
        std::string why = std::string("light switch ") + Text(lightSwitch);
        if (!m_lightsWest.Available())
        {
            why += " (last received)";
        }
        if (lightSwitch == bcm::LightSwitchType::AUTO)
        {
            why += ", exterior light " + Percent(light) + ", rain " + std::to_string(rain) + " %";
            if (!m_sensor.Available())
            {
                why += " (last received)";
            }
        }
        if (exteriorSeen)
        {
            Decide("low beam", m_lowBeam, lowBeam, why);
            Decide("high beam", m_highBeam, highBeam,
                   std::string("high beam switch ") + OnOff(west.IsHighBeamSwitchOn));
        }
        if (parkingSeen)
        {
            Decide("parking lights", m_parking, parking, welcome ? "welcome light" : why);
        }
        if (exteriorSeen)
        {
            Decide("license plate light", m_licensePlate, licensePlate, "with the low beam");
        }
        if (runningSeen)
        {
            Decide("daytime running lights", m_running, running,
                   allLocked ? "the vehicle is locked"
                             : (parking ? "the parking lights are on" : "the vehicle is in use"));
        }
        if (doorsSeen)
        {
            Decide("ambient lights", m_ambient, welcome, "welcome light");
            Decide("dome light", m_dome, dome,
                   anyOpen ? "a door is open"
                           : (allLocked ? "the vehicle is locked" : "10 s after the last door closed"));
        }

        // the commands, sent when a decided state changes; a state not decided yet sends nothing
        const Exterior exterior{exteriorSeen, lowBeam, highBeam, parkingSeen, parking, runningSeen, running};
        Lamps(m_lightsWest, m_westLamps, exterior, now);
        Lamps(m_lightsEast, m_eastLamps, exterior, now);
        const bcm::LightsStatus south = m_lightsSouth.Latest();
        if (parkingSeen)
        {
            m_southParking.Drive(m_lightsSouth.Available(), south.Parking.IsOn, parking, now, [this](bool on) {
                Command(m_log, m_lightsSouth, std::string("SetParkingIsOn(") + Bool(on) + ")",
                        [on](auto& p) { return p.RequestSetParkingIsOn(on); });
            });
        }
        if (exteriorSeen)
        {
            m_southLicensePlate.Drive(m_lightsSouth.Available(), south.LicensePlate.IsOn, licensePlate, now,
                                      [this](bool on) {
                                          Command(m_log, m_lightsSouth,
                                                  std::string("SetLicensePlateIsOn(") + Bool(on) + ")",
                                                  [on](auto& p) { return p.RequestSetLicensePlateIsOn(on); });
                                      });
        }
        if (doorsSeen)
        {
            Ambient(m_cabinWest, m_westAmbient1, m_westAmbient2, welcome, now);
            Ambient(m_cabinEast, m_eastAmbient1, m_eastAmbient2, welcome, now);
            m_domeOutput.Drive(m_cabinEast.Available(), m_cabinEast.Latest().IsDomeOn, dome, now, [this](bool on) {
                Command(m_log, m_cabinEast, std::string("SetIsDomeOn(") + Bool(on) + ")",
                        [on](auto& p) { return p.RequestSetIsDomeOn(on); });
            });
        }
    }

private:
    /// The lamps of a front lamp unit (West or East).
    struct FrontLamps
    {
        Output<bool> low;
        Output<bool> high;
        Output<bool> running;
        Output<bool> parking;
    };

    /// The front lamp decisions of a cycle; a state whose flag is false is not decided yet.
    struct Exterior
    {
        bool beamSeen;
        bool low;
        bool high;
        bool parkingSeen;
        bool parking;
        bool runningSeen;
        bool running;
    };

    void Observe(Clock::time_point now)
    {
        m_doorWest.Poll();
        m_doorEast.Poll();
        m_lightsWest.Poll();
        m_lightsEast.Poll();
        m_lightsSouth.Poll();
        m_sensor.Poll();
        m_cabinWest.Poll();
        m_cabinEast.Poll();
        m_doorWest.Track(m_log, now);
        m_doorEast.Track(m_log, now);
        m_lightsWest.Track(m_log, now);
        m_lightsEast.Track(m_log, now);
        m_lightsSouth.Track(m_log, now);
        m_sensor.Track(m_log, now);
        m_cabinWest.Track(m_log, now);
        m_cabinEast.Track(m_log, now);
    }

    void Decide(const char* what, bool& state, bool decided, const std::string& why)
    {
        if (decided != state)
        {
            state = decided;
            m_log.LogInfo() << (std::string(what) + " " + OnOff(decided) + ": " + why).c_str();
        }
    }

    template <typename Lights>
    void Lamps(Lights& lights, FrontLamps& lamps, const Exterior& e, Clock::time_point now)
    {
        const bool available = lights.Available();
        const bcm::LightsStatus s = lights.Latest();
        if (e.beamSeen)
        {
            lamps.low.Drive(available, s.Beam.Low.IsOn, e.low, now, [this, &lights](bool on) {
                Command(m_log, lights, std::string("SetBeamIsOn(LOW, ") + Bool(on) + ")",
                        [on](auto& p) { return p.RequestSetBeamIsOn(bcm::BeamType::LOW, on); });
            });
            lamps.high.Drive(available, s.Beam.High.IsOn, e.high, now, [this, &lights](bool on) {
                Command(m_log, lights, std::string("SetBeamIsOn(HIGH, ") + Bool(on) + ")",
                        [on](auto& p) { return p.RequestSetBeamIsOn(bcm::BeamType::HIGH, on); });
            });
        }
        if (e.runningSeen)
        {
            lamps.running.Drive(available, s.Running.IsOn, e.running, now, [this, &lights](bool on) {
                Command(m_log, lights, std::string("SetRunningIsOn(") + Bool(on) + ")",
                        [on](auto& p) { return p.RequestSetRunningIsOn(on); });
            });
        }
        if (e.parkingSeen)
        {
            lamps.parking.Drive(available, s.Parking.IsOn, e.parking, now, [this, &lights](bool on) {
                Command(m_log, lights, std::string("SetParkingIsOn(") + Bool(on) + ")",
                        [on](auto& p) { return p.RequestSetParkingIsOn(on); });
            });
        }
    }

    template <typename Cabin>
    void Ambient(Cabin& cabin, Output<bool>& row1, Output<bool>& row2, bool on, Clock::time_point now)
    {
        const bool available = cabin.Available();
        const bcm::CabinLightStatus s = cabin.Latest();
        row1.Drive(available, s.AmbientLight.Row1.IsLightOn, on, now, [this, &cabin](bool value) {
            Command(m_log, cabin, std::string("SetAmbientLightIsLightOn(ROW1, ") + Bool(value) + ")",
                    [value](auto& p) { return p.RequestSetAmbientLightIsLightOn(bcm::AmbientLightRowType::ROW1, value); });
        });
        row2.Drive(available, s.AmbientLight.Row2.IsLightOn, on, now, [this, &cabin](bool value) {
            Command(m_log, cabin, std::string("SetAmbientLightIsLightOn(ROW2, ") + Bool(value) + ")",
                    [value](auto& p) { return p.RequestSetAmbientLightIsLightOn(bcm::AmbientLightRowType::ROW2, value); });
        });
    }

    ara::log::Logger& m_log;
    ZoneInstance<port::CabinDoorWestZone, bcm::CabinDoorStatus> m_doorWest;
    ZoneInstance<port::CabinDoorEastZone, bcm::CabinDoorStatus> m_doorEast;
    ZoneInstance<port::BodyLightsWestZone, bcm::LightsStatus> m_lightsWest;
    ZoneInstance<port::BodyLightsEastZone, bcm::LightsStatus> m_lightsEast;
    ZoneInstance<port::BodyLightsSouthZone, bcm::LightsStatus> m_lightsSouth;
    ZoneInstance<port::RainLightSensorEastZone, bcm::RainLightSensorStatus> m_sensor;
    ZoneInstance<port::CabinLightWestZone, bcm::CabinLightStatus> m_cabinWest;
    ZoneInstance<port::CabinLightEastZone, bcm::CabinLightStatus> m_cabinEast;

    bool m_autoLow{false};
    bool m_lockedSeen{false};
    Clock::time_point m_welcomeUntil{};
    Clock::time_point m_domeUntil{};

    bool m_lowBeam{false};
    bool m_highBeam{false};
    bool m_parking{false};
    bool m_licensePlate{false};
    bool m_running{false};
    bool m_ambient{false};
    bool m_dome{false};

    FrontLamps m_westLamps;
    FrontLamps m_eastLamps;
    Output<bool> m_southParking;
    Output<bool> m_southLicensePlate;
    Output<bool> m_westAmbient1;
    Output<bool> m_westAmbient2;
    Output<bool> m_eastAmbient1;
    Output<bool> m_eastAmbient2;
    Output<bool> m_domeOutput;
};

} // namespace app
} // namespace aa
} // namespace lightingcontroller

#endif // LIGHTINGCONTROLLER_AA_APP_LIGHTING_LOGIC_H
