#include "core/tf_mem.h"

#include "core/tf_assert.h"
#include "core/tf_log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <stdlib.h>
#include <string.h>

/*
 * Only translation unit in TextureForge allowed to invoke CRT heap primitives
 * (_aligned_malloc / _aligned_free). Every other module uses tf_allocator.
 */

#ifndef NDEBUG
typedef struct tf_alloc_record {
    void* ptr;
    size_t size;
    size_t align;
    const char* file;
    int line;
    uint64_t seq;
    struct tf_alloc_record* next;
} tf_alloc_record;

static SRWLOCK g_alloc_lock = SRWLOCK_INIT;
static tf_alloc_record* g_alloc_head = NULL;
static uint64_t g_alloc_seq = 0u;
static size_t g_live_count = 0u;
static size_t g_live_bytes = 0u;

static void track_insert(void* ptr, size_t size, size_t align, const char* file, int line) {
    tf_alloc_record* rec = (tf_alloc_record*)malloc(sizeof(tf_alloc_record));
    if (!rec) {
        return;
    }
    rec->ptr = ptr;
    rec->size = size;
    rec->align = align;
    rec->file = file;
    rec->line = line;

    AcquireSRWLockExclusive(&g_alloc_lock);
    rec->seq = ++g_alloc_seq;
    rec->next = g_alloc_head;
    g_alloc_head = rec;
    ++g_live_count;
    g_live_bytes += size;
    ReleaseSRWLockExclusive(&g_alloc_lock);
}

static size_t track_remove(void* ptr) {
    if (!ptr) {
        return 0u;
    }
    size_t old_size = 0u;
    AcquireSRWLockExclusive(&g_alloc_lock);
    tf_alloc_record** cur = &g_alloc_head;
    while (*cur) {
        if ((*cur)->ptr == ptr) {
            tf_alloc_record* dead = *cur;
            *cur = dead->next;
            old_size = dead->size;
            --g_live_count;
            g_live_bytes -= old_size;
            free(dead);
            break;
        }
        cur = &(*cur)->next;
    }
    ReleaseSRWLockExclusive(&g_alloc_lock);
    return old_size;
}
#else
static SRWLOCK g_alloc_lock = SRWLOCK_INIT;
static size_t g_live_count = 0u;
static size_t g_live_bytes = 0u;
#endif

#define TF_HEAP_MAGIC 0x54464D454D484452ULL

typedef struct tf_heap_hdr {
    void* raw_base;
    size_t size;
    size_t align;
    uint64_t magic;
} tf_heap_hdr;

static size_t normalize_align(size_t align) {
    if (align < sizeof(void*)) {
        return sizeof(void*);
    }
    if ((align & (align - 1u)) != 0u) {
        return 16u;
    }
    return align;
}

static tf_heap_hdr* heap_hdr_from_user_ptr(void* ptr) { return ((tf_heap_hdr*)ptr) - 1; }

static void* heap_alloc_fn(void* user_data, size_t size, size_t align, const char* file, int line) {
    (void)user_data;
    if (size == 0u) {
        size = 1u;
    }
    const size_t a = normalize_align(align);
    size_t hdr_offset = 0u;
    size_t total_bytes = 0u;
    if (tf_align_up_sz(sizeof(tf_heap_hdr), a, &hdr_offset) != TF_OK ||
        tf_add_overflow_sz(hdr_offset, size, &total_bytes) != TF_OK) {
        return NULL;
    }

    void* raw = _aligned_malloc(total_bytes, a);
    if (!raw) {
        return NULL;
    }
    uint8_t* user_ptr = (uint8_t*)raw + hdr_offset;
    tf_heap_hdr* hdr = heap_hdr_from_user_ptr(user_ptr);
    hdr->raw_base = raw;
    hdr->size = size;
    hdr->align = a;
    hdr->magic = TF_HEAP_MAGIC;
    memset(user_ptr, 0, size);

#ifndef NDEBUG
    track_insert(user_ptr, size, a, file, line);
#else
    (void)file;
    (void)line;
    AcquireSRWLockExclusive(&g_alloc_lock);
    ++g_live_count;
    g_live_bytes += size;
    ReleaseSRWLockExclusive(&g_alloc_lock);
#endif
    return user_ptr;
}

