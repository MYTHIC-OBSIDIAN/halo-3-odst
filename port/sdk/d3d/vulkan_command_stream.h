#ifndef PORT_D3D_VULKAN_COMMAND_STREAM_H
#define PORT_D3D_VULKAN_COMMAND_STREAM_H

// Stage the current frame's Vulkan commands in issue order so a later full
// overwrite can change an earlier attachment store before vkCmdBeginRendering.
// Only the frame primary is deferred. Uploads and immediate submissions keep
// their own command buffers. A full arena emits its prefix with all live stores.
#include "vulkan_mini.h"
#include "gpu_crt.h"

template <class T> struct s_command_array {
    const T *data;
    uint32_t count;
};
template <class T> inline s_command_array<T> command_array(const T *data, uint32_t count = 1)
{
    return {data, count};
}

struct s_vulkan_command_stream {
    static constexpr size_t capacity = 2 * 1024 * 1024;
    struct s_fast_dispatch {
        PFN_vkCmdPushConstants push_constants;
        PFN_vkCmdBindVertexBuffers2 bind_vertex_buffers2;
        PFN_vkCmdBindIndexBuffer bind_index_buffer;
        PFN_vkCmdDrawIndexed draw_indexed;
        PFN_vkCmdDraw draw;
        PFN_vkCmdBindPipeline bind_pipeline;
        PFN_vkCmdBindDescriptorSets bind_descriptor_sets;
        PFN_vkCmdSetCullMode set_cull_mode;
        PFN_vkCmdSetFrontFace set_front_face;
        PFN_vkCmdSetDepthBiasEnable set_depth_bias_enable;
        PFN_vkCmdSetDepthBias set_depth_bias;
        PFN_vkCmdSetDepthTestEnable set_depth_test_enable;
        PFN_vkCmdSetDepthWriteEnable set_depth_write_enable;
        PFN_vkCmdSetDepthCompareOp set_depth_compare_op;
        PFN_vkCmdSetStencilTestEnable set_stencil_test_enable;
        PFN_vkCmdBindVertexBuffers bind_vertex_buffers;
    };
    enum e_opcode : uint32_t {
        k_op_generic = 0,
        k_op_push_constants = 1,
        k_op_bind_vb2 = 2,
        k_op_bind_ib = 3,
        k_op_draw_indexed = 4,
        k_op_draw = 5,
        k_op_bind_pipeline = 6,
        k_op_bind_desc_sets = 7,
        k_op_set_dyn_u32 = 8,
        k_op_set_depth_bias = 9,
    };
    enum e_dyn_subop : uint32_t {
        k_dyn_cull_mode = 0,
        k_dyn_front_face = 1,
        k_dyn_depth_bias_enable = 2,
        k_dyn_depth_test_enable = 3,
        k_dyn_depth_write_enable = 4,
        k_dyn_depth_compare_op = 5,
        k_dyn_stencil_test_enable = 6,
    };
    struct alignas(8) s_header {
        uint32_t size;
        uint32_t opcode;
    };
    struct alignas(8) s_op_push_constants {
        VkPipelineLayout layout;
        uint32_t stages, offset, size, _pad;
    };
    struct alignas(8) s_op_bind_vb2 {
        uint32_t first, count;
    };
    struct alignas(8) s_op_bind_ib {
        VkBuffer buffer;
        VkDeviceSize offset;
        uint32_t index_type, _pad;
    };
    struct alignas(8) s_op_draw_indexed {
        uint32_t index_count, instance_count, first_index;
        int32_t vertex_offset;
        uint32_t first_instance, _pad;
    };
    struct alignas(8) s_op_draw {
        uint32_t vertex_count, instance_count, first_vertex, first_instance;
    };
    struct alignas(8) s_op_bind_pipeline {
        VkPipeline pipeline;
        uint32_t bind_point, _pad;
    };
    struct alignas(8) s_op_bind_desc_sets {
        VkPipelineLayout layout;
        uint32_t bind_point, first, set_count, offset_count;
    };
    struct alignas(8) s_op_set_dyn_u32 {
        uint32_t subop, value;
    };
    struct alignas(8) s_op_set_depth_bias {
        float constant, slope;
    };

