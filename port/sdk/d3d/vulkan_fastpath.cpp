// port/sdk/d3d/vulkan_fastpath.cpp: Vulkan implementation of the backend-neutral gpu_fastpath.h seam.
// Keeps all Vulkan 1.3 types, command-buffer recording helpers, ABI 6 bindless plumbing, and the cropped depth
// gather compute pass inside the Vulkan backend so vulkan_device.cpp stays 100% backend-neutral.
#include "gpu_fastpath.h"
#include "vulkan_internal.h"
#include "gpu_crt.h"
#include "attachment_load_spirv.h"

static_assert(GPU_FP_MAX_FRAMES == VULKAN_MAX_FRAMES, "GPU_FP_MAX_FRAMES mismatch");
static_assert(sizeof(s_gpu_fp_bindless_token) == sizeof(s_vulkan_bindless_token) &&
              offsetof(s_gpu_fp_bindless_token, slot) == offsetof(s_vulkan_bindless_token, slot) &&
              offsetof(s_gpu_fp_bindless_token, epoch) == offsetof(s_vulkan_bindless_token, epoch),
              "s_gpu_fp_bindless_token layout mismatch");
static_assert(sizeof(s_vulkan_dynamic_state) <= sizeof(s_gpu_fp_dynamic_state::opaque) &&
              alignof(s_vulkan_dynamic_state) <= alignof(s_gpu_fp_dynamic_state),
              "s_gpu_fp_dynamic_state storage too small");

void vulkan_cmd_flush_memexports(s_vulkan_backend *backend);
void vulkan_cmd_dispatch_memexport(s_vulkan_backend *backend, uint32_t groups,
                                   const s_gpu_fp_memexport_range *ranges, uint32_t count);

static inline s_vulkan_backend *vk_of(s_gpu_fastpath *fp)
{
    return reinterpret_cast<s_vulkan_backend *>(fp);
}

static inline const s_vulkan_backend *vk_of(const s_gpu_fastpath *fp)
{
    return reinterpret_cast<const s_vulkan_backend *>(fp);
}

s_gpu_fastpath *gpu_fp_from_device(s_gpu_backend *device)
{
    return reinterpret_cast<s_gpu_fastpath *>(vulkan_gpu_native_backend(device));
}

bool gpu_fp_supports_xenos_abi6(s_gpu_fastpath *fp)
{
    return fp != 0 && vulkan_backend_supports_xenos_abi6(vk_of(fp));
}

bool gpu_fp_dynamic_blend(const s_gpu_fastpath *fp)
{
    return fp != 0 && vk_of(fp)->dynamic_blend;
}

bool gpu_fp_dynamic_rendering(const s_gpu_fastpath *fp)
{
    return fp != 0 && vk_of(fp)->dynamic_rendering != 0;
}

bool gpu_fp_gfx_rt_helpers(const s_gpu_fastpath *fp)
{
    return fp != 0 && vk_of(fp)->gfx_rt_helpers != 0;
}

uint32_t gpu_fp_frame_count(const s_gpu_fastpath *fp)
{
    return vk_of(fp)->frame_count;
}

uint32_t gpu_fp_frame_index(const s_gpu_fastpath *fp)
{
    return vk_of(fp)->frame_index;
}

bool gpu_fp_has_pipeline_cache_payload(const void *data, size_t size)
{
    VkPipelineCacheHeaderVersionOne header;
    if (size < sizeof(header)) return false;
    memcpy(&header, data, sizeof(header));
    return header.headerSize == sizeof(header) && header.headerVersion == VK_PIPELINE_CACHE_HEADER_VERSION_ONE;
}

static bool ensure_source_write_buffers(s_vulkan_frame *frame);
void vulkan_flush_source_writes_frame(s_vulkan_backend *vk, s_vulkan_frame *frame);

void gpu_fp_write_descriptors(s_gpu_fastpath *fp, gpu_bind_group set, const s_gpu_fp_descriptor *descriptors,
                              uint32_t count)
{
    if (!count)
        return;
    auto *vk = vk_of(fp);
    const VkDescriptorSet dst_set = vulkan_gpu_native_bind_group(set);
    // Reflected sets lack UPDATE_AFTER_BIND: only batch writes while the frame command stream defers
    // vkCmdBindDescriptorSets (s_vulkan_command_stream::flush flushes pending writes right before replay).
    if (__builtin_expect(vk->recording != 0 && vk->commands.primary != VK_NULL_HANDLE &&
                         vk->commands.data != nullptr && count <= k_source_write_batch, 1)) {
        auto &frame = vk->frames[vk->frame_index];
        if (__builtin_expect(ensure_source_write_buffers(&frame), 1)) {
            uint32_t nbuf = 0, nimg = 0;
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t t = descriptors[i].type;
                if (t == k_gpu_binding_sampler || t == k_gpu_binding_sampled_image) ++nimg;
                else ++nbuf;
            }
            if (frame.source_write_count + count > k_source_write_batch ||
                frame.source_buf_count[0] + nbuf > k_source_buf_info_batch ||
                frame.source_img_count + nimg > k_source_img_info_batch) {
                vulkan_flush_source_writes_frame(vk, &frame);
            }
            if (frame.source_write_count + count <= k_source_write_batch &&
                frame.source_buf_count[0] + nbuf <= k_source_buf_info_batch &&
                frame.source_img_count + nimg <= k_source_img_info_batch) {
                frame.source_last_ubo_write[0] = frame.source_last_ubo_write[1] = -1;
                for (uint32_t i = 0; i < count; ++i) {
                    const auto &d = descriptors[i];
                    auto &w = frame.source_writes[frame.source_write_count++];
                    w = {};
                    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    w.dstSet = dst_set;
                    w.dstBinding = d.binding;
                    w.dstArrayElement = d.element;
                    w.descriptorCount = 1;
                    if (d.type == k_gpu_binding_sampler) {
                        auto &info = frame.source_img_infos[frame.source_img_count++];
                        info = {vulkan_gpu_detail::handle_cast<VkSampler>(d.handle), VK_NULL_HANDLE,
                                VK_IMAGE_LAYOUT_UNDEFINED};
                        w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
                        w.pImageInfo = &info;
                    } else if (d.type == k_gpu_binding_sampled_image) {
                        auto &info = frame.source_img_infos[frame.source_img_count++];
                        info = {VK_NULL_HANDLE, vulkan_gpu_detail::handle_cast<VkImageView>(d.handle),
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                        w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
                        w.pImageInfo = &info;
                    } else {
                        auto &info = frame.source_buf_infos[0][frame.source_buf_count[0]++];
                        info = {reinterpret_cast<s_vulkan_buffer *>(uintptr_t(d.handle))->buffer, d.offset,
                                d.range ? VkDeviceSize(d.range) : VK_WHOLE_SIZE};
                        w.descriptorType = d.type == k_gpu_binding_storage_buffer
                                               ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
                                               : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                        w.pBufferInfo = &info;
                    }
                }
                return;
            }
        }
    }
    [[clang::uninitialized]] VkWriteDescriptorSet writes[k_gpu_fp_descriptor_batch];
    union s_info { VkDescriptorBufferInfo buffer; VkDescriptorImageInfo image; };
    [[clang::uninitialized]] s_info infos[k_gpu_fp_descriptor_batch];
    for (uint32_t i = 0; i < count; ++i) {
        const auto &d = descriptors[i];
        auto &w = writes[i];
        w = {};
        w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.dstSet = dst_set;
        w.dstBinding = d.binding;
        w.dstArrayElement = d.element;
        w.descriptorCount = 1;
        if (d.type == k_gpu_binding_sampler) {
            w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
            infos[i].image = {vulkan_gpu_detail::handle_cast<VkSampler>(d.handle), VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
            w.pImageInfo = &infos[i].image;
        } else if (d.type == k_gpu_binding_sampled_image) {
            w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
            infos[i].image = {VK_NULL_HANDLE, vulkan_gpu_detail::handle_cast<VkImageView>(d.handle), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            w.pImageInfo = &infos[i].image;
        } else {
            w.descriptorType = d.type == k_gpu_binding_storage_buffer ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            infos[i].buffer = {reinterpret_cast<s_vulkan_buffer *>(uintptr_t(d.handle))->buffer, d.offset,
                               d.range ? VkDeviceSize(d.range) : VK_WHOLE_SIZE};
            w.pBufferInfo = &infos[i].buffer;
        }
    }
    vk->vk.vkUpdateDescriptorSets(vk->device, count, writes, 0, nullptr);
}

static inline uint32_t delta_mix64(uint64_t x)
{
    x ^= x >> 33;
    x *= UINT64_C(0xff51afd7ed558ccd);
    x ^= x >> 33;
    return (uint32_t)x;
}

static inline bool delta_desc_eq(const s_vulkan_delta_desc &a, const s_gpu_fp_descriptor &b)
{
    return a.handle == b.handle && a.offset == b.offset && a.range == b.range &&
           a.binding == b.binding && a.element == b.element && a.type == b.type;
}

static inline void delta_desc_store(s_vulkan_delta_desc *dst, const s_gpu_fp_descriptor *src, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        dst[i].handle = src[i].handle;
        dst[i].offset = src[i].offset;
        dst[i].range = src[i].range;
        dst[i].binding = (uint16_t)src[i].binding;
        dst[i].element = (uint8_t)src[i].element;
        dst[i].type = (uint8_t)src[i].type;
    }
}

gpu_bind_group gpu_fp_resolve_source_set(s_gpu_fastpath *fp, gpu_bind_layout layout_h,
                                         const s_gpu_fp_descriptor *descriptors, uint32_t count)
{
    auto *vk = vk_of(fp);
    const VkDescriptorSetLayout layout = vulkan_gpu_native_bind_layout(layout_h);
    if (!vk || !layout || !count)
        return GPU_NULL_HANDLE;
    if (__builtin_expect(!vk->recording || count > k_delta_set_max_bindings, 0)) {
        const VkDescriptorSet s = vulkan_descriptor_set_allocate(vk, layout, 1);
        if (!s) return GPU_NULL_HANDLE;
        const auto bg = vulkan_gpu_detail::handle_cast<gpu_bind_group>(s);
        gpu_fp_write_descriptors(fp, bg, descriptors, count);
        return bg;
    }
    auto &frame = vk->frames[vk->frame_index];
    if (__builtin_expect(!frame.same_frame_sets, 0)) {
        frame.same_frame_sets =
            static_cast<s_vulkan_same_frame_set *>(calloc(k_same_frame_set_slots, sizeof(s_vulkan_same_frame_set)));
    }

    const uint64_t layout_bits = vulkan_gpu_detail::handle_cast<uint64_t>(layout);
    uint32_t static_hash = delta_mix64(layout_bits) ^ (count * 2654435761u);
    uint64_t full_hash = (uint64_t)static_hash * UINT64_C(0x9e3779b97f4a7c15);
    for (uint32_t i = 0; i < count; ++i) {
        const auto &d = descriptors[i];
        const uint32_t h_handle = delta_mix64(d.handle);
        if (d.type == k_gpu_binding_sampler || d.type == k_gpu_binding_sampled_image) {
            static_hash = static_hash * 31u + h_handle + (d.binding << 8) + d.element;
        } else {
            static_hash = static_hash * 31u + (d.binding << 8) + d.type;
        }
        full_hash = full_hash * 31u + h_handle + d.offset + ((uint64_t)d.binding << 32);
    }

    const uint64_t serial = vk->delta_frame_serial;
    const uint32_t view_epoch = vk->view_epoch;
    const uint32_t buffer_epoch = vk->buffer_epoch;

    // 1. Fast same-frame exact-match dedup (0 allocations, 0 descriptor writes).
    if (frame.same_frame_sets) {
        const auto &sf = frame.same_frame_sets[(uint32_t)full_hash & (k_same_frame_set_slots - 1u)];
        if (sf.serial == serial && sf.full_hash == full_hash && sf.layout == layout && sf.count == count &&
            sf.view_epoch == view_epoch && sf.buffer_epoch == buffer_epoch &&
            sf.cache_epoch == frame.transient_cache.cache_epoch &&
            sf.bucket_index < frame.transient_cache.bucket_capacity) {
            const auto &b = frame.transient_cache.buckets[sf.bucket_index];
            if (b.shadows && sf.set_index < b.used) {
                const auto &sh = b.shadows[sf.set_index];
                uint32_t i = 0;
                while (i < count && delta_desc_eq(sh.descriptors[i], descriptors[i]))
                    ++i;
                if (i == count)
                    return vulkan_gpu_detail::handle_cast<gpu_bind_group>(sf.set);
            }
        }
    }

    // 2. Claim next per-layout recycled VkDescriptorSet from this frame slot (with 8-slot lookahead
    //    resync to match the previous frame's material) and write ONLY the changed descriptors!
    s_vulkan_delta_shadow *shadow = nullptr;
    uint32_t bucket_index = 0, set_index = 0;
    const VkDescriptorSet s = vulkan_transient_claim_with_shadow(vk, &frame, layout, static_hash, count,
                                                                 view_epoch, buffer_epoch,
                                                                 &shadow, &bucket_index, &set_index);
    if (!s)
        return GPU_NULL_HANDLE;
    const auto bg = vulkan_gpu_detail::handle_cast<gpu_bind_group>(s);

    if (shadow && shadow->count == count && shadow->view_epoch == view_epoch && shadow->buffer_epoch == buffer_epoch) {
        [[clang::uninitialized]] s_gpu_fp_descriptor dirty[k_delta_set_max_bindings];
        uint32_t dirty_count = 0;
        for (uint32_t i = 0; i < count; ++i) {
            if (!delta_desc_eq(shadow->descriptors[i], descriptors[i])) {
                dirty[dirty_count++] = descriptors[i];
                shadow->descriptors[i].handle = descriptors[i].handle;
                shadow->descriptors[i].offset = descriptors[i].offset;
                shadow->descriptors[i].range = descriptors[i].range;
                shadow->descriptors[i].binding = (uint16_t)descriptors[i].binding;
                shadow->descriptors[i].element = (uint8_t)descriptors[i].element;
                shadow->descriptors[i].type = (uint8_t)descriptors[i].type;
            }
        }
        shadow->static_hash = static_hash;
        if (dirty_count)
            gpu_fp_write_descriptors(fp, bg, dirty, dirty_count);
    } else {
        if (shadow) {
            shadow->view_epoch = view_epoch;
            shadow->buffer_epoch = buffer_epoch;
            shadow->static_hash = static_hash;
            shadow->count = (uint16_t)count;
            delta_desc_store(shadow->descriptors, descriptors, count);
        }
        gpu_fp_write_descriptors(fp, bg, descriptors, count);
    }

    if (frame.same_frame_sets && shadow) {
        auto &sf = frame.same_frame_sets[(uint32_t)full_hash & (k_same_frame_set_slots - 1u)];
        sf.serial = serial;
        sf.full_hash = full_hash;
        sf.layout = layout;
        sf.set = s;
        sf.view_epoch = view_epoch;
        sf.buffer_epoch = buffer_epoch;
        sf.cache_epoch = frame.transient_cache.cache_epoch;
        sf.bucket_index = bucket_index;
        sf.set_index = set_index;
        sf.count = count;
    }
    return bg;
}

bool gpu_fp_source_indexed_layout(s_gpu_fastpath *fp, gpu_bind_layout layout, uint32_t stage)
{
    return vulkan_gpu_detail::handle_cast<VkDescriptorSetLayout>(layout) == vk_of(fp)->source_tables[stage];
}

uint32_t gpu_fp_pipeline_source_indexed_mask(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline)
{
    const auto *vk = vk_of(fp);
    const auto *native = vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline));
    uint32_t mask = 0;
    if (native->set_count > 0 && native->set_layouts[0] != VK_NULL_HANDLE) {
        mask |= 1u;
        if (native->set_layouts[0] == vk->source_tables[0]) mask |= 4u;
    }
    if (native->set_count > 1 && native->set_layouts[1] != VK_NULL_HANDLE) {
        mask |= 2u;
        if (native->set_layouts[1] == vk->source_tables[1]) mask |= 8u;
    }
    return mask;
}

