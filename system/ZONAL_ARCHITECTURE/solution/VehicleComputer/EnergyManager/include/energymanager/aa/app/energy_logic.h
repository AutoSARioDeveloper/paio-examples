///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the energy management of EnergyManager (vc.energy, fn.hv, fn.charge).
///
///   drive     1 s after the driver door closed, the high voltage goes ON (the driver started the
///             vehicle); 1 s after both drive units left TORQUE_CONTROL it goes OFF (the driver left)
///   flap      5 s after the high voltage went OFF after a drive, the charging flap opens
///   charge    a charging cable plugged in while the flap is open: the cable is locked, the charge
///             limit set to 80 %, the high voltage ON and, once it is ON, charging starts; at the limit
///             (CHARGE_END) charging stops and the high voltage goes OFF
///   return    1 s after the doors were unlocked, a locked cable no longer charging is unlocked; 1 s
///             after the cable was unplugged, the flap closes
///   battery   the nominal voltage, the capacity and the maximum voltage are read once; the state of
///             charge, the current and the high voltage state are logged every 5 s
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef ENERGYMANAGER_AA_APP_ENERGY_LOGIC_H
#define ENERGYMANAGER_AA_APP_ENERGY_LOGIC_H

#include "energymanager/aa/app/zonal_app.h"
#include "energymanager/aa/port/batterychargingeastzone.h"
#include "energymanager/aa/port/cabindooreastzone.h"
#include "energymanager/aa/port/cabindoorwestzone.h"
#include "energymanager/aa/port/drivemotorsouthzone.h"
#include "energymanager/aa/port/drivemotorwestzone.h"
#include "energymanager/aa/port/tractionbatteryeastzone.h"

#include <chrono>
#include <cstdint>
#include <string>

namespace energymanager {
namespace aa {
namespace app {

namespace bcm = ::zonal::bcm;
namespace vehicle = ::zonal::vehicle;
using ::zonal::app::Bool;
using ::zonal::app::Clock;
using ::zonal::app::Command;
using ::zonal::app::ZoneInstance;

/// fn.hv: the high voltage goes on this long after the driver door closed, off this long after the drive
/// units left TORQUE_CONTROL.
constexpr std::chrono::seconds kHighVoltageOnAfterDoorClose{1};
constexpr std::chrono::seconds kHighVoltageOffAfterPark{1};
/// fn.charge: the flap opens this long after the high voltage went off after a drive; the charge limit.
constexpr std::chrono::seconds kFlapOpenAfterHighVoltageOff{5};
constexpr std::uint8_t kChargeLimitPercent = 80U;
/// fn.charge: the cable is unlocked this long after the doors were unlocked, the flap closes this long
/// after the cable was unplugged.
constexpr std::chrono::seconds kCableUnlockAfterUnlock{1};
constexpr std::chrono::seconds kFlapCloseAfterUnplug{1};
/// How often the application logs the battery.
constexpr std::chrono::seconds kBatteryLogPeriod{5};

/// The ports of EnergyManager.
struct EnergyPorts
{
    port::TractionBatteryEastZone& battery;
    port::BatteryChargingEastZone& charging;
    port::DriveMotorWestZone& front;
    port::DriveMotorSouthZone& rear;
    port::CabinDoorWestZone& doorWest;
    port::CabinDoorEastZone& doorEast;
};

inline const char* Text(vehicle::HighVoltageStatusType value)
{
    switch (value)
    {
    case vehicle::HighVoltageStatusType::INIT:
        return "INIT";
    case vehicle::HighVoltageStatusType::OFF:
        return "OFF";
    case vehicle::HighVoltageStatusType::ON:
        return "ON";
    case vehicle::HighVoltageStatusType::SAFE_OFF:
        return "SAFE_OFF";
    case vehicle::HighVoltageStatusType::PRE_ON:
        return "PRE_ON";
    case vehicle::HighVoltageStatusType::PRE_OFF:
        return "PRE_OFF";
    case vehicle::HighVoltageStatusType::INVALID:
        return "INVALID";
    }
    return "?";
}

inline const char* Text(vehicle::ChargingIndicatorType value)
{
    switch (value)
    {
    case vehicle::ChargingIndicatorType::STOP:
        return "STOP";
    case vehicle::ChargingIndicatorType::NO_CONNECT:
        return "NO_CONNECT";
    case vehicle::ChargingIndicatorType::SEMI_CONNECT:
        return "SEMI_CONNECT";
    case vehicle::ChargingIndicatorType::FULL_CONNECT:
        return "FULL_CONNECT";
    case vehicle::ChargingIndicatorType::PREPARE:
        return "PREPARE";
    case vehicle::ChargingIndicatorType::SLOW_CHARGING:
        return "SLOW_CHARGING";
    case vehicle::ChargingIndicatorType::FAST_CHARGING:
        return "FAST_CHARGING";
    case vehicle::ChargingIndicatorType::CHARGE_END:
        return "CHARGE_END";
    case vehicle::ChargingIndicatorType::ENDING:
        return "ENDING";
    case vehicle::ChargingIndicatorType::FAILURE:
        return "FAILURE";
    case vehicle::ChargingIndicatorType::INVALID:
        return "INVALID";
    }
    return "?";
}

class EnergyLogic
{
public:
    explicit EnergyLogic(const EnergyPorts& p)
        : m_log(::zonal::app::AppLog("EnergyManager decisions"))
        , m_battery(p.battery, "TractionBattery EastZone")
        , m_charging(p.charging, "BatteryCharging EastZone")
        , m_front(p.front, "DriveMotor WestZone")
        , m_rear(p.rear, "DriveMotor SouthZone")
        , m_doorWest(p.doorWest, "CabinDoor WestZone")
        , m_doorEast(p.doorEast, "CabinDoor EastZone")
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        m_battery.Attach();
        m_charging.Attach();
        m_front.Attach();
        m_rear.Attach();
        m_doorWest.Attach();
        m_doorEast.Attach();
        m_log.LogInfo() << "EnergyManager: 6 zone instances, a decision every 100 ms";
    }

