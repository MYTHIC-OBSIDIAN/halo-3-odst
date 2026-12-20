// port/sdk/d3d: Vulkan objects from the shader pack (port/shaders/shader_pack.h): the module cache, pipeline layouts
// from the reflected bindings, and pipelines, as thin wrappers over vulkan_backend.cpp's raw entry points.
// vulkan_pack_release is in vulkan_backend.cpp (vulkan_backend_destroy uses it, and it needs no pack).
#include "vulkan_internal.h"
#include "gpu_fastpath.h"
#include "../../shaders/shader_pack.h"

#include "vulkan_source_tables.h"
#include "vulkan_clip_distance.h"
#include "particle_rows_spirv.h"

// PowerVR DXT rejects fragment shaders that mix OpKill with OpDemoteToHelperInvocation when
// the injected end-of-shader alpha-test helper is specialized on, and Vulkan 1.1 devices without
// VK_EXT_shader_demote_to_helper_invocation cannot run OpDemoteToHelperInvocation at all.
// Replace the helper's `OpDemoteToHelperInvocation; OpBranch %merge` with `OpKill` and drop
// the extension/capability.
static uint32_t *unify_mixed_kill_demote(const uint32_t *code, size_t size, bool force_all, size_t *out_size)
{
    enum {
        OpExtension = 10, OpCapability = 17, OpBranch = 249, OpKill = 252,
        CapDemote = 5379, OpDemote = 5380
    };
    const size_t words = size / sizeof(*code);
    if (words < 5) return nullptr;
    bool has_kill = false, has_demote = false, all_rewritable = true;
    for (size_t i = 5; i < words;) {
        const uint32_t n = code[i] >> 16, op = code[i] & 65535;
        if (!n || n > words - i) return nullptr;
        if (op == OpKill) has_kill = true;
        else if (op == OpDemote) {
            has_demote = true;
            if (n != 1 || i + 1 >= words || (code[i + 1] & 65535) != OpBranch)
                all_rewritable = false;
        }
        i += n;
    }
    if (!has_demote || (!force_all && !has_kill) || !all_rewritable)
        return nullptr;
    auto *out = static_cast<uint32_t *>(malloc(size));
    if (!out) return nullptr;
    memcpy(out, code, 5 * sizeof(uint32_t));
    size_t dst = 5;
    for (size_t i = 5; i < words;) {
        const uint32_t n = code[i] >> 16, op = code[i] & 65535;
        if (op == OpCapability && n == 2 && code[i + 1] == CapDemote) {
            i += n;
            continue;
        }
        if (op == OpExtension && n == 10 &&
            memcmp(&code[i + 1], "SPV_EXT_demote_to_helper_invocation", 36) == 0) {
            i += n;
            continue;
        }
        if (op == OpDemote && n == 1) {
            out[dst++] = (1u << 16) | OpKill;
            i += 1u + (code[i + 1] >> 16); // skip OpDemote + OpBranch
            continue;
        }
        memcpy(out + dst, code + i, n * sizeof(uint32_t));
        dst += n;
        i += n;
    }
    *out_size = dst * sizeof(uint32_t);
    return out;
}

// DXC declares ImageGatherExtended for ordinary samples with a constant offset.
// Those samples only require Shader. Preserve the declaration on capable devices.
static VkShaderModule source_module(s_vulkan_backend *backend, const uint32_t *code, size_t size, uint32_t stage)
{
    const bool need_kill_fix = backend->no_mixed_demote_kill && stage == k_shader_pack_stage_pixel;
    if (!need_kill_fix && backend->image_gather_extended && (backend->clip_distance || stage > k_shader_pack_stage_pixel))
        return vulkan_shader_module_create(backend, code, size);
    uint32_t *unified = nullptr;
    if (need_kill_fix) {
        size_t unified_size = 0;
        unified = unify_mixed_kill_demote(code, size, !backend->shader_demote, &unified_size);
        if (unified) {
            code = unified;
            size = unified_size;
        }
    }
    uint32_t *filtered = nullptr;
    if (!backend->image_gather_extended) {
        enum { Capability = 17, ImageGather = 96, ImageDrefGather = 97, SparseGather = 314, SparseDrefGather = 315 };
        constexpr uint32_t extended_offsets = 8 | 16 | 32; // ConstOffset, Offset, ConstOffsets
        size_t declaration = 0;
        const size_t words = size / sizeof(*code);
        for (size_t i = 5; i < words;) {
            const uint32_t n = code[i] >> 16, op = code[i] & 65535;
            if (!n || n > words - i) { free(unified); return VK_NULL_HANDLE; }
            if (op == Capability && n == 2 && code[i + 1] == 25) declaration = i;
            // A custom pack may actually gather with an extended offset. Refuse that module.
            if ((op == ImageGather || op == ImageDrefGather || op == SparseGather || op == SparseDrefGather) &&
                n > 6 && (code[i + 6] & extended_offsets)) {
                free(unified);
                return VK_NULL_HANDLE;
            }
            i += n;
        }
        if (declaration) {
            filtered = static_cast<uint32_t *>(malloc(size - 8));
            if (!filtered) { free(unified); return VK_NULL_HANDLE; }
            memcpy(filtered, code, declaration * 4);
            memcpy(filtered + declaration, code + declaration + 2, (words - declaration - 2) * 4);
            code = filtered;
            size -= 8;
        }
    }
    uint32_t *emulated = nullptr;
    if (!backend->clip_distance && stage <= k_shader_pack_stage_pixel) {
        emulated = vulkan_clip::emulate(code, size, &size);
        if (!emulated) {
            free(filtered);
            free(unified);
            vulkan_log(backend, "vulkan: could not translate user clip planes for this shader");
            return VK_NULL_HANDLE;
        }
        code = emulated;
    }
    VkShaderModule module = vulkan_shader_module_create(backend, code, size);
    free(emulated);
    free(filtered);
    free(unified);
    return module;
}