    VkCommandBuffer primary;
    uint8_t *data;
    size_t used;
    uint64_t epoch;
    s_fast_dispatch dispatch;
    void (*before_flush)(void *);
    void *before_flush_ctx;

    static uint64_t aligned(uint64_t size) { return (size + 7u) & ~uint64_t(7); }

    static void replay(const uint8_t *buf, size_t bytes, VkCommandBuffer cb, const s_fast_dispatch &d)
    {
        for (size_t at = 0; at < bytes;) {
            const auto *op = reinterpret_cast<const s_header *>(buf + at);
            const uint8_t *body = reinterpret_cast<const uint8_t *>(op + 1);
            switch (op->opcode) {
            case k_op_push_constants: {
                const auto *p = reinterpret_cast<const s_op_push_constants *>(body);
                d.push_constants(cb, p->layout, p->stages, p->offset, p->size, p + 1);
                break;
            }
            case k_op_bind_vb2: {
                const auto *p = reinterpret_cast<const s_op_bind_vb2 *>(body);
                const uint32_t n = p->count;
                const auto *bufs = reinterpret_cast<const VkBuffer *>(p + 1);
                const auto *offs = reinterpret_cast<const VkDeviceSize *>(bufs + n);
                const auto *strs = offs + n;
                if (d.bind_vertex_buffers2)
                    d.bind_vertex_buffers2(cb, p->first, n, bufs, offs, nullptr, strs);
                else
                    d.bind_vertex_buffers(cb, p->first, n, bufs, offs);
                break;
            }
            case k_op_bind_ib: {
                const auto *p = reinterpret_cast<const s_op_bind_ib *>(body);
                d.bind_index_buffer(cb, p->buffer, p->offset, (VkIndexType)p->index_type);
                break;
            }
            case k_op_draw_indexed: {
                const auto *p = reinterpret_cast<const s_op_draw_indexed *>(body);
                d.draw_indexed(cb, p->index_count, p->instance_count, p->first_index, p->vertex_offset,
                               p->first_instance);
                break;
            }
            case k_op_draw: {
                const auto *p = reinterpret_cast<const s_op_draw *>(body);
                d.draw(cb, p->vertex_count, p->instance_count, p->first_vertex, p->first_instance);
                break;
            }
            case k_op_bind_pipeline: {
                const auto *p = reinterpret_cast<const s_op_bind_pipeline *>(body);
                d.bind_pipeline(cb, (VkPipelineBindPoint)p->bind_point, p->pipeline);
                break;
            }
            case k_op_bind_desc_sets: {
                const auto *p = reinterpret_cast<const s_op_bind_desc_sets *>(body);
                const auto *sets = reinterpret_cast<const VkDescriptorSet *>(p + 1);
                const auto *offs = p->offset_count ? reinterpret_cast<const uint32_t *>(sets + p->set_count) : nullptr;
                d.bind_descriptor_sets(cb, (VkPipelineBindPoint)p->bind_point, p->layout, p->first, p->set_count,
                                       sets, p->offset_count, offs);
                break;
            }
            case k_op_set_dyn_u32: {
                const auto *p = reinterpret_cast<const s_op_set_dyn_u32 *>(body);
                switch (p->subop) {
                case k_dyn_cull_mode:           d.set_cull_mode(cb, (VkCullModeFlags)p->value); break;
                case k_dyn_front_face:          d.set_front_face(cb, (VkFrontFace)p->value); break;
                case k_dyn_depth_bias_enable:   d.set_depth_bias_enable(cb, (VkBool32)p->value); break;
                case k_dyn_depth_test_enable:   d.set_depth_test_enable(cb, (VkBool32)p->value); break;
                case k_dyn_depth_write_enable:  d.set_depth_write_enable(cb, (VkBool32)p->value); break;
                case k_dyn_depth_compare_op:    d.set_depth_compare_op(cb, (VkCompareOp)p->value); break;
                case k_dyn_stencil_test_enable: d.set_stencil_test_enable(cb, (VkBool32)p->value); break;
                }
                break;
            }
            case k_op_set_depth_bias: {
                const auto *p = reinterpret_cast<const s_op_set_depth_bias *>(body);
                d.set_depth_bias(cb, p->constant, 0.0f, p->slope);
                break;
            }
            default: {
                using t_run = void (*)(const void *, VkCommandBuffer);
                t_run run;
                memcpy(&run, body, sizeof(run));
                run(body + 8, cb);
                break;
            }
            }
            at += op->size;
        }
    }

