// port/sdk/d3d/rt_helper_gfx.hlsl: Fullscreen graphics equivalents of the color RT helper passes
// (edram_7e3, edram_decode_7e3, pwl_decode, pwl_encode, resolve_scale).
//
// Running these as COLOR_ATTACHMENT passes lets every color render target and resolved color texture drop
// VK_IMAGE_USAGE_STORAGE_BIT and avoid VK_IMAGE_LAYOUT_GENERAL transitions, preserving hardware lossless
// framebuffer compression (ARM Mali AFBC, Qualcomm Adreno UBWC, AMD DCC, NVIDIA delta compression).
//
// Built into rt_helper_gfx_spirv.h via dxc + spirv-opt + spirv-val (--target-env vulkan1.1).

[[vk::binding(0, 0)]] Texture2D<float4> source : register(t0);
[[vk::binding(1, 0)]] cbuffer scale_params : register(b0)
{
    int4 rect;
    float4 scale;
};

#include "pwl_curve.hlsli"

float4 vs_main(uint vid : SV_VertexID) : SV_Position
{
    float2 uv = float2((vid << 1) & 2, vid & 2);
    return float4(uv * 2.0f - 1.0f, 0.0f, 1.0f);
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

float decode_7e3(uint code)
{
    const uint exp = (code >> 7) & 7u;
    const uint mant = code & 0x7fu;
    if (exp == 0u)
        return float(mant) * (1.0f / 512.0f);
    return asfloat(((exp + 124u) << 23) | (mant << 16));
}

float4 ps_7e3(float4 pos : SV_Position) : SV_Target0
{
    const float4 color = source.Load(int3(int2(pos.xy), 0));
    const uint3 encoded = uint3(float_to_7e3(color.r), float_to_7e3(color.g), float_to_7e3(color.b));
    return float4(float3(encoded) / 1023.0f, saturate(color.a));
}

float4 ps_decode_7e3(float4 pos : SV_Position) : SV_Target0
{
    const float4 color = source.Load(int3(int2(pos.xy), 0));
    const uint3 codes = uint3(round(saturate(color.rgb) * 1023.0f)) & 0x3ffu;
    return float4(decode_7e3(codes.r), decode_7e3(codes.g), decode_7e3(codes.b), color.a);
}

float4 ps_pwl_decode(float4 pos : SV_Position) : SV_Target0
{
    float4 color = source.Load(int3(int2(pos.xy), 0));
    color.rgb = float3(pwl_to_linear(color.r), pwl_to_linear(color.g), pwl_to_linear(color.b));
    return color;
}

float4 ps_pwl_encode(float4 pos : SV_Position) : SV_Target0
{
    float4 color = source.Load(int3(int2(pos.xy), 0));
    color.rgb = float3(linear_to_pwl(color.r), linear_to_pwl(color.g), linear_to_pwl(color.b));
    return color;
}

float4 ps_resolve_scale(float4 pos : SV_Position) : SV_Target0
{
    float4 v = source.Load(int3(int2(pos.xy), 0)) * scale.x;
    return scale.y != 0.0f ? clamp(v, scale.z, scale.w) : v;
}