static void heap_free_fn(void* user_data, void* ptr) {
    (void)user_data;
    if (!ptr) {
        return;
    }
    tf_heap_hdr* hdr = heap_hdr_from_user_ptr(ptr);
    TF_ASSERT_MSG(hdr->magic == TF_HEAP_MAGIC, "Corrupt header or double-free detected in tf_mem");
    if (hdr->magic != TF_HEAP_MAGIC) {
        return;
    }
    void* raw = hdr->raw_base;
    const size_t old_size = hdr->size;
    hdr->magic = 0u;

#ifndef NDEBUG
    (void)old_size;
    (void)track_remove(ptr);
#else
    AcquireSRWLockExclusive(&g_alloc_lock);
    if (g_live_count > 0u) {
        --g_live_count;
    }
    if (g_live_bytes >= old_size) {
        g_live_bytes -= old_size;
    }
    ReleaseSRWLockExclusive(&g_alloc_lock);
#endif
    _aligned_free(raw);
}

static void* heap_realloc_fn(void* user_data, void* ptr, size_t new_size, size_t align,
                             const char* file, int line) {
    if (!ptr) {
        return heap_alloc_fn(user_data, new_size, align, file, line);
    }
    if (new_size == 0u) {
        heap_free_fn(user_data, ptr);
        return NULL;
    }
    const tf_heap_hdr* hdr = heap_hdr_from_user_ptr(ptr);
    TF_ASSERT_MSG(hdr->magic == TF_HEAP_MAGIC, "Corrupt header or UAF in tf_mem realloc");
    if (hdr->magic != TF_HEAP_MAGIC) {
        return NULL;
    }
    const size_t a = normalize_align(align);
    const size_t target_align = a > hdr->align ? a : hdr->align;
    void* next = heap_alloc_fn(user_data, new_size, target_align, file, line);
    if (!next) {
        return NULL;
    }
    const size_t copy_bytes = hdr->size < new_size ? hdr->size : new_size;
    memcpy(next, ptr, copy_bytes);
    heap_free_fn(user_data, ptr);
    return next;
}

static const tf_allocator g_default_allocator = {
    .alloc = heap_alloc_fn,
    .realloc = heap_realloc_fn,
    .free = heap_free_fn,
    .user_data = NULL,
};

const tf_allocator* tf_mem_default_allocator(void) { return &g_default_allocator; }

size_t tf_mem_live_allocation_count(void) {
    AcquireSRWLockShared(&g_alloc_lock);
    const size_t c = g_live_count;
    ReleaseSRWLockShared(&g_alloc_lock);
    return c;
}

size_t tf_mem_live_bytes(void) {
    AcquireSRWLockShared(&g_alloc_lock);
    const size_t b = g_live_bytes;
    ReleaseSRWLockShared(&g_alloc_lock);
    return b;
}

size_t tf_mem_report_leaks(void) {
#ifndef NDEBUG
    AcquireSRWLockShared(&g_alloc_lock);
    const size_t count = g_live_count;
    for (const tf_alloc_record* cur = g_alloc_head; cur != NULL; cur = cur->next) {
        tf_log_error("MEMORY LEAK #%llu: %zu bytes (align %zu) @ %p from %s:%d",
                     (unsigned long long)cur->seq, cur->size, cur->align, cur->ptr,
                     cur->file ? cur->file : "?", cur->line);
    }
    ReleaseSRWLockShared(&g_alloc_lock);
    return count;
#else
    return g_live_count;
#endif
}

/* ---------------- Linear & Scratch Arena ---------------- */

static void* arena_alloc_adapter(void* user_data, size_t size, size_t align, const char* file,
                                 int line) {
    (void)file;
    (void)line;
    return tf_arena_alloc((tf_arena*)user_data, size, align);
}

static void* arena_realloc_adapter(void* user_data, void* ptr, size_t new_size, size_t align,
                                   const char* file, int line) {
    (void)file;
    (void)line;
    tf_arena* arena = (tf_arena*)user_data;
    if (!arena || new_size == 0u) {
        return NULL;
    }
    size_t max_avail = 0u;
    if (ptr && (const uint8_t*)ptr >= arena->base &&
        (const uint8_t*)ptr < arena->base + arena->offset) {
        max_avail = (size_t)((arena->base + arena->offset) - (const uint8_t*)ptr);
    }
    void* fresh = tf_arena_alloc(arena, new_size, align);
    if (fresh && ptr && max_avail > 0u) {
        const size_t copy_bytes = max_avail < new_size ? max_avail : new_size;
        memcpy(fresh, ptr, copy_bytes);
    }
    return fresh;
}

