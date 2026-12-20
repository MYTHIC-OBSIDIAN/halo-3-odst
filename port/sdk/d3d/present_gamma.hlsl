// port/sdk/d3d/present_gamma.hlsl: Single-pass fullscreen graphics shader that applies Xenos
// display gamma (PWL / table / fused 7e3), hardware bilinear scaling, and Android preTransform
// rotation directly into the Vulkan swapchain color attachment (eliminating the intermediate
// display RT, vkCmdClearColorImage, vkCmdBlitImage, and Android SurfaceFlinger GPU rotation).
//
// Built into present_gamma_spirv.h (do not edit that file by hand):
//   dxc -spirv -T vs_6_0 -E vs_main -fspv-target-env=vulkan1.1 -O3 port/sdk/d3d/present_gamma.hlsl -Fo vs.spv
//   dxc -spirv -T ps_6_0 -E ps_main -fspv-target-env=vulkan1.1 -O3 port/sdk/d3d/present_gamma.hlsl -Fo ps.spv

[[vk::binding(0, 0)]] Texture2D<float4> source : register(t0);
[[vk::binding(1, 0)]] SamplerState linear_sampler : register(s0);
[[vk::binding(2, 0)]] cbuffer ramp : register(b0)
{
    uint4 header; // .x: 1=ramp, 2=PWL, 0=none; .y: 1=fused_7e3 (linear float16 input); .z: 1=packed_7e3_codewords
    uint4 table[256];
};

struct s_present_push
{
    uint rot_mode; // 0=identity, 1=rotate90, 2=rotate180, 3=rotate270
    uint src_w;
    uint src_h;
    uint packed_7e3;
};
[[vk::push_constant]] ConstantBuffer<s_present_push> pc;

struct s_vs_out
{
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

s_vs_out vs_main(uint vid : SV_VertexID)
{
    // Fullscreen triangle covering [0..1] in UV and [-1..1] in clip space
    float2 base_uv = float2((vid << 1) & 2, vid & 2);
    s_vs_out o;
    o.pos = float4(base_uv * 2.0f - 1.0f, 0.0f, 1.0f);
    // Pre-rotate UVs to match VkSurfaceTransformFlagBitsKHR::currentTransform:
    // ROTATE_90 rotates display content 90 deg CW -> (u, v) = (sy, 1 - sx).
    // ROTATE_270 rotates display content 270 deg CW -> (u, v) = (1 - sy, sx).
    if (pc.rot_mode == 1u)
        o.uv = float2(base_uv.y, 1.0f - base_uv.x);
    else if (pc.rot_mode == 2u)
        o.uv = float2(1.0f - base_uv.x, 1.0f - base_uv.y);
    else if (pc.rot_mode == 3u)
        o.uv = float2(1.0f - base_uv.y, base_uv.x);
    else
        o.uv = base_uv;
    return o;
}

uint float_to_7e3(float value)
{
    const float clamped = min(max(value, 0.0f), 31.875f);
    uint bits = asuint(clamped);
    if (bits < 0x3e800000u)
    {
        const uint shift = min(125u - (bits >> 23), 24u);
        bits = ((bits & 0x7fffffu) | 0x800000u) >> shift;
    }
    else
    {
        bits -= 124u << 23;
    }
    return ((bits + 0x7fffu + ((bits >> 16) & 1u)) >> 16) & 0x3ffu;
}

float apply_pwl(uint input, uint segment)
{
    const uint base = (segment & 0xffffu) >> 6;
    const uint delta = segment >> 22;
    return saturate((float(base) + float((input & 7u) * delta) * (1.0f / 8.0f)) * (1.0f / 1023.0f));
}

float apply_table(uint word)
{
    return float(word >> 6) * (1.0f / 1023.0f);
}

float3 apply_gamma(float3 raw)
{
    float3 output;
    if (header.y != 0u)
    {
        const uint3 input = uint3(float_to_7e3(raw.r), float_to_7e3(raw.g), float_to_7e3(raw.b));
        if (header.x == 2u)
        {
            output.r = apply_pwl(input.r, table[input.r >> 3].x);
            output.g = apply_pwl(input.g, table[input.g >> 3].y);
            output.b = apply_pwl(input.b, table[input.b >> 3].z);
        }
        else if (header.x == 1u)
        {
            const uint3 idx = uint3(float3(input) * (255.0f / 1023.0f) + 0.5f);
            output.r = apply_table(table[idx.r].x);
            output.g = apply_table(table[idx.g].y);
            output.b = apply_table(table[idx.b].z);
        }
        else
        {
            output = float3(input) * (1.0f / 1023.0f);
        }
    }
    else
    {
        const float3 color = saturate(raw);
        if (header.x == 2u)
        {
            const uint3 input = uint3(color * 1023.0f + 0.5f);
            output.r = apply_pwl(input.r, table[input.r >> 3].x);
            output.g = apply_pwl(input.g, table[input.g >> 3].y);
            output.b = apply_pwl(input.b, table[input.b >> 3].z);
        }
        else if (header.x == 1u)
        {
            const uint3 input = uint3(color * 255.0f + 0.5f);
            output.r = apply_table(table[input.r].x);
            output.g = apply_table(table[input.g].y);
            output.b = apply_table(table[input.b].z);
        }
        else
        {
            output = color;
        }
    }
    return output;
}

float4 ps_main(s_vs_out inp) : SV_Target0
{
    if (pc.packed_7e3 != 0u)
    {
        // Non-linear packed 7e3 codewords in A2B10G10R10: decode before bilinear interpolation.
        float2 p = inp.uv * float2(pc.src_w, pc.src_h) - 0.5f;
        int2 p0 = int2(floor(p));
        float2 f = frac(p);
        int2 max_p = int2(int(pc.src_w) - 1, int(pc.src_h) - 1);
        int2 c00 = clamp(p0, int2(0, 0), max_p);
        int2 c10 = clamp(p0 + int2(1, 0), int2(0, 0), max_p);
        int2 c01 = clamp(p0 + int2(0, 1), int2(0, 0), max_p);
        int2 c11 = clamp(p0 + int2(1, 1), int2(0, 0), max_p);
        float3 g00 = apply_gamma(source.Load(int3(c00, 0)).rgb);
        float3 g10 = apply_gamma(source.Load(int3(c10, 0)).rgb);
        float3 g01 = apply_gamma(source.Load(int3(c01, 0)).rgb);
        float3 g11 = apply_gamma(source.Load(int3(c11, 0)).rgb);
        float3 top = lerp(g00, g10, f.x);
        float3 bot = lerp(g01, g11, f.x);
        return float4(lerp(top, bot, f.y), 1.0f);
    }
    float3 raw = source.SampleLevel(linear_sampler, inp.uv, 0.0f).rgb;
    return float4(apply_gamma(raw), 1.0f);
}
