/* SPDX-License-Identifier: MIT */
#pragma once
#include <lvgl.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
lv_obj_t* KurocatCreate(lv_obj_t* parent, bool daylight);
void KurocatDestroy(void);
// Cube owns telemetry and time formatting. No fabricated agent state.
void KurocatSnapshot(bool* online, unsigned* wpm, int remaining[2], char reset[16]);
#ifdef __cplusplus
}
#endif
