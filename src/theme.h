// Theme implementations adapted from:
// - Nord (MIT, (c) Sven Greb) https://github.com/nordtheme/nord
// - OneNord blends Nord with Atom One Dark (MIT, (c) GitHub Inc.)
// - Everforest (MIT, (c) sainnhe) https://github.com/sainnhe/everforest

#pragma once

#include <cstring>

#include "base/containers.h"
#include "imgui.h"

enum Theme {
  eTheme_FIRST,
  eTheme_Dark = eTheme_FIRST,
  eTheme_Light,
  eTheme_Classic,
  eTheme_Nord,
  eTheme_Onenord,
  eTheme_EverforestDark,
  eTheme_COUNT
};

inline const char *theme_ui_name(const Theme theme) {
  switch (theme) {
  case eTheme_Dark:
    return "Dark";
  case eTheme_Light:
    return "Light";
  case eTheme_Classic:
    return "Classic";
  case eTheme_Nord:
    return "Nord";
  case eTheme_Onenord:
    return "OneNord";
  case eTheme_EverforestDark:
    return "Everforest Dark";
  default:
    return "Unknown";
  }
}

inline Theme theme_from_codename(const char *str) {
  if (strcmp(str, "Light") == 0) return eTheme_Light;
  if (strcmp(str, "Classic") == 0) return eTheme_Classic;
  if (strcmp(str, "Nord") == 0) return eTheme_Nord;
  if (strcmp(str, "OneNord") == 0) return eTheme_Onenord;
  if (strcmp(str, "EverforestDark") == 0) return eTheme_EverforestDark;
  return eTheme_Dark;
}

inline const char *theme_codename(const Theme theme) {
  switch (theme) {
  case eTheme_Dark:
    return "Dark";
  case eTheme_Light:
    return "Light";
  case eTheme_Classic:
    return "Classic";
  case eTheme_Nord:
    return "Nord";
  case eTheme_Onenord:
    return "OneNord";
  case eTheme_EverforestDark:
    return "EverforestDark";
  default:
    return "Unknown";
  }
}

enum ConfigurableColor {
  eConfigurableColor_Background,
  eConfigurableColor_Border,
  eConfigurableColor_Panel,
  eConfigurableColor_PanelAccent,
  eConfigurableColor_PanelAccentStrong,
  eConfigurableColor_Element,
  eConfigurableColor_ElementHovered,
  eConfigurableColor_ElementActive,
  eConfigurableColor_ElementBg,
  eConfigurableColor_ElementBgHovered,
  eConfigurableColor_ElementBgActive,
  eConfigurableColor_Text,
  eConfigurableColor_TextMuted,
  eConfigurableColor_Ok,
  eConfigurableColor_Err,
  eConfigurableColor_Warn,
  eConfigurableColor_Info,
  eConfigurableColor_COUNT,
};

using SetBaseStyleFn = void (*)(ImGuiStyle *);

struct ColorsConfig {
  ImVec4 colors[eConfigurableColor_COUNT];
  Array<const ImVec4> plot_colors;
};

struct ThemeColors {
  ColorsConfig config;
  SetBaseStyleFn set_base_style;
};

ThemeColors theme_get_spec(Theme theme);

inline ImVec4 with_alpha(const ImVec4 c, const float a = 1.0f) {
  return ImVec4(c.x, c.y, c.z, c.w * a);
}
