#ifndef TF_CORE_STR_H
#define TF_CORE_STR_H

#include "core/tf_assert.h"
#include "core/tf_mem.h"
#include "core/tf_result.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct tf_str_view {
    const char* ptr;
    size_t len;
} tf_str_view;

typedef struct tf_str {
    char* ptr;
    size_t len;
    size_t cap;
    const tf_allocator* alloc;
} tf_str;

typedef struct tf_span {
    const void* ptr;
    size_t len;
    size_t stride;
} tf_span;

static inline tf_str_view tf_sv_from_cstr(const char* cstr) {
    tf_str_view v = {cstr, cstr ? strlen(cstr) : 0u};
    return v;
}

static inline tf_str_view tf_sv_slice(tf_str_view sv, size_t start, size_t end) {
    if (start > sv.len) {
        start = sv.len;
    }
    if (end > sv.len || end < start) {
        end = sv.len;
    }
    tf_str_view out = {sv.ptr ? (sv.ptr + start) : NULL, end - start};
    return out;
}

static inline bool tf_sv_eq(tf_str_view a, tf_str_view b) {
    if (a.len != b.len) {
        return false;
    }
    if (a.len == 0u) {
        return true;
    }
    return memcmp(a.ptr, b.ptr, a.len) == 0;
}

static inline tf_span tf_span_make(const void* ptr, size_t len, size_t stride) {
    tf_span s = {ptr, len, stride};
    return s;
}

TF_NODISCARD tf_result tf_str_init(tf_str* s, const tf_allocator* alloc, size_t initial_cap);
TF_NODISCARD tf_result tf_str_assign(tf_str* s, tf_str_view sv);
TF_NODISCARD tf_result tf_str_append(tf_str* s, tf_str_view sv);
TF_NODISCARD tf_result tf_str_format(tf_str* s, const char* fmt, ...);
void tf_str_destroy(tf_str* s);

static inline tf_str_view tf_str_as_view(const tf_str* s) {
    tf_str_view v = {s ? s->ptr : NULL, s ? s->len : 0u};
    return v;
}

/* Stamped typed dynamic array container with Debug bounds checking and checked growth. */
#define TF_ARRAY_DECLARE(prefix, elem_t)                                                           \
    typedef struct prefix {                                                                        \
        elem_t* data;                                                                              \
        size_t len;                                                                                \
        size_t cap;                                                                                \
        const tf_allocator* alloc;                                                                 \
    } prefix;                                                                                      \
                                                                                                   \
    static inline void prefix##_init(prefix* arr, const tf_allocator* alloc) {                     \
        arr->data = NULL;                                                                          \
        arr->len = 0u;                                                                             \
        arr->cap = 0u;                                                                             \
        arr->alloc = alloc ? alloc : tf_mem_default_allocator();                                   \
    }                                                                                              \
                                                                                                   \
    static inline void prefix##_destroy(prefix* arr) {                                             \
        if (arr && arr->data && arr->alloc) {                                                      \
            TF_FREE(arr->alloc, arr->data);                                                        \
        }                                                                                          \
        if (arr) {                                                                                 \
            arr->data = NULL;                                                                      \
            arr->len = 0u;                                                                         \
            arr->cap = 0u;                                                                         \
        }                                                                                          \
    }                                                                                              \
                                                                                                   \
    TF_NODISCARD static inline tf_result prefix##_reserve(prefix* arr, size_t new_cap) {           \
        if (!arr) {                                                                                \
            return TF_ERR_INVALID_ARG;                                                             \
        }                                                                                          \
        if (!arr->alloc) {                                                                         \
            arr->alloc = tf_mem_default_allocator();                                               \
        }                                                                                          \
        if (new_cap <= arr->cap) {                                                                 \
            return TF_OK;                                                                          \
        }                                                                                          \
        size_t bytes = 0u;                                                                         \
        if (tf_mul_overflow_sz(new_cap, sizeof(elem_t), &bytes) != TF_OK) {                        \
            return TF_ERR_OVERFLOW;                                                                \
        }                                                                                          \
        elem_t* grown = (elem_t*)TF_REALLOC(arr->alloc, arr->data, bytes);                         \
        if (!grown) {                                                                              \
            return TF_ERR_OUT_OF_MEMORY;                                                           \
        }                                                                                          \
        arr->data = grown;                                                                         \
        arr->cap = new_cap;                                                                        \
        return TF_OK;                                                                              \
    }                                                                                              \
                                                                                                   \
    TF_NODISCARD static inline tf_result prefix##_push(prefix* arr, elem_t item) {                 \
        if (!arr) {                                                                                \
            return TF_ERR_INVALID_ARG;                                                             \
        }                                                                                          \
        if (arr->len >= arr->cap) {                                                                \
            const size_t next_cap = arr->cap == 0u ? 8u : (arr->cap * 2u);                         \
            if (next_cap <= arr->cap) {                                                            \
                return TF_ERR_OVERFLOW;                                                            \
            }                                                                                      \
            const tf_result r = prefix##_reserve(arr, next_cap);                                   \
            if (r != TF_OK) {                                                                      \
                return r;                                                                          \
            }                                                                                      \
        }                                                                                          \
        arr->data[arr->len++] = item;                                                              \
        return TF_OK;                                                                              \
    }                                                                                              \
                                                                                                   \
    static inline elem_t* prefix##_at(prefix* arr, size_t index) {                                 \
        TF_ASSERT(arr != NULL && index < arr->len);                                                \
        return &arr->data[index];                                                                  \
    }

