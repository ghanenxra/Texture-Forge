#include "core/tf_hash.h"
#include "core/tf_mem.h"
#include "core/tf_str.h"

#include <stddef.h>
#include <stdint.h>

/*
 * libFuzzer entry point exercised under clang-cl (-fsanitize=fuzzer,undefined) in CI.
 * Exercises non-NUL string operations, arena/freelist bounds, and deterministic hashing.
 */
int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (!data || size == 0u) {
        return 0;
    }

    const tf_allocator* heap = tf_mem_default_allocator();
    tf_str s = {0};
    if (tf_str_init(&s, heap, 16u) == TF_OK) {
        const tf_str_view sv = {(const char*)data, size};
        (void)tf_str_assign(&s, sv);
        (void)tf_str_append(&s, tf_sv_slice(sv, 0u, size / 2u));
        tf_str_destroy(&s);
    }

    (void)tf_crc32_ieee(data, size);
    (void)tf_hash_fnv1a64(data, size);

    tf_arena arena = {0};
    if (tf_arena_init(&arena, heap, 4096u) == TF_OK) {
        const size_t req = ((size_t)data[0] % 512u) + 1u;
        const size_t align = (size_t)1u << ((size_t)data[0] & 5u);
        (void)tf_arena_alloc(&arena, req, align);
        tf_arena_destroy(&arena);
    }

    return 0;
}