// Empty fragment entry point: the same plane test is needed for depth-only draws.
static constexpr uint32_t depth_fragment[] = {
    0x07230203, 0x00010300, 0, 5, 0,
    0x00020011, 1,                       // OpCapability Shader
    0x0003000e, 0, 1,                    // OpMemoryModel Logical GLSL450
    0x0005000f, 4, 3, 0x6e69616d, 0,     // OpEntryPoint Fragment %3 "main"
    0x00030010, 3, 7,                    // OpExecutionMode %3 OriginUpperLeft
    0x00020013, 1, 0x00030021, 2, 1,     // %1 = void, %2 = void()
    0x00050036, 1, 3, 0, 2,             // %3 = OpFunction
    0x000200f8, 4, 0x000100fd, 0x00010038 // OpLabel, OpReturn, OpFunctionEnd
};

// Entries are established during startup or before the Xenos prewarm workers start.
static s_vulkan_pack_cache *attach_pack(s_vulkan_backend *backend, s_shader_pack *pack)
{
    for (auto &cache : backend->packs)
        if (cache.pack == pack)
            return &cache;
    for (auto &cache : backend->packs) {
        if (cache.pack)
            continue;
        const uint32_t count = shader_pack_module_count(pack);
        cache.modules = (VkShaderModule *)calloc(count + 1, sizeof(*cache.modules));
        cache.entry_points = (const char **)calloc(count + 1, sizeof(*cache.entry_points));
        cache.output_masks = (uint32_t *)calloc(count + 1, sizeof(*cache.output_masks));
        cache.specializations = (uint8_t *)calloc(count + 1, sizeof(*cache.specializations));
        cache.info_scanned = (uint8_t *)calloc(count + 1, sizeof(*cache.info_scanned));
        if (!backend->clip_distance)
            cache.clip_fragment = source_module(backend, depth_fragment, sizeof(depth_fragment), k_shader_pack_stage_pixel);
        if ((!backend->clip_distance && !cache.clip_fragment) || !cache.modules || !cache.entry_points ||
            !cache.output_masks || !cache.specializations || !cache.info_scanned) {
            if (cache.clip_fragment) vulkan_shader_module_destroy(backend, cache.clip_fragment);
            free(cache.modules);
            free(cache.entry_points);
            free(cache.output_masks);
            free(cache.specializations);
            free(cache.info_scanned);
            cache = {};
            return nullptr;
        }
        cache.shader_count = shader_pack_shader_count(pack);
        if (backend->source_indexing)
            cache.indexed = (s_vulkan_pack_cache::s_indexed_module *)calloc(cache.shader_count, sizeof(*cache.indexed));
        cache.module_count = count;
        cache.pack = pack;
        return &cache;
    }
    vulkan_log(backend, "vulkan: shader pack module caches are full");
    return nullptr;
}

static uint8_t fragment_specializations(const uint32_t *code, size_t size)
{
    uint8_t mask = 0;
    for (size_t i = 5, count = size / sizeof(*code); i < count;) {
        const uint32_t words = code[i] >> 16;
        if (words == 0 || words > count - i)
            break;
        if (words == 4 && (code[i] & 0xffffu) == 71u && code[i + 2] == 1u) { // OpDecorate SpecId
            const uint32_t id = code[i + 3];
            if (id >= VULKAN_SPEC_COLOR_EXP_SCALE && id < VULKAN_SPEC_FRAGCOORD_OFFSET + 2)
                mask |= 1u << (id - VULKAN_SPEC_COLOR_EXP_SCALE);
            else if (id == 0)
                mask |= k_gpu_fp_spec_alpha_enable;
            else if (id == VULKAN_SPEC_FRAGCOORD_OFFSET + 2)
                mask |= k_gpu_fp_spec_alpha_control;
        }
        i += words;
    }
    return mask;
}

extern "C" VkShaderModule vulkan_pack_shader_module(s_vulkan_backend *backend, s_shader_pack *pack,
                                                    uint32_t module_index, const char **out_entry_point)
{
    if (out_entry_point != 0)
        *out_entry_point = 0;
    s_vulkan_pack_cache *cache = attach_pack(backend, pack);
    if (!cache)
        return VK_NULL_HANDLE;
    if (module_index >= cache->module_count) {
        vulkan_log(backend, "vulkan: shader pack module %u of %u", module_index, cache->module_count);
        return VK_NULL_HANDLE;
    }
    if (cache->modules[module_index] == VK_NULL_HANDLE) {
        size_t size = 0;
        const uint32_t *code = shader_pack_module_code(pack, module_index, &size);
        if (code == 0) {
            vulkan_log(backend, "vulkan: shader pack module %u cannot be read: %s", module_index,
                       shader_pack_last_error());
            return VK_NULL_HANDLE;
        }
        // Each pack module is one shader with one entry point (DXC names it after the HLSL function).
        const char *entry = 0;
        uint32_t stage = 0;
        while (stage <= k_shader_pack_stage_domain && !(entry = vulkan_spirv_entry_point(code, size, stage)))
            ++stage;
        if (entry == 0) {
            vulkan_log(backend, "vulkan: shader pack module %u has no entry point", module_index);
            return VK_NULL_HANDLE;
        }
        // pixel shaders take the render targets' exponent biases and the tile offset (vulkan_spirv_patch_fragment)
        size_t patched_size = 0;
        uint32_t *patched = vulkan_spirv_patch_fragment(code, size, &patched_size);
        VkShaderModule module = source_module(backend, patched ? patched : code, patched ? patched_size : size, stage);
        if (stage == k_shader_pack_stage_pixel) {
            cache->specializations[module_index] =
                fragment_specializations(patched ? patched : code, patched ? patched_size : size);
        }
        free(patched);
        if (module == VK_NULL_HANDLE)
            return VK_NULL_HANDLE;
        cache->modules[module_index] = module;
        cache->entry_points[module_index] = entry;  // in the pack's cached code, valid until shader_pack_close
        cache->output_masks[module_index] = vulkan_spirv_output_mask(code, size);
        __atomic_store_n(&cache->info_scanned[module_index], 1u, __ATOMIC_RELEASE);
    }
    if (out_entry_point != 0)
        *out_entry_point = cache->entry_points[module_index];
    return cache->modules[module_index];
}

