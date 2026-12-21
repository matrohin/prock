#include "style_control.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverlength-strings"
#include "inter_font.h"
#include "jetbrains_mono_font.h"
#include "material_symbols_font.h"
#pragma GCC diagnostic pop

#include "constants.h"
#include "imgui.h"
#include "implot.h"
#include "misc/freetype/imgui_freetype.h"
#include "theme.h"
#include "views/icons.h"

#include <algorithm>

static float g_monitor_scale = 1.0f;
static ImFont *g_mono_font = nullptr;
static int g_applied_opacity = 0;
static int g_applied_zoom_scale = 0;
static ImGuiStyle g_base_style;

static std::chrono::microseconds g_target_rate;

static void apply_window_opacity(ImGuiStyle &style, const float opacity) {
  if (opacity >= 1.0f) {
    return;
  }
  static constexpr ImGuiCol tint_colors[] = {
      ImGuiCol_ChildBg,          ImGuiCol_DockingEmptyBg,
      ImGuiCol_MenuBarBg,        ImGuiCol_PopupBg,
      ImGuiCol_TitleBg,          ImGuiCol_TitleBgActive,
      ImGuiCol_TitleBgCollapsed, ImGuiCol_ScrollbarBg,
      ImGuiCol_TableHeaderBg,    ImGuiCol_TableRowBg,
      ImGuiCol_TableRowBgAlt,    ImGuiCol_Tab,
      ImGuiCol_TabHovered,       ImGuiCol_TabSelected,
      ImGuiCol_TabDimmed,        ImGuiCol_TabDimmedSelected,
      ImGuiCol_FrameBg,          ImGuiCol_FrameBgHovered,
      ImGuiCol_FrameBgActive,    ImGuiCol_Button,
      ImGuiCol_ButtonHovered,    ImGuiCol_ButtonActive,
  };
  style.Colors[ImGuiCol_WindowBg].w = opacity;
  for (const ImGuiCol col : tint_colors) {
    style.Colors[col].w = std::min(style.Colors[col].w, opacity);
  }
}

static void apply_plot_scale(const float scale) {
  const ImPlotStyle defaults;
  ImPlotStyle &live = ImPlot::GetStyle();
  const auto scaled = [scale](const ImVec2 v) {
    return ImVec2(v.x * scale, v.y * scale);
  };
  live.PlotBorderSize = defaults.PlotBorderSize * scale;
  live.MajorTickSize = scaled(defaults.MajorTickSize);
  live.MinorTickSize = scaled(defaults.MinorTickSize);
  live.MajorGridSize = scaled(defaults.MajorGridSize);
  live.MinorGridSize = scaled(defaults.MinorGridSize);
}

