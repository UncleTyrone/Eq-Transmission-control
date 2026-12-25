// The game's word on whether the player sits in a vehicle (spike S4): a VISE
// script tick asks IS_PED_SITTING_IN_ANY_VEHICLE and IS_PED_ON_FOOT about the
// player ped and writes SharedState::in_vehicle. While seated on the pad, the
// same tick disables vehicle exit so a Y hold can answer a prompt. Optional:
// without natives the plugin finds the player's car from the throttle alone,
// as Manual-6 does, and Y holds stay hidden.
#pragma once

#include <vise.h>

namespace mt::plugin {

void vehicle_probe_install(const vise_host_api_v1* host);
void vehicle_probe_shutdown(const vise_host_api_v1* host);

}  // namespace mt::plugin
