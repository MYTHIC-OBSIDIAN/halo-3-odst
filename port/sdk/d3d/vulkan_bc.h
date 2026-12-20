#pragma once
#include "vulkan_mini.h"
#include "gpu_crt.h"
#include "../../data/bc_decode.h"

namespace vulkan_bc
{
inline VkFormat decoded_format(uint32_t format)
{
    switch (format) {
    case VK_FORMAT_BC1_RGB_UNORM_BLOCK:
    case VK_FORMAT_BC1_RGBA_UNORM_BLOCK:
    case VK_FORMAT_BC2_UNORM_BLOCK:
    case VK_FORMAT_BC3_UNORM_BLOCK:
        return VK_FORMAT_R8G8B8A8_UNORM;
    case VK_FORMAT_BC1_RGB_SRGB_BLOCK:
    case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:
    case VK_FORMAT_BC2_SRGB_BLOCK:
    case VK_FORMAT_BC3_SRGB_BLOCK:
        return VK_FORMAT_R8G8B8A8_SRGB;
    case VK_FORMAT_BC4_UNORM_BLOCK:
        return VK_FORMAT_R8_UNORM;
    case VK_FORMAT_BC4_SNORM_BLOCK:
        return VK_FORMAT_R8_SNORM;
    case VK_FORMAT_BC5_UNORM_BLOCK:
        return VK_FORMAT_R8G8_UNORM;
    case VK_FORMAT_BC5_SNORM_BLOCK:
        return VK_FORMAT_R8G8_SNORM;
    default:
        return VK_FORMAT_UNDEFINED;
    }
}

inline void decode_color(const uint8_t *block, bool bc1, bool punchthrough, uint8_t *out)
{
    unsigned endpoints[2];
    uint8_t palette[4][4] = {};
    for (unsigned i = 0; i < 2; ++i) {
        unsigned v = endpoints[i] = block[2 * i] | (block[2 * i + 1] << 8);
        unsigned r = v >> 11, g = (v >> 5) & 63, b = v & 31;
        palette[i][0] = (r << 3) | (r >> 2);
        palette[i][1] = (g << 2) | (g >> 4);
        palette[i][2] = (b << 3) | (b >> 2);
        palette[i][3] = 255;
    }
    bool three_color = bc1 && endpoints[0] <= endpoints[1];
    for (unsigned c = 0; c < 3; ++c) {
        unsigned a = palette[0][c], b = palette[1][c];
        palette[2][c] = three_color ? (a + b) / 2 : (2 * a + b + 1) / 3;
        palette[3][c] = three_color ? 0 : (a + 2 * b + 1) / 3;
    }
    palette[2][3] = 255;
    palette[3][3] = three_color && punchthrough ? 0 : 255;
    for (unsigned y = 0; y < 4; ++y) {
        unsigned codes = block[4 + y];
        for (unsigned x = 0; x < 4; ++x, codes >>= 2) memcpy(out + 4 * (4 * y + x), palette[codes & 3], 4);
    }
}

inline void decode_block(uint32_t format, const uint8_t *src, uint8_t *out, uint32_t channels)
{
    if (channels < 4) {
        bool signed_channels = format == VK_FORMAT_BC4_SNORM_BLOCK || format == VK_FORMAT_BC5_SNORM_BLOCK;
        for (uint32_t c = 0; c < channels; ++c) {
            if (signed_channels)
                bc::decode_channel<true>(src + c * 8, out + c, channels);
            else
                bc::decode_channel(src + c * 8, out + c, channels);
        }
    } else {
        bool bc1 = format <= VK_FORMAT_BC1_RGBA_SRGB_BLOCK;
        decode_color(src + (bc1 ? 0 : 8), bc1, format >= VK_FORMAT_BC1_RGBA_UNORM_BLOCK, out);
        if (!bc1 && format <= VK_FORMAT_BC2_SRGB_BLOCK) {
            for (int i = 0; i < 16; ++i) out[4 * i + 3] = 17 * ((src[i / 2] >> (4 * (i % 2))) & 15);
        } else if (!bc1) {
            bc::decode_channel(src, out + 3, 4);
        }
    }
}

// Both volume slices and successive array layers advance by the supplied slice pitch.
inline void decode_region(uint32_t format, const uint8_t *src, uint32_t row_pitch, uint32_t slice_pitch, uint32_t width,
                          uint32_t height, uint32_t slices, uint32_t block_bytes, uint32_t channels, uint8_t *dst)
{
    for (uint32_t z = 0; z < slices; ++z) {
        for (uint32_t y = 0; y < height; y += 4) {
            const uint8_t *row = src + size_t(z) * slice_pitch + size_t(y / 4) * row_pitch;
            for (uint32_t x = 0; x < width; x += 4) {
                uint8_t texels[64];
                decode_block(format, row + size_t(x / 4) * block_bytes, texels, channels);
                uint32_t cols = width - x < 4 ? width - x : 4;
                for (uint32_t j = 0; j < 4 && j < height - y; ++j)
                    memcpy(dst + (size_t(y + j) * width + x) * channels, texels + j * 4 * channels, cols * channels);
            }
        }
        dst += size_t(width) * height * channels;
    }
}

// ---- Fast BC1-BC5 -> ETC2 / EAC block transcoding (Android Mali / PowerVR / Xclipse) ----
// Keeps textures 4x-8x smaller in VRAM and texture cache than uncompressed RGBA8/RG8/R8 while
// matching Vulkan 1.1+ mandatory mobile hardware ETC2/EAC support.

inline VkFormat etc2_format(uint32_t format)
{
    switch (format) {
    case VK_FORMAT_BC1_RGB_UNORM_BLOCK:  return VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
    case VK_FORMAT_BC1_RGB_SRGB_BLOCK:   return VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK;
    case VK_FORMAT_BC1_RGBA_UNORM_BLOCK: return VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK;
    case VK_FORMAT_BC1_RGBA_SRGB_BLOCK:  return VK_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK;
    case VK_FORMAT_BC2_UNORM_BLOCK:
    case VK_FORMAT_BC3_UNORM_BLOCK:      return VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
    case VK_FORMAT_BC2_SRGB_BLOCK:
    case VK_FORMAT_BC3_SRGB_BLOCK:       return VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK;
    case VK_FORMAT_BC4_UNORM_BLOCK:      return VK_FORMAT_EAC_R11_UNORM_BLOCK;
    case VK_FORMAT_BC4_SNORM_BLOCK:      return VK_FORMAT_EAC_R11_SNORM_BLOCK;
    case VK_FORMAT_BC5_UNORM_BLOCK:      return VK_FORMAT_EAC_R11G11_UNORM_BLOCK;
    case VK_FORMAT_BC5_SNORM_BLOCK:      return VK_FORMAT_EAC_R11G11_SNORM_BLOCK;
    default:                             return VK_FORMAT_UNDEFINED;
    }
}

inline bool is_etc2_format(uint32_t format)
{
    return format >= VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK && format <= VK_FORMAT_EAC_R11G11_SNORM_BLOCK;
}

inline int clamp_int(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Khronos Data Format Spec Table C.12: subset of best-spaced EAC modifier tables.
// Table 15: uniform linear ramp (step 2, range 17); Table 0: wide range (29); Table 13: fine near center + wide outliers.
inline void encode_eac_block(const int16_t vals[16], bool is_signed, uint8_t dst[8])
{
    const int min_v = is_signed ? -127 : 0;
    const int max_v = is_signed ? 127 : 255;
    int lo = vals[0], hi = vals[0];
    for (int i = 1; i < 16; ++i) {
        if (vals[i] < lo) lo = vals[i];
        if (vals[i] > hi) hi = vals[i];
    }
    lo = clamp_int(lo, min_v, max_v);
    hi = clamp_int(hi, min_v, max_v);
    if (lo == hi) {
        dst[0] = (uint8_t)(int8_t)lo;
        dst[1] = 13u; // multiplier=0, table=13 (modifier[4] == 0 -> exact constant in 8-bit & 11-bit UNORM/SNORM)
        dst[2] = 0x92u; dst[3] = 0x49u; dst[4] = 0x24u;
        dst[5] = 0x92u; dst[6] = 0x49u; dst[7] = 0x24u;
        return;
    }
    static constexpr uint8_t k_tables[3] = { 15, 0, 13 };
    static constexpr int8_t k_mods[3][8] = {
        { -3, -5, -7, -9,  2, 4, 6, 8 },   // table 15 (span 17)
        { -3, -6, -9, -15, 2, 5, 8, 14 },  // table 0  (span 29)
        { -1, -2, -3, -10, 0, 1, 2, 9 },   // table 13 (span 19)
    };
    static constexpr int k_spans[3] = { 17, 29, 19 };
    const int spread = hi - lo;
    int best_err = 0x7fffffff;
    uint8_t best_tbl = 15, best_mul = 1;
    int best_base = clamp_int((lo + hi + 1) >> 1, min_v, max_v);
    uint8_t best_idx[16] = {};
    for (int t = 0; t < 3; ++t) {
        int m_est = clamp_int((spread + (k_spans[t] >> 1)) / k_spans[t], 1, 15);
        const int m_hi = m_est < 15 ? m_est + 1 : 15;
        for (int mul = m_est; mul <= m_hi; ++mul) {
            // EAC tables are biased by -0.5 * mul (e.g. [-9..+8]), so shift base by +0.5 * mul.
            const int base = clamp_int((lo + hi + mul + 1) >> 1, min_v, max_v);
            int cand[8];
            for (int k = 0; k < 8; ++k)
                cand[k] = clamp_int(base + k_mods[t][k] * mul, min_v, max_v);
            int err = 0;
            uint8_t idx[16];
            for (int i = 0; i < 16; ++i) {
                const int v = clamp_int(vals[i], min_v, max_v);
                int bk = 0, be = 0x7fffffff;
                for (int k = 0; k < 8; ++k) {
                    int d = v - cand[k];
                    int d2 = d * d;
                    if (d2 < be) { be = d2; bk = k; }
                }
                idx[i] = (uint8_t)bk;
                err += be;
                if (err >= best_err) break;
            }
            if (err < best_err) {
                best_err = err;
                best_tbl = k_tables[t];
                best_mul = (uint8_t)mul;
                best_base = base;
                memcpy(best_idx, idx, 16);
                if (best_err == 0) goto eac_done;
            }
        }
    }
eac_done:
    // Pack 16 x 3-bit indices in column-major order (p = x*4 + y, MSB first in 48-bit big-endian).
    uint64_t bits = 0;
    for (int x = 0; x < 4; ++x) {
        for (int y = 0; y < 4; ++y) {
            const int p = x * 4 + y;
            bits |= (uint64_t)best_idx[y * 4 + x] << (45 - 3 * p);
        }
    }
    dst[0] = (uint8_t)(int8_t)best_base;
    dst[1] = (uint8_t)((best_mul << 4) | best_tbl);
    dst[2] = (uint8_t)(bits >> 40);
    dst[3] = (uint8_t)(bits >> 32);
    dst[4] = (uint8_t)(bits >> 24);
    dst[5] = (uint8_t)(bits >> 16);
    dst[6] = (uint8_t)(bits >> 8);
    dst[7] = (uint8_t)(bits);
}

inline int etc2_subblock_fit(const uint8_t rgba[64], const int coords[8], int base_r, int base_g, int base_b,
                             bool punchthrough, uint8_t *out_cw, uint8_t out_code[8])
{
    static constexpr int16_t k_etc1_mod[8][4] = {
        {   2,    8,   -2,   -8 },
        {   5,   17,   -5,  -17 },
        {   9,   29,   -9,  -29 },
        {  13,   42,  -13,  -42 },
        {  18,   60,  -18,  -60 },
        {  24,   80,  -24,  -80 },
        {  33,  106,  -33, -106 },
        {  47,  183,  -47, -183 },
    };
    static constexpr int16_t k_punch_mod[8][4] = {
        { 0,   8, 0,   -8 },
        { 0,  17, 0,  -17 },
        { 0,  29, 0,  -29 },
        { 0,  42, 0,  -42 },
        { 0,  60, 0,  -60 },
        { 0,  80, 0,  -80 },
        { 0, 106, 0, -106 },
        { 0, 183, 0, -183 },
    };
    int best_err = 0x7fffffff;
    uint8_t best_cw = 0;
    for (int cw = 0; cw < 8; ++cw) {
        const int16_t *mods = punchthrough ? k_punch_mod[cw] : k_etc1_mod[cw];
        int cand_r[4], cand_g[4], cand_b[4];
        for (int k = 0; k < 4; ++k) {
            cand_r[k] = clamp_int(base_r + mods[k], 0, 255);
            cand_g[k] = clamp_int(base_g + mods[k], 0, 255);
            cand_b[k] = clamp_int(base_b + mods[k], 0, 255);
        }
        int err = 0;
        uint8_t codes[8];
        for (int i = 0; i < 8; ++i) {
            const uint8_t *px = rgba + coords[i] * 4;
            if (punchthrough && px[3] < 128) {
                codes[i] = 2u; // (msb=1, lsb=0) -> transparent (0,0,0,0) in ETC2_R8G8B8A1 non-opaque mode
                continue;
            }
            int bk = 0, be = 0x7fffffff;
            for (int k = 0; k < 4; ++k) {
                if (punchthrough && k == 2) continue;
                int dr = (int)px[0] - cand_r[k];
                int dg = (int)px[1] - cand_g[k];
                int db = (int)px[2] - cand_b[k];
                int d2 = dr * dr + dg * dg + db * db;
                if (d2 < be) { be = d2; bk = k; }
            }
            codes[i] = (uint8_t)bk;
            err += be;
            if (err >= best_err) break;
        }
        if (err < best_err) {
            best_err = err;
            best_cw = (uint8_t)cw;
            memcpy(out_code, codes, 8);
        }
    }
    *out_cw = best_cw;
    return best_err;
}

inline void encode_etc2_rgb_block(const uint8_t rgba[64], bool allow_punchthrough, uint8_t dst[8])
{
    bool has_alpha0 = false;
    if (allow_punchthrough) {
        for (int i = 0; i < 16; ++i) {
            if (rgba[i * 4 + 3] < 128) { has_alpha0 = true; break; }
        }
    }
    // Try flip=0 (two 2x4 vertical subblocks) and flip=1 (two 4x2 horizontal subblocks); pick lower error.
    static constexpr int k_sub[2][2][8] = {
        { { 0, 4, 8, 12, 1, 5, 9, 13 }, { 2, 6, 10, 14, 3, 7, 11, 15 } }, // flip=0 (left / right)
        { { 0, 1, 2, 3, 4, 5, 6, 7 },   { 8, 9, 10, 11, 12, 13, 14, 15 } }, // flip=1 (top / bottom)
    };
    int best_err = 0x7fffffff;
    uint8_t best_block[8] = {};
    for (int flip = 0; flip < 2; ++flip) {
        int avg[2][3] = {};
        for (int s = 0; s < 2; ++s) {
            int cnt = 0;
            for (int i = 0; i < 8; ++i) {
                const uint8_t *px = rgba + k_sub[flip][s][i] * 4;
                if (has_alpha0 && px[3] < 128) continue;
                avg[s][0] += px[0];
                avg[s][1] += px[1];
                avg[s][2] += px[2];
                ++cnt;
            }
            if (cnt > 0) {
                avg[s][0] = (avg[s][0] + (cnt >> 1)) / cnt;
                avg[s][1] = (avg[s][1] + (cnt >> 1)) / cnt;
                avg[s][2] = (avg[s][2] + (cnt >> 1)) / cnt;
            }
        }
        int r0_5 = (avg[0][0] * 31 + 127) / 255;
        int g0_5 = (avg[0][1] * 31 + 127) / 255;
        int b0_5 = (avg[0][2] * 31 + 127) / 255;
        int r1_5 = (avg[1][0] * 31 + 127) / 255;
        int g1_5 = (avg[1][1] * 31 + 127) / 255;
        int b1_5 = (avg[1][2] * 31 + 127) / 255;
        int dr = r1_5 - r0_5, dg = g1_5 - g0_5, db = b1_5 - b0_5;
        const bool can_diff = dr >= -4 && dr <= 3 && dg >= -4 && dg <= 3 && db >= -4 && db <= 3;
        const bool use_diff = allow_punchthrough || can_diff;
        int b0_r, b0_g, b0_b, b1_r, b1_g, b1_b;
        uint8_t hdr0, hdr1, hdr2;
        if (use_diff) {
            dr = clamp_int(dr, -4, 3);
            dg = clamp_int(dg, -4, 3);
            db = clamp_int(db, -4, 3);
            // Clamp deltas so r0_5 + dr stays strictly inside [0, 31] (never triggers T/H/planar overflow).
            if (r0_5 + dr < 0) dr = -r0_5; else if (r0_5 + dr > 31) dr = 31 - r0_5;
            if (g0_5 + dg < 0) dg = -g0_5; else if (g0_5 + dg > 31) dg = 31 - g0_5;
            if (b0_5 + db < 0) db = -b0_5; else if (b0_5 + db > 31) db = 31 - b0_5;
            r1_5 = r0_5 + dr; g1_5 = g0_5 + dg; b1_5 = b0_5 + db;
            b0_r = (r0_5 << 3) | (r0_5 >> 2); b0_g = (g0_5 << 3) | (g0_5 >> 2); b0_b = (b0_5 << 3) | (b0_5 >> 2);
            b1_r = (r1_5 << 3) | (r1_5 >> 2); b1_g = (g1_5 << 3) | (g1_5 >> 2); b1_b = (b1_5 << 3) | (b1_5 >> 2);
            hdr0 = (uint8_t)((r0_5 << 3) | (dr & 7));
            hdr1 = (uint8_t)((g0_5 << 3) | (dg & 7));
            hdr2 = (uint8_t)((b0_5 << 3) | (db & 7));
        } else {
            int r0_4 = (avg[0][0] * 15 + 127) / 255, r1_4 = (avg[1][0] * 15 + 127) / 255;
            int g0_4 = (avg[0][1] * 15 + 127) / 255, g1_4 = (avg[1][1] * 15 + 127) / 255;
            int b0_4 = (avg[0][2] * 15 + 127) / 255, b1_4 = (avg[1][2] * 15 + 127) / 255;
            b0_r = (r0_4 << 4) | r0_4; b0_g = (g0_4 << 4) | g0_4; b0_b = (b0_4 << 4) | b0_4;
            b1_r = (r1_4 << 4) | r1_4; b1_g = (g1_4 << 4) | g1_4; b1_b = (b1_4 << 4) | b1_4;
            hdr0 = (uint8_t)((r0_4 << 4) | r1_4);
            hdr1 = (uint8_t)((g0_4 << 4) | g1_4);
            hdr2 = (uint8_t)((b0_4 << 4) | b1_4);
        }
        uint8_t cw0 = 0, cw1 = 0, c0[8], c1[8];
        int err = etc2_subblock_fit(rgba, k_sub[flip][0], b0_r, b0_g, b0_b, has_alpha0, &cw0, c0) +
                  etc2_subblock_fit(rgba, k_sub[flip][1], b1_r, b1_g, b1_b, has_alpha0, &cw1, c1);
        if (err < best_err) {
            best_err = err;
            const uint8_t bit33 = allow_punchthrough ? (has_alpha0 ? 0u : 1u) : (use_diff ? 1u : 0u);
            best_block[0] = hdr0;
            best_block[1] = hdr1;
            best_block[2] = hdr2;
            best_block[3] = (uint8_t)((cw0 << 5) | (cw1 << 2) | (bit33 << 1) | (uint8_t)flip);
            uint16_t msb = 0, lsb = 0;
            for (int i = 0; i < 8; ++i) {
                int idx0 = k_sub[flip][0][i], p0 = (idx0 & 3) * 4 + (idx0 >> 2);
                int idx1 = k_sub[flip][1][i], p1 = (idx1 & 3) * 4 + (idx1 >> 2);
                msb |= (uint16_t)(((c0[i] >> 1) & 1u) << p0) | (uint16_t)(((c1[i] >> 1) & 1u) << p1);
                lsb |= (uint16_t)((c0[i] & 1u) << p0) | (uint16_t)((c1[i] & 1u) << p1);
            }
            best_block[4] = (uint8_t)(msb >> 8);
            best_block[5] = (uint8_t)(msb & 0xffu);
            best_block[6] = (uint8_t)(lsb >> 8);
            best_block[7] = (uint8_t)(lsb & 0xffu);
        }
    }
    memcpy(dst, best_block, 8);
}

inline void transcode_block_to_etc2(uint32_t src_format, const uint8_t *src, uint8_t *dst)
{
    if (src_format == VK_FORMAT_BC4_UNORM_BLOCK || src_format == VK_FORMAT_BC4_SNORM_BLOCK ||
        src_format == VK_FORMAT_BC5_UNORM_BLOCK || src_format == VK_FORMAT_BC5_SNORM_BLOCK) {
        const bool is_signed = src_format == VK_FORMAT_BC4_SNORM_BLOCK || src_format == VK_FORMAT_BC5_SNORM_BLOCK;
        const int channels = (src_format == VK_FORMAT_BC5_UNORM_BLOCK || src_format == VK_FORMAT_BC5_SNORM_BLOCK) ? 2 : 1;
        for (int c = 0; c < channels; ++c) {
            uint8_t raw[16];
            if (is_signed) bc::decode_channel<true>(src + c * 8, raw, 1);
            else           bc::decode_channel(src + c * 8, raw, 1);
            int16_t vals[16];
            for (int i = 0; i < 16; ++i)
                vals[i] = is_signed ? (int16_t)(int8_t)raw[i] : (int16_t)raw[i];
            encode_eac_block(vals, is_signed, dst + c * 8);
        }
        return;
    }
    const bool bc1 = src_format <= VK_FORMAT_BC1_RGBA_SRGB_BLOCK;
    const bool punch = src_format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || src_format == VK_FORMAT_BC1_RGBA_SRGB_BLOCK;
    uint8_t rgba[64];
    decode_color(src + (bc1 ? 0 : 8), bc1, punch, rgba);
    if (bc1) {
        encode_etc2_rgb_block(rgba, punch, dst);
        return;
    }
    int16_t alpha[16];
    if (src_format == VK_FORMAT_BC2_UNORM_BLOCK || src_format == VK_FORMAT_BC2_SRGB_BLOCK) {
        for (int i = 0; i < 16; ++i)
            alpha[i] = (int16_t)(17 * ((src[i / 2] >> (4 * (i % 2))) & 15));
    } else {
        uint8_t raw_a[16];
        bc::decode_channel(src, raw_a, 1);
        for (int i = 0; i < 16; ++i) alpha[i] = (int16_t)raw_a[i];
    }
    // ETC2_R8G8B8A8: first 8 bytes = EAC alpha block, second 8 bytes = ETC2 RGB block.
    encode_eac_block(alpha, false, dst);
    encode_etc2_rgb_block(rgba, false, dst + 8);
}

inline void transcode_region_to_etc2(uint32_t src_format, const uint8_t *src, uint32_t row_pitch, uint32_t slice_pitch,
                                     uint32_t width, uint32_t height, uint32_t slices, uint32_t src_block_bytes,
                                     uint32_t dst_block_bytes, uint8_t *dst)
{
    const uint32_t bx_count = (width + 3u) >> 2;
    const uint32_t by_count = (height + 3u) >> 2;
    for (uint32_t z = 0; z < slices; ++z) {
        for (uint32_t by = 0; by < by_count; ++by) {
            const uint8_t *row = src + size_t(z) * slice_pitch + size_t(by) * row_pitch;
            for (uint32_t bx = 0; bx < bx_count; ++bx) {
                transcode_block_to_etc2(src_format, row + size_t(bx) * src_block_bytes, dst);
                dst += dst_block_bytes;
            }
        }
    }
}
} // namespace vulkan_bc
