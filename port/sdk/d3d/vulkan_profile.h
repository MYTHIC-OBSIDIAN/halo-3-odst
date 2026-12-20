// Vulkan types come from vulkan_mini.h in the renderer and the NDK in the launcher.
#pragma once
#include "../../shaders/xenos_spirv_abi.h"

struct s_device_features {
    VkPhysicalDeviceFeatures2 features;
    VkPhysicalDeviceVulkan11Features vulkan11;
    VkPhysicalDeviceVulkan12Features vulkan12;
    VkPhysicalDeviceVulkan13Features vulkan13;
    VkPhysicalDeviceScalarBlockLayoutFeatures scalar_block_layout;
    VkPhysicalDeviceDynamicRenderingFeatures dynamic_rendering;
    VkPhysicalDeviceSynchronization2Features sync2;
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote;
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT eds1;
    VkPhysicalDeviceExtendedDynamicState2FeaturesEXT eds2;
    VkPhysicalDeviceBufferDeviceAddressFeatures bda;
};
inline void **chain_features_for_version(s_device_features *f, uint32_t api_version,
                                         bool has_scalar = false, bool has_dyn_render = false,
                                         bool has_sync2 = false, bool has_demote = false,
                                         bool has_eds1 = false, bool has_eds2 = false,
                                         bool has_bda = false)
{
    *f = {};
    f->features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    void **tail = &f->features.pNext;
    auto link = [&](auto &s, VkStructureType type) {
        s.sType = type;
        *tail = &s;
        tail = &s.pNext;
    };
    if (api_version >= VK_API_VERSION_1_2) {
        link(f->vulkan11, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
        link(f->vulkan12, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
    } else {
        if (has_scalar) link(f->scalar_block_layout, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SCALAR_BLOCK_LAYOUT_FEATURES);
        if (has_bda) link(f->bda, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES);
    }
    if (api_version >= VK_API_VERSION_1_3) {
        link(f->vulkan13, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES);
    } else {
        if (has_dyn_render) link(f->dynamic_rendering, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES);
        if (has_sync2) link(f->sync2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES);
        if (has_demote) link(f->demote, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES);
        if (has_eds1) link(f->eds1, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT);
        if (has_eds2) link(f->eds2, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_2_FEATURES_EXT);
    }
    return tail;
}
inline void chain_features(s_device_features *f)
{
    chain_features_for_version(f, VK_API_VERSION_1_3);
}
inline void normalize_features(s_device_features *f, uint32_t api_version)
{
    if (api_version < VK_API_VERSION_1_2) {
        f->vulkan12.scalarBlockLayout = f->scalar_block_layout.scalarBlockLayout;
        f->vulkan12.bufferDeviceAddress = f->bda.bufferDeviceAddress;
    }
    if (api_version < VK_API_VERSION_1_3) {
        f->vulkan13.dynamicRendering = f->dynamic_rendering.dynamicRendering;
        f->vulkan13.synchronization2 = f->sync2.synchronization2;
        f->vulkan13.shaderDemoteToHelperInvocation = f->demote.shaderDemoteToHelperInvocation;
    }
}

namespace vulkan_profile
{
inline bool graphics_compute(const VkQueueFamilyProperties &q)
{
    const uint32_t flags = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
    return q.queueCount && (q.queueFlags & flags) == flags;
}

inline VkFormat depth_format(VkPhysicalDevice gpu, PFN_vkGetPhysicalDeviceFormatProperties query)
{
    const VkFormat candidates[] = {VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
    const uint32_t required = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
    for (auto format : candidates) {
        VkFormatProperties p;
        query(gpu, format, &p);
        if ((p.optimalTilingFeatures & required) == required) return format;
    }
    return VK_FORMAT_UNDEFINED;
}

inline const char *format_requirement(VkPhysicalDevice gpu, PFN_vkGetPhysicalDeviceFormatProperties query)
{
    if (!depth_format(gpu, query)) return "a sampled D32/S8 or D24/S8 depth attachment";
    constexpr uint32_t color = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT |
                               VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
    struct RequiredFormat {
        VkFormat format;
        uint32_t features;
        const char *description;
    };
    const RequiredFormat formats[] = {
        {VK_FORMAT_B8G8R8A8_UNORM, color, "a filterable and blendable BGRA8 back buffer"},
        {VK_FORMAT_R8G8B8A8_UNORM, color | VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT,
         "a filterable RGBA8 color and storage image"},
        {VK_FORMAT_R16G16B16A16_SFLOAT, color | VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT,
         "a filterable RGBA16F color and storage image"},
    };
    for (const auto &format : formats) {
        VkFormatProperties p = {};
        query(gpu, format.format, &p);
        if ((p.optimalTilingFeatures & format.features) != format.features) return format.description;
    }
    return nullptr;
}

inline const char *abi5_requirement(const VkPhysicalDeviceLimits &l)
{
    constexpr unsigned samplers = 6 * XE_SAMPLER_VARIANT_STRIDE, images = XE_BINDING_SAMPLER;
    constexpr unsigned blocks = XE_BINDING_VERTEX_FETCH + 1;
    if (l.maxPerStageDescriptorSamplers < samplers || l.maxDescriptorSetSamplers < samplers)
        return "192 sampler descriptors for Original shaders";
    if (l.maxPerStageDescriptorSampledImages < images || l.maxDescriptorSetSampledImages < images)
        return "128 sampled-image descriptors for Original shaders";
    if (l.maxPerStageDescriptorUniformBuffers < blocks || l.maxDescriptorSetUniformBuffersDynamic < blocks)
        return "6 dynamic uniform buffers for Original shaders";
    return nullptr;
}

inline const char *abi6_requirement(const s_device_features &f, const VkPhysicalDeviceLimits &l,
                                    const VkPhysicalDeviceDescriptorIndexingProperties &d)
{
    const auto &v = f.vulkan12;
    if (!f.features.features.shaderSampledImageArrayDynamicIndexing) return "shaderSampledImageArrayDynamicIndexing";
    if (!v.runtimeDescriptorArray) return "runtimeDescriptorArray";
    if (!v.descriptorBindingSampledImageUpdateAfterBind) return "descriptorBindingSampledImageUpdateAfterBind";
    if (!v.descriptorBindingPartiallyBound) return "descriptorBindingPartiallyBound";
    if (!v.descriptorBindingUpdateUnusedWhilePending) return "descriptorBindingUpdateUnusedWhilePending";
    if (d.maxDescriptorSetUpdateAfterBindSampledImages < XE_V6_IMAGES ||
        d.maxPerStageDescriptorUpdateAfterBindSampledImages < XE_V6_IMAGES)
        return "6144 update-after-bind sampled images";
    if (d.maxDescriptorSetUpdateAfterBindSamplers < XE_V6_SAMPLERS ||
        d.maxPerStageDescriptorUpdateAfterBindSamplers < XE_V6_SAMPLERS)
        return "2048 update-after-bind samplers";
    if (d.maxPerStageUpdateAfterBindResources < XE_V6_IMAGES + 8) return "6152 update-after-bind stage resources";
    if (d.maxUpdateAfterBindDescriptorsInAllPools < XE_V6_IMAGES + XE_V6_SAMPLERS)
        return "8192 update-after-bind pool descriptors";
    if (l.maxDescriptorSetUniformBuffersDynamic < 4 || l.maxPerStageDescriptorUniformBuffers < 4)
        return "4 dynamic uniform buffers";
    if (l.maxPushConstantsSize < sizeof(xe_push_v6)) return "32 bytes of push constants";
    return nullptr;
}

// 0 checks the generic backend, 2 the reflected Performance pack, and 5/6 the Original ABI.
constexpr unsigned performance = 2;
inline const char *requirement(const s_device_features &f, const VkPhysicalDeviceLimits &l,
                               const VkPhysicalDeviceDescriptorIndexingProperties &d, uint32_t abi,
                               uint32_t api_version = VK_API_VERSION_1_3)
{
    if (!f.vulkan12.scalarBlockLayout) return "scalar block layout (VK_EXT_scalar_block_layout)";
    if (l.maxBoundDescriptorSets < 2) return "two descriptor sets";
    if (!abi) return nullptr;
    if (abi == performance) {
        // Compacted cleanroom varyings occupy locations 0..15 (<= 64 components, the Vulkan 1.0/1.1 spec minimum).
        if (l.maxVertexOutputComponents < 64 || l.maxFragmentInputComponents < 64)
            return "64 vertex output and fragment input components for Performance shaders";
        if (l.maxPerStageDescriptorSampledImages < 17) return "17 sampled images per Performance shader stage";
        return nullptr;
    }
    if (api_version < VK_API_VERSION_1_3) return "Vulkan 1.3 for Original shaders";
    if (!f.features.features.shaderClipDistance) return "hardware clip distances (shaderClipDistance)";
    if (!f.vulkan12.bufferDeviceAddress) return "buffer device addresses (bufferDeviceAddress)";
    return abi == XE_ABI_VERSION_BINDLESS ? abi6_requirement(f, l, d) : abi5_requirement(l);
}

inline bool source_table_limits(const VkPhysicalDeviceLimits &l, const VkPhysicalDeviceDescriptorIndexingProperties &d,
                                unsigned n, unsigned push_bytes, unsigned pool_descriptors)
{
    return l.maxPushConstantsSize >= push_bytes && l.maxBoundDescriptorSets >= 2 &&
           l.maxPerStageDescriptorSampledImages >= n && l.maxPerStageDescriptorSamplers >= n &&
           d.maxPerStageDescriptorUpdateAfterBindUniformBuffers >= n &&
           d.maxPerStageDescriptorUpdateAfterBindSamplers >= n &&
           d.maxPerStageDescriptorUpdateAfterBindSampledImages >= n &&
           d.maxPerStageUpdateAfterBindResources >= 2 * n + 4 &&
           d.maxDescriptorSetUpdateAfterBindUniformBuffers >= 2 * n &&
           d.maxDescriptorSetUpdateAfterBindSamplers >= 2 * n &&
           d.maxDescriptorSetUpdateAfterBindSampledImages >= 2 * n &&
           d.maxUpdateAfterBindDescriptorsInAllPools >= pool_descriptors;
}
} // namespace vulkan_profile
