// port/probe/extra (port/GAME-CHANGES.md, "In-game Xbox Guide", "Game invites and lobby codes"): the Guide (the
// console's Xbox Guide) and its toasts (achievements unlocked, game invites) drawn inside the game's frame with
// Halo 3's own UI renderer. PC-only game code, compiled like a game unit; the console build has no such unit (on the
// console the system draws the guide and its notifications itself).
//
// c_rasterizer::end_frame calls guide_ingame_ui_render once per presented frame, after the title's frame is finished
// and before the display surface is resolved to the front buffer: the place the console's system UI is composited over
// a title's frame. Whatever the title drew (gameplay, the HUD, the main menu and lobbies, cinematics, a loading screen)
// is underneath. The guide's state is port/sdk/xam/guide.c's; the view it shows comes through guide_ingame.h, and the
// regions drawn go back there for the game window's mouse.
//
// Everything is drawn the way the game draws its own UI, with the game's functions:
//   - the frosted glass under the guide's card: c_gui_bitmap_widget_render with the widget's blur flag (render data
//     flag 4), i.e. c_screen_postprocess::blur_display (the display resolved, downsampled into surface 51 and blurred
//     with the UI's blur_x / blur_y from the user interface shared globals) drawn back opaque, as the game's blurring
//     widgets draw it (surface 51 carries no alpha), then tinted by the card's fill;
//   - flat and gradient rectangles, hairlines, the selection bar: rasterizer_draw_dynamic_screen_quad with the
//     rasterizer globals' default texture 0 (color_white) and per-vertex colours, the path of draw_quad /
//     rasterizer_quad_screenspace (letterboxes, fades);
//   - text: user_interface_text_render, the text widgets' renderer (c_rasterizer_draw_string over the game's font
//     cache, with its drop shadow), in the game's own fonts from font_package.bin: conduit-32 titles (font 2),
//     conduit-23 headings (4), conduit-18 items and hints (6) and conduit-16 small text (1); the controller buttons are
//     the font's glyphs U+E100 (A) and U+E101 (B), as the game's own "(A) Select (B) Back" footers. Text is measured
//     with c_user_interface_draw_string, the UI's measuring draw string.
//     HD Text in Settings (or ODST_HD_TEXT=1) substitutes FreeType glyphs in the UI renderer.
//     ODST_GUIDE_HD_TEXT=0 or 1 overrides that choice for the Guide.
//     ODST_GUIDE_HD_TEXT=sdf (or 2) uses distance fields from the disc's conduit-32 glyphs.
//     Both modes use a native-pixel atlas for lettering and retain the game's controller glyphs.
// The colours are the game's UI palette (the user interface globals' text colours: white D8D8D8, hilite D1DAEF, ice
// 698CBC, dim AFBCEB) with Halo 3's amber selection bar.
//
// State: the guide is drawn after c_screen_postprocess::setup_rasterizer_for_postprocess (the game's own reset to a
// 2D state) on the display surface, with the full-frame viewport and scissor; afterwards the render targets, the
// viewport and scissor (as the game records them, g_rasterizer_last_rectangles; the scissor test on or off as it was),
// the z-buffer, stencil and alpha blend modes and the current player view are put back (through the rasterizer's own
// setters, so its state caches stay true) and the samplers are cleared. Other render states are left as the game's 2D
// reset and the guide's draws set them, as after the game's own postprocess; the resolve and present come next. Nothing
// is drawn, and nothing changes, while the guide is closed.
#include <xtl.h>
#include <xgraphics.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_render_globals_types.h"
#include "rasterizer/rasterizer_vertex_screen_types.h"
#include "rasterizer/rasterizer_global_definitions.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "rasterizer/rasterizer_states.h"
#include "rasterizer/rasterizer_device_states.h"
#include "rasterizer/rasterizer_stencil.h"
#include "rasterizer/rasterizer_state_globals.h"
#include "rasterizer/dx9/rasterizer_dynamic_screen_geometry_types.h"
#include "rasterizer/dx9/rasterizer_dynamic_screen_calls.h"
#include "render/screen_postprocess.h"
#include "render/views/player_view_types.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/user_interface_text_render.h"
#include "text/draw_string.h"
#include "text/draw_string_types.h"
#include "text/font_cache_types.h"
#include "text/font_character_types.h"
#include "text/font_package_types.h"
#include "game/game_globals.h"
#include "tag_files/tag_groups.h"
#include "cache/cache_file_tag_resource_runtime_interface.h"
#include "cache/tag_resource_cache_thread_lock.h"
#include "multithreading/thread_tls.h"
#include "d3d/d3dx_decode.h"
#include "runtime/hd_font.h"
#include "runtime/port_config.h"
#include "hd_text_atlas.h"
#include "controller_glyph_hud_layers.h"
#include "controller_glyph_icons.h"
#include "guide_controller_icon.h"
#include "input/kbm_glyph.h"
#include "xam/guide_ingame.h"

extern "C" void port_write_error(const char *text);

extern "C" char *getenv(const char *name);