static void apply_plot_opacity(const float opacity) {
  ImPlotStyle &plot_style = ImPlot::GetStyle();
  plot_style.Colors[ImPlotCol_FrameBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

  if (opacity >= 1.0f) {
    plot_style.Colors[ImPlotCol_PlotBg] = IMPLOT_AUTO_COL;
    return;
  }
  ImVec4 plot = g_base_style.Colors[ImGuiCol_WindowBg];
  plot.w = opacity;
  plot_style.Colors[ImPlotCol_PlotBg] = plot;
}

void style_control_rebuild(const int zoom_pct, const int opacity_pct) {
  ZoneScoped;
  if (g_applied_zoom_scale == zoom_pct && g_applied_opacity == opacity_pct)
    return;

  ImGuiStyle &live = ImGui::GetStyle();
  ImGuiIO &io = ImGui::GetIO();

  const float zoom = zoom_pct / 100.0f;
  const float opacity = opacity_pct / 100.0f;

  live = g_base_style;
  live.ScaleAllSizes(g_monitor_scale * zoom);
  live.WindowRounding = 0.0f;
  apply_window_opacity(live, opacity);
  apply_plot_scale(g_monitor_scale * zoom);
  apply_plot_opacity(opacity);

  io.FontGlobalScale = zoom;
  g_applied_zoom_scale = zoom_pct;
  g_applied_opacity = opacity_pct;
}

static void apply_chart_colormap(const ImPlotColormap cmap) {
  ImPlot::GetStyle().Colormap = cmap;
  // Series colors are cached per item on first draw; drop the cache so any open
  // plots re-pick from the new colormap after a live theme switch.
  ImPlot::BustColorCache();
}

static void apply_geometry(ImGuiStyle &style) {
  constexpr float kRounding = 2.0f;
  style.WindowRounding = kRounding;
  style.ChildRounding = kRounding;
  style.FrameRounding = kRounding;
  style.PopupRounding = kRounding;
  style.GrabRounding = kRounding;
  style.TabRounding = kRounding;
  style.ScrollbarRounding = kRounding;

  // Slimmer scrollbars (default is 14)
  style.ScrollbarSize = 11.0f;
}

bool is_color_set(const ImVec4 &c) {
  return c.x != 0.0f || c.y != 0.0f || c.z != 0.0f || c.w != 0.0f;
}

static void update_color(ImVec4 *colors, const ColorsConfig &config, int to,
                         ConfigurableColor from, float alpha = 1.0f) {
  const ImVec4 &cfrom = config.colors[from];
  if (!is_color_set(cfrom)) return;

  colors[to] = with_alpha(cfrom, alpha);
}

static void apply_colors(const ColorsConfig &config, ImGuiStyle *dst) {
  ImGuiStyle *style = dst ? dst : &ImGui::GetStyle();
  ImVec4 *colors = style->Colors;

  // clang-format off
  update_color(colors, config, ImGuiCol_Text, eConfigurableColor_Text);
  update_color(colors, config, ImGuiCol_TextDisabled, eConfigurableColor_TextMuted);
  update_color(colors, config, ImGuiCol_InputTextCursor, eConfigurableColor_Text);
  update_color(colors, config, ImGuiCol_TextSelectedBg, eConfigurableColor_ElementBg);

  update_color(colors, config, ImGuiCol_WindowBg, eConfigurableColor_Background);
  update_color(colors, config, ImGuiCol_ChildBg, eConfigurableColor_Background, 0.00f);
  update_color(colors, config, ImGuiCol_PopupBg, eConfigurableColor_Panel);

  update_color(colors, config, ImGuiCol_Border, eConfigurableColor_Border);
  colors[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

  update_color(colors, config, ImGuiCol_FrameBg, eConfigurableColor_PanelAccent);
  update_color(colors, config, ImGuiCol_FrameBgHovered, eConfigurableColor_PanelAccentStrong);
  update_color(colors, config, ImGuiCol_FrameBgActive, eConfigurableColor_PanelAccentStrong, 0.7f);

  update_color(colors, config, ImGuiCol_TitleBg, eConfigurableColor_Background);
  update_color(colors, config, ImGuiCol_TitleBgActive, eConfigurableColor_Panel);
  update_color(colors, config, ImGuiCol_TitleBgCollapsed, eConfigurableColor_Background, 0.75f);

  update_color(colors, config, ImGuiCol_MenuBarBg, eConfigurableColor_Panel);

  update_color(colors, config, ImGuiCol_ScrollbarBg, eConfigurableColor_Background);
  update_color(colors, config, ImGuiCol_ScrollbarGrab, eConfigurableColor_PanelAccentStrong);
  update_color(colors, config, ImGuiCol_ScrollbarGrabHovered, eConfigurableColor_ElementHovered, 0.60f);
  update_color(colors, config, ImGuiCol_ScrollbarGrabActive, eConfigurableColor_ElementActive);

  update_color(colors, config, ImGuiCol_CheckMark, eConfigurableColor_Element);
  update_color(colors, config, ImGuiCol_CheckboxSelectedBg, eConfigurableColor_PanelAccentStrong);
  update_color(colors, config, ImGuiCol_SliderGrab, eConfigurableColor_Element);
  update_color(colors, config, ImGuiCol_SliderGrabActive, eConfigurableColor_ElementActive);

  update_color(colors, config, ImGuiCol_Button, eConfigurableColor_ElementBg);
  update_color(colors, config, ImGuiCol_ButtonHovered, eConfigurableColor_ElementBgHovered);
  update_color(colors, config, ImGuiCol_ButtonActive, eConfigurableColor_ElementBgActive);

  update_color(colors, config, ImGuiCol_Header, eConfigurableColor_ElementBg);
  update_color(colors, config, ImGuiCol_HeaderHovered, eConfigurableColor_ElementBgHovered);
  update_color(colors, config, ImGuiCol_HeaderActive, eConfigurableColor_ElementBgActive);

  update_color(colors, config, ImGuiCol_Separator, eConfigurableColor_Border);
  update_color(colors, config, ImGuiCol_SeparatorHovered, eConfigurableColor_ElementHovered, 0.60f);
  update_color(colors, config, ImGuiCol_SeparatorActive, eConfigurableColor_ElementActive);

  update_color(colors, config, ImGuiCol_ResizeGrip, eConfigurableColor_Element, 0.40f);
  update_color(colors, config, ImGuiCol_ResizeGripHovered, eConfigurableColor_ElementHovered, 0.55f);
  update_color(colors, config, ImGuiCol_ResizeGripActive, eConfigurableColor_ElementActive);


  update_color(colors, config, ImGuiCol_Tab, eConfigurableColor_PanelAccentStrong, 0.90f);
  update_color(colors, config, ImGuiCol_TabHovered, eConfigurableColor_ElementHovered, 0.50f);
  update_color(colors, config, ImGuiCol_TabSelected, eConfigurableColor_ElementBgActive);
  update_color(colors, config, ImGuiCol_TabSelectedOverline, eConfigurableColor_ElementHovered);
  update_color(colors, config, ImGuiCol_TabDimmed, eConfigurableColor_PanelAccent);
  update_color(colors, config, ImGuiCol_TabDimmedSelected, eConfigurableColor_PanelAccentStrong);
  update_color(colors, config, ImGuiCol_TabDimmedSelectedOverline, eConfigurableColor_Element, 0.0f);

  update_color(colors, config, ImGuiCol_DockingPreview, eConfigurableColor_ElementActive, 0.70f);
  update_color(colors, config, ImGuiCol_DockingEmptyBg, eConfigurableColor_Background);

  update_color(colors, config, ImGuiCol_TableHeaderBg, eConfigurableColor_Panel);
  update_color(colors, config, ImGuiCol_TableBorderStrong, eConfigurableColor_Border);
  update_color(colors, config, ImGuiCol_TableBorderLight, eConfigurableColor_Border);
  colors[ImGuiCol_TableRowBg]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
  update_color(colors, config, ImGuiCol_TableRowBgAlt, eConfigurableColor_Panel, 0.3f);

  update_color(colors, config, ImGuiCol_DragDropTarget, eConfigurableColor_ElementActive);
  update_color(colors, config, ImGuiCol_DragDropTargetBg, eConfigurableColor_Element, 0.15f);

  update_color(colors, config, ImGuiCol_NavCursor, eConfigurableColor_ElementActive);
  update_color(colors, config, ImGuiCol_NavWindowingHighlight, eConfigurableColor_Text, 0.70f);
  // Black dims in both dark and light palettes; a theme color would lighten
  // one. Stock ImGui themes (no palette) keep their own dims.
  if (is_color_set(config.colors[eConfigurableColor_Background])) {
    colors[ImGuiCol_NavWindowingDimBg]  = ImVec4(0.00f, 0.00f, 0.00f, 0.25f);
    colors[ImGuiCol_ModalWindowDimBg]   = ImVec4(0.00f, 0.00f, 0.00f, 0.30f);
  }
  update_color(colors, config, ImGuiCol_UnsavedMarker, eConfigurableColor_Element);
  update_color(colors, config, ImGuiCol_TextLink, eConfigurableColor_Info);

  /*
   * NOT DEFINED:
   * We're not using the ImGui plot functionality:
   *  ImGuiCol_PlotLines,
   *  ImGuiCol_PlotLinesHovered,
   *  ImGuiCol_PlotHistogram,
   *  ImGuiCol_PlotHistogramHovered,
   *
   * We're not using these flags:
   *  ImGuiCol_TreeLines
  */

  static_assert(ImGuiCol_COUNT == ImGuiCol_ModalWindowDimBg + 1, "Update the colors mapping!");


  update_color(g_app_colors, config, eAppColor_NewProcessRow, eConfigurableColor_Ok, 0.3f);
  update_color(g_app_colors, config, eAppColor_DeadProcessRow, eConfigurableColor_Err, 0.3f);
  update_color(g_app_colors, config, eAppColor_ErrorText, eConfigurableColor_Err);
  update_color(g_app_colors, config, eAppColor_WarningText, eConfigurableColor_Warn);
  update_color(g_app_colors, config, eAppColor_InfoText, eConfigurableColor_Info);

  static_assert(eAppColor_COUNT == eAppColor_InfoText + 1, "Update the colors mapping!");

  // clang-format on
}

// The style color apply_colors sets from a configurable color at full alpha,
// or ImGuiCol_COUNT when there is none.
static ImGuiCol style_color_of(const ConfigurableColor c) {
  switch (c) {
    // clang-format off
    case eConfigurableColor_Background:         return ImGuiCol_WindowBg;
    case eConfigurableColor_Border:             return ImGuiCol_Border;
    case eConfigurableColor_Panel:              return ImGuiCol_PopupBg;
    case eConfigurableColor_PanelAccent:        return ImGuiCol_FrameBg;
    case eConfigurableColor_PanelAccentStrong:  return ImGuiCol_FrameBgHovered;
    case eConfigurableColor_Element:            return ImGuiCol_CheckMark;
    case eConfigurableColor_ElementHovered:     return ImGuiCol_TabSelectedOverline;
    case eConfigurableColor_ElementActive:      return ImGuiCol_SliderGrabActive;
    case eConfigurableColor_ElementBg:          return ImGuiCol_Button;
    case eConfigurableColor_ElementBgHovered:   return ImGuiCol_ButtonHovered;
    case eConfigurableColor_ElementBgActive:    return ImGuiCol_ButtonActive;
    case eConfigurableColor_Text:               return ImGuiCol_Text;
    case eConfigurableColor_TextMuted:          return ImGuiCol_TextDisabled;
    case eConfigurableColor_Info:               return ImGuiCol_TextLink;
    case eConfigurableColor_Ok:
    case eConfigurableColor_Err:
    case eConfigurableColor_Warn:
    case eConfigurableColor_COUNT:              return ImGuiCol_COUNT;
    // clang-format on
  }
  return ImGuiCol_COUNT;
}

ColorsConfig style_control_theme_colors(const Theme theme) {
  const ThemeColors spec = theme_get_spec(theme);
  ColorsConfig result = spec.config;

  ImGuiStyle stock;
  if (spec.set_base_style) (*spec.set_base_style)(&stock);

  for (int c = eConfigurableColor_FIRST; c < eConfigurableColor_COUNT; c++) {
    const ImGuiCol col = style_color_of((ConfigurableColor)c);
    if (col != ImGuiCol_COUNT && !is_color_set(result.colors[c])) {
      result.colors[c] = stock.Colors[col];
    }
  }
  return result;
}

constexpr int kFirstCustomColormapTheme = eTheme_Nord;
static ImPlotColormap
    g_registered_colormaps[eTheme_COUNT - kFirstCustomColormapTheme + 2];

static ImPlotColormap
register_colormap_if_missing(const Theme theme,
                             const Array<const ImVec4> &plot_colors) {
  if (theme < kFirstCustomColormapTheme) return ImPlotColormap_Deep;

  ImPlotColormap &result =
      g_registered_colormaps[theme - kFirstCustomColormapTheme];

  if (result) return result;

  result = ImPlot::AddColormap(theme_codename(theme), plot_colors.data,
                               plot_colors.size);

  return result;
}

void style_control_select_theme(const Theme theme) {
  const ThemeColors colors = theme_get_spec(theme);
  const ImPlotColormap colormap =
      register_colormap_if_missing(theme, colors.config.plot_colors);

  if (colors.set_base_style) {
    (*colors.set_base_style)(&g_base_style);
  }

  apply_colors(colors.config, &g_base_style);
  apply_geometry(g_base_style);
  apply_chart_colormap(colormap);

  // The live style is only refreshed from g_base_style by
  // style_control_rebuild, which short-circuits on unchanged zoom/opacity.
  // Invalidate that gate so the next rebuild copies the new theme colors
  // through even when scale is unchanged.
  g_applied_zoom_scale = -1;
}

void style_control_override_custom_colors(const ColorsConfig &custom) {
  // For now we handle only the configurable colors array, but potentially in
  // the future we can also support overriding the plots array.
  apply_colors(custom, &g_base_style);
}

void style_control_init(const Theme theme, const float monitor_scale,
                        const int target_fps) {
  ZoneScoped;
  style_control_select_theme(theme);
  style_control_set_target_fps(target_fps);
  g_base_style.AntiAliasedLines = true;
  g_base_style.AntiAliasedLinesUseTex = true;
  g_base_style.AntiAliasedFill = true;

  g_monitor_scale = monitor_scale;

  ImPlotStyle &implot_style = ImPlot::GetStyle();
  implot_style.UseLocalTime = true;
  implot_style.UseISO8601 = true;
}

// Merge the embedded Material Symbols glyphs onto the last-added base font so
// context menus can prefix items with icons. GlyphMinAdvanceX makes every icon
// occupy a fixed gutter, which keeps menu labels aligned (see MenuItemEx).
static void merge_icon_font(ImGuiIO &io, const float scale) {
  ImFontConfig cfg;
  cfg.MergeMode = true;
  cfg.FontDataOwnedByAtlas = false;
  cfg.GlyphMinAdvanceX = BASE_FONT_SIZE * scale;
  // Merged fonts inherit the base font's baseline, but Material Symbols fill
  // the whole em above it, so they ride ~1px high. Nudge them down; ImGui snaps
  // and rescales this offset per bake, so it stays centered across zoom levels.
  cfg.GlyphOffset.y = BASE_FONT_SIZE * scale / 13.0f;
  static constexpr ImWchar range[] = {ICON_MIN_MD, ICON_MAX_MD, 0};
  io.Fonts->AddFontFromMemoryTTF(
      const_cast<unsigned char *>(material_symbols_ttf),
      material_symbols_ttf_size, BASE_FONT_SIZE * scale, &cfg, range);
}

// The bundled default UI font: Inter, embedded compressed (see inter_font.h).
static ImFont *add_inter(ImGuiIO &io, const float size,
                         const ImFontConfig *cfg) {
  return io.Fonts->AddFontFromMemoryCompressedBase85TTF(
      inter_compressed_data_base85, size, cfg);
}

// The bundled default monospace font: JetBrains Mono, embedded compressed.
static ImFont *add_jetbrains_mono(ImGuiIO &io, const float size,
                                  const ImFontConfig *cfg) {
  return io.Fonts->AddFontFromMemoryCompressedBase85TTF(
      jetbrains_mono_compressed_data_base85, size, cfg);
}

// Add the user's font if set and loadable, otherwise the bundled fallback.
static ImFont *add_font(ImGuiIO &io, const char *path, const float size,
                        const ImFontConfig *cfg,
                        ImFont *(*fallback)(ImGuiIO &, float,
                                            const ImFontConfig *)) {
  if (path && path[0] != '\0') {
    if (ImFont *font = io.Fonts->AddFontFromFileTTF(path, size, cfg)) {
      return font;
    }
  }
  return fallback(io, size, cfg);
}

void style_control_load_fonts(const char *font_path,
                              const char *mono_font_path) {
  ZoneScoped;
  ImGuiIO &io = ImGui::GetIO();
  io.Fonts->Clear();
  // FreeType light hinting: snap glyphs to the pixel grid vertically only (like
  // ClearType), keeping horizontal spacing intact. Crisper small UI text than
  // the unhinted stb_truetype default, without the chunkiness of full hinting.
  io.Fonts->FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;

  static constexpr ImWchar icon_exclude[] = {ICON_MIN_MD, ICON_MAX_MD, 0};
  ImFontConfig cfg;
  cfg.GlyphExcludeRanges = icon_exclude;

  const float size = BASE_FONT_SIZE * g_monitor_scale;
  add_font(io, font_path, size, &cfg, add_inter);
  merge_icon_font(io, g_monitor_scale);

  // The monospace font for data-dense UI; icons are merged into it too
  // because context menus can be submitted while it is pushed.
  g_mono_font = add_font(io, mono_font_path, size, &cfg, add_jetbrains_mono);
  merge_icon_font(io, g_monitor_scale);
}

ImFont *style_control_mono_font() { return g_mono_font; }

void style_control_set_target_fps(const int fps) {
  g_target_rate = std::chrono::microseconds(1'000'000 / fps);
}

std::chrono::microseconds style_control_target_framerate() {
  return g_target_rate;
}
