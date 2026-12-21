#pragma once

#include "theme.h"

#include <chrono>

void style_control_rebuild(int zoom_pct, int opacity_pct);

void style_control_select_theme(Theme theme);

void style_control_override_custom_colors(const ColorsConfig &custom);

// The theme's configurable colors, with those its palette leaves to the stock
// ImGui style read back from that style.
ColorsConfig style_control_theme_colors(Theme theme);

void style_control_init(Theme theme, float monitor_scale, int target_fps);

void style_control_load_fonts(const char *font_path,
                              const char *mono_font_path);

// The monospaced font (JetBrains Mono unless the user overrides it), for
// data-dense UI like tables. Valid after style_control_load_fonts.
struct ImFont;
ImFont *style_control_mono_font();

void style_control_set_target_fps(int fps);
std::chrono::microseconds style_control_target_framerate();

enum AppColor : uint8_t {
  eAppColor_NewProcessRow,  // new-process row highlight (table bg overlay)
  eAppColor_DeadProcessRow, // dead-process row highlight (table bg overlay)
  eAppColor_ErrorText,      // error severity (notifications)
  eAppColor_WarningText,    // caution text (e.g. "requires root") + warnings
  eAppColor_InfoText,       // info severity (notifications)
  eAppColor_COUNT,
};

// App-specific colors, parallel to ImGuiStyle::Colors.
inline ImVec4 g_app_colors[eAppColor_COUNT];
inline ImU32 app_color_u32(const AppColor idx) {
  return ImGui::ColorConvertFloat4ToU32(g_app_colors[idx]);
}

bool is_color_set(const ImVec4 &c);