// The draw path gathers in reflection order, which may differ between shaders
// sharing a bytecode module. Keep indexed variants by shader, alongside the originals.
static VkShaderModule create_indexed_stage(s_vulkan_backend *vk, s_shader_pack *pack, uint32_t shader,
                                    const s_shader_pack_shader_info &info)
{
    s_source_binding bindings[k_source_pixel_indices] = {};
    for (uint32_t j = 0; j < info.binding_count; ++j) {
        s_shader_pack_binding b;
        if (!shader_pack_get_binding(pack, shader, j, &b) || b.set != info.stage || b.count > 1)
            return VK_NULL_HANDLE;
        bindings[j].binding = b.binding;
        switch (b.descriptor_type) {
        case k_shader_pack_descriptor_uniform_buffer: bindings[j].table = 0; break;
        case k_shader_pack_descriptor_sampled_image: bindings[j].table = 1; break;
        case k_shader_pack_descriptor_sampler: bindings[j].table = 2; break;
        default: return VK_NULL_HANDLE;
        }
    }
    size_t size = 0, fragment_size = 0, result_size = 0;
    const uint32_t *code = shader_pack_module_code(pack, info.module_index, &size);
    if (!code) return VK_NULL_HANDLE;
    auto *fragment = info.stage ? vulkan_spirv_patch_fragment(code, size, &fragment_size) : nullptr;
    auto *result = source_table_shader(fragment ? fragment : code, fragment ? fragment_size : size,
                                       info.stage, bindings, info.binding_count, vk->source_page_size, &result_size);
    VkShaderModule module = VK_NULL_HANDLE;
    if (result) {
        module = source_module(vk, result, result_size, info.stage);
        free(result);
    }
    free(fragment);
    return module;
}

static VkShaderModule indexed_stage(s_vulkan_backend *vk, s_shader_pack *pack, uint32_t shader,
                                    const s_shader_pack_shader_info &info)
{
    // Keep the bone palette on its reflected uniform binding. The indexed
    // variant adds another array lookup around Nodes[joint][row], which can
    // lose the device on skinned draws under GPU validation.
    if (info.stage == k_shader_pack_stage_vertex &&
        (info.vertex_type == k_shader_pack_vertex_skinned || info.vertex_type == k_shader_pack_vertex_flat_skinned))
        return VK_NULL_HANDLE;
    if (!vk->source_indexing || info.stage > k_shader_pack_stage_pixel || !info.binding_count ||
        info.binding_count > (info.stage ? k_source_pixel_indices : k_source_vertex_indices))
        return VK_NULL_HANDLE;
    auto *cache = attach_pack(vk, pack);
    if (!cache || !cache->indexed || shader >= cache->shader_count)
        return VK_NULL_HANDLE;
    auto &variant = cache->indexed[shader];
    if (!__atomic_load_n(&variant.tried, __ATOMIC_ACQUIRE)) {
        s_source_layout_guard lock(vk);
        if (!__atomic_load_n(&variant.tried, __ATOMIC_RELAXED)) {
            variant.module = create_indexed_stage(vk, pack, shader, info);
            __atomic_store_n(&variant.tried, true, __ATOMIC_RELEASE);
        }
    }
    return variant.module;
}

// The bindings of one descriptor set, as they are gathered from several shaders.
struct s_set_bindings {
    s_vulkan_layout_binding *bindings;
    uint32_t count;
    uint32_t capacity;
};

static uint32_t stage_flags(uint32_t stage)
{
    switch (stage) {
    case k_shader_pack_stage_vertex: return VK_SHADER_STAGE_VERTEX_BIT;
    case k_shader_pack_stage_pixel: return VK_SHADER_STAGE_FRAGMENT_BIT;
    case k_shader_pack_stage_hull: return VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
    case k_shader_pack_stage_domain: return VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
    default: return VK_SHADER_STAGE_COMPUTE_BIT;
    }
}