    /// One decision cycle.
    void Step(Clock::time_point now)
    {
        Observe(now);
        if (!(m_battery.Received() && m_charging.Received() && m_front.Received() && m_rear.Received() &&
              m_doorWest.Received() && m_doorEast.Received()))
        {
            return;
        }
        const vehicle::TractionBatteryStatus battery = m_battery.Latest();
        const vehicle::BatteryChargingStatus charging = m_charging.Latest();
        const bcm::CabinDoorStatus doorWest = m_doorWest.Latest();
        const bcm::CabinDoorStatus doorEast = m_doorEast.Latest();
        const bool driving = (m_front.Latest().Mode == vehicle::MotorModeType::TORQUE_CONTROL) ||
                             (m_rear.Latest().Mode == vehicle::MotorModeType::TORQUE_CONTROL);
        const bool highVoltage = battery.HighVoltageStatus == vehicle::HighVoltageStatusType::ON;
        const bool highVoltageOff = battery.HighVoltageStatus == vehicle::HighVoltageStatusType::OFF;
        const bool locked = doorWest.Row1.IsLocked && doorWest.Row2.IsLocked && doorEast.Row1.IsLocked &&
                            doorEast.Row2.IsLocked;
        const bool cable = charging.Port.IsChargingCableConnected;

        ReadAttributes();
        LogChanges(now, battery, charging);

        // fn.hv: the driver started the vehicle (the driver door closed)
        const bool driverDoorOpen = doorWest.Row1.IsOpen;
        if (m_driverDoorOpen && !driverDoorOpen)
        {
            m_driverDoorClosedAt = now;
            m_startPending = true;
        }
        m_driverDoorOpen = driverDoorOpen;
        if (m_startPending && ((now - m_driverDoorClosedAt) >= kHighVoltageOnAfterDoorClose))
        {
            m_startPending = false;
            if (highVoltageOff && !cable)
            {
                m_log.LogInfo() << "the driver started the vehicle: high voltage ON";
                SetHighVoltage(true);
                m_drive = true;
            }
        }

        // fn.hv: the driver left (the drive units left TORQUE_CONTROL)
        if (m_driving && !driving)
        {
            m_parkedAt = now;
            m_parkPending = true;
        }
        m_driving = driving;
        if (m_parkPending && ((now - m_parkedAt) >= kHighVoltageOffAfterPark))
        {
            m_parkPending = false;
            if (m_drive && !driving)
            {
                m_log.LogInfo() << "the vehicle is parked: high voltage OFF";
                SetHighVoltage(false);
                m_drive = false;
                m_flapPending = true;
                m_flapAt = now + kFlapOpenAfterHighVoltageOff;
            }
        }

        // fn.charge: the driver asks to charge
        if (m_flapPending && now >= m_flapAt)
        {
            m_flapPending = false;
            m_log.LogInfo() << "the driver asks to charge: the charging flap opens";
            Command(m_log, m_charging, "SetIsFlapOpen(true)", [](auto& port) { return port.RequestSetIsFlapOpen(true); });
        }

        // fn.charge: a cable plugged in
        if (cable && !m_cable)
        {
            m_log.LogInfo() << "a charging cable is plugged in: lock it, charge limit 80 %, high voltage ON";
            Command(m_log, m_charging, "SetIsChargingCableLocked(true)",
                    [](auto& port) { return port.RequestSetIsChargingCableLocked(true); });
            Command(m_log, m_charging, "SetChargeLimit(80)",
                    [](auto& port) { return port.RequestSetChargeLimit(kChargeLimitPercent); });
            if (!highVoltage)
            {
                SetHighVoltage(true);
            }
            m_charge = Charge::kWaitHighVoltage;
        }
        if (!cable && m_cable)
        {
            m_log.LogInfo() << "the charging cable is unplugged";
            m_charge = Charge::kNone;
            m_flapClosePending = true;
            m_flapCloseAt = now + kFlapCloseAfterUnplug;
        }
        m_cable = cable;
        if (m_charge == Charge::kWaitHighVoltage && highVoltage)
        {
            Command(m_log, m_charging, "SetStartStopCharging(START)", [](auto& port) {
                return port.RequestSetStartStopCharging(vehicle::StartStopChargingType::START);
            });
            m_charge = Charge::kCharging;
        }
        if (m_charge == Charge::kCharging && charging.Indicator == vehicle::ChargingIndicatorType::CHARGE_END)
        {
            m_log.LogInfo() << ("charge limit reached at " + std::to_string(static_cast<int>(battery.StateOfCharge)) +
                                " %: charging stops, high voltage OFF")
                                   .c_str();
            Command(m_log, m_charging, "SetStartStopCharging(STOP)", [](auto& port) {
                return port.RequestSetStartStopCharging(vehicle::StartStopChargingType::STOP);
            });
            SetHighVoltage(false);
            m_charge = Charge::kDone;
        }

        // fn.charge: the driver returns (the doors unlocked)
        if (m_locked && !locked)
        {
            m_unlockedAt = now;
            m_unlockPending = true;
        }
        m_locked = locked;
        if (m_unlockPending && ((now - m_unlockedAt) >= kCableUnlockAfterUnlock))
        {
            m_unlockPending = false;
            if (charging.Port.IsChargingCableLocked && m_charge != Charge::kCharging && m_charge != Charge::kWaitHighVoltage)
            {
                m_log.LogInfo() << "the driver returns: the charging cable is unlocked";
                Command(m_log, m_charging, "SetIsChargingCableLocked(false)",
                        [](auto& port) { return port.RequestSetIsChargingCableLocked(false); });
            }
        }
        if (m_flapClosePending && now >= m_flapCloseAt)
        {
            m_flapClosePending = false;
            m_log.LogInfo() << "the charging flap closes";
            Command(m_log, m_charging, "SetIsFlapOpen(false)", [](auto& port) { return port.RequestSetIsFlapOpen(false); });
        }
    }

private:
    enum class Charge
    {
        kNone,
        kWaitHighVoltage,
        kCharging,
        kDone
    };

