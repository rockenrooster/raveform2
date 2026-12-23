// Decibels by role, before a part's own trim; and the measured corrections by song and part (tools: raveform2_headless --levels).
constexpr float kRoleDb[int(Role::Count)] = {-3.0f, -8.0f, -15.0f, -15.0f, -6.0f, -13.0f, -16.0f, -14.0f, -10.0f, -13.0f, -13.0f, -10.0f};
constexpr float kMasterGain = 1.75f;
#include "audio/trims.inc"
// How much each side needs between 2.5 and 6 kHz, where a tune is clear without being sharp, to sit at -14.5 dB of the whole like the
// approved tracks (decibels, side A and B; scripts/ears.ps1).
constexpr float kPresence[11][2] = {{1, 1}, {1.5f, 5}, {3, -2}, {5, -1}, {2, 2}, {0, -1}, {5, 0}, {3, 5}, {-2, -1}, {3, 5.5f}, {1, 2.5f}};
