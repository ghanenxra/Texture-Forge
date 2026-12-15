#include "core/tf_str.h"

#include <stdarg.h>
#include <stdio.h>

static tf_result str_ensure_cap(tf_str* s, size_t min_cap) {
    if (!s->alloc) {
        s->alloc = tf_mem_default_allocator();
    }
    if (min_cap <= s->cap) {
        return TF_OK;
    }
    size_t target = s->cap == 0u ? 32u : s->cap;
    while (target < min_cap) {
        if (target > SIZE_MAX / 2u) {
            return TF_ERR_OVERFLOW;
        }
        target *= 2u;
    }
    char* buf = (char*)TF_REALLOC(s->alloc, s->ptr, target);
    if (!buf) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "tf_str failed realloc to %zu bytes", target);
    }
    s->ptr = buf;
    s->cap = target;
    return TF_OK;
}

TF_NODISCARD tf_result tf_str_init(tf_str* s, const tf_allocator* alloc, size_t initial_cap) {
    if (!s) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_str_init requires non-null tf_str");
    }
    s->ptr = NULL;
    s->len = 0u;
    s->cap = 0u;
    s->alloc = alloc ? alloc : tf_mem_default_allocator();
    if (initial_cap > 0u) {
        const tf_result r = str_ensure_cap(s, initial_cap);
        if (r != TF_OK) {
            return r;
        }
        if (s->ptr) {
            s->ptr[0] = '\0';
        }
    }
    return TF_OK;
}

TF_NODISCARD tf_result tf_str_assign(tf_str* s, tf_str_view sv) {
    if (!s) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_str_assign requires non-null tf_str");
    }
    size_t needed = 0u;
    if (tf_add_overflow_sz(sv.len, 1u, &needed) != TF_OK) {
        TF_FAIL(TF_ERR_OVERFLOW, "tf_str_assign length overflow");
    }
    const tf_result r = str_ensure_cap(s, needed);
    if (r != TF_OK || !s->ptr) {
        return r != TF_OK ? r : TF_ERR_OUT_OF_MEMORY;
    }
    if (sv.len > 0u && sv.ptr) {
        memcpy(s->ptr, sv.ptr, sv.len);
    }
    s->len = sv.len;
    s->ptr[s->len] = '\0';
    return TF_OK;
}

TF_NODISCARD tf_result tf_str_append(tf_str* s, tf_str_view sv) {
    if (!s) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_str_append requires non-null tf_str");
    }
    if (sv.len == 0u || !sv.ptr) {
        return TF_OK;
    }
    size_t new_len = 0u;
    size_t needed = 0u;
    if (tf_add_overflow_sz(s->len, sv.len, &new_len) != TF_OK ||
        tf_add_overflow_sz(new_len, 1u, &needed) != TF_OK) {
        TF_FAIL(TF_ERR_OVERFLOW, "tf_str_append length overflow");
    }
    const tf_result r = str_ensure_cap(s, needed);
    if (r != TF_OK || !s->ptr) {
        return r != TF_OK ? r : TF_ERR_OUT_OF_MEMORY;
    }
    memcpy(s->ptr + s->len, sv.ptr, sv.len);
    s->len = new_len;
    s->ptr[s->len] = '\0';
    return TF_OK;
}

TF_NODISCARD tf_result tf_str_format(tf_str* s, const char* fmt, ...) {
    if (!s || !fmt) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_str_format invalid arguments");
    }
    va_list args;
    va_start(args, fmt);
    va_list args_copy;
    va_copy(args_copy, args);
    const int n = vsnprintf(NULL, 0u, fmt, args);
    va_end(args);

    if (n < 0) {
        va_end(args_copy);
        TF_FAIL(TF_ERR_INTERNAL, "tf_str_format formatting failed");
    }
    size_t needed = 0u;
    if (tf_add_overflow_sz((size_t)n, 1u, &needed) != TF_OK) {
        va_end(args_copy);
        TF_FAIL(TF_ERR_OVERFLOW, "tf_str_format overflow");
    }
    const tf_result r = str_ensure_cap(s, needed);
    if (r != TF_OK || !s->ptr) {
        va_end(args_copy);
        return r != TF_OK ? r : TF_ERR_OUT_OF_MEMORY;
    }
    (void)vsnprintf(s->ptr, needed, fmt, args_copy);
    va_end(args_copy);
    s->len = (size_t)n;
    return TF_OK;
}

void tf_str_destroy(tf_str* s) {
    if (!s) {
        return;
    }
    if (s->ptr && s->alloc) {
        TF_FREE(s->alloc, s->ptr);
    }
    s->ptr = NULL;
    s->len = 0u;
    s->cap = 0u;
}