namespace {

// ---- the look ----

// The layout is authored for the game's 1152 x 640 frame (k_authored_ui_dimensions[0]) and scaled to another.
const float k_authored_width = 1152.0f;
const float k_authored_height = 640.0f;

// font_package.bin's font ids (font_get_header): only conduit-16 and conduit-18 have the controller button glyphs.
const long k_font_title = 2;   // conduit-32
const long k_font_heading = 4; // conduit-23
const long k_font_body = 6;    // conduit-18
const long k_font_small = 1;   // conduit-16

// Colours, 0xAARRGGBB. Matched to Halo 3: ODST's own menus (its main menu as the game draws it): near-black
// green-grey panels, grey rules, white selected text over sage-grey items, and the crimson selection bar, whose colour
// is the accent too (k_amber, the name kept: caret, focused pane, earned marks, header accent).
const wchar_t k_glyph_a = 0xe100; // _ui_character_a_button
const wchar_t k_glyph_b = 0xe101; // _ui_character_b_button
const wchar_t k_glyph_y = 0xe103; // _ui_character_y_button
const wchar_t k_glyph_dpad_left = 0xe10a;  // _ui_character_dpad_left
const wchar_t k_glyph_dpad_right = 0xe10b; // _ui_character_dpad_right
const unsigned long k_white = 0xffe8e8e8;       // crisp warm white (selected item)
const unsigned long k_hilite = 0xffe0e0e0;      // warm off-white heading (matches ODST lobby titles)
const unsigned long k_ice = 0xff7c887e;         // warm muted gray (matches ODST unselected lobby items)
const unsigned long k_dim = 0x99788279;         // warm dim gray for secondary/small text
const unsigned long k_disabled = 0x66464c47;    // muted warm gray
const unsigned long k_text_shadow = 0x80000000; // the text widgets' shadow
// Flat colours are given as they show on the display and taken into the UI's colour space by ui_fill_color: the
// display surface holds linear 7e3 colour (the UI's bitmaps are degammaed as they are sampled; a vertex colour is not)
// and the display's gamma ramp lifts it, about out = in^0.585, measured on the game's own dialog text colours.
const unsigned long k_backdrop_top = 0xa8000000;
const unsigned long k_backdrop_bottom = 0xc8000000;
const unsigned long k_card_top = 0xd80b0e0c;    // ODST dark charcoal over frosted glass
const unsigned long k_card_bottom = 0xee060807;
const unsigned long k_card_border = 0x73666766;
const unsigned long k_header_top = 0x52262c28;
const unsigned long k_header_bottom = 0x10101412;
const unsigned long k_rule = 0x99666766;
const unsigned long k_footer = 0x73000000;
const unsigned long k_pane = 0x380a0e0c;
const unsigned long k_pane_focused = 0x5c3d211d;
const unsigned long k_pane_border = 0x4d666766;
const unsigned long k_amber = 0xff7a3a30;       // the menus' crimson: caret, focused pane, earned marks, header accent
const unsigned long k_bar_unfocused = 0x59302a27;
// ODST's selection bar (its menus' crimson): dark at both ends, glowing through the middle.
struct s_bar_stop
{
    float at;
    unsigned long peak, trough;
};
const s_bar_stop k_bar_stops[] = {
    { 0.00f, 0xff0c0a09, 0xff0a0908 },
    { 0.07f, 0xff150f0d, 0xff110c0b },
    { 0.20f, 0xff36211c, 0xff2b1a16 },
    { 0.35f, 0xff3f2520, 0xff321e1a },
    { 0.62f, 0xff3d201c, 0xff311a16 },
    { 0.78f, 0xff301916, 0xff261412 },
    { 0.92f, 0xff120b0a, 0xff0e0908 },
    { 1.00f, 0xff0b0908, 0xff090706 },
};
const float k_bar_edge_rows = 3.0f / 25.0f; // the brighter top and bottom rows, of the bar's height
const float k_bar_middle_level = 0.965f;
const unsigned long k_pulse_milliseconds = 2000;
const unsigned long k_unfocus_milliseconds = 128;
const unsigned long k_mark = 0xff7c887e;        // a list's "more" marks
const unsigned long k_field = 0xc8050706;
const unsigned long k_field_border = 0x99666766;

const unsigned long k_fade_in_milliseconds = 140;
const unsigned long k_fade_out_milliseconds = 110;
const unsigned long k_caret_blink_milliseconds = 530;

// Layout, in authored pixels.
const float k_card_width = 620.0f;           // one pane
const float k_card_margin = 40.0f;           // several panes: from the frame's sides
const float k_grid_width = 880.0f;           // 2x2 4-way sign-in grid card
const float k_grid_height = 468.0f;
const float k_grid_gap = 16.0f;
const float k_header_height = 60.0f;
const float k_footer_height = 42.0f;
const float k_padding = 28.0f;
const float k_pane_gap = 10.0f;
const float k_pane_padding = 12.0f;
const float k_row_height = 32.0f;
const float k_line_small = 21.0f;            // conduit-16's line
const float k_line_body = 24.0f;             // conduit-18's line
const float k_tabs_height = 30.0f;           // LB / RB's blades, under the header
const float k_slide = 10.0f;                 // the card rises this far as it fades in
const long k_single_rows = 9;                // rows a one-pane card shows at most
const long k_hint_lines = 3;
const float k_fit_min_row_height = 24.0f;    // a page that shows every row (shows_every_row): rows shrink to this
const float k_fit_card_height = 608.0f;      // ... and its card grows to this
const unsigned long k_bracket = 0xb0666766;  // grey corner brackets, as the menus' rules

// ---- the frame being drawn ----

struct s_frame
{
    float width, height;          // the frame (render_globals), in its pixels
    float scale, x, y;            // authored -> frame pixels: x + a * scale
    float text_scale;             // the draw strings' scale for that: scale over their own display glyph scale
                                  // (draw_string: the UI's authored -> render scale at a custom resolution)
    bool sdf_text;
    float alpha;                  // the fade
    unsigned long now;            // GetTickCount
    c_rasterizer_texture_ref white;
    guide_ingame_layout *layout;
};

static __forceinline float fx(const s_frame *frame, float a) { return frame->x + a * frame->scale; }
static __forceinline float fy(const s_frame *frame, float a) { return frame->y + a * frame->scale; }

// A flat colour as it is to show on the display, in the UI's colour space (see the colours above).
static unsigned long ui_fill_color(unsigned long color)
{
    static unsigned char table[256];
    static bool built = false;
    if (!built) {
        for (long i = 0; i < 256; i++)
            table[i] = (unsigned char)(255.0 * pow((double)i / 255.0, 1.0 / 0.585) + 0.5);
        built = true;
    }
    return (color & 0xff000000) | ((unsigned long)table[(color >> 16) & 0xff] << 16) |
           ((unsigned long)table[(color >> 8) & 0xff] << 8) | table[color & 0xff];
}

static unsigned long faded(const s_frame *frame, unsigned long color)
{
    unsigned long alpha = (unsigned long)((float)(color >> 24) * frame->alpha + 0.5f);
    if (alpha > 255)
        alpha = 255;
    return (alpha << 24) | (color & 0x00ffffff);
}

static void add_hit(const s_frame *frame, float x0, float y0, float x1, float y1, long target, long pane, long item)
{
    guide_ingame_layout *layout = frame->layout;
    if (layout->hit_count >= GUIDE_INGAME_HITS)
        return;
    guide_ingame_hit *hit = &layout->hits[layout->hit_count++];
    hit->x0 = fx(frame, x0);
    hit->y0 = fy(frame, y0);
    hit->x1 = fx(frame, x1);
    hit->y1 = fy(frame, y1);
    hit->target = target;
    hit->pane = pane;
    hit->item = item;
}

// ---- drawing with the game's UI functions ----

// The game's dynamic screen quad, alpha blended: four screen vertices (display pixels), each with its fill colour
// (display sRGB, faded and converted here). The parameters start zeroed, as the
// game's own callers start them (rasterizer_quad_screenspace_explicit, c_gui_bitmap_widget_render).
static void screen_quad(const s_frame *frame, const c_rasterizer_texture_ref &texture, const float (&xs)[4],
    const float (&ys)[4], const float (&us)[4], const float (&vs)[4], const unsigned long (&colors)[4],
    bool native_text = false)
{
    if (!texture.valid())
        return;
    rasterizer_dynamic_screen_geometry_parameters parameters;
    memset(static_cast<void *>(&parameters), 0, sizeof(parameters));
    parameters.scale0.i = parameters.scale0.j = 1.0f;
    parameters.scale1.i = parameters.scale1.j = 1.0f;
    parameters.textures[0] = texture;
    parameters.explicit_shader_index = NONE;
    parameters.alpha_blend_mode = c_rasterizer::_alpha_blend_alpha_blend;
    parameters.point_sampled = native_text;
    rasterizer_vertex_screen vertices[4];
    for (long i = 0; i < 4; i++) {
        vertices[i].x = xs[i];
        vertices[i].y = ys[i];
        vertices[i].u = us[i];
        vertices[i].v = vs[i];
        // Text colors are already in the game's UI color space. Sample the native coverage once at 1:1.
        vertices[i].color = faded(frame, native_text ? colors[i] : ui_fill_color(colors[i]));
    }
    rasterizer_draw_dynamic_screen_quad(&parameters, vertices);
}

static void white_quad(const s_frame *frame, const float (&xs)[4], const float (&ys)[4], const float (&us)[4],
    const float (&vs)[4], const unsigned long (&colors)[4])
{
    screen_quad(frame, frame->white, xs, ys, us, vs, colors);
}

// A rectangle in authored pixels, its corners' colours top left, top right, bottom right, bottom left.
static void fill_corners(const s_frame *frame, float x0, float y0, float x1, float y1, unsigned long top_left,
    unsigned long top_right, unsigned long bottom_right, unsigned long bottom_left)
{
    if (x1 <= x0 || y1 <= y0)
        return;
    const float left = fx(frame, x0), right = fx(frame, x1), top = fy(frame, y0), bottom = fy(frame, y1);
    const float xs[4] = { left, right, right, left };
    const float ys[4] = { top, top, bottom, bottom };
    const float us[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
    const float vs[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    const unsigned long colors[4] = { top_left, top_right, bottom_right, bottom_left };
    white_quad(frame, xs, ys, us, vs, colors);
}

static void fill(const s_frame *frame, float x0, float y0, float x1, float y1, unsigned long color)
{
    fill_corners(frame, x0, y0, x1, y1, color, color, color, color);
}

static void fill_vertical(const s_frame *frame, float x0, float y0, float x1, float y1, unsigned long top,
    unsigned long bottom)
{
    fill_corners(frame, x0, y0, x1, y1, top, top, bottom, bottom);
}

static void fill_horizontal(const s_frame *frame, float x0, float y0, float x1, float y1, unsigned long left,
    unsigned long right)
{
    fill_corners(frame, x0, y0, x1, y1, left, right, right, left);
}

// A 1-pixel frame around the rectangle (in frame pixels: a hairline at any scale).
static void outline(const s_frame *frame, float x0, float y0, float x1, float y1, unsigned long color)
{
    const float pixel = 1.0f / frame->scale;
    fill(frame, x0, y0, x1, y0 + pixel, color);
    fill(frame, x0, y1 - pixel, x1, y1, color);
    fill(frame, x0, y0 + pixel, x0 + pixel, y1 - pixel, color);
    fill(frame, x1 - pixel, y0 + pixel, x1, y1 - pixel, color);
}

static void rule(const s_frame *frame, float x0, float x1, float y, unsigned long color)
{
    fill_horizontal(frame, x0, y, (x0 + x1) * 0.5f, y + 1.0f / frame->scale, color & 0x00ffffff, color);
    fill_horizontal(frame, (x0 + x1) * 0.5f, y, x1, y + 1.0f / frame->scale, color, color & 0x00ffffff);
}

// A triangle pointing up or down (a quad with two corners at its tip): a list's "more" marks.
static void arrow(const s_frame *frame, float x, float y, float size, bool up, unsigned long color)
{
    const float half = size * 0.5f;
    const float base = up ? y + half : y - half, tip = up ? y - half : y + half;
    const float xs[4] = { fx(frame, x - size), fx(frame, x + size), fx(frame, x), fx(frame, x) };
    const float ys[4] = { fy(frame, base), fy(frame, base), fy(frame, tip), fy(frame, tip) };
    const float uvs[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    const unsigned long colors[4] = { color, color, color, color };
    white_quad(frame, xs, ys, uvs, uvs, colors);
}

// ---- text ----

// The guide's UTF-8 as the game's UTF-16 text: '|' escaped (the draw string's escape character), '\n' as '\r' (its
// line break), what UTF-16 cannot hold or the fonts do not have as '?'. Upper case for titles.
static void to_wide(const char *text, wchar_t *out, long capacity, bool upper)
{
    long length = 0;
    const unsigned char *c = (const unsigned char *)text;
    while (*c != 0 && length < capacity - 2) {
        unsigned long code = *c++;
        if (code >= 0x80) {
            long extra = code >= 0xf0 ? 3 : code >= 0xe0 ? 2 : code >= 0xc0 ? 1 : 0;
            code &= extra == 3 ? 0x07 : extra == 2 ? 0x0f : 0x1f;
            if (extra == 0)
                code = '?';
            for (; extra > 0 && (*c & 0xc0) == 0x80; extra--)
                code = (code << 6) | (*c++ & 0x3f);
            if (extra != 0 || code > 0xffff || (code >= 0xd800 && code < 0xe000) || (code >= 0xe000 && code < 0xf900))
                code = '?'; // the private use area holds the game's glyphs: never from text
        }
        if (code == '\n')
            code = '\r';
        else if (code < 0x20 && code != '\r')
            code = ' ';
        if (upper && code >= 'a' && code <= 'z')
            code -= 'a' - 'A';
        if (code == '|')
            out[length++] = '|';
        out[length++] = (wchar_t)code;
    }
    out[length] = 0;
}

static long wide_length(const wchar_t *text)
{
    long length = 0;
    while (text[length] != 0)
        length++;
    return length;
}

static void wide_copy(wchar_t *out, long capacity, const wchar_t *text)
{
    long i = 0;
    for (; i < capacity - 1 && text[i] != 0; i++)
        out[i] = text[i];
    out[i] = 0;
}

// The text's size in authored pixels (with wrapping when `wrap_width` > 0), measured by the UI's measuring draw string.
static void measure_bitmap(const s_frame *frame, const wchar_t *text, long font, float wrap_width, float *width,
    float *height)
{
    *width = *height = 0.0f;
    if (text[0] == 0)
        return;
    c_user_interface_draw_string draw;
    c_font_cache cache;
    draw.set_font((e_font_id)font);
    draw.m_justification = _text_justification_left;
    draw.m_scale = frame->text_scale;
    draw.m_flags.set(c_draw_string::_text_flag_wrap_horizontally, wrap_width > 0.0f);
    real_rectangle2d bounds;
    bounds.x0 = 0.0f;
    bounds.y0 = 0.0f;
    bounds.x1 = wrap_width > 0.0f ? wrap_width * frame->scale : 8192.0f;
    bounds.y1 = 8192.0f;
    draw.m_bounds = bounds;
    draw.m_clip_bounds = bounds;
    rectangle2d measured;
    if (draw.compute_wchar_string_bounds(&cache, text, &measured, NULL) && measured.x1 >= measured.x0) {
        *width = (float)(measured.x1 - measured.x0) / frame->scale;
        *height = (float)(measured.y1 - measured.y0) / frame->scale;
    }
}

static bool layout_sdf_text(const s_frame *frame, const wchar_t *string, long font, float wrap_width,
    float *width, float *height, const real_rectangle2d *bounds, unsigned long color, long justification);

static void measure(const s_frame *frame, const wchar_t *text, long font, float wrap_width, float *width, float *height)
{
    if (frame->sdf_text && layout_sdf_text(frame, text, font, wrap_width * frame->scale, width, height, NULL, 0,
                                         _text_justification_left)) {
        *width /= frame->scale;
        *height /= frame->scale;
        return;
    }
    measure_bitmap(frame, text, font, wrap_width, width, height);
}

static float text_width(const s_frame *frame, const wchar_t *text, long font)
{
    float width, height;
    measure(frame, text, font, 0.0f, &width, &height);
    return width;
}

// `text` cut to `width` authored pixels with "..." when it does not fit (the longest prefix that does).
static void fit(const s_frame *frame, const wchar_t *text, long font, float width, wchar_t *out, long capacity)
{
    wide_copy(out, capacity, text);
    if (text_width(frame, out, font) <= width)
        return;
    long low = 0, high = wide_length(text);
    if (high > capacity - 4)
        high = capacity - 4;
    while (low < high) { // the longest prefix + "..." that fits
        const long middle = (low + high + 1) / 2;
        wide_copy(out, middle + 1, text);
        out[middle] = '.';
        out[middle + 1] = '.';
        out[middle + 2] = '.';
        out[middle + 3] = 0;
        if (text_width(frame, out, font) <= width)
            low = middle;
        else
            high = middle - 1;
    }
    while (low > 0 && text[low - 1] == ' ')
        low--;
    wide_copy(out, low + 1, text);
    out[low] = '.';
    out[low + 1] = '.';
    out[low + 2] = '.';
    out[low + 3] = 0;
}

enum e_guide_text_mode { k_guide_text_setting, k_guide_text_original, k_guide_text_hd, k_guide_text_sdf };

static e_guide_text_mode guide_text_mode()
{
    static const e_guide_text_mode mode = [] {
        const char *setting = getenv("ODST_GUIDE_HD_TEXT");
        if (setting && !strcmp(setting, "0"))
            return k_guide_text_original;
        if (setting && !strcmp(setting, "1"))
            return k_guide_text_hd;
        if (setting && (!strcmp(setting, "sdf") || !strcmp(setting, "2")))
            return k_guide_text_sdf;
        return k_guide_text_setting;
    }();
    return mode;
}

static bool g_guide_text_scope;

// Text in the box (authored pixels), as a text widget draws it: user_interface_text_render.
static void text_bitmap(const s_frame *frame, const wchar_t *string, long font, float x0, float y0, float x1, float y1,
    unsigned long color, long justification, bool wrap)
{
    if (string[0] == 0)
        return;
    // the text widget render data with the 1024-character text (the upstream sync moved `text` out of the base type)
    static s_gui_text_widget_extra_large_render_data data; // 2 KB of text: not on the presenting thread's stack
    memset(&data, 0, sizeof(data));
    data.font = font;
    data.style = _text_style_none;
    data.justification = justification;
    data.shadow_style = 1; // a drop shadow
    data.color = faded(frame, color);
    const float shadow_alpha = (float)(k_text_shadow >> 24) * (float)(color >> 24) / 255.0f;
    data.shadow_color = faded(frame, (unsigned long)shadow_alpha << 24);
    data.wrap_horizontally = wrap;
    data.scale = frame->text_scale;
    data.bounds.x0 = fx(frame, x0);
    data.bounds.y0 = fy(frame, y0);
    data.bounds.x1 = fx(frame, x1);
    data.bounds.y1 = fy(frame, y1);
    data.clip_bounds = data.bounds;
    wide_copy(data.text, sizeof(data.text) / sizeof(data.text[0]), string);
    rectangle2d viewport;
    viewport.x0 = 0;
    viewport.y0 = 0;
    viewport.x1 = (short)frame->width;
    viewport.y1 = (short)frame->height;
    g_guide_text_scope = guide_text_mode() != k_guide_text_setting;
    user_interface_text_render(&data, &viewport);
    g_guide_text_scope = false;
}

const int k_hd_atlas_width = 2048;
const int k_hd_atlas_height = 2048;
const int k_hd_atlas_entries = 2048;
const int k_hd_max_pixel_height = 192;

static const s_font_header *sdf_font_header()
{
    const s_font_header *header = font_get_header(k_font_title);
    return header && !strcmp(header->name, "conduit-32") ? header : NULL;
}

const float k_sdf_nominal_height = 32.0f; // Conduit-32's size label. Its ascent and descent total 45 pixels.
const int k_sdf_subpixels = 4;
const int k_sdf_padding = 2;
const int k_sdf_source_width = 256, k_sdf_source_height = 64; // font cache limits
const int k_sdf_grid_width = (k_sdf_source_width + 2 * k_sdf_padding) * k_sdf_subpixels;
const int k_sdf_grid_height = (k_sdf_source_height + 2 * k_sdf_padding) * k_sdf_subpixels;
const float k_sdf_far = 1.0e9f;

static float clamp(float value, float low, float high);

static float bilinear(float a, float b, float c, float d, float x, float y)
{
    const float top = a + (b - a) * x, bottom = c + (d - c) * x;
    return top + (bottom - top) * y;
}

static float sdf_source_alpha(const unsigned short *pixels, int width, int height, int x, int y)
{
    return x >= 0 && x < width && y >= 0 && y < height ? (pixels[y * width + x] >> 12) / 15.0f : 0.0f;
}

// Find the nearest 0.5-alpha crossing along a grid line. Interpolating between coverage samples
// places each site at a fractional coordinate even on the 4x grid.
static void sdf_seed_line(const float *alpha, float *distance, int count, int stride)
{
    for (int step = 1; step >= -1; step -= 2) {
        float site = -k_sdf_far;
        for (int i = step > 0 ? 0 : count - 1; i >= 0 && i < count; i += step) {
            const int j = i - step;
            const float a = alpha[i * stride];
            if (j >= 0 && j < count) {
                const float b = alpha[j * stride];
                if ((a >= 0.5f) != (b >= 0.5f))
                    site = j + step * (0.5f - b) / (a - b);
            }
            const float delta = i - site;
            const float squared = site == -k_sdf_far ? k_sdf_far : delta * delta;
            float &value = distance[i * stride];
            if (step > 0 || squared < value)
                value = squared;
        }
    }
}

// Felzenszwalb-Huttenlocher squared EDT. Each input supplies the squared distance along the first
// axis, and the lower envelope adds the squared distance along the perpendicular axis.
static void sdf_transform_line(float *distance, int count, int stride)
{
    float cost[k_sdf_grid_width], boundary[k_sdf_grid_width];
    int site[k_sdf_grid_width];
    int last = -1;
    for (int i = 0; i < count; i++) {
        const float value = distance[i * stride];
        if (value == k_sdf_far)
            continue;
        float cut = -k_sdf_far;
        while (last >= 0) {
            const int previous = site[last];
            cut = (value - cost[last]) / (2 * (i - previous)) + (i + previous) * 0.5f;
            if (cut > boundary[last])
                break;
            last--;
        }
        last++;
        site[last] = i;
        cost[last] = value;
        boundary[last] = last == 0 ? -k_sdf_far : cut;
    }
    if (last < 0)
        return;
    for (int i = 0, nearest = 0; i < count; i++) {
        while (nearest < last && boundary[nearest + 1] < i)
            nearest++;
        const int delta = i - site[nearest];
        distance[i * stride] = cost[nearest] + delta * delta;
    }
}

// Smooth out the disc bitmap's quantized diagonals over one source pixel. Filtering the field
// before rasterization keeps the final antialiasing width independent of the output size.
static void sdf_smooth_line(const float *source, float *dest, int count, int stride)
{
    for (int i = 0; i < count; i++) {
        float total = 0.0f;
        for (int k = -k_sdf_subpixels; k <= k_sdf_subpixels; k++) {
            const int sample = i + k < 0 ? 0 : i + k >= count ? count - 1 : i + k;
            const int weight = k_sdf_subpixels + 1 - abs(k);
            total += source[sample * stride] * weight;
        }
        dest[i * stride] = total / ((k_sdf_subpixels + 1) * (k_sdf_subpixels + 1));
    }
}

static bool sdf_glyph(uint32_t pixel_height, uint32_t codepoint, s_port_hd_glyph *glyph,
    float *advance, uint8_t *coverage, size_t capacity)
{
    static unsigned short pixels[k_sdf_source_width * k_sdf_source_height];
    int width, height, origin_x, origin_y;
    const float scale = pixel_height / k_sdf_nominal_height;
    {
        // The cache owns the packed bytes. Decode into scratch space while its lock is held.
        c_font_cache cache;
        const utf32 character = { (long)codepoint };
        const e_font_id font = (e_font_id)k_font_title;
        const s_font_character *source = NULL;
        if (!cache.get_character(font, character, true, NULL, NULL, &source) || !source)
            return false;
        width = source->width;
        height = source->height;
        if (width <= 0 || width > k_sdf_source_width || height <= 0 || height > k_sdf_source_height ||
            !cache.get_pixels(font, character, source, pixels))
            return false;
        origin_x = source->bearing;
        origin_y = source->top;
        // The disc's stored advance starts at the bitmap origin.
        *advance = (source->advance + origin_x) * scale;
    }
    *glyph = {};
    int left = width, top = height, right = 0, bottom = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            if (!(pixels[y * width + x] >> 12))
                continue;
            if (x < left) left = x;
            if (y < top) top = y;
            if (x >= right) right = x + 1;
            if (y >= bottom) bottom = y + 1;
        }
    if (left >= right)
        return true; // A space has an advance and no atlas tile.
    left -= k_sdf_padding;
    top -= k_sdf_padding;
    right += k_sdf_padding;
    bottom += k_sdf_padding;

    const int grid_width = (right - left) * k_sdf_subpixels;
    const int grid_height = (bottom - top) * k_sdf_subpixels;
    static float alpha[k_sdf_grid_width * k_sdf_grid_height];
    static float horizontal[k_sdf_grid_width * k_sdf_grid_height];
    static float vertical[k_sdf_grid_width * k_sdf_grid_height];
    for (int y = 0; y < grid_height; y++) {
        const float sy = top + (y + 0.5f) / k_sdf_subpixels - 0.5f;
        const int iy = (int)floorf(sy);
        for (int x = 0; x < grid_width; x++) {
            const float sx = left + (x + 0.5f) / k_sdf_subpixels - 0.5f;
            const int ix = (int)floorf(sx);
            alpha[y * grid_width + x] = bilinear(sdf_source_alpha(pixels, width, height, ix, iy),
                sdf_source_alpha(pixels, width, height, ix + 1, iy),
                sdf_source_alpha(pixels, width, height, ix, iy + 1),
                sdf_source_alpha(pixels, width, height, ix + 1, iy + 1), sx - ix, sy - iy);
        }
    }
    for (int y = 0; y < grid_height; y++)
        sdf_seed_line(alpha + y * grid_width, horizontal + y * grid_width, grid_width, 1);
    for (int x = 0; x < grid_width; x++)
        sdf_seed_line(alpha + x, vertical + x, grid_height, grid_width);
    for (int x = 0; x < grid_width; x++)
        sdf_transform_line(horizontal + x, grid_height, grid_width);
    for (int y = 0; y < grid_height; y++)
        sdf_transform_line(vertical + y * grid_width, grid_width, 1);
    const bool has_contour = horizontal[0] < k_sdf_far || vertical[0] < k_sdf_far;
    const float screen_distance = scale / k_sdf_subpixels;
    if (has_contour) {
        for (int i = 0; i < grid_width * grid_height; i++) {
            const float squared = horizontal[i] < vertical[i] ? horizontal[i] : vertical[i];
            const float distance = sqrtf(squared) * screen_distance;
            alpha[i] = alpha[i] >= 0.5f ? distance : -distance;
        }
        for (int y = 0; y < grid_height; y++)
            sdf_smooth_line(alpha + y * grid_width, horizontal + y * grid_width, grid_width, 1);
        for (int x = 0; x < grid_width; x++)
            sdf_smooth_line(horizontal + x, alpha + x, grid_height, grid_width);
    }

    const int x0 = (int)floorf((left + origin_x) * scale), x1 = (int)ceilf((right + origin_x) * scale);
    const int y0 = (int)floorf((top - origin_y) * scale), y1 = (int)ceilf((bottom - origin_y) * scale);
    glyph->width = x1 - x0;
    glyph->height = y1 - y0;
    glyph->bearing_x = x0;
    glyph->bearing_y = -y0;
    if ((size_t)glyph->width * glyph->height > capacity)
        return false;
    for (int y = 0; y < glyph->height; y++) {
        const float sy = clamp((y0 + y + 0.5f) / screen_distance + (origin_y - top) * k_sdf_subpixels - 0.5f,
            0.0f, (float)(grid_height - 2));
        const int iy = (int)sy;
        for (int x = 0; x < glyph->width; x++) {
            const float sx = clamp((x0 + x + 0.5f) / screen_distance - (left + origin_x) * k_sdf_subpixels - 0.5f,
                0.0f, (float)(grid_width - 2));
            const int ix = (int)sx;
            const float *cell = alpha + iy * grid_width + ix;
            const float sample = bilinear(cell[0], cell[1], cell[grid_width], cell[grid_width + 1], sx - ix, sy - iy);
            // Offset by a fraction of a source pixel to retain thin strokes after smoothing.
            const float opacity = has_contour ? clamp(0.5f + (sample + 0.10f * scale) / 1.2f, 0.0f, 1.0f) : sample;
            coverage[y * glyph->width + x] = (uint8_t)(opacity * 255.0f + 0.5f);
        }
    }
    return true;
}

struct s_hd_atlas_glyph
{
    uint32_t key;
    float ink_center_x;
    s_port_hd_glyph glyph;
    float advance;
    int x, y;
    bool missing;
};

struct s_hd_atlas
{
    IDirect3DDevice9 *device;
    IDirect3DTexture9 *texture;
    int x, y, row_height;
    bool full;
    bool reported_failure;
    unsigned long failed_at; // GetTickCount of the last failed allocation; 0 when none
    s_hd_atlas_glyph entries[k_hd_atlas_entries];
};

static s_hd_atlas g_hd_atlas, g_sdf_atlas;

// Retry a failed atlas allocation after a delay instead of once per glyph.
const unsigned long k_hd_atlas_retry_milliseconds = 10000;

static bool create_hd_atlas_texture(s_hd_atlas &atlas, const char *name)
{
    if (atlas.texture)
        return true;
    const unsigned long now = GetTickCount();
    if (atlas.failed_at != 0 && now - atlas.failed_at < k_hd_atlas_retry_milliseconds)
        return false;
    atlas.texture = static_cast<IDirect3DTexture9 *>(D3DDevice_CreateTexture(k_hd_atlas_width,
        k_hd_atlas_height, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DRTYPE_TEXTURE));
    if (atlas.texture) {
        atlas.failed_at = 0;
        return true;
    }
    atlas.failed_at = now ? now : 1;
    if (!atlas.reported_failure) {
        atlas.reported_failure = true;
        port_write_error(name[0] == 'S'
            ? "port: HD text: could not allocate the 16 MB SDF glyph atlas; the Guide uses the game's font\n"
            : "port: HD text: could not allocate the 16 MB HD glyph atlas; menus use the game's font\n");
    }
    return false;
}

static bool prepare_hd_atlas(s_hd_atlas &atlas)
{
    IDirect3DDevice9 *device = c_rasterizer::get_device();
    if (!create_hd_atlas_texture(atlas, &atlas == &g_sdf_atlas ? "SDF" : "HD"))
        return false;
    if (atlas.device != device || atlas.full) {
        // The port's texture allocation is device-independent. Reset packing and upload fresh
        // tiles on demand, including after the backend device changes.
        atlas.device = device;
        atlas.x = atlas.y = atlas.row_height = 0;
        atlas.full = false;
        memset(atlas.entries, 0, sizeof(atlas.entries));
    }
    return true;
}

struct s_glyph_ink_sum
{
    double mass, sx;

    void add(unsigned int alpha, int x)
    {
        mass += alpha;
        sx += alpha * x;
    }

    float center_x() const
    {
        return mass ? (float)(sx / mass + 0.5) : 0.0f;
    }
};

// Magnifying the retail alpha mask softens a stem on both sides. The sharp atlas
// needs a fractional inset to reproduce that apparent weight. The 1440p body
// and title captures fit about half and two thirds of an atlas texel, respectively.
static uint8_t hd_edge_coverage(const uint8_t *alpha, int width, int height, int x, int y, unsigned int inset)
{
    const int i = y * width + x;
    if (!inset)
        return alpha[i];
    unsigned int neighbor = 0;
    if (x > 0 && x + 1 < width && y > 0 && y + 1 < height) {
        neighbor = MIN(alpha[i - 1], alpha[i + 1]);
        neighbor = MIN(neighbor, alpha[i - width]);
        neighbor = MIN(neighbor, alpha[i + width]);
        neighbor = MIN(neighbor, alpha[i]);
    }
    return (uint8_t)((alpha[i] * (256 - inset) + neighbor * inset + 128) >> 8);
}

// The ODST strikes use six decoded alpha levels. Keep intermediate HD
// coverage continuous while matching the measured transition at a stem edge.
static uint8_t agency_edge_coverage(uint8_t value)
{
    static const uint8_t area[] = {0, 64, 79, 106, 120, 132, 145, 155, 168, 204, 219, 255};
    static const uint8_t alpha[] = {0, 0, 119, 119, 136, 136, 187, 187, 204, 204, 255, 255};
    if (value == 0 || value == 255)
        return value;
    for (int i = 1; i < NUMBEROF(area); ++i) {
        if (value <= area[i]) {
            const int span = area[i] - area[i - 1];
            return alpha[i - 1] + ((value - area[i - 1]) * (alpha[i] - alpha[i - 1]) + span / 2) / span;
        }
    }
    return 255;
}

static const s_hd_atlas_glyph *hd_atlas_glyph(s_hd_atlas &atlas, bool sdf, e_port_hd_font_family family, uint32_t pixel_height, uint32_t codepoint)
{
    // Both backends accept BMP codepoints and heights up to 192 pixels.
    const uint32_t key = ((uint32_t)family << 24) | (pixel_height << 16) | codepoint;
    const uint32_t start = (key * 2654435761u) >> 21;
    s_hd_atlas_glyph *entry = NULL;
    for (uint32_t i = 0; i < k_hd_atlas_entries; i++) {
        s_hd_atlas_glyph &candidate = atlas.entries[(start + i) % k_hd_atlas_entries];
        if (candidate.key == key)
            return candidate.missing ? NULL : &candidate;
        if (candidate.key == 0) {
            entry = &candidate;
            break;
        }
    }
    if (!entry)
        atlas.full = true;
    if (atlas.full)
        return NULL;

    static uint8_t coverage[4 * k_hd_max_pixel_height * k_hd_max_pixel_height];
    s_port_hd_glyph glyph;
    float advance;
    if (sdf) {
        if (!sdf_glyph(pixel_height, codepoint, &glyph, &advance, coverage, sizeof(coverage))) {
            entry->key = key;
            entry->missing = true;
            return NULL;
        }
    } else {
        if (!port_hd_font_glyph(family, pixel_height, codepoint, &glyph, coverage, sizeof(coverage))) {
            entry->key = key;
            entry->missing = true;
            return NULL;
        }
        advance = (float)glyph.advance_x;
    }
    if (glyph.width > 0 && glyph.height > 0) {
        const int width = glyph.width + 2, height = glyph.height + 2;
        if (width > k_hd_atlas_width || height > k_hd_atlas_height)
            return NULL;
        if (atlas.x + width > k_hd_atlas_width) {
            atlas.x = 0;
            atlas.y += atlas.row_height;
            atlas.row_height = 0;
        }
        if (atlas.y + height > k_hd_atlas_height) {
            // Keep cached entries valid until this frame finishes.
            atlas.full = true;
            return NULL;
        }
        D3DLOCKED_RECT lock = {};
        atlas.texture->LockRect(0, &lock, NULL, 0);
        if (!lock.pBits || lock.Pitch < k_hd_atlas_width * (int)sizeof(uint32_t)) {
            atlas.texture->UnlockRect(0);
            return NULL;
        }
        uint32_t *dest = static_cast<uint32_t *>(lock.pBits);
        const unsigned int pitch = lock.Pitch / sizeof(*dest);
        const unsigned int inset = MIN(168u, (pixel_height * 256u + 34u) / 68u);
        s_glyph_ink_sum ink = {};
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                uint32_t alpha = 0;
                if (x > 0 && x < width - 1 && y > 0 && y < height - 1) {
                    if (sdf) {
                        alpha = coverage[(y - 1) * glyph.width + x - 1];
                    } else {
                        if (family == PORT_HD_FONT_AGENCY)
                            alpha = agency_edge_coverage(coverage[(y - 1) * glyph.width + x - 1]);
                        else
                            alpha = hd_edge_coverage(coverage, glyph.width, glyph.height, x - 1, y - 1, inset);
                        ink.add(alpha, x - 1);
                    }
                }
                dest[XGAddress2DTiledOffset(atlas.x + x, atlas.y + y, pitch, sizeof(*dest))] =
                    (alpha << 24) | 0x00ffffffu;
            }
        atlas.texture->UnlockRect(0);
        entry->ink_center_x = ink.center_x();
        entry->x = atlas.x + 1;
        entry->y = atlas.y + 1;
        atlas.x += width;
        if (height > atlas.row_height)
            atlas.row_height = height;
    }
    entry->key = key;
    entry->glyph = glyph;
    entry->advance = advance;
    return entry;
}

static void draw_sdf_glyph(const s_frame *frame, const s_hd_atlas_glyph &entry, float x, float baseline,
    const real_rectangle2d &bounds, unsigned long color)
{
    const float left = x + entry.glyph.bearing_x, top = baseline - entry.glyph.bearing_y;
    const float right = left + entry.glyph.width, bottom = top + entry.glyph.height;
    const float x0 = left < bounds.x0 ? bounds.x0 : left, x1 = right > bounds.x1 ? bounds.x1 : right;
    const float y0 = top < bounds.y0 ? bounds.y0 : top, y1 = bottom > bounds.y1 ? bounds.y1 : bottom;
    if (x0 >= x1 || y0 >= y1)
        return;
    const float u0 = (entry.x + x0 - left) / k_hd_atlas_width, u1 = (entry.x + x1 - left) / k_hd_atlas_width;
    const float v0 = (entry.y + y0 - top) / k_hd_atlas_height, v1 = (entry.y + y1 - top) / k_hd_atlas_height;
    const float xs[] = { x0, x1, x1, x0 }, ys[] = { y0, y0, y1, y1 };
    const float us[] = { u0, u1, u1, u0 }, vs[] = { v0, v0, v1, v1 };
    const unsigned long colors[] = { color, color, color, color };
    screen_quad(frame, c_rasterizer_texture_ref(g_sdf_atlas.texture), xs, ys, us, vs, colors, true);
}

struct s_hd_character
{
    wchar_t code;
    float advance;
    const s_hd_atlas_glyph *entry;
};

static bool layout_sdf_text(const s_frame *frame, const wchar_t *string, long font, float wrap_width,
    float *width, float *height, const real_rectangle2d *bounds, unsigned long color, long justification)
{
    *width = *height = 0.0f;
    const int authored_px = font == k_font_title ? 32 : font == k_font_heading ? 23 : font == k_font_body ? 18 : 16;
    const float scaled_px = authored_px * frame->scale + 0.5f;
    const uint32_t pixel_height = scaled_px < 1.0f ? 1u
        : scaled_px > k_hd_max_pixel_height ? k_hd_max_pixel_height : (uint32_t)scaled_px;
    const s_font_header *header = sdf_font_header();
    if (!header)
        return false;
    const float scale = pixel_height / k_sdf_nominal_height;
    const float ascender = header->ascending_height * scale;
    const float descender = -header->descending_height * scale;
    const float line_height = ascender - descender + header->leading_height * scale;
    // Keep the line spacing used by the Guide's body and hint boxes, with the face's baseline metrics.
    const float line = font == k_font_body ? k_line_body * frame->scale
        : font == k_font_small ? k_line_small * frame->scale : line_height;
    const float baseline = (line + ascender + descender) * 0.5f;
    static s_hd_character characters[GUIDE_TEXT];
    int count = 0;
    for (; *string && count < GUIDE_TEXT - 1; string++) {
        const wchar_t code = *string;
        if (code == '|' && string[1] == '|')
            string++; // to_wide escapes literal pipes for the bitmap path.
        s_hd_character &character = characters[count++];
        character = { code, 0.0f, NULL };
        if (code == '\r' || code == '\n')
            continue;
        if ((code >= 0xe100 && code <= 0xe1ff) ||
            (code >= k_keycap_first && code < k_keycap_first + k_keycap_stride * k_keycap_color_count)) {
            const wchar_t button[] = { code, 0 };
            float button_height;
            measure_bitmap(frame, button, font, 0.0f, &character.advance, &button_height);
            character.advance *= frame->scale;
        } else {
            character.entry = hd_atlas_glyph(g_sdf_atlas, true, PORT_HD_FONT_CONDUIT, pixel_height, code);
            if (!character.entry)
                return false;
            character.advance = character.entry->advance;
        }
    }

    const float shadow = (float)floor(0.65f * frame->scale + 0.5f);
    const unsigned long shadow_color = (((k_text_shadow >> 24) * (color >> 24)) / 255) << 24;
    int start = 0;
    while (start < count) {
        int end = start, next = start, space = -1;
        float advance = 0.0f, space_advance = 0.0f;
        for (; end < count; end++) {
            const s_hd_character &character = characters[end];
            if (character.code == '\r' || character.code == '\n')
                break;
            if (character.code == ' ' && (end == start || characters[end - 1].code != ' ')) {
                space = end;
                space_advance = advance;
            }
            if (wrap_width > 0 && end > start && advance + character.advance > wrap_width)
                break;
            advance += character.advance;
        }
        next = end;
        if (end < count) {
            if (characters[end].code == '\r' || characters[end].code == '\n') {
                next++;
            } else {
                if (space > start) {
                    end = next = space;
                    advance = space_advance;
                }
                while (next < count && characters[next].code == ' ')
                    next++;
            }
        }
        if (advance > *width)
            *width = advance;

        if (bounds && bounds->y0 + *height < bounds->y1) {
            const float top = bounds->y0 + *height;
            const float y = (float)floor(top + baseline + 0.5f);
            float left = bounds->x0;
            if (justification == _text_justification_right)
                left = bounds->x1 - advance;
            else if (justification == _text_justification_center)
                left = (bounds->x0 + bounds->x1 - advance) * 0.5f;
            left = (float)floor(left + 0.5f);
            for (int pass = 0; pass < 2; pass++) {
                float x = left;
                for (int i = start; i < end; i++) {
                    const s_hd_character &character = characters[i];
                    if (character.entry) {
                        const float glyph_x = floorf(x + 0.5f);
                        draw_sdf_glyph(frame, *character.entry, glyph_x + (pass == 0 ? shadow : 0.0f),
                            y + (pass == 0 ? shadow : 0.0f), *bounds, pass == 0 ? shadow_color : color);
                    } else if (pass == 1 && character.advance > 0.0f) {
                        const wchar_t button[] = { character.code, 0 };
                        const float x0 = (x - frame->x) / frame->scale;
                        const float y0 = (top - frame->y) / frame->scale;
                        const float right = x + character.advance + frame->scale;
                        text_bitmap(frame, button, font, x0, y0,
                            ((right < bounds->x1 ? right : bounds->x1) - frame->x) / frame->scale,
                            (bounds->y1 - frame->y) / frame->scale, color, _text_justification_left, false);
                    }
                    x += character.advance;
                }
            }
        }
        *height += line;
        start = next;
    }
    return true;
}

static void text(const s_frame *frame, const wchar_t *string, long font, float x0, float y0, float x1, float y1,
    unsigned long color, long justification, bool wrap)
{
    if (frame->sdf_text && x1 > x0 && y1 > y0) {
        real_rectangle2d bounds;
        bounds.x0 = fx(frame, x0);
        bounds.y0 = fy(frame, y0);
        bounds.x1 = fx(frame, x1);
        bounds.y1 = fy(frame, y1);
        float width, height;
        if (layout_sdf_text(frame, string, font, wrap ? bounds.x1 - bounds.x0 : 0.0f, &width, &height,
                           &bounds, color, justification))
            return;
    }
    text_bitmap(frame, string, font, x0, y0, x1, y1, color, justification, wrap);
}

// One line, cut with "..." to fit; returns the width drawn.
static float text_line(const s_frame *frame, const char *utf8, long font, float x0, float y, float x1, float line,
    unsigned long color, long justification, bool upper)
{
    wchar_t wide[GUIDE_LABEL * 2], fitted[GUIDE_LABEL * 2];
    to_wide(utf8, wide, GUIDE_LABEL * 2, upper);
    fit(frame, wide, font, x1 - x0, fitted, GUIDE_LABEL * 2);
    text(frame, fitted, font, x0, y, x1, y + line, color, justification, false);
    return text_width(frame, fitted, font);
}

// Wrapped text, at most `lines` lines; returns the height it took.
static float text_block(const s_frame *frame, const char *utf8, long font, float x0, float y, float x1, float line,
    long lines, unsigned long color)
{
    static wchar_t wide[GUIDE_TEXT];
    to_wide(utf8, wide, GUIDE_TEXT, false);
    if (wide[0] == 0)
        return 0.0f;
    float width, height;
    measure(frame, wide, font, x1 - x0, &width, &height);
    long count = (long)((height + line * 0.5f) / line);
    if (count < 1)
        count = 1;
    if (count > lines)
        count = lines;
    text(frame, wide, font, x0, y, x1, y + count * line + 2.0f, color, _text_justification_left, true);
    return count * line;
}

// ---- the guide ----

struct s_pane_box
{
    float x0, y0, x1, y1;
};

// `a` to `b` by `w` (0..1), channel by channel.
static unsigned long mix(unsigned long a, unsigned long b, float w)
{
    unsigned long out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float ca = (float)((a >> shift) & 0xff), cb = (float)((b >> shift) & 0xff);
        out |= (unsigned long)(ca + (cb - ca) * w + 0.5f) << shift;
    }
    return out;
}

static unsigned long scaled(unsigned long color, float level)
{
    return mix(color & 0xff000000, color, level) | (color & 0xff000000);
}

// The focused list's selection bar, Halo 3's (k_bar_stops): `pulse` 1 at the pulse's peak, 0 at its trough; `alpha`
// its own opacity (an item losing the focus fades out).
static void focus_bar(s_frame *frame, float x0, float y0, float x1, float y1, float pulse, float alpha)
{
    const float frame_alpha = frame->alpha;
    frame->alpha *= alpha;
    const float edge = (y1 - y0) * k_bar_edge_rows;
    const long stops = sizeof(k_bar_stops) / sizeof(k_bar_stops[0]);
    for (long i = 0; i + 1 < stops; i++) {
        const float sx0 = x0 + (x1 - x0) * k_bar_stops[i].at, sx1 = x0 + (x1 - x0) * k_bar_stops[i + 1].at;
        if (sx1 <= sx0)
            continue;
        const unsigned long left = mix(k_bar_stops[i].trough, k_bar_stops[i].peak, pulse);
        const unsigned long right = mix(k_bar_stops[i + 1].trough, k_bar_stops[i + 1].peak, pulse);
        fill_horizontal(frame, sx0, y0, sx1, y0 + edge, left, right);
        fill_horizontal(frame, sx0, y0 + edge, sx1, y1 - edge, scaled(left, k_bar_middle_level),
                        scaled(right, k_bar_middle_level));
        fill_horizontal(frame, sx0, y1 - edge, sx1, y1, left, right);
    }
    frame->alpha = frame_alpha;
}

// The pulse at `elapsed` milliseconds of the focus: 1 at its peak (as the item takes it), 0 at the trough.
static float focus_pulse(unsigned long elapsed)
{
    const float phase = (float)(elapsed % k_pulse_milliseconds) / (float)k_pulse_milliseconds;
    return 0.5f + 0.5f * cosf(phase * 6.28318531f);
}

// Which item of a pane's list has had the focus since when, and which lost it when (the pulse and the fade), kept
// from frame to frame; a new opening or page starts afresh, its selected item at the pulse's peak.
struct s_list_focus
{
    unsigned long session, page_serial;
    long item;                  // -1 none
    unsigned long since;
    long leaving;               // the item that lost the focus, fading out; -1 none
    unsigned long leaving_since;
};

static void focus_follow(s_list_focus *focus, const guide_view_pane *pane, unsigned long session,
    unsigned long page_serial, unsigned long now)
{
    if (focus->session != session || focus->page_serial != page_serial) {
        focus->session = session;
        focus->page_serial = page_serial;
        focus->item = pane->selected;
        focus->since = now;
        focus->leaving = -1;
    } else if (focus->item != pane->selected) {
        focus->leaving = focus->item;
        focus->leaving_since = now;
        focus->item = pane->selected;
        focus->since = now;
    }
    if (focus->leaving >= 0 && now - focus->leaving_since >= k_unfocus_milliseconds)
        focus->leaving = -1;
}

// The list of pane `index` in rows from `y` down to `bottom`, scrolled to keep the selection in view (`first` is the
// pane's first row shown, kept from frame to frame). Menu options in capitals, as Halo 3's lists show theirs; a
// player's name as it is.
// A triangle pointing left or right (a quad with two corners at its tip): a selected setting's marks.
static void side_arrow(const s_frame *frame, float x, float y, float size, bool left, unsigned long color)
{
    const float half = size * 0.5f;
    const float base = left ? x + half : x - half, tip = left ? x - half : x + half;
    const float xs[4] = { fx(frame, base), fx(frame, base), fx(frame, tip), fx(frame, tip) };
    const float ys[4] = { fy(frame, y - size), fy(frame, y + size), fy(frame, y), fy(frame, y) };
    const float uvs[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    const unsigned long colors[4] = { color, color, color, color };
    white_quad(frame, xs, ys, uvs, uvs, colors);
}

static bool draw_spa_icon(const s_frame *frame, unsigned int image_id, float x, float y, float authored_size,
    unsigned long color);

static void draw_list(s_frame *frame, const guide_view_pane *pane, long index, float x0, float x1, float y,
    float bottom, float row_height, long *first, s_list_focus *focus)
{
    long rows = (long)((bottom - y) / row_height + 0.01f);
    if (rows < 1)
        rows = 1;
    if (pane->selected >= 0) {
        if (pane->selected < *first)
            *first = pane->selected;
        if (pane->selected >= *first + rows)
            *first = pane->selected - rows + 1;
    }
    if (*first + rows > pane->item_count)
        *first = pane->item_count > rows ? pane->item_count - rows : 0;
    if (*first < 0)
        *first = 0;
    const bool focused = pane->focused != 0;
    const float text_left = x0 + 20.0f, detail_right = x1 - 12.0f;
    for (long row = 0; row < rows && *first + row < pane->item_count; row++) {
        const long item_index = *first + row;
        const guide_view_item *item = &pane->items[item_index];
        const float top = y + row * row_height, row_bottom = top + row_height - 2.0f;
        const bool selected = item_index == pane->selected;
        if (selected && focused) {
            focus_bar(frame, x0, top, x1, row_bottom, focus_pulse(frame->now - focus->since), 1.0f);
            side_arrow(frame, x0 + 9.0f, top + (row_height - 2.0f) * 0.5f, 4.5f, false, k_white);
        } else if (selected) { // another pane's selection: quieter, still
            fill_horizontal(frame, x0, top, x1, row_bottom, k_bar_unfocused, k_bar_unfocused & 0x00ffffff);
        } else if (focused && item_index == focus->leaving) { // losing the focus: the peak, fading out
            const float fade = (float)(frame->now - focus->leaving_since) / (float)k_unfocus_milliseconds;
            focus_bar(frame, x0, top, x1, row_bottom, 1.0f, fade >= 1.0f ? 0.0f : 1.0f - fade);
        }
        if (item->checked && !(selected && focused)) // signed in, earned: clean amber mark
            fill(frame, x0 + 7.0f, top + row_height * 0.5f - 3.5f, x0 + 11.0f, top + row_height * 0.5f + 2.5f, k_amber);
        const unsigned long color = !item->enabled ? k_disabled : selected ? k_white : k_ice;
        const float line_top = top + (row_height - 2.0f - k_line_body) * 0.5f;
        float item_text_left = text_left;
        if (item->image_id != 0) {
            const float icon_size = 24.0f;
            const float icon_x = text_left + icon_size * 0.5f;
            const float icon_y = top + (row_height - 2.0f) * 0.5f;
            const unsigned long icon_color = item->checked ? 0xffffffff : selected ? 0x99b8b8b8 : 0x66999999;
            if (draw_spa_icon(frame, item->image_id, icon_x, icon_y, icon_size, icon_color))
                item_text_left = text_left + icon_size + 8.0f;
        }
        // the label first; the detail (right-aligned, smaller) in the room it leaves
        wchar_t wide[GUIDE_LABEL * 2], fitted[GUIDE_LABEL * 2];
        to_wide(item->text, wide, GUIDE_LABEL * 2, item->name == 0);
        const float room = detail_right - item_text_left;
        fit(frame, wide, k_font_body, room, fitted, GUIDE_LABEL * 2);
        const float label_width = text_width(frame, fitted, k_font_body);
        text(frame, fitted, k_font_body, item_text_left, line_top, detail_right, line_top + k_line_body + 4.0f, color,
             _text_justification_left, false);
        // shown whole or not at all (a narrow pane: the hint has it)
        wchar_t detail[GUIDE_LABEL * 2];
        to_wide(item->detail, detail, GUIDE_LABEL * 2, false);
        if (detail[0] != 0 && label_width + 18.0f + text_width(frame, detail, k_font_small) <= room) {
            const unsigned long detail_color = !item->enabled ? k_disabled : selected ? 0xcce8e8e8 : 0xcc7c887e;
            text(frame, detail, k_font_small, item_text_left + label_width + 18.0f, line_top + 2.0f, detail_right,
                 line_top + k_line_small + 6.0f, detail_color, _text_justification_right, false);
        }
        add_hit(frame, x0, top, x1, top + row_height, GUIDE_TARGET_ITEM, index, item_index);
    }
    const float mark_x = x1 - 8.0f;
    if (*first > 0) {
        arrow(frame, mark_x, y - 6.0f, 5.0f, true, k_mark);
        add_hit(frame, mark_x - 12.0f, y - 14.0f, mark_x + 12.0f, y + 2.0f, GUIDE_TARGET_SCROLL_UP, index, -1);
    }
    if (*first + rows < pane->item_count) {
        const float mark_y = y + rows * row_height + 6.0f;
        arrow(frame, mark_x, mark_y, 5.0f, false, k_mark);
        add_hit(frame, mark_x - 12.0f, mark_y - 8.0f, mark_x + 12.0f, mark_y + 8.0f, GUIDE_TARGET_SCROLL_DOWN,
                index, -1);
    }
}

// ---- Road to Recon (guide.h: GUIDE_BLADE_ROAD_TO_RECON) ----
//
// Bungie.net's Road to Recon, in HD: "Road to Recon!" over its blue "unlock my recon" button on the left, the seven
// Vidmaster achievements' pictures in a row on the right; a locked one in grey, the button grey until all seven are
// unlocked. The page's items are the seven (in order) and the button.

const float k_recon_card_width = 780.0f;
const float k_recon_panel_height = 124.0f;
const float k_recon_icon = 56.0f;

static bool shows_road_to_recon(const guide_view_pane *pane)
{
    return pane->page == GUIDE_PAGE_BLADE && pane->page_arg == GUIDE_BLADE_ROAD_TO_RECON && pane->item_count > 0;
}

// A ring (a circle's band from radius r0 to r1) centred at (cx, cy), in authored pixels.
static void ring(const s_frame *frame, float cx, float cy, float r0, float r1, unsigned long color)
{
    const int segments = 40;
    const unsigned long colors[4] = { color, color, color, color };
    const float uvs[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    for (int i = 0; i < segments; i++) {
        const float a0 = 6.2831853f * i / segments, a1 = 6.2831853f * (i + 1) / segments;
        const float c0 = (float)cos(a0), s0 = (float)sin(a0), c1 = (float)cos(a1), s1 = (float)sin(a1);
        const float xs[4] = { fx(frame, cx + r0 * c0), fx(frame, cx + r1 * c0), fx(frame, cx + r1 * c1),
                              fx(frame, cx + r0 * c1) };
        const float ys[4] = { fy(frame, cy + r0 * s0), fy(frame, cy + r1 * s0), fy(frame, cy + r1 * s1),
                              fy(frame, cy + r0 * s1) };
        white_quad(frame, xs, ys, uvs, uvs, colors);
    }
}

static void draw_road_to_recon(s_frame *frame, const guide_view_pane *pane, long index, float x0, float y, float x1,
    float bottom, s_list_focus *focus)
{
    const bool focused = pane->focused != 0;
    const float pulse = focus_pulse(frame->now - focus->since);
    const float top = y + 2.0f, panel_bottom = top + k_recon_panel_height;
    // the panel: Bungie.net's black strip between grey hairlines
    fill_vertical(frame, x0, top, x1, panel_bottom, 0xf00b0b0b, 0xf0020202);
    fill(frame, x0, top, x1, top + 1.0f / frame->scale, 0xff3c3c3c);
    fill(frame, x0, panel_bottom - 1.0f / frame->scale, x1, panel_bottom, 0xff3c3c3c);
    // "Road to Recon!"
    text_line(frame, "Road to Recon!", k_font_heading, x0 + 16.0f, top + 22.0f, x0 + 230.0f, 30.0f, 0xffffffff,
              _text_justification_left, false);
    int unlocked = 0;
    for (long i = 0; i < pane->item_count && i < GUIDE_RECON_COUNT; i++)
        unlocked += pane->items[i].checked != 0;
    // "unlock my recon": blue once all seven are unlocked, grey before
    const long button = pane->item_count - 1;
    if (button >= 0 && pane->items[button].id == GUIDE_ITEM_RECON) {
        const bool lit = pane->items[button].enabled != 0, selected = focused && pane->selected == button;
        // sized to its label in conduit-16, as Bungie.net's small button (the body font did not fit)
        const char *caption = pane->items[button].text;
        wchar_t caption_wide[GUIDE_LABEL * 2];
        to_wide(caption, caption_wide, GUIDE_LABEL * 2, false);
        float label_width = text_width(frame, caption_wide, k_font_small);
        if (label_width < 120.0f)
            label_width = 120.0f;
        const float bx0 = x0 + 16.0f, bx1 = bx0 + label_width + 34.0f, by0 = top + 62.0f, by1 = by0 + 28.0f;
        if (selected)
            outline(frame, bx0 - 3.0f, by0 - 3.0f, bx1 + 3.0f, by1 + 3.0f, mix(scaled(k_amber, 0.55f), k_amber, pulse));
        fill_vertical(frame, bx0, by0, bx1, by1, lit ? 0xff245a8c : 0xff3a3a3a, lit ? 0xff123455 : 0xff222222);
        fill(frame, bx0, by0, bx1, by0 + 1.0f / frame->scale, lit ? 0xff4f86bb : 0xff555555);
        outline(frame, bx0, by0, bx1, by1, lit ? 0xff16395c : 0xff1a1a1a);
        const unsigned long label = lit ? 0xffffffff : 0xff8a8a8a;
        text_line(frame, caption, k_font_small, bx0 + 10.0f, by0 + (28.0f - k_line_small) * 0.5f, bx1 - 20.0f, k_line_small,
                  label, _text_justification_left, false); // "unlock my recon", "recon unlocked" once it is
        side_arrow(frame, bx1 - 12.0f, (by0 + by1) * 0.5f, 4.0f, false, lit ? 0xffd8e8ff : 0xff7a7a7a);
        add_hit(frame, bx0, by0, bx1, by1, GUIDE_TARGET_ITEM, index, button);
    }
    // the seven pictures
    const float icons0 = x0 + 250.0f, icons1 = x1 - 10.0f;
    const float pitch = (icons1 - icons0) / GUIDE_RECON_COUNT, cy = top + k_recon_panel_height * 0.5f;
    for (long i = 0; i < pane->item_count && i < GUIDE_RECON_COUNT; i++) {
        const guide_view_item *item = &pane->items[i];
        const float cx = icons0 + pitch * (i + 0.5f);
        const bool selected = focused && pane->selected == i;
        if (selected) // the selection: an amber ring round the badge, pulsing as Halo 3's bar does
            ring(frame, cx, cy, k_recon_icon * 0.5f + 3.0f, k_recon_icon * 0.5f + 6.0f,
                 mix(scaled(k_amber, 0.55f), k_amber, pulse));
        const unsigned int image = item->image_id | (item->checked ? 0u : GUIDE_RECON_IMAGE_GREY);
        if (!draw_spa_icon(frame, image, cx, cy, k_recon_icon, item->checked ? 0xffffffff : 0xffb0b0b0)) {
            // no picture yet (the other game has not run with this profile): a grey badge
            ring(frame, cx, cy, k_recon_icon * 0.5f - 4.0f, k_recon_icon * 0.5f - 1.0f, 0xff4a4a4a);
            text_line(frame, "?", k_font_heading, cx - 20.0f, cy - 15.0f, cx + 20.0f, 30.0f, 0xff6a6a6a,
                      _text_justification_center, false);
        }
        add_hit(frame, cx - pitch * 0.5f, top, cx + pitch * 0.5f, panel_bottom, GUIDE_TARGET_ITEM, index, i);
    }
    // how far along, under the panel
    char count[GUIDE_LABEL] = "0 of 7 Vidmaster achievements unlocked";
    count[0] = (char)('0' + (unlocked > 9 ? 9 : unlocked));
    text_line(frame, count, k_font_small, x0, panel_bottom + 8.0f, x1, k_line_small + 4.0f,
              unlocked == GUIDE_RECON_COUNT ? k_amber : k_ice, _text_justification_left, false);
    (void)bottom;
}

// The lines of a read-only field's text ('\n' between them).
static long field_lines(const guide_view_pane *pane)
{
    long lines = 1;
    for (const char *c = pane->field; *c != 0; c++)
        lines += *c == '\n';
    return lines;
}

// The height a pane's field takes.
static float field_height(const guide_view_pane *pane)
{
    return pane->field_readonly ? field_lines(pane) * k_line_body + 16.0f : 34.0f;
}

// A text field: Create Profile's gamertag or a lobby code being typed, with its caret, the end of a text too long for
// it in view (as a text box scrolls); or, read-only, a lobby code to copy down, centred in its lines.
static float draw_field(const s_frame *frame, const guide_view_pane *pane, float x0, float x1, float y)
{
    const float height = field_height(pane);
    fill(frame, x0, y, x1, y + height, k_field);
    static wchar_t wide[GUIDE_FIELD]; // the presenting thread's
    to_wide(pane->field, wide, GUIDE_FIELD, false);
    if (pane->field_readonly) {
        outline(frame, x0, y, x1, y + height, k_field_border);
        text(frame, wide, k_font_body, x0 + 10.0f, y + 7.0f, x1 - 10.0f, y + height - 4.0f, k_white,
             _text_justification_center, false);
        return height;
    }
    outline(frame, x0, y, x1, y + height, pane->focused ? k_card_border : k_field_border);
    // the longest end of the text that fits
    const float room = x1 - x0 - 24.0f;
    const wchar_t *shown = wide;
    if (text_width(frame, wide, k_font_body) > room) {
        long low = 1, high = wide_length(wide); // the first character shown
        while (low < high) {
            const long middle = (low + high) / 2;
            if (text_width(frame, wide + middle, k_font_body) <= room)
                high = middle;
            else
                low = middle + 1;
        }
        shown = wide + low;
    }
    const float text_y = y + (height - k_line_body) * 0.5f - 1.0f;
    text(frame, shown, k_font_body, x0 + 10.0f, text_y, x1 - 10.0f, text_y + k_line_body + 4.0f, k_white,
         _text_justification_left, false);
    if (pane->focused && (frame->now / k_caret_blink_milliseconds) % 2 == 0) {
        const float caret = x0 + 10.0f + text_width(frame, shown, k_font_body) + 2.0f;
        fill(frame, caret, y + 7.0f, caret + 2.0f, y + height - 7.0f, k_amber);
    }
    return height;
}

static const char *osk_tile_label(char key, char literal[2])
{
    switch (key) {
    case '^': return "Aa";
    case ' ': return "SP";
    case '\t': return "^V";
    case '\b': return "DEL";
    case '\r': return "OK";
    default:
        literal[0] = key;
        literal[1] = 0;
        return literal;
    }
}

static float osk_grid_height(long pane_index)
{
    char grid[64];
    int selected = 0, columns = 0;
    if (!guide_ingame_osk((int)pane_index, grid, &selected, &columns) || columns <= 0)
        return 0.0f;
    long count = 0;
    while (grid[count] != 0)
        count++;
    const long rows = (count + columns - 1) / columns;
    return rows > 0 ? rows * 32.0f - 4.0f : 0.0f;
}

// Visual 10x4 OSK tile grid with pulsing amber letter highlight (no brackets).
static float draw_osk_grid(s_frame *frame, long pane_index, float x0, float x1, float y, bool focused)
{
    char grid[64];
    int selected = -1, columns = 0;
    if (!guide_ingame_osk((int)pane_index, grid, &selected, &columns) || columns <= 0)
        return 0.0f;
    long count = 0;
    while (grid[count] != 0)
        count++;
    if (count <= 0)
        return 0.0f;
    const long rows = (count + columns - 1) / columns;
    const float gap = 4.0f;
    const float cell_w = (x1 - x0 - (float)(columns - 1) * gap) / (float)columns;
    const float cell_h = 28.0f;
    const float pulse = focus_pulse(frame->now);
    for (long i = 0; i < count; i++) {
        const long r = i / columns, c = i % columns;
        const float cx0 = x0 + (float)c * (cell_w + gap);
        const float cy0 = y + (float)r * (cell_h + gap);
        const float cx1 = cx0 + cell_w;
        const float cy1 = cy0 + cell_h;
        const bool is_sel = focused && i == selected;
        if (is_sel) {
            focus_bar(frame, cx0, cy0, cx1, cy1, pulse, 1.0f);
            outline(frame, cx0, cy0, cx1, cy1, 0xe6f0b65a);
        } else {
            fill(frame, cx0, cy0, cx1, cy1, 0x66141312);
            outline(frame, cx0, cy0, cx1, cy1, k_pane_border);
        }
        char literal[2];
        const char *label = osk_tile_label(grid[i], literal);
        const bool special = grid[i] == '^' || grid[i] == ' ' || grid[i] == '\t' || grid[i] == '\b' || grid[i] == '\r';
        wchar_t wide[8];
        to_wide(label, wide, 8, false);
        const long font = special ? k_font_small : k_font_body;
        const float line_h = special ? k_line_small : k_line_body;
        const float ty = cy0 + (cell_h - line_h) * 0.5f - 1.0f;
        const unsigned long color = is_sel ? k_white : special ? k_ice : k_hilite;
        text(frame, wide, font, cx0, ty, cx1, ty + line_h + 4.0f, color, _text_justification_center, false);
    }
    return (float)rows * (cell_h + gap) - gap;
}

// The guide's top level, its menu, shows every row without scrolling (the pages it leads to scroll).
static bool shows_every_row(const guide_view_pane *pane)
{
    return strcmp(pane->title, "Guide") == 0;
}

// The hint lines such a page keeps room for whatever is selected: the menu's (a disabled item's why, Account's) is one.
static long every_row_hint_lines(const guide_view_pane *)
{
    return 1;
}

// The row height that fits all of `pane`'s rows from `y` to `bottom` (less the hint, `hint_height`, or the room kept
// for it), at most k_row_height.
static float every_row_height(const guide_view_pane *pane, float y, float bottom, float hint_height)
{
    if (pane->item_count <= 0)
        return k_row_height;
    const float kept = every_row_hint_lines(pane) * k_line_small + 10.0f;
    const float room = bottom - (hint_height > kept ? hint_height : kept) - 8.0f - (y + 4.0f);
    float height = (float)(long)(room / (float)pane->item_count);
    return height > k_row_height ? k_row_height : height < k_fit_min_row_height ? k_fit_min_row_height : height;
}

// The contents of a pane (below its header): its page's title (when the card's is another page's), text, field, OSK,
// list, hint. `narrow`: one of several panes side by side.
static void draw_pane_body(s_frame *frame, const guide_view_pane *pane, long index, float x0, float y, float x1,
    float bottom, bool show_title, bool narrow, long *first, s_list_focus *focus)
{
    if (show_title && pane->title[0] != 0) {
        text_line(frame, pane->title, k_font_heading, x0, y, x1, 30.0f, k_hilite, _text_justification_left, true);
        y += 34.0f;
    }
    if (pane->body[0] != 0 && !shows_road_to_recon(pane)) // (the page draws its own)
        y += text_block(frame, pane->body, k_font_body, x0, y, x1, k_line_body, narrow ? 4 : 5, k_ice) + 10.0f;
    if (pane->has_field)
        y += draw_field(frame, pane, x0, x1, y) + 12.0f;
    const float osk_h = draw_osk_grid(frame, index, x0, x1, y, pane->focused != 0);
    if (osk_h > 0.0f)
        y += osk_h + 10.0f;
    // the hint, from the bottom up
    float hint_height = 0.0f;
    if (pane->hint[0] != 0) {
        static wchar_t wide[GUIDE_TEXT / 4];
        to_wide(pane->hint, wide, GUIDE_TEXT / 4, false);
        float width, height;
        measure(frame, wide, k_font_small, x1 - x0, &width, &height);
        long lines = (long)((height + k_line_small * 0.5f) / k_line_small);
        lines = lines < 1 ? 1 : lines > k_hint_lines ? k_hint_lines : lines;
        hint_height = lines * k_line_small + 10.0f;
        rule(frame, x0, x1, bottom - hint_height - 2.0f, k_rule);
        text(frame, wide, k_font_small, x0, bottom - hint_height + 6.0f, x1, bottom + 2.0f, k_dim,
             _text_justification_left, true);
    }
    if (shows_road_to_recon(pane)) {
        draw_road_to_recon(frame, pane, index, x0, y, x1, bottom - hint_height - 8.0f, focus);
        return;
    }
    const float row_height = shows_every_row(pane) ? every_row_height(pane, y, bottom, hint_height) : k_row_height;
    if (pane->item_count > 0)
        draw_list(frame, pane, index, x0 - 6.0f, x1 + 6.0f, y + 4.0f, bottom - hint_height - 8.0f, row_height, first,
                  focus);
}

// Subtle Halo 2-inspired tech corner brackets around the Guide card.
static void draw_card_brackets(const s_frame *frame, float x0, float y0, float x1, float y1)
{
    const float lh = 26.0f, lv = 20.0f, t = 2.0f;
    // top-left
    fill(frame, x0, y0, x0 + lh, y0 + t, k_bracket);
    fill(frame, x0, y0, x0 + t, y0 + lv, k_bracket);
    // top-right
    fill(frame, x1 - lh, y0, x1, y0 + t, k_bracket);
    fill(frame, x1 - t, y0, x1, y0 + lv, k_bracket);
    // bottom-left
    fill(frame, x0, y1 - t, x0 + lh, y1, k_bracket);
    fill(frame, x0, y1 - lv, x0 + t, y1, k_bracket);
    // bottom-right
    fill(frame, x1 - lh, y1 - t, x1, y1, k_bracket);
    fill(frame, x1 - t, y1 - lv, x1, y1, k_bracket);
}

static wchar_t guide_prompt_character(bool kbm, wchar_t button)
{
    if (!kbm) return button;
    unsigned control = port_kbm_glyph_control(button);
    return (wchar_t)port_keycap_character(port_input_guide_button_label(k_kbm_guide, control),
        port_kbm_control_color(control));
}

static float draw_prompt(const s_frame *frame, bool kbm, wchar_t glyph, const char *label, float x,
    float y_center, unsigned long color, wchar_t glyph2 = 0)
{
    const float line_top = y_center - k_line_body * 0.5f - 1.0f;
    wchar_t wide[GUIDE_LABEL + 3];
    wchar_t code = guide_prompt_character(kbm, glyph);
    wchar_t code2 = glyph2 != 0 ? guide_prompt_character(kbm, glyph2) : 0;   // a second glyph (left / right: Sort)
    int prefix = 0;
    if (code) {
        wide[prefix++] = code;
        if (code2)
            wide[prefix++] = code2;
        wide[prefix++] = ' ';
    }
    to_wide(label, wide + prefix, GUIDE_LABEL, true);
    const float width = text_width(frame, wide, k_font_body);
    text(frame, wide, k_font_body, x, line_top, x + width + 8.0f, line_top + k_line_body + 4.0f, color,
         _text_justification_left, false);
    return width;
}

// The card's footer: minimal, non-redundant prompts matching the active input device (Gamepad or Keyboard & Mouse).
static void draw_footer(const s_frame *frame, float x0, float y0, float x1, float y1, bool closes, bool has_select,
    bool achievements)
{
    fill(frame, x0, y0, x1, y1, k_footer);
    rule(frame, x0, x1, y0, k_rule);
    const bool kbm = port_input_last_source_is_kbm() != 0;
    const float y_center = (y0 + y1) * 0.5f;
    float x = x0 + k_padding;
    if (has_select) {
        const float w = draw_prompt(frame, kbm, _ui_character_a_button, "Select", x, y_center, k_white);
        add_hit(frame, x - 6.0f, y0 + 4.0f, x + w + 6.0f, y1 - 4.0f, GUIDE_TARGET_ACCEPT, -1, -1);
        x += w + 28.0f;
    }
    const float bw = draw_prompt(frame, kbm, _ui_character_b_button, closes ? "Close" : "Back", x, y_center, k_white);
    add_hit(frame, x - 6.0f, y0 + 4.0f, x + bw + 6.0f, y1 - 4.0f, GUIDE_TARGET_BACK, -1, -1);
    if (achievements) { // the Achievements page: Y filters (all, unlocked, locked), left / right sort
        x += bw + 28.0f;
        const float fw = draw_prompt(frame, kbm, k_glyph_y, "Filter", x, y_center, k_white);
        add_hit(frame, x - 6.0f, y0 + 4.0f, x + fw + 6.0f, y1 - 4.0f, GUIDE_TARGET_FILTER, -1, -1);
        x += fw + 28.0f;
        const float sw = draw_prompt(frame, kbm, k_glyph_dpad_left, "Sort", x, y_center, k_white, k_glyph_dpad_right);
        add_hit(frame, x - 6.0f, y0 + 4.0f, x + sw + 6.0f, y1 - 4.0f, GUIDE_TARGET_SORT, -1, -1);
    }
}

// LB / RB (or Q / E on keyboard) blades, under the header of a page the menu leads to.
static void draw_tabs(const s_frame *frame, const guide_view_pane *pane, float x0, float y0, float x1)
{
    const float y1 = y0 + k_tabs_height;
    fill_vertical(frame, x0, y0, x1, y1, 0x40000000, 0x18000000);
    rule(frame, x0, x1, y1 - 1.0f, k_rule);
    const bool kbm = port_input_last_source_is_kbm() != 0;
    const float left = x0 + k_padding, right = x1 - k_padding;
    const float y_center = (y0 + y1) * 0.5f;
    const wchar_t lb[] = { guide_prompt_character(kbm, _ui_character_left_bumper), 0 };
    const wchar_t rb[] = { guide_prompt_character(kbm, _ui_character_right_bumper), 0 };
    const float lb_width = text_width(frame, lb, k_font_body), rb_width = text_width(frame, rb, k_font_body);
    const float glyph_top = y0 + (k_tabs_height - k_line_body) * 0.5f - 1.0f;
    text(frame, lb, k_font_body, left, glyph_top, left + lb_width + 8.0f, glyph_top + k_line_body + 4.0f, k_white,
         _text_justification_left, false);
    text(frame, rb, k_font_body, right - rb_width - 4.0f, glyph_top, right + 4.0f, glyph_top + k_line_body + 4.0f,
         k_white, _text_justification_right, false);
    add_hit(frame, left - 8.0f, y0, left + lb_width + 8.0f, y1, GUIDE_TARGET_PREVIOUS_TAB, -1, -1);
    add_hit(frame, right - rb_width - 8.0f, y0, right + 8.0f, y1, GUIDE_TARGET_NEXT_TAB, -1, -1);
    const float inner0 = left + lb_width + 12.0f, inner1 = right - rb_width - 12.0f;
    // each label its own width and an even share of the room left, whole while at least 6 pixels separate two (the
    // five blades of a one-pane card); cells of one width, cut to fit, when the labels are too long even for that
    wchar_t labels[GUIDE_TABS][GUIDE_LABEL * 2];
    float widths[GUIDE_TABS], total = 0.0f;
    for (long i = 0; i < pane->tab_count; i++) {
        to_wide(pane->tabs[i], labels[i], GUIDE_LABEL * 2, true);
        widths[i] = text_width(frame, labels[i], k_font_small);
        total += widths[i];
    }
    const float room = inner1 - inner0;
    const bool natural = total + 6.0f * (float)pane->tab_count <= room;
    const float share = natural ? (room - total) / (float)pane->tab_count : room / (float)pane->tab_count;
    const float label_top = y0 + (k_tabs_height - k_line_small) * 0.5f - 2.0f;
    float cx0 = inner0;
    for (long i = 0; i < pane->tab_count; i++) {
        const bool current = i == pane->tab_current;
        const float cell = natural ? widths[i] + share : share;
        wchar_t fitted[GUIDE_LABEL * 2];
        fit(frame, labels[i], k_font_small, natural ? widths[i] + 1.0f : cell - 8.0f, fitted, GUIDE_LABEL * 2);
        const float width = text_width(frame, fitted, k_font_small);
        const float middle = cx0 + cell * 0.5f;
        text(frame, fitted, k_font_small, cx0 + 2.0f, label_top, cx0 + cell - 2.0f, label_top + k_line_small + 4.0f,
             current ? k_white : k_ice, _text_justification_center, false);
        cx0 += cell;
        if (current)
            fill_horizontal(frame, middle - width * 0.5f - 4.0f, y1 - 4.0f, middle + width * 0.5f + 4.0f, y1 - 2.0f,
                            k_amber, k_amber);
    }
}

// The card's header: clean title on the left, concise player/status tag on the right.
static void draw_header(const s_frame *frame, const guide_view *view, float x0, float y0, float x1, const char *title,
    bool signin_grid)
{
    const float y1 = y0 + k_header_height;
    fill_vertical(frame, x0, y0, x1, y1, k_header_top, k_header_bottom);
    rule(frame, x0, x1, y1 - 1.0f, k_rule);
    float right = x1 - k_padding;
    if (signin_grid) {
        long signed_in = 0;
        for (long i = 0; i < view->pane_count; i++)
            if (view->panes[i].item_count > 0 && view->panes[i].items[0].checked)
                signed_in++;
        char summary[32] = "0 OF 4 SIGNED IN";
        summary[0] = (char)('0' + signed_in);
        const float sw = 200.0f;
        text_line(frame, summary, k_font_small, right - sw, y0 + (k_header_height - k_line_small) * 0.5f - 1.0f,
                  right, k_line_small + 4.0f, k_ice, _text_justification_right, true);
        right -= sw + 12.0f;
    } else if (view->pane_count == 1) {
        const guide_view_pane *pane = &view->panes[0];
        const bool show_slot = pane->page == GUIDE_PAGE_SIGNIN;
        const char *tag = show_slot ? pane->heading : pane->status;
        if (tag[0] != 0) {
            wchar_t tag_wide[GUIDE_LABEL * 2];
            to_wide(tag, tag_wide, GUIDE_LABEL * 2, show_slot);
            float tag_w = text_width(frame, tag_wide, k_font_body) + 4.0f;
            const float max_w = (x1 - x0) * 0.42f;
            if (tag_w > max_w)
                tag_w = max_w;
            text_line(frame, tag, k_font_body, right - tag_w, y0 + (k_header_height - k_line_body) * 0.5f - 1.0f, right,
                      k_line_body + 4.0f, show_slot ? k_ice : k_hilite, _text_justification_right, show_slot);
            right -= tag_w + 16.0f;
        }
    }
    // conduit-32, or conduit-23 for a title too long for it (cut with "..." only if even that does not fit)
    wchar_t wide[GUIDE_LABEL * 2];
    to_wide(title, wide, GUIDE_LABEL * 2, true);
    const bool large = text_width(frame, wide, k_font_title) <= right - (x0 + k_padding);
    text_line(frame, title, large ? k_font_title : k_font_heading, x0 + k_padding, y0 + (large ? 9.0f : 15.0f), right,
              large ? 44.0f : 32.0f, k_hilite, _text_justification_left, true);
}

// Ordered 4x4 Bayer dithering during sRGB -> linear 8-bit quantization (matches ui_fill_color's 1/0.585 curve
// without crushing dark gradients into visible 8-bit horizontal bands).
static unsigned long ui_fill_color_dithered(unsigned long color, unsigned int x, unsigned int y)
{
    static const unsigned char k_bayer4[4][4] = {
        { 0, 8, 2, 10 },
        { 12, 4, 14, 6 },
        { 3, 11, 1, 9 },
        { 15, 7, 13, 5 },
    };
    static double linear_table[256];
    static bool built = false;
    if (!built) {
        for (long i = 0; i < 256; i++)
            linear_table[i] = 255.0 * pow((double)i / 255.0, 1.0 / 0.585);
        built = true;
    }
    const double dither = ((double)k_bayer4[y & 3u][x & 3u] + 0.5) / 16.0;
    auto quant = [dither](unsigned long c) -> unsigned long {
        if (c == 0)
            return 0;
        const long v = (long)floor(linear_table[c] + dither);
        return (unsigned long)(v < 0 ? 0 : v > 255 ? 255 : v);
    };
    return (color & 0xff000000u) | (quant((color >> 16) & 0xffu) << 16) | (quant((color >> 8) & 0xffu) << 8) |
           quant(color & 0xffu);
}
// Decodes and uploads the embedded clean-room Xbox 360 "?" controller PNG once per D3D device.
static IDirect3DTexture9 *disconnected_controller_texture(IDirect3DDevice9 *device)
{
    static IDirect3DDevice9 *cached_device = NULL;
    static IDirect3DTexture9 *cached_texture = NULL;
    static bool cached_uploaded = false;
    if (device != cached_device) {
        cached_uploaded = false;
        cached_device = device;
    }
    if (cached_uploaded)
        return cached_texture;

    s_port_image_info info = {};
    uint32_t *source = NULL;
    if (!port_image_decode(k_guide_controller_disconnected_png, sizeof(k_guide_controller_disconnected_png), &info,
                           &source))
        return NULL;
    if (info.width > 0 && info.height > 0) {
        if (!cached_texture)
            cached_texture = static_cast<IDirect3DTexture9 *>(D3DDevice_CreateTexture(
                info.width, info.height, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DRTYPE_TEXTURE));
        if (cached_texture) {
            D3DLOCKED_RECT lock = {};
            cached_texture->LockRect(0, &lock, NULL, 0);
            if (lock.pBits != NULL && lock.Pitch >= (int)(info.width * sizeof(uint32_t))) {
                uint32_t *dest = static_cast<uint32_t *>(lock.pBits);
                const unsigned int pitch = (unsigned int)lock.Pitch / sizeof(*dest);
                for (unsigned int y = 0; y < info.height; y++) {
                    const uint32_t *row = source + y * info.width;
                    for (unsigned int x = 0; x < info.width; x++)
                        dest[XGAddress2DTiledOffset(x, y, pitch, sizeof(*dest))] =
                            ui_fill_color_dithered(row[x], x, y);
                }
                cached_uploaded = true;
            }
            cached_texture->UnlockRect(0);
        }
    }
    free(source);
    return cached_uploaded ? cached_texture : NULL;
}

static bool draw_disconnected_controller_icon(const s_frame *frame, float cx, float cy, float authored_w,
    float authored_h, unsigned long color)
{
    if (!frame->white.valid())
        return false;
    IDirect3DTexture9 *texture = disconnected_controller_texture(c_rasterizer::get_device());
    if (!texture)
        return false;

    const float w = (float)floor(authored_w * frame->scale + 0.5f);
    const float h = (float)floor(authored_h * frame->scale + 0.5f);
    if (w <= 0.0f || h <= 0.0f)
        return false;
    const float left = (float)floor(fx(frame, cx) - w * 0.5f + 0.5f), right = left + w;
    const float top = (float)floor(fy(frame, cy) - h * 0.5f + 0.5f), bottom = top + h;
    const float xs[] = { left, right, right, left };
    const float ys[] = { top, top, bottom, bottom };
    const float us[] = { 0.0f, 1.0f, 1.0f, 0.0f }, vs[] = { 0.0f, 0.0f, 1.0f, 1.0f };
    const unsigned long colors[] = { color, color, color, color };
    screen_quad(frame, c_rasterizer_texture_ref(texture), xs, ys, us, vs, colors);
    c_rasterizer::set_sampler_texture(0, frame->white);
    return true;
}

// Clean Xbox 360 / Halo 2-inspired 2x2 4-way Sign-In grid (P1 TL, P2 TR, P3 BL, P4 BR).
static void draw_signin_grid(s_frame *frame, const guide_view *view, float x0, float y0, float x1, float y1)
{
    const bool kbm = port_input_last_source_is_kbm() != 0;
    const float grid_x0 = x0 + k_padding, grid_x1 = x1 - k_padding;
    const float grid_y0 = y0 + 14.0f, grid_y1 = y1 - 14.0f;
    const float cell_w = (grid_x1 - grid_x0 - k_grid_gap) * 0.5f;
    const float cell_h = (grid_y1 - grid_y0 - k_grid_gap) * 0.5f;

    for (long q = 0; q < GUIDE_PANES && q < view->pane_count; q++) {
        const guide_view_pane *vp = &view->panes[q];
        const long col = q & 1;
        const long row = (q >> 1) & 1;
        const float px0 = grid_x0 + col * (cell_w + k_grid_gap);
        const float py0 = grid_y0 + row * (cell_h + k_grid_gap);
        const float px1 = px0 + cell_w;
        const float py1 = py0 + cell_h;
        const bool focused = vp->focused != 0;
        const bool signed_in = vp->item_count > 0 && vp->items[0].checked != 0;
        const bool connected = vp->item_count > 0 && vp->items[0].name != 0;

        // Quadrant surface (disconnected empty slots are visibly quieter)
        const unsigned long top_fill = focused ? k_pane_focused : (connected || signed_in) ? k_pane : 0x1f0a0e0c;
        const unsigned long bot_fill = focused ? 0x66221816 : (connected || signed_in) ? 0x260b0c0e : 0x1808090b;
        fill_vertical(frame, px0, py0, px1, py1, top_fill, bot_fill);
        const unsigned long border = focused ? k_amber : (connected || signed_in) ? k_pane_border : 0x2a666766;
        outline(frame, px0, py0, px1, py1, border);
        if (focused) {
            const float pulse = focus_pulse(frame->now);
            const unsigned long accent = mix(0xff5a2a23, k_amber, pulse);
            fill(frame, px0, py0, px0 + 4.0f, py1, accent);
        }

        if (!signed_in && !connected) {
            // Disconnected slot: centered Xbox 360 "?" controller silhouette + prompt.
            text_line(frame, vp->heading, k_font_small, px0 + 16.0f, py0 + 10.0f, px1 - 16.0f, k_line_small + 2.0f,
                      focused ? k_hilite : 0x66464c47, _text_justification_left, false);
            const float cx = (px0 + px1) * 0.5f;
            const unsigned long icon_tint = focused ? 0xffffffffu : 0xccffffffu;
            draw_disconnected_controller_icon(frame, cx, py0 + 60.0f, 103.0f, 74.0f, icon_tint);
            text_line(frame, "CONNECT CONTROLLER", k_font_body, px0 + 16.0f, py0 + 102.0f, px1 - 16.0f,
                      k_line_body + 2.0f, focused ? k_white : k_ice, _text_justification_center, false);
            if (focused) {
                const float action_y = py1 - 22.0f;
                const char *action = (vp->item_count > 0 && vp->items[0].text[0] != 0) ? vp->items[0].text : "Sign In";
                draw_prompt(frame, kbm, _ui_character_a_button, action, px0 + 16.0f, action_y, k_white);
                if (vp->hint[0] != 0)
                    text_line(frame, vp->hint, k_font_small, px0 + 16.0f, action_y - k_line_small - 14.0f,
                              px1 - 16.0f, k_line_small + 4.0f, k_amber, _text_justification_left, false);
            }
            add_hit(frame, px0, py0, px1, py1, GUIDE_TARGET_ITEM, q, 0);
            continue;
        }

        // Profile name / controller status + subtitle
        const float tx0 = px0 + 22.0f;
        const float ty0 = py0 + 22.0f;
        const float tx1 = px1 - 18.0f;
        const unsigned long name_color = focused ? k_white
                                                 : signed_in ? k_hilite
                                                             : connected ? k_hilite : k_dim;
        text_line(frame, vp->status, k_font_heading, tx0, ty0, tx1, 30.0f, name_color,
                  _text_justification_left, false);

        // Subtitle: "Player N  -  Xbox Live / Local Profile / Ready to Sign In / Controller Disconnected"
        char sub[GUIDE_LABEL * 2];
        sub[0] = 0;
        long sn = 0;
        const char *p = vp->heading;
        while (*p && sn < (long)sizeof(sub) - 1)
            sub[sn++] = *p++;
        if (vp->body[0] != 0 && strcmp(vp->body, vp->status) != 0) {
            const char *sep = "  -  ";
            while (*sep && sn < (long)sizeof(sub) - 1)
                sub[sn++] = *sep++;
            const char *b = vp->body;
            while (*b && sn < (long)sizeof(sub) - 1)
                sub[sn++] = *b++;
        }
        sub[sn] = 0;
        const unsigned long sub_color = (signed_in && !connected) ? k_amber
                                                                  : (signed_in || connected) ? (focused ? k_hilite : k_ice)
                                                                                             : 0x66464c47;
        text_line(frame, sub, k_font_small, tx0, ty0 + 32.0f, tx1, k_line_small + 4.0f, sub_color,
                  _text_justification_left, false);

        // Notice (if any) sits above the bottom action prompt across the full card width so it never overlaps MANAGE
        const float action_y = py1 - 26.0f;
        if (focused && vp->hint[0] != 0)
            text_line(frame, vp->hint, k_font_small, tx0, action_y - k_line_small - 14.0f, tx1,
                      k_line_small + 4.0f, k_amber, _text_justification_left, false);

        // Action prompt at bottom of the focused card only (avoids repeating button prompts across all 4 cards)
        if (focused) {
            const char *action = (vp->item_count > 0 && vp->items[0].text[0] != 0) ? vp->items[0].text
                                                                                   : (signed_in ? "Manage" : "Sign In");
            const float aw = draw_prompt(frame, kbm, _ui_character_a_button, action, tx0, action_y, k_white);
            if (signed_in)
                draw_prompt(frame, kbm, _ui_character_y_button, "Sign Out", tx0 + aw + 20.0f, action_y, k_hilite);
        }

        // Whole quadrant is hoverable and clickable
        add_hit(frame, px0, py0, px1, py1, GUIDE_TARGET_ITEM, q, 0);
    }
}

// The rows a one-pane card needs: its text, field, OSK, list and hint, for its height.
static float single_content_height(const s_frame *frame, const guide_view_pane *pane, float inner_width, bool tabs)
{
    float height = 22.0f; // the body's margins: 12 over it, 10 under (draw_guide)
    if (shows_road_to_recon(pane)) // the panel, the count under it, the hint
        return height + k_recon_panel_height + 4.0f + k_line_small + 10.0f + (tabs ? k_hint_lines : 2) * k_line_small + 10.0f;
    if (pane->body[0] != 0) {
        static wchar_t wide[GUIDE_TEXT];
        to_wide(pane->body, wide, GUIDE_TEXT, false);
        float width, text_height;
        measure(frame, wide, k_font_body, inner_width, &width, &text_height);
        long lines = (long)((text_height + k_line_body * 0.5f) / k_line_body);
        height += (lines < 1 ? 1 : lines > 5 ? 5 : lines) * k_line_body + 10.0f;
    }
    if (pane->has_field)
        height += field_height(pane) + 12.0f;
    const float osk_h = osk_grid_height(0);
    if (osk_h > 0.0f)
        height += osk_h + 10.0f;
    const bool every_row = shows_every_row(pane);
    const long rows = every_row || pane->item_count < k_single_rows ? pane->item_count : k_single_rows;
    height += rows * k_row_height + 12.0f; // the list's margins: 4 over it, 8 under (draw_pane_body)
    const bool reserve_hint = tabs || every_row || pane->item_count > 0 || pane->hint[0] != 0;
    if (reserve_hint)
        height += (every_row ? every_row_hint_lines(pane) : tabs ? k_hint_lines : 2) * k_line_small + 10.0f;
    return height;
}

struct s_guide_render_state
{
    guide_view view;              // the view drawn (guide_ingame_frame keeps it up to date)
    unsigned int session;         // the view's 32-bit opening counter; 0 none drawn yet
    unsigned long opened_at;      // GetTickCount when that opening was first drawn
    unsigned long closed_at;      // GetTickCount when it closed (fading out); 0 while it shows
    long first[GUIDE_PANES];      // each pane's first row shown
    s_list_focus focus[GUIDE_PANES]; // ... and its selection's pulse and fade
    guide_ingame_layout layout;   // where the parts were drawn (guide_ingame_set_layout)
};

static s_guide_render_state g_guide_render;

// Draws the guide; `card` gets its card's top and bottom (authored pixels).
static void draw_guide(s_frame *frame, const guide_view *view, bool interactive, float card[2])
{
    const bool multi = view->pane_count > 1;
    const bool signin_grid = view->pane_count == GUIDE_PANES && view->panes[0].page == GUIDE_PAGE_SIGNIN_GRID;
    for (long i = 0; i < view->pane_count; i++)
        focus_follow(&g_guide_render.focus[i], &view->panes[i], view->session, view->page_serial, frame->now);
    const bool tabs = !multi && view->panes[0].tab_count > 1;
    // the card
    float x0, x1, y0, y1;
    if (signin_grid) {
        x0 = (k_authored_width - k_grid_width) * 0.5f;
        x1 = x0 + k_grid_width;
        y0 = (k_authored_height - k_grid_height) * 0.5f;
        y1 = y0 + k_grid_height;
    } else if (multi) {
        x0 = k_card_margin;
        x1 = k_authored_width - k_card_margin;
        y0 = 56.0f;
        y1 = k_authored_height - 56.0f;
    } else {
        const float card_width = shows_road_to_recon(&view->panes[0]) ? k_recon_card_width : k_card_width;
        x0 = (k_authored_width - card_width) * 0.5f;
        x1 = x0 + card_width;
        const float content = single_content_height(frame, &view->panes[0], card_width - 2.0f * k_padding, tabs);
        float height = k_header_height + (tabs ? k_tabs_height : 0.0f) + content + k_footer_height;
        const float most = shows_every_row(&view->panes[0]) ? k_fit_card_height : 560.0f;
        height = height < 240.0f ? 240.0f : height > most ? most : height;
        y0 = (float)(long)((k_authored_height - height) * 0.5f);
        y1 = y0 + height;
    }
    // the title: one pane's page; several: theirs when they show the same page
    const char *title = view->panes[0].title;
    for (long i = 1; i < view->pane_count; i++)
        if (strcmp(view->panes[i].title, title) != 0)
            title = view->caption;
    // the game blurred and dimmed behind the Guide card
    {
        s_gui_bitmap_widget_render_data blur_data;
        memset(&blur_data, 0, sizeof(blur_data));
        blur_data.flags = 4; // c_screen_postprocess::blur_display under bounds
        blur_data.corners[0].x = 0.0f;
        blur_data.corners[0].y = 0.0f;
        blur_data.corners[1].x = 0.0f;
        blur_data.corners[1].y = frame->height;
        blur_data.corners[2].x = frame->width;
        blur_data.corners[2].y = 0.0f;
        blur_data.corners[3].x = frame->width;
        blur_data.corners[3].y = frame->height;
        blur_data.bitmap_definition_index = NONE;
        const unsigned long blur_a = (unsigned long)(frame->alpha * 255.0f + 0.5f);
        blur_data.tint = ((blur_a > 255u ? 255u : blur_a) << 24) | 0x00ffffffu;
        blur_data.blend_method = c_rasterizer::_alpha_blend_alpha_blend;
        blur_data.shader_definition_index = NONE;
        rectangle2d window;
        window.x0 = 0;
        window.y0 = 0;
        window.x1 = (short)frame->width;
        window.y1 = (short)frame->height;
        c_gui_bitmap_widget_render(&blur_data, &window);
    }
    fill_vertical(frame, -frame->x / frame->scale, -frame->y / frame->scale, (frame->width - frame->x) / frame->scale,
                  (frame->height - frame->y) / frame->scale, k_backdrop_top, k_backdrop_bottom);
    fill_vertical(frame, x0, y0, x1, y1, k_card_top, k_card_bottom);
    outline(frame, x0, y0, x1, y1, k_card_border);
    draw_card_brackets(frame, x0, y0, x1, y1);
    draw_header(frame, view, x0, y0, x1, title, signin_grid);
    if (tabs)
        draw_tabs(frame, &view->panes[0], x0, y0 + k_header_height, x1);
    const float body_top = y0 + k_header_height + (tabs ? k_tabs_height : 0.0f) + 12.0f;
    const float body_bottom = y1 - k_footer_height - 10.0f;
    if (signin_grid) {
        draw_signin_grid(frame, view, x0, y0 + k_header_height, x1, y1 - k_footer_height);
    } else if (multi) {
        const float width = (x1 - x0 - 2.0f * k_pane_padding - (view->pane_count - 1) * k_pane_gap) / view->pane_count;
        for (long i = 0; i < view->pane_count; i++) {
            const guide_view_pane *pane = &view->panes[i];
            const float px0 = x0 + k_pane_padding + i * (width + k_pane_gap), px1 = px0 + width;
            fill_vertical(frame, px0, body_top, px1, body_bottom, pane->focused ? k_pane_focused : k_pane, k_pane);
            outline(frame, px0, body_top, px1, body_bottom, pane->focused ? k_card_border : k_pane_border);
            add_hit(frame, px0, body_top, px1, body_bottom, GUIDE_TARGET_PANE, i, -1);
            // the controller and its player
            const float inner0 = px0 + k_pane_padding, inner1 = px1 - k_pane_padding;
            text_line(frame, pane->heading, k_font_small, inner0, body_top + 8.0f, inner1, k_line_small + 4.0f,
                      pane->focused ? k_hilite : k_ice, _text_justification_left, true);
            text_line(frame, pane->status, k_font_body, inner0, body_top + 28.0f, inner1, k_line_body + 4.0f, k_hilite,
                      _text_justification_left, false);
            rule(frame, inner0, inner1, body_top + 58.0f, k_rule);
            draw_pane_body(frame, pane, i, inner0, body_top + 66.0f, inner1, body_bottom - 8.0f,
                           strcmp(pane->title, title) != 0, true, &g_guide_render.first[i], &g_guide_render.focus[i]);
        }
    } else {
        draw_pane_body(frame, &view->panes[0], 0, x0 + k_padding, body_top, x1 - k_padding, body_bottom, false, false,
                       &g_guide_render.first[0], &g_guide_render.focus[0]);
    }
    const bool closes = view->panes[0].depth == 0;
    const bool has_select = signin_grid || multi || view->panes[0].item_count > 0;
    bool achievements = false; // the focused pane shows the Achievements page
    for (long i = 0; i < view->pane_count && !signin_grid; i++)
        if ((view->pane_count == 1 || view->panes[i].focused) &&
            strcmp(view->panes[i].title, "Achievements") == 0)
            achievements = true;
    draw_footer(frame, x0, y1 - k_footer_height, x1, y1, closes, has_select, achievements);
    card[0] = y0;
    card[1] = y1;
    if (!interactive)
        frame->layout->hit_count = 0; // fading out: nothing to click
}

// ---- toasts (guide_ingame.h): the console's notification pop-ups ----

// The banner: the guide's card in small, at the bottom of the frame above the title-safe edge, over the HUD's free
// middle, and over the guide when it shows.
const float k_toast_width = 488.0f;
const float k_toast_height = 72.0f;      // title and text
const float k_toast_hint_height = 18.0f; // and a hint line
const float k_toast_bottom = 584.0f;     // 640 less the bottom title-safe margin
const float k_toast_emblem = 56.0f;      // the emblem's column
const unsigned long k_toast_gold = 0xfff0b65a;      // the accent bar's middle, the gamerscore
const unsigned long k_toast_gold_edge = 0x60e38b4f; // the accent bar's ends
const unsigned long k_toast_invite = 0xff7fa6d8;    // a game invite's emblem: ice, brighter

const int k_spa_icon_size = 64;
const int k_icon_scale = 4;
const int k_toast_icon_size = k_spa_icon_size * k_icon_scale;
const int k_lanczos_taps = 6;

struct s_lanczos_sample
{
    int first;
    float weight[k_lanczos_taps];
};

static float sinc(float x)
{
    const float radians = 3.14159265358979323846f * x;
    return radians == 0.0f ? 1.0f : (float)sin(radians) / radians;
}

static float clamp(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

static void build_icon_filter(s_lanczos_sample (&filter)[k_icon_scale])
{
    // At 4x, the sample offsets repeat every four destination pixels.
    for (int phase = 0; phase < k_icon_scale; phase++) {
        const float source = (phase + 0.5f) / k_icon_scale - 0.5f;
        s_lanczos_sample &sample = filter[phase];
        sample.first = (int)floor(source) - 2;
        float total = 0.0f;
        for (int tap = 0; tap < k_lanczos_taps; tap++) {
            const float distance = source - (sample.first + tap);
            sample.weight[tap] = sinc(distance) * sinc(distance / 3.0f);
            total += sample.weight[tap];
        }
        for (int tap = 0; tap < k_lanczos_taps; tap++)
            sample.weight[tap] /= total;
    }
}

struct s_icon_rgba
{
    float channel[4]; // B, G, R, A
};

static unsigned int icon_byte(float value)
{
    return (unsigned int)(clamp(value, 0.0f, 255.0f) + 0.5f);
}

static int icon_source_index(int index)
{
    return index < 0 ? 0 : index >= k_spa_icon_size ? k_spa_icon_size - 1 : index;
}

static void resample_icon(const uint32_t *source, s_icon_rgba *horizontal, uint32_t *output)
{
    s_lanczos_sample filter[k_icon_scale];
    build_icon_filter(filter);
    // Filter premultiplied RGB so hidden colors in transparent texels do not bleed onto the visible icon.
    for (int y = 0; y < k_spa_icon_size; y++) {
        for (int x = 0; x < k_toast_icon_size; x++) {
            const s_lanczos_sample &sample = filter[x % k_icon_scale];
            const int first = x / k_icon_scale + sample.first;
            s_icon_rgba pixel = {};
            for (int tap = 0; tap < k_lanczos_taps; tap++) {
                const uint32_t argb = source[y * k_spa_icon_size + icon_source_index(first + tap)];
                const float alpha = (float)(argb >> 24);
                const float weight = sample.weight[tap] * alpha / 255.0f;
                for (int c = 0; c < 3; c++)
                    pixel.channel[c] += ((argb >> (8 * c)) & 255) * weight;
                pixel.channel[3] += alpha * sample.weight[tap];
            }
            horizontal[y * k_toast_icon_size + x] = pixel;
        }
    }
    for (int y = 0; y < k_toast_icon_size; y++) {
        const s_lanczos_sample &sample = filter[y % k_icon_scale];
        const int first = y / k_icon_scale + sample.first;
        const s_icon_rgba *rows[k_lanczos_taps];
        for (int tap = 0; tap < k_lanczos_taps; tap++)
            rows[tap] = horizontal + icon_source_index(first + tap) * k_toast_icon_size;
        for (int x = 0; x < k_toast_icon_size; x++) {
            s_icon_rgba pixel = {};
            for (int tap = 0; tap < k_lanczos_taps; tap++) {
                for (int c = 0; c < 4; c++)
                    pixel.channel[c] += rows[tap][x].channel[c] * sample.weight[tap];
            }
            const float alpha = pixel.channel[3];
            const unsigned int a = icon_byte(alpha);
            uint32_t argb = a << 24;
            if (a != 0)
                for (int c = 0; c < 3; c++)
                    argb |= icon_byte(pixel.channel[c] * 255.0f / alpha) << (8 * c);
            output[y * k_toast_icon_size + x] = argb;
        }
    }
}

static uint32_t sharpen_icon_pixel(uint32_t center, const uint32_t (&neighbors)[4])
{
    // Unsharp mask with a 4-neighbor blur. Weight it by coverage and keep the correction within the local
    // range so it strengthens detail without ringing past edges or introducing fringes around transparency.
    const float alpha = (float)(center >> 24);
    float weights[4];
    for (int i = 0; i < 4; i++)
        weights[i] = (float)(neighbors[i] >> 24) / 255.0f;
    uint32_t result = center & 0xff000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const float value = (float)((center >> shift) & 255);
        float low = value, high = value, difference = 0.0f;
        for (int i = 0; i < 4; i++) {
            const float delta = ((float)((neighbors[i] >> shift) & 255) - value) * weights[i];
            const float neighbor = value + delta;
            difference -= delta;
            low = neighbor < low ? neighbor : low;
            high = neighbor > high ? neighbor : high;
        }
        const float amount = clamp(difference * (0.35f / 8.0f) * alpha / 255.0f, -4.0f, 4.0f);
        result |= icon_byte(clamp(value + amount, low, high)) << shift;
    }
    return result;
}

static bool upload_toast_icon(IDirect3DTexture9 *texture, const uint32_t *image)
{
    D3DLOCKED_RECT lock = {};
    texture->LockRect(0, &lock, NULL, 0);
    const bool writable = lock.pBits != NULL && lock.Pitch >= k_toast_icon_size * (int)sizeof(uint32_t);
    if (writable) {
        uint32_t *dest = static_cast<uint32_t *>(lock.pBits);
        const unsigned int pitch = lock.Pitch / sizeof(*dest);
        // A8R8G8B8 is tiled on Xbox. The write lock marks the texels as host-endian for the backend.
        for (int y = 0; y < k_toast_icon_size; y++) {
            const uint32_t *row = image + y * k_toast_icon_size;
            const uint32_t *above = y > 0 ? row - k_toast_icon_size : row;
            const uint32_t *below = y + 1 < k_toast_icon_size ? row + k_toast_icon_size : row;
            for (int x = 0; x < k_toast_icon_size; x++) {
                const uint32_t neighbors[] = {
                    row[x > 0 ? x - 1 : x], row[x + 1 < k_toast_icon_size ? x + 1 : x], above[x], below[x],
                };
                const uint32_t texel = sharpen_icon_pixel(row[x], neighbors);
                dest[XGAddress2DTiledOffset(x, y, pitch, sizeof(*dest))] = ui_fill_color(texel);
            }
        }
    }
    texture->UnlockRect(0);
    return writable;
}

static IDirect3DTexture9 *toast_icon(IDirect3DDevice9 *device, unsigned int image_id)
{
    struct s_cached_icon
    {
        unsigned int image_id;
        unsigned long long last_used;
        IDirect3DTexture9 *storage;
        bool uploaded;
    };
    static s_cached_icon cache[96];
    static IDirect3DDevice9 *cache_device;
    static unsigned long long serial;
    if (device != cache_device) {
        // The port's texture headers and physical memory are device-independent. Reuse the bounded storage,
        // but upload again on the new device so its backend sees the write. The port's D3D Reset is a no-op.
        for (s_cached_icon &entry : cache) {
            entry.image_id = 0;
            entry.last_used = 0;
        }
        cache_device = device;
    }

    s_cached_icon *slot = &cache[0];
    for (s_cached_icon &entry : cache) {
        if (entry.image_id == image_id) {
            entry.last_used = ++serial;
            return entry.uploaded ? entry.storage : NULL;
        }
        if (entry.last_used < slot->last_used)
            slot = &entry;
    }
    slot->image_id = image_id;
    slot->last_used = ++serial;
    slot->uploaded = false;

    const void *data;
    unsigned int size;
    s_port_image_info info;
    uint32_t *source;
    // Road to Recon's locked achievements: the picture in grey (GUIDE_RECON_IMAGE_GREY)
    const bool grey = GUIDE_RECON_IMAGE_IS(image_id) && (image_id & GUIDE_RECON_IMAGE_GREY) != 0;
    if (!port_spa_image_get(grey ? image_id & ~GUIDE_RECON_IMAGE_GREY : image_id, &data, &size) ||
        !port_image_decode(data, size, &info, &source))
        return NULL;
    if (info.width == k_spa_icon_size && info.height == k_spa_icon_size) {
        const size_t horizontal_count = k_spa_icon_size * k_toast_icon_size;
        s_icon_rgba *horizontal = (s_icon_rgba *)malloc(horizontal_count * sizeof(s_icon_rgba));
        uint32_t *scaled = (uint32_t *)malloc(k_toast_icon_size * k_toast_icon_size * sizeof(uint32_t));
        if (horizontal && scaled) {
            resample_icon(source, horizontal, scaled);
            if (grey)
                for (int i = 0; i < k_toast_icon_size * k_toast_icon_size; i++) {
                    const uint32_t argb = scaled[i];
                    const unsigned int luma = (unsigned int)(((argb >> 16) & 255) * 0.30f + ((argb >> 8) & 255) * 0.59f +
                                                             (argb & 255) * 0.11f) * 3u / 4u;
                    scaled[i] = (argb & 0xff000000u) | luma << 16 | luma << 8 | luma;
                }
            if (!slot->storage)
                slot->storage = static_cast<IDirect3DTexture9 *>(D3DDevice_CreateTexture(k_toast_icon_size,
                    k_toast_icon_size, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DRTYPE_TEXTURE));
            if (slot->storage)
                slot->uploaded = upload_toast_icon(slot->storage, scaled);
        }
        free(scaled);
        free(horizontal);
    }
    free(source);
    return slot->uploaded ? slot->storage : NULL;
}

static bool draw_spa_icon(const s_frame *frame, unsigned int image_id, float x, float y, float authored_size,
    unsigned long color)
{
    if (image_id == 0 || !frame->white.valid())
        return false;
    IDirect3DTexture9 *texture = toast_icon(c_rasterizer::get_device(), image_id);
    if (!texture)
        return false;

    // The screen quad's -0.5 offset cancels the viewport's +0.5 pixel-center offset. Snap to frame pixels.
    const float size = (float)floor(authored_size * frame->scale + 0.5f);
    if (size <= 0.0f)
        return false;
    const float left = (float)floor(fx(frame, x) - size * 0.5f + 0.5f), right = left + size;
    const float top = (float)floor(fy(frame, y) - size * 0.5f + 0.5f), bottom = top + size;

    const float xs[] = { left, right, right, left };
    const float ys[] = { top, top, bottom, bottom };
    const float us[] = { 0.0f, 1.0f, 1.0f, 0.0f }, vs[] = { 0.0f, 0.0f, 1.0f, 1.0f };
    const unsigned long colors[] = { color, color, color, color };
    // Restore the white texture binding through the rasterizer so its sampler cache and the device agree
    // before later UI draws.
    screen_quad(frame, c_rasterizer_texture_ref(texture), xs, ys, us, vs, colors);
    c_rasterizer::set_sampler_texture(0, frame->white);
    return true;
}

static bool draw_toast_icon(const s_frame *frame, unsigned int image_id, float x, float y)
{
    return draw_spa_icon(frame, image_id, x, y, 48.0f, 0xffffffff);
}

static float ease_out(float t) { return 1.0f - (1.0f - t) * (1.0f - t); }

// A diamond (a square on its corner) centred at (x, y), `radius` from centre to corner.
static void diamond(const s_frame *frame, float x, float y, float radius, unsigned long color)
{
    const float xs[4] = { fx(frame, x), fx(frame, x + radius), fx(frame, x), fx(frame, x - radius) };
    const float ys[4] = { fy(frame, y - radius), fy(frame, y), fy(frame, y + radius), fy(frame, y) };
    const float uvs[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    const unsigned long colors[4] = { color, color, color, color };
    white_quad(frame, xs, ys, uvs, uvs, colors);
}

// The toast as it shows `elapsed` milliseconds after it began: the banner opens from its centre (its frosted glass with
// it, which is drawn opaque and so cannot fade), then the contents fade in; it holds; the contents fade and it closes.
static void draw_toast(s_frame *frame, const guide_toast *toast, const float *card)
{
    const float in = (float)GUIDE_TOAST_FADE_IN_MILLISECONDS, out = (float)GUIDE_TOAST_FADE_OUT_MILLISECONDS;
    const float elapsed = (float)toast->elapsed, total = (float)GUIDE_TOAST_MILLISECONDS;
    float open = 1.0f;
    if (elapsed < in)
        open = ease_out(elapsed / in);
    else if (elapsed > total - out)
        open = ease_out((total - elapsed) / out);
    open = open < 0.0f ? 0.0f : open > 1.0f ? 1.0f : open;
    if (open <= 0.02f)
        return;
    const bool hint = toast->hint[0] != 0;
    const float height = k_toast_height + (hint ? k_toast_hint_height : 0.0f);
    const float middle = k_authored_width * 0.5f, half = k_toast_width * 0.5f * open;
    // over the guide's card only when there is no room under or over it (its hints stay in view)
    float y1 = k_toast_bottom;
    if (card != NULL && card[1] + 8.0f + height <= k_authored_height - 4.0f)
        y1 = card[1] + 8.0f + height;
    else if (card != NULL && card[0] - 8.0f - height >= 4.0f)
        y1 = card[0] - 8.0f;
    const float x0 = middle - half, x1 = middle + half, y0 = y1 - height;
    // the card's colours open with it; the contents follow once it is mostly open
    frame->alpha = 1.0f;
    fill_vertical(frame, x0, y0, x1, y1, k_card_top, k_card_bottom);
    outline(frame, x0, y0, x1, y1, k_card_border);
    fill_horizontal(frame, x0, y0, middle, y0 + 3.0f, k_toast_gold_edge, k_toast_gold);
    fill_horizontal(frame, middle, y0, x1, y0 + 3.0f, k_toast_gold, k_toast_gold_edge);
    const float contents = (open - 0.65f) / 0.35f;
    if (contents <= 0.0f)
        return;
    frame->alpha = contents > 1.0f ? 1.0f : contents;
    // The emblem: the disc's achievement icon when available, or the control that opens an invite.
    const float left = middle - k_toast_width * 0.5f;
    const float emblem_x = left + 14.0f + k_toast_emblem * 0.5f, emblem_y = y0 + 3.0f + (height - 3.0f) * 0.5f;
    if (toast->kind != GUIDE_TOAST_INVITE) {
        if (!draw_toast_icon(frame, toast->image_id, emblem_x, emblem_y)) {
            diamond(frame, emblem_x, emblem_y, 22.0f, k_amber);
            diamond(frame, emblem_x, emblem_y, 16.0f, k_card_bottom | 0xff000000);
            diamond(frame, emblem_x, emblem_y, 9.0f, k_toast_gold);
        }
    } else {
        diamond(frame, emblem_x, emblem_y, 22.0f, k_toast_invite);
        diamond(frame, emblem_x, emblem_y, 19.0f, k_card_bottom | 0xff000000);
        wchar_t key[16];
        const char *label = port_input_last_source_is_kbm() ? port_input_kbm_control_label(PORT_XINPUT_GUIDE) : NULL;
        to_wide(label ? label : "Guide", key, 16, true);
        text(frame, key, k_font_small, emblem_x - 28.0f, emblem_y - k_line_small * 0.5f,
             emblem_x + 28.0f, emblem_y + k_line_small, k_white, _text_justification_center, false);
    }
    const float separator = left + 14.0f + k_toast_emblem + 4.0f; // a hairline between the emblem and the text
    fill_vertical(frame, separator, y0 + 12.0f, separator + 1.0f / frame->scale, y1 - 10.0f, k_rule,
                  k_rule & 0x00ffffff);
    // the title over the text (and the gamerscore at its right), the hint under it
    const float tx0 = left + 14.0f + k_toast_emblem + 14.0f, tx1 = left + k_toast_width - 18.0f;
    float detail_width = 0.0f;
    if (toast->detail[0] != 0) {
        wchar_t detail[GUIDE_LABEL * 2];
        to_wide(toast->detail, detail, GUIDE_LABEL * 2, false);
        detail_width = text_width(frame, detail, k_font_body) + 14.0f;
        text(frame, detail, k_font_body, tx1 - detail_width, y0 + 33.0f, tx1, y0 + 33.0f + k_line_body + 4.0f,
             k_toast_gold, _text_justification_right, false);
    }
    text_line(frame, toast->title, k_font_small, tx0, y0 + 12.0f, tx1, k_line_small + 4.0f,
              toast->kind == GUIDE_TOAST_ACHIEVEMENT ? k_toast_gold : k_toast_invite, _text_justification_left, true);
    text_line(frame, toast->text, k_font_body, tx0, y0 + 33.0f, tx1 - detail_width, k_line_body + 4.0f, k_white,
              _text_justification_left, false);
    if (hint)
        text_line(frame, toast->hint, k_font_small, tx0, y0 + 60.0f, tx1, k_line_small + 4.0f, k_dim,
                  _text_justification_left, false);
}

// Tag-resource render access on the presenting thread: get_default_texture_rasterizer_texture_ref and the UI's shaders
// resolve bitmap/geometry handles through g_geometry_globals.manager->m_resource_cache.m_render_access for the current
// thread (tag_resource_available). During boot splashes, map loading and crash frames (main_render_loading_frame,
// main_render_blank_frame, main_crash_render_message), end_frame runs on the main thread without
// tag_resources_lock_render_access (or before a map's resource gestalt is loaded), leaving the thread's access cache
// NULL; attempting to draw the in-game guide there crashes in tag_resource_available at NULL + 0x14.
static bool tag_resources_render_ready()
{
    const c_cache_file_tag_resource_runtime_manager *manager = g_geometry_globals.manager;
    if (manager == NULL || manager->m_cache_file_resource_gestalt_index == NONE)
        return false;
    const long thread = get_current_thread_index();
    const c_tag_resource_thread_access &access = manager->m_resource_cache.m_render_access;
    if (thread < 0 || thread >= access.m_access_cache_count || access.m_per_thread_access_cache == NULL)
        return false;
    const c_tag_resource_cache_file_access_cache *cache = access.m_per_thread_access_cache[thread];
    return cache != NULL && cache->m_resource_handles.begin() != NULL && cache->m_resource_values.begin() != NULL;
}

} // namespace

bool port_menu_hd_text_enabled()
{
    return port_config_hd_text() != 0;
}

bool port_ui_hd_text_enabled()
{
    if (g_guide_text_scope)
        return guide_text_mode() == k_guide_text_hd;
    return port_menu_hd_text_enabled();
}

bool port_ui_hd_text_prepare_atlas()
{
    return port_hd_font_available() && prepare_hd_atlas(g_hd_atlas);
}

void port_ui_hd_text_reserve_atlases()
{
    // At shell start, reserve storage for glyphs added during drawing.
    create_hd_atlas_texture(g_hd_atlas, "HD");
    create_hd_atlas_texture(g_sdf_atlas, "SDF");
}

float port_ui_retail_glyph_center_x(const unsigned short *pixels, int width, int height)
{
    s_glyph_ink_sum ink = {};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            ink.add(pixels[y * width + x] >> 12, x);
    return ink.center_x();
}

// At native ppem the public glyph is grid fitted. At other resolutions the
// private alias keeps the physical strike's optical size, even if two strikes
// end up at the same atlas height. The alias is part of the atlas cache key.
static unsigned int agency_optical_codepoint(int strike_size, unsigned int codepoint)
{
    unsigned int block;
    switch (strike_size) {
    case 17: block = 0; break;
    case 20: block = 1; break;
    case 28: block = 2; break;
    case 44: block = 3; break;
    default: return codepoint;
    }
    unsigned int slot = codepoint;
    if (codepoint >= 256) {
        // Order matches EXTENDED in the geometric font generator.
        static const wchar_t extras[] =
            L"ıŁłŒœŠšŸŽžƒˆˇˉ˘˙˚˛˜˝ΔΩμπ‐–—‘’‚“”„†‡•…‰‹›⁄€™Ω∂∆∏∑−∕∙√∞∫≈≠≤≥⋲◊☐☑ﬁﬂ";
        unsigned int i = 0;
        while (extras[i] && extras[i] != codepoint)
            ++i;
        if (!extras[i])
            return codepoint;
        slot = 256 + i;
    }
    return 0xe000 + block * 0x200 + slot;
}

D3DTexture *port_ui_hd_text_atlas_texture()
{
    return g_hd_atlas.texture;
}

D3DTexture *port_ui_hd_text_glyph(e_port_hd_font_family family, int strike_size, unsigned int pixel_height, unsigned int codepoint,
    s_port_ui_hd_glyph *out_glyph, real_rectangle2d *uv)
{
    if (!g_hd_atlas.texture || !pixel_height || pixel_height > k_hd_max_pixel_height || codepoint > 0xffffu)
        return NULL;
    if (family == PORT_HD_FONT_AGENCY && pixel_height != (unsigned int)strike_size)
        codepoint = agency_optical_codepoint(strike_size, codepoint);
    const s_hd_atlas_glyph *entry = hd_atlas_glyph(g_hd_atlas, false, family, pixel_height, codepoint);
    if (!entry || !entry->glyph.width || !entry->glyph.height)
        return NULL;

    out_glyph->width = entry->glyph.width;
    out_glyph->height = entry->glyph.height;
    out_glyph->bearing_y = entry->glyph.bearing_y;
    out_glyph->ink_center_x = entry->ink_center_x;
    uv->x0 = (float)entry->x / k_hd_atlas_width;
    uv->x1 = (float)(entry->x + entry->glyph.width) / k_hd_atlas_width;
    uv->y0 = (float)entry->y / k_hd_atlas_height;
    uv->y1 = (float)(entry->y + entry->glyph.height) / k_hd_atlas_height;
    return g_hd_atlas.texture;
}

// An icon atlas HD Text draws (an embedded PNG of square cells), uploaded once per D3D device like the Guide's
// own images.
struct s_icon_atlas
{
    const unsigned char *png;
    unsigned int png_size, width, height, cell, columns;
    IDirect3DDevice9 *device;
    IDirect3DTexture9 *texture;
    bool uploaded, failed;
    bool mask; // for the HUD, whose text shader keeps a glyph's alpha alone: white, its dark parts (a bumper's
               // letters, the outlines) cut out, as the game's own button glyphs are
    int channel; // 1..3: white, alpha the PNG's red, green or blue (controller_glyph_hud_layers.h's layers)
};

// mask: a pixel as the HUD draws an icon: white, its alpha its coverage times its brightness
static uint32_t icon_mask_pixel(uint32_t argb)
{
    const unsigned a = argb >> 24, r = (argb >> 16) & 0xff, g = (argb >> 8) & 0xff, b = argb & 0xff;
    const unsigned luma = (r * 299 + g * 587 + b * 114) / 1000; // 0..255
    int k = ((int)luma - 38) * 255 / 179;                         // 0.15 .. 0.85 to 0 .. 1
    if (k < 0) k = 0;
    if (k > 255) k = 255;
    return ((a * (unsigned)k / 255) << 24) | 0x00ffffffu;
}

static D3DTexture *icon_atlas_cell(s_icon_atlas *atlas, unsigned int index, real_rectangle2d *uv)
{
    IDirect3DDevice9 *device = c_rasterizer::get_device();
    if (!device)
        return NULL;
    if (device != atlas->device) {
        atlas->uploaded = false;
        atlas->failed = false;
        atlas->device = device;
    }
    if (!atlas->uploaded && !atlas->failed) {
        atlas->failed = true;
        s_port_image_info info = {};
        uint32_t *source = NULL;
        if (port_image_decode(atlas->png, atlas->png_size, &info, &source)) {
            if (info.width == atlas->width && info.height == atlas->height) {
                if (!atlas->texture)
                    atlas->texture = static_cast<IDirect3DTexture9 *>(D3DDevice_CreateTexture(
                        atlas->width, atlas->height, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, D3DRTYPE_TEXTURE));
                if (atlas->texture) {
                    D3DLOCKED_RECT lock = {};
                    atlas->texture->LockRect(0, &lock, NULL, 0);
                    if (lock.pBits != NULL && lock.Pitch >= (int)(atlas->width * sizeof(uint32_t))) {
                        uint32_t *dest = static_cast<uint32_t *>(lock.pBits);
                        const unsigned int pitch = (unsigned int)lock.Pitch / sizeof(*dest);
                        for (unsigned int y = 0; y < atlas->height; y++)
                            for (unsigned int x = 0; x < atlas->width; x++)
                                dest[XGAddress2DTiledOffset(x, y, pitch, sizeof(*dest))] = atlas->channel
                                    ? ((((source[y * atlas->width + x] >> (8 * (3 - atlas->channel))) & 0xffu) << 24) |
                                       0x00ffffffu)
                                    : atlas->mask
                                    ? icon_mask_pixel(source[y * atlas->width + x])
                                    : ui_fill_color_dithered(source[y * atlas->width + x], x, y);
                        atlas->uploaded = true;
                        atlas->failed = false;
                    }
                    atlas->texture->UnlockRect(0);
                }
            }
            free(source);
        }
    }
    if (!atlas->uploaded)
        return NULL;
    const float x = (float)((index % atlas->columns) * atlas->cell), y = (float)((index / atlas->columns) * atlas->cell);
    uv->x0 = x / atlas->width;
    uv->x1 = (x + atlas->cell) / atlas->width;
    uv->y0 = y / atlas->height;
    uv->y1 = (y + atlas->cell) / atlas->height;
    return reinterpret_cast<D3DTexture *>(atlas->texture);
}

// The controller button icons HD Text draws for the UI's button glyphs (0xe100 A .. 0xe111 the right stick).
D3DTexture *port_ui_controller_glyph_icon(unsigned int codepoint, real_rectangle2d *uv)
{
    static s_icon_atlas atlas = { k_controller_glyph_icons_png, sizeof(k_controller_glyph_icons_png), 512, 256, 64, 8 };
    if (codepoint < 0xe100 || codepoint > 0xe111)
        return NULL;
    return icon_atlas_cell(&atlas, codepoint - 0xe100, uv);
}

// ... and as the HUD draws them (its text shader keeps a glyph's alpha alone): icon_mask_pixel
D3DTexture *port_ui_controller_glyph_icon_mask(unsigned int codepoint, real_rectangle2d *uv)
{
    static s_icon_atlas atlas = { k_controller_glyph_icons_png, sizeof(k_controller_glyph_icons_png), 512, 256, 64, 8,
                                  NULL, NULL, false, false, true, 0 };
    if (codepoint < 0xe100 || codepoint > 0xe111)
        return NULL;
    return icon_atlas_cell(&atlas, codepoint - 0xe100, uv);
}

namespace {
struct s_keycap_atlas {
    IDirect3DDevice9 *device;
    IDirect3DTexture9 *texture;
    bool uploaded, failed;
};
}

// The texture of `key`'s atlas (made from its PNG the first time, in `format`) and the key's rectangle of it.
static D3DTexture *keycap_atlas_texture(const s_port_keycap_hd &key, s_keycap_atlas &atlas, unsigned long format,
    real_rectangle2d *uv)
{
    if (key.atlas_width == 0 || key.atlas_height == 0)
        return NULL;
    IDirect3DDevice9 *device = c_rasterizer::get_device();
    if (!device)
        return NULL;
    if (device != atlas.device) {
        atlas.uploaded = false;
        atlas.failed = false;
        atlas.device = device;
    }
    if (!atlas.uploaded && !atlas.failed) {
        atlas.failed = true;
        s_port_image_info info = {};
        uint32_t *source = NULL;
        if (port_image_decode(static_cast<const unsigned char *>(key.png), key.png_size, &info, &source)) {
            if (info.width == key.atlas_width && info.height == key.atlas_height) {
                if (!atlas.texture)
                    atlas.texture = static_cast<IDirect3DTexture9 *>(D3DDevice_CreateTexture(key.atlas_width,
                        key.atlas_height, 1, 1, 0, (D3DFORMAT)format, D3DPOOL_MANAGED, D3DRTYPE_TEXTURE));
                if (atlas.texture) {
                    D3DLOCKED_RECT lock = {};
                    atlas.texture->LockRect(0, &lock, NULL, 0);
                    if (lock.pBits != NULL && lock.Pitch >= (int)(key.atlas_width * sizeof(uint32_t))) {
                        uint32_t *dest = static_cast<uint32_t *>(lock.pBits);
                        const unsigned int pitch = (unsigned int)lock.Pitch / sizeof(*dest);
                        for (unsigned int y = 0; y < key.atlas_height; y++)
                            for (unsigned int x = 0; x < key.atlas_width; x++)
                                dest[XGAddress2DTiledOffset(x, y, pitch, sizeof(*dest))] =
                                    source[y * key.atlas_width + x];
                        atlas.uploaded = true;
                        atlas.failed = false;
                    }
                    atlas.texture->UnlockRect(0);
                }
            }
            free(source);
        }
    }
    if (!atlas.uploaded)
        return NULL;
    uv->x0 = (float)key.x / key.atlas_width;
    uv->x1 = (float)(key.x + key.width) / key.atlas_width;
    uv->y0 = (float)key.y / key.atlas_height;
    uv->y1 = (float)(key.y + key.height) / key.atlas_height;
    return reinterpret_cast<D3DTexture *>(atlas.texture);
}

// HD Text's keyboard and mouse keys: the keycap again at 48 or 96 px (pack_keycaps_hd.py), one atlas per height and
// colour, made when first drawn. The texture is the glyph cache's in 8 bits: the font strikes' 4_4_4_4 (0x1829ff4f)
// degammas all four channels when fetched, and so does this 8_8_8_8 (D3DFMT_A8R8G8B8 with every sign GPUSIGN_GAMMA), so
// a key looks as it does from the strikes, only sharper.
D3DTexture *port_ui_keycap_glyph(unsigned int codepoint, float pixel_height, real_rectangle2d *uv)
{
    static s_keycap_atlas atlases[k_keycap_hd_size_count][k_keycap_color_count];
    s_port_keycap_hd key;
    if (!port_keycap_hd(codepoint, pixel_height, &key) || key.size_index >= k_keycap_hd_size_count ||
        key.color >= k_keycap_color_count)
        return NULL;
    return keycap_atlas_texture(key, atlases[key.size_index][key.color], 0x1829ff86, uv);
}

// The VISR's bumper prompt around a keyboard or mouse key (pack_visr_bumpers.py), for the bumper_l / bumper_r bitmaps
// shown `pixel_height` pixels tall: their DXT5 (0x1a207e75) degammas red, green and blue, not alpha, and so does this
// texture (D3DFMT_A8R8G8B8_GAMMA, 0x18287f86), so its blue is theirs. *aspect: the prompt's width over its height.
D3DTexture *port_ui_visr_bumper(const char *label, bool right, float pixel_height, real_rectangle2d *uv, float *aspect)
{
    static s_keycap_atlas atlases[k_keycap_hd_size_count][2];
    s_port_keycap_hd key;
    if (!label || !port_keycap_visr_bumper(label, right ? 1 : 0, pixel_height, &key) ||
        key.size_index >= k_keycap_hd_size_count || key.color >= 2 || key.height == 0)
        return NULL;
    *aspect = (float)key.width / (float)key.height;
    return keycap_atlas_texture(key, atlases[key.size_index][key.color], 0x18287f86, uv);
}

// The layers the HUD draws a button icon in: the face buttons (A B X Y) in their colours, three flat-coloured layers
// (controller_glyph_hud_layers.h); the rest one white layer, its dark parts cut out (port_ui_controller_glyph_icon_mask).
// Returns the count, 0 for none.
int port_ui_controller_glyph_hud_layers(unsigned int codepoint, D3DTexture *textures[3], real_rectangle2d *uv,
                                        float colors[3][3])
{
    static s_icon_atlas layers[3] = {
        { k_controller_glyph_hud_layers_png, sizeof(k_controller_glyph_hud_layers_png), 512, 256, 64, 8, NULL, NULL, false, false, false, 1 },
        { k_controller_glyph_hud_layers_png, sizeof(k_controller_glyph_hud_layers_png), 512, 256, 64, 8, NULL, NULL, false, false, false, 2 },
        { k_controller_glyph_hud_layers_png, sizeof(k_controller_glyph_hud_layers_png), 512, 256, 64, 8, NULL, NULL, false, false, false, 3 },
    };
    if (codepoint < 0xe100 || codepoint > 0xe111)
        return 0;
    const unsigned int cell = codepoint - 0xe100;
    if (cell < 4) {
        for (int i = 0; i < 3; i++) {
            textures[i] = icon_atlas_cell(&layers[i], cell, uv);
            if (!textures[i])
                break;
            for (int c = 0; c < 3; c++)
                colors[i][c] = k_controller_glyph_hud_layer_colors[cell][i][c];
            if (i == 2)
                return 3;
        }
    }
    textures[0] = port_ui_controller_glyph_icon_mask(codepoint, uv);
    colors[0][0] = colors[0][1] = colors[0][2] = 1.0f;
    return textures[0] ? 1 : 0;
}

extern "C" unsigned long g_rasterizer_resolved_surface_mask[7];

extern "C" void guide_ingame_ui_render(void)
{
    s_guide_render_state *state = &g_guide_render;
    // drawable: the map's globals (the rasterizer globals' white texture, the UI's blur), a live tag-resource render
    // access cache on this thread, and a frame to draw into; a guide opened while not (at boot or between maps) shows
    // in its own window instead (guide_ingame.h)
    const bool drawable = global_game_globals && global_game_globals->rasterizer_globals_ref.index != NONE &&
                          tag_resources_render_ready() && c_rasterizer::get_device() != NULL &&
                          c_rasterizer::render_globals.width > 0 && c_rasterizer::render_globals.height > 0;
    const bool showing = guide_ingame_frame(&state->view, drawable) != 0;
    const unsigned long now = GetTickCount();
    // the guide: showing, fading out, or not drawn
    bool guide = true;
    if (showing) {
        if (state->session != state->view.session) {
            state->session = state->view.session;
            state->opened_at = now;
            for (long i = 0; i < GUIDE_PANES; i++)
                state->first[i] = 0;
        }
        state->closed_at = 0;
    } else if (state->session == 0) {
        guide = false; // nothing drawn yet: the usual case
    } else {
        if (state->closed_at == 0)
            state->closed_at = now;
        if (now - state->closed_at >= k_fade_out_milliseconds || state->view.pane_count <= 0) {
            state->session = 0;
            guide = false;
        }
    }
    guide = guide && state->view.pane_count > 0 && drawable;
    // a toast, over the guide (asked every frame, the guide shown or not: its clock runs in drawable frames)
    guide_toast toast;
    const bool toast_shows = guide_ingame_toast_frame(now, drawable, &toast) != 0;
    if (!guide && !toast_shows)
        return; // nothing to draw: no state touched
    s_frame frame;
    frame.width = (float)c_rasterizer::render_globals.width;
    frame.height = (float)c_rasterizer::render_globals.height;
    const float scale_x = frame.width / k_authored_width, scale_y = frame.height / k_authored_height;
    frame.scale = scale_x < scale_y ? scale_x : scale_y;
    frame.x = (frame.width - k_authored_width * frame.scale) * 0.5f;
    frame.y = (frame.height - k_authored_height * frame.scale) * 0.5f;
    frame.sdf_text = guide_text_mode() == k_guide_text_sdf && sdf_font_header() && prepare_hd_atlas(g_sdf_atlas);
    {
        // a draw string scales its glyphs by the display's glyph scale itself (1 at 1152x640; at a custom resolution the
        // UI's own authored -> render scale, the same fit as frame.scale): text takes the rest of frame.scale
        const c_user_interface_draw_string reference;
        const float display_scale = reference.get_scale_internal() / reference.get_scale();
        frame.text_scale = display_scale > 0.0f ? frame.scale / display_scale : frame.scale;
    }
    frame.now = now;
    if (showing) {
        const unsigned long elapsed = now - state->opened_at;
        frame.alpha = elapsed >= k_fade_in_milliseconds ? 1.0f : (float)elapsed / (float)k_fade_in_milliseconds;
    } else {
        frame.alpha = 1.0f - (float)(now - state->closed_at) / (float)k_fade_out_milliseconds;
    }
    frame.alpha = frame.alpha < 0.0f ? 0.0f : frame.alpha > 1.0f ? 1.0f : frame.alpha;
    const c_rasterizer_globals *globals =
        (const c_rasterizer_globals *)tag_get('rasg', global_game_globals->rasterizer_globals_ref.index);
    frame.white = globals != NULL && globals->m_default_textures_refs.count() > 0
                      ? globals->get_default_texture_rasterizer_texture_ref(0)
                      : c_rasterizer_texture_ref();
    memset(&state->layout, 0, sizeof(state->layout));
    state->layout.session = state->view.session;
    state->layout.page_serial = state->view.page_serial;
    state->layout.width = frame.width;
    state->layout.height = frame.height;
    frame.layout = &state->layout;

    // the state the frame left, put back afterwards
    const c_rasterizer::e_surface targets[4] = {
        c_rasterizer::get_render_target(0), c_rasterizer::get_render_target(1),
        c_rasterizer::get_render_target(2), c_rasterizer::get_render_target(3),
    };
    unsigned long saved_resolved_mask[7];
    memcpy(saved_resolved_mask, g_rasterizer_resolved_surface_mask, sizeof(saved_resolved_mask));
    const s_rasterizer_last_rectangles rectangles = g_rasterizer_last_rectangles;
    DWORD scissor_test = FALSE, cull_mode = D3DCULL_CCW;
    c_rasterizer::get_device()->GetRenderState(D3DRS_SCISSORTESTENABLE, &scissor_test);
    c_rasterizer::get_device()->GetRenderState(D3DRS_CULLMODE, &cull_mode);
    const long z_buffer_mode = g_rasterizer_current_z_buffer_mode;
    const c_rasterizer::e_stencil_mode stencil_mode = g_rasterizer_stencil_mode;
    const c_rasterizer::e_alpha_blend_mode alpha_blend_mode = c_rasterizer::get_current_alpha_blend_mode();
    c_player_view *player_view = c_player_view::get_current(); // the guide covers the whole frame, as the UI view
    c_player_view::set_current(NULL);

    c_screen_postprocess::setup_rasterizer_for_postprocess(false);
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_display);
    for (long i = 1; i < 4; i++)
        c_rasterizer::set_render_target(i, c_rasterizer::_surface_none);
    c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
    rectangle2d bounds;
    bounds.x0 = 0;
    bounds.y0 = 0;
    bounds.x1 = (short)frame.width;
    bounds.y1 = (short)frame.height;
    c_rasterizer::begin(bounds, bounds);

    float card[2] = { 0.0f, 0.0f };
    if (guide) {
        // the card rises into place as it fades in (easing out), and sinks back a little as it fades out
        const float frame_y = frame.y;
        frame.y += (showing ? 1.0f - ease_out(frame.alpha) : 0.5f * (1.0f - frame.alpha)) * k_slide * frame.scale;
        draw_guide(&frame, &state->view, showing, card);
        frame.y = frame_y;
        if (showing)
            guide_ingame_set_layout(&state->layout);
    }
    if (toast_shows)
        draw_toast(&frame, &toast, guide ? card : NULL);

    c_rasterizer::clear_sampler_textures(0);
    for (long i = 0; i < 4; i++)
        c_rasterizer::set_render_target(i, targets[i]);
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_none);
    memcpy(g_rasterizer_resolved_surface_mask, saved_resolved_mask, sizeof(saved_resolved_mask));
    // the viewport and scissor as the game records them (its own setters' z range is always 0..1), the scissor test
    // on or off as it was
    c_rasterizer::set_viewport(rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(scissor_test ? &rectangles.scissor : NULL);
    c_rasterizer::get_device()->SetRenderState(D3DRS_CULLMODE, cull_mode);
    g_rasterizer_last_rectangles = rectangles;
    c_rasterizer::set_z_buffer_mode((c_rasterizer::e_z_buffer_mode)z_buffer_mode);
    c_rasterizer::set_stencil_mode(stencil_mode);
    if (c_rasterizer::get_current_alpha_blend_mode() != alpha_blend_mode) { // the rasterizer's cache (retail 0x81dab8)
        c_rasterizer::set_current_alpha_blend_mode(alpha_blend_mode);
        rasterizer_set_device_alpha_blend_mode(c_rasterizer::get_device(), alpha_blend_mode);
    }
    c_player_view::set_current(player_view);
}
