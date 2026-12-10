///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the virtual sensor of the AUTOSAR_AP_HPC_SM demo.
///
/// Sensor::Run() samples a sine wave (amplitude 10.0, period 10 s) every 100 ms and publishes it as
/// the SensorData event. The value published last is kept here, so that the Calibrate method
/// (port/sensor.cpp) answers with value * factor + offset.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef SENSOR_AA_APP_VIRTUAL_SENSOR_H
#define SENSOR_AA_APP_VIRTUAL_SENSOR_H

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace sensor {
namespace aa {
namespace app {

class VirtualSensor {
public:
    /// The publish period of the SensorData event.
    static constexpr std::chrono::milliseconds kPeriod{100};
    /// The sine wave: amplitude and period in seconds.
    static constexpr double kAmplitude{10.0};
    static constexpr double kWavePeriodSeconds{10.0};

    /// The value of sample number `n`, taken n * kPeriod after the first one.
    static float Sample(std::uint64_t n)
    {
        constexpr double kTwoPi{6.283185307179586};
        const double t = static_cast<double>(n) * std::chrono::duration<double>(kPeriod).count();
        return static_cast<float>(kAmplitude * std::sin(kTwoPi * t / kWavePeriodSeconds));
    }

    /// Records the value just published.
    static void Publish(float value) { s_last.store(value); }

    /// The value published last (0.0 before the first sample).
    static float Last() { return s_last.load(); }

private:
    static inline std::atomic<float> s_last{0.0F};
};

} // namespace app
} // namespace aa
} // namespace sensor

#endif // SENSOR_AA_APP_VIRTUAL_SENSOR_H
