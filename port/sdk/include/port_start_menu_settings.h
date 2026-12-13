#pragma once
#include "../runtime/port_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// Private string IDs resolved only by the Start Menu Settings screen.
#define PORT_SETTINGS_TITLE_ID 0x70000000
#define PORT_SETTINGS_HINT_ID  0x71000000
#define PORT_SETTINGS_RESET_LABEL "Reset PC Defaults"
#define PORT_SETTINGS_RESET_HINT "Restore the PC options to their defaults. Mouse & Keyboard has its own reset."

#include "../runtime/resolution_presets.h"
#define PORT_SETTING_VALUES PORT_RESOLUTION_CHOICES

typedef struct {
    int setting;   // port_setting
    const char *label;
    const char *about;  // the hint: what it does
    const char *values[PORT_SETTING_VALUES + 1]; // as halo3_odst.ini has them; 0 ends
    const char *names[PORT_SETTING_VALUES];
} port_setting_descriptor;

typedef struct {
    const char *title, *hint;
    const port_setting_descriptor *rows;
    int row_count, has_bindings; // a binding per port_kbm_action follows the settings on this card
    int has_reset;               // Reset PC Defaults follows the settings
} port_settings_category;

// Returns process-lifetime descriptors in menu order and writes their number to count.
PORT_MS_ABI const port_settings_category *port_settings_categories(int *count);

#define PORT_SETTINGS_PANE_ID 0x72000000
#define PORT_CONTROLS_RUMBLE_TITLE_ID 0x72100000
#define PORT_CONTROLS_RUMBLE_HINT_ID  0x72100001
#define PORT_CONTROLS_RUMBLE_ON_ID    0x72100002
#define PORT_CONTROLS_RUMBLE_OFF_ID   0x72100003
// A PC row in a retail settings pane (Screen Settings, Voice Communication): its name, current value and hint
// (+ category << 20 + row << 12, and a stamp of the text for a value or hint), resolved by that pane.
#define PORT_PANE_ROW_TITLE_ID 0x74000000
#define PORT_PANE_ROW_VALUE_ID 0x75000000
#define PORT_PANE_ROW_HINT_ID  0x76000000
enum { PORT_SETTINGS_CATEGORY_SCREEN = 0, PORT_SETTINGS_CATEGORY_VOICE = 1 };
enum { PORT_SETTINGS_KIND_COLUMN = 0x73000000, PORT_SETTINGS_ARG_COLUMN, PORT_SETTINGS_ENABLED_COLUMN };
enum { PORT_ROW_SETTING, PORT_ROW_BINDING, PORT_ROW_RESET };
typedef struct {
    int id, arg, enabled;
    char text[64], detail[96], hint[256];
} port_settings_row;

PORT_MS_ABI int port_settings_is_pane(int name);
PORT_MS_ABI int port_settings_row_count(int category);
PORT_MS_ABI void port_settings_prepare(int category);
PORT_MS_ABI int port_settings_read(int category, int index, int focused, int slot, int capturing, port_settings_row *row);
PORT_MS_ABI int port_settings_change(int category, int index, int step);
PORT_MS_ABI int port_settings_bind(int action, int slot, int code);
PORT_MS_ABI void port_settings_listen(int owner);
PORT_MS_ABI void port_settings_cancel(int owner);
PORT_MS_ABI int port_settings_take_key(int owner);
PORT_MS_ABI int port_settings_listening(int owner);
PORT_MS_ABI void port_settings_reset_defaults(void);
PORT_MS_ABI int port_settings_controller_rumble_enabled(void);
PORT_MS_ABI int port_settings_controller_rumble_locked(void);
PORT_MS_ABI int port_settings_toggle_controller_rumble(void);
PORT_MS_ABI int port_release_toast_consume(char *title_out, unsigned int title_cap,
    char *message_out, unsigned int message_cap);
PORT_MS_ABI void port_release_toast_mark_seen(void);

#ifdef __cplusplus
}
#endif