    void Observe(Clock::time_point now)
    {
        m_battery.Poll();
        m_charging.Poll();
        m_front.Poll();
        m_rear.Poll();
        m_doorWest.Poll();
        m_doorEast.Poll();
        m_battery.Track(m_log, now);
        m_charging.Track(m_log, now);
        m_front.Track(m_log, now);
        m_rear.Track(m_log, now);
        m_doorWest.Track(m_log, now);
        m_doorEast.Track(m_log, now);
    }

    void SetHighVoltage(bool on)
    {
        Command(m_log, m_battery, std::string("SetHighVoltage(") + Bool(on) + ")",
                [on](auto& port) { return port.RequestSetHighVoltage(on); });
    }

    /// The battery's attributes, read once (fields with a getter only).
    void ReadAttributes()
    {
        if (m_attributesRead || !m_battery.Available())
        {
            return;
        }
        m_attributesRead = true;
        auto& port = m_battery.Target();
        auto nominal = port.GetFieldNominalVoltage();
        auto capacity = port.GetFieldGrossCapacity();
        auto maximum = port.GetFieldMaxVoltage();
        std::string line = "traction battery:";
        if (nominal.wait_for(::zonal::app::kAnswerTimeout) == ara::core::future_status::ready)
        {
            auto r = nominal.GetResult();
            line += r.HasValue() ? (" nominal " + std::to_string(static_cast<int>(r.Value())) + " V") : " nominal ?";
        }
        if (capacity.wait_for(::zonal::app::kAnswerTimeout) == ara::core::future_status::ready)
        {
            auto r = capacity.GetResult();
            line += r.HasValue() ? (", capacity " + std::to_string(static_cast<int>(r.Value())) + " kWh") : ", capacity ?";
        }
        if (maximum.wait_for(::zonal::app::kAnswerTimeout) == ara::core::future_status::ready)
        {
            auto r = maximum.GetResult();
            line += r.HasValue() ? (", maximum " + std::to_string(static_cast<int>(r.Value())) + " V") : ", maximum ?";
        }
        m_log.LogInfo() << line.c_str();
    }

