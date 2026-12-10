///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the vehicle motion control of VehicleMotionController (vc.motion,
/// fn.drive, fn.regen, fn.tcs, fn.lane, fn.park).
///
///   ready     the high voltage came ON, is ON for 1.5 s and no charging cable is plugged in: both
///             drive units go to TORQUE_CONTROL and the parking brake releases (once per high voltage
///             ON, so a parked vehicle whose high voltage is still on stays parked)
///   drive     the driver's demand follows the measured vehicle speed (the force the vehicle needs to
///             accelerate and to roll), split 40 % front, 60 % rear; the brake pedal adds a
///             regenerative torque; while the traction control is engaged the rear torque is halved;
///             every torque is held inside the limits the drive unit reports
///   lane      5 s after the vehicle began to cruise, a lane keeping overlay torque of 1.5 Nm for 3 s,
///             once per drive
///   park      the vehicle stood still for 1 s after driving: both drive units go to HV_STANDBY and the
///             parking brake is applied
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef VEHICLEMOTIONCONTROLLER_AA_APP_MOTION_LOGIC_H
#define VEHICLEMOTIONCONTROLLER_AA_APP_MOTION_LOGIC_H

#include "vehiclemotioncontroller/aa/app/zonal_app.h"
#include "vehiclemotioncontroller/aa/port/batterychargingeastzone.h"
#include "vehiclemotioncontroller/aa/port/brakesystemwestzone.h"
#include "vehiclemotioncontroller/aa/port/drivemotorsouthzone.h"
#include "vehiclemotioncontroller/aa/port/drivemotorwestzone.h"
#include "vehiclemotioncontroller/aa/port/parkingbrakesouthzone.h"
#include "vehiclemotioncontroller/aa/port/steeringsystemwestzone.h"
#include "vehiclemotioncontroller/aa/port/tractionbatteryeastzone.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

namespace vehiclemotioncontroller {
namespace aa {
namespace app {

namespace vehicle = ::zonal::vehicle;
using ::zonal::app::Clock;
using ::zonal::app::Command;
using ::zonal::app::ZoneInstance;

/// fn.drive: the vehicle (mass, wheel radius, gear ratio, rolling resistance, aerodynamic drag,
/// drivetrain efficiency) and the torque split of the two drive units.
constexpr float kMassKg = 2100.0F;
constexpr float kWheelRadiusM = 0.35F;
constexpr float kGearRatio = 9.0F;
constexpr float kRollingN = 200.0F;
constexpr float kDragNPerMps2 = 0.3F;
constexpr float kEfficiency = 0.9F;
constexpr float kFrontShare = 0.4F;
/// fn.regen: regenerative torque per percent of brake pedal (both motors together).
constexpr float kRegenNmPerPedalPercent = 4.0F;
/// fn.tcs: the rear torque while the traction control is engaged.
constexpr float kTcsRearFactor = 0.5F;
/// fn.drive: the drive units get ready this long after the high voltage is ON.
constexpr std::chrono::milliseconds kReadyAfterHighVoltage{1500};
/// fn.lane: the overlay torque, when it starts after cruising began, and for how long.
constexpr float kLaneOverlayNm = 1.5F;
constexpr float kCruiseFromKmh = 59.0F;
constexpr std::chrono::seconds kLaneAfterCruise{5};
constexpr std::chrono::seconds kLaneFor{3};
/// fn.park: the vehicle is parked once it stood still this long after driving.
constexpr std::chrono::seconds kParkAfterStandstill{1};
/// A torque command goes out when it moved by this much since the last one, and at least once a second.
constexpr float kTorqueStepNm = 1.0F;
constexpr std::chrono::seconds kTorqueRefresh{1};
/// How often the application logs the drive (the speed, the torques, the battery).
constexpr std::chrono::seconds kDriveLogPeriod{2};

/// The ports of VehicleMotionController.
struct MotionPorts
{
    port::DriveMotorWestZone& front;
    port::DriveMotorSouthZone& rear;
    port::TractionBatteryEastZone& battery;
    port::BatteryChargingEastZone& charging;
    port::SteeringSystemWestZone& steering;
    port::BrakeSystemWestZone& brake;
    port::ParkingBrakeSouthZone& parkingBrake;
};

inline const char* Text(vehicle::MotorModeType mode)
{
    switch (mode)
    {
    case vehicle::MotorModeType::NOT_INITIALIZED:
        return "NOT_INITIALIZED";
    case vehicle::MotorModeType::STANDBY:
        return "STANDBY";
    case vehicle::MotorModeType::HV_STANDBY:
        return "HV_STANDBY";
    case vehicle::MotorModeType::TORQUE_CONTROL:
        return "TORQUE_CONTROL";
    case vehicle::MotorModeType::SHUT_DOWN:
        return "SHUT_DOWN";
    default:
        return "OTHER";
    }
}

class MotionLogic
{
public:
    explicit MotionLogic(const MotionPorts& p)
        : m_log(::zonal::app::AppLog("VehicleMotionController decisions"))
        , m_front(p.front, "DriveMotor WestZone")
        , m_rear(p.rear, "DriveMotor SouthZone")
        , m_battery(p.battery, "TractionBattery EastZone")
        , m_charging(p.charging, "BatteryCharging EastZone")
        , m_steering(p.steering, "SteeringSystem WestZone")
        , m_brake(p.brake, "BrakeSystem WestZone")
        , m_parkingBrake(p.parkingBrake, "ParkingBrake SouthZone")
    {
    }

