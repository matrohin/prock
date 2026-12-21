#pragma once

#include "base/containers.h"
#include "paths.h"
#include "readers/font_list_reader.h"
#include "theme.h"

struct PreferencesState {
  float update_period = 0.5f; // seconds, 0 = paused
  int target_fps = 60;
  int zoom_scale_pct = 100;
  int window_opacity_pct = 100;
  Path font_path = {};      // Custom UI TTF path, empty = default
  Path mono_font_path = {}; // Custom monospace TTF path, empty = default
  Path dump_dir = {};       // Core dump, empty = ~/prock/dumps
  Path recordings_dir = {}; // Recordings, empty = ~/prock/recordings
  Theme theme = eTheme_Light;
  bool show_preferences_modal = false;
  bool show_about_modal = false;
  bool show_licenses_modal = false;
  bool show_custom_colors = false;
  bool font_needs_reload = false; // Signal to reload font atlas
  bool show_debug_fps = false;    // Debug-only FPS overlay; flip in code
  bool show_menu_on_alt = false;
  bool cpu_per_core = false;
  bool auto_follow = true;
  bool y_auto_fit = true; // continuously auto-fit chart Y axes to data
  bool font_list_requested = false;
  bool font_list_received = false;
  bool prev_show_preferences = false;
  BumpArena font_list_arena;
  Array<FontEntry> font_list;
  // Shared by the font picker popups; reset when a picker opens.
  char font_filter[128] = {};

  ColorsConfig custom_colors;
};

struct ViewState;

void menu_bar_update(ViewState &view_state);
void menu_bar_draw(ViewState &view_state);
