#include "theme.h"

//////////////////////////////// NORD ////////////////////////////////

// Polar Night (dark backgrounds)
constexpr ImVec4 kNord0(0.18f, 0.20f, 0.25f, 1.00f); // #2E3440
constexpr ImVec4 kNord1(0.23f, 0.26f, 0.32f, 1.00f); // #3B4252
constexpr ImVec4 kNord2(0.26f, 0.30f, 0.37f, 1.00f); // #434C5E
constexpr ImVec4 kNord3(0.30f, 0.34f, 0.42f, 1.00f); // #4C566A
// Snow Storm (light text)
constexpr ImVec4 kNord4(0.85f, 0.87f, 0.91f, 1.00f); // #D8DEE9
// Frost (blue accents)
constexpr ImVec4 kNord7(0.56f, 0.74f, 0.73f, 1.00f);  // #8FBCBB
constexpr ImVec4 kNord8(0.53f, 0.75f, 0.82f, 1.00f);  // #88C0D0
constexpr ImVec4 kNord9(0.51f, 0.63f, 0.76f, 1.00f);  // #81A1C1
constexpr ImVec4 kNord10(0.37f, 0.51f, 0.67f, 1.00f); // #5E81AC
// Aurora (accent colors)
constexpr ImVec4 kNord11(0.75f, 0.38f, 0.42f, 1.00f); // #BF616A red
constexpr ImVec4 kNord12(0.82f, 0.53f, 0.44f, 1.00f); // #D08770 orange
constexpr ImVec4 kNord13(0.92f, 0.80f, 0.55f, 1.00f); // #EBCB8B yellow
constexpr ImVec4 kNord14(0.64f, 0.75f, 0.55f, 1.00f); // #A3BE8C green
constexpr ImVec4 kNord15(0.71f, 0.56f, 0.68f, 1.00f); // #B48EAD purple

constexpr ImVec4 kNordColormap[] = {kNord8,  kNord14, kNord13, kNord15, kNord11,
                                    kNord10, kNord12, kNord7,  kNord9,  kNord4};

static ThemeColors nord_colors() {
  ThemeColors result = {};
  result.set_base_style = &ImGui::StyleColorsDark;
  result.plot_colors = Array<const ImVec4>::static_array(kNordColormap);

  result.colors[eConfigurableColor_Background] = kNord0;
  result.colors[eConfigurableColor_Border] = with_alpha(kNord3, 0.5f);
  result.colors[eConfigurableColor_Panel] = kNord1;
  result.colors[eConfigurableColor_PanelAccent] = kNord2;
  result.colors[eConfigurableColor_PanelAccentStrong] = kNord3;

  result.colors[eConfigurableColor_Element] = kNord9;
  result.colors[eConfigurableColor_ElementHovered] = kNord8;
  result.colors[eConfigurableColor_ElementActive] = kNord10;
  result.colors[eConfigurableColor_ElementBg] = with_alpha(kNord9, 0.40f);
  result.colors[eConfigurableColor_ElementBgHovered] =
      with_alpha(kNord8, 0.60f);
  result.colors[eConfigurableColor_ElementBgActive] =
      with_alpha(kNord10, 0.80f);

  result.colors[eConfigurableColor_Text] = kNord4;
  // nord3 (the standard "comment" tone) is only ~1.7:1 on nord0 - too faint
  // for grayed rows and disabled text. Use a lighter Snow-Storm-ward gray.
  result.colors[eConfigurableColor_TextMuted] =
      ImVec4(0.55f, 0.60f, 0.68f, 1.00f);

  result.colors[eConfigurableColor_Ok] = kNord14;
  result.colors[eConfigurableColor_Err] = kNord11;
  result.colors[eConfigurableColor_Warn] = kNord13;
  result.colors[eConfigurableColor_Info] = kNord8;

  static_assert(eConfigurableColor_COUNT == eConfigurableColor_Info + 1);

  return result;
}

////////////////////////////// ONE NORD //////////////////////////////

