#ifndef TF_CORE_MEM_H
#define TF_CORE_MEM_H

#include "core/tf_result.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Checked overflow arithmetic (required before all allocation size computations). */
TF_NODISCARD static inline tf_result tf_add_overflow_sz(size_t a, size_t b, size_t* out) {
    if (!out) {
        return TF_ERR_INVALID_ARG;
    }
    if (a > SIZE_MAX - b) {
        *out = 0u;
        return TF_ERR_OVERFLOW;
    }
    *out = a + b;
    return TF_OK;
}

TF_NODISCARD static inline tf_result tf_mul_overflow_sz(size_t a, size_t b, size_t* out) {
    if (!out) {
        return TF_ERR_INVALID_ARG;
    }
    if (a != 0u && b > SIZE_MAX / a) {
        *out = 0u;
        return TF_ERR_OVERFLOW;
    }
    *out = a * b;
    return TF_OK;
}

TF_NODISCARD static inline tf_result tf_align_up_sz(size_t val, size_t align, size_t* out) {
    if (!out || align == 0u || (align & (align - 1u)) != 0u) {
        return TF_ERR_INVALID_ARG;
    }
    const size_t mask = align - 1u;
    size_t sum = 0u;
    const tf_result r = tf_add_overflow_sz(val, mask, &sum);
    if (r != TF_OK) {
        *out = 0u;
        return r;
    }
    *out = sum & ~mask;
    return TF_OK;
}

typedef struct tf_allocator {
    void* (*alloc)(void* user_data, size_t size, size_t align, const char* file, int line);
    void* (*realloc)(void* user_data, void* ptr, size_t new_size, size_t align, const char* file,
                     int line);
    void (*free)(void* user_data, void* ptr);
    void* user_data;
} tf_allocator;

/* Default system allocator tracked in Debug builds (call-site + leak report). */
const tf_allocator* tf_mem_default_allocator(void);
size_t tf_mem_live_allocation_count(void);
size_t tf_mem_live_bytes(void);
size_t tf_mem_report_leaks(void);

#define TF_ALLOC(alloc_ptr, size)                                                                  \
    ((alloc_ptr)->alloc((alloc_ptr)->user_data, (size), 16u, __FILE__, __LINE__))
#define TF_ALLOC_ALIGNED(alloc_ptr, size, align)                                                   \
    ((alloc_ptr)->alloc((alloc_ptr)->user_data, (size), (align), __FILE__, __LINE__))
#define TF_REALLOC(alloc_ptr, ptr, new_size)                                                       \
    ((alloc_ptr)->realloc((alloc_ptr)->user_data, (ptr), (new_size), 16u, __FILE__, __LINE__))
#define TF_FREE(alloc_ptr, ptr)                                                                    \
    do {                                                                                           \
        if ((ptr) != NULL) {                                                                       \
            (alloc_ptr)->free((alloc_ptr)->user_data, (ptr));                                      \
            (ptr) = NULL;                                                                          \
        }                                                                                          \
    } while (0)

/* Linear & scratch/frame arena allocator. */
typedef struct tf_arena {
    uint8_t* base;
    size_t capacity;
    size_t offset;
    const tf_allocator* backing;
    tf_allocator iface;
} tf_arena;

typedef size_t tf_arena_mark;

TF_NODISCARD tf_result tf_arena_init(tf_arena* arena, const tf_allocator* backing, size_t capacity);
void* tf_arena_alloc(tf_arena* arena, size_t size, size_t align);
tf_arena_mark tf_arena_save(const tf_arena* arena);
void tf_arena_restore(tf_arena* arena, tf_arena_mark mark);
void tf_arena_reset(tf_arena* arena);
void tf_arena_destroy(tf_arena* arena);
const tf_allocator* tf_arena_as_allocator(tf_arena* arena);

/* Fixed-size slab pool allocator. */
typedef struct tf_pool {
    uint8_t* base;
    void* free_head;
    size_t slot_size;
    size_t slot_count;
    size_t used_count;
    const tf_allocator* backing;
} tf_pool;

TF_NODISCARD tf_result tf_pool_init(tf_pool* pool, const tf_allocator* backing, size_t slot_size,
                                    size_t slot_count);
void* tf_pool_alloc(tf_pool* pool);
void tf_pool_free(tf_pool* pool, void* ptr);
void tf_pool_destroy(tf_pool* pool);

/* General coalescing free-list allocator over a fixed buffer. */
typedef struct tf_freelist_block tf_freelist_block;

typedef struct tf_freelist {
    uint8_t* base;
    size_t capacity;
    tf_freelist_block* free_head;
    size_t used_bytes;
    const tf_allocator* backing;
    tf_allocator iface;
} tf_freelist;

TF_NODISCARD tf_result tf_freelist_init(tf_freelist* fl, const tf_allocator* backing,
                                        size_t capacity);
void* tf_freelist_alloc(tf_freelist* fl, size_t size, size_t align);
void tf_freelist_free(tf_freelist* fl, void* ptr);
void tf_freelist_destroy(tf_freelist* fl);
const tf_allocator* tf_freelist_as_allocator(tf_freelist* fl);

#endif /* TF_CORE_MEM_H */
