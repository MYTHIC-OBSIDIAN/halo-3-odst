// port/sdk/d3d/bc_to_etc2.hlsl: Vulkan 1.1 GPU-compute BC1-BC5 -> ETC2/EAC block transcoder.
//
// Transcodes 1 4x4 block per compute thread from raw BC1/BC2/BC3/BC4/BC5 blocks into
// Khronos-conformant ETC2/EAC blocks in a storage buffer, which is then copied directly into
// a VK_FORMAT_ETC2_* / VK_FORMAT_EAC_* VkImage via vkCmdCopyBufferToImage.
//
// Zero 64-bit or 16-bit capabilities required; validated with:
//   dxc -spirv -T cs_6_0 -E main -fspv-target-env=vulkan1.1 -O3 port/sdk/d3d/bc_to_etc2.hlsl -Fo bc_to_etc2.spv
//   spirv-val --target-env vulkan1.1 --scalar-block-layout bc_to_etc2.spv

[[vk::binding(0, 0)]] ByteAddressBuffer src_blocks : register(t0);
[[vk::binding(1, 0)]] RWByteAddressBuffer dst_blocks : register(u0);

struct s_bc_to_etc2_params
{
    uint block_count;
    uint mode;       // 0=BC1_RGB, 1=BC1_RGBA, 2=BC2, 3=BC3, 4=BC4_U, 5=BC4_S, 6=BC5_U, 7=BC5_S
    uint src_offset; // byte offset in src_blocks (multiple of 8)
    uint dst_offset; // byte offset in dst_blocks (multiple of 8)
};
[[vk::push_constant]] ConstantBuffer<s_bc_to_etc2_params> pc;

uint get_byte(uint w0, uint w1, uint idx)
{
    uint w = (idx < 4u) ? w0 : w1;
    return (w >> ((idx & 3u) * 8u)) & 0xffu;
}

uint pack4(uint b0, uint b1, uint b2, uint b3)
{
    return (b0 & 0xffu) | ((b1 & 0xffu) << 8u) | ((b2 & 0xffu) << 16u) | ((b3 & 0xffu) << 24u);
}

int clamp_i(int v, int lo, int hi)
{
    return min(max(v, lo), hi);
}

void decode_bc_channel(uint w0, uint w1, bool is_signed, out int out_vals[16])
{
    uint raw_a = w0 & 0xffu;
    uint raw_b = (w0 >> 8u) & 0xffu;
    int a = is_signed ? ((raw_a >= 128u) ? int(raw_a) - 256 : int(raw_a)) : int(raw_a);
    int b = is_signed ? ((raw_b >= 128u) ? int(raw_b) - 256 : int(raw_b)) : int(raw_b);
    if (a == -128) a = -127;
    if (b == -128) b = -127;

    int palette[8];
    palette[0] = a;
    palette[1] = b;
    palette[6] = is_signed ? -127 : 0;
    palette[7] = is_signed ? 127 : 255;

    if (a > b)
    {
        for (int i = 1; i < 7; ++i)
        {
            int sum = (7 - i) * a + i * b;
            palette[i + 1] = (sum + (sum < 0 ? -3 : 3)) / 7;
        }
    }
    else
    {
        for (int i = 1; i < 5; ++i)
        {
            int sum = (5 - i) * a + i * b;
            palette[i + 1] = (sum + (sum < 0 ? -2 : 2)) / 5;
        }
    }

    uint codes0 = (w0 >> 16u) | ((w1 & 0xffu) << 16u);
    uint codes1 = w1 >> 8u;
    for (int i = 0; i < 8; ++i)
    {
        out_vals[i] = palette[codes0 & 7u];
        codes0 >>= 3u;
    }
    for (int j = 0; j < 8; ++j)
    {
        out_vals[8 + j] = palette[codes1 & 7u];
        codes1 >>= 3u;
    }
}

