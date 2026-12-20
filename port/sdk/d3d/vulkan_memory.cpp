// port/sdk/d3d/vulkan_memory.cpp: unified Vulkan memory sub-allocator (buffers + sampled textures),
// memory-type selection, buffer pool, and allocation telemetry.
//
// Sub-allocates small/medium buffers (<= 1 MiB) out of 4 MiB slabs (4 KiB pages, persistently mapped
// for HOST_VISIBLE slabs, separated by BDA flag) and sampled textures (<= 4 MiB) out of 16 MiB slabs
// (16 KiB pages). Keeping buffer slabs and image slabs separate guarantees bufferImageGranularity
// compliance on every GPU while keeping total vkAllocateMemory() calls far below the 4,096 driver limit.
#include "vulkan_internal.h"
#include "gpu_crt.h"

static constexpr uint32_t k_buffer_slab_page_bytes = 4096u;
static constexpr uint32_t k_buffer_slab_pages = 1024u; // 4 MiB per buffer slab
static constexpr uint32_t k_buffer_slab_bytes = k_buffer_slab_page_bytes * k_buffer_slab_pages;
static constexpr uint32_t k_buffer_suballoc_max_bytes = 1u << 20; // 1 MiB

static constexpr uint32_t k_texture_slab_page_bytes = 16384u;
static constexpr uint32_t k_texture_slab_pages = 1024u; // 16 MiB per texture slab
static constexpr uint32_t k_texture_slab_bytes = k_texture_slab_page_bytes * k_texture_slab_pages;
static constexpr uint32_t k_texture_suballoc_max_bytes = 4u << 20; // 4 MiB

static_assert(sizeof(((s_vulkan_buffer_slab *)0)->used) * 8u == k_buffer_slab_pages, "buffer slab bitmap size");
static_assert(sizeof(((s_vulkan_texture_memory *)0)->used) * 8u == k_texture_slab_pages, "texture slab bitmap size");

static inline uint32_t align_up_pages(uint32_t value, uint32_t align_pages)
{
    if (align_pages <= 1u)
        return value;
    if ((align_pages & (align_pages - 1u)) == 0u)
        return (value + align_pages - 1u) & ~(align_pages - 1u);
    const uint32_t rem = value % align_pages;
    return rem != 0u ? value + (align_pages - rem) : value;
}

static inline void bitmap_set_pages(uint32_t used[32], uint32_t start, uint32_t pages)
{
    uint32_t p = start;
    uint32_t rem = pages;
    while (rem != 0u) {
        const uint32_t word = p >> 5u;
        const uint32_t bit = p & 31u;
        const uint32_t take = (32u - bit) < rem ? (32u - bit) : rem;
        const uint32_t mask = (take == 32u) ? 0xffffffffu : (((1u << take) - 1u) << bit);
        used[word] |= mask;
        p += take;
        rem -= take;
    }
}

// Find a contiguous aligned run of `pages` free bits in a 1024-bit bitmap using word-level skipping.
static bool bitmap_alloc_pages(uint32_t used[32], uint32_t total_pages, uint32_t *first_free_word, uint32_t pages,
                               uint32_t align_pages, uint32_t *out_page)
{
    if (pages == 0u || pages > total_pages)
        return false;
    if (align_pages == 0u)
        align_pages = 1u;
    uint32_t start = align_up_pages((*first_free_word) << 5u, align_pages);
    while (start + pages <= total_pages) {
        uint32_t w = start >> 5u;
        const uint32_t b = start & 31u;
        if ((used[w] & (1u << b)) != 0u) {
            const uint32_t free_hi = (~used[w]) >> b;
            uint32_t next;
            if (free_hi != 0u) {
                next = start + (uint32_t)__builtin_ctz(free_hi);
            } else {
                ++w;
                while (w < 32u && used[w] == 0xffffffffu)
                    ++w;
                if (w >= 32u)
                    return false;
                next = (w << 5u) + (uint32_t)__builtin_ctz(~used[w]);
            }
            start = align_up_pages(next, align_pages);
            continue;
        }

        uint32_t run = 0u;
        uint32_t pos = start;
        while (run < pages) {
            const uint32_t pw = pos >> 5u;
            const uint32_t pb = pos & 31u;
            const uint32_t occ = used[pw] >> pb;
            if (occ == 0u) {
                const uint32_t avail = 32u - pb;
                const uint32_t step = (pages - run) < avail ? (pages - run) : avail;
                run += step;
                pos += step;
            } else {
                const uint32_t free_bits = (uint32_t)__builtin_ctz(occ);
                if (run + free_bits >= pages) {
                    run = pages;
                    break;
                }
                start = align_up_pages(pos + free_bits + 1u, align_pages);
                break;
            }
        }
        if (run == pages) {
            bitmap_set_pages(used, start, pages);
            while (*first_free_word < 32u && used[*first_free_word] == 0xffffffffu)
                ++(*first_free_word);
            *out_page = start;
            return true;
        }
    }
    return false;
}