// OneNord: Nord structure + One Dark's more saturated accents
// Polar Night (slightly darker than Nord for more contrast)
constexpr ImVec4 kOneNord0(0.12f, 0.13f, 0.16f, 1.00f); // #1E2127
constexpr ImVec4 kOneNord1(0.16f, 0.17f, 0.20f, 1.00f); // #282C34
constexpr ImVec4 kOneNord2(0.18f, 0.19f, 0.23f, 1.00f); // #2C313A
constexpr ImVec4 kOneNord3(0.24f, 0.27f, 0.32f, 1.00f); // #3E4451
constexpr ImVec4 kOneNord4(0.29f, 0.32f, 0.39f, 1.00f); // #4B5263
// Snow Storm (brighter text than Nord)
constexpr ImVec4 kOneNordFg(0.93f, 0.95f, 0.96f, 1.00f);  // #ECEFF4 (nord6)
constexpr ImVec4 kOneNordFg2(0.78f, 0.80f, 0.84f, 1.00f); // #C8CCD4
// Frost (more saturated than Nord)
constexpr ImVec4 kOneNordCyan(0.34f, 0.71f, 0.76f, 1.00f);  // #56B6C2
constexpr ImVec4 kOneNordBlue(0.38f, 0.69f, 0.94f, 1.00f);  // #61AFEF
constexpr ImVec4 kOneNordBlue2(0.29f, 0.55f, 0.72f, 1.00f); // #4B8DB8
// Aurora (more saturated than Nord)
constexpr ImVec4 kOneNordRed(0.88f, 0.42f, 0.46f, 1.00f);    // #E06C75
constexpr ImVec4 kOneNordYellow(0.90f, 0.75f, 0.48f, 1.00f); // #E5C07B
constexpr ImVec4 kOneNordGreen(0.60f, 0.76f, 0.47f, 1.00f);  // #98C379
constexpr ImVec4 kOneNordMagenta(0.78f, 0.47f, 0.87f, 1.0f);
constexpr ImVec4 kOneNordOrange(0.82f, 0.60f, 0.40f, 1.0f);
constexpr ImVec4 kOneNordGray(0.67f, 0.70f, 0.75f, 1.0f);

constexpr ImVec4 kOneNordColormap[] = {
    kOneNordBlue, kOneNordGreen,  kOneNordYellow, kOneNordMagenta, kOneNordRed,
    kOneNordCyan, kOneNordOrange, kOneNordGray,   kOneNordBlue2};

static ThemeColors onenord_colors() {
  ThemeColors result = {};
  result.set_base_style = &ImGui::StyleColorsDark;
  result.plot_colors = Array<const ImVec4>::static_array(kOneNordColormap);

  result.colors[eConfigurableColor_Background] = kOneNord0;
  result.colors[eConfigurableColor_Border] = kOneNord3;
  result.colors[eConfigurableColor_Panel] = kOneNord1;
  result.colors[eConfigurableColor_PanelAccent] = kOneNord3;
  result.colors[eConfigurableColor_PanelAccentStrong] = kOneNord4;

  result.colors[eConfigurableColor_Element] = kOneNordBlue2;
  result.colors[eConfigurableColor_ElementHovered] = kOneNordBlue;
  result.colors[eConfigurableColor_ElementActive] = kOneNordCyan;
  result.colors[eConfigurableColor_ElementBg] =
      with_alpha(kOneNordBlue2, 0.40f);
  result.colors[eConfigurableColor_ElementBgHovered] =
      with_alpha(kOneNordBlue, 0.60f);
  result.colors[eConfigurableColor_ElementBgActive] =
      with_alpha(kOneNordCyan, 0.80f);

  result.colors[eConfigurableColor_Text] = kOneNordFg;
  result.colors[eConfigurableColor_TextMuted] = kOneNordFg2;

  result.colors[eConfigurableColor_Ok] = kOneNordGreen;
  result.colors[eConfigurableColor_Err] = kOneNordRed;
  result.colors[eConfigurableColor_Warn] = kOneNordYellow;
  result.colors[eConfigurableColor_Info] = kOneNordBlue;

  static_assert(eConfigurableColor_COUNT == eConfigurableColor_Info + 1);

  return result;
}

////////////////////////// EVERFOREST DARK ///////////////////////////

constexpr ImVec4 kEverDarkBg0(0.176f, 0.208f, 0.231f, 1.00f);     // #2d353b
constexpr ImVec4 kEverDarkBg1(0.204f, 0.247f, 0.267f, 1.00f);     // #343f44
constexpr ImVec4 kEverDarkBg2(0.239f, 0.282f, 0.302f, 1.00f);     // #3d484d
constexpr ImVec4 kEverDarkBg3(0.278f, 0.322f, 0.345f, 1.00f);     // #475258
constexpr ImVec4 kEverDarkBgGreen(0.259f, 0.314f, 0.278f, 1.00f); // #425047
constexpr ImVec4 kEverDarkFg(0.827f, 0.776f, 0.667f, 1.00f);      // #d3c6aa
constexpr ImVec4 kEverDarkGrey(0.522f, 0.573f, 0.537f, 1.00f);    // #859289
constexpr ImVec4 kEverDarkRed(0.902f, 0.494f, 0.502f, 1.00f);     // #e67e80
constexpr ImVec4 kEverDarkOrange(0.902f, 0.596f, 0.459f, 1.0f);   // #e69875
constexpr ImVec4 kEverDarkYellow(0.859f, 0.737f, 0.498f, 1.00f);  // #dbbc7f
constexpr ImVec4 kEverDarkGreen(0.655f, 0.753f, 0.502f, 1.00f);   // #a7c080
constexpr ImVec4 kEverDarkAqua(0.514f, 0.753f, 0.573f, 1.00f);    // #83c092
constexpr ImVec4 kEverDarkBlue(0.498f, 0.733f, 0.702f, 1.00f);    // #7fbbb3
constexpr ImVec4 kEverDarkPurple(0.839f, 0.600f, 0.714f, 1.0f);   // #d699b6

