#ifndef PORT_PROBE_HD_TEXT_ATLAS_H
#define PORT_PROBE_HD_TEXT_ATLAS_H

#include "port_hd_font_family.h"

struct D3DTexture;
union real_rectangle2d;

struct s_port_ui_hd_glyph
{
    int width, height, bearing_y;
    float ink_center_x;
};

float port_ui_retail_glyph_center_x(const unsigned short *pixels, int width, int height);

bool port_menu_hd_text_enabled();
bool port_ui_hd_text_enabled();
bool port_ui_hd_text_prepare_atlas();
int port_hd_hud_slot(const real_rectangle2d &texels);
unsigned int port_hd_hud_icon(const real_rectangle2d &texels, real_rectangle2d *tile_texels);
D3DTexture *port_hd_place_glyph(int slot, float screen_scale, real_rectangle2d *position,
    const real_rectangle2d *retail_texels, real_rectangle2d *hd_uv);
// Allocates the HD and SDF glyph atlases' texture memory; call once at shell start, while the 16 MB each needs below
// 4 GB is still free.
void port_ui_hd_text_reserve_atlases();
D3DTexture *port_ui_hd_text_glyph(e_port_hd_font_family family, int strike_size, unsigned int pixel_height, unsigned int codepoint,
    s_port_ui_hd_glyph *out_glyph, real_rectangle2d *uv);
// HD Text's glyph atlas (port_ui_hd_text_glyph's texture), or NULL before it exists.
D3DTexture *port_ui_hd_text_atlas_texture();

// HD Text's icon for a UI button glyph (0xe100 A .. 0xe111 the right stick): a 64x64 cell of a texture, or NULL.
D3DTexture *port_ui_controller_glyph_icon(unsigned int codepoint, real_rectangle2d *uv);
// ... white with their dark parts cut out, for the HUD (its text shader keeps a glyph's alpha alone)
D3DTexture *port_ui_controller_glyph_icon_mask(unsigned int codepoint, real_rectangle2d *uv);
// The layers the HUD draws a button icon in (textures and colours per layer, the same uv): the count, 0 for none
int port_ui_controller_glyph_hud_layers(unsigned int codepoint, D3DTexture *textures[3], real_rectangle2d *uv,
                                        float colors[3][3]);
// HD Text's keyboard and mouse key (a keycap character, 0xe800 ..) for a glyph shown `pixel_height` pixels tall: the
// key's rectangle of a 48 or 96 px atlas (keycap.h port_keycap_hd), or NULL.
D3DTexture *port_ui_keycap_glyph(unsigned int codepoint, float pixel_height, real_rectangle2d *uv);
// The VISR's bumper prompt (bumper_l / bumper_r) around the keyboard or mouse key `label`, for the bitmap shown
// `pixel_height` pixels tall: its rectangle of a texture, and its width over its height in *aspect; or NULL.
D3DTexture *port_ui_visr_bumper(const char *label, bool right, float pixel_height, real_rectangle2d *uv, float *aspect);

#endif