    /// Registers the status handlers of every port (Initialize).
    void Attach()
    {
        m_front.Attach();
        m_rear.Attach();
        m_battery.Attach();
        m_charging.Attach();
        m_steering.Attach();
        m_brake.Attach();
        m_parkingBrake.Attach();
        m_log.LogInfo() << "VehicleMotionController: 7 zone instances, a decision every 100 ms";
    }

    /// One decision cycle.
    void Step(Clock::time_point now)
    {
        Observe(now);
        if (!(m_front.Received() && m_rear.Received() && m_battery.Received() && m_charging.Received() &&
              m_brake.Received() && m_parkingBrake.Received() && m_steering.Received()))
        {
            return;
        }
        const vehicle::TractionBatteryStatus battery = m_battery.Latest();
        const vehicle::BatteryChargingStatus charging = m_charging.Latest();
        const vehicle::BrakeSystemStatus brake = m_brake.Latest();
        const bool highVoltage = battery.HighVoltageStatus == vehicle::HighVoltageStatusType::ON;

        if (highVoltage && !m_highVoltage)
        {
            m_highVoltageSince = now;
            m_readyArmed = true;
        }
        m_highVoltage = highVoltage;

        switch (m_phase)
        {
        case Phase::kParked:
            if (m_readyArmed && highVoltage && ((now - m_highVoltageSince) >= kReadyAfterHighVoltage))
            {
                if (charging.Port.IsChargingCableConnected)
                {
                    break;
                }
                m_log.LogInfo() << "high voltage ON and no charging cable: the drive units go to TORQUE_CONTROL, "
                                   "the parking brake releases";
                SetMode(vehicle::MotorModeType::TORQUE_CONTROL);
                Command(m_log, m_parkingBrake, "SetIsEngaged(false)",
                        [](auto& port) { return port.RequestSetIsEngaged(false); });
                m_phase = Phase::kReady;
                m_readyArmed = false;
                m_moved = false;
                m_laneDone = false;
                m_cruising = false;
                m_lastSpeed = brake.VehicleSpeed;
                m_lastSpeedAt = now;
            }
            break;
        case Phase::kReady:
            Drive(now, battery, brake);
            break;
        }
    }

private:
    enum class Phase
    {
        kParked,
        kReady
    };

    void Observe(Clock::time_point now)
    {
        m_front.Poll();
        m_rear.Poll();
        m_battery.Poll();
        m_charging.Poll();
        m_steering.Poll();
        m_brake.Poll();
        m_parkingBrake.Poll();
        m_front.Track(m_log, now);
        m_rear.Track(m_log, now);
        m_battery.Track(m_log, now);
        m_charging.Track(m_log, now);
        m_steering.Track(m_log, now);
        m_brake.Track(m_log, now);
        m_parkingBrake.Track(m_log, now);
    }

    void SetMode(vehicle::MotorModeType mode)
    {
        const std::string what = std::string("SetMode(") + Text(mode) + ")";
        Command(m_log, m_front, what, [mode](auto& port) { return port.RequestSetMode(mode); });
        Command(m_log, m_rear, what, [mode](auto& port) { return port.RequestSetMode(mode); });
    }

