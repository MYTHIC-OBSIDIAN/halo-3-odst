// port/sdk/d3d/gpu_fastpath.h: backend-neutral native fast-path seam for the Xenos frontend (vulkan_device.cpp).
// Declares only opaque handles and plain data; Vulkan implements it in vulkan_fastpath.cpp, while Direct3D 12 returns
// null from gpu_fp_from_device() and stays on the generic gpu_backend.h path.
#ifndef PORT_GPU_FASTPATH_H
#define PORT_GPU_FASTPATH_H

#include "gpu_backend.h"

#define GPU_FP_MAX_FRAMES 4u

struct s_gpu_fastpath;
struct s_gpu_fp_buffer;

struct s_gpu_fp_bindless_token {
    uint32_t slot;
    uint32_t epoch;
};

struct alignas(4) s_gpu_fp_dynamic_state {
    uint8_t opaque[256];
};

struct s_gpu_fp_descriptor {
    uint64_t handle;
    uint32_t binding, element, type, offset, range;
    bool operator==(const s_gpu_fp_descriptor &rhs) const
    {
        return handle == rhs.handle && binding == rhs.binding && element == rhs.element &&
               type == rhs.type && offset == rhs.offset && range == rhs.range;
    }
};

constexpr uint32_t k_gpu_fp_descriptor_batch = 64;
constexpr uint32_t k_source_vertex_indices = 12, k_source_pixel_indices = 52;
constexpr uint32_t k_source_push_bytes = 2u * (k_source_vertex_indices + k_source_pixel_indices);
static_assert((k_source_vertex_indices & 1u) == 0 && (k_source_pixel_indices & 1u) == 0 &&
              k_source_push_bytes == 128u && k_source_pixel_indices <= k_gpu_fp_descriptor_batch,
              "source table push constants pack two 16-bit indices per dword into 128 bytes");
bool gpu_fp_reserve_source_tables(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline);
bool gpu_fp_reserve_source_tables_masked(s_gpu_fastpath *fp, uint32_t stage_mask, gpu_bind_group out_sets[2],
                                         uint32_t *out_view_epoch);
bool gpu_fp_source_indexed_layout(s_gpu_fastpath *fp, gpu_bind_layout layout, uint32_t stage);
uint32_t gpu_fp_pipeline_source_indexed_mask(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline);
uint32_t gpu_fp_source_stage_sets(s_gpu_fastpath *fp, gpu_bind_group out_sets[2]);
gpu_bind_group gpu_fp_source_table(s_gpu_fastpath *fp, uint32_t stage, const s_gpu_fp_descriptor *resources,
                                   uint32_t count, uint32_t *indices);
gpu_bind_group gpu_fp_source_table_masked(s_gpu_fastpath *fp, uint32_t stage, const s_gpu_fp_descriptor *resources,
                                          uint64_t dirty_mask, uint64_t fresh_ubo_mask, uint32_t *indices);
gpu_bind_group gpu_fp_source_table_current(s_gpu_fastpath *fp, uint32_t stage);
void gpu_fp_push_source_indices(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const uint32_t *indices,
                                uint32_t first, uint32_t count);
void gpu_fp_push_source_indices_split(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const uint32_t *indices,
                                      uint32_t vs_count, uint32_t ps_count);

bool gpu_fp_has_pipeline_cache_payload(const void *data, size_t size);

// One bounded batch of writes to a newly allocated source shader set.
void gpu_fp_write_descriptors(s_gpu_fastpath *fp, gpu_bind_group set, const s_gpu_fp_descriptor *descriptors,
                              uint32_t count);

// Pure Vulkan 1.1 per-frame-slot delta descriptor set resolver for non-indexed (baseline) shader sets:
// returns an exact same-frame match with 0 writes, or reuses a completed previous-frame set from the
// current frame slot writing only the bindings that changed (typically just the UBO offset).
gpu_bind_group gpu_fp_resolve_source_set(s_gpu_fastpath *fp, gpu_bind_layout layout,
                                         const s_gpu_fp_descriptor *descriptors, uint32_t count);

struct s_gpu_fp_memexport_range {
    uint64_t base;
    uint64_t end;
    bool write;
    const s_gpu_buffer *buffer; // byte offsets in this buffer, or absolute addresses for Original
};

s_gpu_fastpath *gpu_fp_from_device(s_gpu_backend *device);
bool gpu_fp_supports_xenos_abi6(s_gpu_fastpath *fp);
bool gpu_fp_dynamic_blend(const s_gpu_fastpath *fp);
bool gpu_fp_dynamic_rendering(const s_gpu_fastpath *fp);
bool gpu_fp_gfx_rt_helpers(const s_gpu_fastpath *fp);

enum e_gpu_fp_pack_specialization {
    k_gpu_fp_spec_fragcoord_x = 1u << GPU_MAX_COLOR_ATTACHMENTS,
    k_gpu_fp_spec_fragcoord_y = k_gpu_fp_spec_fragcoord_x << 1,
    k_gpu_fp_spec_alpha_enable = k_gpu_fp_spec_fragcoord_y << 1,
    k_gpu_fp_spec_alpha_control = k_gpu_fp_spec_alpha_enable << 1,
};

