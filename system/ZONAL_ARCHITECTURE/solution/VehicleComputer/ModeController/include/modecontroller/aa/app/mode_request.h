///////////////////////////////////////////////////////////////////////////////////////////////////////////
/// USER CODE (not generated): the Controller state machine of the ZONAL_ARCH ModeController.
///
/// The SM module's REQUESTS map the TransitionRequest values of the Controller state machine:
///   1001 = Off -> On  (ActionList_On sets UserFG to On: the five BCM applications start)
///   1000 = On  -> Off (ActionList_Off sets UserFG to Off)
/// The SM module's NOTIFICATIONS give the Controller states their values, and CurrentState carries
/// the value of the current state:
///   0 = Off, 1 = On
///
/// As the BCM applications do, ModeController logs its own lines into the context APP and turns the
/// info lines of the generated code (context DFLT, one per poll of the notification port) off.
///////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef MODECONTROLLER_AA_APP_MODE_REQUEST_H
#define MODECONTROLLER_AA_APP_MODE_REQUEST_H

#include <string>

#include "ara/log/logger.h"
#include "ara/sm/impl_type_statemachinestatenametype.h"
#include "ara/sm/impl_type_transitionrequesttype.h"

namespace modecontroller {
namespace aa {
namespace app {

constexpr ::ara::sm::TransitionRequestType kTransitionToOn{1001U};
constexpr ::ara::sm::TransitionRequestType kTransitionToOff{1000U};

constexpr ::ara::sm::StateMachineStateNameType kControllerOff{0U};
constexpr ::ara::sm::StateMachineStateNameType kControllerOn{1U};

/// A CurrentState value and the Controller state it is, as ModeController logs it: "1 (On)".
inline std::string ControllerState(::ara::sm::StateMachineStateNameType value)
{
    const char* name = "not a Controller state";
    if (value == kControllerOff)
    {
        name = "Off";
    }
    else if (value == kControllerOn)
    {
        name = "On";
    }
    return std::to_string(value) + " (" + name + ")";
}

/// The context of ModeController's own lines.
inline ara::log::Logger& Log()
{
    return ara::log::CreateLogger("APP", "ModeController requests", ara::log::LogLevel::kInfo);
}

/// The generated code's info lines (context DFLT) off; its warnings and errors stay.
inline void QuietGeneratedCode()
{
    ara::log::CreateLogger("DFLT", "SWC", ara::log::LogLevel::kInfo).SetThreshold(ara::log::LogLevel::kWarn);
}

} // namespace app
} // namespace aa
} // namespace modecontroller

#endif // MODECONTROLLER_AA_APP_MODE_REQUEST_H