// Adds a shader's binding to its set: a binding number already there (from another stage) must agree on type and
// count, and then gains this stage.
static bool add_binding(s_vulkan_backend *backend, s_set_bindings *set, const s_shader_pack_binding &binding,
                        uint32_t stage, const char *shader_name)
{
    for (uint32_t i = 0; i < set->count; i++) {
        s_vulkan_layout_binding &existing = set->bindings[i];
        if (existing.binding != binding.binding)
            continue;
        if (existing.descriptor_type != binding.descriptor_type || existing.count != binding.count) {
            vulkan_log(backend, "vulkan: %s: set %u binding %u (%s) disagrees with another stage's", shader_name,
                       binding.set, binding.binding, binding.name);
            return false;
        }
        existing.stage_flags |= stage_flags(stage);
        return true;
    }
    if (set->count == set->capacity) {
        uint32_t capacity = set->capacity != 0 ? set->capacity * 2 : 32;
        s_vulkan_layout_binding *grown =
            (s_vulkan_layout_binding *)realloc(set->bindings, capacity * sizeof(s_vulkan_layout_binding));
        if (grown == 0)
            return false;
        set->bindings = grown;
        set->capacity = capacity;
    }
    s_vulkan_layout_binding &added = set->bindings[set->count++];
    added.binding = binding.binding;
    added.descriptor_type = binding.descriptor_type;
    added.count = binding.count;
    added.stage_flags = stage_flags(stage);
    return true;
}

static VkPipelineLayout pack_pipeline_layout(s_vulkan_backend *backend, s_shader_pack *pack,
                                              const uint32_t *shader_indices, uint32_t shader_count, bool independent, bool tables = false)
{
    s_set_bindings sets[VULKAN_MAX_SETS] = {};
    uint32_t set_count = 0;
    bool ok = true;
    bool vertex = false;
    VkDescriptorSetLayout set_layouts[VULKAN_MAX_SETS] = {};
    for (uint32_t s = 0; s < shader_count && ok; s++) {
        s_shader_pack_shader_info info;
        if (!shader_pack_get_shader(pack, shader_indices[s], &info)) {
            vulkan_log(backend, "vulkan: shader pack has no shader %u", shader_indices[s]);
            ok = false;
            break;
        }
        if (independent && info.stage == k_shader_pack_stage_vertex) {
            vertex = true;
            if (set_count == 0)
                set_count = 1;
        }
        if (tables && indexed_stage(backend, pack, shader_indices[s], info)) {
            set_layouts[info.stage] = backend->source_tables[info.stage];
            if (set_count <= info.stage) set_count = info.stage + 1;
            continue;
        }
        for (uint32_t b = 0; b < info.binding_count && ok; b++) {
            s_shader_pack_binding binding;
            if (!shader_pack_get_binding(pack, shader_indices[s], b, &binding)) {
                ok = false;
            } else if (binding.set >= VULKAN_MAX_SETS) {
                vulkan_log(backend, "vulkan: %s: binding %s in set %u (at most %u sets)", info.name, binding.name,
                           binding.set, (uint32_t)VULKAN_MAX_SETS);
                ok = false;
            } else {
                ok = add_binding(backend, &sets[binding.set], binding, info.stage, info.name);
                if (binding.set + 1 > set_count)
                    set_count = binding.set + 1;
            }
        }
    }
    for (uint32_t i = 0; i < set_count && ok; i++) {
        if (set_layouts[i]) continue;
        // Set 0 must exist on at least one side of the link, even for a vertex shader with no bindings.
        if (independent && sets[i].count == 0 && !(i == 0 && vertex))
            continue;
        set_layouts[i] = vulkan_descriptor_set_layout_get(backend, sets[i].bindings, sets[i].count);
        ok = set_layouts[i] != VK_NULL_HANDLE;
    }
    for (uint32_t i = 0; i < VULKAN_MAX_SETS; i++)
        free(sets[i].bindings);
    const VkPipelineLayoutCreateFlags flags = independent ? VK_PIPELINE_LAYOUT_CREATE_INDEPENDENT_SETS_BIT_EXT : 0;
    VkPushConstantRange push = {};
    if (tables && backend->source_indexing)
        push = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, k_source_push_bytes};
    return ok ? vulkan_pipeline_layout_with_push(backend, set_layouts, set_count, push, flags) : VK_NULL_HANDLE;
}

extern "C" VkPipelineLayout vulkan_pack_pipeline_layout(s_vulkan_backend *backend, s_shader_pack *pack,
                                                        const uint32_t *shader_indices, uint32_t shader_count)
{
    return pack_pipeline_layout(backend, pack, shader_indices, shader_count, false);
}

// The transfer type (transfer_vertex_decls index) a PRT entry point's vertex shader reads: ambient takes one
// coefficient (UBYTE4N), linear four (BYTE4N), quadratic nine (3 x DEC3N), as foliage.fx's PRT entry points declare.
static uint32_t entry_point_transfer_type(uint32_t entry_point)
{
    switch (entry_point) {
    case k_shader_pack_entry_static_prt_ambient: return 1;
    case k_shader_pack_entry_static_prt_linear: return 2;
    case k_shader_pack_entry_static_prt_quadratic: return 3;
    default: return 0;
    }
}

uint32_t gpu_fp_pack_color_outputs(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t shader)
{
    uint32_t outputs = 0;
    if (gpu_fp_pack_fragment_info(fp, pack, shader, nullptr, &outputs))
        return outputs;
    return 0;
}