uint32_t gpu_fp_source_stage_sets(s_gpu_fastpath *fp, gpu_bind_group out_sets[2])
{
    const auto *vk = vk_of(fp);
    const auto &frame = vk->frames[vk->frame_index];
    const auto *c0 = frame.source_pages[0].current;
    const auto *c1 = frame.source_pages[1].current;
    out_sets[0] = c0 ? vulkan_gpu_detail::handle_cast<gpu_bind_group>(c0->set) : GPU_NULL_HANDLE;
    out_sets[1] = c1 ? vulkan_gpu_detail::handle_cast<gpu_bind_group>(c1->set) : GPU_NULL_HANDLE;
    return vk->view_epoch;
}

static bool ensure_source_write_buffers(s_vulkan_frame *frame)
{
    if (__builtin_expect(frame->source_writes != nullptr, 1))
        return true;
    frame->source_writes = static_cast<VkWriteDescriptorSet *>(malloc(k_source_write_batch * sizeof(VkWriteDescriptorSet)));
    frame->source_buf_infos[0] = static_cast<VkDescriptorBufferInfo *>(malloc(k_source_buf_info_batch * sizeof(VkDescriptorBufferInfo)));
    frame->source_buf_infos[1] = static_cast<VkDescriptorBufferInfo *>(malloc(k_source_buf_info_batch * sizeof(VkDescriptorBufferInfo)));
    frame->source_img_infos = static_cast<VkDescriptorImageInfo *>(malloc(k_source_img_info_batch * sizeof(VkDescriptorImageInfo)));
    return frame->source_writes && frame->source_buf_infos[0] && frame->source_buf_infos[1] && frame->source_img_infos;
}

void vulkan_flush_source_writes_frame(s_vulkan_backend *vk, s_vulkan_frame *frame)
{
    const uint32_t count = frame->source_write_count;
    if (!count || !frame->source_writes)
        return;
    frame->source_write_count = 0;
    frame->source_buf_count[0] = frame->source_buf_count[1] = 0;
    frame->source_img_count = 0;
    frame->source_last_ubo_write[0] = frame->source_last_ubo_write[1] = -1;
    vk->vk.vkUpdateDescriptorSets(vk->device, count, frame->source_writes, 0, nullptr);
}

void vulkan_flush_source_writes(s_vulkan_backend *vk)
{
    vulkan_flush_source_writes_frame(vk, &vk->frames[vk->frame_index]);
}

static inline void append_source_ubo_write(s_vulkan_frame *frame, uint32_t stage, VkDescriptorSet dst_set,
                                           uint32_t idx, const s_gpu_fp_descriptor &d)
{
    const uint32_t bi = frame->source_buf_count[stage]++;
    frame->source_buf_infos[stage][bi] = {
        reinterpret_cast<s_vulkan_buffer *>(uintptr_t(d.handle))->buffer,
        d.offset, d.range ? VkDeviceSize(d.range) : VK_WHOLE_SIZE
    };
    const int32_t last = frame->source_last_ubo_write[stage];
    if (last >= 0) {
        auto &pw = frame->source_writes[last];
        if (pw.dstSet == dst_set && pw.dstArrayElement + pw.descriptorCount == idx) {
            ++pw.descriptorCount;
            return;
        }
    }
    const uint32_t wi = frame->source_write_count++;
    auto &w = frame->source_writes[wi];
    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w.pNext = nullptr;
    w.dstSet = dst_set;
    w.dstBinding = 0;
    w.dstArrayElement = idx;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    w.pImageInfo = nullptr;
    w.pBufferInfo = &frame->source_buf_infos[stage][bi];
    w.pTexelBufferView = nullptr;
    frame->source_last_ubo_write[stage] = (int32_t)wi;
}

static inline void append_source_img_write(s_vulkan_frame *frame, VkDescriptorSet dst_set, uint32_t table,
                                           uint32_t idx, const s_gpu_fp_descriptor &d)
{
    const uint32_t wi = frame->source_write_count++;
    const uint32_t ii = frame->source_img_count++;
    auto &w = frame->source_writes[wi];
    w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    w.pNext = nullptr;
    w.dstSet = dst_set;
    w.dstBinding = table;
    w.dstArrayElement = idx;
    w.descriptorCount = 1;
    w.pBufferInfo = nullptr;
    w.pTexelBufferView = nullptr;
    if (table == 1) {
        w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        frame->source_img_infos[ii] = {
            VK_NULL_HANDLE, vulkan_gpu_detail::handle_cast<VkImageView>(d.handle),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        };
    } else {
        w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
        frame->source_img_infos[ii] = {
            vulkan_gpu_detail::handle_cast<VkSampler>(d.handle),
            VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED
        };
    }
    w.pImageInfo = &frame->source_img_infos[ii];
}

static s_vulkan_source_page *new_source_page(s_vulkan_backend *vk, uint32_t stage)
{
    const uint32_t n = vk->source_page_size;
    const VkDescriptorPoolSize sizes[] = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, n}, {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, n},
        {VK_DESCRIPTOR_TYPE_SAMPLER, n}
    };
    const VkDescriptorPoolCreateInfo pool = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr,
                                             VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, 1, 3, sizes};
    auto *page = (s_vulkan_source_page *)calloc(1, sizeof(s_vulkan_source_page));
    if (!page) return nullptr;
    if (vk->vk.vkCreateDescriptorPool(vk->device, &pool, nullptr, &page->pool) == VK_SUCCESS) {
        const VkDescriptorSetAllocateInfo alloc = {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, page->pool, 1, &vk->source_tables[stage]
        };
        if (vk->vk.vkAllocateDescriptorSets(vk->device, &alloc, &page->set) == VK_SUCCESS)
            return page;
        vk->vk.vkDestroyDescriptorPool(vk->device, page->pool, nullptr);
    }
    free(page);
    return nullptr;
}

// Reserve a whole stage before gathering constants. Under a device-wide pool budget
// the caller can use the ordinary reflected pipeline for this draw.
bool gpu_fp_reserve_source_tables(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline)
{
    auto *vk = vk_of(fp);
    auto *native = vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline));
    for (uint32_t stage = 0; stage < 2 && stage < native->set_count; ++stage) {
        if (!vk->source_tables[stage] || native->set_layouts[stage] != vk->source_tables[stage]) continue;
        auto &pages = vk->frames[vk->frame_index].source_pages[stage];
        const uint32_t limit = vk->source_page_size - (stage ? k_source_pixel_indices : k_source_vertex_indices);
        if (pages.current && pages.used[0] <= limit && pages.used[1] <= limit && pages.used[2] <= limit)
            continue;
        auto &next = pages.current ? pages.current->next : pages.head;
        if (!next) next = new_source_page(vk, stage);
        if (!next) return false;
        pages.current = next;
        memset(pages.used, 0, sizeof(pages.used));
        memset(pages.cache, 0, sizeof(pages.cache));
    }
    return true;
}

