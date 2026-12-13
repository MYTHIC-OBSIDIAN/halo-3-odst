#include "../include/port_start_menu_settings.h"
#include "../include/port_release_notes.h"
#include "../input/port_input.h"
#include "../kernel/storage.h"
#include "../xhv/xhv_voice.h"
#include "port_config.h"
#include "config_host.h"
#include "menu_text.h"
#include "resolution_choices.h"
#include "port_runtime.h"
#include "port_cpu.h"

static xhv_voice_device g_mic_devices[XHV_VOICE_MAX_DEVICES];
static unsigned g_mic_device_count;

#define PORT_SETTING_SHADER_PACK (-100)
static port_shader_pack_info_fn g_shader_pack_info;
static port_shader_pack_toggle_fn g_shader_pack_toggle;

void port_settings_register_shader_pack(port_shader_pack_info_fn info, port_shader_pack_toggle_fn toggle)
{
    g_shader_pack_info = info;
    g_shader_pack_toggle = toggle;
}

// Screen Settings: the retail Screen Settings pane's rows are followed by these (display, then graphics, then gameplay),
// then Reset PC Defaults.
static port_setting_descriptor k_screen_rows[] = {
    { PORT_SETTING_WINDOW_MODE, "Window Mode", "Windowed, borderless (no frame, over the work area) or fullscreen.",
      { "windowed", "borderless", "fullscreen" }, { "Windowed", "Borderless", "Fullscreen" } },
    { PORT_SETTING_ASPECT_RATIO, "Aspect Ratio", "Auto matches your display, or choose 16:9, 16:10 or 21:9 ultrawide.",
      { "auto", "16:9", "16:10", "21:9" }, { "Auto (Display)", "16:9", "16:10", "21:9 (Ultrawide)" } },
    { PORT_SETTING_RESOLUTION, "Resolution", "The size the game renders at. Presets follow the chosen aspect ratio.",
      { "native" }, { "Original (1152x640)" } },
    { PORT_SETTING_FPS_CAP, "FPS Cap", "Frames a second. Above 30 the frames between the game's ticks are blended.",
      { "30", "60", "120", "144", "240", "0" }, { "30", "60", "120", "144", "240", "Uncapped" } },
    { PORT_SETTING_VSYNC, "VSync", "Waits for the display's refresh. Auto: on at 30 FPS, off above.",
      { "auto", "1", "0" }, { "Auto", "On", "Off" } },
    { PORT_SETTING_HD_TEXT, "HD Assets", "High-resolution fonts, menu logos, map banners, button icons, weapons and vehicles (also F9).",
      { "0", "1" }, { "Off", "On" } },
    { PORT_SETTING_DRAW_DISTANCE, "Draw Distance", "Extends object and decorator visibility and keeps higher object detail farther away.",
      { "1", "2", "4" }, { "Original", "High (2x)", "Ultra (4x)" } },
    { PORT_SETTING_ANISOTROPY, "Anisotropic Filtering", "Sharpens textures viewed at oblique angles.",
      { "0", "4", "8", "16" }, { "Original", "4x", "8x", "16x" } },
    { PORT_SETTING_ANTIALIASING, "Anti-Aliasing", "Smooths jagged 3D edges before the HUD and text are drawn.",
      { "off", "fxaa", "smaa" }, { "Off", "FXAA", "SMAA" } },
    { PORT_SETTING_SHADOW_RES, "Shadow Resolution", "Increases dynamic shadow map resolution.",
      { "512", "1024", "2048" }, { "Original (512)", "High (1024)", "Ultra (2048)" } },
    { PORT_SETTING_SPLITSCREEN_QUALITY, "Split-Screen Quality", "Keeps full single-player graphics detail in split-screen instead of console reductions.",
      { "0", "1" }, { "Original", "Full" } },
    { PORT_SETTING_SHADER_PACK, "Shader Pack", "Switch live between Original and Performance shaders (also F10).",
      { "0", "1" }, { "Original", "Performance" } },
    { PORT_SETTING_SPLITSCREEN_SYMMETRIC_HUD, "Split-Screen HUD Margins", "Symmetric gives each player equal margins. Retail TV uses the outer edges of the display.",
      { "0", "1" }, { "Retail TV", "Symmetric" } },
    { PORT_SETTING_COOP_4P, "4-Player Campaign Co-op", "Allows up to 4 players in local and System Link campaign co-op.",
      { "0", "1" }, { "Off", "On" } },
};