static void arena_free_adapter(void* user_data, void* ptr) {
    (void)user_data;
    (void)ptr;
}

TF_NODISCARD tf_result tf_arena_init(tf_arena* arena, const tf_allocator* backing,
                                     size_t capacity) {
    if (!arena || capacity == 0u) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_arena_init invalid args");
    }
    memset(arena, 0, sizeof(*arena));
    arena->backing = backing ? backing : tf_mem_default_allocator();
    arena->base = (uint8_t*)TF_ALLOC_ALIGNED(arena->backing, capacity, 64u);
    if (!arena->base) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "tf_arena_init failed to allocate %zu bytes", capacity);
    }
    arena->capacity = capacity;
    arena->offset = 0u;
    arena->iface.alloc = arena_alloc_adapter;
    arena->iface.realloc = arena_realloc_adapter;
    arena->iface.free = arena_free_adapter;
    arena->iface.user_data = arena;
    return TF_OK;
}

void* tf_arena_alloc(tf_arena* arena, size_t size, size_t align) {
    if (!arena || !arena->base || size == 0u) {
        return NULL;
    }
    const size_t a = normalize_align(align);
    const size_t cur_addr = (size_t)((uintptr_t)arena->base + arena->offset);
    size_t aligned_addr = 0u;
    if (tf_align_up_sz(cur_addr, a, &aligned_addr) != TF_OK) {
        return NULL;
    }
    const size_t aligned_off = aligned_addr - (size_t)(uintptr_t)arena->base;
    size_t end_off = 0u;
    if (tf_add_overflow_sz(aligned_off, size, &end_off) != TF_OK || end_off > arena->capacity) {
        return NULL;
    }
    arena->offset = end_off;
    void* out = (void*)(uintptr_t)aligned_addr;
    memset(out, 0, size);
    return out;
}

tf_arena_mark tf_arena_save(const tf_arena* arena) { return arena ? arena->offset : 0u; }

void tf_arena_restore(tf_arena* arena, tf_arena_mark mark) {
    if (arena && mark <= arena->offset) {
        arena->offset = mark;
    }
}

void tf_arena_reset(tf_arena* arena) {
    if (arena) {
        arena->offset = 0u;
    }
}

void tf_arena_destroy(tf_arena* arena) {
    if (!arena) {
        return;
    }
    if (arena->base && arena->backing) {
        TF_FREE(arena->backing, arena->base);
    }
    memset(arena, 0, sizeof(*arena));
}

const tf_allocator* tf_arena_as_allocator(tf_arena* arena) { return arena ? &arena->iface : NULL; }

/* ---------------- Fixed-Size Pool Allocator ---------------- */

TF_NODISCARD tf_result tf_pool_init(tf_pool* pool, const tf_allocator* backing, size_t slot_size,
                                    size_t slot_count) {
    if (!pool || slot_size == 0u || slot_count == 0u) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_pool_init invalid args");
    }
    memset(pool, 0, sizeof(*pool));

    size_t aligned_slot = 0u;
    const size_t min_slot = slot_size < sizeof(void*) ? sizeof(void*) : slot_size;
    if (tf_align_up_sz(min_slot, sizeof(void*), &aligned_slot) != TF_OK) {
        TF_FAIL(TF_ERR_OVERFLOW, "tf_pool_init slot alignment overflow");
    }
    size_t total = 0u;
    if (tf_mul_overflow_sz(aligned_slot, slot_count, &total) != TF_OK) {
        TF_FAIL(TF_ERR_OVERFLOW, "tf_pool_init total size overflow");
    }

    pool->backing = backing ? backing : tf_mem_default_allocator();
    pool->base = (uint8_t*)TF_ALLOC_ALIGNED(pool->backing, total, 16u);
    if (!pool->base) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "tf_pool_init failed to allocate %zu bytes", total);
    }
    pool->slot_size = aligned_slot;
    pool->slot_count = slot_count;
    pool->used_count = 0u;

    void* head = NULL;
    for (size_t i = slot_count; i > 0u; --i) {
        void** node = (void**)(pool->base + (i - 1u) * aligned_slot);
        *node = head;
        head = node;
    }
    pool->free_head = head;
    return TF_OK;
}