bool gpu_fp_reserve_source_tables_masked(s_gpu_fastpath *fp, uint32_t stage_mask, gpu_bind_group out_sets[2],
                                         uint32_t *out_view_epoch)
{
    auto *vk = vk_of(fp);
    auto &frame = vk->frames[vk->frame_index];
    const uint32_t page_size = vk->source_page_size;
    for (uint32_t stage = 0; stage < 2; ++stage) {
        auto &pages = frame.source_pages[stage];
        if ((stage_mask & (4u << stage)) != 0u) {
            const uint32_t limit = page_size - (stage ? k_source_pixel_indices : k_source_vertex_indices);
            if (__builtin_expect(!pages.current || pages.used[0] > limit || pages.used[1] > limit ||
                                 pages.used[2] > limit, 0)) {
                auto &next = pages.current ? pages.current->next : pages.head;
                if (!next) next = new_source_page(vk, stage);
                if (!next) return false;
                pages.current = next;
                memset(pages.used, 0, sizeof(pages.used));
                memset(pages.cache, 0, sizeof(pages.cache));
            }
            out_sets[stage] = vulkan_gpu_detail::handle_cast<gpu_bind_group>(pages.current->set);
        } else {
            out_sets[stage] = GPU_NULL_HANDLE;
        }
    }
    *out_view_epoch = vk->view_epoch;
    return true;
}

// A fence protects the slot's chain of pages. Within a recording only append to a
// page: earlier draws still reference their immutable elements through pushed indices.
gpu_bind_group gpu_fp_source_table(s_gpu_fastpath *fp, uint32_t stage, const s_gpu_fp_descriptor *resources,
                                   uint32_t count, uint32_t *indices)
{
    auto *vk = vk_of(fp);
    auto &frame = vk->frames[vk->frame_index];
    auto &pages = frame.source_pages[stage];
    const VkDescriptorSet dst_set = pages.current->set;
    if (!ensure_source_write_buffers(&frame))
        return GPU_NULL_HANDLE;
    if (frame.source_write_count + count > k_source_write_batch ||
        frame.source_buf_count[stage] + count > k_source_buf_info_batch ||
        frame.source_img_count + count > k_source_img_info_batch)
        vulkan_flush_source_writes_frame(vk, &frame);
    for (uint32_t i = 0; i < count; ++i) {
        const auto &d = resources[i];
        const uint32_t table = d.type == k_gpu_binding_uniform_buffer ? 0 : d.type == k_gpu_binding_sampled_image ? 1 : 2;
        const uint64_t key = (d.handle ^ (d.handle >> 32)) + d.offset + uint64_t(d.range)*31;
        auto &slot = pages.cache[table][(key*11400714819323198485ull) >> 56];
        const uint32_t epoch = table ? vk->view_epoch : 0;
        if (slot.handle != d.handle || slot.offset != d.offset || slot.range != d.range || slot.epoch != epoch) {
            slot = {d.handle, d.offset, d.range, epoch, pages.used[table]++};
            if (table == 0) {
                append_source_ubo_write(&frame, stage, dst_set, slot.index, d);
            } else {
                auto &previous = pages.current->contents[table - 1u][slot.index];
                if (previous.handle != d.handle || previous.offset != d.offset || previous.range != d.range ||
                    previous.epoch != epoch) {
                    previous = {d.handle, d.offset, d.range, epoch};
                    append_source_img_write(&frame, dst_set, table, slot.index, d);
                }
            }
        }
        indices[i] = slot.index;
    }
    return vulkan_gpu_detail::handle_cast<gpu_bind_group>(dst_set);
}

gpu_bind_group gpu_fp_source_table_masked(s_gpu_fastpath *fp, uint32_t stage, const s_gpu_fp_descriptor *resources,
                                          uint64_t dirty_mask, uint64_t fresh_ubo_mask, uint32_t *indices)
{
    auto *vk = vk_of(fp);
    auto &frame = vk->frames[vk->frame_index];
    auto &pages = frame.source_pages[stage];
    const VkDescriptorSet dst_set = pages.current->set;
    if (!dirty_mask)
        return vulkan_gpu_detail::handle_cast<gpu_bind_group>(dst_set);
    if (!ensure_source_write_buffers(&frame))
        return GPU_NULL_HANDLE;
    const uint32_t dirty_count = (uint32_t)__builtin_popcountll(dirty_mask);
    if (__builtin_expect(frame.source_write_count + dirty_count > k_source_write_batch ||
                         frame.source_buf_count[stage] + dirty_count > k_source_buf_info_batch ||
                         frame.source_img_count + dirty_count > k_source_img_info_batch, 0))
        vulkan_flush_source_writes_frame(vk, &frame);
    // Fast path (~85-90% of draws): all dirty entries are fresh streaming UBOs.
    if (__builtin_expect(dirty_mask == fresh_ubo_mask, 1)) {
        const uint32_t base_idx = pages.used[0];
        pages.used[0] = base_idx + dirty_count;
        const uint32_t base_bi = frame.source_buf_count[stage];
        frame.source_buf_count[stage] = base_bi + dirty_count;
        VkDescriptorBufferInfo *dst_bi = &frame.source_buf_infos[stage][base_bi];
        uint32_t k = 0;
        for (uint64_t m = dirty_mask; m; m &= m - 1u) {
            const uint32_t i = (uint32_t)__builtin_ctzll(m);
            const auto &d = resources[i];
            dst_bi[k] = {
                reinterpret_cast<s_vulkan_buffer *>(uintptr_t(d.handle))->buffer,
                d.offset, d.range ? VkDeviceSize(d.range) : VK_WHOLE_SIZE
            };
            indices[i] = base_idx + k;
            ++k;
        }
        const int32_t last = frame.source_last_ubo_write[stage];
        if (__builtin_expect(last >= 0, 1)) {
            auto &pw = frame.source_writes[last];
            if (__builtin_expect(pw.dstSet == dst_set && pw.dstArrayElement + pw.descriptorCount == base_idx, 1)) {
                pw.descriptorCount += dirty_count;
                return vulkan_gpu_detail::handle_cast<gpu_bind_group>(dst_set);
            }
        }
        const uint32_t wi = frame.source_write_count++;
        auto &w = frame.source_writes[wi];
        w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w.pNext = nullptr;
        w.dstSet = dst_set;
        w.dstBinding = 0;
        w.dstArrayElement = base_idx;
        w.descriptorCount = dirty_count;
        w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        w.pImageInfo = nullptr;
        w.pBufferInfo = dst_bi;
        w.pTexelBufferView = nullptr;
        frame.source_last_ubo_write[stage] = (int32_t)wi;
        return vulkan_gpu_detail::handle_cast<gpu_bind_group>(dst_set);
    }
    for (uint64_t m = dirty_mask; m; m &= m - 1u) {
        const uint32_t i = (uint32_t)__builtin_ctzll(m);
        const auto &d = resources[i];
        if (fresh_ubo_mask & (UINT64_C(1) << i)) {
            const uint32_t idx = pages.used[0]++;
            append_source_ubo_write(&frame, stage, dst_set, idx, d);
            indices[i] = idx;
            continue;
        }
        const uint32_t table = d.type == k_gpu_binding_uniform_buffer ? 0 : d.type == k_gpu_binding_sampled_image ? 1 : 2;
        const uint64_t key = (d.handle ^ (d.handle >> 32)) + d.offset + uint64_t(d.range)*31;
        auto &slot = pages.cache[table][(key*11400714819323198485ull) >> 56];
        const uint32_t epoch = table ? vk->view_epoch : 0;
        if (slot.handle != d.handle || slot.offset != d.offset || slot.range != d.range || slot.epoch != epoch) {
            slot = {d.handle, d.offset, d.range, epoch, pages.used[table]++};
            if (table == 0) {
                append_source_ubo_write(&frame, stage, dst_set, slot.index, d);
            } else {
                auto &previous = pages.current->contents[table - 1u][slot.index];
                if (previous.handle != d.handle || previous.offset != d.offset || previous.range != d.range ||
                    previous.epoch != epoch) {
                    previous = {d.handle, d.offset, d.range, epoch};
                    append_source_img_write(&frame, dst_set, table, slot.index, d);
                }
            }
        }
        indices[i] = slot.index;
    }
    return vulkan_gpu_detail::handle_cast<gpu_bind_group>(dst_set);
}

gpu_bind_group gpu_fp_source_table_current(s_gpu_fastpath *fp, uint32_t stage)
{
    auto *vk = vk_of(fp);
    auto *cur = vk->frames[vk->frame_index].source_pages[stage].current;
    return cur ? vulkan_gpu_detail::handle_cast<gpu_bind_group>(cur->set) : GPU_NULL_HANDLE;
}

void gpu_fp_push_source_indices(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const uint32_t *indices,
                                uint32_t first, uint32_t count)
{
    auto *native = vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline));
    const uint32_t first_word = first >> 1;
    const uint32_t words_count = (count + 1u) >> 1;
    uint32_t packed[32];
    for (uint32_t w = 0; w < words_count; ++w) {
        const uint32_t hi = (2u * w + 1u < count) ? (indices[2u * w + 1u] & 0xffffu) : 0u;
        packed[w] = (indices[2u * w] & 0xffffu) | (hi << 16);
    }
    vulkan_cmd_push_constants_inline(vk_of(fp), native->layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                                     first_word * 4u, words_count * 4u, packed);
}

