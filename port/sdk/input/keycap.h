#pragma once
#include "../runtime/port_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

enum e_port_keycap_color {
    k_keycap_silver, k_keycap_green, k_keycap_red, k_keycap_blue, k_keycap_gold, k_keycap_color_count
};

// A private-use character encodes both the resolved binding and its action color.
enum { k_keycap_first = 0xe800, k_keycap_stride = 128 };
PORT_MS_ABI unsigned port_keycap_character(const char *label, enum e_port_keycap_color color);
// Native s_font_cache_character_metrics immediately followed by packed ARGB4444 pixels.
PORT_MS_ABI const void *port_keycap_record(unsigned character, int line_height);

// HD Text: the key drawn larger than the font strikes go (pack_keycaps_hd.py). One PNG atlas per height and colour;
// the key fills x, y, width, height of it.
enum { k_keycap_hd_size_count = 2 };
typedef struct s_port_keycap_hd {
    const void *png;
    unsigned png_size;
    unsigned size_index, color, height, atlas_width, atlas_height;
    unsigned x, y, width;
} s_port_keycap_hd;
// The atlas to draw `character` from when it shows `pixel_height` pixels tall; 0 for a character that is not a key.
PORT_MS_ABI int port_keycap_hd(unsigned character, float pixel_height, s_port_keycap_hd *out);
// The VISR's bumper prompt (pack_visr_bumpers.py) around the key `label` (a keycap label: port_input_kbm_control_label),
// the left bumper's or the right's; the colour field is 0 or 1.
PORT_MS_ABI int port_keycap_visr_bumper(const char *label, int right, float pixel_height, s_port_keycap_hd *out);

#ifdef __cplusplus
}
#endif
