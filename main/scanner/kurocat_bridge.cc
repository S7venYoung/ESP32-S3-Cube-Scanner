#include <algorithm>
#include <cstdio>
#include <ctime>
#include "agent_status.h"
#include "codex_metrics.h"
#include "fight_telemetry.h"
#include "host_clock.h"
extern "C" int KurocatAgentSnapshot(void) { return GetCubeAgentState(); }
#include "keyboard_status.h"
#include "kurocat_theme.h"
#include "weather_status.h"

extern "C" void KurocatClockSnapshot(char clock[6]) {
    int64_t host_local;
    if (GetCubeHostLocalTime(host_local)) {
        const time_t epoch = static_cast<time_t>(host_local);
        struct tm local{};
        if (gmtime_r(&epoch, &local) && strftime(clock, 6, "%H:%M", &local))
            return;
    }
    const time_t now = time(nullptr);
    struct tm local{};
    if (now < 1704067200 || !localtime_r(&now, &local) || !strftime(clock, 6, "%H:%M", &local)) {
        snprintf(clock, 6, "--:--");
    }
}

extern "C" KurocatWeather KurocatWeatherSnapshot(void) {
    const auto weather = GetCubeWeather();
    return {weather.present, weather.stale, weather.is_day, weather.kind,
            weather.temperature_deci_c};
}

extern "C" void KurocatSnapshot(bool* online, unsigned* wpm, int remaining[2], char resets[2][16]) {
    const auto keyboard = GetKeyboardStatus();
    const auto fight = GetFightTelemetry();
    *online = keyboard.online || fight.online;
    const int speed = keyboard.online && keyboard.wpm >= 0
                          ? keyboard.wpm
                          : std::max(0, fight.left_wpm) + std::max(0, fight.right_wpm);
    *wpm = std::clamp(speed, 0, 255);
    const auto quota = GetCodexSnapshot();
    remaining[0] = quota.online ? quota.metrics.left : -1;
    remaining[1] = quota.online ? quota.metrics.week_left : -1;
    FormatCodexReset(quota.metrics, quota.online, resets[0], 16);
    FormatCodexWeekReset(quota.metrics, quota.online, resets[1], 16);
}