/* Stamped uint64-keyed open-addressing hash map macro container. */
#define TF_MAP_DECLARE(prefix, val_t)                                                              \
    typedef struct prefix##_slot {                                                                 \
        uint64_t key;                                                                              \
        val_t val;                                                                                 \
        uint8_t state; /* 0 = empty, 1 = full, 2 = tombstone */                                    \
    } prefix##_slot;                                                                               \
                                                                                                   \
    typedef struct prefix {                                                                        \
        prefix##_slot* slots;                                                                      \
        size_t cap;                                                                                \
        size_t count;                                                                              \
        const tf_allocator* alloc;                                                                 \
    } prefix;                                                                                      \
                                                                                                   \
    static inline uint64_t prefix##_mix64(uint64_t k) {                                            \
        k ^= k >> 33u;                                                                             \
        k *= 0xff51afd7ed558ccdULL;                                                                \
        k ^= k >> 33u;                                                                             \
        k *= 0xc4ceb9fe1a85ec53ULL;                                                                \
        k ^= k >> 33u;                                                                             \
        return k;                                                                                  \
    }                                                                                              \
                                                                                                   \
    static inline void prefix##_init(prefix* m, const tf_allocator* alloc) {                       \
        m->slots = NULL;                                                                           \
        m->cap = 0u;                                                                               \
        m->count = 0u;                                                                             \
        m->alloc = alloc ? alloc : tf_mem_default_allocator();                                     \
    }                                                                                              \
                                                                                                   \
    static inline void prefix##_destroy(prefix* m) {                                               \
        if (m && m->slots && m->alloc) {                                                           \
            TF_FREE(m->alloc, m->slots);                                                           \
        }                                                                                          \
        if (m) {                                                                                   \
            m->slots = NULL;                                                                       \
            m->cap = 0u;                                                                           \
            m->count = 0u;                                                                         \
        }                                                                                          \
    }                                                                                              \
                                                                                                   \
    TF_NODISCARD static inline tf_result prefix##_rehash(prefix* m, size_t new_cap) {              \
        size_t bytes = 0u;                                                                         \
        if (tf_mul_overflow_sz(new_cap, sizeof(prefix##_slot), &bytes) != TF_OK) {                 \
            return TF_ERR_OVERFLOW;                                                                \
        }                                                                                          \
        if (!m->alloc) {                                                                           \
            m->alloc = tf_mem_default_allocator();                                                 \
        }                                                                                          \
        prefix##_slot* next = (prefix##_slot*)TF_ALLOC(m->alloc, bytes);                           \
        if (!next) {                                                                               \
            return TF_ERR_OUT_OF_MEMORY;                                                           \
        }                                                                                          \
        const size_t mask = new_cap - 1u;                                                          \
        for (size_t i = 0u; i < m->cap; ++i) {                                                     \
            if (m->slots[i].state == 1u) {                                                         \
                size_t idx = (size_t)(prefix##_mix64(m->slots[i].key) & mask);                     \
                while (next[idx].state == 1u) {                                                    \
                    idx = (idx + 1u) & mask;                                                       \
                }                                                                                  \
                next[idx] = m->slots[i];                                                           \
            }                                                                                      \
        }                                                                                          \
        if (m->slots) {                                                                            \
            TF_FREE(m->alloc, m->slots);                                                           \
        }                                                                                          \
        m->slots = next;                                                                           \
        m->cap = new_cap;                                                                          \
        return TF_OK;                                                                              \
    }                                                                                              \
                                                                                                   \
    TF_NODISCARD static inline tf_result prefix##_put(prefix* m, uint64_t key, val_t val) {        \
        if (!m) {                                                                                  \
            return TF_ERR_INVALID_ARG;                                                             \
        }                                                                                          \
        if (m->cap == 0u || (m->count + 1u) >= (m->cap - m->cap / 4u)) {                           \
            if (m->cap > SIZE_MAX / 2u) {                                                          \
                return TF_ERR_OVERFLOW;                                                            \
            }                                                                                      \
            const size_t next_cap = m->cap == 0u ? 16u : (m->cap * 2u);                            \
            const tf_result r = prefix##_rehash(m, next_cap);                                      \
            if (r != TF_OK) {                                                                      \
                return r;                                                                          \
            }                                                                                      \
        }                                                                                          \
        const size_t mask = m->cap - 1u;                                                           \
        size_t idx = (size_t)(prefix##_mix64(key) & mask);                                         \
        size_t tomb = SIZE_MAX;                                                                    \
        for (size_t step = 0u; step < m->cap; ++step) {                                            \
            prefix##_slot* s = &m->slots[idx];                                                     \
            if (s->state == 0u) {                                                                  \
                size_t dst = tomb != SIZE_MAX ? tomb : idx;                                        \
                m->slots[dst].key = key;                                                           \
                m->slots[dst].val = val;                                                           \
                m->slots[dst].state = 1u;                                                          \
                ++m->count;                                                                        \
                return TF_OK;                                                                      \
            }                                                                                      \
            if (s->state == 1u && s->key == key) {                                                 \
                s->val = val;                                                                      \
                return TF_OK;                                                                      \
            }                                                                                      \
            if (s->state == 2u && tomb == SIZE_MAX) {                                              \
                tomb = idx;                                                                        \
            }                                                                                      \
            idx = (idx + 1u) & mask;                                                               \
        }                                                                                          \
        return TF_ERR_OUT_OF_MEMORY;                                                               \
    }                                                                                              \
                                                                                                   \
    static inline val_t* prefix##_get(prefix* m, uint64_t key) {                                   \
        if (!m || m->cap == 0u) {                                                                  \
            return NULL;                                                                           \
        }                                                                                          \
        const size_t mask = m->cap - 1u;                                                           \
        size_t idx = (size_t)(prefix##_mix64(key) & mask);                                         \
        for (size_t step = 0u; step < m->cap; ++step) {                                            \
            prefix##_slot* s = &m->slots[idx];                                                     \
            if (s->state == 0u) {                                                                  \
                return NULL;                                                                       \
            }                                                                                      \
            if (s->state == 1u && s->key == key) {                                                 \
                return &s->val;                                                                    \
            }                                                                                      \
            idx = (idx + 1u) & mask;                                                               \
        }                                                                                          \
        return NULL;                                                                               \
    }

#endif /* TF_CORE_STR_H */