bool gpu_fp_pack_fragment_info(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t shader,
                               uint8_t *out_specializations, uint32_t *out_output_mask)
{
    static_assert(k_gpu_fp_spec_fragcoord_x == (1u << VULKAN_MAX_COLOR_ATTACHMENTS) &&
                  k_gpu_fp_spec_fragcoord_y == (1u << (VULKAN_MAX_COLOR_ATTACHMENTS + 1u)) &&
                  k_gpu_fp_spec_alpha_enable == (1u << (VULKAN_MAX_COLOR_ATTACHMENTS + 2u)) &&
                  k_gpu_fp_spec_alpha_control == (1u << (VULKAN_MAX_COLOR_ATTACHMENTS + 3u)),
                  "specialization bit layout matches vulkan_spirv_fragment_info");
    auto *backend = reinterpret_cast<s_vulkan_backend *>(fp);
    s_shader_pack_shader_info info;
    if (!backend || !pack || !shader_pack_get_shader(pack, shader, &info) ||
        info.stage != k_shader_pack_stage_pixel)
        return false;
    s_vulkan_pack_cache *cache = attach_pack(backend, pack);
    if (!cache || info.module_index >= cache->module_count)
        return false;
    if (!__atomic_load_n(&cache->info_scanned[info.module_index], __ATOMIC_ACQUIRE)) {
        size_t size = 0;
        const uint32_t *code = shader_pack_module_code(pack, info.module_index, &size);
        if (!code)
            return false;
        uint32_t mask = 0;
        uint8_t specs = 0;
        vulkan_spirv_fragment_info(code, size, &mask, &specs);
        cache->output_masks[info.module_index] = mask;
        cache->specializations[info.module_index] = specs;
        __atomic_store_n(&cache->info_scanned[info.module_index], 1u, __ATOMIC_RELEASE);
    }
    if (out_specializations) *out_specializations = cache->specializations[info.module_index];
    if (out_output_mask) *out_output_mask = cache->output_masks[info.module_index];
    return true;
}

// Each reflected graphics stage owns one set. Fall back for packs that share a set between stages.
bool gpu_fp_pack_library_prepare(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t shader, bool fragment,
                                 s_gpu_fp_pack_library *out)
{
    using vulkan_gpu_detail::handle_cast;
    auto *backend = reinterpret_cast<s_vulkan_backend *>(fp);
    const bool no_fragment = fragment && shader == SHADER_PACK_NOT_FOUND;
    if (!no_fragment) {
        s_shader_pack_shader_info info;
        const uint32_t expected_stage = fragment ? k_shader_pack_stage_pixel : k_shader_pack_stage_vertex;
        if (!shader_pack_get_shader(pack, shader, &info) || info.stage != expected_stage)
            return false;
        for (uint32_t i = 0; i < info.binding_count; i++) {
            s_shader_pack_binding binding;
            if (!shader_pack_get_binding(pack, shader, i, &binding) || binding.set != uint32_t(fragment))
                return false;
        }
        out->module = handle_cast<gpu_shader>(vulkan_pack_shader_module(backend, pack, info.module_index, &out->entry));
        if (out->module == GPU_NULL_HANDLE)
            return false;
        if (VkShaderModule indexed = indexed_stage(backend, pack, shader, info))
            out->module = handle_cast<gpu_shader>(indexed);
        if (fragment)
            out->specializations = attach_pack(backend, pack)->specializations[info.module_index];
    }
    if (no_fragment && !backend->clip_distance) {
        auto *cache = attach_pack(backend, pack);
        if (!cache) return false;
        out->module = handle_cast<gpu_shader>(cache->clip_fragment);
        out->entry = "main";
    }
    out->layout = handle_cast<gpu_pipeline_layout>(
        pack_pipeline_layout(backend, pack, &shader, no_fragment ? 0u : 1u, true, true));
    return out->layout != GPU_NULL_HANDLE;
}

gpu_pipeline_handle gpu_fp_pack_library_build(s_gpu_fastpath *fp, const s_gpu_fp_pack_library &shader, bool fragment,
                                               const s_gpu_graphics_state &state)
{
    using vulkan_gpu_detail::handle_cast;
    auto *backend = reinterpret_cast<s_vulkan_backend *>(fp);
    const auto layout = handle_cast<VkPipelineLayout>(shader.layout);
    if (layout == VK_NULL_HANDLE)
        return GPU_NULL_HANDLE;
    s_vulkan_graphics_state native;
    vulkan_gpu_translate_graphics_state(state, &native);
    const s_vulkan_shader_stage stage = { static_cast<uint32_t>(fragment ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT),
                                         handle_cast<VkShaderModule>(shader.module), shader.entry };
    return handle_cast<gpu_pipeline_handle>(fragment ? vulkan_pack_fragment_library(backend, stage, layout, native)
                                                     : vulkan_pipeline_library_pre_rasterization(
                                                           backend, &stage, 1, layout, &native, 0));
}

