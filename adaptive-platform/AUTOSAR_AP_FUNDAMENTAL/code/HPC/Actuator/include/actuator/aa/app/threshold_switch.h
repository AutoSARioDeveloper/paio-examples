///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the ON/OFF decision of the AUTOSAR_AP_HPC_SM demo's Actuator.
///
/// The actuator is ON while the SensorData value is at or above the threshold and OFF below it.
/// Update() reports whether a value changed the state, so that only the changes are logged.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef ACTUATOR_AA_APP_THRESHOLD_SWITCH_H
#define ACTUATOR_AA_APP_THRESHOLD_SWITCH_H

namespace actuator {
namespace aa {
namespace app {

class ThresholdSwitch {
public:
    explicit ThresholdSwitch(float threshold) : m_threshold{threshold} {}

    /// Takes a value; true when it changed the state (the first value always does).
    bool Update(float value)
    {
        const bool on = value >= m_threshold;
        const bool changed = !m_known || on != m_on;
        m_on = on;
        m_known = true;
        return changed;
    }

    bool IsOn() const { return m_on; }
    float Threshold() const { return m_threshold; }

private:
    float m_threshold;
    bool m_on{false};
    bool m_known{false};
};

} // namespace app
} // namespace aa
} // namespace actuator

#endif // ACTUATOR_AA_APP_THRESHOLD_SWITCH_H