// Voice Communication: the microphone, first above the retail pane's rows. (System Link is always on: no row.)
static const port_setting_descriptor k_voice_rows[] = {
    { PORT_SETTING_MIC_DEVICE, "Microphone", "Voice chat input device for multiplayer and co-op.",
      { "off", "default" }, { "Off", "System Default" } },
};

// The Mouse & Keyboard page's settings ([input]): what the mouse does, the crouch key's mode and the preset the
// bindings start from. The mouse decimal rows have no list: they step by tenths (decimal_setting_step).
static const port_setting_descriptor k_kbm_rows[] = {
    { PORT_SETTING_KBM_PRESET, "Preset",
      "Modern, or Classic (grenade on the right mouse button, zoom on the middle one). Sets every binding.",
      { "modern", "classic" }, { "Modern", "Classic" } },
    { PORT_SETTING_MOUSE_SENSITIVITY, "Mouse Sensitivity",
      "How far the view turns for the mouse's motion: 0.1 to 10.0 (raw mouse: 1.0 is 0.022 degrees a count).",
      { 0 }, { 0 } },
    { PORT_SETTING_MOUSE_ACCELERATION, "Mouse Acceleration",
      "Scales mouse look speed up with faster movement: Off (0.0) to 2.0.",
      { 0 }, { 0 } },
    { PORT_SETTING_MOUSE_ZOOM_SENSITIVITY, "Zoom Sensitivity",
      "Mouse look sensitivity multiplier while zoomed or scoped: 0.1x to 3.0x (1.0x: unchanged).",
      { 0 }, { 0 } },
    { PORT_SETTING_MOUSE_VEHICLE_SENSITIVITY, "Vehicle Sensitivity",
      "Mouse look sensitivity multiplier while in a vehicle seat: 0.1x to 3.0x (1.0x: unchanged).",
      { 0 }, { 0 } },
    { PORT_SETTING_RAW_MOUSE, "Raw Mouse",
      "On: the mouse turns the view by its own motion, with no acceleration or dead zone. Off: it moves a right stick.",
      { "1", "0" }, { "On", "Off" } },
    { PORT_SETTING_INVERT_MOUSE_Y, "Invert Mouse Y",
      "On: moving the mouse forward looks down. A controller keeps its profile's own setting.", { "0", "1" },
      { "Off", "On" } },
    { PORT_SETTING_CROUCH_HOLD, "Crouch Mode",
      "Hold: crouch while the key is down. Toggle: a press crouches and the next stands (so does a jump).",
      { "1", "0" }, { "Hold", "Toggle" } },
};
#define ROW_COUNT(rows) (int)(sizeof(rows) / sizeof((rows)[0]))
static const port_settings_category k_categories[] = {
    { "Screen Settings", "Display, graphics and HUD options.", k_screen_rows, ROW_COUNT(k_screen_rows), 0, 1 },
    { "Voice Communication", "Voice chat input device.", k_voice_rows, ROW_COUNT(k_voice_rows), 0, 0 },
    { "Mouse & Keyboard", "Mouse look, crouch behavior and key bindings.", k_kbm_rows, ROW_COUNT(k_kbm_rows), 1, 0 },
};

static void refresh_resolutions(void)
{
    static port_resolution_choice choices[PORT_RESOLUTION_CHOICES];
    port_setting_descriptor *row = &k_screen_rows[2];
    unsigned w, h;
    char aspect[PORT_CONFIG_VALUE], current[PORT_CONFIG_VALUE];
    port_display_native_size(&w, &h);
    port_config_value(PORT_SETTING_ASPECT_RATIO, aspect, sizeof(aspect));
    port_config_value(PORT_SETTING_RESOLUTION, current, sizeof(current));
    int count = port_resolution_choices_for_aspect(w, h, aspect, current, choices);
    for (int i = 0; i < count; ++i) {
        row->values[i] = choices[i].value;
        row->names[i] = choices[i].label;
    }
    row->values[count] = 0;
}