static s_vulkan_pipeline *pack_graphics_pipeline(s_vulkan_backend *backend, s_shader_pack *pack,
                                                  uint32_t vertex_shader, uint32_t pixel_shader,
                                                  const s_xenos_vertex_declaration *declaration,
                                                  const s_vulkan_graphics_state *state, const VkPipeline *libraries, bool tables)
{
    // pixel_shader SHADER_PACK_NOT_FOUND: no fragment stage (D3D's SetPixelShader(NULL): depth / stencil only)
    const bool depth_only = pixel_shader == SHADER_PACK_NOT_FOUND;
    s_shader_pack_shader_info vs, ps;
    if (!shader_pack_get_shader(pack, vertex_shader, &vs) || vs.stage != k_shader_pack_stage_vertex ||
        (!depth_only && (!shader_pack_get_shader(pack, pixel_shader, &ps) || ps.stage != k_shader_pack_stage_pixel))) {
        vulkan_log(backend, "vulkan: pack pipeline: shaders %u, %u are not a vertex and a pixel shader", vertex_shader,
                   pixel_shader);
        return 0;
    }
    uint32_t shaders[4] = { vertex_shader };
    uint32_t stage_count = 1;
    const bool water_patch = state->topology == VK_PRIMITIVE_TOPOLOGY_PATCH_LIST;
    if (water_patch) {
        tables = false; // tessellation stages share the original reflected sets
        if (!backend->tessellation || !shader_pack_find_water_patch(pack, &vs, shaders))
            return 0;
        stage_count = 3;
    }
    if (!depth_only)
        shaders[stage_count++] = pixel_shader;

    // Older packs can share a set across stages. Its entire layout must then
    // remain reflected, including on a device without graphics pipeline libraries.
    for (uint32_t i = 0; tables && !libraries && i < stage_count; ++i) {
        s_shader_pack_shader_info info;
        if (!shader_pack_get_shader(pack, shaders[i], &info)) return nullptr;
        for (uint32_t j = 0; tables && j < info.binding_count; ++j) {
            s_shader_pack_binding binding;
            tables = shader_pack_get_binding(pack, shaders[i], j, &binding) && binding.set == info.stage;
        }
    }
    s_vulkan_shader_stage stages[4] = {};
    for (uint32_t i = 0; i < stage_count; i++) {
        s_shader_pack_shader_info info;
        if (!shader_pack_get_shader(pack, shaders[i], &info))
            return 0;
        stages[i].stage = stage_flags(info.stage);
        stages[i].module = vulkan_pack_shader_module(backend, pack, info.module_index, &stages[i].entry);
        if (stages[i].module == VK_NULL_HANDLE)
            return 0;
        if (tables)
            if (auto module = indexed_stage(backend, pack, shaders[i], info))
                stages[i].module = module;
        if (i == 0)
            vs = info; // vertex input is reflected from the stage the pipeline actually runs
    }
    // Without a fragment shader the color attachments' values are undefined (Vulkan): nothing may write them. Likewise
    // an attachment the fragment shader has no output for: on the Xenos a color target the pixel shader does not
    // export keeps its contents (decorators.hlsl writes only the LDR target while the HDR target is bound too).
    s_vulkan_graphics_state masked_state;
    const uint32_t outputs = depth_only ? 0u : attach_pack(backend, pack)->output_masks[ps.module_index];
    const uint8_t effective_output_mask = depth_only ? 0u : (outputs != 0 ? (uint8_t)(outputs & 0xfu) : 0xfu);
    // (a fragment shader in which no color output was found is used as it is)
    bool masked = depth_only;
    for (uint32_t i = 0; outputs != 0 && i < VULKAN_MAX_COLOR_ATTACHMENTS && !masked; i++)
        masked = (outputs & (1u << i)) == 0 && (state->blend[i].write_mask != 0 || state->blend[i].enable != 0);
    if (masked) {
        masked_state = *state;
        for (uint32_t i = 0; i < VULKAN_MAX_COLOR_ATTACHMENTS; i++)
            if (depth_only || (outputs & (1u << i)) == 0)
                masked_state.blend[i] = {};
        state = &masked_state;
    }

    s_xenos_vertex_declaration derived;
    if (declaration == 0) {
        if (!xenos_vertex_declaration_for_entry_point(vs.vertex_type, vs.entry_point,
                                                       entry_point_transfer_type(vs.entry_point), &derived)) {
            vulkan_log(backend, "vulkan: %s: no vertex declaration for vertex type %u, entry point %u", vs.name,
                       vs.vertex_type, vs.entry_point);
            return 0;
        }
        declaration = &derived;
    }
    s_shader_pack_input inputs[XENOS_VERTEX_MAX_ATTRIBUTES];
    if (vs.input_count > XENOS_VERTEX_MAX_ATTRIBUTES) {
        vulkan_log(backend, "vulkan: %s: %u vertex inputs (at most %u)", vs.name, vs.input_count,
                   (uint32_t)XENOS_VERTEX_MAX_ATTRIBUTES);
        return 0;
    }
    for (uint32_t i = 0; i < vs.input_count; i++) {
        if (!shader_pack_get_input(pack, shaders[0], i, &inputs[i])) {
            vulkan_log(backend, "vulkan: %s: vertex input %u cannot be read", vs.name, i);
            return 0;
        }
    }
    s_xenos_vertex_input vertex_input;
    uint32_t failed = 0;
    uint32_t result = xenos_vertex_input_build(declaration, inputs, vs.input_count, &vertex_input, &failed);
    if (result != k_xenos_vertex_input_ok) {
        vulkan_log(backend, "vulkan: %s: vertex input %s: %s", vs.name, failed < vs.input_count ? inputs[failed].semantic : "",
                   result == k_xenos_vertex_input_type_mismatch     ? "its element's type cannot be read as the input's"
                   : result == k_xenos_vertex_input_no_free_binding ? "no free binding for the null vertex buffer"
                                                                     : "too many inputs");
        return 0;
    }
    if (!backend->vertex_a2b10g10r10_snorm) {
        for (uint32_t i = 0; i < vertex_input.attribute_count; ++i)
            if (vertex_input.attributes[i].format == k_gpu_format_a2b10g10r10_snorm)
                vertex_input.attributes[i].format = k_gpu_format_r8g8b8a8_snorm;
    }
    if (libraries && !water_patch) {
        VkPipelineLayout link_layout = pack_pipeline_layout(backend, pack, shaders, stage_count, true, tables);
        if (link_layout != VK_NULL_HANDLE) {
            if (auto *pipeline = vulkan_pack_link_pipeline(backend, libraries, link_layout, &vertex_input, state)) {
                pipeline->color_output_mask = effective_output_mask;
                return pipeline;
            }
        }
    }
    VkPipelineLayout layout = pack_pipeline_layout(backend, pack, shaders, stage_count, false, tables);
    if (layout == VK_NULL_HANDLE)
        return nullptr;
    if (depth_only && !backend->clip_distance)
        stages[stage_count++] = {VK_SHADER_STAGE_FRAGMENT_BIT, attach_pack(backend, pack)->clip_fragment, "main"};
    if (auto *pipeline = vulkan_graphics_pipeline_create(backend, stages, stage_count, layout, &vertex_input, state,
                                                         water_patch ? 1u : 0u)) {
        pipeline->color_output_mask = effective_output_mask;
        return pipeline;
    }
    if (tables && backend->source_indexing)
        return pack_graphics_pipeline(backend, pack, vertex_shader, pixel_shader, declaration, state, nullptr, false);
    return nullptr;
}

