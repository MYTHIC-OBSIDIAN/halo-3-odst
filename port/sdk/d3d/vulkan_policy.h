// port/sdk/d3d/vulkan_policy.h: single source of truth for Vulkan feature & optimization policy.
//
// Centralizes the portable "baseline" profile (Android, Intel/AMD integrated GPUs, virtual/CPU
// GPUs, and Vulkan < 1.3 drivers) versus desktop discrete "performance" fast paths so platform
// defaults, device-tier rules, vendor guards, and explicit environment overrides are resolved in
// one auditable, unit-testable place instead of scattered #ifdef __ANDROID__ or deviceType checks.
#pragma once

#include <stddef.h>
#include <stdint.h>

enum e_vulkan_profile : uint32_t {
    k_vulkan_profile_auto = 0u,        // Discrete Vulkan 1.3+ desktop -> performance; Android / iGPU / virtual / CPU / <1.3 -> baseline
    k_vulkan_profile_baseline = 1u,    // Portable, uniform, robust contract across all Vulkan 1.1+ GPUs
    k_vulkan_profile_performance = 2u, // Desktop discrete fast paths (source tables, fast-link GPL, EDS3)
};

namespace vulkan_policy
{

// Matches VkPhysicalDeviceType numeric values so vulkan_policy.h stays header-independent.
constexpr uint32_t k_device_other = 0u;
constexpr uint32_t k_device_integrated = 1u;
constexpr uint32_t k_device_discrete = 2u;
constexpr uint32_t k_device_virtual = 3u;
constexpr uint32_t k_device_cpu = 4u;

constexpr uint32_t k_api_version_1_3 = (1u << 22) | (3u << 12);
constexpr uint64_t k_discrete_3frame_min_vram = 6144ull << 20;

inline bool str_eq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

inline uint32_t parse_profile_name(const char *value)
{
    if (!value || !*value)
        return k_vulkan_profile_auto;
    if (str_eq(value, "baseline") || str_eq(value, "safe") || str_eq(value, "portable") ||
        str_eq(value, "mobile") || str_eq(value, "igpu") || str_eq(value, "1"))
        return k_vulkan_profile_baseline;
    if (str_eq(value, "performance") || str_eq(value, "desktop") || str_eq(value, "fast") ||
        str_eq(value, "2"))
        return k_vulkan_profile_performance;
    return k_vulkan_profile_auto;
}

inline const char *profile_name(uint32_t profile)
{
    return profile == k_vulkan_profile_baseline ? "baseline" : "performance";
}

// Tri-state overrides: -1 = inherit from resolved profile, 0 = force off, 1 = force on.
struct s_overrides {
    uint32_t profile = k_vulkan_profile_auto; // ODST_VULKAN_PROFILE
    int32_t force_vulkan_1_1 = -1;            // ODST_VULKAN_FORCE_1_1
    uint32_t frames_in_flight = 0;            // ODST_FRAMES_IN_FLIGHT (2..4, 0 = unset)
    int32_t async_submit = -1;                // ODST_VULKAN_ASYNC_SUBMIT
    int32_t source_tables = -1;               // ODST_VULKAN_SOURCE_TABLES
    int32_t pipeline_library = -1;            // ODST_PIPELINE_LIBRARY
    int32_t dynamic_blend = -1;               // ODST_VULKAN_DYNAMIC_BLEND
    int32_t robust_image_access = -1;         // ODST_VULKAN_ROBUST_IMAGE
    int32_t gfx_rt_helpers = -1;              // ODST_VULKAN_RT_GFX
    int32_t swapchain_pre_transform = -1;     // ODST_VULKAN_PRE_TRANSFORM
    int32_t no_bc = 0;                        // ODST_VULKAN_NO_BC
    int32_t gpu_etc2 = -1;                    // ODST_VULKAN_GPU_ETC2
    int32_t cpu_etc2 = 0;                     // ODST_VULKAN_CPU_ETC2
    int32_t no_etc2 = 0;                      // ODST_VULKAN_NO_ETC2
    int32_t no_clip_distance = 0;             // ODST_VULKAN_NO_CLIP_DISTANCE
    int32_t no_10bit_snorm = 0;               // ODST_VULKAN_NO_10BIT_SNORM
};

struct s_context {
    bool is_android = false;
    bool compile_only = false;
    bool validation = false;
    bool is_qualcomm = false;
    bool is_powervr = false;
    bool has_known_device = false;             // true once physical device properties/memory are known
    uint32_t device_type = k_device_discrete;  // VkPhysicalDeviceType
    uint32_t api_version = k_api_version_1_3;  // VkPhysicalDeviceProperties::apiVersion
    uint64_t device_local_bytes = 0;           // total DEVICE_LOCAL heap bytes (0 if unknown)
    uint32_t info_frames_in_flight = 0;        // s_vulkan_backend_create_info::frames_in_flight (0 = default)
    uint32_t max_frames = 4;
    uint32_t desktop_source_page_size = 8192;
};

struct s_policy {
    uint32_t profile;
    bool force_vulkan_1_1;
    uint32_t frames_in_flight;
    bool async_submit;
    bool source_tables;
    uint32_t source_table_max_page;
    bool pipeline_library;
    bool pipeline_library_require_fast_link;
    bool dynamic_blend;
    bool robust_image_access;
    bool load_store_op_none;
    bool gfx_rt_helpers;
    bool swapchain_pre_transform;
    bool prealloc_staging_rings;
    bool allow_bc;
    bool allow_gpu_etc2;
    bool allow_cpu_etc2;
    bool allow_clip_distance;
    bool allow_10bit_snorm_vertex;
    bool enable_shader_float16;
    bool narrow_attachment_barriers;
};

inline bool apply_override(bool default_value, int32_t override_value)
{
    return override_value < 0 ? default_value : (override_value != 0);
}

inline s_policy resolve(const s_context &ctx, const s_overrides &ov)
{
    s_policy p = {};
    p.force_vulkan_1_1 = (ov.force_vulkan_1_1 > 0);

    const bool is_discrete = (ctx.device_type == k_device_discrete);
    const bool is_modern_api = !p.force_vulkan_1_1 && (ctx.api_version >= k_api_version_1_3);
    const bool auto_baseline = ctx.is_android || (ctx.has_known_device && (!is_discrete || !is_modern_api));

    if (ov.profile == k_vulkan_profile_baseline || ov.profile == k_vulkan_profile_performance)
        p.profile = ov.profile;
    else
        p.profile = auto_baseline ? k_vulkan_profile_baseline : k_vulkan_profile_performance;

    const bool baseline = (p.profile == k_vulkan_profile_baseline);
    p.async_submit = apply_override(!ctx.validation, ov.async_submit);

    // Baseline, non-discrete GPUs (Intel/AMD iGPUs, Android, virtual, CPU), and <6 GiB VRAM GPUs default
    // to 2 frame slots to cap pinned staging rings and swapchain memory. High-VRAM discrete desktop GPUs
    // use 3 slots in performance mode when async submission overlaps record -> submit -> GPU.
    const bool high_vram_discrete =
        !baseline && !ctx.is_android && (!ctx.has_known_device ||
        (is_discrete && (ctx.device_local_bytes == 0 || ctx.device_local_bytes >= k_discrete_3frame_min_vram)));
    const uint32_t default_frames = (high_vram_discrete && !ctx.compile_only && p.async_submit) ? 3u : 2u;
    uint32_t frames = ctx.info_frames_in_flight != 0 ? ctx.info_frames_in_flight : default_frames;
    if (ov.frames_in_flight >= 2u && ov.frames_in_flight <= ctx.max_frames)
        frames = ov.frames_in_flight;
    if (frames == 0u)
        frames = 2u;
    if (frames > ctx.max_frames)
        frames = ctx.max_frames;
    p.frames_in_flight = frames;

    // Baseline stays on reflected descriptor sets, monolithic prewarmed pipelines, and static blend state
    // so every integrated and mobile Vulkan driver (Intel UHD/Iris Xe, AMD Vega/RDNA APU, Adreno, Mali,
    // PowerVR, Xclipse, llvmpipe) executes one uniform, predictable path.
    p.source_tables = apply_override(!baseline, ov.source_tables);
    p.source_table_max_page = (baseline || ctx.is_android || (ctx.has_known_device && !is_discrete))
                                  ? 2048u
                                  : ctx.desktop_source_page_size;
    p.pipeline_library = apply_override(!baseline, ov.pipeline_library);
    // Require fast linking unless the user explicitly forced ODST_PIPELINE_LIBRARY=1.
    p.pipeline_library_require_fast_link = (ov.pipeline_library <= 0);
    p.dynamic_blend = apply_override(!baseline && !ctx.is_qualcomm && !ctx.is_powervr, ov.dynamic_blend);

    // WebGPU-grade memory safety: keep robustImageAccess on by default across all profiles/GPUs.
    p.robust_image_access = apply_override(true, ov.robust_image_access);

    // Core TBDR/DCC bandwidth wins that work uniformly across Vulkan 1.3+ drivers (disabled under force_vulkan_1_1).
    p.load_store_op_none = !p.force_vulkan_1_1;
    p.gfx_rt_helpers = apply_override(!p.force_vulkan_1_1, ov.gfx_rt_helpers);
    p.swapchain_pre_transform = apply_override(ctx.is_android && !p.force_vulkan_1_1, ov.swapchain_pre_transform);

    // Only pre-allocate per-frame staging rings up front on high-VRAM discrete desktop GPUs;
    // Android and integrated GPUs allocate lazily on demand.
    p.prealloc_staging_rings =
        !baseline && !ctx.is_android && !ctx.compile_only && is_discrete &&
        ctx.device_local_bytes >= (4096ull << 20);

    // Texture & vertex format capability gates.
    p.allow_bc = (ov.no_bc == 0);
    // GPU-compute BC1-BC5 -> ETC2/EAC transcoding runs in <0.1 ms on GPU with zero CPU hitch;
    // keep CPU ETC2 opt-in only (ODST_VULKAN_CPU_ETC2=1), and ODST_VULKAN_NO_ETC2=1 disables both.
    p.allow_gpu_etc2 = apply_override(true, ov.gpu_etc2) && (ov.no_etc2 == 0) && (ov.cpu_etc2 == 0);
    p.allow_cpu_etc2 = (ov.cpu_etc2 != 0) && (ov.no_etc2 == 0);
    p.allow_clip_distance = (ov.no_clip_distance == 0);
    p.allow_10bit_snorm_vertex = (ov.no_10bit_snorm == 0);

    // Cleanroom Performance shaders use 32-bit SPIR-V types with RelaxedPrecision, never Float16 capability.
    p.enable_shader_float16 = false;

    // Never strip VERTEX_SHADER_BIT from COLOR_ATTACHMENT -> SHADER_READ_ONLY barriers: Halo 3: ODST's water
    // vertex shader samples the resolved ripple color target (WT_RIPPLE_HEIGHT in water_vertex.hlsli).
    p.narrow_attachment_barriers = false;

    return p;
}

} // namespace vulkan_policy
