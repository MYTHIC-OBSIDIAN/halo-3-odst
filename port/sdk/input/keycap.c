#include "keycap.h"

static const _Alignas(4) unsigned char pack[] = {
#include "keycaps.inc"
};

static const _Alignas(4) unsigned char hd_pack[] = {
#include "keycaps_hd.inc"
};

static unsigned read_short(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static unsigned read_long(const unsigned char *p)
{
    return read_short(p) | read_short(p + 2) << 16;
}

PORT_MS_ABI int port_keycap_hd(unsigned character, float pixel_height, s_port_keycap_hd *out)
{
    const unsigned id = character - k_keycap_first, color = id / k_keycap_stride, key = id % k_keycap_stride;
    const unsigned keys = read_short(hd_pack), sizes = read_short(hd_pack + 2), colors = read_short(hd_pack + 4);
    if (character < k_keycap_first || color >= colors || key >= keys || keys != read_short(pack) || sizes == 0 ||
        sizes > k_keycap_hd_size_count)
        return 0;
    // the smallest height that is at least nine tenths of the height on screen, else the largest
    unsigned size = 0;
    while (size + 1 < sizes && (float)read_short(hd_pack + 8 + 8 * size) < pixel_height * 0.9f)
        ++size;
    const unsigned char *info = hd_pack + 8 + 8 * size;
    const unsigned char *rect = hd_pack + 8 + 8 * sizes + 8 * (size * keys + key);
    const unsigned table = (8 + 8 * sizes + 8 * sizes * keys + 3) & ~3u;
    const unsigned char *blob = hd_pack + table + 8 * (size * colors + color);
    out->png = hd_pack + read_long(blob);
    out->png_size = read_long(blob + 4);
    out->size_index = size;
    out->color = color;
    out->height = read_short(rect + 6);
    out->atlas_width = read_short(info + 2);
    out->atlas_height = read_short(info + 4);
    out->x = read_short(rect);
    out->y = read_short(rect + 2);
    out->width = read_short(rect + 4);
    return 1;
}

PORT_MS_ABI unsigned port_keycap_character(const char *label, enum e_port_keycap_color color)
{
    if (!label || (unsigned)color >= k_keycap_color_count) return 0;
    const unsigned count = read_short(pack);
    const unsigned char *names = pack + 4 + read_short(pack + 2);
    for (unsigned i = 0; i < count; ++i)
        if (__builtin_strcmp(label, (const char *)names + i * 12) == 0)
            return k_keycap_first + color * k_keycap_stride + i;
    return 0;
}

PORT_MS_ABI const void *port_keycap_record(unsigned character, int line_height)
{
    unsigned id = character - k_keycap_first, color = id / k_keycap_stride, key = id % k_keycap_stride;
    const unsigned count = read_short(pack), strikes = read_short(pack + 2);
    if (color >= k_keycap_color_count || key >= count) return 0;
    unsigned strike = 0;
    while (strike + 1 < strikes && (int)pack[5 + strike] <= line_height)
        ++strike;
    unsigned table = (4 + strikes + 12 * count + 3) & ~3u;
    const unsigned char *entry = pack + table + 4 * ((strike * k_keycap_color_count + color) * count + key);
    return pack + (read_short(entry) | read_short(entry + 2) << 16);
}
