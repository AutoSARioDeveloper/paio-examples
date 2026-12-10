///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the moving average of the AUTOSAR_AP_HPC_SM demo's Fusion.
///
/// Fusion feeds every SensorData sample into a MovingAverage of the last 10 values. The first sample
/// also tells Fusion that the Sensor service is found, after which it calls Calibrate once.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef FUSION_AA_APP_MOVING_AVERAGE_H
#define FUSION_AA_APP_MOVING_AVERAGE_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>

namespace fusion {
namespace aa {
namespace app {

class MovingAverage {
public:
    explicit MovingAverage(std::size_t window) : m_window{window} {}

    /// Adds a sample and returns the average of the last `window` samples.
    float Add(float value)
    {
        m_samples.push_back(value);
        m_sum += value;
        if (m_samples.size() > m_window)
        {
            m_sum -= m_samples.front();
            m_samples.pop_front();
        }
        ++m_count;
        return static_cast<float>(m_sum / static_cast<double>(m_samples.size()));
    }

    /// How many samples were added so far.
    std::uint64_t Count() const { return m_count; }

private:
    std::size_t m_window;
    std::deque<float> m_samples;
    double m_sum{0.0};
    std::uint64_t m_count{0};
};

/// Set by the SensorData handler on the first sample: the Sensor service is found and subscribed.
inline std::atomic<bool> g_sensorDataReceived{false};

} // namespace app
} // namespace aa
} // namespace fusion

#endif // FUSION_AA_APP_MOVING_AVERAGE_H
