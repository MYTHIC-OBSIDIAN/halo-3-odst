// Performance pack VS/PS linkage on devices without shaderClipDistance. DXC writes
// individual user-plane distances through constant indices into an Output array.
// Pass the same values through two perspective-correct float4s and clip in the PS.
#pragma once
#include "gpu_crt.h"
#include <stdint.h>

namespace vulkan_clip
{
inline uint32_t *emulate(const uint32_t *code, size_t bytes, size_t *out_bytes)
{
    enum {
        EntryPoint = 15,
        Capability = 17,
        TypeBool = 20,
        TypeInt = 21,
        TypeFloat = 22,
        TypeVector = 23,
        TypePointer = 32,
        Constant = 43,
        ConstantNull = 46,
        Function = 54,
        Variable = 59,
        Load = 61,
        Store = 62,
        AccessChain = 65,
        InBoundsAccessChain = 66,
        Decorate = 71,
        Any = 154,
        LogicalOr = 166,
        FOrdLessThan = 184,
        SelectionMerge = 247,
        Label = 248,
        BranchConditional = 250,
        Kill = 252
    };
    constexpr uint32_t first_location = 14; // free in the performance vertex outputs and fragment inputs (0..13)
    size_t words = bytes / 4;
    if (bytes % 4 || words < 5 || code[0] != 0x07230203 || !code[3] || code[3] > (1u << 22)) return nullptr;
    uint32_t stage = ~0u, entry = 0, clip = 0, f32 = 0, b1 = 0, f4 = 0, b4 = 0, ptr = 0;
    uint32_t uint_type = 0, index[4] = {}, next_id = code[3];
    uint32_t conflict_ids[16] = {};
    uint32_t conflict_id_count = 0;
    bool has_position = false, varying_conflict = false;
    size_t annotations = 0, declarations = 0, prologue = 0, entry_label = 0;
    bool in_entry = false, after_label = false;
    for (size_t i = 5; i < words;) {
        const uint32_t *p = code + i;
        uint32_t n = p[0] >> 16, op = p[0] & 65535;
        if (!n || n > words - i) return nullptr;
        if (op == EntryPoint && n >= 4) {
            if (entry) return nullptr;
            stage = p[1];
            entry = p[2];
        }
        if (!annotations && op >= 19 && op <= 39) annotations = i;
        if (op == Decorate && n == 4 && p[2] == 11 && p[3] == 0) has_position = true;
        if (op == 72 /* MemberDecorate */ && n == 5 && p[3] == 11 && p[4] == 0) has_position = true;
        if (op == Decorate && n == 4 && p[2] == 11 && p[3] == 3) clip = p[1];
        if (op == Decorate && n == 4 && p[2] == 30 && (p[3] == first_location || p[3] == first_location + 1)) {
            if (conflict_id_count < 16) conflict_ids[conflict_id_count++] = p[1];
            else varying_conflict = true;
        }
        if (op == Variable && n >= 4 && conflict_id_count != 0) {
            const uint32_t target_sc = stage == 0 ? 3u : 1u; // VS Output or PS Input
            if (p[3] == target_sc) {
                for (uint32_t c = 0; c < conflict_id_count; ++c)
                    if (conflict_ids[c] == p[2]) varying_conflict = true;
            }
        }
        if (op == TypeFloat && n == 3 && p[2] == 32) f32 = p[1];
        if (op == TypeBool && n == 2) b1 = p[1];
        if (op == TypeInt && n == 4 && p[2] == 32 && !p[3]) uint_type = p[1];
        if (op == TypeVector && n == 4 && p[3] == 4) {
            if (p[2] == f32) f4 = p[1];
            if (p[2] == b1) b4 = p[1];
        }
        if (op == TypePointer && n == 4 && p[2] == (stage == 0 ? 3u : 1u) && p[3] == f4) ptr = p[1];
        if (op == Constant && n == 4 && p[1] == uint_type && p[3] < 4) index[p[3]] = p[2];
        if (after_label && op != Variable) {
            prologue = i;
            after_label = false;
        }
        if (op == Function && n == 5) {
            if (!declarations) declarations = i;
            in_entry = p[2] == entry;
        }
        if (in_entry && op == Label && n == 2) {
            entry_label = i;
            after_label = true;
            in_entry = false;
        }
        i += n;
    }
    // Tessellation control-point VS (e.g., water patch VS -> HS) never writes BuiltIn Position
    // and never feeds a fragment shader directly; keep it unchanged.
    if (stage == 0 && !has_position && !clip) {
        auto *copy = (uint32_t *)malloc(bytes);
        if (!copy) return nullptr;
        memcpy(copy, code, bytes);
        *out_bytes = bytes;
        return copy;
    }
    if (varying_conflict) return nullptr; // a custom pack already occupies these varyings
    if ((stage != 0 && stage != 4) || !prologue || !declarations || !annotations || (stage && clip)) return nullptr;
    // Every rewritten instruction is at most its original size; only the two interface
    // operands, declarations and entry prologue grow the module.
    if (words > SIZE_MAX / 4 - 160) return nullptr;
    auto *out = (uint32_t *)malloc((words + 160) * 4);
    if (!out) return nullptr;
    uint32_t *dst = out;
    auto emit = [&](uint32_t op, auto... operands) {
        *dst++ = (uint32_t(sizeof...(operands) + 1) << 16) | op;
        ((*dst++ = operands), ...);
    };
    const uint32_t varying[] = {clip ? clip : next_id++, next_id++};
    const uint32_t zero = next_id++;
    memcpy(dst, code, 20);
    dst += 5;
    for (size_t i = 5; i < words;) {
        const uint32_t *p = code + i;
        uint32_t n = p[0] >> 16, op = p[0] & 65535;
        if (i == annotations)
            for (uint32_t j = 0; j < 2; ++j) emit(Decorate, varying[j], 30, first_location + j);
        if (i == declarations) {
            if (!f32) emit(TypeFloat, f32 = next_id++, 32);
            if (!f4) emit(TypeVector, f4 = next_id++, f32, 4);
            if (!ptr) emit(TypePointer, ptr = next_id++, stage == 0 ? 3 : 1, f4);
            if (stage == 4) {
                if (!b1) emit(TypeBool, b1 = next_id++);
                if (!b4) emit(TypeVector, b4 = next_id++, b1, 4);
            } else if (clip) {
                if (!uint_type) emit(TypeInt, uint_type = next_id++, 32, 0);
                for (uint32_t j = 0; j < 4; ++j)
                    if (!index[j]) emit(Constant, uint_type, index[j] = next_id++, j);
            }
            emit(ConstantNull, f4, zero);
            for (auto var : varying) emit(Variable, ptr, var, stage == 0 ? 3 : 1);
        }
        if (i == prologue) {
            if (stage == 0) {
                for (auto var : varying) emit(Store, var, zero);
            } else {
                uint32_t negative[2];
                for (uint32_t j = 0; j < 2; ++j) {
                    uint32_t value = next_id++, mask = next_id++;
                    emit(Load, f4, value, varying[j]);
                    emit(FOrdLessThan, b4, mask, value, zero);
                    emit(Any, b1, negative[j] = next_id++, mask);
                }
                uint32_t discard = next_id++, kill = next_id++, merge = code[entry_label + 1];
                emit(LogicalOr, b1, discard, negative[0], negative[1]);
                emit(SelectionMerge, merge, 0);
                emit(BranchConditional, discard, kill, merge);
                emit(Label, kill);
                emit(Kill);
                emit(Label, merge);
            }
        }
        if (i == entry_label && stage == 4) {
            // Keep the original label on the continuation: successor Phi nodes refer to it.
            emit(Label, next_id++);
        } else if (op == EntryPoint) {
            memcpy(dst, p, n * 4);
            *dst += (clip ? 1u : 2u) << 16;
            dst += n;
            if (!clip) *dst++ = varying[0];
            *dst++ = varying[1];
        } else if ((op == AccessChain || op == InBoundsAccessChain) && n >= 4 && p[3] == clip) {
            // Pack compilers emit a constant index, signed or unsigned. Read its literal.
            uint32_t component = 8;
            if (n == 5)
                for (size_t k = annotations; k < declarations; k += code[k] >> 16)
                    if (code[k] == ((4u << 16) | Constant) && code[k + 2] == p[4]) {
                        component = code[k + 3];
                        break;
                    }
            if (component >= 8) {
                free(out);
                return nullptr;
            }
            emit(op, p[1], p[2], varying[component / 4], index[component % 4]);
        } else if (!(op == Capability && n == 2 && p[1] == 32) &&
                   !(op == Decorate && n == 4 && p[1] == clip && p[2] == 11) &&
                   !(op == Variable && n >= 4 && p[2] == clip)) {
            memcpy(dst, p, n * 4);
            dst += n;
        }
        i += n;
    }
    out[3] = next_id;
    *out_bytes = size_t(dst - out) * 4;
    return out;
}
} // namespace vulkan_clip
