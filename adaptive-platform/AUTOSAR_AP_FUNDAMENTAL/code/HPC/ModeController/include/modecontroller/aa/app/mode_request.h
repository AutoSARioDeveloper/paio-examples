///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the Controller state machine of the AUTOSAR_AP_HPC_SM demo's ModeController.
///
/// The SM module's REQUESTS map the TransitionRequest values of the Controller state machine:
///   1001 = Off -> On  (ActionList_On sets UserFG to On: Sensor, Fusion and Actuator start)
///   1000 = On  -> Off (ActionList_Off sets UserFG to Off)
/// The SM module's NOTIFICATIONS give the Controller states their values, and CurrentState carries
/// the value of the current state:
///   0 = Off, 1 = On
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef MODECONTROLLER_AA_APP_MODE_REQUEST_H
#define MODECONTROLLER_AA_APP_MODE_REQUEST_H

#include "ara/sm/impl_type_statemachinestatenametype.h"
#include "ara/sm/impl_type_transitionrequesttype.h"

namespace modecontroller {
namespace aa {
namespace app {

constexpr ::ara::sm::TransitionRequestType kTransitionToOn{1001U};
constexpr ::ara::sm::TransitionRequestType kTransitionToOff{1000U};

constexpr ::ara::sm::StateMachineStateNameType kControllerOff{0U};
constexpr ::ara::sm::StateMachineStateNameType kControllerOn{1U};

/// The Controller state a CurrentState value is, as ModeController logs it.
inline const char* ControllerState(::ara::sm::StateMachineStateNameType value)
{
    switch (value)
    {
    case kControllerOff:
        return "(Off)";
    case kControllerOn:
        return "(On)";
    default:
        return "(not a Controller state)";
    }
}

} // namespace app
} // namespace aa
} // namespace modecontroller

#endif // MODECONTROLLER_AA_APP_MODE_REQUEST_H
