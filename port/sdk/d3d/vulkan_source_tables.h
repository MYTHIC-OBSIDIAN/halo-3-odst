// Adapt a reflected graphics stage to descriptor arrays. The original variable IDs become
// pointers to selected array elements, so all member accesses and texture operations stay intact.
#pragma once

struct s_source_binding {
    uint32_t binding, table, index;
    uint32_t variable, pointer, pointee, storage;
    uint32_t array_variable, kind;
};

static uint32_t *source_table_shader(const uint32_t *code, size_t size, uint32_t stage, s_source_binding *bindings,
                                     uint32_t count, uint32_t page_size, size_t *result_size)
{
    enum {
        EntryPoint = 15,
        Capability = 17,
        TypeInt = 21,
        TypeArray = 28,
        TypeStruct = 30,
        TypePointer = 32,
        Constant = 43,
        Function = 54,
        FunctionEnd = 56,
        Variable = 59,
        Load = 61,
        AccessChain = 65,
        Decorate = 71,
        MemberDecorate = 72,
        ShiftRightLogical = 194,
        BitwiseAnd = 199,
        Label = 248
    };
    const size_t words = size / 4;
    const uint32_t max_count = stage ? k_source_pixel_indices : k_source_vertex_indices;
    if (words < 5 || words > (1u << 24) || !code[3] || code[3] > (1u << 22) || code[0] != 0x07230203 ||
        code[1] < 0x00010300 || !count || count > max_count || page_size > 65536u)
        return nullptr;
    const uint32_t set = stage, first_word = stage ? (k_source_vertex_indices / 2u) : 0u;
    const uint32_t word_count = (count + 1u) / 2u;
    uint32_t uint_type = 0, entry = 0, bound = code[3];
    size_t types = 0, functions = 0, prologue = 0;
    // DXC emits one entry point. Other functions in the module (e.g. the alpha
    // test helper) may operate on values passed to them, but cannot use its local pointers.
    for (size_t i = 5; i < words;) {
        const uint32_t *p = code + i;
        const uint32_t n = *p >> 16, op = *p & 65535;
        if (!n || n > words - i)
            return nullptr;
        if ((op == Function && n != 5) || (op == Decorate && n < 3))
            return nullptr;
        // A single indexed image binding also contains color views. Keep
        // depth-reference samples on their distinct reflected image binding.
        if (op == 89 || op == 90 || op == 93 || op == 94 || op == 97 ||
            op == 307 || op == 308 || op == 311 || op == 312 || op == 315)
            return nullptr;
        if (op == EntryPoint) {
            if (entry || n < 4 || p[1] != (stage ? 4u : 0u))
                return nullptr;
            entry = p[2];
        }
        if (!types && op >= 19 && op <= 39)
            types = i;
        if (!functions && op == Function)
            functions = i;
        if (op == TypeInt && n == 4 && p[2] == 32 && !p[3])
            uint_type = p[1];
        if (op == Variable && n >= 4 && p[3] == 9)
            return nullptr; // existing push constants
        if (op == Decorate && n == 4 && p[2] == 33) {
            uint32_t j = 0;
            while (j < count && bindings[j].binding != p[3])
                ++j;
            if (j == count || bindings[j].variable)
                return nullptr;
            bindings[j].variable = p[1];
        }
        i += n;
    }
    if (!entry || !types || !functions)
        return nullptr;
    auto find = [&](uint32_t id) -> s_source_binding * {
        for (uint32_t j = 0; j < count; ++j)
            if (bindings[j].variable == id)
                return bindings + j;
        return nullptr;
    };
    for (size_t i = types; i < functions; i += code[i] >> 16) {
        const uint32_t *p = code + i;
        if ((*p & 65535) == Variable && (*p >> 16) == 4)
            if (auto *b = find(p[2])) {
                b->pointer = p[1];
                b->storage = p[3];
            }
    }
    for (size_t i = types; i < functions; i += code[i] >> 16) {
        const uint32_t *p = code + i;
        if ((*p & 65535) == TypePointer && (*p >> 16) == 4)
            for (uint32_t j = 0; j < count; ++j)
                if (bindings[j].pointer == p[1])
                    bindings[j].pointee = p[3];
    }
    for (size_t i = types; i < functions; i += code[i] >> 16) {
        const uint32_t *p = code + i;
        const uint32_t op = *p & 65535;
        if (op == TypeStruct || op == 25 || op == 26) // struct, image, sampler
            for (uint32_t j = 0; j < count; ++j)
                if ((*p >> 16) >= 2 && bindings[j].pointee == p[1])
                    bindings[j].kind = op;
    }
    for (uint32_t j = 0; j < count; ++j) {
        auto &b = bindings[j];
        if (b.kind != (b.table == 0 ? uint32_t(TypeStruct) : b.table == 1 ? 25u : 26u))
            return nullptr;
        if (!b.pointee || b.storage != (b.table == 0 ? 2u : 0u))
            return nullptr;
        b.index = j;
        b.array_variable = bound++;
    }
    size_t helper_uses = 0;
    uint32_t fn = 0;
    bool locals = false;
    for (size_t i = 5; i < words; i += code[i] >> 16) {
        const uint32_t *p = code + i;
        const uint32_t n = *p >> 16, op = *p & 65535;
        if (op == Decorate && n >= 3 && find(p[1]) && !(n == 4 && (p[2] == 33 || (p[2] == 34 && p[3] == set))))
            return nullptr;
        if (op == Function)
            fn = p[2];
        if (fn == entry && op == Label && !prologue)
            locals = true;
        else if (locals && op != Variable) {
            prologue = i;
            locals = false;
        }
        if (fn && fn != entry) {
            // PerformanceFetch is read inside a helper. Other pointer uses in helpers
            // keep the reflected module. Literal operands can conservatively decline.
            for (uint32_t k = 1; k < n; ++k) {
                if (!find(p[k]))
                    continue;
                if (k == 3 && (op == AccessChain || op == 66 || op == Load))
                    ++helper_uses;
                else if (!(op == 12 && k == 4) && !(op == 81 && k >= 4) && !(op == 79 && k >= 5))
                    return nullptr;
            }
        }
        if (op == FunctionEnd)
            fn = 0;
    }
    if (!prologue)
        return nullptr;

    // Fixed additions: push-constant struct of packed uint16 pairs, mask/shift constants,
    // per-binding array/pointer/variable, and prologue/helper descriptor selection instructions.
    auto *out = (uint32_t *)malloc((words + 128 + 48 * count + 20 * helper_uses) * sizeof(uint32_t));
    if (!out)
        return nullptr;
    uint32_t *dst = out;
    auto emit = [&](auto... values) { ((*dst++ = uint32_t(values)), ...); };
    auto copy = [&](const uint32_t *p, size_t n) {
        memcpy(dst, p, n * 4);
        dst += n;
    };
    const uint32_t block = bound++, push_ptr = bound++, push = bound++, word_ptr = bound++, length = bound++;
    const uint32_t const_mask = bound++, const_16 = bound++;
    uint32_t word_constants[32] = {};
    for (uint32_t w = 0; w < word_count; ++w)
        word_constants[w] = bound++;
    auto select = [&](const s_source_binding &b, uint32_t selected) {
        const uint32_t ptr = bound++, packed = bound++, slot = bound++;
        emit(5u << 16 | AccessChain, word_ptr, ptr, push, word_constants[b.index >> 1]);
        emit(4u << 16 | Load, uint_type, packed, ptr);
        if (b.index & 1u)
            emit(5u << 16 | ShiftRightLogical, uint_type, slot, packed, const_16);
        else
            emit(5u << 16 | BitwiseAnd, uint_type, slot, packed, const_mask);
        emit(5u << 16 | AccessChain, b.pointer, selected, b.array_variable, slot);
    };
    copy(code, 5);
    emit(2u << 16 | Capability, 28); // UniformBufferArrayDynamicIndexing
    emit(2u << 16 | Capability, 29); // SampledImageArrayDynamicIndexing
    for (size_t i = 5; i < words; i += code[i] >> 16) {
        const uint32_t *p = code + i;
        uint32_t n = *p >> 16, op = *p & 65535;
        if (i == types) {
            emit(3u << 16 | Decorate, block, 2); // Block
            for (uint32_t w = 0; w < word_count; ++w)
                emit(5u << 16 | MemberDecorate, block, w, 35, 4 * (w + first_word)); // Offset
        }
        if (i == functions) {
            if (!uint_type) {
                uint_type = bound++;
                emit(4u << 16 | TypeInt, uint_type, 32, 0);
            }
            emit(4u << 16 | Constant, uint_type, length, page_size);
            emit(4u << 16 | Constant, uint_type, const_mask, 0xffffu);
            emit(4u << 16 | Constant, uint_type, const_16, 16u);
            for (uint32_t w = 0; w < word_count; ++w)
                emit(4u << 16 | Constant, uint_type, word_constants[w], w);
            emit((2 + word_count) << 16 | TypeStruct, block);
            for (uint32_t w = 0; w < word_count; ++w)
                emit(uint_type);
            emit(4u << 16 | TypePointer, push_ptr, 9, block);
            emit(4u << 16 | TypePointer, word_ptr, 9, uint_type);
            emit(4u << 16 | Variable, push_ptr, push, 9);
            for (uint32_t j = 0; j < count; ++j) {
                auto &b = bindings[j];
                uint32_t array = bound++, ptr = bound++;
                emit(4u << 16 | TypeArray, array, b.pointee, length);
                emit(4u << 16 | TypePointer, ptr, b.storage, array);
                emit(4u << 16 | Variable, ptr, b.array_variable, b.storage);
            }
        }
        if (i == prologue) {
            for (uint32_t w = 0; w < word_count; ++w) {
                const uint32_t ptr = bound++, packed = bound++, slot0 = bound++;
                const auto &b0 = bindings[2u * w];
                emit(5u << 16 | AccessChain, word_ptr, ptr, push, word_constants[w]);
                emit(4u << 16 | Load, uint_type, packed, ptr);
                emit(5u << 16 | BitwiseAnd, uint_type, slot0, packed, const_mask);
                emit(5u << 16 | AccessChain, b0.pointer, b0.variable, b0.array_variable, slot0);
                if (2u * w + 1u < count) {
                    const uint32_t slot1 = bound++;
                    const auto &b1 = bindings[2u * w + 1u];
                    emit(5u << 16 | ShiftRightLogical, uint_type, slot1, packed, const_16);
                    emit(5u << 16 | AccessChain, b1.pointer, b1.variable, b1.array_variable, slot1);
                }
            }
        }
        if (op == Function)
            fn = p[2];
        if (op == FunctionEnd)
            fn = 0;
        if (fn && fn != entry && (op == AccessChain || op == 66 || op == Load) && n >= 4) {
            if (auto *b = find(p[3])) {
                uint32_t element = bound++;
                select(*b, element);
                copy(p, 3);
                emit(element);
                copy(p + 4, n - 4);
                continue;
            }
        }
        if (op == Variable && n == 4 && find(p[2]))
            continue;
        if (op == EntryPoint && code[1] >= 0x00010400) {
            emit((n + 1) << 16 | EntryPoint);
            // Skip the NUL-terminated name before remapping the interface list.
            uint32_t k = 3;
            while (k < n && (p[k] & 255) && (p[k] & 0xff00) && (p[k] & 0xff0000) && (p[k] >> 24))
                ++k;
            if (k == n) {
                free(out);
                return nullptr;
            }
            copy(p + 1, k);
            for (++k; k < n; ++k) {
                const auto *b = find(p[k]);
                emit(b ? b->array_variable : p[k]);
            }
            emit(push);
        } else if (op == Decorate && n == 4 && find(p[1])) {
            const auto &b = *find(p[1]);
            emit(*p, b.array_variable, p[2], p[2] == 33 ? b.table : set);
        } else {
            copy(p, n);
        }
    }
    out[3] = bound;
    *result_size = size_t(dst - out) * 4;
    return out;
}
