#include "app.h"

#include "actions/elevate.h"
#include "base/algorithms.h"
#include "views/entry.h"
#include "views/vim_nav.h"

#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <imgui.h>
#include <implot.h>
#include <misc/freetype/imgui_freetype.h>

#include <GLES2/gl2.h>
#include <GLFW/glfw3.h>

#include <cmath>
#include <cstdio>
#include <fcntl.h>
#include <linux/limits.h>
#include <sys/stat.h>

// UNITY BUILD:
#include "actions/direct.cpp"
#include "actions/dump_writer.cpp"
#include "actions/elevate.cpp"
#include "actions/on_demand_actions.cpp"
#include "base/base.cpp"
#include "paths.cpp"
#include "playback/player.cpp"
#include "playback/recorder.cpp"
#include "readers/beader.cpp"
#include "readers/environ_reader.cpp"
#include "readers/font_list_reader.cpp"
#include "readers/library_reader.cpp"
#include "readers/on_demand_reader.cpp"
#include "readers/open_files_reader.cpp"
#include "readers/port_scan_reader.cpp"
#include "readers/proc_util.cpp"
#include "readers/process_stat.cpp"
#include "readers/properties_reader.cpp"
#include "readers/smaps_reader.cpp"
#include "readers/sock_diag.cpp"
#include "readers/socket_reader.cpp"
#include "readers/username.cpp"
#include "state/serialize.cpp"
#include "state/state.cpp"
#include "style_control.cpp"
#include "theme.cpp"
#include "tracy/Tracy.hpp"
#include "views/brief_table.cpp"
#include "views/brief_table_logic.cpp"
#include "views/command_palette.cpp"
#include "views/cpu_chart.cpp"
#include "views/entry.cpp"
#include "views/environ_viewer.cpp"
#include "views/io_chart.cpp"
#include "views/library_viewer.cpp"
#include "views/mem_chart.cpp"
#include "views/menu_bar.cpp"
#include "views/notifications.cpp"
#include "views/on_demand_common.cpp"
#include "views/open_files_viewer.cpp"
#include "views/path_elide.cpp"
#include "views/ports_viewer.cpp"
#include "views/process_host.cpp"
#include "views/process_window_flags.cpp"
#include "views/properties_viewer.cpp"
#include "views/replay_controls.cpp"
#include "views/smaps_viewer.cpp"
#include "views/socket_format.cpp"
#include "views/socket_viewer.cpp"
#include "views/system_cpu_chart.cpp"
#include "views/system_io_chart.cpp"
#include "views/system_mem_chart.cpp"
#include "views/system_net_chart.cpp"
#include "views/threads_viewer.cpp"
#include "views/ui.cpp"
#include "views/vim_nav.cpp"

constexpr off_t SETTINGS_MAX_BYTES = 1 << 20;

static const char *DEFAULT_INI = R"(
[Window][prock]
Pos=0,0
Size=1280,692
Collapsed=0