void decode_bc_color(uint w0, uint w1, bool bc1, bool punchthrough,
                     out int out_r[16], out int out_g[16], out int out_b[16], out int out_a[16])
{
    uint ep0 = w0 & 0xffffu;
    uint ep1 = w0 >> 16u;

    int pr[4], pg[4], pb[4], pa[4];
    uint r0 = ep0 >> 11u, g0 = (ep0 >> 5u) & 63u, b0 = ep0 & 31u;
    uint r1 = ep1 >> 11u, g1 = (ep1 >> 5u) & 63u, b1 = ep1 & 31u;
    pr[0] = int((r0 << 3u) | (r0 >> 2u));
    pg[0] = int((g0 << 2u) | (g0 >> 4u));
    pb[0] = int((b0 << 3u) | (b0 >> 2u));
    pa[0] = 255;
    pr[1] = int((r1 << 3u) | (r1 >> 2u));
    pg[1] = int((g1 << 2u) | (g1 >> 4u));
    pb[1] = int((b1 << 3u) | (b1 >> 2u));
    pa[1] = 255;

    bool three_color = bc1 && (ep0 <= ep1);
    pr[2] = three_color ? ((pr[0] + pr[1]) / 2) : ((2 * pr[0] + pr[1] + 1) / 3);
    pg[2] = three_color ? ((pg[0] + pg[1]) / 2) : ((2 * pg[0] + pg[1] + 1) / 3);
    pb[2] = three_color ? ((pb[0] + pb[1]) / 2) : ((2 * pb[0] + pb[1] + 1) / 3);
    pa[2] = 255;
    pr[3] = three_color ? 0 : ((pr[0] + 2 * pr[1] + 1) / 3);
    pg[3] = three_color ? 0 : ((pg[0] + 2 * pg[1] + 1) / 3);
    pb[3] = three_color ? 0 : ((pb[0] + 2 * pb[1] + 1) / 3);
    pa[3] = (three_color && punchthrough) ? 0 : 255;

    uint bits = w1;
    for (int i = 0; i < 16; ++i)
    {
        uint code = bits & 3u;
        bits >>= 2u;
        out_r[i] = pr[code];
        out_g[i] = pg[code];
        out_b[i] = pb[code];
        out_a[i] = pa[code];
    }
}

int eac_mod(int t, int k)
{
    if (t == 0)
    {
        static const int m0[8] = { -3, -5, -7, -9, 2, 4, 6, 8 };
        return m0[k];
    }
    if (t == 1)
    {
        static const int m1[8] = { -3, -6, -9, -15, 2, 5, 8, 14 };
        return m1[k];
    }
    static const int m2[8] = { -1, -2, -3, -10, 0, 1, 2, 9 };
    return m2[k];
}

uint2 encode_eac_block(int vals[16], bool is_signed)
{
    int min_v = is_signed ? -127 : 0;
    int max_v = is_signed ? 127 : 255;
    int lo = vals[0];
    int hi = vals[0];
    [unroll]
    for (int i = 1; i < 16; ++i)
    {
        lo = min(lo, vals[i]);
        hi = max(hi, vals[i]);
    }
    lo = clamp_i(lo, min_v, max_v);
    hi = clamp_i(hi, min_v, max_v);
    if (lo == hi)
    {
        uint b0 = uint(lo) & 0xffu;
        return uint2(pack4(b0, 13u, 0x92u, 0x49u), pack4(0x24u, 0x92u, 0x49u, 0x24u));
    }

    static const uint k_tables[3] = { 15u, 0u, 13u };
    static const int k_spans[3] = { 17, 29, 19 };

    int spread = hi - lo;
    int best_err = 0x7fffffff;
    uint best_tbl = 15u;
    uint best_mul = 1u;
    int best_base = clamp_i((lo + hi + 1) >> 1, min_v, max_v);
    // Pack 16 x 3-bit indices into two 32-bit scalars (8 per uint = 24 bits) to avoid
    // dynamic Function-storage array indexing that triggers driver compiler bugs.
    uint best_idx_lo = 0u;
    uint best_idx_hi = 0u;

    [loop]
    for (int t = 0; t < 3; ++t)
    {
        if (best_err != 0)
        {
            int m_est = clamp_i((spread + (k_spans[t] >> 1)) / k_spans[t], 1, 15);
            int m_hi = min(m_est + 1, 15);
            [loop]
            for (int mul = m_est; mul <= m_hi; ++mul)
            {
                if (best_err == 0) break;
                int base = clamp_i((lo + hi + mul + 1) >> 1, min_v, max_v);
                int cand[8];
                [unroll]
                for (int k = 0; k < 8; ++k)
                    cand[k] = clamp_i(base + eac_mod(t, k) * mul, min_v, max_v);

                int err = 0;
                uint idx_lo = 0u;
                uint idx_hi = 0u;
                [loop]
                for (int i = 0; i < 16; ++i)
                {
                    int v = clamp_i(vals[i], min_v, max_v);
                    uint bk = 0u;
                    int be = 0x7fffffff;
                    [unroll]
                    for (int k = 0; k < 8; ++k)
                    {
                        int d = v - cand[k];
                        int d2 = d * d;
                        if (d2 < be) { be = d2; bk = uint(k); }
                    }
                    if (i < 8) idx_lo |= (bk << uint(i * 3));
                    else       idx_hi |= (bk << uint((i - 8) * 3));
                    err += be;
                }
                if (err < best_err)
                {
                    best_err = err;
                    best_tbl = k_tables[t];
                    best_mul = uint(mul);
                    best_base = base;
                    best_idx_lo = idx_lo;
                    best_idx_hi = idx_hi;
                }
            }
        }
    }

    // Pack 16 x 3-bit indices (column-major p = x*4 + y, MSB first) into hi16 + lo32 without uint64.
    uint hi16 = 0u;
    uint lo32 = 0u;
    [unroll]
    for (int x = 0; x < 4; ++x)
    {
        [unroll]
        for (int y = 0; y < 4; ++y)
        {
            int p = x * 4 + y;
            int flat = y * 4 + x;
            uint v = (flat < 8) ? ((best_idx_lo >> uint(flat * 3)) & 7u)
                                : ((best_idx_hi >> uint((flat - 8) * 3)) & 7u);
            int sh = 45 - 3 * p;
            if (sh >= 32)
            {
                hi16 |= v << uint(sh - 32);
            }
            else if (sh == 30)
            {
                lo32 |= (v & 3u) << 30u;
                hi16 |= (v >> 2u);
            }
            else
            {
                lo32 |= v << uint(sh);
            }
        }
    }

    uint b0 = uint(best_base) & 0xffu;
    uint b1 = ((best_mul & 0xfu) << 4u) | (best_tbl & 0xfu);
    uint b2 = (hi16 >> 8u) & 0xffu;
    uint b3 = hi16 & 0xffu;
    uint b4 = (lo32 >> 24u) & 0xffu;
    uint b5 = (lo32 >> 16u) & 0xffu;
    uint b6 = (lo32 >> 8u) & 0xffu;
    uint b7 = lo32 & 0xffu;
    return uint2(pack4(b0, b1, b2, b3), pack4(b4, b5, b6, b7));
}

