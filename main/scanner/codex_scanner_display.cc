#include "codex_scanner_display.h"

#include <esp_timer.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include "application.h"
#include "arcade_theme.h"
#include "board.h"
#include "codex_draw.h"
#include "codex_metrics.h"
#include "dashboard_command.h"
#include "keyboard_theme_state.h"
#include "macintosh_theme.h"
#include "mcp_server.h"
#include "modifier_timeline.h"
#include "settings.h"
#include "white_theme.h"
#include "kurocat_theme.h"
#include "zmk_scanner.h"

namespace {
constexpr uint32_t kInk = 0x101411;
constexpr uint32_t kCard = 0x101411;
constexpr uint32_t kYellow = 0xFFBF18;
constexpr uint32_t kPaper = 0xF3EEE5;
constexpr uint32_t kMuted = 0x7C847D;
constexpr uint32_t kGreen = 0x58E85D;
constexpr uint32_t kRed = 0xE23B2E;

lv_obj_t* Panel(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color, int radius = 7) {
    auto* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

lv_obj_t* Text(lv_obj_t* parent, const char* text, int x, int y, int w, uint32_t color) {
    auto* obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, 18);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    return obj;
}

lv_obj_t* Impact(lv_obj_t* parent, const char* text, int x, int y, int w, uint32_t color,
                 int size = 16, bool centered = false) {
    return CodexDrawText(parent, text, x, y, w, color, size, centered);
}

lv_obj_t* Outline(lv_obj_t* parent, int x, int y, int w, int h, uint32_t border, int radius = 10) {
    auto* obj = Panel(parent, x, y, w, h, kCard, radius);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(border), 0);
    return obj;
}
}  // namespace