[Window][Debug##Default]
Pos=60,60
Size=400,400
Collapsed=0

[Window][Process Table]
Pos=0,298
Size=1280,502
Collapsed=0
DockId=0x00000002,0

[Window][System CPU Usage]
Pos=642,19
Size=638,296
Collapsed=0
DockId=0x00000004,0

[Window][System Memory Usage]
Pos=0,19
Size=640,296
Collapsed=0
DockId=0x00000003,0

[Window][System I/O]
Pos=0,19
Size=640,296
Collapsed=0
DockId=0x00000003,1

[Window][System Network]
Pos=0,19
Size=640,296
Collapsed=0
DockId=0x00000003,2

[Window][###ProcessTable]
Pos=0,317
Size=1280,375
Collapsed=0
DockId=0x00000002,0

[Window][Ports]
Pos=0,317
Size=1280,375
Collapsed=0
DockId=0x00000002,1

[Docking][Data]
DockSpace     ID=0xF352448A Window=0xEA9D8568 Pos=0,19 Size=1280,673 Split=Y
  DockNode    ID=0x00000001 Parent=0xF352448A SizeRef=1280,296 Split=X Selected=0x8286D95C
    DockNode  ID=0x00000003 Parent=0x00000001 SizeRef=640,397 Selected=0x8286D95C
    DockNode  ID=0x00000004 Parent=0x00000001 SizeRef=638,397 Selected=0x49AB4810
  DockNode    ID=0x00000002 Parent=0xF352448A SizeRef=1280,502 CentralNode=1 Selected=0x67CD0030

[ViewSettings][SystemCpuChart]
Stacked=0
)";

static void glfw_error_callback(const int error, const char *description) {
  fprintf(stderr, "GLFW Error: %x: %s\n", error, description);
}

// See https://github.com/ocornut/imgui/issues/1206
// Sometimes imgui needs second frame update to handle some UI without delays.
// Reproducible example: context menus
static int g_needs_updates = 1;

// Window resizes as framebuffer-size events that do not enqueue any ImGui event
static bool g_framebuffer_resized = false;

static void maintaining_second_update(GLFWwindow * /*window*/, int /*button*/,
                                      int /*action*/, int /*mods*/) {
  g_needs_updates = 2;
}

// Keyboard nav applies a move request one frame after scoring it, and held
// keys autorepeat as GLFW_REPEAT events that enqueue no ImGui event — both
// need follow-up frames the wait-for-events loop would not produce otherwise.
static void key_maintaining_second_update(GLFWwindow * /*window*/, int /*key*/,
                                          int /*scancode*/, int /*action*/,
                                          int /*mods*/) {
  g_needs_updates = 2;
}

static void framebuffer_size_callback(GLFWwindow * /*window*/, int /*width*/,
                                      int /*height*/) {
  g_framebuffer_resized = true;
}

static void load_borrowed_settings(const char *path) {
  const int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
  struct stat st;
  if (fd < 0 || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
      st.st_size > SETTINGS_MAX_BYTES) {
    if (fd >= 0) close(fd);
    ImGui::LoadIniSettingsFromMemory(DEFAULT_INI);
    return;
  }

  BumpArena arena = BumpArena::create();
  const size_t size = static_cast<size_t>(st.st_size);
  char *buf = arena.alloc_string(size);
  size_t len = 0;
  while (len < size) {
    const ssize_t r = read(fd, buf + len, size - len);
    if (r < 0 && errno == EINTR) continue;
    if (r <= 0) break;
    len += static_cast<size_t>(r);
  }
  close(fd);

  if (len > 0) {
    ImGui::LoadIniSettingsFromMemory(buf, len);
  } else {
    ImGui::LoadIniSettingsFromMemory(DEFAULT_INI);
  }
  arena.destroy();
}

namespace {

enum SettingsType {
  eSettingsType_Bool,
  eSettingsType_Int,
  eSettingsType_Float,
  eSettingsType_Path,
  eSettingsType_Theme,
  eSettingsType_Color,
};

struct SettingsDecl {
  const char *prefix;
  SettingsType type;
  void *value;
};

struct SettingsRootDecl {
  Array<SettingsDecl> brief_table;
  Array<SettingsDecl> system_cpu_chart;
  Array<SettingsDecl> preferences;
  ViewState *view_state;
};

} // namespace

static void set_path_setting(const char *path, Path *out) {
  if (g_borrowed_config) return;
  const size_t len = strlen(path);
  if (len < PATH_LIMIT) memcpy(*out, path, len + 1);
}

static Array<SettingsDecl>
view_settings_brief_table_declarations(BumpArena &arena, ViewState *s) {
  Array<SettingsDecl> result = Array<SettingsDecl>::create(arena, 1);
  result.data[0] = {"TreeMode=", eSettingsType_Bool,
                    &s->brief_table_state.tree_mode};
  return result;
}

static Array<SettingsDecl>
view_settings_system_cpu_chart_declarations(BumpArena &arena, ViewState *s) {
  Array<SettingsDecl> result = Array<SettingsDecl>::create(arena, 1);
  result.data[0] = {"Stacked=", eSettingsType_Bool,
                    &s->system_cpu_chart_state.stacked};
  return result;
}

static Array<SettingsDecl>
view_settings_preferences_declarations(BumpArena &arena, ViewState *s) {
  Array<SettingsDecl> result = Array<SettingsDecl>::create(arena, 28);
  SettingsDecl *r = result.data;

  // clang-format off
  PreferencesState &p = s->preferences_state;
  r[0]  = {"CpuPerCore=",       eSettingsType_Bool, &p.cpu_per_core};
  r[1]  = {"ShowMenuOnAlt=",    eSettingsType_Bool, &p.show_menu_on_alt};
  r[2]  = {"Theme=",            eSettingsType_Theme,&p.theme};
  r[3]  = {"TargetFPS=",        eSettingsType_Int,  &p.target_fps};
  r[4]  = {"ZoomScalePct=",     eSettingsType_Int,  &p.zoom_scale_pct};
  r[5]  = {"WindowOpacityPct=", eSettingsType_Int,  &p.window_opacity_pct};
  r[6]  = {"UpdatePeriod=",     eSettingsType_Float,&p.update_period};
  r[7]  = {"FontPath=",         eSettingsType_Path, &p.font_path};
  r[8]  = {"MonoFontPath=",     eSettingsType_Path, &p.mono_font_path};
  r[9]  = {"DumpDir=",          eSettingsType_Path, &p.dump_dir};
  r[10] = {"RecordingsDir=",    eSettingsType_Path, &p.recordings_dir};

  ImVec4 *col = p.custom_colors.colors;
  r[11] = {"CustomColorBackground=",        eSettingsType_Color, &col[eConfigurableColor_Background]};
  r[12] = {"CustomColorBorder=",            eSettingsType_Color, &col[eConfigurableColor_Border]};
  r[13] = {"CustomColorPanel=",             eSettingsType_Color, &col[eConfigurableColor_Panel]};
  r[14] = {"CustomColorPanelAccent=",       eSettingsType_Color, &col[eConfigurableColor_PanelAccent]};
  r[15] = {"CustomColorPanelAccentStrong=", eSettingsType_Color, &col[eConfigurableColor_PanelAccentStrong]};
  r[16] = {"CustomColorElement=",           eSettingsType_Color, &col[eConfigurableColor_Element]};
  r[17] = {"CustomColorElementHovered=",    eSettingsType_Color, &col[eConfigurableColor_ElementHovered]};
  r[18] = {"CustomColorElementActive=",     eSettingsType_Color, &col[eConfigurableColor_ElementActive]};
  r[19] = {"CustomColorElementBg=",         eSettingsType_Color, &col[eConfigurableColor_ElementBg]};
  r[20] = {"CustomColorElementBgHovered=",  eSettingsType_Color, &col[eConfigurableColor_ElementBgHovered]};
  r[21] = {"CustomColorElementBgActive=",   eSettingsType_Color, &col[eConfigurableColor_ElementBgActive]};
  r[22] = {"CustomColorText=",              eSettingsType_Color, &col[eConfigurableColor_Text]};
  r[23] = {"CustomColorTextMuted=",         eSettingsType_Color, &col[eConfigurableColor_TextMuted]};
  r[24] = {"CustomColorOk=",                eSettingsType_Color, &col[eConfigurableColor_Ok]};
  r[25] = {"CustomColorErr=",               eSettingsType_Color, &col[eConfigurableColor_Err]};
  r[26] = {"CustomColorWarn=",              eSettingsType_Color, &col[eConfigurableColor_Warn]};
  r[27] = {"CustomColorInfo=",              eSettingsType_Color, &col[eConfigurableColor_Info]};
  // clang-format on

  return result;
}

static SettingsRootDecl *view_settings_root_declaration(BumpArena &arena,
                                                        ViewState *s) {
  SettingsRootDecl *result = arena.alloc<SettingsRootDecl>();
  result->system_cpu_chart =
      view_settings_system_cpu_chart_declarations(arena, s);
  result->brief_table = view_settings_brief_table_declarations(arena, s);
  result->preferences = view_settings_preferences_declarations(arena, s);
  result->view_state = s;
  return result;
}

static int str_check_prefix(const char *prefix, const char *value) {
  const int len = strlen(prefix);
  if (strncmp(value, prefix, len) == 0) {
    return len;
  }
  return -1;
}

static void *view_settings_read_open(ImGuiContext *,
                                     ImGuiSettingsHandler *handler,
                                     const char *name) {
  if (strcmp(name, "SystemCpuChart") == 0) {
    return &((SettingsRootDecl *)handler->UserData)->system_cpu_chart;
  }
  if (strcmp(name, "ProcessTable") == 0) {
    return &((SettingsRootDecl *)handler->UserData)->brief_table;
  }
  if (strcmp(name, "Preferences") == 0) {
    return &((SettingsRootDecl *)handler->UserData)->preferences;
  }
  return nullptr;
}

static bool is_valid_color(const ImVec4 &vval) {
  return std::isfinite(vval.x) && std::isfinite(vval.y) &&
         std::isfinite(vval.z) && std::isfinite(vval.w);
}

static void view_settings_read_line(ImGuiContext *, ImGuiSettingsHandler *,
                                    void *entry, const char *line) {
  Array<SettingsDecl> *decls = static_cast<Array<SettingsDecl> *>(entry);
  if (!decls) return;

  int val = 0;
  float fval = 0;
  ImVec4 vval = {};

  for (SettingsDecl &decl : *decls) {
    const int prefix_len = str_check_prefix(decl.prefix, line);
    if (prefix_len == -1) continue;

    line += prefix_len;
    switch (decl.type) {
    case eSettingsType_Bool:
      if (sscanf(line, "%d", &val) == 1) {
        *((bool *)decl.value) = val != 0;
      }
      break;
    case eSettingsType_Int:
      if (sscanf(line, "%d", &val) == 1) {
        *((int *)decl.value) = val;
      }
      break;
    case eSettingsType_Float:
      if (sscanf(line, "%f", &fval) == 1 && std::isfinite(fval)) {
        *((float *)decl.value) = fval;
      }
      break;
    case eSettingsType_Path:
      set_path_setting(line, (Path *)decl.value);
      break;
    case eSettingsType_Theme: {
      // BACKCOMPAT: migration of Enemymouse removal, 2026-12-06, remove later
      int &out = *((int *)decl.value);
      if (sscanf(line, "%d", &val) == 1) {
        if (val < 3)
          out = val;
        else if (val == 3)
          out = 0;
        else
          out = val - 1;
      } else {
        out = theme_from_codename(line);
      }
      break;
    }
    case eSettingsType_Color:
      if (sscanf(line, "{%f,%f,%f,%f}", &vval.x, &vval.y, &vval.z, &vval.w) ==
              4 &&
          is_valid_color(vval)) {
        *((ImVec4 *)decl.value) = vval;
      }
      break;
    }

    return;
  }
}

static void view_settings_apply_all(ImGuiContext * /*ctx*/,
                                    ImGuiSettingsHandler *handler) {
  SettingsRootDecl *root = static_cast<SettingsRootDecl *>(handler->UserData);
  if (!root) return;

  ViewState &s = *root->view_state;
  PreferencesState &p = s.preferences_state;

  verify_in_range(eTheme_FIRST, eTheme_COUNT, &p.theme);
  clamp(TARGET_FPS_MIN, TARGET_FPS_MAX, &p.target_fps);
  clamp(ZOOM_MIN_PCT, ZOOM_MAX_PCT, &p.zoom_scale_pct);
  clamp(0, 100, &p.window_opacity_pct);
  clamp(0.0f, UPDATE_PERIOD_MAX_SEC, &p.update_period);

  // Where we write follows our own $HOME, not the borrowed settings: a
  // borrowed DumpDir would be picking a path for root.
  if (p.dump_dir[0] == '\0') {
    dump_writer_default_dir(&p.dump_dir);
  }
  if (p.recordings_dir[0] == '\0') {
    recorder_default_dir(&p.recordings_dir);
  }
}

static void view_settings_write_section(ImGuiTextBuffer *buf,
                                        const char *root_name,
                                        const char *section_name,
                                        const Array<SettingsDecl> &decls) {
  buf->appendf("[%s][%s]\n", root_name, section_name);
  for (const SettingsDecl &decl : decls) {
    buf->appendf("%s", decl.prefix);
    switch (decl.type) {
    case eSettingsType_Bool:
      buf->appendf("%d", (int)*((bool *)decl.value));
      break;
    case eSettingsType_Int:
      buf->appendf("%d", *((int *)decl.value));
      break;
    case eSettingsType_Float:
      buf->appendf("%f", *((float *)decl.value));
      break;
    case eSettingsType_Path: {
      Path *value = (Path *)decl.value;
      if ((*value)[0] != '\0') {
        buf->appendf("%s", *value);
      }
      break;
    }
    case eSettingsType_Theme: {
      Theme *value = (Theme *)decl.value;
      buf->appendf("%s", theme_codename(*value));
      break;
    }
    case eSettingsType_Color: {
      ImVec4 *v = (ImVec4 *)decl.value;
      if (is_color_set(*v)) {
        buf->appendf("{%.9g,%.9g,%.9g,%.9g}", v->x, v->y, v->z, v->w);
      }
      break;
    }
    }
    buf->append("\n");
  }

  buf->append("\n");
}

static void view_settings_write_all(ImGuiContext * /*ctx*/,
                                    ImGuiSettingsHandler *handler,
                                    ImGuiTextBuffer *buf) {
  SettingsRootDecl *root = static_cast<SettingsRootDecl *>(handler->UserData);
  if (!root) return;

  view_settings_write_section(buf, handler->TypeName, "SystemCpuChart",
                              root->system_cpu_chart);
  view_settings_write_section(buf, handler->TypeName, "ProcessTable",
                              root->brief_table);
  view_settings_write_section(buf, handler->TypeName, "Preferences",
                              root->preferences);
}

static bool state_init(State &state) {
  ZoneScoped;
  const long ticks = sysconf(_SC_CLK_TCK);
  const long page_size = sysconf(_SC_PAGESIZE);
  if (ticks <= 0 || page_size <= 0) {
    return false;
  }
  state.system.ticks_in_second = ticks;
  state.system.mem_page_size = page_size;

  // Boot time (epoch seconds) is constant; read it once from /proc/stat
  // "btime".
  state.system.boot_time_epoch_sec = 0;
  if (FILE *stat_file = fopen("/proc/stat", "r")) {
    char line[256];
    while (fgets(line, sizeof(line), stat_file)) {
      unsigned long long btime;
      if (sscanf(line, "btime %llu", &btime) == 1) {
        state.system.boot_time_epoch_sec = btime;
        break;
      }
    }
    fclose(stat_file);
  }
  return true;
}

App *app_create(const AppParams &params) {
  ZoneScoped;

  SystemInfo replay_system = {};
  if (params.replay_path &&
      !playback_validate(params.replay_path, &replay_system)) {
    fprintf(stderr, "Cannot replay %s: not a valid .prck recording\n",
            params.replay_path);
    return nullptr;
  }

  float main_scale = 1;
  GLFWwindow *window = nullptr;
  {
    ZoneScopedN("app_create: glfw window");

    glfwSetErrorCallback(glfw_error_callback);
    {
      ZoneScopedN("app_create: glfw window: init");
      if (!glfwInit()) {
        return nullptr;
      }
    }

    // GL ES 2.0 + GLSL 100 (WebGL 1.0)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "prock");

    // Request an alpha-capable framebuffer so the window background can be made
    // translucent (Option B transparency) while text stays opaque.
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);

    if (params.hidden_window) {
      glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }

    // Create window with graphics context
    main_scale =
        ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());

    {
      ZoneScopedN("app_create: glfw window-only");
      window = glfwCreateWindow(static_cast<int>(1280 * main_scale),
                                static_cast<int>(800 * main_scale), "Prock",
                                nullptr, nullptr);
    }
  }
  if (window == nullptr) {
    return nullptr;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(0);

  // Setup Dear ImGui context
  {
    ZoneScopedN("app_create: imgui setup");
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigInputTextCursorBlink = false;

    // Setup Platform/Renderer backends
    glfwSetMouseButtonCallback(window, maintaining_second_update);
    glfwSetKeyCallback(window, key_maintaining_second_update);
    constexpr bool install_callbacks = true;
    ImGui_ImplGlfw_InitForOpenGL(window, install_callbacks);
    const char *glsl_version = "#version 100";
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Redraw while the window is being resized. The ImGui GLFW backend does not
    // install a framebuffer-size callback, so set ours after init.
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
  }

  // TODO: >800KB allocated which is more than 256KB (slab size),
  // it would be better to allocate more (X + 256KB) for persistent storage
  // right away and don't think about it afterwards (to not get one more alloc).
  App *app = create_with_arena<App>();

  app->window = window;
  ViewState &view_state = app->view_state;
  view_state.persistent_arena = &app->arena;
  view_state.string_interner = InternTable::create(&app->arena);

  {
    ZoneScopedN("app_create: settings init");

    SettingsRootDecl *settings_root_decl =
        view_settings_root_declaration(app->arena, &view_state);

    // Register custom settings handler for view options
    ImGuiSettingsHandler handler = {};
    handler.TypeName = "ViewSettings";
    handler.TypeHash = ImHashStr(handler.TypeName);
    handler.UserData = (void *)settings_root_decl;
    handler.ReadOpenFn = view_settings_read_open;
    handler.ReadLineFn = view_settings_read_line;
    handler.ApplyAllFn = view_settings_apply_all;
    handler.WriteAllFn = view_settings_write_all;
    ImGui::GetCurrentContext()->SettingsHandlers.push_back(handler);

    g_borrowed_config = params.is_config_borrowed;
    ImGuiIO &io = ImGui::GetIO();
    if (!params.is_config_borrowed) {
      io.IniFilename = params.config_path;
      if (!io.IniFilename || access(io.IniFilename, F_OK) != 0) {
        ImGui::LoadIniSettingsFromMemory(DEFAULT_INI);
      } else {
        ImGui::LoadIniSettingsFromDisk(io.IniFilename);
      }
    } else {
      load_borrowed_settings(params.config_path);
      io.IniFilename = nullptr;
    }
  }

  {
    ZoneScopedN("app_create: style_control");
    style_control_init(view_state.preferences_state.theme, main_scale,
                       view_state.preferences_state.target_fps);
    style_control_override_custom_colors(
        view_state.preferences_state.custom_colors);
    style_control_rebuild(view_state.preferences_state.zoom_scale_pct,
                          view_state.preferences_state.window_opacity_pct);
    style_control_load_fonts(view_state.preferences_state.font_path,
                             view_state.preferences_state.mono_font_path);
  }

  // Setup state. In replay the system info comes from the recording (needed for
  // correct CPU%/RSS/start-time); otherwise it is read from the live host.
  if (params.replay_path) {
    app->state.system = replay_system;
  } else if (!state_init(app->state)) {
    fprintf(stderr, "Failed to get system configuration\n");
    return nullptr;
  }

  {
    ZoneScopedN("app_create: init threads");

    app->sync.replay_mode = params.replay_path != nullptr;
    view_state.sync = &app->sync;
    view_state.replay_state.active_path = params.replay_path;
    app->sync.update_period.store(view_state.preferences_state.update_period);
    Sync *sync = &app->sync;

    if (app->sync.replay_mode) {
      app->sync.playback.paused.store(params.replay_start_paused);
      app->producer_thread =
          std::thread{[sync, replay_path = params.replay_path] {
            pthread_setname_np(pthread_self(), "playback");
            playback_loop(*sync, replay_path);
          }};
    } else {
      app->producer_thread =
          std::thread{[sync, ticks = app->state.system.ticks_in_second] {
            pthread_setname_np(pthread_self(), "gathering");
            GatheringState gathering_state = {};
            gathering_state.ticks_in_second = ticks;
            gathering_state.usernames =
                UsernameResolver::create(&gathering_state.persistent_arena);
            while (!sync->quit.load()) {
              process_stat_gather(gathering_state, *sync);
            }
          }};
    }

    app->proc_reader_thread = std::thread{[sync] {
      pthread_setname_np(pthread_self(), "proc_reader");
      on_demand_reader_loop(*sync);
    }};

    app->actions_thread = std::thread{[sync] {
      pthread_setname_np(pthread_self(), "od_actions");
      on_demand_actions_loop(*sync);
    }};

    app->recorder_thread = std::thread{[sync] {
      pthread_setname_np(pthread_self(), "recorder");
      recorder_loop(*sync);
    }};
  }

  return app;
}

