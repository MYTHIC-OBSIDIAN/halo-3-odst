// port/sdk/runtime (both hosts): the player's settings (halo3_odst.ini) and game file paths for desktop and scripted
// launches (port_config.c).
//
// Each setting has a key in halo3_odst.ini and an ODST_* environment variable, and its value comes from, in order:
//   1. the variable, when the launch set it (a launch option: it always wins, and the menu cannot change it);
//   2. halo3_odst.ini, when one is in use (below);
//   3. the compiled default. A new desktop INI starts with the detected display resolution and refresh rate.
// port_config_init runs first thing in the process (entry_linux.c, entry_windows.c), before any subsystem reads its
// variables: it sets each variable the launch left unset from halo3_odst.ini, so every subsystem reads its settings as it
// always has (getenv); the settings that apply at once (port_config_live) are read through port_config_* below
// instead, and follow the Start Menu's Settings page (start_menu_settings.c) as it changes them. HD text, draw distance
// and the keyboard and mouse settings are only read that way: halo3_odst.ini sets no variable for them (a launch's
// variable still wins and locks the row), and the [bindings] have no variable at all.
//
// Which halo3_odst.ini (ODST_CONFIG names one: "0" or "" for none):
//   - portable: when the executable's folder, or the current folder, has portable.txt, halo3_odst.ini, or both
//     maps/mainmenu.map and maps/h100.map, ODST uses <folder>/halo3_odst.ini, with defaults of <folder>/userdata for
//     data and <folder>/userdata/profiles for profiles.
//   - otherwise: $XDG_CONFIG_HOME/halo3-odst/halo3_odst.ini (~/.config/halo3-odst) and $XDG_DATA_HOME/halo3-odst
//     (~/.local/share/halo3-odst) on Linux, or %APPDATA%\halo3-odst\halo3_odst.ini and %LOCALAPPDATA%\halo3-odst
//     on Windows. The sibling halo-profiles data folder is shared between titles.
// halo3_odst.ini is used (and written with every setting and what it does when it does not exist) by a player's launch:
// one in a desktop session that leaves the window to the game (ODST_HEADLESS != 1, ODST_WINDOW unset,
// ODST_VULKAN unset or 1). Such a launch also opens the window and the renderer (ODST_WINDOW=1, ODST_VULKAN=1; [display]
// renderer picks its graphics API), turns System Link on and finds the shader pack (next to the executable, in the
// game folder or the data folder) by itself. Any other launch (a script or harness that sets ODST_WINDOW, 0 or 1; no
// display) reads no settings file unless ODST_CONFIG names one, so scripted and test runs never depend
// on the player's settings.
#ifndef PORT_RUNTIME_PORT_CONFIG_H
#define PORT_RUNTIME_PORT_CONFIG_H

