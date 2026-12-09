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
void KurocatSnapshot(bool* online, unsigned* wpm, int remaining[2], char resets[2][16]);
void KurocatClockSnapshot(char clock[6]);
int KurocatAgentSnapshot(void);
struct KurocatWeather {
    bool present, stale, is_day;
    uint8_t kind;
    int16_t temperature_deci_c;
};
struct KurocatWeather KurocatWeatherSnapshot(void);
#ifdef __cplusplus
}
#endif
