// Decibels by role, before a part's own trim; and the measured corrections by song and part (tools: raveform2_headless --levels).
constexpr float kRoleDb[int(Role::Count)] = {-3.0f, -8.0f, -15.0f, -15.0f, -6.0f, -13.0f, -16.0f, -14.0f, -10.0f, -13.0f, -13.0f, -10.0f};
constexpr float kMasterGain = 1.75f;
#include "audio/trims.inc"