#include "../input/kbm_bindings.h"
#include "port_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// The settings: [section] key, variable, values.
enum port_setting {
    PORT_SETTING_WINDOW_MODE,   // [display] window_mode    ODST_WINDOW_MODE    windowed | borderless | fullscreen  (live)
    PORT_SETTING_ASPECT_RATIO,  // [display] aspect_ratio   ODST_ASPECT_RATIO   auto | 16:9 | 16:10 | 21:9          (live)
    PORT_SETTING_RESOLUTION,    // [display] resolution     ODST_RESOLUTION     display | native | WxH (1920x1080, ...)
    PORT_SETTING_RES_SCALE,     // [display] res_scale      ODST_RES_SCALE      1 | 2 | 3
    PORT_SETTING_FPS_CAP,       // [display] fps_cap        ODST_FPS            0 (uncapped) | 30..1000          (live)
    PORT_SETTING_VSYNC,         // [display] vsync          ODST_VSYNC          1 | 0 | auto                     (live)
    PORT_SETTING_RENDERER,      // [display] renderer       ODST_RENDERER       auto | vulkan
    PORT_SETTING_HD_TEXT,       // [display] hd_text        ODST_HD_TEXT        0 | 1                            (live)
    PORT_SETTING_DRAW_DISTANCE, // [display] draw_distance  ODST_DRAW_DISTANCE  1 | 2 | 4                        (live)
    PORT_SETTING_ANISOTROPY,    // [display] anisotropy     ODST_ANISOTROPY     0 | 4 | 8 | 16                   (live)
    PORT_SETTING_ANTIALIASING,  // [display] antialiasing   ODST_AA             off | fxaa | smaa                (live)
    PORT_SETTING_SHADOW_RES,    // [display] shadow_resolution ODST_SHADOW_RES  512 | 1024 | 2048
    PORT_SETTING_SPLITSCREEN_QUALITY, // [display] splitscreen_quality ODST_SPLITSCREEN_QUALITY 0 | 1            (live)
    PORT_SETTING_SPLITSCREEN_SYMMETRIC_HUD, // [display] splitscreen_symmetric_hud ODST_SPLITSCREEN_SYMMETRIC_HUD (live)
    PORT_SETTING_AUDIO_BACKEND, // [audio]   backend        ODST_AUDIO_BACKEND  auto | null | pulse | alsa | pipe | wasapi | winmm
    PORT_SETTING_MIC_DEVICE,    // [audio]   microphone     ODST_MIC_DEVICE     off | default | <device id>      (live)
    PORT_SETTING_LAN,           // [network] lan            ODST_LAN            1 | 0
    PORT_SETTING_LAN_PORT,      // [network] lan_port       ODST_LAN_PORT       1..65535
    PORT_SETTING_LAN_PEER,      // [network] lan_peer       ODST_LAN_PEER       ip[:port],...
    PORT_SETTING_LIVE_SERVER,   // [network] live_server    ODST_LIVE_SERVER    http://host:port
    PORT_SETTING_COOP_4P,       // [network] coop_4p        ODST_COOP_4P        1 | 0                            (live)
    PORT_SETTING_MAPS_DIR,      // [paths]   maps_dir       ODST_DISC           the maps' folder, or the game folder
    PORT_SETTING_SHADERS_PACK,  // [paths]   shaders_pack   ODST_SHADER_PACK    the shader pack file
    PORT_SETTING_USERDATA_DIR,  // [paths]   userdata_dir   ODST_DATA           title data, including saves and caches
    PORT_SETTING_PROFILES_DIR,  // [paths]   profiles_dir   ODST_PROFILES       shared player profiles
    PORT_SETTING_RAW_MOUSE,     // [input]   raw_mouse      ODST_RAW_MOUSE      1 | 0                            (live)
    PORT_SETTING_MOUSE_SENSITIVITY, // [input] mouse_sensitivity ODST_MOUSE_SENS 0.1 .. 10.0                     (live)
    PORT_SETTING_MOUSE_ACCELERATION, // [input] mouse_acceleration ODST_MOUSE_ACCEL 0.0 .. 2.0                   (live)
    PORT_SETTING_MOUSE_ZOOM_SENSITIVITY, // [input] mouse_zoom_sensitivity ODST_MOUSE_ZOOM_SENS 0.1 .. 3.0       (live)
    PORT_SETTING_MOUSE_VEHICLE_SENSITIVITY, // [input] mouse_vehicle_sensitivity ODST_MOUSE_VEHICLE_SENS 0.1 .. 3.0 (live)
    PORT_SETTING_INVERT_MOUSE_Y, // [input]  invert_mouse_y ODST_INVERT_MOUSE_Y 0 | 1                            (live)
    PORT_SETTING_CROUCH_HOLD,   // [input]   crouch_hold    ODST_CROUCH_HOLD    1 (hold) | 0 (toggle)            (live)
    PORT_SETTING_KBM_PRESET,    // [input]   kbm_preset     ODST_KBM_PRESET     modern | classic                 (live)
    PORT_SETTING_CONTROLLER_RUMBLE, // [input] controller_rumble ODST_CONTROLLER_RUMBLE 1 | 0                    (live)
    // [bindings] <action> = <inputs>: one per keyboard and mouse action (kbm_bindings.h's PORT_KBM_ACTIONS, in its
    // order: PORT_SETTING_BINDING_FIRST + port_kbm_action), "space", "1, wheel", "none"; no variable (live)
    PORT_SETTING_BINDING_FIRST,
    PORT_SETTING_COUNT = PORT_SETTING_BINDING_FIRST + PORT_KBM_ACTION_COUNT
};

// PORT_SETTING_WINDOW_MODE's values, as port_config_window_mode gives them.
enum port_window_mode {
    PORT_WINDOW_MODE_WINDOWED,   // a framed window of the game's size
    PORT_WINDOW_MODE_BORDERLESS, // no frame, filling the screen's work area (the taskbar or panels stay)
    PORT_WINDOW_MODE_FULLSCREEN, // the whole screen (the window system's fullscreen state; the display mode is kept)
};

#define PORT_CONFIG_VALUE 512 // bytes of a setting's value, the terminator included

// Reads the launch's variables and halo3_odst.ini and sets the variables the launch left unset (see the top). Once, first
// thing in the process, before any other thread runs.
void port_config_init(void);

// halo3_odst.ini's path ("" when no halo3_odst.ini is in use: then settings changed are kept for this run only), and whether the
// game folder is the portable one.
const char *port_config_path(void);
int port_config_portable(void);