FrameContext app_start_frame(App *app) {
  while (true) {
    if (g_needs_updates > 0) {
      glfwPollEvents();
      --g_needs_updates;
    } else {
      glfwWaitEvents();
      const bool data_ready = app->sync.data_ready.exchange(false);
      const bool resized = g_framebuffer_resized;
      g_framebuffer_resized = false;
      if (!data_ready && !resized &&
          ImGui::GetCurrentContext()->InputEventsQueue.Size == 0) {
        continue;
      }
    }
    break;
  }
  return FrameContext{};
}

static void state_update(FrameContext &frame_ctx, App &app,
                         UpdateSnapshot &snapshot) {
  State &state = app.state;
  ViewState &view_state = app.view_state;

  BumpArena old_arena = state.snapshot_arena;
  state.snapshot_arena = snapshot.owner_arena;
  state.snapshot = state_snapshot_update(state.snapshot_arena, state, snapshot);
  state.update_count += 1;
  state.update_system_time = snapshot.system_time;
  replay_follow_record(view_state);

  entry_views_update(frame_ctx, view_state, state);
  recorder_update(view_state, snapshot, app.sync);

  // Save the old arena to continue to show it in all the tables:
  const bool paused = entry_views_frozen(view_state);
  if (paused && !state.frozen_snapshot_arena.cur_slab) {
    state.frozen_snapshot_arena = old_arena;
  } else {
    old_arena.destroy();
    if (!paused) {
      state.frozen_snapshot_arena.destroy();
    }
  }
}