void* tf_pool_alloc(tf_pool* pool) {
    if (!pool || !pool->free_head) {
        return NULL;
    }
    void* slot = pool->free_head;
    pool->free_head = *(void**)slot;
    ++pool->used_count;
    memset(slot, 0, pool->slot_size);
    return slot;
}

void tf_pool_free(tf_pool* pool, void* ptr) {
    if (!pool || !ptr) {
        return;
    }
    TF_ASSERT(ptr >= (void*)pool->base &&
              ptr < (void*)(pool->base + pool->slot_size * pool->slot_count));
    *(void**)ptr = pool->free_head;
    pool->free_head = ptr;
    if (pool->used_count > 0u) {
        --pool->used_count;
    }
}

void tf_pool_destroy(tf_pool* pool) {
    if (!pool) {
        return;
    }
    if (pool->base && pool->backing) {
        TF_FREE(pool->backing, pool->base);
    }
    memset(pool, 0, sizeof(*pool));
}

/* ---------------- Coalescing Free-List Allocator ---------------- */

struct tf_freelist_block {
    size_t size;
    struct tf_freelist_block* next;
};

typedef struct tf_freelist_alloc_hdr {
    size_t total_size;
    size_t padding;
} tf_freelist_alloc_hdr;

static void* fl_alloc_adapter(void* user_data, size_t size, size_t align, const char* file,
                              int line) {
    (void)file;
    (void)line;
    return tf_freelist_alloc((tf_freelist*)user_data, size, align);
}

static void* fl_realloc_adapter(void* user_data, void* ptr, size_t new_size, size_t align,
                                const char* file, int line) {
    (void)file;
    (void)line;
    tf_freelist* fl = (tf_freelist*)user_data;
    if (new_size == 0u) {
        tf_freelist_free(fl, ptr);
        return NULL;
    }
    void* next = tf_freelist_alloc(fl, new_size, align);
    if (next && ptr) {
        const tf_freelist_alloc_hdr* hdr =
            (const tf_freelist_alloc_hdr*)((const uint8_t*)ptr - sizeof(tf_freelist_alloc_hdr));
        const size_t old_payload = hdr->total_size - sizeof(tf_freelist_alloc_hdr) - hdr->padding;
        const size_t copy_bytes = old_payload < new_size ? old_payload : new_size;
        memcpy(next, ptr, copy_bytes);
        tf_freelist_free(fl, ptr);
    }
    return next;
}

static void fl_free_adapter(void* user_data, void* ptr) {
    tf_freelist_free((tf_freelist*)user_data, ptr);
}

TF_NODISCARD tf_result tf_freelist_init(tf_freelist* fl, const tf_allocator* backing,
                                        size_t capacity) {
    if (!fl || capacity < sizeof(tf_freelist_block) * 2u) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_freelist_init invalid args");
    }
    memset(fl, 0, sizeof(*fl));
    fl->backing = backing ? backing : tf_mem_default_allocator();
    fl->base = (uint8_t*)TF_ALLOC_ALIGNED(fl->backing, capacity, 64u);
    if (!fl->base) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "tf_freelist_init failed to allocate %zu bytes", capacity);
    }
    fl->capacity = capacity;
    fl->used_bytes = 0u;

    tf_freelist_block* initial = (tf_freelist_block*)fl->base;
    initial->size = capacity;
    initial->next = NULL;
    fl->free_head = initial;

    fl->iface.alloc = fl_alloc_adapter;
    fl->iface.realloc = fl_realloc_adapter;
    fl->iface.free = fl_free_adapter;
    fl->iface.user_data = fl;
    return TF_OK;
}