// A setting's [section], key and variable.
const char *port_config_section(int setting);
const char *port_config_key(int setting);
const char *port_config_variable(int setting);
// The setting applies at once when changed (the window mode, the frame rate cap, vsync); the others at the next launch.
int port_config_live(int setting);
// The launch set the setting's variable: its value is the variable's for this run, and it cannot be changed.
int port_config_locked(int setting);
// The setting's value as the player chose it (the variable's when locked), normalized ("windowed", "3", "auto", "1"):
// what the menu shows. Returns its length.
unsigned long port_config_value(int setting, char *out, unsigned long capacity);
// The setting's compiled default (a player's launch's, for System Link).
const char *port_config_default(int setting);
// A setting that applies at the next launch has been changed from the value this run started with.
int port_config_restart_pending(int setting);
// Changes the setting (not a locked one): `value` in any form halo3_odst.ini takes ("on", "Fullscreen", " 60 "). Returns 1
// when it changed, 0 when it already had that value or is locked, -1 for a value it cannot take. A live setting applies
// at once (port_config_revision changes). halo3_odst.ini is written by port_config_save.
int port_config_set(int setting, const char *value);
// Writes the settings to halo3_odst.ini, keeping the file's comments, other keys and order, and adding what it lacks (a new
// file has every setting with what it does). Returns 0 (ERROR_SUCCESS), ERROR_NOT_SUPPORTED (50) when no halo3_odst.ini is
// in use, or the host's Win32 error. Any thread; not under a lock of the caller's that the game's threads wait on (it
// writes and flushes a file).
unsigned long port_config_save(void);

// The resolution this run renders at ([display] resolution as the launch had it; a change applies at the next launch):
// 1 and its size for a custom WxH or display (the display's own size), in square pixels, the game's render targets and
// display mode that size and res_scale 1; 0 (and 0 x 0) for native, the game's own 1152x640 shown 16:9 (res_scale
// applies), and for display when the host cannot say its size. Any thread, any time.
PORT_MS_ABI int port_config_resolution(unsigned int *width, unsigned int *height);

// Changes with every change of a live setting: their readers below compare it with the one they last saw.
unsigned long port_config_revision(void);
// The live settings as they are now.
int port_config_window_mode(void);  // port_window_mode
unsigned long port_config_fps_cap(void); // 0 uncapped, 30..1000
int port_config_vsync(void);        // -1 auto (on at 30 FPS, off above), 0 off, 1 on
PORT_MS_ABI int port_config_hd_text(void);     // 0 original fonts, 1 HD fonts
PORT_MS_ABI int port_config_hd_assets(void);   // the same setting: 0 original textures, 1 bin/hd/hd_assets.pack's
PORT_MS_ABI float port_config_draw_distance(void); // 1 original, 2 high, 4 ultra
PORT_MS_ABI unsigned int port_config_anisotropy(void); // 0 original, 4, 8, 16
PORT_MS_ABI unsigned int port_config_antialiasing(void); // 0 off, 1 fxaa, 2 smaa
PORT_MS_ABI unsigned int port_config_shadow_resolution(void); // 512 original, 1024 high, 2048 ultra (restart)
PORT_MS_ABI int port_config_splitscreen_full_quality(void); // 0 original console reductions, 1 full quality
PORT_MS_ABI int port_config_splitscreen_symmetric_hud(void); // 0 retail TV overscan, 1 symmetric per viewport
PORT_MS_ABI int port_config_coop_4p(void);     // 1 on, 0 off
PORT_MS_ABI int port_config_visual_deterministic(void); // ODST_VISUAL_DETERMINISTIC=1: freeze wall-clock HUD/radar/particle RNG for visual tests
PORT_MS_ABI int port_config_fast_sim(void);             // ODST_FAST_SIM=1: headless 10x accelerated simulation test mode
// [audio] microphone: "off", "default", or a host capture device ID (live). Returns its length.
PORT_MS_ABI unsigned int port_config_mic_device(char *out, unsigned int capacity);
// [input]: the keyboard and mouse (port/sdk/input/port_input.h). Any thread.
int port_config_raw_mouse(void);                 // 1 raw mouse look, 0 the mouse as a right stick
float port_config_mouse_sensitivity(void);       // 0.1 .. 10.0
float port_config_mouse_acceleration(void);      // 0.0 (off) .. 2.0
float port_config_mouse_zoom_sensitivity(void);  // 0.1 .. 3.0
float port_config_mouse_vehicle_sensitivity(void); // 0.1 .. 3.0
int port_config_invert_mouse_y(void);            // 1: moving the mouse forward looks down
int port_config_crouch_hold(void);          // 1 hold to crouch, 0 a press toggles it
int port_config_kbm_preset(void);           // port_kbm_preset: what the bindings started from
int port_config_controller_rumble(void);    // 1 controller rumble enabled, 0 disabled for all controllers
// [bindings]: every action's inputs as they are now (a binding halo3_odst.ini leaves out has kbm_preset's).
void port_config_kbm_bindings(port_kbm_bindings *out);
// Sets the bindings that differ from `bindings` (the menu's capture: port_kbm_assign on port_config_kbm_bindings).
// Returns how many changed. halo3_odst.ini is written by port_config_save.
int port_config_set_kbm_bindings(const port_kbm_bindings *bindings);
// Applies a preset: kbm_preset set to it and every binding to its (the Preset row in Keyboard & Mouse, and Reset to MCC Defaults
// with the preset chosen). Returns 1 when anything changed. A locked kbm_preset (ODST_KBM_PRESET) still has its
// bindings applied.
int port_config_apply_kbm_preset(int preset);

#ifdef __cplusplus
}
#endif

#endif