static void bitmap_free_pages(uint32_t used[32], uint32_t *first_free_word, uint32_t start, uint32_t pages)
{
    uint32_t p = start;
    uint32_t rem = pages;
    while (rem != 0u) {
        const uint32_t word = p >> 5u;
        const uint32_t bit = p & 31u;
        const uint32_t take = (32u - bit) < rem ? (32u - bit) : rem;
        const uint32_t mask = (take == 32u) ? 0xffffffffu : (((1u << take) - 1u) << bit);
        used[word] &= ~mask;
        p += take;
        rem -= take;
    }
    const uint32_t freed_word = start >> 5u;
    if (freed_word < *first_free_word)
        *first_free_word = freed_word;
}

uint32_t vulkan_find_memory_type_ex(const s_vulkan_backend *backend, uint32_t type_bits, uint32_t required,
                                    uint32_t preferred, uint32_t avoid)
{
    const VkPhysicalDeviceMemoryProperties &memory = backend->memory_properties;
    uint32_t pref_any = VULKAN_NO_MEMORY_TYPE;
    uint32_t fallback = VULKAN_NO_MEMORY_TYPE;
    for (uint32_t i = 0; i < memory.memoryTypeCount; i++) {
        const uint32_t flags = memory.memoryTypes[i].propertyFlags;
        if ((type_bits & (1u << i)) == 0 || (flags & required) != required)
            continue;
        if ((flags & preferred) == preferred) {
            if (avoid == 0 || (flags & avoid) == 0)
                return i;
            if (pref_any == VULKAN_NO_MEMORY_TYPE)
                pref_any = i;
        }
        if (fallback == VULKAN_NO_MEMORY_TYPE)
            fallback = i;
    }
    return pref_any != VULKAN_NO_MEMORY_TYPE ? pref_any : fallback;
}

extern "C" uint32_t vulkan_find_memory_type(const s_vulkan_backend *backend, uint32_t type_bits, uint32_t required,
                                            uint32_t preferred)
{
    return vulkan_find_memory_type_ex(backend, type_bits, required, preferred, 0);
}