static void prepare_resolutions(void)
{
    static int state; // 0 = uninitialized, 1 = populating, 2 = published
    if (__atomic_load_n(&state, __ATOMIC_ACQUIRE) == 2) return;
    int expected = 0;
    if (!__atomic_compare_exchange_n(&state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&state, __ATOMIC_ACQUIRE) != 2) port_cpu_relax();
        return;
    }
    refresh_resolutions();
    __atomic_store_n(&state, 2, __ATOMIC_RELEASE);
}

static unsigned parse_resolution_height(const char *value)
{
    const char *p = value;
    while (*p && *p != 'x' && *p != 'X') ++p;
    if (!*p) return 0;
    ++p;
    unsigned h = 0;
    while (*p >= '0' && *p <= '9') {
        h = h * 10u + (unsigned)(*p - '0');
        ++p;
    }
    return *p == 0 ? h : 0;
}

PORT_MS_ABI const port_settings_category *port_settings_categories(int *count)
{
    prepare_resolutions();
    *count = ROW_COUNT(k_categories);
    return k_categories;
}

#define SENSITIVITY_STEP 10 // hundredths: mouse decimal settings step by 0.1

static int setting_value_count(const port_setting_descriptor *row)
{
    int count = 0;
    while (count < PORT_SETTING_VALUES && row->values[count] != 0)
        count++;
    return count;
}

// The index of `value` among the row's values, -1 when it is none of them (halo3_odst.ini may hold another: fps_cap 75).
static int setting_index(const port_setting_descriptor *row, const char *value)
{
    for (int i = 0; i < setting_value_count(row); i++)
        if (same_text(row->values[i], value))
            return i;
    return -1;
}

static int is_decimal_setting(int setting)
{
    return setting == PORT_SETTING_MOUSE_SENSITIVITY || setting == PORT_SETTING_MOUSE_ACCELERATION ||
           setting == PORT_SETTING_MOUSE_ZOOM_SENSITIVITY || setting == PORT_SETTING_MOUSE_VEHICLE_SENSITIVITY;
}

static int mic_voice_disabled(void)
{
    const char *v = port_config_host_getenv("ODST_VOICE");
    return v != 0 && same_text(v, "0");
}

static int mic_test_tone_active(void)
{
    const char *v = port_config_host_getenv("ODST_VOICE_TEST_TONE");
    return v != 0 && same_text(v, "1");
}

static void mic_setting_detail(const char *value, char *out, unsigned long capacity)
{
    if (value[0] == 0 || same_text(value, "off")) {
        copy(out, capacity, "Off");
        return;
    }
    if (same_text(value, "default")) {
        copy(out, capacity, "System Default");
        return;
    }
    for (unsigned i = 0; i < g_mic_device_count; i++) {
        if (same_text(g_mic_devices[i].id, value)) {
            copy(out, capacity, g_mic_devices[i].name);
            return;
        }
    }
    copy(out, capacity, value);
}

static int mic_setting_step(int step)
{
    char value[PORT_CONFIG_VALUE];
    port_config_value(PORT_SETTING_MIC_DEVICE, value, sizeof(value));
    const int count = 2 + (int)g_mic_device_count;
    int index = -1;
    if (value[0] == 0 || same_text(value, "off"))
        index = 0;
    else if (same_text(value, "default"))
        index = 1;
    else {
        for (unsigned i = 0; i < g_mic_device_count; i++) {
            if (same_text(g_mic_devices[i].id, value)) {
                index = 2 + (int)i;
                break;
            }
        }
    }
    const int next = index < 0 ? (step > 0 ? 0 : count - 1) : ((index + step) % count + count) % count;
    const char *target = next == 0 ? "off" : next == 1 ? "default" : g_mic_devices[next - 2].id;
    return port_config_set(PORT_SETTING_MIC_DEVICE, target) > 0;
}

// A mouse decimal setting in hundredths, as the game uses it now.
static unsigned long decimal_setting_now(int setting)
{
    switch (setting) {
    case PORT_SETTING_MOUSE_ACCELERATION:
        return (unsigned long)(port_config_mouse_acceleration() * 100.0f + 0.5f);
    case PORT_SETTING_MOUSE_ZOOM_SENSITIVITY:
        return (unsigned long)(port_config_mouse_zoom_sensitivity() * 100.0f + 0.5f);
    case PORT_SETTING_MOUSE_VEHICLE_SENSITIVITY:
        return (unsigned long)(port_config_mouse_vehicle_sensitivity() * 100.0f + 0.5f);
    default:
        return (unsigned long)(port_config_mouse_sensitivity() * 100.0f + 0.5f);
    }
}