static bool update(FrameContext &frame_ctx, App &app) {
  ZoneScoped;
  // A replay restart wipes the previous pass's chart + table history so the new
  // pass, streamed from the file's start, repopulates it from scratch. Clear
  // before draining the queue below - never drain here, or the restarted pass's
  // already-queued snapshots would be thrown away and the views stay empty.
  if (app.view_state.replay_state.reset_history_request) {
    app.view_state.replay_state.reset_history_request = false;
    entry_views_reset_history(app.view_state);
  }
  UpdateSnapshot snapshot = {};
  bool updated = false;
  while (app.sync.update_queue.pop(snapshot)) {
    state_update(frame_ctx, app, snapshot);
    updated = true;
  }
  return updated;
}

void app_update(App *app, FrameContext &frame_ctx) {
  if (update(frame_ctx, *app)) {
    g_needs_updates = 2;
  }

  ViewState &view_state = app->view_state;
  Sync &sync = app->sync;

  // Sync update period to the gathering thread (replay ignores it - the
  // playback thread paces itself from the recorded timestamps).
  const float new_period = view_state.preferences_state.update_period;
  if (!sync.replay_mode && sync.update_period.load() != new_period) {
    {
      std::lock_guard<std::mutex> lock(sync.quit_mutex);
      sync.update_period.store(new_period);
    }
    sync.quit_cv.notify_one();
  }

  if (view_state.preferences_state.font_needs_reload) {
    view_state.preferences_state.font_needs_reload = false;
    style_control_load_fonts(view_state.preferences_state.font_path,
                             view_state.preferences_state.mono_font_path);
  }

  // Recording start/stop is requested from the menu/palette (draw phase) and
  // performed here where State/Sync are mutable; responses become toasts.
  // Recording is meaningless during replay, so the request is dropped there.
  if (view_state.recorder.toggle_request) {
    view_state.recorder.toggle_request = false;
    if (!sync.replay_mode) recorder_toggle(view_state, app->state, sync);
  }
  recorder_drain_responses(view_state, sync);

  // A "Replay a recording..." dialog pick re-execs this binary in replay
  // mode; persist the layout first so the new session keeps it. execv only
  // returns on failure. Validate here (in the still-live process) so a bad
  // pick becomes a toast instead of a re-exec that immediately exits.
  if (view_state.replay_state.launch_request) {
    view_state.replay_state.launch_request = false;
    SystemInfo probe = {};
    if (!playback_validate(view_state.replay_state.open_path, &probe)) {
      notify_error(view_state.notifications, 0,
                   "Cannot replay %s: not a valid .prck recording",
                   view_state.replay_state.open_path);
    } else {
      // TODO: Ideally we should call Destroy* functions here,
      // but fundamentally it works w/o that of course.
      ImGuiIO &io = ImGui::GetIO();
      ImGui::SaveIniSettingsToDisk(io.IniFilename);
      char *const args[] = {const_cast<char *>("prock"),
                            const_cast<char *>("--replay"),
                            view_state.replay_state.open_path, nullptr};
      execv("/proc/self/exe", args);
      notify_error(view_state.notifications, errno,
                   "Failed to start replay: %s", strerror(errno));
    }
  }
}