    void flush()
    {
        if (before_flush) before_flush(before_flush_ctx);
        replay(data, used, primary, dispatch);
        used = 0;
        ++epoch;
    }

    inline uint8_t *alloc_fast(VkCommandBuffer cmd, e_opcode opcode, size_t body_bytes)
    {
        if (__builtin_expect(!primary || cmd != primary || !data, 0))
            return nullptr;
        const size_t total = sizeof(s_header) + aligned(body_bytes);
        if (__builtin_expect(used + total > capacity, 0)) {
            flush();
            if (total > capacity) return nullptr;
        }
        auto *op = reinterpret_cast<s_header *>(data + used);
        op->size = uint32_t(total);
        op->opcode = opcode;
        used += total;
        return reinterpret_cast<uint8_t *>(op + 1);
    }

    inline void emit_push_constants(VkCommandBuffer cmd, VkPipelineLayout layout, VkShaderStageFlags stages,
                                    uint32_t offset, uint32_t size, const void *values)
    {
        uint8_t *body = alloc_fast(cmd, k_op_push_constants, sizeof(s_op_push_constants) + size);
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_push_constants *>(body);
            p->layout = layout;
            p->stages = stages;
            p->offset = offset;
            p->size = size;
            memcpy(p + 1, values, size);
        } else {
            dispatch.push_constants(cmd, layout, stages, offset, size, values);
        }
    }

    inline void emit_bind_vb2_1(VkCommandBuffer cmd, uint32_t binding, VkBuffer buffer, VkDeviceSize offset,
                                VkDeviceSize stride)
    {
        uint8_t *body = alloc_fast(cmd, k_op_bind_vb2, sizeof(s_op_bind_vb2) + 3u * sizeof(uint64_t));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_bind_vb2 *>(body);
            p->first = binding;
            p->count = 1u;
            auto *bufs = reinterpret_cast<VkBuffer *>(p + 1);
            auto *offs = reinterpret_cast<VkDeviceSize *>(bufs + 1);
            bufs[0] = buffer;
            offs[0] = offset;
            offs[1] = stride;
        } else if (dispatch.bind_vertex_buffers2) {
            dispatch.bind_vertex_buffers2(cmd, binding, 1u, &buffer, &offset, nullptr, &stride);
        } else {
            dispatch.bind_vertex_buffers(cmd, binding, 1u, &buffer, &offset);
        }
    }

    inline void emit_bind_vb2(VkCommandBuffer cmd, uint32_t first, uint32_t count, const VkBuffer *buffers,
                              const VkDeviceSize *offsets, const VkDeviceSize *strides)
    {
        uint8_t *body = alloc_fast(cmd, k_op_bind_vb2, sizeof(s_op_bind_vb2) + size_t(count) * 3u * sizeof(uint64_t));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_bind_vb2 *>(body);
            p->first = first;
            p->count = count;
            auto *bufs = reinterpret_cast<VkBuffer *>(p + 1);
            auto *offs = reinterpret_cast<VkDeviceSize *>(bufs + count);
            auto *strs = offs + count;
            memcpy(bufs, buffers, size_t(count) * sizeof(VkBuffer));
            memcpy(offs, offsets, size_t(count) * sizeof(VkDeviceSize));
            memcpy(strs, strides, size_t(count) * sizeof(VkDeviceSize));
        } else if (dispatch.bind_vertex_buffers2) {
            dispatch.bind_vertex_buffers2(cmd, first, count, buffers, offsets, nullptr, strides);
        } else {
            dispatch.bind_vertex_buffers(cmd, first, count, buffers, offsets);
        }
    }

    inline void emit_bind_ib(VkCommandBuffer cmd, VkBuffer buffer, VkDeviceSize offset, VkIndexType index_type)
    {
        uint8_t *body = alloc_fast(cmd, k_op_bind_ib, sizeof(s_op_bind_ib));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_bind_ib *>(body);
            p->buffer = buffer;
            p->offset = offset;
            p->index_type = (uint32_t)index_type;
        } else {
            dispatch.bind_index_buffer(cmd, buffer, offset, index_type);
        }
    }

    inline void emit_draw_indexed(VkCommandBuffer cmd, uint32_t index_count, uint32_t instance_count,
                                  uint32_t first_index, int32_t vertex_offset, uint32_t first_instance)
    {
        uint8_t *body = alloc_fast(cmd, k_op_draw_indexed, sizeof(s_op_draw_indexed));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_draw_indexed *>(body);
            p->index_count = index_count;
            p->instance_count = instance_count;
            p->first_index = first_index;
            p->vertex_offset = vertex_offset;
            p->first_instance = first_instance;
        } else {
            dispatch.draw_indexed(cmd, index_count, instance_count, first_index, vertex_offset, first_instance);
        }
    }

    inline void emit_draw(VkCommandBuffer cmd, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex,
                          uint32_t first_instance)
    {
        uint8_t *body = alloc_fast(cmd, k_op_draw, sizeof(s_op_draw));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_draw *>(body);
            p->vertex_count = vertex_count;
            p->instance_count = instance_count;
            p->first_vertex = first_vertex;
            p->first_instance = first_instance;
        } else {
            dispatch.draw(cmd, vertex_count, instance_count, first_vertex, first_instance);
        }
    }

    inline void emit_bind_pipeline(VkCommandBuffer cmd, VkPipelineBindPoint bind_point, VkPipeline pipeline)
    {
        uint8_t *body = alloc_fast(cmd, k_op_bind_pipeline, sizeof(s_op_bind_pipeline));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_bind_pipeline *>(body);
            p->pipeline = pipeline;
            p->bind_point = (uint32_t)bind_point;
        } else {
            dispatch.bind_pipeline(cmd, bind_point, pipeline);
        }
    }

    inline void emit_bind_descriptor_sets(VkCommandBuffer cmd, VkPipelineBindPoint bind_point, VkPipelineLayout layout,
                                          uint32_t first, uint32_t set_count, const VkDescriptorSet *sets,
                                          uint32_t offset_count, const uint32_t *offsets)
    {
        const size_t sets_bytes = size_t(set_count) * sizeof(VkDescriptorSet);
        const size_t offs_bytes = size_t(offset_count) * sizeof(uint32_t);
        uint8_t *body = alloc_fast(cmd, k_op_bind_desc_sets, sizeof(s_op_bind_desc_sets) + sets_bytes + offs_bytes);
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_bind_desc_sets *>(body);
            p->layout = layout;
            p->bind_point = (uint32_t)bind_point;
            p->first = first;
            p->set_count = set_count;
            p->offset_count = offset_count;
            uint8_t *dst = reinterpret_cast<uint8_t *>(p + 1);
            if (set_count) memcpy(dst, sets, sets_bytes);
            if (offset_count) memcpy(dst + sets_bytes, offsets, offs_bytes);
        } else {
            dispatch.bind_descriptor_sets(cmd, bind_point, layout, first, set_count, sets, offset_count, offsets);
        }
    }

    inline void emit_set_dyn_u32(VkCommandBuffer cmd, e_dyn_subop subop, uint32_t value)
    {
        uint8_t *body = alloc_fast(cmd, k_op_set_dyn_u32, sizeof(s_op_set_dyn_u32));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_set_dyn_u32 *>(body);
            p->subop = subop;
            p->value = value;
        } else {
            switch (subop) {
            case k_dyn_cull_mode:           dispatch.set_cull_mode(cmd, (VkCullModeFlags)value); break;
            case k_dyn_front_face:          dispatch.set_front_face(cmd, (VkFrontFace)value); break;
            case k_dyn_depth_bias_enable:   dispatch.set_depth_bias_enable(cmd, (VkBool32)value); break;
            case k_dyn_depth_test_enable:   dispatch.set_depth_test_enable(cmd, (VkBool32)value); break;
            case k_dyn_depth_write_enable:  dispatch.set_depth_write_enable(cmd, (VkBool32)value); break;
            case k_dyn_depth_compare_op:    dispatch.set_depth_compare_op(cmd, (VkCompareOp)value); break;
            case k_dyn_stencil_test_enable: dispatch.set_stencil_test_enable(cmd, (VkBool32)value); break;
            }
        }
    }

    inline void emit_set_depth_bias(VkCommandBuffer cmd, float constant, float slope)
    {
        uint8_t *body = alloc_fast(cmd, k_op_set_depth_bias, sizeof(s_op_set_depth_bias));
        if (__builtin_expect(body != nullptr, 1)) {
            auto *p = reinterpret_cast<s_op_set_depth_bias *>(body);
            p->constant = constant;
            p->slope = slope;
        } else {
            dispatch.set_depth_bias(cmd, constant, 0.0f, slope);
        }
    }

    template <class F> F *reserve(VkCommandBuffer cmd, uint64_t extra = 0)
    {
        static_assert(__is_trivially_copyable(F) && alignof(F) <= 8, "Vulkan command payload");
        if (!primary || cmd != primary || !data) return nullptr;
        const size_t fixed = sizeof(s_header) + 8u + aligned(sizeof(F));
        if (extra > capacity - fixed || used + fixed + extra > capacity) {
            flush();
            if (extra > capacity - fixed) return nullptr;
        }
        auto *op = reinterpret_cast<s_header *>(data + used);
        op->size = uint32_t(fixed + extra);
        op->opcode = k_op_generic;
        void (*run)(const void *, VkCommandBuffer) = [](const void *payload, VkCommandBuffer cb) {
            (*static_cast<const F *>(payload))(cb);
        };
        static_assert(sizeof(run) <= 8u, "Vulkan command function pointer");
        uint8_t *body = reinterpret_cast<uint8_t *>(op + 1);
        memcpy(body, &run, sizeof(run));
        used += op->size;
        return reinterpret_cast<F *>(body + 8);
    }

    template <class T> static uint64_t bytes(T) { return 0; }
    template <class T> static uint64_t bytes(s_command_array<T> a)
    {
        return a.data ? aligned(uint64_t(a.count) * sizeof(T)) : 0;
    }
    template <class T> static T capture(T value, uint8_t *&) { return value; }
    template <class T> static const T *capture(s_command_array<T> a, uint8_t *&tail)
    {
        if (!a.count) return nullptr;
        if (!tail || !a.data) return a.data;
        auto *copy = reinterpret_cast<const T *>(tail);
        memcpy(tail, a.data, size_t(a.count) * sizeof(T));
        tail += bytes(a);
        return copy;
    }

    template <class Fn, class... Args> void emit(Fn fn, VkCommandBuffer cmd, Args... args)
    {
        auto bind = [=](auto... values) { return [=](VkCommandBuffer cb) { fn(cb, values...); }; };
        uint8_t *tail = nullptr;
        using F = decltype(bind(capture(args, tail)...));
        auto *op = reserve<F>(cmd, (uint64_t(0) + ... + bytes(args)));
        if (op) tail = reinterpret_cast<uint8_t *>(op) + aligned(sizeof(F));
        const auto call = bind(capture(args, tail)...);
        if (op)
            memcpy(op, &call, sizeof(call));
        else
            call(cmd);
    }

    void barrier(PFN_vkCmdPipelineBarrier2 fn, VkCommandBuffer cmd, const VkDependencyInfo &dep)
    {
        // Extension chains have caller-owned payloads of arbitrary size.
        auto chained = [](const auto *items, uint32_t count) {
            for (uint32_t i = 0; i < count; ++i)
                if (items[i].pNext) return true;
            return false;
        };
        if (dep.pNext || chained(dep.pMemoryBarriers, dep.memoryBarrierCount) ||
            chained(dep.pBufferMemoryBarriers, dep.bufferMemoryBarrierCount) ||
            chained(dep.pImageMemoryBarriers, dep.imageMemoryBarrierCount)) {
            if (cmd == primary) flush();
            fn(cmd, &dep);
            return;
        }
        auto record = [fn, dep](VkCommandBuffer cb, const VkMemoryBarrier2 *memory,
                                const VkBufferMemoryBarrier2 *buffers, const VkImageMemoryBarrier2 *images) {
            auto copy = dep;
            copy.pMemoryBarriers = memory;
            copy.pBufferMemoryBarriers = buffers;
            copy.pImageMemoryBarriers = images;
            fn(cb, &copy);
        };
        emit(record, cmd, command_array(dep.pMemoryBarriers, dep.memoryBarrierCount),
             command_array(dep.pBufferMemoryBarriers, dep.bufferMemoryBarrierCount),
             command_array(dep.pImageMemoryBarriers, dep.imageMemoryBarrierCount));
    }
};

#endif