void* tf_freelist_alloc(tf_freelist* fl, size_t size, size_t align) {
    if (!fl || !fl->base || size == 0u) {
        return NULL;
    }
    const size_t a = normalize_align(align);

    tf_freelist_block* prev = NULL;
    tf_freelist_block* cur = fl->free_head;
    while (cur) {
        const uintptr_t blk_addr = (uintptr_t)cur;
        size_t payload_addr_sz = 0u;
        if (tf_add_overflow_sz((size_t)blk_addr, sizeof(tf_freelist_alloc_hdr), &payload_addr_sz) !=
            TF_OK) {
            return NULL;
        }
        size_t aligned_addr = 0u;
        if (tf_align_up_sz(payload_addr_sz, a, &aligned_addr) != TF_OK) {
            return NULL;
        }
        const size_t padding = aligned_addr - payload_addr_sz;
        size_t required = 0u;
        if (tf_add_overflow_sz(sizeof(tf_freelist_alloc_hdr) + padding, size, &required) != TF_OK) {
            return NULL;
        }
        if (required < sizeof(tf_freelist_block)) {
            required = sizeof(tf_freelist_block);
        }

        if (cur->size >= required) {
            const size_t remaining = cur->size - required;
            size_t actual_total = required;
            if (remaining >= sizeof(tf_freelist_block)) {
                tf_freelist_block* split = (tf_freelist_block*)((uint8_t*)cur + required);
                split->size = remaining;
                split->next = cur->next;
                if (prev) {
                    prev->next = split;
                } else {
                    fl->free_head = split;
                }
            } else {
                actual_total = cur->size;
                if (prev) {
                    prev->next = cur->next;
                } else {
                    fl->free_head = cur->next;
                }
            }

            uint8_t* user_ptr = (uint8_t*)aligned_addr;
            tf_freelist_alloc_hdr* hdr =
                (tf_freelist_alloc_hdr*)(user_ptr - sizeof(tf_freelist_alloc_hdr));
            hdr->total_size = actual_total;
            hdr->padding = padding;
            fl->used_bytes += actual_total;
            memset(user_ptr, 0, size);
            return user_ptr;
        }
        prev = cur;
        cur = cur->next;
    }
    return NULL;
}

void tf_freelist_free(tf_freelist* fl, void* ptr) {
    if (!fl || !ptr || !fl->base) {
        return;
    }
    if ((const uint8_t*)ptr < fl->base + sizeof(tf_freelist_alloc_hdr) ||
        (const uint8_t*)ptr >= fl->base + fl->capacity) {
        TF_ASSERT_MSG(false, "tf_freelist_free pointer out of slab bounds");
        return;
    }
    tf_freelist_alloc_hdr* hdr =
        (tf_freelist_alloc_hdr*)((uint8_t*)ptr - sizeof(tf_freelist_alloc_hdr));
    const size_t block_size = hdr->total_size;
    tf_freelist_block* freed =
        (tf_freelist_block*)((uint8_t*)ptr - sizeof(tf_freelist_alloc_hdr) - hdr->padding);
    TF_ASSERT((uint8_t*)freed >= fl->base &&
              (uint8_t*)freed + block_size <= fl->base + fl->capacity);

    freed->size = block_size;
    freed->next = NULL;
    if (fl->used_bytes >= block_size) {
        fl->used_bytes -= block_size;
    }

    /* Insert sorted by address and coalesce adjacent blocks. */
    tf_freelist_block* prev = NULL;
    tf_freelist_block* cur = fl->free_head;
    while (cur && cur < freed) {
        prev = cur;
        cur = cur->next;
    }

    freed->next = cur;
    if (prev) {
        prev->next = freed;
    } else {
        fl->free_head = freed;
    }

    if (freed->next && (uint8_t*)freed + freed->size == (uint8_t*)freed->next) {
        freed->size += freed->next->size;
        freed->next = freed->next->next;
    }
    if (prev && (uint8_t*)prev + prev->size == (uint8_t*)freed) {
        prev->size += freed->size;
        prev->next = freed->next;
    }
}

void tf_freelist_destroy(tf_freelist* fl) {
    if (!fl) {
        return;
    }
    if (fl->base && fl->backing) {
        TF_FREE(fl->backing, fl->base);
    }
    memset(fl, 0, sizeof(*fl));
}

const tf_allocator* tf_freelist_as_allocator(tf_freelist* fl) { return fl ? &fl->iface : NULL; }