    /// fn.drive, fn.regen, fn.tcs, fn.lane, fn.park: one cycle of the drive.
    void Drive(Clock::time_point now, const vehicle::TractionBatteryStatus& battery, const vehicle::BrakeSystemStatus& brake)
    {
        const vehicle::DriveMotorStatus front = m_front.Latest();
        const vehicle::DriveMotorStatus rear = m_rear.Latest();
        const float speedKmh = brake.VehicleSpeed;
        const float speed = speedKmh / 3.6F;

        // the acceleration the driver asks for, from the vehicle speed the brake system measures (its
        // status comes at least every 200 ms)
        if (speedKmh != m_lastSpeed)
        {
            const float dt = std::chrono::duration<float>(now - m_lastSpeedAt).count();
            if (dt > 0.05F)
            {
                m_acceleration = ((speedKmh - m_lastSpeed) / 3.6F) / dt;
            }
            m_lastSpeed = speedKmh;
            m_lastSpeedAt = now;
        }
        else if ((now - m_lastSpeedAt) > std::chrono::milliseconds{500})
        {
            m_acceleration = 0.0F;
        }

        // fn.drive: the force at the wheels, positive while the vehicle accelerates or rolls; braking is
        // the driver's pedal (fn.regen)
        float force = 0.0F;
        if (speed > 0.1F)
        {
            force = (kMassKg * std::max(m_acceleration, 0.0F)) + kRollingN + (kDragNPerMps2 * speed * speed);
        }
        float demand = (force * kWheelRadiusM) / (kGearRatio * kEfficiency);
        if (brake.PedalPosition > 0U)
        {
            demand = -kRegenNmPerPedalPercent * static_cast<float>(brake.PedalPosition);
        }
        // the battery limits: the power both motors may take or give back
        const float omega = std::max(std::fabs(static_cast<float>(front.Speed)), 1.0F) * 0.10472F;
        if (demand > 0.0F && battery.MaxDischargePower > 0.0F)
        {
            demand = std::min(demand, battery.MaxDischargePower / (omega * 2.0F));
        }
        if (demand < 0.0F && battery.MaxChargePower > 0.0F)
        {
            demand = std::max(demand, -battery.MaxChargePower / (omega * 2.0F));
        }
        float frontTorque = demand * kFrontShare;
        float rearTorque = demand * (1.0F - kFrontShare);
        if (brake.Tcs.IsEngaged && rearTorque > 0.0F)
        {
            rearTorque *= kTcsRearFactor;
        }
        if (brake.Tcs.IsEngaged != m_tcs)
        {
            m_tcs = brake.Tcs.IsEngaged;
            m_log.LogInfo() << (m_tcs ? "traction control engaged: the rear torque is halved"
                                      : "traction control released: the rear torque is restored");
        }
        frontTorque = Limit(frontTorque, front);
        rearTorque = Limit(rearTorque, rear);
        SendTorque(now, frontTorque, rearTorque);

        if (speedKmh > 1.0F)
        {
            m_moved = true;
        }
        Lane(now, speedKmh);
        if ((now - m_lastDriveLog) >= kDriveLogPeriod && m_moved)
        {
            m_lastDriveLog = now;
            m_log.LogInfo() << ("drive: speed " + std::to_string(static_cast<int>(speedKmh)) + " km/h, torque front " +
                                std::to_string(static_cast<int>(frontTorque)) + " Nm (motor " +
                                std::to_string(static_cast<int>(front.Torque)) + "), rear " +
                                std::to_string(static_cast<int>(rearTorque)) + " Nm (motor " +
                                std::to_string(static_cast<int>(rear.Torque)) + "), battery " +
                                std::to_string(static_cast<int>(battery.CurrentCurrent)) + " A, SOC " +
                                std::to_string(battery.StateOfCharge) + " %")
                                   .c_str();
        }

        // fn.park: stood still after driving
        if (m_moved && speedKmh < 0.5F)
        {
            if (!m_standing)
            {
                m_standing = true;
                m_standingSince = now;
            }
            else if ((now - m_standingSince) >= kParkAfterStandstill)
            {
                m_log.LogInfo() << "the vehicle stands still: the drive units go to HV_STANDBY, the parking brake is applied";
                SendTorque(now, 0.0F, 0.0F, true);
                SetMode(vehicle::MotorModeType::HV_STANDBY);
                Command(m_log, m_parkingBrake, "SetIsEngaged(true)",
                        [](auto& port) { return port.RequestSetIsEngaged(true); });
                m_phase = Phase::kParked;
                m_standing = false;
            }
        }
        else
        {
            m_standing = false;
        }
    }

    /// A torque held inside the limits the drive unit reports (minimum at most 0, maximum at least 0).
    static float Limit(float torque, const vehicle::DriveMotorStatus& motor)
    {
        const float low = std::min(static_cast<float>(motor.MinTorqueAvailable), 0.0F);
        const float high = std::max(static_cast<float>(motor.MaxTorqueAvailable), 0.0F);
        return std::min(std::max(torque, low), high);
    }