static void draw_main_window(FrameContext &frame_ctx, const ImGuiIO &io,
                             const State &state, ViewState &view_state) {
  ZoneScoped;

  ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
  ImGui::SetNextWindowPos(ImVec2(0.0, 0.0), ImGuiCond_Always);

  ImGuiWindowFlags main_window_flags =
      ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
      ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_MenuBar;
  if (view_state.preferences_state.show_menu_on_alt &&
      !ImGui::IsKeyDown(ImGuiKey_LeftAlt)) {
    main_window_flags &= ~ImGuiWindowFlags_MenuBar;
  }
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

  ImGui::Begin("prock", nullptr, main_window_flags);
  ImGui::PopStyleVar(3);

  // Hide the dock-node menu caret on the main panels (system charts, process
  // table, ports). The flag inherits to every child node of this dockspace.
  // Per-process host windows host their own dockspace (without the flag), so
  // they keep the caret as a way to pick among their inspector sub-windows.
  const ImGuiID dockspace_id = ImGui::GetID("MainDockspace");
  ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f),
                   ImGuiDockNodeFlags_NoWindowMenuButton);

  entry_views_on_demand_update(view_state);
  entry_views_draw(frame_ctx, view_state, state);

  ImGui::End();
}

void app_draw(App *app, FrameContext &frame_ctx) {
  ZoneScoped;
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  vim_nav_translate_events();
  ImGui::NewFrame();

  ImGuiIO &io = ImGui::GetIO();
  draw_main_window(frame_ctx, io, app->state, app->view_state);
  replay_follow_release(app->view_state);
}