VkDeviceMemory vulkan_alloc_device_memory(s_vulkan_backend *backend, const VkMemoryRequirements &requirements,
                                          uint32_t required, uint32_t preferred, uint32_t *out_flags,
                                          bool device_address, const void *allocation_next, uint32_t avoid,
                                          bool log_failure)
{
    uint32_t type = vulkan_find_memory_type_ex(backend, requirements.memoryTypeBits, required, preferred, avoid);
    if (type == VULKAN_NO_MEMORY_TYPE) {
        if (log_failure)
            vulkan_log(backend, "vulkan: no memory type with flags 0x%x for type bits 0x%x", required,
                       requirements.memoryTypeBits);
        return VK_NULL_HANDLE;
    }
    VkMemoryAllocateInfo allocate = {};
    allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocate.allocationSize = requirements.size;
    allocate.memoryTypeIndex = type;
    allocate.pNext = allocation_next;
    VkMemoryAllocateFlagsInfo allocate_flags = {};
    if (device_address && backend->device_address) {
        allocate_flags.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
        allocate_flags.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        allocate_flags.pNext = allocation_next;
        allocate.pNext = &allocate_flags;
    }
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkResult result = backend->vk.vkAllocateMemory(backend->device, &allocate, 0, &memory);
    if (result == VK_ERROR_OUT_OF_DEVICE_MEMORY && backend->buffer_pool_count != 0) {
        vulkan_buffer_pool_trim(backend, true);
        result = backend->vk.vkAllocateMemory(backend->device, &allocate, 0, &memory);
    }
    if (result == VK_ERROR_OUT_OF_DEVICE_MEMORY && (required & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0) {
        const uint32_t sys_required = required & ~VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        const uint32_t sys_avoid = avoid | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT;
        const uint32_t fallback_type =
            vulkan_find_memory_type_ex(backend, requirements.memoryTypeBits, sys_required, 0, sys_avoid);
        if (fallback_type != VULKAN_NO_MEMORY_TYPE && fallback_type != type) {
            allocate.memoryTypeIndex = fallback_type;
            result = backend->vk.vkAllocateMemory(backend->device, &allocate, 0, &memory);
            if (result == VK_SUCCESS)
                type = fallback_type;
        }
    }
    if (result != VK_SUCCESS) {
        static uint32_t s_oom_logs = 0;
        if (log_failure && (s_oom_logs < 16u || (s_oom_logs & (s_oom_logs - 1u)) == 0u)) {
            vulkan_log(backend, "vulkan: vkAllocateMemory(%u bytes) failed: %s (count=%u)",
                       (uint32_t)requirements.size, vulkan_result_string(result), s_oom_logs + 1u);
        }
        s_oom_logs++;
        return VK_NULL_HANDLE;
    }
    backend->allocation_count++;
    backend->memory_allocations++;
    const uint32_t limit = backend->properties.limits.maxMemoryAllocationCount;
    if (limit > 10u && backend->allocation_count == limit - limit / 10u)
        vulkan_log(backend, "vulkan: %u memory allocations, near the device limit of %u", backend->allocation_count,
                   limit);
    *out_flags = backend->memory_properties.memoryTypes[type].propertyFlags;
    return memory;
}

void vulkan_free_device_memory(s_vulkan_backend *backend, VkDeviceMemory memory)
{
    if (memory != VK_NULL_HANDLE) {
        backend->vk.vkFreeMemory(backend->device, memory, 0);
        backend->allocation_count--;
    }
}

static uint32_t preferred_image_memory(const s_vulkan_image *image)
{
    return (image->desc.usage & VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT)
               ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT
               : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
}

// ---- texture slab sub-allocator (16 KiB pages, 16 MiB slabs) ----

VkDeviceMemory vulkan_alloc_texture_memory(s_vulkan_backend *backend, s_vulkan_image *image,
                                           VkMemoryRequirements requirements, VkDeviceSize *out_offset)
{
    *out_offset = 0;
    uint32_t flags = 0;
    VkMemoryDedicatedRequirements dedicated = {};
    dedicated.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_REQUIREMENTS;
    const PFN_vkGetImageMemoryRequirements2 get_requirements = backend->vk.vkGetImageMemoryRequirements2;
    if (get_requirements) {
        VkImageMemoryRequirementsInfo2 query = {};
        query.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_REQUIREMENTS_INFO_2;
        query.image = image->image;
        VkMemoryRequirements2 result = {};
        result.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2;
        result.pNext = &dedicated;
        get_requirements(backend->device, &query, &result);
        requirements = result.memoryRequirements;
    }
    const uint32_t sampled_usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    const bool suballoc_eligible =
        !dedicated.requiresDedicatedAllocation && !dedicated.prefersDedicatedAllocation &&
        (image->desc.usage == sampled_usage ||
         image->desc.usage == (sampled_usage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) &&
        requirements.size > 0 && requirements.size <= k_texture_suballoc_max_bytes &&
        requirements.alignment <= 262144u;
    if (suballoc_eligible) {
        const uint32_t type = vulkan_find_memory_type(backend, requirements.memoryTypeBits,
                                                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (type != VULKAN_NO_MEMORY_TYPE) {
            const uint32_t pages =
                (uint32_t)((requirements.size + k_texture_slab_page_bytes - 1u) / k_texture_slab_page_bytes);
            const uint32_t align_pages =
                requirements.alignment <= k_texture_slab_page_bytes
                    ? 1u
                    : (uint32_t)((requirements.alignment + k_texture_slab_page_bytes - 1u) / k_texture_slab_page_bytes);
            for (s_vulkan_texture_memory *block = backend->texture_memory; block; block = block->next) {
                if (block->type != type || block->free_pages < pages)
                    continue;
                uint32_t start_page = 0;
                if (bitmap_alloc_pages(block->used, k_texture_slab_pages, &block->first_free_word, pages, align_pages,
                                       &start_page)) {
                    image->texture_memory = block;
                    image->memory_page = start_page;
                    image->memory_pages = pages;
                    block->free_pages -= pages;
                    ++block->live;
                    ++backend->texture_suballocations;
                    *out_offset = (VkDeviceSize)start_page * k_texture_slab_page_bytes;
                    return block->memory;
                }
            }
            s_vulkan_texture_memory *block = (s_vulkan_texture_memory *)calloc(1, sizeof(*block));
            if (block) {
                VkMemoryRequirements slab = requirements;
                slab.size = k_texture_slab_bytes;
                slab.memoryTypeBits = 1u << type;
                block->memory = vulkan_alloc_device_memory(backend, slab, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &flags, false, 0, 0,
                                                           false);
                if (block->memory != VK_NULL_HANDLE) {
                    block->type = type;
                    block->live = 1;
                    block->free_pages = k_texture_slab_pages;
                    block->first_free_word = 0;
                    uint32_t start_page = 0;
                    bitmap_alloc_pages(block->used, k_texture_slab_pages, &block->first_free_word, pages, align_pages,
                                       &start_page);
                    block->free_pages -= pages;
                    block->next = backend->texture_memory;
                    backend->texture_memory = block;
                    ++backend->texture_slab_count;
                    image->texture_memory = block;
                    image->memory_page = start_page;
                    image->memory_pages = pages;
                    ++backend->texture_suballocations;
                    *out_offset = (VkDeviceSize)start_page * k_texture_slab_page_bytes;
                    return block->memory;
                }
                free(block);
            }
        }
    }
    VkMemoryDedicatedAllocateInfo allocation = {};
    allocation.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
    allocation.image = image->image;
    const void *next =
        (dedicated.requiresDedicatedAllocation || dedicated.prefersDedicatedAllocation) ? &allocation : 0;
    return vulkan_alloc_device_memory(backend, requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                      preferred_image_memory(image), &flags, false, next, 0, true);
}

void vulkan_release_texture_memory(s_vulkan_backend *backend, s_vulkan_image *image)
{
    s_vulkan_texture_memory *block = image->texture_memory;
    if (!block) {
        vulkan_free_device_memory(backend, image->memory);
        return;
    }
    bitmap_free_pages(block->used, &block->first_free_word, image->memory_page, image->memory_pages);
    block->free_pages += image->memory_pages;
    image->texture_memory = nullptr;
    if (backend->texture_suballocations != 0u)
        --backend->texture_suballocations;
    if (--block->live == 0u) {
        s_vulkan_texture_memory **link = &backend->texture_memory;
        while (*link && *link != block)
            link = &(*link)->next;
        if (*link == block)
            *link = block->next;
        if (backend->texture_slab_count != 0u)
            --backend->texture_slab_count;
        vulkan_free_device_memory(backend, block->memory);
        free(block);
    }
}

// ---- buffer slab sub-allocator (4 KiB pages, 4 MiB slabs, persistent mapping for host-visible) ----

static bool alloc_buffer_from_slab(s_vulkan_backend *backend, s_vulkan_buffer *buffer,
                                   const VkMemoryRequirements &requirements, uint32_t required, uint32_t preferred,
                                   uint32_t avoid, bool need_bda, bool need_map)
{
    if (requirements.size == 0 || requirements.size > k_buffer_suballoc_max_bytes || requirements.alignment > 65536u)
        return false;
    const uint32_t type = vulkan_find_memory_type_ex(backend, requirements.memoryTypeBits, required, preferred, avoid);
    if (type == VULKAN_NO_MEMORY_TYPE)
        return false;

    const uint32_t type_flags = backend->memory_properties.memoryTypes[type].propertyFlags;
    const bool coherent = (type_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
    VkDeviceSize eff_align = requirements.alignment != 0 ? requirements.alignment : 1u;
    if (need_map && !coherent) {
        const VkDeviceSize atom = backend->properties.limits.nonCoherentAtomSize;
        if (atom > eff_align)
            eff_align = atom;
    }
    if (eff_align > 65536u)
        return false;

    const uint32_t pages =
        (uint32_t)((requirements.size + k_buffer_slab_page_bytes - 1u) / k_buffer_slab_page_bytes);
    const uint32_t align_pages =
        eff_align <= k_buffer_slab_page_bytes
            ? 1u
            : (uint32_t)((eff_align + k_buffer_slab_page_bytes - 1u) / k_buffer_slab_page_bytes);

    auto attach = [&](s_vulkan_buffer_slab *slab, uint32_t start_page) {
        const uint32_t offset = start_page * k_buffer_slab_page_bytes;
        buffer->slab = slab;
        buffer->memory = slab->memory;
        buffer->memory_offset = offset;
        buffer->memory_page = start_page;
        buffer->memory_pages = pages;
        buffer->coherent = (slab->flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0 ? 1u : 0u;
        buffer->mapped = slab->mapped ? (uint8_t *)slab->mapped + offset : 0;
        ++backend->buffer_suballocations;
    };

    for (s_vulkan_buffer_slab *slab = backend->buffer_slabs; slab; slab = slab->next) {
        if (slab->type != type || slab->device_address != need_bda || (slab->mapped != 0) != need_map ||
            slab->free_pages < pages)
            continue;
        uint32_t start_page = 0;
        if (bitmap_alloc_pages(slab->used, k_buffer_slab_pages, &slab->first_free_word, pages, align_pages,
                               &start_page)) {
            slab->free_pages -= pages;
            ++slab->live;
            attach(slab, start_page);
            return true;
        }
    }

    s_vulkan_buffer_slab *slab = (s_vulkan_buffer_slab *)calloc(1, sizeof(*slab));
    if (!slab)
        return false;
    VkMemoryRequirements slab_req = requirements;
    slab_req.size = k_buffer_slab_bytes;
    slab_req.memoryTypeBits = 1u << type;
    uint32_t flags = 0;
    slab->memory = vulkan_alloc_device_memory(backend, slab_req, required, preferred, &flags, need_bda, 0, avoid, false);
    if (slab->memory == VK_NULL_HANDLE) {
        free(slab);
        return false;
    }
    if (need_map) {
        if (backend->vk.vkMapMemory(backend->device, slab->memory, 0, VK_WHOLE_SIZE, 0, &slab->mapped) != VK_SUCCESS) {
            vulkan_free_device_memory(backend, slab->memory);
            free(slab);
            return false;
        }
    }
    slab->type = type;
    slab->flags = flags;
    slab->device_address = need_bda;
    slab->live = 1;
    slab->free_pages = k_buffer_slab_pages;
    slab->first_free_word = 0;
    uint32_t start_page = 0;
    bitmap_alloc_pages(slab->used, k_buffer_slab_pages, &slab->first_free_word, pages, align_pages, &start_page);
    slab->free_pages -= pages;
    slab->next = backend->buffer_slabs;
    backend->buffer_slabs = slab;
    ++backend->buffer_slab_count;
    attach(slab, start_page);
    return true;
}

static void release_buffer_memory(s_vulkan_backend *backend, s_vulkan_buffer *buffer)
{
    s_vulkan_buffer_slab *slab = buffer->slab;
    if (!slab) {
        vulkan_free_device_memory(backend, buffer->memory);
        return;
    }
    bitmap_free_pages(slab->used, &slab->first_free_word, buffer->memory_page, buffer->memory_pages);
    slab->free_pages += buffer->memory_pages;
    buffer->slab = nullptr;
    buffer->mapped = nullptr;
    if (backend->buffer_suballocations != 0u)
        --backend->buffer_suballocations;
    if (--slab->live == 0u) {
        s_vulkan_buffer_slab **link = &backend->buffer_slabs;
        while (*link && *link != slab)
            link = &(*link)->next;
        if (*link == slab)
            *link = slab->next;
        if (backend->buffer_slab_count != 0u)
            --backend->buffer_slab_count;
        if (slab->mapped != nullptr)
            backend->vk.vkUnmapMemory(backend->device, slab->memory);
        vulkan_free_device_memory(backend, slab->memory);
        free(slab);
    }
}

void vulkan_memory_shutdown(s_vulkan_backend *backend)
{
    // Called after vkDestroyDevice() to free any slab host metadata left by unfreed client resources.
    while (backend->texture_memory) {
        s_vulkan_texture_memory *block = backend->texture_memory;
        backend->texture_memory = block->next;
        free(block);
    }
    while (backend->buffer_slabs) {
        s_vulkan_buffer_slab *slab = backend->buffer_slabs;
        backend->buffer_slabs = slab->next;
        free(slab);
    }
    backend->texture_slab_count = 0;
    backend->buffer_slab_count = 0;
    backend->texture_suballocations = 0;
    backend->buffer_suballocations = 0;
}

// ---- buffer pool (s_vulkan_pooled_buffer) ----

static void buffer_pool_remove(s_vulkan_backend *backend, uint32_t index)
{
    backend->buffer_pool_bytes -= backend->buffer_pool[index].buffer->size;
    backend->buffer_pool_count--;
    for (uint32_t i = index; i < backend->buffer_pool_count; i++)
        backend->buffer_pool[i] = backend->buffer_pool[i + 1];
}

static void buffer_pool_destroy_oldest(s_vulkan_backend *backend)
{
    s_vulkan_buffer *oldest = backend->buffer_pool[0].buffer;
    buffer_pool_remove(backend, 0);
    vulkan_buffer_destroy(backend, oldest);
}

static s_vulkan_buffer *buffer_pool_take(s_vulkan_backend *backend, uint32_t size, uint32_t usage,
                                         uint32_t memory_usage)
{
    for (uint32_t i = backend->buffer_pool_count; i-- > 0;) {
        s_vulkan_buffer *buffer = backend->buffer_pool[i].buffer;
        if (buffer->size == size && buffer->usage == usage && buffer->memory_usage == memory_usage) {
            buffer_pool_remove(backend, i);
            buffer->uploads = 0;
            backend->buffers_reused++;
            return buffer;
        }
    }
    return 0;
}

void vulkan_buffer_pool_release(s_vulkan_backend *backend, s_vulkan_buffer *buffer)
{
    if (buffer == 0)
        return;
    if (buffer->size > VULKAN_BUFFER_POOL_BYTES / 4u || backend->buffer_addresses) {
        vulkan_buffer_destroy(backend, buffer);
        return;
    }
    while (backend->buffer_pool_count != 0 && (backend->buffer_pool_count == VULKAN_BUFFER_POOL_CAPACITY ||
                                               backend->buffer_pool_bytes + buffer->size > VULKAN_BUFFER_POOL_BYTES))
        buffer_pool_destroy_oldest(backend);
    s_vulkan_pooled_buffer &slot = backend->buffer_pool[backend->buffer_pool_count++];
    slot.buffer = buffer;
    slot.serial = backend->frame_serial;
    backend->buffer_pool_bytes += buffer->size;
}

void vulkan_buffer_pool_trim(s_vulkan_backend *backend, bool all)
{
    while (backend->buffer_pool_count != 0 &&
           (all || backend->frame_serial - backend->buffer_pool[0].serial > VULKAN_BUFFER_POOL_FRAMES))
        buffer_pool_destroy_oldest(backend);
}

// ---- public buffer API ----

extern "C" s_vulkan_buffer *vulkan_buffer_create(s_vulkan_backend *backend, uint32_t size, uint32_t usage,
                                                 uint32_t memory_usage)
{
    s_vulkan_functions &vk = backend->vk;
    const bool pure_staging = memory_usage == k_vulkan_memory_upload && usage == VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    usage |= memory_usage == k_vulkan_memory_gpu ? (uint32_t)VK_BUFFER_USAGE_TRANSFER_DST_BIT : 0u;
    const bool need_bda = (backend->device_address != 0) && !pure_staging;
    if (need_bda)
        usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    if (s_vulkan_buffer *pooled = buffer_pool_take(backend, size, usage, memory_usage))
        return pooled;
    s_vulkan_buffer *buffer = (s_vulkan_buffer *)calloc(1, sizeof(s_vulkan_buffer));
    if (buffer == 0)
        return 0;
    buffer->size = size;
    buffer->memory_usage = memory_usage;
    buffer->usage = usage;
    VkBufferCreateInfo create = {};
    create.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    create.size = size != 0 ? size : 4;
    create.usage = usage;
    create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkResult result = vk.vkCreateBuffer(backend->device, &create, 0, &buffer->buffer);
    if (result != VK_SUCCESS) {
        vulkan_log(backend, "vulkan: vkCreateBuffer(%u bytes) failed: %s", size, vulkan_result_string(result));
        free(buffer);
        return 0;
    }
    VkMemoryRequirements requirements;
    vk.vkGetBufferMemoryRequirements(backend->device, buffer->buffer, &requirements);
    uint32_t required, preferred, avoid = 0;
    switch (memory_usage) {
    case k_vulkan_memory_upload:
        required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if (pure_staging) {
            preferred = required;
            avoid = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        } else if (backend->rebar_upload != 0 ||
                   backend->properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
            preferred = required | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        } else {
            preferred = required;
            avoid = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        }
        break;
    case k_vulkan_memory_readback:
        required = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        preferred = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
        break;
    default:
        required = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        preferred = required;
        break;
    }
    const bool need_map = (memory_usage != k_vulkan_memory_gpu);
    if (!alloc_buffer_from_slab(backend, buffer, requirements, required, preferred, avoid, need_bda, need_map)) {
        uint32_t flags = 0;
        buffer->memory = vulkan_alloc_device_memory(backend, requirements, required, preferred, &flags, need_bda, 0,
                                                    avoid, true);
        if (buffer->memory == VK_NULL_HANDLE) {
            vulkan_buffer_destroy(backend, buffer);
            return 0;
        }
        buffer->coherent = (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0 ? 1u : 0u;
    }
    result = vk.vkBindBufferMemory(backend->device, buffer->buffer, buffer->memory, buffer->memory_offset);
    if (result == VK_SUCCESS && need_map && buffer->slab == nullptr)
        result = vk.vkMapMemory(backend->device, buffer->memory, 0, VK_WHOLE_SIZE, 0, &buffer->mapped);
    if (result != VK_SUCCESS) {
        vulkan_log(backend, "vulkan: binding or mapping buffer memory failed: %s", vulkan_result_string(result));
        vulkan_buffer_destroy(backend, buffer);
        return 0;
    }
    if (backend->buffer_addresses && backend->vk.vkGetBufferDeviceAddress != 0) {
        VkBufferDeviceAddressInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
        info.buffer = buffer->buffer;
        const VkDeviceAddress address = backend->vk.vkGetBufferDeviceAddress(backend->device, &info);
        vulkan_log(backend, "vulkan: buffer %p at 0x%x%08x, %u bytes, usage 0x%x", buffer, (uint32_t)(address >> 32),
                   (uint32_t)address, size, usage);
    }
    return buffer;
}

extern "C" void vulkan_buffer_device_address(const s_vulkan_backend *backend, const s_vulkan_buffer *buffer,
                                             uint32_t *out_lo, uint32_t *out_hi)
{
    VkDeviceAddress address = 0;
    if (buffer != 0 && backend->device_address && backend->vk.vkGetBufferDeviceAddress != 0) {
        VkBufferDeviceAddressInfo info = {};
        info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
        info.buffer = buffer->buffer;
        address = backend->vk.vkGetBufferDeviceAddress(backend->device, &info);
    }
    *out_lo = (uint32_t)address;
    *out_hi = (uint32_t)(address >> 32);
}

extern "C" void vulkan_buffer_destroy(s_vulkan_backend *backend, s_vulkan_buffer *buffer)
{
    if (buffer == 0)
        return;
    backend->image_pass_epoch++;
    if ((buffer->usage & (VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) != 0)
        backend->buffer_epoch++;
    if (backend->buffer_addresses)
        vulkan_log(backend, "vulkan: buffer %p destroyed", buffer);
    backend->vk.vkDestroyBuffer(backend->device, buffer->buffer, 0);
    release_buffer_memory(backend, buffer);
    free(buffer);
}

extern "C" VkBuffer vulkan_buffer_handle(const s_vulkan_buffer *buffer) { return buffer->buffer; }
extern "C" uint32_t vulkan_buffer_size(const s_vulkan_buffer *buffer) { return buffer->size; }
extern "C" void *vulkan_buffer_mapped(const s_vulkan_buffer *buffer) { return buffer->mapped; }

extern "C" void vulkan_buffer_invalidate(s_vulkan_backend *backend, s_vulkan_buffer *buffer)
{
    if (buffer->mapped == 0 || buffer->coherent)
        return;
    VkMappedMemoryRange range = {};
    range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
    range.memory = buffer->memory;
    if (buffer->slab != nullptr) {
        const VkDeviceSize atom = backend->properties.limits.nonCoherentAtomSize != 0
                                      ? backend->properties.limits.nonCoherentAtomSize
                                      : 1u;
        const VkDeviceSize start = ((VkDeviceSize)buffer->memory_offset / atom) * atom;
        VkDeviceSize end = (VkDeviceSize)buffer->memory_offset + (buffer->size != 0 ? buffer->size : 4u);
        end = ((end + atom - 1u) / atom) * atom;
        if (end > k_buffer_slab_bytes)
            end = k_buffer_slab_bytes;
        range.offset = start;
        range.size = end - start;
    } else {
        range.offset = 0;
        range.size = VK_WHOLE_SIZE;
    }
    backend->vk.vkInvalidateMappedMemoryRanges(backend->device, 1, &range);
}

extern "C" void vulkan_backend_memory_stats(const s_vulkan_backend *backend, s_vulkan_memory_stats *out)
{
    memset(out, 0, sizeof(*out));
    if (!backend)
        return;
    out->live_device_allocations = backend->allocation_count;
    out->total_device_allocations = backend->memory_allocations;
    out->buffer_suballocations = backend->buffer_suballocations;
    out->texture_suballocations = backend->texture_suballocations;
    out->buffer_slabs = backend->buffer_slab_count;
    out->texture_slabs = backend->texture_slab_count;
    out->slab_bytes = (uint64_t)backend->buffer_slab_count * k_buffer_slab_bytes +
                      (uint64_t)backend->texture_slab_count * k_texture_slab_bytes;
}