extern "C" s_vulkan_pipeline *vulkan_pack_graphics_pipeline(s_vulkan_backend *backend, s_shader_pack *pack,
                                                            uint32_t vertex_shader, uint32_t pixel_shader,
                                                            const s_xenos_vertex_declaration *declaration,
                                                            const s_vulkan_graphics_state *state)
{
    return pack_graphics_pipeline(backend, pack, vertex_shader, pixel_shader, declaration, state, nullptr, false);
}

s_gpu_pipeline *gpu_fp_pack_graphics_pipeline(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t vs, uint32_t ps,
                                               const s_xenos_vertex_declaration *declaration,
                                               const s_gpu_graphics_state &state, const gpu_pipeline_handle *shaders)
{
    using vulkan_gpu_detail::handle_cast;
    auto *backend = reinterpret_cast<s_vulkan_backend *>(fp);
    s_vulkan_graphics_state native;
    vulkan_gpu_translate_graphics_state(state, &native);
    const VkPipeline libraries[] = { shaders ? handle_cast<VkPipeline>(shaders[0]) : VK_NULL_HANDLE,
                                     shaders ? handle_cast<VkPipeline>(shaders[1]) : VK_NULL_HANDLE };
    return reinterpret_cast<s_gpu_pipeline *>(pack_graphics_pipeline(backend, pack, vs, ps, declaration, &native, shaders ? libraries : nullptr, true));
}

uint32_t gpu_fp_compute_linear_stride(s_shader_pack *pack, uint32_t shader_index)
{
    if (!pack)
        return 0;
    s_shader_pack_shader_info cs;
    if (!shader_pack_get_shader(pack, shader_index, &cs) || cs.stage != k_shader_pack_stage_compute)
        return 0;
    if (cs.kind != k_shader_pack_kind_explicit || !cs.name)
        return 0;
    const bool is_particle = strcmp(cs.name, "rasterizer\\shaders\\particle_update") == 0;
    const bool is_contrail = !is_particle && strcmp(cs.name, "rasterizer\\shaders\\contrail_update") == 0;
    if (!is_particle && !is_contrail)
        return 0;
    if (is_particle) {
        if (cs.binding_count != 7)
            return 0;
        uint32_t ubo_mask = 0;
        bool has_pool = false, has_tex = false, has_samp = false;
        for (uint32_t b = 0; b < cs.binding_count; ++b) {
            s_shader_pack_binding binding;
            if (!shader_pack_get_binding(pack, shader_index, b, &binding))
                return 0;
            if (binding.descriptor_type == k_shader_pack_descriptor_uniform_buffer) {
                if (binding.binding >= 1 && binding.binding <= 4) {
                    if (binding.binding == 4) {
                        s_shader_pack_cbuffer cb;
                        if (!shader_pack_find_cbuffer(pack, binding.name_hash, &cb) || cb.size != 16)
                            return 0;
                    }
                    ubo_mask |= 1u << binding.binding;
                } else {
                    return 0;
                }
            } else if (binding.descriptor_type == k_shader_pack_descriptor_storage_buffer) {
                if (binding.binding == 300 && binding.stride == 80)
                    has_pool = true;
                else
                    return 0;
            } else if (binding.descriptor_type == k_shader_pack_descriptor_sampled_image) {
                if (binding.binding == 101) has_tex = true; else return 0;
            } else if (binding.descriptor_type == k_shader_pack_descriptor_sampler) {
                if (binding.binding == 201) has_samp = true; else return 0;
            } else {
                return 0;
            }
        }
        return (ubo_mask == 0x1eu && has_pool && has_tex && has_samp) ? 80u : 0u;
    }
    bool has_trail = false;
    for (uint32_t b = 0; b < cs.binding_count; ++b) {
        s_shader_pack_binding binding;
        if (!shader_pack_get_binding(pack, shader_index, b, &binding))
            return 0;
        if (binding.descriptor_type == k_shader_pack_descriptor_storage_buffer) {
            if (binding.binding == 300 && binding.stride == 64)
                has_trail = true;
            else
                return 0;
        }
    }
    return has_trail ? 64u : 0u;
}

extern "C" s_vulkan_pipeline *vulkan_pack_compute_pipeline(s_vulkan_backend *backend, s_shader_pack *pack,
                                                           uint32_t compute_shader)
{
    s_shader_pack_shader_info cs;
    if (!shader_pack_get_shader(pack, compute_shader, &cs) || cs.stage != k_shader_pack_stage_compute) {
        vulkan_log(backend, "vulkan: pack pipeline: shader %u is not a compute shader", compute_shader);
        return 0;
    }
    const char *entry = 0;
    VkShaderModule module = vulkan_pack_shader_module(backend, pack, cs.module_index, &entry);
    VkPipelineLayout layout = vulkan_pack_pipeline_layout(backend, pack, &compute_shader, 1);
    if (module == VK_NULL_HANDLE || layout == VK_NULL_HANDLE)
        return 0;
    auto *pipeline = vulkan_compute_pipeline_create(backend, module, entry, layout);
    if (pipeline && gpu_fp_compute_linear_stride(pack, compute_shader) == 80u) {
        VkShaderModule rows = source_module(backend, k_particle_rows_cs, sizeof(k_particle_rows_cs), cs.stage);
        if (rows) {
            pipeline->particle_rows = vulkan_compute_pipeline_create(backend, rows, entry, layout);
            vulkan_shader_module_destroy(backend, rows);
        }
    }
    return pipeline;
}