    /// The high voltage state and the charging indication on every change, the battery every 5 s.
    void LogChanges(Clock::time_point now, const vehicle::TractionBatteryStatus& battery,
                    const vehicle::BatteryChargingStatus& charging)
    {
        if (!m_seen || battery.HighVoltageStatus != m_lastHighVoltage)
        {
            m_log.LogInfo() << (std::string("high voltage ") + Text(battery.HighVoltageStatus)).c_str();
            m_lastHighVoltage = battery.HighVoltageStatus;
        }
        if (!m_seen || charging.Indicator != m_lastIndicator)
        {
            m_log.LogInfo() << (std::string("charging ") + Text(charging.Indicator) + ", flap " +
                                (charging.Port.IsFlapOpen ? "open" : "closed") + ", cable " +
                                (charging.Port.IsChargingCableConnected ? "plugged" : "unplugged"))
                                   .c_str();
            m_lastIndicator = charging.Indicator;
        }
        m_seen = true;
        if ((now - m_lastBatteryLog) >= kBatteryLogPeriod)
        {
            m_lastBatteryLog = now;
            m_log.LogInfo() << ("battery: SOC " + std::to_string(static_cast<int>(battery.StateOfCharge)) + " %, " +
                                std::to_string(static_cast<int>(battery.CurrentVoltage)) + " V, " +
                                std::to_string(static_cast<int>(battery.CurrentCurrent)) + " A, high voltage " +
                                Text(battery.HighVoltageStatus))
                                   .c_str();
        }
    }

    ara::log::Logger& m_log;
    ZoneInstance<port::TractionBatteryEastZone, vehicle::TractionBatteryStatus> m_battery;
    ZoneInstance<port::BatteryChargingEastZone, vehicle::BatteryChargingStatus> m_charging;
    ZoneInstance<port::DriveMotorWestZone, vehicle::DriveMotorStatus> m_front;
    ZoneInstance<port::DriveMotorSouthZone, vehicle::DriveMotorStatus> m_rear;
    ZoneInstance<port::CabinDoorWestZone, bcm::CabinDoorStatus> m_doorWest;
    ZoneInstance<port::CabinDoorEastZone, bcm::CabinDoorStatus> m_doorEast;

    bool m_attributesRead{false};
    bool m_seen{false};
    vehicle::HighVoltageStatusType m_lastHighVoltage{vehicle::HighVoltageStatusType::INIT};
    vehicle::ChargingIndicatorType m_lastIndicator{vehicle::ChargingIndicatorType::STOP};
    Clock::time_point m_lastBatteryLog{};
    bool m_driverDoorOpen{false};
    bool m_startPending{false};
    Clock::time_point m_driverDoorClosedAt{};
    bool m_driving{false};
    bool m_drive{false};
    bool m_parkPending{false};
    Clock::time_point m_parkedAt{};
    bool m_flapPending{false};
    Clock::time_point m_flapAt{};
    bool m_cable{false};
    Charge m_charge{Charge::kNone};
    bool m_flapClosePending{false};
    Clock::time_point m_flapCloseAt{};
    bool m_locked{false};
    bool m_unlockPending{false};
    Clock::time_point m_unlockedAt{};
};

} // namespace app
} // namespace aa
} // namespace energymanager

#endif // ENERGYMANAGER_AA_APP_ENERGY_LOGIC_H