// Hundredths as halo3_odst.ini takes them: "1.0", "2.5", "0.75".
static void sensitivity_text(unsigned long hundredths, char *out, unsigned long capacity)
{
    out[0] = 0;
    append_number(out, capacity, hundredths / 100ul);
    append(out, capacity, ".");
    append_number(out, capacity, hundredths / 10ul % 10ul);
    if (hundredths % 10ul != 0)
        append_number(out, capacity, hundredths % 10ul);
}

// How a mouse decimal setting shows on the Keyboard & Mouse page.
static void decimal_setting_detail(int setting, char *out, unsigned long capacity)
{
    const unsigned long hundredths = decimal_setting_now(setting);
    if (setting == PORT_SETTING_MOUSE_ACCELERATION && hundredths == 0ul) {
        copy(out, capacity, "Off");
        return;
    }
    sensitivity_text(hundredths, out, capacity);
    if (setting == PORT_SETTING_MOUSE_ZOOM_SENSITIVITY || setting == PORT_SETTING_MOUSE_VEHICLE_SENSITIVITY)
        append(out, capacity, "x");
}

// A mouse decimal setting a tenth up (`step` 1) or down (-1), within its bounds (no wrap: a scale, not a list; a value
// between tenths goes to the next tenth). Returns whether it changed.
static int decimal_setting_step(int setting, int step)
{
    unsigned long min_v = 10ul, max_v = 1000ul;
    if (setting == PORT_SETTING_MOUSE_ACCELERATION) {
        min_v = 0ul;
        max_v = 200ul;
    } else if (setting == PORT_SETTING_MOUSE_ZOOM_SENSITIVITY || setting == PORT_SETTING_MOUSE_VEHICLE_SENSITIVITY) {
        min_v = 10ul;
        max_v = 300ul;
    }
    const unsigned long now = decimal_setting_now(setting);
    unsigned long next;
    if (step > 0) {
        next = now / SENSITIVITY_STEP * SENSITIVITY_STEP + SENSITIVITY_STEP;
        if (next > max_v)
            next = max_v;
    } else {
        const unsigned long snapped =
            (now + SENSITIVITY_STEP - 1) / SENSITIVITY_STEP * SENSITIVITY_STEP;
        next = snapped > SENSITIVITY_STEP ? snapped - SENSITIVITY_STEP : 0ul;
        if (next < min_v)
            next = min_v;
    }
    char text[16];
    sensitivity_text(next, text, sizeof(text));
    return port_config_set(setting, text) > 0;
}

// Steps setting `setting` to the next (`step` 1) or previous (-1) of its row's values (one it has not: to the first,
// or the last). The keyboard preset applies its bindings with it. Returns whether it changed.
static int setting_step(const port_setting_descriptor *row, int step)
{
    const int setting = row->setting;
    if (setting == PORT_SETTING_SHADER_PACK)
        return g_shader_pack_toggle ? g_shader_pack_toggle() : 0;
    if (port_config_locked(setting))
        return 0;
    if (setting == PORT_SETTING_MIC_DEVICE) {
        if (mic_voice_disabled() || mic_test_tone_active())
            return 0;
        return mic_setting_step(step);
    }
    if (is_decimal_setting(setting))
        return decimal_setting_step(setting, step);
    char value[PORT_CONFIG_VALUE];
    port_config_value(setting, value, sizeof(value));
    const int count = setting_value_count(row), index = setting_index(row, value);
    const int next = index < 0 ? (step > 0 ? 0 : count - 1) : ((index + step) % count + count) % count;
    if (setting == PORT_SETTING_KBM_PRESET)
        return port_config_apply_kbm_preset(port_kbm_preset_of(row->values[next], text_length(row->values[next])));
    if (setting == PORT_SETTING_ASPECT_RATIO) {
        const char *next_aspect = row->values[next];
        int changed = port_config_set(PORT_SETTING_ASPECT_RATIO, next_aspect) > 0;
        if (!port_config_locked(PORT_SETTING_RESOLUTION)) {
            char cur_res[PORT_CONFIG_VALUE];
            port_config_value(PORT_SETTING_RESOLUTION, cur_res, sizeof(cur_res));
            unsigned dw, dh;
            port_display_native_size(&dw, &dh);
            unsigned cur_h = parse_resolution_height(cur_res);
            if (!cur_h) cur_h = dh >= 1080 ? 1080 : (dh ? dh : 720);
            unsigned new_w = port_aspect_ratio_width(dw, dh, next_aspect, cur_h);
            if (port_resolution_supported(new_w, cur_h)) {
                char next_res[24];
                next_res[0] = 0;
                append_number(next_res, sizeof(next_res), new_w);
                append(next_res, sizeof(next_res), "x");
                append_number(next_res, sizeof(next_res), cur_h);
                changed |= port_config_set(PORT_SETTING_RESOLUTION, next_res) > 0;
            }
        }
        refresh_resolutions();
        return changed;
    }
    return port_config_set(setting, row->values[next]) > 0;
}