// The Qualcomm compiler fails pipeline linking on the Xenos translator's legal uvec2 -> physical pointer
// OpBitcast. Preserve the address bits in a uint64, then use OpConvertUToPtr. This is done once per cached
// module and only on devices where we enabled shaderInt64. The pack ABI and the two-word constants stay intact.
static VkShaderModule xenos_shader_module(s_vulkan_backend *backend, const uint32_t *code, size_t size)
{
    if (!backend->xenos_scalar_addresses)
        return vulkan_shader_module_create(backend, code, size);

    enum { op_capability = 17, op_type_int = 21, op_type_pointer = 32, op_function = 54,
           op_convert_u_to_ptr = 120, op_bitcast = 124, cap_int64 = 11, physical_storage_buffer = 5349 };
    const size_t words = size / 4;
    if (size % 4 || words < 5 || !code[3] || code[3] > (1u << 22))
        return VK_NULL_HANDLE;
    const uint32_t bound = code[3];
    uint8_t *physical = (uint8_t *)calloc(bound, 1);
    if (!physical)
        return VK_NULL_HANDLE;
    size_t casts = 0, first_function = words;
    uint32_t uint64_type = 0;
    bool has_int64 = false;
    for (size_t i = 5; i < words;) {
        const uint32_t *w = code + i;
        const uint32_t len = w[0] >> 16, op = w[0] & 0xffff;
        if (!len || len > words - i) {
            free(physical);
            return VK_NULL_HANDLE;
        }
        if (op == op_type_pointer && len == 4 && w[1] < bound)
            physical[w[1]] = w[2] == physical_storage_buffer;
        if (op == op_bitcast && len == 4 && w[1] < bound && physical[w[1]])
            ++casts;
        if (op == op_capability && len == 2 && w[1] == cap_int64)
            has_int64 = true;
        if (op == op_type_int && len == 4 && w[2] == 64 && w[3] == 0)
            uint64_type = w[1];
        if (op == op_function && first_function == words)
            first_function = i;
        i += len;
    }
    if (!casts) {
        free(physical);
        return vulkan_shader_module_create(backend, code, size);
    }
    uint32_t next = bound;
    const bool add_type = uint64_type == 0;
    if (add_type)
        uint64_type = next++;
    const size_t new_words = words + (!has_int64 ? 2 : 0) + (add_type ? 4 : 0) + 4 * casts;
    uint32_t *patched = (uint32_t *)malloc(new_words * sizeof(uint32_t));
    VkShaderModule module = VK_NULL_HANDLE;
    if (patched) {
        memcpy(patched, code, 5 * sizeof(uint32_t));
        uint32_t *out = patched + 5;
        if (!has_int64) {
            *out++ = (2u << 16) | op_capability;
            *out++ = cap_int64;
        }
        for (size_t i = 5; i < words;) {
            const uint32_t *w = code + i;
            const uint32_t len = w[0] >> 16;
            if (add_type && i == first_function) {
                *out++ = (4u << 16) | op_type_int;
                *out++ = uint64_type;
                *out++ = 64;
                *out++ = 0;
            }
            if ((w[0] & 0xffff) == op_bitcast && len == 4 && w[1] < bound && physical[w[1]]) {
                *out++ = w[0];
                *out++ = uint64_type;
                *out++ = next;
                *out++ = w[3];
                *out++ = (4u << 16) | op_convert_u_to_ptr;
                *out++ = w[1];
                *out++ = w[2];
                *out++ = next++;
            } else {
                memcpy(out, w, len * sizeof(uint32_t));
                out += len;
            }
            i += len;
        }
        patched[3] = next;
        module = vulkan_shader_module_create(backend, patched, (out - patched) * sizeof(uint32_t));
        free(patched);
    }
    free(physical);
    return module;
}

// Version 3 (translated Xenos microcode): the module as it is, entry point "main" (no fragment patching: the shaders
// take their exponent biases and tile origin from xe_system, xenos_spirv_abi.h).
extern "C" VkShaderModule vulkan_pack_xenos_module(s_vulkan_backend *backend, s_shader_pack *pack, uint32_t module_index)
{
    s_vulkan_pack_cache *cache = attach_pack(backend, pack);
    if (!cache)
        return VK_NULL_HANDLE;
    if (module_index >= cache->module_count) {
        vulkan_log(backend, "vulkan: shader pack module %u of %u", module_index, cache->module_count);
        return VK_NULL_HANDLE;
    }
    if (cache->modules[module_index] == VK_NULL_HANDLE) {
        size_t size = 0;
        const uint32_t *code = shader_pack_module_code(pack, module_index, &size);
        if (code == 0) {
            vulkan_log(backend, "vulkan: shader pack module %u cannot be read: %s", module_index,
                       shader_pack_last_error());
            return VK_NULL_HANDLE;
        }
        VkShaderModule module = xenos_shader_module(backend, code, size);
        if (module == VK_NULL_HANDLE)
            return VK_NULL_HANDLE;
        cache->modules[module_index] = module;
        cache->entry_points[module_index] = "main";
    }
    return cache->modules[module_index];
}