struct s_gpu_fp_pack_library {
    gpu_shader module;
    gpu_pipeline_layout layout;
    const char *entry;
    uint8_t specializations;
};

uint32_t gpu_fp_pack_color_outputs(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t shader);
bool gpu_fp_pack_fragment_info(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t shader,
                               uint8_t *out_specializations, uint32_t *out_output_mask);
bool gpu_fp_pack_library_prepare(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t shader, bool fragment,
                                 s_gpu_fp_pack_library *out);
gpu_pipeline_handle gpu_fp_pack_library_build(s_gpu_fastpath *fp, const s_gpu_fp_pack_library &shader, bool fragment,
                                               const s_gpu_graphics_state &state);
s_gpu_pipeline *gpu_fp_pack_graphics_pipeline(s_gpu_fastpath *fp, s_shader_pack *pack, uint32_t vs, uint32_t ps,
                                               const s_xenos_vertex_declaration *declaration,
                                               const s_gpu_graphics_state &state, const gpu_pipeline_handle *shaders);

uint32_t gpu_fp_frame_count(const s_gpu_fastpath *fp);
uint32_t gpu_fp_frame_index(const s_gpu_fastpath *fp);
uint32_t gpu_fp_view_epoch(const s_gpu_fastpath *fp);
uint64_t gpu_fp_device_local_bytes(const s_gpu_fastpath *fp);
uint32_t gpu_fp_vram_pressure(s_gpu_fastpath *fp);
bool gpu_fp_is_rendering(const s_gpu_fastpath *fp);
uint64_t gpu_fp_bindless_serial(const s_gpu_fastpath *fp);
uint32_t gpu_fp_bindless_revision(const s_gpu_fastpath *fp);

void gpu_fp_bindless_set_dummy_view(s_gpu_fastpath *fp, uint32_t binding, gpu_view view);
void gpu_fp_bindless_set_dummy_sampler(s_gpu_fastpath *fp, gpu_sampler sampler);
void gpu_fp_bindless_destroy(s_gpu_fastpath *fp);
void gpu_fp_bindless_pin(s_gpu_fastpath *fp, uint32_t binding, uint32_t slot);
s_gpu_fp_bindless_token *gpu_fp_view_token(s_gpu_image *owner, gpu_view view, uint32_t binding);
uint32_t gpu_fp_bindless_slot_view(s_gpu_fastpath *fp, uint32_t dim, gpu_view view, s_gpu_fp_bindless_token *token);
uint32_t gpu_fp_bindless_slot_sampler(s_gpu_fastpath *fp, gpu_sampler sampler, s_gpu_fp_bindless_token *token);

bool gpu_fp_viewport_cache_valid(const s_gpu_fastpath *fp, const void *cached_cmd, uint32_t cached_epoch);
void gpu_fp_viewport_cache_record(const s_gpu_fastpath *fp, const void **out_cmd, uint32_t *out_epoch);
void gpu_fp_rendering_size(const s_gpu_fastpath *fp, uint32_t *out_width, uint32_t *out_height);
void gpu_fp_set_viewport(s_gpu_fastpath *fp, float x, float y, float w, float h, float min_depth, float max_depth);
void gpu_fp_set_scissor(s_gpu_fastpath *fp, int32_t x, int32_t y, uint32_t w, uint32_t h);

void gpu_fp_translate_dynamic_state(const s_gpu_graphics_state *state, s_gpu_fp_dynamic_state *out_dyn);
bool gpu_fp_pipeline_is_dynamic(const s_gpu_pipeline *pipeline);
void gpu_fp_bind_pipeline(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline);
void gpu_fp_bind_pipeline_dyn(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const s_gpu_fp_dynamic_state *dyn);
void gpu_fp_bind_group(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, uint32_t set_index, gpu_bind_group group,
                       uint32_t dyn_count, const uint32_t *dyn_offsets);
void gpu_fp_bind_group_pair(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, gpu_bind_group set0,
                            uint32_t dyn_count, const uint32_t *dyn_offsets, gpu_bind_group set1);
void gpu_fp_bind_vertex_buffer(s_gpu_fastpath *fp, uint32_t slot, s_gpu_buffer *buffer, uint64_t offset,
                               uint32_t stride);
void gpu_fp_bind_vertex_buffers(s_gpu_fastpath *fp, uint32_t mask, s_gpu_buffer *const *buffers,
                                const uint64_t *offsets, const uint32_t *strides);
void gpu_fp_draw_indexed_u16(s_gpu_fastpath *fp, s_gpu_buffer *index_buffer, uint64_t offset, uint32_t index_count,
                             uint32_t instance_count, uint32_t first, int32_t vertex_offset, uint32_t first_instance);