void CodexScannerDisplay::SetupUI() {
    // v2.5 creates the native UI explicitly during Application initialization.
    // Retain its status objects and hardware warning popups.
    SpiLcdDisplay::SetupUI();
    DisplayLockGuard lock(this);
    if (dashboard_ != nullptr)
        return;
    lv_obj_add_flag(container_, LV_OBJ_FLAG_HIDDEN);
    if (emoji_label_)
        lv_obj_add_flag(emoji_label_, LV_OBJ_FLAG_HIDDEN);
    if (emoji_image_)
        lv_obj_add_flag(emoji_image_, LV_OBJ_FLAG_HIDDEN);
    dashboard_ = Panel(lv_screen_active(), 0, 0, width_, height_, kInk, 0);
    Impact(dashboard_, "CODEX", 10, 9, 56, kYellow, 20);
    Impact(dashboard_, "// SOFLE", 68, 9, 87, kPaper, 20);
    // Two compact rows on the right: Cube battery above transport status.
    auto* battery = Outline(dashboard_, 169, 5, 18, 10, kMuted, 2);
    Panel(dashboard_, 187, 8, 2, 4, kMuted, 0);
    cube_battery_fill_ = Panel(battery, 2, 2, 14, 6, kMuted, 0);
    lv_obj_add_flag(cube_battery_fill_, LV_OBJ_FLAG_HIDDEN);
    battery_text_ = Impact(dashboard_, "--%", 191, 0, 36, kPaper);
    scan_dot_ = Panel(dashboard_, 226, 24, 7, 7, kMuted, 4);
    scan_status_ = Impact(dashboard_, "OFFLINE", 169, 18, 53, kPaper);
    Panel(dashboard_, 10, 36, 220, 2, kYellow, 0);

    auto* left = Outline(dashboard_, 6, 44, 110, 126, kYellow, 12);
    Impact(left, "5 HOUR LEFT", 6, 6, 98, kPaper);
    quota_text_ = Impact(left, "--%", 1, 26, 106, kYellow, 48, true);
    Panel(left, 6, 82, 96, 1, kMuted, 0);
    Impact(left, "7 DAY LEFT", 6, 87, 61, kPaper);
    // Keep a five-pixel gap after the label canvas (x=6, width=61).
    week_text_ = Impact(left, "--%", 72, 84, 34, kYellow, 20);
    for (int i = 0; i < 6; ++i) {
        week_segments_[i] = Panel(left, 6 + i * 16, 111, 14, 6, kMuted, 1);
    }

    auto* right = Outline(dashboard_, 122, 44, 112, 126, kYellow, 12);
    Impact(right, "TODAY TOTAL", 6, 6, 100, kPaper);
    tokens_text_ = Impact(right, "--", 2, 38, 106, kPaper, 48, true);
    Panel(right, 14, 100, 10, 1, kMuted, 0);
    Panel(right, 14, 112, 10, 1, kMuted, 0);
    for (int i = 0; i < 6; ++i) {
        Panel(right, 14 + i / 2, 101 + i, 1, 1, kMuted, 0);
        Panel(right, 23 - i / 2, 101 + i, 1, 1, kMuted, 0);
        Panel(right, 17 - i / 2, 107 + i, 1, 1, kMuted, 0);
        Panel(right, 20 + i / 2, 107 + i, 1, 1, kMuted, 0);
    }
    reset_time_text_ = Impact(right, "--:--", 31, 97, 73, kMuted, 16, true);

    auto* state = Outline(dashboard_, 6, 177, 228, 25, kMuted, 7);
    codex_keyboard_transport_ = Impact(state, "--", 7, 4, 42, kMuted);
    codex_layer_ = Impact(state, "--", 52, 2, 55, kYellow, 20);
    Panel(state, 118, 4, 1, 16, kMuted, 0);
    Impact(state, "WPM", 132, 4, 35, kMuted);
    codex_wpm_ = Impact(state, "--", 177, 2, 40, kYellow, 20);
    for (int i = 0; i < 2; ++i) {
        auto* battery =
            Outline(dashboard_, i == 0 ? 6 : 122, 208, i == 0 ? 110 : 112, 26, kMuted, 7);
        Impact(battery, i == 0 ? "L" : "R", 7, 4, 13, kMuted);
        codex_kb_battery_text_[i] = Impact(battery, "--%", 24, 4, 35, kPaper);
        auto* gauge = Outline(battery, 66, 8, 33, 10, kMuted, 2);
        codex_kb_battery_fill_[i] = Panel(gauge, 2, 2, 29, 6, kGreen, 0);
        lv_obj_add_flag(codex_kb_battery_fill_[i], LV_OBJ_FLAG_HIDDEN);
        Panel(battery, 99, 11, 2, 4, kMuted, 0);
    }

    // Put the original widgets in their own layer, not beneath every theme.
    const auto codex_children = lv_obj_get_child_count(dashboard_);
    codex_dashboard_ = Panel(dashboard_, 0, 0, width_, height_, kInk, 0);
    for (uint32_t i = 0; i < codex_children; ++i) {
        lv_obj_set_parent(lv_obj_get_child(dashboard_, 0), codex_dashboard_);
    }
    // Shared notices/voice remain outside theme layers.
    assistant_overlay_ = Outline(dashboard_, 8, 181, 224, 51, 0x49A5F0, 15);
    lv_obj_set_style_bg_opa(assistant_overlay_, LV_OPA_90, 0);
    assistant_orb_ = Outline(assistant_overlay_, 13, 9, 34, 34, 0x49A5F0, 17);
    lv_obj_set_style_border_width(assistant_orb_, 2, 0);
    lv_obj_set_style_shadow_color(assistant_orb_, lv_color_hex(0x49A5F0), 0);
    lv_obj_set_style_shadow_width(assistant_orb_, 10, 0);
    lv_obj_set_style_shadow_opa(assistant_orb_, LV_OPA_50, 0);
    auto* cyan = Panel(assistant_orb_, 4, 5, 18, 18, 0x39DCEB, 9);
    auto* purple = Panel(assistant_orb_, 12, 7, 17, 17, 0x9865EB, 9);
    auto* pink = Panel(assistant_orb_, 8, 15, 15, 15, 0xF065B8, 8);
    lv_obj_set_style_bg_opa(cyan, LV_OPA_80, 0);
    lv_obj_set_style_bg_opa(purple, LV_OPA_80, 0);
    lv_obj_set_style_bg_opa(pink, LV_OPA_80, 0);
    assistant_overlay_text_ = Impact(assistant_overlay_, "LISTENING", 62, 17, 152, kPaper);
    lv_obj_add_flag(assistant_overlay_, LV_OBJ_FLAG_HIDDEN);

    // Native setup/activation notices and hardware alarms remain above it.
    notice_panel_ = Panel(dashboard_, 8, 208, 224, 24, kYellow);
    notice_text_ = Text(notice_panel_, "", 8, 5, 208, kInk);
    const lv_font_t* notice_font = LV_FONT_DEFAULT;
    const int notice_height = static_cast<int>(notice_font->line_height);
    const int notice_scale = std::max(1, 14 * 256 / std::max(1, notice_height));
    lv_obj_set_style_text_font(notice_text_, notice_font, 0);
    lv_obj_set_size(notice_text_, 208 * 256 / notice_scale, notice_height);
    lv_obj_set_style_transform_pivot_x(notice_text_, 0, 0);
    lv_obj_set_style_transform_pivot_y(notice_text_, 0, 0);
    lv_obj_set_style_transform_scale_x(notice_text_, notice_scale, 0);
    lv_obj_set_style_transform_scale_y(notice_text_, notice_scale, 0);
    lv_label_set_long_mode(notice_text_, LV_LABEL_LONG_DOT);
    lv_obj_add_flag(notice_panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(low_battery_popup_);
    high_temp_popup_ = Panel(lv_screen_active(), 8, 184, 224, 48, kRed, 10);
    Impact(high_temp_popup_, "CPU HOT", 12, 12, 200, kPaper, 20, true);
    lv_obj_add_flag(high_temp_popup_, LV_OBJ_FLAG_HIDDEN);
    SetupMacintosh();
    arcade_dashboard_ = ArcadeCreate(dashboard_);
    white_dashboard_ = WhiteCreate(dashboard_);
    Settings dashboard_settings("cube_display");
    dashboard_theme_ = dashboard_settings.GetString("dashboard", "arcade");
    if (dashboard_theme_ != "codex" && dashboard_theme_ != "macintosh" &&
        dashboard_theme_ != "arcade" && dashboard_theme_ != "white" &&
        dashboard_theme_ != "kurocat" && dashboard_theme_ != "kurocat-day")
        dashboard_theme_ = "arcade";
    // Keep a usable screen if optional Arcade allocation fails.
    if (dashboard_theme_ == "arcade" && !arcade_dashboard_)
        dashboard_theme_ = "codex";
    if (dashboard_theme_ == "white" && !white_dashboard_)
        dashboard_theme_ = "codex";
    mac_theme_ = dashboard_theme_ == "macintosh";
    if (dashboard_theme_ != "codex")
        lv_obj_add_flag(codex_dashboard_, LV_OBJ_FLAG_HIDDEN);
    if (!mac_theme_)
        lv_obj_add_flag(mac_dashboard_, LV_OBJ_FLAG_HIDDEN);
    if (arcade_dashboard_ && dashboard_theme_ != "arcade")
        lv_obj_add_flag(arcade_dashboard_, LV_OBJ_FLAG_HIDDEN);
    if (white_dashboard_ && dashboard_theme_ != "white")
        lv_obj_add_flag(white_dashboard_, LV_OBJ_FLAG_HIDDEN);
    if (dashboard_theme_ == "kurocat" || dashboard_theme_ == "kurocat-day")
        kurocat_dashboard_ = KurocatCreate(dashboard_, dashboard_theme_ == "kurocat-day");
    if ((dashboard_theme_ == "kurocat" || dashboard_theme_ == "kurocat-day") && !kurocat_dashboard_) {
        dashboard_theme_ = "codex";
        lv_obj_remove_flag(codex_dashboard_, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_move_foreground(assistant_overlay_);
    lv_obj_move_foreground(notice_panel_);
    UpdateAssistantOverlay();
    UpdateMetrics();
    // Like the original scanner: a fast display mailbox, independent of voice
    // work and the 1Hz quota/battery refresh. Timer runs under LVGL ownership.
    auto* input_timer = lv_timer_create(
        [](lv_timer_t* timer) {
            static_cast<CodexScannerDisplay*>(lv_timer_get_user_data(timer))
                ->PollKeyboardPriority();
        },
        20, this);
    if (input_timer)
        lv_obj_add_event_cb(
            dashboard_,
            [](lv_event_t* event) {
                lv_timer_delete(static_cast<lv_timer_t*>(lv_event_get_user_data(event)));
            },
            LV_EVENT_DELETE, input_timer);
}

void CodexScannerDisplay::RegisterDashboardTools() {
    McpServer::GetInstance().AddTool(
        "self.screen.set_dashboard_theme",
        "Switch Cube dashboard. theme=white for 白色主题/简约主题; theme=arcade for "
        "街机主题/格斗主题; theme=macintosh for 迈克主题/麦金塔主题; theme=codex for Codex主题. "
        "theme=kurocat for 黑猫主题; theme=kurocat-day for 白天黑猫主题.",
        PropertyList({Property("theme", kPropertyTypeString)}),
        [this](const PropertyList& properties) -> ReturnValue {
            const auto theme = properties["theme"].value<std::string>();
            if (theme != "codex" && theme != "macintosh" && theme != "arcade" && theme != "white" &&
                theme != "kurocat" && theme != "kurocat-day")
                return false;
            Application::GetInstance().Schedule([this, theme]() { SetDashboardTheme(theme); });
            return true;
        });
}

void CodexScannerDisplay::SetupMacintosh() {
    mac_dashboard_ = Panel(dashboard_, 0, 0, width_, height_, kMacPaper, 0);
    auto rect = [](lv_obj_t* p, int x, int y, int w, int h) {
        auto* frame = Panel(p, x, y, w, h, kMacPaper, 0);
        lv_obj_set_style_border_color(frame, lv_color_hex(kMacInk), 0);
        lv_obj_set_style_border_width(frame, 1, 0);
        return frame;
    };
    auto card = [&](int x, int y, int w, int h) {
        Panel(mac_dashboard_, x + 3, y + 3, w, h, kMacInk, 0);
        auto* frame = rect(mac_dashboard_, x, y, w, h);
        rect(frame, 2, 2, w - 4, h - 4);
        return frame;
    };
    // Pixel bevels and double rules reproduce a monochrome compact Macintosh.
    Panel(mac_dashboard_, 8, 28, 224, 1, kMacInk, 0);
    MacintoshText(mac_dashboard_, "ZMK DONGLE", 30, 10, 102, 1);
    auto* logo = rect(mac_dashboard_, 10, 5, 15, 20);
    rect(logo, 2, 2, 11, 12);
    Panel(logo, 5, 6, 1, 2, kMacInk, 0);
    Panel(logo, 9, 6, 1, 2, kMacInk, 0);
    Panel(logo, 6, 11, 4, 1, kMacInk, 0);
    Panel(logo, 4, 16, 7, 1, kMacInk, 0);
    mac_battery_ = MacintoshText(mac_dashboard_, "--%", 136, 10, 40, 1);
    mac_transport_ = MacintoshText(mac_dashboard_, "OFF", 183, 10, 49, 1);
    for (int i = 0; i < 2; ++i) {
        auto* kb = card(i == 0 ? 8 : 182, 43, 48, 73);
        MacintoshText(kb, i == 0 ? "L KB" : "R KB", 3, 8, 42, 1, true);
        Panel(kb, 4, 23, 40, 1, kMacInk, 0);
        rect(kb, 8, 31, 30, 15);
        Panel(kb, 38, 36, 2, 5, kMacInk, 0);
        mac_kb_battery_text_[i] = MacintoshText(kb, "--%", 4, 53, 40, 1, true);
        mac_kb_battery_fill_[i] = Panel(kb, 10, 33, 26, 11, kMacInk, 0);
        lv_obj_add_flag(mac_kb_battery_fill_[i], LV_OBJ_FLAG_HIDDEN);
    }
    auto* monitor = card(65, 34, 108, 77);
    for (int y = 4; y < 12; y += 3)
        Panel(monitor, 4, y, 100, 1, kMacInk, 0);
    rect(monitor, 3, 15, 102, 58);
    MacintoshText(monitor, "LAYER", 8, 22, 92, 1, true);
    mac_layer_ = MacintoshText(monitor, "--", 8, 38, 92, 4, true);
    for (int i = 0; i < 4; ++i) {
        auto* key = rect(mac_dashboard_, 65 + i * 28, 120, 24, 27);
        // Draw Mac symbols: Control ⌃ / Option ⌥ / Command ⌘ / Shift ⇧.
        const char* symbols[] = {"^", "~", "@", "#"};
        mac_modifier_keys_[i] = key;
        mac_modifier_symbols_[i] = MacintoshText(key, symbols[i], 2, 6, 20, 2, true);
    }
    auto* radio = card(8, 152, 74, 48);
    mac_profile_ = MacintoshText(radio, "CH --", 5, 7, 64, 1);
    Panel(radio, 4, 20, 66, 1, kMacInk, 0);
    mac_ble_ = MacintoshText(radio, "BLE --", 5, 28, 64, 1);
    auto* wpm = card(158, 152, 74, 48);
    mac_wpm_title_ = MacintoshText(wpm, "L/R WPM", 5, 7, 64, 1);
    Panel(wpm, 4, 20, 66, 1, kMacInk, 0);
    mac_wpm_ = MacintoshText(wpm, "--/--", 5, 28, 64, 1, true);
    auto* happy = rect(mac_dashboard_, 94, 150, 46, 49);
    rect(happy, 5, 4, 36, 30);
    Panel(happy, 14, 11, 2, 5, kMacInk, 0);
    Panel(happy, 29, 11, 2, 5, kMacInk, 0);
    Panel(happy, 21, 16, 2, 6, kMacInk, 0);
    Panel(happy, 14, 25, 16, 2, kMacInk, 0);
    Panel(happy, 12, 22, 2, 3, kMacInk, 0);
    Panel(happy, 30, 22, 2, 3, kMacInk, 0);
    Panel(happy, 8, 39, 7, 2, kMacInk, 0);
    Panel(happy, 30, 39, 7, 2, kMacInk, 0);
    Panel(mac_dashboard_, 8, 207, 224, 1, kMacInk, 0);
    mac_quota_ = MacintoshText(mac_dashboard_, "5H --% 7D --%", 8, 213, 222, 1);
    mac_tokens_ = MacintoshText(mac_dashboard_, "TODAY --", 8, 228, 172, 1);
    mac_clock_ = MacintoshText(mac_dashboard_, "--:--", 191, 228, 40, 1);
}

void CodexScannerDisplay::SetDashboardTheme(const std::string& requested_theme) {
    std::string theme = requested_theme;
    if (theme != "codex" && theme != "macintosh" && theme != "arcade" && theme != "white" &&
        theme != "kurocat" && theme != "kurocat-day")
        return;
    DisplayLockGuard lock(this);
    if (mac_dashboard_ == nullptr)
        return;
    if (dashboard_theme_ == theme || (theme == "arcade" && !arcade_dashboard_) ||
        (theme == "white" && !white_dashboard_))
        return;
    if (kurocat_dashboard_) {
        KurocatDestroy();
        kurocat_dashboard_ = nullptr;
    }
    if (theme == "kurocat" || theme == "kurocat-day")
        kurocat_dashboard_ = KurocatCreate(dashboard_, theme == "kurocat-day");
    if ((theme == "kurocat" || theme == "kurocat-day") && !kurocat_dashboard_)
        theme = "codex";
    dashboard_theme_ = theme;
    if (white_dashboard_) {
        if (theme == "white")
            lv_obj_remove_flag(white_dashboard_, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(white_dashboard_, LV_OBJ_FLAG_HIDDEN);
    }
    if (theme == "codex")
        lv_obj_remove_flag(codex_dashboard_, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(codex_dashboard_, LV_OBJ_FLAG_HIDDEN);
    mac_theme_ = theme == "macintosh";
    if (mac_theme_)
        lv_obj_remove_flag(mac_dashboard_, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(mac_dashboard_, LV_OBJ_FLAG_HIDDEN);
    if (arcade_dashboard_) {
        if (theme == "arcade")
            lv_obj_remove_flag(arcade_dashboard_, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(arcade_dashboard_, LV_OBJ_FLAG_HIDDEN);
    }
    Settings settings("cube_display", true);
    settings.SetString("dashboard", theme);
    UpdateMetrics();
    lv_obj_invalidate(dashboard_);
    lv_obj_move_foreground(assistant_overlay_);
    lv_obj_move_foreground(notice_panel_);
}

void CodexScannerDisplay::NextDashboardTheme() {
    // Called on the application queue, like voice and MCP theme changes.
    SetDashboardTheme(dashboard_theme_ == "codex"       ? "macintosh"
                      : dashboard_theme_ == "macintosh" ? "arcade"
                      : dashboard_theme_ == "arcade"    ? "white"
                      : dashboard_theme_ == "white"     ? "kurocat"
                      : dashboard_theme_ == "kurocat"   ? "kurocat-day"
                                                        : "codex");
}

void CodexScannerDisplay::SetMacModifierState(uint8_t modifiers) {
    DisplayLockGuard lock(this);
    ApplyMacModifierState(modifiers);
}

void CodexScannerDisplay::ApplyMacModifierState(uint8_t modifiers) {
    ArcadeSetModifiers(arcade_dashboard_, modifiers);
    WhiteSetModifiers(white_dashboard_, modifiers);
    for (int i = 0; i < 4; ++i) {
        if (!mac_modifier_keys_[i])
            continue;
        const bool pressed = (modifiers & (1u << i)) != 0;
        lv_obj_set_style_bg_color(mac_modifier_keys_[i],
                                  lv_color_hex(pressed ? kMacInk : kMacPaper), 0);
        MacintoshSetInverted(mac_modifier_symbols_[i], pressed);
    }
}

void CodexScannerDisplay::UpdateMacintosh() {
    if (!mac_theme_ || mac_dashboard_ == nullptr)
        return;
    const auto sample = GetCodexSnapshot();
    const auto fight = GetFightTelemetry();
    char speed[24];
    if (fight.online)
        std::snprintf(speed, sizeof(speed), "%d/%d", fight.left_wpm, fight.right_wpm);
    else
        std::snprintf(speed, sizeof(speed), "--/--");
    MacintoshSetText(mac_wpm_, speed);
    const auto kb = GetKeyboardStatus();
    const auto state = KeyboardThemeSnapshot(kb, fight);
    MacintoshSetText(mac_transport_, state.transport);
    MacintoshSetText(mac_layer_, state.layer);
    char channel[16] = "CH --";
    if (state.profile >= 0)
        std::snprintf(channel, sizeof(channel), "CH %d", state.profile);
    MacintoshSetText(mac_profile_, channel);
    MacintoshSetText(mac_ble_, kb.online ? (kb.ble ? "BLE ON" : "BLE OFF") : "BLE --");
    MacintoshSetText(mac_wpm_title_, fight.online ? "L/R WPM" : "WPM");
    if (!fight.online && state.wpm >= 0) {
        std::snprintf(speed, sizeof(speed), "%d", state.wpm);
        MacintoshSetText(mac_wpm_, speed);
    }
    char primary[12] = "--%", weekly[12] = "--%", line[64];
    if (sample.online && sample.metrics.left >= 0)
        std::snprintf(primary, sizeof(primary), "%d%%", sample.metrics.left);
    if (sample.online && sample.metrics.week_left >= 0)
        std::snprintf(weekly, sizeof(weekly), "%d%%", sample.metrics.week_left);
    std::snprintf(line, sizeof(line), "5H %s  7D %s", primary, weekly);
    MacintoshSetText(mac_quota_, line);
    if (!sample.online || sample.metrics.tokens < 0)
        std::snprintf(line, sizeof(line), "TODAY --");
    else if (sample.metrics.tokens >= 1000000)
        std::snprintf(line, sizeof(line), "TODAY %.1fM", sample.metrics.tokens / 1000000.0);
    else if (sample.metrics.tokens >= 1000)
        std::snprintf(line, sizeof(line), "TODAY %.1fK", sample.metrics.tokens / 1000.0);
    else
        std::snprintf(line, sizeof(line), "TODAY %lld",
                      static_cast<long long>(sample.metrics.tokens));
    MacintoshSetText(mac_tokens_, line);
    const auto now = std::time(nullptr);
    if (now > 1577836800) {
        std::tm time = {};
        localtime_r(&now, &time);
        const int minute = time.tm_hour * 60 + time.tm_min;
        if (minute != shown_mac_minute_) {
            shown_mac_minute_ = minute;
            std::snprintf(line, sizeof(line), "%02d:%02d", time.tm_hour, time.tm_min);
            MacintoshSetText(mac_clock_, line);
        }
    }
}

void CodexScannerDisplay::PollKeyboardPriority() {
    const auto modifiers = GetScannerModifiers();
    const bool changed = TakeScannerPriorityUpdate();
    if (!changed && shown_keyboard_modifiers_ == modifiers)
        return;
    shown_keyboard_modifiers_ = modifiers;
    if (changed) {
        UpdateKeyboardThemes();
        UpdateMacintosh();
        WhiteRefresh(white_dashboard_);
    } else {
        ApplyMacModifierState(modifiers);
    }
}

void CodexScannerDisplay::UpdateKeyboardThemes() {
    const auto kb = GetKeyboardStatus();
    const auto fight = GetFightTelemetry();
    const auto state = KeyboardThemeSnapshot(kb, fight);
    ApplyMacModifierState(GetScannerModifiers());
    if (dashboard_theme_ == "codex") {
        CodexDrawSetText(codex_keyboard_transport_, state.transport);
        CodexDrawSetText(codex_layer_, state.layer);
        char speed[12] = "--";
        if (state.wpm >= 0)
            std::snprintf(speed, sizeof(speed), "%d", state.wpm);
        CodexDrawSetText(codex_wpm_, speed);
    }
    const int batteries[] = {state.left_battery, state.right_battery};
    for (int i = 0; i < 2; ++i) {
        char value[12] = "--%";
        if (batteries[i] >= 0)
            std::snprintf(value, sizeof(value), "%d%%", batteries[i]);
        auto* fill = mac_theme_ ? mac_kb_battery_fill_[i] : codex_kb_battery_fill_[i];
        const int width = mac_theme_ ? 26 : 29;
        if (mac_theme_)
            MacintoshSetText(mac_kb_battery_text_[i], value);
        else if (dashboard_theme_ == "codex")
            CodexDrawSetText(codex_kb_battery_text_[i], value);
        else
            continue;
        if (batteries[i] <= 0)
            lv_obj_add_flag(fill, LV_OBJ_FLAG_HIDDEN);
        else {
            lv_obj_set_width(fill, std::max(1, batteries[i] * width / 100));
            if (!mac_theme_)
                lv_obj_set_style_bg_color(fill, lv_color_hex(batteries[i] <= 20 ? kRed : kGreen),
                                          0);
            lv_obj_remove_flag(fill, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void CodexScannerDisplay::UpdateMetrics() {
    if (quota_text_ == nullptr)
        return;
    const auto sample = GetCodexSnapshot();
    if (dashboard_theme_ == "codex") {
        CodexDrawSetText(scan_status_, sample.transport);
        lv_obj_set_style_bg_color(scan_dot_, lv_color_hex(sample.online ? kGreen : kMuted), 0);
        char text[32];
        if (sample.online && sample.metrics.left >= 0)
            std::snprintf(text, sizeof(text), "%d%%", sample.metrics.left);
        else
            std::snprintf(text, sizeof(text), "--%%");
        CodexDrawSetText(quota_text_, text);
        if (sample.online && sample.metrics.week_left >= 0) {
            std::snprintf(text, sizeof(text), "%d%%", sample.metrics.week_left);
        } else {
            std::snprintf(text, sizeof(text), "--%%");
        }
        CodexDrawSetText(week_text_, text);
        const int segments = sample.online && sample.metrics.week_left >= 0
                                 ? (sample.metrics.week_left * 6 + 99) / 100
                                 : 0;
        for (int i = 0; i < 6; ++i)
            lv_obj_set_style_bg_color(week_segments_[i],
                                      lv_color_hex(i < segments ? kYellow : kMuted), 0);
        if (!sample.online || sample.metrics.tokens < 0)
            std::snprintf(text, sizeof(text), "--");
        else if (sample.metrics.tokens >= 1000000)
            std::snprintf(text, sizeof(text), "%.1fM", sample.metrics.tokens / 1000000.0);
        else if (sample.metrics.tokens >= 1000)
            std::snprintf(text, sizeof(text), "%.1fK", sample.metrics.tokens / 1000.0);
        else
            std::snprintf(text, sizeof(text), "%lld",
                          static_cast<long long>(sample.metrics.tokens));
        CodexDrawSetText(tokens_text_, text);
        FormatCodexReset(sample.metrics, sample.online, text, sizeof(text));
        CodexDrawSetText(reset_time_text_, text);
    }
    UpdateKeyboardThemes();
    UpdateMacintosh();
    ArcadeRefresh(arcade_dashboard_);
    WhiteRefresh(white_dashboard_);
}

void CodexScannerDisplay::UpdateAssistantOverlay() {
    if (assistant_overlay_ == nullptr)
        return;
    uint32_t color = kMuted;
    const auto state = Application::GetInstance().GetDeviceState();
    SetScannerVoiceActive(state == kDeviceStateListening || state == kDeviceStateSpeaking ||
                          state == kDeviceStateConnecting || state == kDeviceStateWifiConfiguring ||
                          state == kDeviceStateActivating);
    switch (state) {
        case kDeviceStateListening:
            color = kYellow;
            break;
        case kDeviceStateSpeaking:
            color = kGreen;
            break;
        case kDeviceStateConnecting:
            color = 0x49A5F0;
            break;
        case kDeviceStateWifiConfiguring:
        case kDeviceStateActivating:
            color = 0xFF902B;
            break;
        case kDeviceStateFatalError:
            color = kRed;
            break;
        default:
            break;
    }
    if (shown_assistant_state_ == static_cast<int>(state))
        return;
    shown_assistant_state_ = static_cast<int>(state);
    const bool active = state == kDeviceStateListening || state == kDeviceStateSpeaking ||
                        state == kDeviceStateConnecting;
    if (!active) {
        lv_anim_delete(assistant_orb_, nullptr);
        lv_obj_add_flag(assistant_overlay_, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    CodexDrawSetText(assistant_overlay_text_, state == kDeviceStateListening  ? "LISTENING"
                                              : state == kDeviceStateSpeaking ? "SPEAKING"
                                                                              : "CONNECTING");
    lv_obj_set_style_border_color(assistant_overlay_, lv_color_hex(color), 0);
    lv_obj_remove_flag(assistant_overlay_, LV_OBJ_FLAG_HIDDEN);
    lv_anim_delete(assistant_orb_, nullptr);
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, assistant_orb_);
    lv_anim_set_exec_cb(&animation, [](void* object, int32_t opacity) {
        lv_obj_set_style_opa(static_cast<lv_obj_t*>(object), static_cast<lv_opa_t>(opacity), 0);
    });
    lv_anim_set_values(&animation, 150, 255);
    lv_anim_set_duration(&animation, state == kDeviceStateSpeaking ? 450 : 850);
    lv_anim_set_playback_duration(&animation, state == kDeviceStateSpeaking ? 450 : 850);
    lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&animation);
}

void CodexScannerDisplay::SetStatus(const char* status) {
    if (dashboard_ == nullptr) {
        Display::SetStatus(status);
        return;
    }
    DisplayLockGuard lock(this);
    UpdateAssistantOverlay();
}

void CodexScannerDisplay::SetChatMessage(const char* role, const char* content) {
    if (role != nullptr && content != nullptr && std::strcmp(role, "user") == 0) {
        const auto intent = DashboardVoiceIntent(content);
        if (intent != DashboardVoiceCommand::None) {
            const std::string theme = intent == DashboardVoiceCommand::Kurocat     ? "kurocat"
                                      : intent == DashboardVoiceCommand::KurocatDay ? "kurocat-day"
                                      : intent == DashboardVoiceCommand::White       ? "white"
                                      : intent == DashboardVoiceCommand::Macintosh ? "macintosh"
                                      : intent == DashboardVoiceCommand::Arcade    ? "arcade"
                                                                                   : "codex";
            Application::GetInstance().Schedule([this, theme]() { SetDashboardTheme(theme); });
        }
        return;
    }
    // Keep spoken conversation off the dashboard, while retaining important
    // first-use Wi-Fi and activation instructions from the native app.
    if (role == nullptr || content == nullptr || content[0] == '\0' ||
        std::strcmp(role, "system") != 0)
        return;
    const auto state = Application::GetInstance().GetDeviceState();
    if (state != kDeviceStateIdle && state != kDeviceStateListening &&
        state != kDeviceStateSpeaking) {
        ShowNotification(content, 10000);
    }
}

void CodexScannerDisplay::ShowNotification(const std::string& text, int duration_ms) {
    ShowNotification(text.c_str(), duration_ms);
}

void CodexScannerDisplay::ShowNotification(const char* text, int duration_ms) {
    if (text == nullptr || notice_panel_ == nullptr)
        return;
    DisplayLockGuard lock(this);
    lv_label_set_text(notice_text_, text);
    notice_until_us_ = esp_timer_get_time() + static_cast<int64_t>(std::max(0, duration_ms)) * 1000;
    lv_obj_remove_flag(notice_panel_, LV_OBJ_FLAG_HIDDEN);
}

void CodexScannerDisplay::UpdateStatusBar(bool update_all) {
    // Native battery warnings, charging detection, and audio remain active.
    SpiLcdDisplay::UpdateStatusBar(update_all);
    int level = 0;
    bool charging = false, discharging = false;
    auto& board = Board::GetInstance();
    const bool has_battery = board.GetBatteryLevel(level, charging, discharging);
    float temperature = 0;
    const bool has_temperature = board.GetTemperature(temperature);
    if (has_temperature) {
        if (temperature >= 65)
            scanner_heat_limited_ = true;
        else if (temperature <= 60)
            scanner_heat_limited_ = false;
        SetScannerThermalLimited(scanner_heat_limited_);
    }
    DisplayLockGuard lock(this);
    if (dashboard_ == nullptr)
        return;
    if (has_temperature && temperature >= 75)
        lv_obj_remove_flag(high_temp_popup_, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(high_temp_popup_, LV_OBJ_FLAG_HIDDEN);
    UpdateAssistantOverlay();
    char text[24];
    UpdateMetrics();
    const int battery_level = has_battery ? std::clamp(level, 0, 100) : -1;
    if (battery_text_ != nullptr &&
        (battery_level != shown_battery_level_ || charging != shown_charging_)) {
        shown_battery_level_ = battery_level;
        shown_charging_ = charging;
        if (has_battery)
            std::snprintf(text, sizeof(text), "%s%d%%", charging ? "+" : "", battery_level);
        else
            std::snprintf(text, sizeof(text), "--%%");
        CodexDrawSetText(battery_text_, text);
        MacintoshSetText(mac_battery_, text);
        ArcadeSetBattery(arcade_dashboard_, text);
        WhiteSetBattery(white_dashboard_, battery_level);
        if (battery_level <= 0) {
            lv_obj_add_flag(cube_battery_fill_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_set_width(cube_battery_fill_, std::max(1, (battery_level * 14 + 99) / 100));
            lv_obj_set_style_bg_color(cube_battery_fill_,
                                      lv_color_hex(charging              ? kGreen
                                                   : battery_level <= 20 ? kRed
                                                                         : kYellow),
                                      0);
            lv_obj_remove_flag(cube_battery_fill_, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (esp_timer_get_time() >= notice_until_us_) {
        lv_obj_add_flag(notice_panel_, LV_OBJ_FLAG_HIDDEN);
    }
}

void CodexScannerDisplay::UpdateScanner(const std::vector<ScannerDevice>& devices, bool scanning,
                                        const std::string& filter) {
    // BLE discovery alone cannot supply layers/WPM/batteries. Keep those
    // fields unavailable until the real ZMK telemetry protocol is connected.
    (void)devices;
    (void)scanning;
    (void)filter;
}