constexpr ImVec4 kEverDarkColormap[] = {
    kEverDarkBlue, kEverDarkGreen,  kEverDarkYellow, kEverDarkOrange,
    kEverDarkRed,  kEverDarkPurple, kEverDarkAqua};

static ThemeColors everforest_dark_colors() {
  ThemeColors result = {};
  result.set_base_style = &ImGui::StyleColorsDark;
  result.plot_colors = Array<const ImVec4>::static_array(kEverDarkColormap);

  result.colors[eConfigurableColor_Background] = kEverDarkBg0;
  result.colors[eConfigurableColor_Border] = kEverDarkBg3;
  result.colors[eConfigurableColor_Panel] = kEverDarkBg1;
  result.colors[eConfigurableColor_PanelAccent] = kEverDarkBg2;
  result.colors[eConfigurableColor_PanelAccentStrong] = kEverDarkBg3;

  result.colors[eConfigurableColor_Element] = kEverDarkGreen;
  result.colors[eConfigurableColor_ElementHovered] = kEverDarkGreen;
  result.colors[eConfigurableColor_ElementActive] = kEverDarkAqua;
  result.colors[eConfigurableColor_ElementBg] = kEverDarkBgGreen;
  result.colors[eConfigurableColor_ElementBgHovered] =
      with_alpha(kEverDarkGreen, 0.30f);
  result.colors[eConfigurableColor_ElementBgActive] =
      with_alpha(kEverDarkAqua, 0.40f);

  result.colors[eConfigurableColor_Text] = kEverDarkFg;
  result.colors[eConfigurableColor_TextMuted] = kEverDarkGrey;

  result.colors[eConfigurableColor_Ok] = kEverDarkGreen;
  result.colors[eConfigurableColor_Err] = kEverDarkRed;
  result.colors[eConfigurableColor_Warn] = kEverDarkYellow;
  result.colors[eConfigurableColor_Info] = kEverDarkBlue;

  static_assert(eConfigurableColor_COUNT == eConfigurableColor_Info + 1);

  return result;
}

///////////////////////// DEFAULT THEMES /////////////////////////////

static void app_colors_dark(ThemeColors &config) {
  config.colors[eConfigurableColor_Ok] = ImVec4(0.24f, 0.75f, 0.24f, 1.0f);
  config.colors[eConfigurableColor_Err] = ImVec4(0.80f, 0.27f, 0.27f, 1.0f);
  config.colors[eConfigurableColor_Warn] = ImVec4(1.00f, 0.75f, 0.24f, 1.00f);
  config.colors[eConfigurableColor_Info] = ImVec4(0.40f, 0.66f, 0.96f, 1.00f);
}

static void app_colors_light(ThemeColors &config) {
  config.colors[eConfigurableColor_Ok] = ImVec4(0.16f, 0.63f, 0.16f, 1.0f);
  config.colors[eConfigurableColor_Err] = ImVec4(0.78f, 0.22f, 0.22f, 1.0f);
  config.colors[eConfigurableColor_Warn] = ImVec4(0.67f, 0.35f, 0.00f, 1.00f);
  config.colors[eConfigurableColor_Info] = ImVec4(0.10f, 0.40f, 0.75f, 1.00f);
}

static ThemeColors dark_colors() {
  ThemeColors result = {};
  result.set_base_style = &ImGui::StyleColorsDark;
  app_colors_dark(result);
  return result;
}

static ThemeColors light_colors() {
  ThemeColors result = {};
  result.set_base_style = &ImGui::StyleColorsLight;
  app_colors_light(result);
  return result;
}

static ThemeColors classic_colors() {
  ThemeColors result = {};
  result.set_base_style = &ImGui::StyleColorsClassic;
  app_colors_dark(result);
  return result;
}

ThemeColors theme_get_spec(Theme theme) {
  switch (theme) {
  case eTheme_Dark:
  case eTheme_COUNT:
    return dark_colors();
  case eTheme_Light:
    return light_colors();
  case eTheme_Classic:
    return classic_colors();
  case eTheme_Nord:
    return nord_colors();
  case eTheme_Onenord:
    return onenord_colors();
  case eTheme_EverforestDark:
    return everforest_dark_colors();
  };
  return dark_colors();
}