void gpu_fp_push_source_indices_split(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const uint32_t *indices,
                                      uint32_t vs_count, uint32_t ps_count)
{
    auto *vk = vk_of(fp);
    auto *native = vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline));
    const VkPipelineLayout layout = native->layout;
    constexpr VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    constexpr uint32_t k_ps_word_base = k_source_vertex_indices >> 1;
    const uint32_t vs_words = (vs_count + 1u) >> 1;
    const uint32_t ps_words = (ps_count + 1u) >> 1;
    const bool same_ctx = vulkan_recording::command_state_known(vk) &&
                          vk->pushed_layout == layout && vk->pushed_stages == stages;
    uint32_t *cached = reinterpret_cast<uint32_t *>(vk->pushed_bytes);
    uint32_t valid = same_ctx ? vk->pushed_valid_mask : 0u;
    const uint32_t vs_mask = vs_words ? ((1u << vs_words) - 1u) : 0u;
    const uint32_t ps_mask = ps_words ? (((1u << ps_words) - 1u) << k_ps_word_base) : 0u;
    const uint32_t active_mask = vs_mask | ps_mask;
    uint32_t diff = 0u;
    if (!same_ctx) {
        for (uint32_t w = 0; w < vs_words; ++w) {
            const uint32_t hi = (2u * w + 1u < vs_count) ? (indices[2u * w + 1u] & 0xffffu) : 0u;
            cached[w] = (indices[2u * w] & 0xffffu) | (hi << 16);
        }
        for (uint32_t w = 0; w < ps_words; ++w) {
            const uint32_t base = k_source_vertex_indices + 2u * w;
            const uint32_t hi = (2u * w + 1u < ps_count) ? (indices[base + 1u] & 0xffffu) : 0u;
            cached[k_ps_word_base + w] = (indices[base] & 0xffffu) | (hi << 16);
        }
        valid = active_mask;
        diff = active_mask;
    } else {
        for (uint32_t w = 0; w < vs_words; ++w) {
            const uint32_t hi = (2u * w + 1u < vs_count) ? (indices[2u * w + 1u] & 0xffffu) : 0u;
            const uint32_t v = (indices[2u * w] & 0xffffu) | (hi << 16);
            diff |= uint32_t(cached[w] != v) << w;
            cached[w] = v;
        }
        for (uint32_t w = 0; w < ps_words; ++w) {
            const uint32_t base = k_source_vertex_indices + 2u * w;
            const uint32_t hi = (2u * w + 1u < ps_count) ? (indices[base + 1u] & 0xffffu) : 0u;
            const uint32_t v = (indices[base] & 0xffffu) | (hi << 16);
            const uint32_t wi = k_ps_word_base + w;
            diff |= uint32_t(cached[wi] != v) << wi;
            cached[wi] = v;
        }
        diff |= active_mask & ~valid;
        valid |= active_mask;
    }
    if (!diff)
        return;
    const uint32_t lo = (uint32_t)__builtin_ctz(diff);
    const uint32_t hi = 31u - (uint32_t)__builtin_clz(diff);
    const VkCommandBuffer cmd = vulkan_recording::recording_command_buffer(vk, "vulkan_cmd_push_constants");
    if (cmd == 0)
        return;
    const uint32_t byte_off = lo * 4u;
    const uint32_t byte_sz = (hi - lo + 1u) * 4u;
    vk->commands.emit_push_constants(cmd, layout, stages, byte_off, byte_sz, vk->pushed_bytes + byte_off);
    vk->pushed_layout = layout;
    vk->pushed_stages = stages;
    vk->pushed_offset = byte_off;
    vk->pushed_size = byte_sz;
    vk->pushed_valid_mask = valid;
}

uint32_t gpu_fp_view_epoch(const s_gpu_fastpath *fp)
{
    return vk_of(fp)->view_epoch;
}

bool gpu_fp_is_rendering(const s_gpu_fastpath *fp)
{
    return vk_of(fp)->rendering != 0;
}

uint64_t gpu_fp_bindless_serial(const s_gpu_fastpath *fp)
{
    return vk_of(fp)->bindless_serial;
}

uint32_t gpu_fp_bindless_revision(const s_gpu_fastpath *fp)
{
    return vk_of(fp)->bindless_revision;
}

void gpu_fp_bindless_set_dummy_view(s_gpu_fastpath *fp, uint32_t binding, gpu_view view)
{
    vulkan_bindless_set_dummy(vk_of(fp), binding, vulkan_gpu_detail::handle_cast<uint64_t>(view));
}

void gpu_fp_bindless_set_dummy_sampler(s_gpu_fastpath *fp, gpu_sampler sampler)
{
    vulkan_bindless_set_dummy(vk_of(fp), 4, vulkan_gpu_detail::handle_cast<uint64_t>(sampler));
}

void gpu_fp_bindless_destroy(s_gpu_fastpath *fp)
{
    vulkan_bindless_destroy(vk_of(fp));
}

void gpu_fp_bindless_pin(s_gpu_fastpath *fp, uint32_t binding, uint32_t slot)
{
    s_vulkan_backend *vk = vk_of(fp);
    vk->bindless.bindings[binding].slots[slot].last_use = vk->bindless_serial;
}

s_gpu_fp_bindless_token *gpu_fp_view_token(s_gpu_image *owner, gpu_view view, uint32_t binding)
{
    if (!owner || view == GPU_NULL_HANDLE)
        return 0;
    auto *image = reinterpret_cast<s_vulkan_image *>(owner);
    const VkImageView native = vulkan_gpu_detail::handle_cast<VkImageView>(view);
    s_vulkan_bindless_token *tok = 0;
    if (native == image->view)
        tok = &image->bindless_slots[binding];
    else if (native == image->sampled_view)
        tok = &image->bindless_sampled[binding];
    else if (binding == 3 && native == image->array_view)
        tok = &image->bindless_array;
    else if (binding == 0 && native == image->first_layer_view)
        tok = &image->bindless_first_layer;
    else if (binding == 0 && native == image->swizzled_view)
        tok = &image->bindless_swizzled;
    return reinterpret_cast<s_gpu_fp_bindless_token *>(tok);
}

uint32_t gpu_fp_bindless_slot_view(s_gpu_fastpath *fp, uint32_t dim, gpu_view view, s_gpu_fp_bindless_token *token)
{
    const uint64_t identity = vulkan_gpu_detail::handle_cast<uint64_t>(view);
    if (token)
        return vulkan_bindless_slot_fast(vk_of(fp), dim, identity, *reinterpret_cast<s_vulkan_bindless_token *>(token));
    return identity ? vulkan_bindless_slot(vk_of(fp), dim, identity) : 0u;
}

uint32_t gpu_fp_bindless_slot_sampler(s_gpu_fastpath *fp, gpu_sampler sampler, s_gpu_fp_bindless_token *token)
{
    const uint64_t identity = vulkan_gpu_detail::handle_cast<uint64_t>(sampler);
    if (token)
        return vulkan_bindless_slot_fast(vk_of(fp), 4, identity, *reinterpret_cast<s_vulkan_bindless_token *>(token));
    return vulkan_bindless_slot(vk_of(fp), 4, identity);
}

bool gpu_fp_viewport_cache_valid(const s_gpu_fastpath *fp, const void *cached_cmd, uint32_t cached_epoch)
{
    const s_vulkan_backend *vk = vk_of(fp);
    return vulkan_recording::command_state_known(vk) && vk->viewport_valid && vk->scissor_valid &&
           cached_cmd == (const void *)vk->command_buffer && cached_epoch == vk->rendering_epoch;
}

void gpu_fp_viewport_cache_record(const s_gpu_fastpath *fp, const void **out_cmd, uint32_t *out_epoch)
{
    const s_vulkan_backend *vk = vk_of(fp);
    *out_cmd = (const void *)vk->command_buffer;
    *out_epoch = vk->rendering_epoch;
}

void gpu_fp_rendering_size(const s_gpu_fastpath *fp, uint32_t *out_width, uint32_t *out_height)
{
    const s_vulkan_backend *vk = vk_of(fp);
    *out_width = vk->rendering_width;
    *out_height = vk->rendering_height;
}

void gpu_fp_set_viewport(s_gpu_fastpath *fp, float x, float y, float w, float h, float min_depth, float max_depth)
{
    vulkan_cmd_set_viewport_inline(vk_of(fp), x, y, w, h, min_depth, max_depth);
}

void gpu_fp_set_scissor(s_gpu_fastpath *fp, int32_t x, int32_t y, uint32_t w, uint32_t h)
{
    vulkan_cmd_set_scissor_inline(vk_of(fp), x, y, w, h);
}

void gpu_fp_translate_dynamic_state(const s_gpu_graphics_state *state, s_gpu_fp_dynamic_state *out_dyn)
{
    vulkan_gpu_translate_dynamic_state(state, reinterpret_cast<s_vulkan_dynamic_state *>(out_dyn->opaque));
}

bool gpu_fp_pipeline_is_dynamic(const s_gpu_pipeline *pipeline)
{
    const auto *native = vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline));
    return native != 0 && native->dynamic;
}

void gpu_fp_bind_pipeline(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline)
{
    vulkan_cmd_bind_pipeline_native(vk_of(fp), vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline)));
}

void gpu_fp_bind_pipeline_dyn(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const s_gpu_fp_dynamic_state *dyn)
{
    vulkan_cmd_bind_pipeline_native(vk_of(fp), vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline)),
                                    reinterpret_cast<const s_vulkan_dynamic_state *>(dyn->opaque));
}

void gpu_fp_bind_group(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, uint32_t set_index, gpu_bind_group group,
                       uint32_t dyn_count, const uint32_t *dyn_offsets)
{
    vulkan_cmd_bind_group_native(vk_of(fp), vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline)),
                                 set_index, vulkan_gpu_native_bind_group(group), dyn_count, dyn_offsets);
}

void gpu_fp_bind_group_pair(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, gpu_bind_group set0,
                            uint32_t dyn_count, const uint32_t *dyn_offsets, gpu_bind_group set1)
{
    vulkan_cmd_bind_group_pair_native(vk_of(fp), vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline)),
                                      vulkan_gpu_native_bind_group(set0), dyn_count, dyn_offsets,
                                      vulkan_gpu_native_bind_group(set1));
}

void gpu_fp_bind_vertex_buffer(s_gpu_fastpath *fp, uint32_t slot, s_gpu_buffer *buffer, uint64_t offset,
                               uint32_t stride)
{
    vulkan_cmd_bind_vertex_buffer_native(vk_of(fp), slot, vulkan_gpu_native_buffer(buffer), offset, stride);
}