    /// fn.lane: the overlay torque, once per drive.
    void Lane(Clock::time_point now, float speedKmh)
    {
        const bool cruising = speedKmh >= kCruiseFromKmh;
        if (cruising && !m_cruising)
        {
            m_cruiseSince = now;
        }
        m_cruising = cruising;
        if (!m_laneDone && !m_laneActive && cruising && ((now - m_cruiseSince) >= kLaneAfterCruise))
        {
            m_log.LogInfo() << "lane departure: lane keeping overlay torque 1.5 Nm for 3 s";
            Command(m_log, m_steering, "SetOverlayTorque(1.5)",
                    [](auto& port) { return port.RequestSetOverlayTorque(kLaneOverlayNm); });
            m_laneActive = true;
            m_laneSince = now;
        }
        else if (m_laneActive && ((now - m_laneSince) >= kLaneFor))
        {
            Command(m_log, m_steering, "SetOverlayTorque(0)",
                    [](auto& port) { return port.RequestSetOverlayTorque(0.0F); });
            m_laneActive = false;
            m_laneDone = true;
            const vehicle::SteeringSystemStatus s = m_steering.Latest();
            m_log.LogInfo() << ("lane keeping ended: steering wheel angle " + std::to_string(s.Angle) + " degrees").c_str();
        }
    }

    /// Sends the torques when they moved by kTorqueStepNm, at least once a second; a refusal is logged.
    void SendTorque(Clock::time_point now, float front, float rear, bool force = false)
    {
        const bool due = force || ((now - m_torqueAt) >= kTorqueRefresh) ||
                         (std::fabs(front - m_frontSent) >= kTorqueStepNm) ||
                         (std::fabs(rear - m_rearSent) >= kTorqueStepNm);
        if (!due)
        {
            return;
        }
        m_torqueAt = now;
        m_frontSent = front;
        m_rearSent = rear;
        Quiet(m_front, front);
        Quiet(m_rear, rear);
    }

    /// A torque command whose ACCEPTED answer is not logged (it goes out up to ten times a second).
    template <typename Instance>
    void Quiet(Instance& instance, float torque)
    {
        if (!instance.Available())
        {
            return;
        }
        auto future = instance.Target().RequestSetTorque(torque);
        if (future.wait_for(::zonal::app::kAnswerTimeout) != ara::core::future_status::ready)
        {
            m_log.LogWarn() << (instance.Name() + " SetTorque: no answer").c_str();
            return;
        }
        auto result = future.GetResult();
        if (result.HasValue() && result.Value().Result != ::zonal::bcm::CommandResultType::ACCEPTED)
        {
            m_log.LogWarn() << (instance.Name() + " SetTorque(" + std::to_string(static_cast<int>(torque)) +
                                "): " + ::zonal::app::Text(result.Value().Result))
                                   .c_str();
        }
    }

    ara::log::Logger& m_log;
    ZoneInstance<port::DriveMotorWestZone, vehicle::DriveMotorStatus> m_front;
    ZoneInstance<port::DriveMotorSouthZone, vehicle::DriveMotorStatus> m_rear;
    ZoneInstance<port::TractionBatteryEastZone, vehicle::TractionBatteryStatus> m_battery;
    ZoneInstance<port::BatteryChargingEastZone, vehicle::BatteryChargingStatus> m_charging;
    ZoneInstance<port::SteeringSystemWestZone, vehicle::SteeringSystemStatus> m_steering;
    ZoneInstance<port::BrakeSystemWestZone, vehicle::BrakeSystemStatus> m_brake;
    ZoneInstance<port::ParkingBrakeSouthZone, vehicle::ParkingBrakeStatus> m_parkingBrake;

    Phase m_phase{Phase::kParked};
    bool m_highVoltage{false};
    bool m_readyArmed{false};
    Clock::time_point m_highVoltageSince{};
    bool m_moved{false};
    bool m_standing{false};
    Clock::time_point m_standingSince{};
    float m_lastSpeed{0.0F};
    Clock::time_point m_lastSpeedAt{};
    float m_acceleration{0.0F};
    bool m_tcs{false};
    bool m_cruising{false};
    Clock::time_point m_cruiseSince{};
    bool m_laneActive{false};
    bool m_laneDone{false};
    Clock::time_point m_laneSince{};
    Clock::time_point m_torqueAt{};
    float m_frontSent{0.0F};
    float m_rearSent{0.0F};
    Clock::time_point m_lastDriveLog{};
};

} // namespace app
} // namespace aa
} // namespace vehiclemotioncontroller

#endif // VEHICLEMOTIONCONTROLLER_AA_APP_MOTION_LOGIC_H