// A setting's row: its value, whether it can change and why not, what it does.
static void setting_item(const port_setting_descriptor *row, port_settings_row *item)
{
    char *locked_why = item->hint;
    const unsigned long why_capacity = sizeof(item->hint);
    item->id = PORT_ROW_SETTING;
    item->arg = (unsigned long)row->setting;
    copy(item->text, sizeof(item->text), row->label);
    if (row->setting == PORT_SETTING_SHADER_PACK) {
        unsigned int slot = 0;
        int alt_ready = 0, primary_performance = 0;
        if (g_shader_pack_info && g_shader_pack_info(&slot, &alt_ready, &primary_performance)) {
            const int is_performance = slot ? 1 : primary_performance;
            copy(item->detail, sizeof(item->detail), is_performance ? "Performance" : "Original");
            item->enabled = alt_ready;
            if (alt_ready) {
                copy(item->hint, sizeof(item->hint), row->about);
                append(item->hint, sizeof(item->hint), " Applies now.");
            } else {
                copy(item->hint, sizeof(item->hint), "Place odst_shaders_performance.pack alongside the game or set ODST_SHADER_PACK_ALT to enable live switching.");
            }
        } else {
            copy(item->detail, sizeof(item->detail), "Unavailable");
            item->enabled = 0;
            copy(item->hint, sizeof(item->hint), "Live shader-pack switching requires Vulkan with both Original and Performance packs.");
        }
        return;
    }
    char value[PORT_CONFIG_VALUE];
    port_config_value(row->setting, value, sizeof(value));
    const int index = setting_index(row, value);
    if (is_decimal_setting(row->setting))
        decimal_setting_detail(row->setting, item->detail, sizeof(item->detail));
    else if (row->setting == PORT_SETTING_MIC_DEVICE)
        mic_setting_detail(value, item->detail, sizeof(item->detail));
    else
        copy(item->detail, sizeof(item->detail), index >= 0 ? row->names[index] : value);
    const int restart = port_config_restart_pending(row->setting);

    item->enabled = !port_config_locked(row->setting);
    copy(locked_why, why_capacity, "Set for this launch by ");
    append(locked_why, why_capacity, port_config_variable(row->setting));
    append(locked_why, why_capacity, ": a launch option wins over the settings.");

    if (row->setting == PORT_SETTING_MIC_DEVICE) {
        if (mic_voice_disabled()) {
            copy(item->detail, sizeof(item->detail), "Off");
            item->enabled = 0;
            copy(locked_why, why_capacity, "Disabled for this launch by ODST_VOICE=0.");
        } else if (mic_test_tone_active()) {
            copy(item->detail, sizeof(item->detail), "Test Voice");
            item->enabled = 0;
            copy(locked_why, why_capacity, "Set for this launch by ODST_VOICE_TEST_TONE=1.");
        }
    }
    if (!item->enabled) return;
    copy(item->hint, sizeof(item->hint), row->about);
    append(item->hint, sizeof(item->hint), port_config_live(row->setting) ? " Applies now."
                                             : restart ? " Restart Halo 3: ODST to apply the change."
                                                       : " Applies when Halo 3: ODST starts.");
}