int etc2_subblock_fit(int pr[16], int pg[16], int pb[16], int pa[16], int coords[8],
                      int base_r, int base_g, int base_b, bool punchthrough,
                      out uint out_cw, out uint out_code[8])
{
    static const int k_etc1_mod[8][4] = {
        {   2,    8,   -2,   -8 },
        {   5,   17,   -5,  -17 },
        {   9,   29,   -9,  -29 },
        {  13,   42,  -13,  -42 },
        {  18,   60,  -18,  -60 },
        {  24,   80,  -24,  -80 },
        {  33,  106,  -33, -106 },
        {  47,  183,  -47, -183 },
    };
    static const int k_punch_mod[8][4] = {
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
    uint best_cw = 0u;
    for (int z = 0; z < 8; ++z) out_code[z] = 0u;

    [loop]
    for (int cw = 0; cw < 8; ++cw)
    {
        int cand_r[4], cand_g[4], cand_b[4];
        for (int k = 0; k < 4; ++k)
        {
            int m = punchthrough ? k_punch_mod[cw][k] : k_etc1_mod[cw][k];
            cand_r[k] = clamp_i(base_r + m, 0, 255);
            cand_g[k] = clamp_i(base_g + m, 0, 255);
            cand_b[k] = clamp_i(base_b + m, 0, 255);
        }
        int err = 0;
        uint codes[8];
        for (int i = 0; i < 8; ++i)
        {
            int ci = coords[i];
            if (punchthrough && pa[ci] < 128)
            {
                codes[i] = 2u;
                continue;
            }
            uint bk = 0u;
            int be = 0x7fffffff;
            for (int k = 0; k < 4; ++k)
            {
                if (punchthrough && k == 2) continue;
                int dr = pr[ci] - cand_r[k];
                int dg = pg[ci] - cand_g[k];
                int db = pb[ci] - cand_b[k];
                int d2 = dr * dr + dg * dg + db * db;
                if (d2 < be) { be = d2; bk = uint(k); }
            }
            codes[i] = bk;
            err += be;
            if (err >= best_err) break;
        }
        if (err < best_err)
        {
            best_err = err;
            best_cw = uint(cw);
            for (int i = 0; i < 8; ++i) out_code[i] = codes[i];
        }
    }
    out_cw = best_cw;
    return best_err;
}

uint2 encode_etc2_rgb_block(int pr[16], int pg[16], int pb[16], int pa[16], bool allow_punchthrough)
{
    bool has_alpha0 = false;
    if (allow_punchthrough)
    {
        for (int i = 0; i < 16; ++i)
            if (pa[i] < 128) { has_alpha0 = true; break; }
    }

    static const int k_sub0[2][8] = {
        { 0, 4, 8, 12, 1, 5, 9, 13 },
        { 0, 1, 2, 3, 4, 5, 6, 7 },
    };
    static const int k_sub1[2][8] = {
        { 2, 6, 10, 14, 3, 7, 11, 15 },
        { 8, 9, 10, 11, 12, 13, 14, 15 },
    };

    int best_err = 0x7fffffff;
    uint2 best_out = uint2(0u, 0u);

    [loop]
    for (int flip = 0; flip < 2; ++flip)
    {
        int s0[8], s1[8];
        for (int i = 0; i < 8; ++i) { s0[i] = k_sub0[flip][i]; s1[i] = k_sub1[flip][i]; }

        int avg0_r = 0, avg0_g = 0, avg0_b = 0, cnt0 = 0;
        int avg1_r = 0, avg1_g = 0, avg1_b = 0, cnt1 = 0;
        for (int i = 0; i < 8; ++i)
        {
            int i0 = s0[i];
            if (!(has_alpha0 && pa[i0] < 128))
            {
                avg0_r += pr[i0]; avg0_g += pg[i0]; avg0_b += pb[i0]; ++cnt0;
            }
            int i1 = s1[i];
            if (!(has_alpha0 && pa[i1] < 128))
            {
                avg1_r += pr[i1]; avg1_g += pg[i1]; avg1_b += pb[i1]; ++cnt1;
            }
        }
        if (cnt0 > 0)
        {
            avg0_r = (avg0_r + (cnt0 >> 1)) / cnt0;
            avg0_g = (avg0_g + (cnt0 >> 1)) / cnt0;
            avg0_b = (avg0_b + (cnt0 >> 1)) / cnt0;
        }
        if (cnt1 > 0)
        {
            avg1_r = (avg1_r + (cnt1 >> 1)) / cnt1;
            avg1_g = (avg1_g + (cnt1 >> 1)) / cnt1;
            avg1_b = (avg1_b + (cnt1 >> 1)) / cnt1;
        }

        int r0_5 = (avg0_r * 31 + 127) / 255;
        int g0_5 = (avg0_g * 31 + 127) / 255;
        int b0_5 = (avg0_b * 31 + 127) / 255;
        int r1_5 = (avg1_r * 31 + 127) / 255;
        int g1_5 = (avg1_g * 31 + 127) / 255;
        int b1_5 = (avg1_b * 31 + 127) / 255;
        int dr = r1_5 - r0_5, dg = g1_5 - g0_5, db = b1_5 - b0_5;
        bool can_diff = (dr >= -4 && dr <= 3 && dg >= -4 && dg <= 3 && db >= -4 && db <= 3);
        bool use_diff = allow_punchthrough || can_diff;

        int b0_r, b0_g, b0_b, b1_r, b1_g, b1_b;
        uint hdr0, hdr1, hdr2;
        if (use_diff)
        {
            dr = clamp_i(dr, -4, 3);
            dg = clamp_i(dg, -4, 3);
            db = clamp_i(db, -4, 3);
            if (r0_5 + dr < 0) dr = -r0_5; else if (r0_5 + dr > 31) dr = 31 - r0_5;
            if (g0_5 + dg < 0) dg = -g0_5; else if (g0_5 + dg > 31) dg = 31 - g0_5;
            if (b0_5 + db < 0) db = -b0_5; else if (b0_5 + db > 31) db = 31 - b0_5;
            r1_5 = r0_5 + dr; g1_5 = g0_5 + dg; b1_5 = b0_5 + db;
            b0_r = (r0_5 << 3) | (r0_5 >> 2); b0_g = (g0_5 << 3) | (g0_5 >> 2); b0_b = (b0_5 << 3) | (b0_5 >> 2);
            b1_r = (r1_5 << 3) | (r1_5 >> 2); b1_g = (g1_5 << 3) | (g1_5 >> 2); b1_b = (b1_5 << 3) | (b1_5 >> 2);
            hdr0 = (uint(r0_5) << 3u) | (uint(dr) & 7u);
            hdr1 = (uint(g0_5) << 3u) | (uint(dg) & 7u);
            hdr2 = (uint(b0_5) << 3u) | (uint(db) & 7u);
        }
        else
        {
            int r0_4 = (avg0_r * 15 + 127) / 255, r1_4 = (avg1_r * 15 + 127) / 255;
            int g0_4 = (avg0_g * 15 + 127) / 255, g1_4 = (avg1_g * 15 + 127) / 255;
            int b0_4 = (avg0_b * 15 + 127) / 255, b1_4 = (avg1_b * 15 + 127) / 255;
            b0_r = (r0_4 << 4) | r0_4; b0_g = (g0_4 << 4) | g0_4; b0_b = (b0_4 << 4) | b0_4;
            b1_r = (r1_4 << 4) | r1_4; b1_g = (g1_4 << 4) | g1_4; b1_b = (b1_4 << 4) | b1_4;
            hdr0 = (uint(r0_4) << 4u) | uint(r1_4);
            hdr1 = (uint(g0_4) << 4u) | uint(g1_4);
            hdr2 = (uint(b0_4) << 4u) | uint(b1_4);
        }

        uint cw0 = 0u, cw1 = 0u, c0[8], c1[8];
        int err = etc2_subblock_fit(pr, pg, pb, pa, s0, b0_r, b0_g, b0_b, has_alpha0, cw0, c0) +
                  etc2_subblock_fit(pr, pg, pb, pa, s1, b1_r, b1_g, b1_b, has_alpha0, cw1, c1);
        if (err < best_err)
        {
            best_err = err;
            uint bit33 = allow_punchthrough ? (has_alpha0 ? 0u : 1u) : (use_diff ? 1u : 0u);
            uint hdr3 = ((cw0 & 7u) << 5u) | ((cw1 & 7u) << 2u) | (bit33 << 1u) | uint(flip);
            uint msb = 0u, lsb = 0u;
            for (int i = 0; i < 8; ++i)
            {
                int idx0 = s0[i], p0 = (idx0 & 3) * 4 + (idx0 >> 2);
                int idx1 = s1[i], p1 = (idx1 & 3) * 4 + (idx1 >> 2);
                msb |= (((c0[i] >> 1u) & 1u) << uint(p0)) | (((c1[i] >> 1u) & 1u) << uint(p1));
                lsb |= ((c0[i] & 1u) << uint(p0)) | ((c1[i] & 1u) << uint(p1));
            }
            best_out = uint2(pack4(hdr0, hdr1, hdr2, hdr3),
                             pack4((msb >> 8u) & 0xffu, msb & 0xffu, (lsb >> 8u) & 0xffu, lsb & 0xffu));
        }
    }
    return best_out;
}

[numthreads(64, 1, 1)]
void main(uint3 tid : SV_DispatchThreadID)
{
    uint idx = tid.x;
    if (idx >= pc.block_count)
        return;

    uint mode = pc.mode;
    bool has_rgb = (mode <= 3u);
    bool is_16b = (mode == 2u || mode == 3u || mode >= 6u);
    uint4 raw = is_16b
        ? src_blocks.Load4(pc.src_offset + idx * 16u)
        : uint4(src_blocks.Load2(pc.src_offset + idx * 8u), 0u, 0u);

    uint2 out_lo = uint2(0u, 0u);
    uint2 out_hi = uint2(0u, 0u);

    if (has_rgb)
    {
        uint color_w0 = is_16b ? raw.z : raw.x;
        uint color_w1 = is_16b ? raw.w : raw.y;
        bool is_bc1 = (mode <= 1u);
        bool punch = (mode == 1u);
        int pr[16], pg[16], pb[16], pa[16];
        decode_bc_color(color_w0, color_w1, is_bc1, punch, pr, pg, pb, pa);
        uint2 rgb_blk = encode_etc2_rgb_block(pr, pg, pb, pa, punch);
        if (is_bc1) out_lo = rgb_blk;
        else        out_hi = rgb_blk;
    }

    if (mode >= 2u)
    {
        bool is_signed = (mode == 5u || mode == 7u);
        uint eac_count = (mode >= 6u) ? 2u : 1u;
        [loop]
        for (uint ch = 0u; ch < eac_count; ++ch)
        {
            int vals[16];
            if (mode == 2u)
            {
                for (int i = 0; i < 8; ++i)
                {
                    vals[i]     = int(17u * ((raw.x >> uint(i * 4)) & 15u));
                    vals[8 + i] = int(17u * ((raw.y >> uint(i * 4)) & 15u));
                }
            }
            else
            {
                uint cw0 = (ch == 0u) ? raw.x : raw.z;
                uint cw1 = (ch == 0u) ? raw.y : raw.w;
                decode_bc_channel(cw0, cw1, is_signed, vals);
            }
            uint2 eac_blk = encode_eac_block(vals, is_signed);
            if (ch == 0u) out_lo = eac_blk;
            else          out_hi = eac_blk;
        }
    }

    if (is_16b)
        dst_blocks.Store4(pc.dst_offset + idx * 16u, uint4(out_lo.x, out_lo.y, out_hi.x, out_hi.y));
    else
        dst_blocks.Store2(pc.dst_offset + idx * 8u, out_lo);
}