void app_render(App *app) {
  ImGui::Render();
  int display_w = 0;
  int display_h = 0;
  glfwGetFramebufferSize(app->window, &display_w, &display_h);
  glViewport(0, 0, display_w, display_h);
  // Clear to a transparent framebuffer when transparency is enabled so gaps
  // show the desktop; opaque windows then write alpha 1.0 over it.
  const float clear_alpha =
      app->view_state.preferences_state.window_opacity_pct < 100 ? 0.0f : 1.0f;
  glClearColor(0.0f, 0.0f, 0.0f, clear_alpha);
  glClear(GL_COLOR_BUFFER_BIT);
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void app_end_frame(FrameContext &frame_ctx) {
  frame_ctx.frame_arena.destroy();

  // The modal / Ctrl+Tab dim background fades via ImGui's DimBgRatio over
  // several frames. Because we render on demand, keep requesting frames while
  // that fade is mid-flight (0 < ratio < 1) so the dim doesn't stall until
  // the next input event. A saturated (1.0) or cleared (0.0) ratio needs no
  // redraw, so the loop goes back to blocking once the fade settles.
  const float dim_ratio = ImGui::GetCurrentContext()->DimBgRatio;
  if (dim_ratio > 0.0f && dim_ratio < 1.0f && g_needs_updates < 1) {
    g_needs_updates = 1;
  }
}

void app_destroy(App *app) {
  Sync &sync = app->sync;
  {
    std::lock_guard<std::mutex> lock(sync.quit_mutex);
    sync.quit.store(true);
  }
  sync.quit_cv.notify_one();
  sync.on_demand_reader.request_read_cv.notify_one();
  sync.on_demand_actions.request_cv.notify_one();
  sync.recorder.request_cv.notify_one();

  app->producer_thread.join();
  app->proc_reader_thread.join();
  app->actions_thread.join();
  app->recorder_thread.join();

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImPlot::DestroyContext();
  ImGui::DestroyContext();

  glfwDestroyWindow(app->window);
  glfwTerminate();
}

void sock_notify_data_ready(Sync &sync) {
  sync.data_ready.store(true);
  glfwPostEmptyEvent();
}
