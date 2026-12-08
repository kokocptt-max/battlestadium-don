// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// Stable C-compatible snapshot for the future Android PS2 host loop.
// Button bits: A=1, B=2, X=4, Y=8. Axes are normalized to [-1, 1].
typedef struct DonAndroidInputState {
    float axis_x;
    float axis_y;
    int buttons;
    int active;
} DonAndroidInputState;
// Returns 1 when populated, 0 for a null pointer. Paused state is always neutral.
__attribute__((visibility("default"))) int don_android_get_input(DonAndroidInputState* out_state);
#ifdef __cplusplus
}
#endif