void gpu_fp_draw_indexed_u32(s_gpu_fastpath *fp, s_gpu_buffer *index_buffer, uint64_t offset, uint32_t index_count,
                             uint32_t instance_count, uint32_t first, int32_t vertex_offset, uint32_t first_instance);
void gpu_fp_draw(s_gpu_fastpath *fp, uint32_t count, uint32_t instances, uint32_t start, uint32_t first_instance);
void gpu_fp_dispatch(s_gpu_fastpath *fp, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z);
// End a submission at a host-visible copy. At most one prefix per frame slot.
bool gpu_fp_copy_readback_prefix(s_gpu_fastpath *fp, s_gpu_buffer *source, s_gpu_buffer *staging, uint32_t bytes);
bool gpu_fp_wait_readback_prefix(s_gpu_fastpath *fp, uint32_t slot);
uint32_t gpu_fp_compute_linear_stride(struct s_shader_pack *pack, uint32_t shader_index);

bool gpu_fp_dispatch_particle_row(s_gpu_fastpath *fp, s_gpu_pipeline *pipeline,
                                  const s_gpu_fp_descriptor *bindings, uint32_t binding_count, uint32_t *indices,
                                  const s_gpu_fp_memexport_range &pool, uint32_t first, uint32_t count);
void gpu_fp_flush_memexports(s_gpu_fastpath *fp);
void gpu_fp_dispatch_memexport(s_gpu_fastpath *fp, uint32_t groups, const s_gpu_fp_memexport_range *ranges,
                               uint32_t count);
struct xe_push_v6;
void gpu_fp_bind_xenos_v6(s_gpu_fastpath *fp, const s_gpu_pipeline *pipeline, const s_gpu_fp_dynamic_state *dynamic,
                          const xe_push_v6 *push, gpu_bind_group set0, const uint32_t offsets[4]);

s_gpu_fp_buffer *gpu_fp_create_upload_storage_buffer(s_gpu_fastpath *fp, uint64_t size, void **out_mapped,
                                                     uint64_t *out_address);
void gpu_fp_destroy_buffer(s_gpu_fastpath *fp, s_gpu_fp_buffer *buffer);

gpu_view gpu_fp_first_layer_view(s_gpu_fastpath *fp, s_gpu_image *image);
enum e_gpu_color_load { k_gpu_color_load_copy, k_gpu_color_load_pwl_decode, k_gpu_color_load_pwl_encode };
struct s_gpu_fp_color_load {
    s_gpu_image *source;
    void *pipeline;
    gpu_bind_group set;
    uint32_t slot;
};
bool gpu_fp_prepare_color_load(s_gpu_fastpath *fp, s_gpu_image *const *colors, uint32_t count, s_gpu_image *depth,
                               uint32_t slot, s_gpu_image *source, e_gpu_color_load mode, s_gpu_fp_color_load *load);
void gpu_fp_begin_color_load(s_gpu_fastpath *fp, const s_gpu_fp_color_load &load);
void gpu_fp_finish_color_load(s_gpu_fastpath *fp, const s_gpu_fp_color_load &load);
void gpu_fp_color_snapshot_sampleable(s_gpu_fastpath *fp, s_gpu_image *image);
bool gpu_fp_image_layout_is_general(const s_gpu_image *image);
bool gpu_fp_transfer_clear_depth(s_gpu_fastpath *fp, s_gpu_image *image, uint32_t flags, float depth, uint32_t stencil);
bool gpu_fp_image_layout_is_undefined(const s_gpu_image *image);

bool gpu_fp_cropped_depth_pipeline_ready(void);
bool gpu_fp_cropped_depth_create_pipeline(s_gpu_fastpath *fp);
void gpu_fp_cropped_depth_destroy_pipeline(s_gpu_fastpath *fp);
bool gpu_fp_cropped_depth_dispatch(s_gpu_fastpath *fp, s_gpu_image *src_image, s_gpu_image *dst_image,
                                   s_gpu_buffer *ring_buffer, uint32_t params_offset, uint32_t params_size,
                                   uint32_t width, uint32_t height, uint32_t dest_x, uint32_t dest_y);
bool gpu_fp_decode_7e3(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_image *destination);
bool gpu_fp_fxaa(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_image *destination, s_gpu_buffer *parameters,
                 uint32_t parameters_offset, uint32_t width, uint32_t height);
bool gpu_fp_smaa(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_image *edges, s_gpu_image *weights,
                 s_gpu_image *destination, s_gpu_buffer *parameters, uint32_t parameters_offset, uint32_t width,
                 uint32_t height);
bool gpu_fp_present_gamma(s_gpu_fastpath *fp, s_gpu_image *source, s_gpu_buffer *ramp, uint32_t ramp_offset,
                          bool packed_7e3);
bool gpu_fp_swapchain_pre_transformed(const s_gpu_fastpath *fp);
bool gpu_fp_swapchain_transform_changed(s_gpu_fastpath *fp);

#endif