void gpu_fp_bind_vertex_buffers(s_gpu_fastpath *fp, uint32_t mask, s_gpu_buffer *const *buffers,
                                const uint64_t *offsets, const uint32_t *strides)
{
    s_vulkan_backend *vk = vk_of(fp);
    const bool known = vulkan_recording::command_state_known(vk);
    if (__builtin_expect(mask == 0x3u, 1)) {
        const s_vulkan_buffer *b0 = vulkan_gpu_native_buffer(buffers[0]);
        const s_vulkan_buffer *b1 = vulkan_gpu_native_buffer(buffers[1]);
        const bool same0 = known && (vk->bound_vertex_mask & 1u) &&
            (vk->bound_vertices[0].src == b0 || vk->bound_vertices[0].buffer == b0->buffer) &&
            vk->bound_vertices[0].offset == offsets[0] && vk->bound_vertices[0].stride == strides[0];
        const bool same1 = known && (vk->bound_vertex_mask & 2u) &&
            (vk->bound_vertices[1].src == b1 || vk->bound_vertices[1].buffer == b1->buffer) &&
            vk->bound_vertices[1].offset == offsets[1] && vk->bound_vertices[1].stride == strides[1];
        if (same0 && same1)
            return;
        const VkCommandBuffer cmd = vulkan_recording::recording_command_buffer(vk, "vulkan_cmd_bind_vertex_buffers");
        if (cmd == 0)
            return;
        if (!same0 && !same1) {
            const VkBuffer vk_bufs[2] = { b0->buffer, b1->buffer };
            const VkDeviceSize vk_offs[2] = { offsets[0], offsets[1] };
            const VkDeviceSize vk_strs[2] = { strides[0], strides[1] };
            vk->bound_vertices[0] = { b0, b0->buffer, offsets[0], strides[0] };
            vk->bound_vertices[1] = { b1, b1->buffer, offsets[1], strides[1] };
            vk->bound_vertex_mask |= 3u;
            vk->commands.emit_bind_vb2(cmd, 0u, 2u, vk_bufs, vk_offs, vk_strs);
        } else {
            const uint32_t s = same0 ? 1u : 0u;
            const s_vulkan_buffer *bs = same0 ? b1 : b0;
            const VkDeviceSize off = offsets[s], str = strides[s];
            vk->bound_vertices[s] = { bs, bs->buffer, off, str };
            vk->bound_vertex_mask |= (1u << s);
            vk->commands.emit_bind_vb2_1(cmd, s, bs->buffer, off, str);
        }
        return;
    }
    uint32_t dirty = 0;
    for (uint32_t m = mask; m; m &= m - 1u) {
        const uint32_t s = (uint32_t)__builtin_ctz(m);
        const s_vulkan_buffer *buf = vulkan_gpu_native_buffer(buffers[s]);
        if (known && s < XENOS_VERTEX_MAX_STREAMS && (vk->bound_vertex_mask & (1u << s)) != 0) {
            const auto &b = vk->bound_vertices[s];
            if ((b.src == buf || b.buffer == buf->buffer) && b.offset == offsets[s] && b.stride == strides[s])
                continue;
        }
        dirty |= (1u << s);
    }
    if (!dirty)
        return;
    const VkCommandBuffer cmd = vulkan_recording::recording_command_buffer(vk, "vulkan_cmd_bind_vertex_buffers");
    if (cmd == 0)
        return;
    if (__builtin_expect((dirty & (dirty - 1u)) == 0u, 1)) {
        const uint32_t s = (uint32_t)__builtin_ctz(dirty);
        const s_vulkan_buffer *buf = vulkan_gpu_native_buffer(buffers[s]);
        vk->bound_vertices[s] = { buf, buf->buffer, offsets[s], strides[s] };
        vk->bound_vertex_mask |= (1u << s);
        vk->commands.emit_bind_vb2_1(cmd, s, buf->buffer, offsets[s], strides[s]);
        return;
    }
    while (dirty) {
        const uint32_t first = (uint32_t)__builtin_ctz(dirty);
        uint32_t count = 0;
        VkBuffer vk_bufs[XENOS_VERTEX_MAX_STREAMS];
        VkDeviceSize vk_offs[XENOS_VERTEX_MAX_STREAMS];
        VkDeviceSize vk_strs[XENOS_VERTEX_MAX_STREAMS];
        while (first + count < XENOS_VERTEX_MAX_STREAMS && (dirty & (1u << (first + count))) != 0) {
            const uint32_t s = first + count;
            const s_vulkan_buffer *buf = vulkan_gpu_native_buffer(buffers[s]);
            vk_bufs[count] = buf->buffer;
            vk_offs[count] = offsets[s];
            vk_strs[count] = strides[s];
            vk->bound_vertices[s] = { buf, buf->buffer, offsets[s], strides[s] };
            vk->bound_vertex_mask |= (1u << s);
            dirty &= ~(1u << s);
            ++count;
        }
        if (count == 0)
            break;
        vk->commands.emit_bind_vb2(cmd, first, count, vk_bufs, vk_offs, vk_strs);
    }
}

void gpu_fp_draw_indexed_u16(s_gpu_fastpath *fp, s_gpu_buffer *index_buffer, uint64_t offset, uint32_t index_count,
                             uint32_t instance_count, uint32_t first, int32_t vertex_offset, uint32_t first_instance)
{
    s_vulkan_backend *vk = vk_of(fp);
    if ((offset & 1u) == 0 && (offset >> 1) <= UINT32_MAX - first) {
        first += (uint32_t)(offset >> 1);
        offset = 0;
    }
    vulkan_cmd_bind_index_buffer_native(vk, vulkan_gpu_native_buffer(index_buffer), offset, VK_INDEX_TYPE_UINT16);
    vulkan_cmd_draw_indexed_inline(vk, index_count, instance_count, first, vertex_offset, first_instance);
}

void gpu_fp_draw_indexed_u32(s_gpu_fastpath *fp, s_gpu_buffer *index_buffer, uint64_t offset, uint32_t index_count,
                             uint32_t instance_count, uint32_t first, int32_t vertex_offset, uint32_t first_instance)
{
    s_vulkan_backend *vk = vk_of(fp);
    if ((offset & 3u) == 0 && (offset >> 2) <= UINT32_MAX - first) {
        first += (uint32_t)(offset >> 2);
        offset = 0;
    }
    vulkan_cmd_bind_index_buffer_native(vk, vulkan_gpu_native_buffer(index_buffer), offset, VK_INDEX_TYPE_UINT32);
    vulkan_cmd_draw_indexed_inline(vk, index_count, instance_count, first, vertex_offset, first_instance);
}

void gpu_fp_draw(s_gpu_fastpath *fp, uint32_t count, uint32_t instances, uint32_t start, uint32_t first_instance)
{
    vulkan_cmd_draw_inline(vk_of(fp), count, instances, start, first_instance);
}

void gpu_fp_dispatch(s_gpu_fastpath *fp, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z)
{
    vulkan_cmd_dispatch_inline(vk_of(fp), groups_x, groups_y, groups_z);
}

void gpu_fp_flush_memexports(s_gpu_fastpath *fp)
{
    vulkan_cmd_flush_memexports(vk_of(fp));
}

void gpu_fp_dispatch_memexport(s_gpu_fastpath *fp, uint32_t groups, const s_gpu_fp_memexport_range *ranges,
                               uint32_t count)
{
    vulkan_cmd_dispatch_memexport(vk_of(fp), groups, ranges, count);
}

static void push_xenos_v6_native(s_vulkan_backend *vk, const s_vulkan_pipeline *native, const xe_push_v6 *push)
{
    constexpr uint32_t chunks_offset = offsetof(xe_push_v6, vs_chunk_table_off);
    constexpr uint32_t textures_offset = offsetof(xe_push_v6, vs_tex_table_off);
    constexpr uint32_t push_size = sizeof(*push);
    const auto *bytes = reinterpret_cast<const uint8_t *>(push);
    const auto *last = vk->pushed_bytes;
    if (vulkan_recording::command_state_known(vk) && vk->pushed_layout == native->layout &&
        vk->pushed_stages == k_vulkan_xenos_push_stages && vk->pushed_offset == 0 &&
        vk->pushed_size == push_size && !memcmp(last, bytes, chunks_offset)) {
        const bool same_chunks = !memcmp(last + chunks_offset, bytes + chunks_offset, textures_offset - chunks_offset);
        const bool same_textures = !memcmp(last + textures_offset, bytes + textures_offset, push_size - textures_offset);
        if (same_chunks && same_textures)
            return;
        const uint32_t first = same_chunks ? textures_offset : chunks_offset;
        const uint32_t end = same_textures ? textures_offset : push_size;
        const auto cmd = vulkan_recording::recording_command_buffer(vk, "vulkan_cmd_push_constants");
        if (cmd) {
            vk->commands.emit_push_constants(cmd, native->layout, k_vulkan_xenos_push_stages, first, end - first,
                                             bytes + first);
            memcpy(vk->pushed_bytes + first, bytes + first, end - first);
        }
    } else {
        vulkan_cmd_push_constants_inline(vk, native->layout, k_vulkan_xenos_push_stages, 0, push_size, push);
    }
}

void gpu_fp_bind_xenos_v6(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const s_gpu_fp_dynamic_state *dynamic,
                          const xe_push_v6 *push, gpu_bind_group set0, const uint32_t offsets[4])
{
    auto *vk = vk_of(fp);
    const auto *native = vulkan_gpu_native_pipeline(const_cast<s_gpu_pipeline *>(pipeline));
    const auto *state = dynamic ? reinterpret_cast<const s_vulkan_dynamic_state *>(dynamic->opaque) : nullptr;
    vulkan_cmd_bind_pipeline_native(vk, native, state);
    push_xenos_v6_native(vk, native, push);
    vulkan_cmd_bind_group_pair_native(vk, native, vulkan_gpu_native_bind_group(set0), 4, offsets, vk->bindless.set);
}

s_gpu_fp_buffer *gpu_fp_create_upload_storage_buffer(s_gpu_fastpath *fp, uint64_t size, void **out_mapped,
                                                     uint64_t *out_address)
{
    s_vulkan_backend *vk = vk_of(fp);
    s_vulkan_buffer *buffer = vulkan_buffer_create(vk, size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                                   k_vulkan_memory_upload);
    uint32_t lo = 0, hi = 0;
    vulkan_buffer_device_address(vk, buffer, &lo, &hi);
    const uint64_t address = (uint64_t)lo | ((uint64_t)hi << 32);
    if (!buffer || !address || !buffer->mapped || !buffer->coherent) {
        vulkan_buffer_destroy(vk, buffer);
        return 0;
    }
    *out_mapped = buffer->mapped;
    *out_address = address;
    return reinterpret_cast<s_gpu_fp_buffer *>(buffer);
}

void gpu_fp_destroy_buffer(s_gpu_fastpath *fp, s_gpu_fp_buffer *buffer)
{
    vulkan_buffer_destroy(vk_of(fp), reinterpret_cast<s_vulkan_buffer *>(buffer));
}

gpu_view gpu_fp_first_layer_view(s_gpu_fastpath *fp, s_gpu_image *image)
{
    return vulkan_gpu_detail::handle_cast<gpu_view>(
        vulkan_image_first_layer_view(vk_of(fp), reinterpret_cast<s_vulkan_image *>(image)));
}