PORT_MS_ABI int port_settings_is_pane(int name)
{
    return name >= PORT_SETTINGS_PANE_ID && name < PORT_SETTINGS_PANE_ID + ROW_COUNT(k_categories);
}

PORT_MS_ABI int port_settings_row_count(int category)
{
    if ((unsigned)category >= ROW_COUNT(k_categories))
        return 0;
    const port_settings_category *c = &k_categories[category];
    return c->row_count + (c->has_bindings ? PORT_KBM_ACTION_COUNT + 1 : 0) + (c->has_reset ? 1 : 0);
}

PORT_MS_ABI void port_settings_prepare(int category)
{
    const port_settings_category *c = &k_categories[category];
    for (int i = 0; i < c->row_count; ++i)
        if (c->rows[i].setting == PORT_SETTING_MIC_DEVICE)
            g_mic_device_count = xhv_voice_devices(g_mic_devices, XHV_VOICE_MAX_DEVICES);
}

PORT_MS_ABI int port_settings_read(int category, int index, int focused, int slot, int capturing, port_settings_row *row)
{
    if (category == 0) prepare_resolutions();
    if (index < 0 || index >= port_settings_row_count(category))
        return 0;
    __builtin_memset(row, 0, sizeof(*row));
    const port_settings_category *c = &k_categories[category];
    if (index < c->row_count) {
        setting_item(&c->rows[index], row);
        return 1;
    }
    const int action = index - c->row_count;
    if (c->has_reset) {
        row->id = PORT_ROW_RESET;
        row->enabled = 1;
        copy(row->text, sizeof(row->text), PORT_SETTINGS_RESET_LABEL);
        copy(row->hint, sizeof(row->hint), PORT_SETTINGS_RESET_HINT);
        return 1;
    }
    if (action == PORT_KBM_ACTION_COUNT) {
        row->id = PORT_ROW_RESET;
        row->enabled = 1;
        copy(row->text, sizeof(row->text), "Reset KBM Defaults");
        copy(row->hint, sizeof(row->hint), "Restore mouse settings and all bindings for the selected preset.");
        return 1;
    }
    row->id = PORT_ROW_BINDING;
    row->arg = action;
    row->enabled = !port_kbm_action_fixed(action);
    copy(row->text, sizeof(row->text), port_kbm_action_label(action));
    port_kbm_bindings bindings;
    port_config_kbm_bindings(&bindings);
    const unsigned char *codes = bindings.codes[action];
    if (capturing) {
        copy(row->detail, sizeof(row->detail), "Press a key...");
        copy(row->hint, sizeof(row->hint), "Press a key or mouse button. Delete clears this binding. Esc cancels.");
    } else {
        if (focused && row->enabled) {
            for (int i = 0; i < PORT_KBM_BINDS; ++i) {
                if (i) append(row->detail, sizeof(row->detail), " / ");
                if (i == slot) append(row->detail, sizeof(row->detail), "[");
                append(row->detail, sizeof(row->detail), codes[i] ? port_kbm_code_label(codes[i]) : "-");
                if (i == slot) append(row->detail, sizeof(row->detail), "]");
            }
        } else {
            port_kbm_format_label(codes, row->detail, sizeof(row->detail));
        }
        copy(row->hint, sizeof(row->hint), row->enabled ?
            "Choose the primary or alternate with Left / Right. Select to change the binding." :
            "Escape always opens the pause menu and cancels binding capture.");
    }
    return 1;
}

PORT_MS_ABI int port_settings_change(int category, int index, int step)
{
    port_settings_row row;
    if (!port_settings_read(category, index, 0, 0, 0, &row) || !row.enabled)
        return 0;
    int changed = 0;
    int save = 1;
    if (row.id == PORT_ROW_SETTING) {
        changed = setting_step(&k_categories[category].rows[index], step);
        if (changed && row.arg == PORT_SETTING_MIC_DEVICE)
            xhv_voice_refresh();
        if (row.arg == PORT_SETTING_SHADER_PACK)
            save = 0;
    } else if (row.id == PORT_ROW_RESET && k_categories[category].has_reset) {
        port_settings_reset_defaults();
        return 1;
    } else if (row.id == PORT_ROW_RESET) {
        changed = port_config_apply_kbm_preset(port_config_kbm_preset());
        const port_settings_category *c = &k_categories[category];
        for (int i = 0; i < c->row_count; ++i) {
            int setting = c->rows[i].setting;
            if (setting != PORT_SETTING_KBM_PRESET && setting != PORT_SETTING_SHADER_PACK && !port_config_locked(setting))
                changed |= port_config_set(setting, port_config_default(setting)) > 0;
        }
    }
    if (changed && save) port_config_save();
    return changed;
}