bool gpu_fp_prepare_color_load(s_gpu_fastpath *fp, s_gpu_image *const *colors, uint32_t count, s_gpu_image *depth,
                               uint32_t slot, s_gpu_image *source, e_gpu_color_load mode, s_gpu_fp_color_load *load)
{
    auto *vk = vk_of(fp);
    auto *src = reinterpret_cast<s_vulkan_image *>(source);
    if (slot >= count || slot >= 2 || count > VULKAN_MAX_COLOR_ATTACHMENTS || !colors[slot]) return false;
    auto *dst = reinterpret_cast<s_vulkan_image *>(colors[slot]);
    if (vk->untracked_commands || vk->occlusion_active || !src || src == dst ||
        !(src->desc.usage & VK_IMAGE_USAGE_SAMPLED_BIT) || src->desc.swizzle || src->desc.width != dst->desc.width ||
        src->desc.height != dst->desc.height || src->desc.array_layers != 1 || src->desc.mip_levels != 1)
        return false;
    const uint32_t linear = vk->pwl_float16 ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R16G16B16A16_UNORM;
    const uint32_t codes = VK_FORMAT_B8G8R8A8_UNORM;
    const bool copy_fmt_ok = src->desc.format == dst->desc.format &&
                             (src->desc.format == linear || src->desc.format == codes ||
                              src->desc.format == VK_FORMAT_R16G16B16A16_SFLOAT ||
                              src->desc.format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 ||
                              src->desc.format == VK_FORMAT_R8G8B8A8_UNORM);
    if ((mode == k_gpu_color_load_copy && !copy_fmt_ok) ||
        (mode == k_gpu_color_load_pwl_decode && (src->desc.format != codes || dst->desc.format != linear)) ||
        (mode == k_gpu_color_load_pwl_encode && (src->desc.format != linear || dst->desc.format != codes)))
        return false;
    s_vulkan_color_load_key key = {};
    key.slot = slot;
    key.mode = mode;
    key.color_count = count;
    for (uint32_t i = 0; i < count; ++i) {
        auto *a = reinterpret_cast<s_vulkan_image *>(colors[i]);
        if (a && (a == src || a->desc.width < dst->desc.width || a->desc.height < dst->desc.height)) return false;
        key.colors[i] = a ? a->desc.format : uint32_t(VK_FORMAT_UNDEFINED);
    }
    if (auto *z = reinterpret_cast<s_vulkan_image *>(depth)) {
        if (z->desc.width < dst->desc.width || z->desc.height < dst->desc.height) return false;
        key.depth = z->desc.format;
    }
    s_vulkan_pipeline *pipeline = nullptr;
    for (auto &entry : vk->color_load_pipelines) {
        if (entry.used && memcmp(&entry.key, &key, sizeof(key))) continue;
        if (!entry.used) {
            entry.key = key;
            entry.used = true;
            VkPhysicalDeviceFeatures2 features = {};
            features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            vk->vk.vkGetPhysicalDeviceFeatures2(vk->physical_device, &features);
            if (count > 1 && !features.features.independentBlend) return false;
            s_vulkan_graphics_state state;
            vulkan_graphics_state_default(&state, VK_FORMAT_UNDEFINED, key.depth);
            state.color_attachment_count = count;
            for (uint32_t i = 0; i < count; ++i) {
                state.color_formats[i] = key.colors[i];
                state.blend[i].write_mask = i == slot ? 15u : 0u;
            }
            const s_vulkan_layout_binding binding = {0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1,
                                                     VK_SHADER_STAGE_FRAGMENT_BIT};
            const auto set_layout = vulkan_descriptor_set_layout_get(vk, &binding, 1);
            const auto layout = set_layout ? vulkan_pipeline_layout_get(vk, &set_layout, 1) : VK_NULL_HANDLE;
            if (!layout) return false;
            struct s_code {
                const uint32_t *words;
                size_t size;
            };
            static const s_code ps[2][3] = {{{k_load_ps_0_0, sizeof(k_load_ps_0_0)},
                                             {k_load_ps_0_1, sizeof(k_load_ps_0_1)},
                                             {k_load_ps_0_2, sizeof(k_load_ps_0_2)}},
                                            {{k_load_ps_1_0, sizeof(k_load_ps_1_0)},
                                             {k_load_ps_1_1, sizeof(k_load_ps_1_1)},
                                             {k_load_ps_1_2, sizeof(k_load_ps_1_2)}}};
            const s_vulkan_shader_stage stages[] = {
                {VK_SHADER_STAGE_VERTEX_BIT, vulkan_shader_module_create(vk, k_load_vs, sizeof(k_load_vs)), "main"},
                {VK_SHADER_STAGE_FRAGMENT_BIT,
                 vulkan_shader_module_create(vk, ps[slot][mode].words, ps[slot][mode].size), "main"}};
            if (stages[0].module && stages[1].module)
                entry.pipeline = vulkan_graphics_pipeline_create_stages(vk, stages, 2, layout, &state, 0);
            for (auto &stage : stages)
                vulkan_shader_module_destroy(vk, stage.module);
        }
        pipeline = entry.pipeline;
        break;
    }
    if (!pipeline) return false;
    auto set = vulkan_descriptor_set_allocate(vk, pipeline->set_layouts[0], 1);
    if (!set) return false;
    VkDescriptorImageInfo image = {};
    image.imageView = src->view;
    image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write = {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = set;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    write.pImageInfo = &image;
    vk->vk.vkUpdateDescriptorSets(vk->device, 1, &write, 0, nullptr);
    *load = {source, pipeline, vulkan_gpu_detail::handle_cast<gpu_bind_group>(set), slot};
    return true;
}

void gpu_fp_begin_color_load(s_gpu_fastpath *fp, const s_gpu_fp_color_load &load)
{
    auto *vk = vk_of(fp);
    if (vk->rendering) vulkan_cmd_end_rendering(vk);
    vulkan_cmd_flush_memexports(vk);
    vulkan_cmd_snapshot_sampleable(vk, reinterpret_cast<s_vulkan_image *>(load.source));
    vk->color_load_mask = 1u << load.slot;
}

void gpu_fp_finish_color_load(s_gpu_fastpath *fp, const s_gpu_fp_color_load &load)
{
    auto *vk = vk_of(fp);
    vk->color_load_mask = 0;
    if (!vk->rendering) return;
    auto *pipeline = static_cast<s_vulkan_pipeline *>(load.pipeline);
    vulkan_cmd_bind_pipeline_native(vk, pipeline);
    vulkan_cmd_bind_group_native(vk, pipeline, 0, vulkan_gpu_native_bind_group(load.set), 0, nullptr);
    vulkan_cmd_draw(vk, 3, 1, 0, 0);
}

void gpu_fp_color_snapshot_sampleable(s_gpu_fastpath *fp, s_gpu_image *image)
{
    vulkan_cmd_snapshot_sampleable(vk_of(fp), reinterpret_cast<s_vulkan_image *>(image));
}

bool gpu_fp_image_layout_is_general(const s_gpu_image *image)
{
    return reinterpret_cast<const s_vulkan_image *>(image)->layout == VK_IMAGE_LAYOUT_GENERAL;
}

bool gpu_fp_transfer_clear_depth(s_gpu_fastpath *fp, s_gpu_image *image, uint32_t flags, float depth, uint32_t stencil)
{
    static_assert(uint32_t(k_gpu_clear_depth) == uint32_t(k_vulkan_clear_depth) &&
                  uint32_t(k_gpu_clear_stencil) == uint32_t(k_vulkan_clear_stencil));
    return vulkan_cmd_transfer_clear_depth(vk_of(fp), reinterpret_cast<s_vulkan_image *>(image), flags, depth, stencil);
}

bool gpu_fp_image_layout_is_undefined(const s_gpu_image *image)
{
    return reinterpret_cast<const s_vulkan_image *>(image)->layout == VK_IMAGE_LAYOUT_UNDEFINED;
}

#ifdef HALO3_64BIT
namespace {

s_vulkan_pipeline *g_cropped_depth_pipeline;

// Crop variant of depth_gather.hlsl, built with dxc -O3 -spirv -fspv-target-env=vulkan1.1.
// At scale 1, sample_zero(c) is c + (c & ~1u). Add the crop origin before mapping either axis.
// Each invocation writes up to four floats and one packed stencil word, using the cropped row pitch.
// The third and fourth uniform words are source_x/y, followed by gather_rows.
static const uint32_t k_cropped_depth_spirv[] = {
    0x07230203u, 0x00010300u, 0x00070000u, 0x0000007cu, 0x00000000u, 0x00020011u, 0x00000001u, 0x0006000bu,
    0x00000001u, 0x4c534c47u, 0x6474732eu, 0x3035342eu, 0x00000000u, 0x0003000eu, 0x00000000u, 0x00000001u,
    0x0006000fu, 0x00000005u, 0x00000002u, 0x6e69616du, 0x00000000u, 0x00000003u, 0x00060010u, 0x00000002u,
    0x00000011u, 0x00000008u, 0x00000008u, 0x00000001u, 0x00040047u, 0x00000003u, 0x0000000bu, 0x0000001cu,
    0x00040047u, 0x00000004u, 0x00000022u, 0x00000000u, 0x00040047u, 0x00000004u, 0x00000021u, 0x00000000u,
    0x00040047u, 0x00000005u, 0x00000022u, 0x00000000u, 0x00040047u, 0x00000005u, 0x00000021u, 0x00000001u,
    0x00040047u, 0x00000006u, 0x00000022u, 0x00000000u, 0x00040047u, 0x00000006u, 0x00000021u, 0x00000002u,
    0x00040047u, 0x00000007u, 0x00000022u, 0x00000000u, 0x00040047u, 0x00000007u, 0x00000021u, 0x00000003u,
    0x00040047u, 0x00000008u, 0x00000006u, 0x00000004u, 0x00050048u, 0x00000009u, 0x00000000u, 0x00000023u,
    0x00000000u, 0x00030047u, 0x00000009u, 0x00000002u, 0x00050048u, 0x0000000au, 0x00000000u, 0x00000023u,
    0x00000000u, 0x00050048u, 0x0000000au, 0x00000001u, 0x00000023u, 0x00000004u, 0x00050048u, 0x0000000au,
    0x00000002u, 0x00000023u, 0x00000008u, 0x00050048u, 0x0000000au, 0x00000003u, 0x00000023u, 0x0000000cu,
    0x00050048u, 0x0000000au, 0x00000004u, 0x00000023u, 0x00000010u, 0x00030047u, 0x0000000au, 0x00000002u,
    0x00040015u, 0x0000000bu, 0x00000020u, 0x00000001u, 0x0004002bu, 0x0000000bu, 0x0000000cu, 0x00000000u,
    0x00040015u, 0x0000000du, 0x00000020u, 0x00000000u, 0x0004002bu, 0x0000000du, 0x0000000eu, 0x00000004u,
    0x00020014u, 0x0000000fu, 0x00030029u, 0x0000000fu, 0x00000010u, 0x0004002bu, 0x0000000bu, 0x00000011u,
    0x00000001u, 0x0004002bu, 0x0000000du, 0x00000012u, 0x00000003u, 0x0004002bu, 0x0000000bu, 0x00000013u,
    0x00000003u, 0x0004002bu, 0x0000000bu, 0x00000014u, 0x00000004u, 0x0004002bu, 0x0000000du, 0x00000015u,
    0x00000000u, 0x0004002bu, 0x0000000bu, 0x00000016u, 0x00000002u, 0x0004002bu, 0x0000000du, 0x00000017u,
    0x00000002u, 0x0004002bu, 0x0000000du, 0x00000018u, 0x000000ffu, 0x0004002bu, 0x0000000du, 0x00000019u,
    0x00000008u, 0x0004002bu, 0x0000000du, 0x0000001au, 0x0000001fu, 0x0004002bu, 0x0000000du, 0x0000001bu,
    0x00000001u, 0x00030016u, 0x0000001cu, 0x00000020u, 0x00090019u, 0x0000001du, 0x0000001cu, 0x00000001u,
    0x00000002u, 0x00000000u, 0x00000000u, 0x00000001u, 0x00000000u, 0x00040020u, 0x0000001eu, 0x00000000u,
    0x0000001du, 0x00090019u, 0x0000001fu, 0x0000000du, 0x00000001u, 0x00000002u, 0x00000000u, 0x00000000u,
    0x00000001u, 0x00000000u, 0x00040020u, 0x00000020u, 0x00000000u, 0x0000001fu, 0x0003001du, 0x00000008u,
    0x0000000du, 0x0003001eu, 0x00000009u, 0x00000008u, 0x00040020u, 0x00000021u, 0x0000000cu, 0x00000009u,
    0x0007001eu, 0x0000000au, 0x0000000du, 0x0000000du, 0x0000000du, 0x0000000du, 0x0000000du, 0x00040020u,
    0x00000022u, 0x00000002u, 0x0000000au, 0x00040017u, 0x00000023u, 0x0000000du, 0x00000003u, 0x00040020u,
    0x00000024u, 0x00000001u, 0x00000023u, 0x00020013u, 0x00000025u, 0x00030021u, 0x00000026u, 0x00000025u,
    0x00040017u, 0x00000027u, 0x0000000bu, 0x00000003u, 0x00040020u, 0x00000028u, 0x00000002u, 0x0000000du,
    0x00040017u, 0x00000029u, 0x0000000bu, 0x00000002u, 0x00040017u, 0x0000002au, 0x0000001cu, 0x00000004u,
    0x00040020u, 0x0000002bu, 0x0000000cu, 0x0000000du, 0x00040017u, 0x0000002cu, 0x0000000du, 0x00000004u,
    0x0004003bu, 0x0000001eu, 0x00000004u, 0x00000000u, 0x0004003bu, 0x00000020u, 0x00000005u, 0x00000000u,
    0x0004003bu, 0x00000021u, 0x00000006u, 0x0000000cu, 0x0004003bu, 0x00000022u, 0x00000007u, 0x00000002u,
    0x0004003bu, 0x00000024u, 0x00000003u, 0x00000001u, 0x0004002bu, 0x0000000du, 0x0000002du, 0xfffffffcu,
    0x0004002bu, 0x0000000du, 0x0000002eu, 0xfffffffeu, 0x00050036u, 0x00000025u, 0x00000002u, 0x00000000u,
    0x00000026u, 0x000200f8u, 0x0000002fu, 0x0004003du, 0x00000023u, 0x00000030u, 0x00000003u, 0x000300f7u,
    0x00000031u, 0x00000000u, 0x000300fbu, 0x00000015u, 0x00000032u, 0x000200f8u, 0x00000032u, 0x00050051u,
    0x0000000du, 0x00000033u, 0x00000030u, 0x00000000u, 0x00050084u, 0x0000000du, 0x00000034u, 0x00000033u,
    0x0000000eu, 0x00050041u, 0x00000028u, 0x00000035u, 0x00000007u, 0x0000000cu, 0x0004003du, 0x0000000du,
    0x00000036u, 0x00000035u, 0x000500b0u, 0x0000000fu, 0x00000037u, 0x00000034u, 0x00000036u, 0x000300f7u,
    0x00000038u, 0x00000000u, 0x000400fau, 0x00000037u, 0x00000039u, 0x00000038u, 0x000200f8u, 0x00000039u,
    0x00050051u, 0x0000000du, 0x0000003au, 0x00000030u, 0x00000001u, 0x00050041u, 0x00000028u, 0x0000003bu,
    0x00000007u, 0x00000011u, 0x0004003du, 0x0000000du, 0x0000003cu, 0x0000003bu, 0x000500aeu, 0x0000000fu,
    0x0000003du, 0x0000003au, 0x0000003cu, 0x000200f9u, 0x00000038u, 0x000200f8u, 0x00000038u, 0x000700f5u,
    0x0000000fu, 0x0000003eu, 0x00000010u, 0x00000032u, 0x0000003du, 0x00000039u, 0x000300f7u, 0x0000003fu,
    0x00000000u, 0x000400fau, 0x0000003eu, 0x00000040u, 0x0000003fu, 0x000200f8u, 0x00000040u, 0x000200f9u,
    0x00000031u, 0x000200f8u, 0x0000003fu, 0x00050080u, 0x0000000du, 0x00000041u, 0x00000036u, 0x00000012u,
    0x000500c7u, 0x0000000du, 0x00000042u, 0x00000041u, 0x0000002du, 0x00050051u, 0x0000000du, 0x00000043u,
    0x00000030u, 0x00000001u, 0x00050084u, 0x0000000du, 0x00000044u, 0x00000043u, 0x00000042u, 0x00050080u,
    0x0000000du, 0x00000045u, 0x00000044u, 0x00000034u, 0x00050041u, 0x00000028u, 0x00000046u, 0x00000007u,
    0x00000013u, 0x0004003du, 0x0000000du, 0x00000047u, 0x00000046u, 0x00050080u, 0x0000000du, 0x00000048u,
    0x00000047u, 0x00000043u, 0x00050041u, 0x00000028u, 0x00000049u, 0x00000007u, 0x00000014u, 0x0004003du,
    0x0000000du, 0x0000004au, 0x00000049u, 0x000500abu, 0x0000000fu, 0x0000004bu, 0x0000004au, 0x00000015u,
    0x000300f7u, 0x0000004cu, 0x00000000u, 0x000400fau, 0x0000004bu, 0x0000004du, 0x0000004eu, 0x000200f8u,
    0x0000004du, 0x000500c7u, 0x0000000du, 0x0000004fu, 0x00000048u, 0x0000002eu, 0x00050080u, 0x0000000du,
    0x00000050u, 0x00000048u, 0x0000004fu, 0x000200f9u, 0x0000004cu, 0x000200f8u, 0x0000004eu, 0x000200f9u,
    0x0000004cu, 0x000200f8u, 0x0000004cu, 0x000700f5u, 0x0000000du, 0x00000051u, 0x00000050u, 0x0000004du,
    0x00000048u, 0x0000004eu, 0x00050082u, 0x0000000du, 0x00000052u, 0x00000036u, 0x00000034u, 0x0007000cu,
    0x0000000du, 0x00000053u, 0x00000001u, 0x00000026u, 0x00000052u, 0x0000000eu, 0x000200f9u, 0x00000054u,
    0x000200f8u, 0x00000054u, 0x000700f5u, 0x0000000du, 0x00000055u, 0x00000015u, 0x0000004cu, 0x00000056u,
    0x00000057u, 0x000700f5u, 0x0000000du, 0x00000058u, 0x00000015u, 0x0000004cu, 0x00000059u, 0x00000057u,
    0x000500b0u, 0x0000000fu, 0x0000005au, 0x00000058u, 0x00000053u, 0x000400f6u, 0x0000005bu, 0x00000057u,
    0x00000002u, 0x000400fau, 0x0000005au, 0x00000057u, 0x0000005bu, 0x000200f8u, 0x00000057u, 0x00050041u,
    0x00000028u, 0x0000005cu, 0x00000007u, 0x00000016u, 0x0004003du, 0x0000000du, 0x0000005du, 0x0000005cu,
    0x00050080u, 0x0000000du, 0x0000005eu, 0x0000005du, 0x00000034u, 0x00050080u, 0x0000000du, 0x0000005fu,
    0x0000005eu, 0x00000058u, 0x000500c7u, 0x0000000du, 0x00000060u, 0x0000005fu, 0x0000002eu, 0x00050080u,
    0x0000000du, 0x00000061u, 0x0000005fu, 0x00000060u, 0x0004007cu, 0x0000000bu, 0x00000062u, 0x00000061u,
    0x0004007cu, 0x0000000bu, 0x00000063u, 0x00000051u, 0x00060050u, 0x00000027u, 0x00000064u, 0x00000062u,
    0x00000063u, 0x0000000cu, 0x00050080u, 0x0000000du, 0x00000065u, 0x00000045u, 0x00000058u, 0x00050084u,
    0x0000000du, 0x00000066u, 0x00000065u, 0x0000000eu, 0x000500c2u, 0x0000000du, 0x00000067u, 0x00000066u,
    0x00000017u, 0x0007004fu, 0x00000029u, 0x00000068u, 0x00000064u, 0x00000064u, 0x00000000u, 0x00000001u,
    0x0004003du, 0x0000001du, 0x00000069u, 0x00000004u, 0x0007005fu, 0x0000002au, 0x0000006au, 0x00000069u,
    0x00000068u, 0x00000002u, 0x0000000cu, 0x00050051u, 0x0000001cu, 0x0000006bu, 0x0000006au, 0x00000000u,
    0x0004007cu, 0x0000000du, 0x0000006cu, 0x0000006bu, 0x00060041u, 0x0000002bu, 0x0000006du, 0x00000006u,
    0x00000015u, 0x00000067u, 0x0003003eu, 0x0000006du, 0x0000006cu, 0x0004003du, 0x0000001fu, 0x0000006eu,
    0x00000005u, 0x0007005fu, 0x0000002cu, 0x0000006fu, 0x0000006eu, 0x00000068u, 0x00000002u, 0x0000000cu,
    0x00050051u, 0x0000000du, 0x00000070u, 0x0000006fu, 0x00000000u, 0x000500c7u, 0x0000000du, 0x00000071u,
    0x00000070u, 0x00000018u, 0x00050084u, 0x0000000du, 0x00000072u, 0x00000058u, 0x00000019u, 0x000500c7u,
    0x0000000du, 0x00000073u, 0x00000072u, 0x0000001au, 0x000500c4u, 0x0000000du, 0x00000074u, 0x00000071u,
    0x00000073u, 0x000500c5u, 0x0000000du, 0x00000056u, 0x00000055u, 0x00000074u, 0x00050080u, 0x0000000du,
    0x00000059u, 0x00000058u, 0x0000001bu, 0x000200f9u, 0x00000054u, 0x000200f8u, 0x0000005bu, 0x00050041u,
    0x00000028u, 0x00000075u, 0x00000007u, 0x00000011u, 0x0004003du, 0x0000000du, 0x00000076u, 0x00000075u,
    0x00050084u, 0x0000000du, 0x00000077u, 0x00000042u, 0x00000076u, 0x00050084u, 0x0000000du, 0x00000078u,
    0x00000077u, 0x0000000eu, 0x00050080u, 0x0000000du, 0x00000079u, 0x00000078u, 0x00000045u, 0x000500c2u,
    0x0000000du, 0x0000007au, 0x00000079u, 0x00000017u, 0x00060041u, 0x0000002bu, 0x0000007bu, 0x00000006u,
    0x00000015u, 0x0000007au, 0x0003003eu, 0x0000007bu, 0x00000055u, 0x000200f9u, 0x00000031u, 0x000200f8u,
    0x00000031u, 0x000100fdu, 0x00010038u,
};

VkImageView cropped_depth_stencil_view(s_vulkan_backend *backend, s_vulkan_image *image)
{
    if (!image->stencil_view) {
        VkImageViewCreateInfo view = {};
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = image->image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = (VkFormat)image->desc.format;
        view.subresourceRange = { VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1 };
        if (backend->vk.vkCreateImageView(backend->device, &view, 0, &image->stencil_view) != VK_SUCCESS)
            return VK_NULL_HANDLE;
    }
    return image->stencil_view;
}

void cropped_depth_transition(s_vulkan_backend *backend, VkCommandBuffer command_buffer, s_vulkan_image *image,
                              VkImageLayout layout, VkPipelineStageFlags2 stages, VkAccessFlags2 access,
                              const VkMemoryBarrier2 *memory)
{
    if (layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) image->clear_serial = image->copied_clear_serial = 0;
    image->pending_stores[0] = image->pending_stores[1] = nullptr;
    VkDependencyInfo dependency = {};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.memoryBarrierCount = memory != 0 ? 1u : 0u;
    dependency.pMemoryBarriers = memory;
    VkImageMemoryBarrier2 barrier = {};
    if (image->layout != (uint32_t)layout || layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
        barrier.dstStageMask = stages;
        barrier.dstAccessMask = access;
        barrier.oldLayout = (VkImageLayout)image->layout;
        barrier.newLayout = layout;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = image->image;
        barrier.subresourceRange = { image->aspect, 0, image->desc.mip_levels, 0, image->desc.array_layers };
        dependency.imageMemoryBarrierCount = 1;
        dependency.pImageMemoryBarriers = &barrier;
        image->layout = layout;
        image->attachment_dirty = 0;
    }
    backend->commands.barrier(backend->vk.vkCmdPipelineBarrier2, command_buffer, dependency);
    backend->bind_counters.barriers++;
}

} // namespace

bool gpu_fp_cropped_depth_pipeline_ready(void)
{
    return g_cropped_depth_pipeline != 0;
}

bool gpu_fp_cropped_depth_create_pipeline(s_gpu_fastpath *fp)
{
    if (g_cropped_depth_pipeline != 0)
        return true;
    s_vulkan_backend *backend = vk_of(fp);
    const s_vulkan_layout_binding bindings[] = {
        { 0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT },
        { 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT },
        { 2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT },
        { 3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT },
    };
    const VkDescriptorSetLayout set = vulkan_descriptor_set_layout_get(backend, bindings, 4);
    const VkPipelineLayout layout = set ? vulkan_pipeline_layout_get(backend, &set, 1) : VK_NULL_HANDLE;
    if (!layout)
        return false;
    const VkShaderModule module = vulkan_shader_module_create(backend, k_cropped_depth_spirv,
                                                               sizeof(k_cropped_depth_spirv));
    if (module) {
        g_cropped_depth_pipeline = vulkan_compute_pipeline_create(backend, module, "main", layout);
        vulkan_shader_module_destroy(backend, module);
    }
    return g_cropped_depth_pipeline != 0;
}

void gpu_fp_cropped_depth_destroy_pipeline(s_gpu_fastpath *fp)
{
    if (g_cropped_depth_pipeline != 0) {
        vulkan_pipeline_destroy(vk_of(fp), g_cropped_depth_pipeline);
        g_cropped_depth_pipeline = 0;
    }
}

bool gpu_fp_cropped_depth_dispatch(s_gpu_fastpath *fp, s_gpu_image *src_image, s_gpu_image *dst_image,
                                   s_gpu_buffer *ring_buffer, uint32_t params_offset, uint32_t params_size,
                                   uint32_t width, uint32_t height, uint32_t dest_x, uint32_t dest_y)
{
    s_vulkan_backend *backend = vk_of(fp);
    if (backend == 0 || g_cropped_depth_pipeline == 0)
        return false;
    const VkCommandBuffer cmd = vulkan_recording::recording_command_buffer(backend, "cropped_depth_gather");
    if (!cmd)
        return false;
    s_vulkan_image *src = reinterpret_cast<s_vulkan_image *>(src_image);
    s_vulkan_image *dst = reinterpret_cast<s_vulkan_image *>(dst_image);
    const uint32_t pitch = (width + 3u) & ~3u;
    const uint64_t pixels = (uint64_t)pitch * height;
    if (!src->sampled_view || (dst->desc.usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0 ||
        (uint64_t)dest_x + width > dst->desc.width || (uint64_t)dest_y + height > dst->desc.height ||
        pixels * 5u > backend->properties.limits.maxStorageBufferRange)
        return false;
    const VkImageView stencil = cropped_depth_stencil_view(backend, src);
    if (!stencil)
        return false;
    const s_vulkan_pipeline *pipeline = g_cropped_depth_pipeline;

    const uint32_t size = (uint32_t)(pixels * 5u);
    s_vulkan_buffer *&buffer = backend->depth_gather_buffer;
    if (!buffer || buffer->size < size) {
        s_vulkan_buffer *grown = vulkan_buffer_create(backend, size, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                                     VK_BUFFER_USAGE_TRANSFER_SRC_BIT, k_vulkan_memory_gpu);
        if (!grown)
            return false;
        vulkan_buffer_retire(backend, buffer);
        buffer = grown;
    }
    const VkDescriptorSet set = vulkan_descriptor_set_allocate(backend, vulkan_pipeline_set_layout(pipeline, 0), 1);
    if (!set)
        return false;

    const VkDescriptorImageInfo images[] = {
        { VK_NULL_HANDLE, src->sampled_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
        { VK_NULL_HANDLE, stencil, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
    };
    const VkDescriptorBufferInfo buffers[] = {
        { buffer->buffer, 0, size },
        { vulkan_gpu_native_buffer(ring_buffer)->buffer, params_offset, params_size },
    };
    VkWriteDescriptorSet writes[4] = {};
    for (uint32_t i = 0; i < 4; i++) {
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = set;
        writes[i].dstBinding = i;
        writes[i].descriptorCount = 1;
    }
    writes[0].descriptorType = writes[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    writes[0].pImageInfo = &images[0];
    writes[1].pImageInfo = &images[1];
    writes[2].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[2].pBufferInfo = &buffers[0];
    writes[3].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    writes[3].pBufferInfo = &buffers[1];
    backend->vk.vkUpdateDescriptorSets(backend->device, 4, writes, 0, 0);

    vulkan_cmd_flush_memexports(backend);
    const VkMemoryBarrier2 reuse = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT };
    cropped_depth_transition(backend, cmd, src, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                              backend->shader_stages, VK_ACCESS_2_SHADER_READ_BIT, &reuse);
    vulkan_cmd_bind_pipeline_native(backend, pipeline);
    vulkan_recording::record_descriptor_sets(backend, cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline->layout, 0, 1,
                                             &set, 0, 0);
    vulkan_cmd_dispatch_inline(backend, (width + 31u) / 32u, (height + 7u) / 8u, 1);

    const VkMemoryBarrier2 transfer = { VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, 0,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT };
    cropped_depth_transition(backend, cmd, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                              VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, &transfer);
    VkBufferImageCopy copies[2] = {};
    copies[0].bufferRowLength = pitch;
    copies[0].imageSubresource = { VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1 };
    copies[0].imageOffset = { (int32_t)dest_x, (int32_t)dest_y, 0 };
    copies[0].imageExtent = { width, height, 1 };
    copies[1] = copies[0];
    copies[1].bufferOffset = pixels * sizeof(float);
    copies[1].imageSubresource.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT;
    backend->commands.emit(backend->vk.vkCmdCopyBufferToImage, cmd, buffer->buffer, dst->image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 2, command_array(copies, 2));
    cropped_depth_transition(backend, cmd, dst, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                              backend->shader_stages, VK_ACCESS_2_SHADER_READ_BIT, 0);
    return true;
}
#else
bool gpu_fp_cropped_depth_pipeline_ready(void) { return false; }
bool gpu_fp_cropped_depth_create_pipeline(s_gpu_fastpath *) { return false; }
void gpu_fp_cropped_depth_destroy_pipeline(s_gpu_fastpath *) {}
bool gpu_fp_cropped_depth_dispatch(s_gpu_fastpath *, s_gpu_image *, s_gpu_image *, s_gpu_buffer *,
                                   uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) { return false; }
#endif

bool gpu_fp_decode_7e3(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_image *destination)
{
    if (fp == 0 || source == 0 || destination == 0)
        return false;
    return vulkan_cmd_decode_7e3(vk_of(fp), reinterpret_cast<s_vulkan_image *>(source),
                                 reinterpret_cast<s_vulkan_image *>(destination)) != 0;
}

bool gpu_fp_fxaa(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_image *destination, s_gpu_buffer *parameters,
                 uint32_t parameters_offset, uint32_t width, uint32_t height)
{
    if (fp == 0 || source == 0 || destination == 0 || parameters == 0)
        return false;
    return vulkan_cmd_fxaa(vk_of(fp), reinterpret_cast<s_vulkan_image *>(source),
                           reinterpret_cast<s_vulkan_image *>(destination),
                           reinterpret_cast<s_vulkan_buffer *>(parameters), parameters_offset, width, height) != 0;
}

bool gpu_fp_smaa(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_image *edges, s_gpu_image *weights,
                 s_gpu_image *destination, s_gpu_buffer *parameters, uint32_t parameters_offset, uint32_t width,
                 uint32_t height)
{
    if (fp == 0 || source == 0 || edges == 0 || weights == 0 || destination == 0 || parameters == 0)
        return false;
    return vulkan_cmd_smaa(vk_of(fp), reinterpret_cast<s_vulkan_image *>(source),
                           reinterpret_cast<s_vulkan_image *>(edges), reinterpret_cast<s_vulkan_image *>(weights),
                           reinterpret_cast<s_vulkan_image *>(destination),
                           reinterpret_cast<s_vulkan_buffer *>(parameters), parameters_offset, width, height) != 0;
}

uint64_t gpu_fp_device_local_bytes(const s_gpu_fastpath *fp)
{
    return fp ? vk_of(fp)->device_local_bytes : 0ull;
}

uint32_t gpu_fp_vram_pressure(s_gpu_fastpath *fp)
{
    if (!fp)
        return 0u;
    const s_vulkan_backend *vk = vk_of(fp);
    if (!vk->memory_budget || !vk->vk.vkGetPhysicalDeviceMemoryProperties2)
        return 0u;
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {};
    budget.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;
    VkPhysicalDeviceMemoryProperties2 props = {};
    props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2;
    props.pNext = &budget;
    vk->vk.vkGetPhysicalDeviceMemoryProperties2(vk->physical_device, &props);
    uint64_t total_usage = 0, total_budget = 0;
    uint64_t fallback_usage = 0, fallback_budget = 0;
    const uint32_t heaps = props.memoryProperties.memoryHeapCount;
    for (uint32_t h = 0; h < heaps && h < VK_MAX_MEMORY_HEAPS; ++h) {
        const VkMemoryHeap &heap = props.memoryProperties.memoryHeaps[h];
        if (!(heap.flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT))
            continue;
        fallback_usage += budget.heapUsage[h];
        fallback_budget += budget.heapBudget[h];
        // Ignore small (e.g., 256 MiB) BAR0 sub-heaps when a primary VRAM heap exists.
        if (heap.size >= (512ull << 20)) {
            total_usage += budget.heapUsage[h];
            total_budget += budget.heapBudget[h];
        }
    }
    if (total_budget == 0) {
        total_usage = fallback_usage;
        total_budget = fallback_budget;
    }
    if (vk->vram_budget_mb != 0) {
        const uint64_t cap = (uint64_t)vk->vram_budget_mb << 20;
        if (total_budget == 0 || cap < total_budget)
            total_budget = cap;
    }
    if (total_budget == 0)
        return 0u;
    const uint64_t pct = (total_usage * 100ull) / total_budget;
    return pct > 1000u ? 1000u : (uint32_t)pct;
}

bool gpu_fp_present_gamma(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_buffer *ramp, uint32_t ramp_offset,
                          bool packed_7e3)
{
    if (!fp || !source || !ramp)
        return false;
    return vulkan_cmd_present_gamma(vk_of(fp), reinterpret_cast<s_vulkan_image *>(source),
                                    reinterpret_cast<s_vulkan_buffer *>(ramp), ramp_offset,
                                    packed_7e3 ? 1u : 0u) != 0;
}

bool gpu_fp_swapchain_pre_transformed(const s_gpu_fastpath *fp)
{
    return fp != nullptr && vk_of(fp)->swapchain_pre_transform != 0u;
}

bool gpu_fp_swapchain_transform_changed(s_gpu_fastpath *fp)
{
    return fp != nullptr && vulkan_swapchain_transform_changed(vk_of(fp)) != 0u;
}