PORT_MS_ABI void port_settings_reset_defaults(void)
{
    int changed = 0;
    for (int c = 0; c < ROW_COUNT(k_categories); ++c) {
        if (k_categories[c].has_bindings) continue;
        for (int i = 0; i < k_categories[c].row_count; ++i) {
            const int setting = k_categories[c].rows[i].setting;
            if (setting == PORT_SETTING_SHADER_PACK) continue;
            if (!port_config_locked(setting) && port_config_set(setting, port_config_default(setting)) > 0) {
                changed = 1;
                if (setting == PORT_SETTING_MIC_DEVICE) xhv_voice_refresh();
            }
        }
    }
    if (!port_config_locked(PORT_SETTING_CONTROLLER_RUMBLE) &&
        port_config_set(PORT_SETTING_CONTROLLER_RUMBLE, port_config_default(PORT_SETTING_CONTROLLER_RUMBLE)) > 0)
        changed = 1;
    if (changed) {
        refresh_resolutions();
        port_config_save();
    }
}

PORT_MS_ABI int port_settings_controller_rumble_enabled(void)
{
    return port_config_controller_rumble();
}

PORT_MS_ABI int port_settings_controller_rumble_locked(void)
{
    return port_config_locked(PORT_SETTING_CONTROLLER_RUMBLE);
}

PORT_MS_ABI int port_settings_toggle_controller_rumble(void)
{
    if (port_config_locked(PORT_SETTING_CONTROLLER_RUMBLE))
        return 0;
    const int next = port_config_controller_rumble() ? 0 : 1;
    if (port_config_set(PORT_SETTING_CONTROLLER_RUMBLE, next ? "1" : "0") > 0) {
        port_config_save();
        return 1;
    }
    return 0;
}

PORT_MS_ABI int port_release_toast_consume(char *title_out, unsigned int title_cap,
    char *message_out, unsigned int message_cap)
{
    static int checked;
    if (checked)
        return 0;
    checked = 1;

    // This build shows no "What's new" popup (its notes are Aaron's releases'): only ODST_SHOW_UPDATE_TOAST=1 shows it
    const char *override = port_config_host_getenv("ODST_SHOW_UPDATE_TOAST");
    if (override == 0 || !same_text(override, "1"))
        return 0;

    if (title_out != 0 && title_cap > 0)
        copy(title_out, title_cap, PORT_RELEASE_MOTD_HEADER);
    if (message_out != 0 && message_cap > 0)
        copy(message_out, message_cap, PORT_RELEASE_MOTD_SUBTITLE);
    return 1;
}

PORT_MS_ABI void port_release_toast_mark_seen(void)
{
    const char *version = PORT_RELEASE_VERSION;
    unsigned int vlen = 0;
    while (version[vlen] != 0)
        vlen++;
    port_storage_data_write("release_notes_seen.txt", version, vlen);
}

PORT_MS_ABI int port_settings_bind(int action, int slot, int code)
{
    port_kbm_bindings bindings;
    port_kbm_assign_result result;
    port_config_kbm_bindings(&bindings);
    if (!port_kbm_assign(&bindings, action, slot, code == k_port_key_delete ? PORT_KBM_NONE : code, &result))
        return 0;
    if (result.changed && port_config_set_kbm_bindings(&bindings) > 0) port_config_save();
    const char *trace = port_config_host_getenv("ODST_KBM_TRACE");
    if (trace && same_text(trace, "1")) {
        port_write_error("settings: capture ");
        port_write_error(port_kbm_code_name(code));
        port_write_error(" for ");
        port_write_error(port_kbm_action_key(action));
        port_write_error("\n");
    }
    return 1;
}
