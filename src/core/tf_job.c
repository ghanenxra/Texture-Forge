#include "core/tf_job.h"

#include "core/tf_log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <stdalign.h>
#include <string.h>

typedef struct tf_mpmc_slot {
    atomic_size_t seq;
    tf_job_desc job;
    uint8_t cacheline_pad_[64u - sizeof(atomic_size_t) - sizeof(tf_job_desc)];
} tf_mpmc_slot;

_Static_assert(sizeof(tf_mpmc_slot) == 64u, "tf_mpmc_slot must fill one 64B cache line");

#define TF_MAX_JOB_WORKERS 64u

struct tf_job_sys {
    const tf_allocator* alloc;
    tf_mpmc_slot* ring;
    size_t mask;
    atomic_size_t head;
    uint8_t head_pad_[64u - sizeof(atomic_size_t)];
    atomic_size_t tail;
    uint8_t tail_pad_[64u - sizeof(atomic_size_t)];
    atomic_bool stopping;

    uint32_t worker_count;
    HANDLE threads[TF_MAX_JOB_WORKERS];

    SRWLOCK wake_lock;
    CONDITION_VARIABLE wake_cv;
};

typedef struct tf_worker_arg {
    tf_job_sys* sys;
    uint32_t worker_index;
} tf_worker_arg;

static tf_worker_arg* g_worker_args_unused = NULL;

static bool mpmc_enqueue(tf_job_sys* sys, const tf_job_desc* job) {
    size_t pos = atomic_load_explicit(&sys->tail, memory_order_relaxed);
    for (;;) {
        tf_mpmc_slot* slot = &sys->ring[pos & sys->mask];
        const size_t seq = atomic_load_explicit(&slot->seq, memory_order_acquire);
        const ptrdiff_t diff = (ptrdiff_t)seq - (ptrdiff_t)pos;
        if (diff == 0) {
            if (atomic_compare_exchange_weak_explicit(&sys->tail, &pos, pos + 1u,
                                                      memory_order_relaxed, memory_order_relaxed)) {
                slot->job = *job;
                atomic_store_explicit(&slot->seq, pos + 1u, memory_order_release);
                return true;
            }
        } else if (diff < 0) {
            return false; /* queue full */
        } else {
            pos = atomic_load_explicit(&sys->tail, memory_order_relaxed);
        }
    }
}

static bool mpmc_dequeue(tf_job_sys* sys, tf_job_desc* out_job) {
    size_t pos = atomic_load_explicit(&sys->head, memory_order_relaxed);
    for (;;) {
        tf_mpmc_slot* slot = &sys->ring[pos & sys->mask];
        const size_t seq = atomic_load_explicit(&slot->seq, memory_order_acquire);
        const ptrdiff_t diff = (ptrdiff_t)seq - (ptrdiff_t)(pos + 1u);
        if (diff == 0) {
            if (atomic_compare_exchange_weak_explicit(&sys->head, &pos, pos + 1u,
                                                      memory_order_relaxed, memory_order_relaxed)) {
                *out_job = slot->job;
                atomic_store_explicit(&slot->seq, pos + sys->mask + 1u, memory_order_release);
                return true;
            }
        } else if (diff < 0) {
            return false; /* queue empty */
        } else {
            pos = atomic_load_explicit(&sys->head, memory_order_relaxed);
        }
    }
}

static void run_one_job(const tf_job_desc* job, uint32_t worker_index) {
    if (job->fn) {
        job->fn(job->user_data, worker_index);
    }
    if (job->counter) {
        atomic_fetch_sub_explicit(&job->counter->pending, 1u, memory_order_release);
    }
}

typedef struct tf_thread_ctx {
    tf_job_sys* sys;
    uint32_t index;
} tf_thread_ctx;

static DWORD WINAPI worker_thread_proc(LPVOID param) {
    tf_thread_ctx* ctx = (tf_thread_ctx*)param;
    tf_job_sys* sys = ctx->sys;
    const uint32_t idx = ctx->index;
    TF_FREE(sys->alloc, ctx);

    for (;;) {
        tf_job_desc job = {0};
        if (mpmc_dequeue(sys, &job)) {
            run_one_job(&job, idx);
            continue;
        }
        if (atomic_load_explicit(&sys->stopping, memory_order_acquire)) {
            break;
        }
        AcquireSRWLockExclusive(&sys->wake_lock);
        if (!atomic_load_explicit(&sys->stopping, memory_order_acquire)) {
            SleepConditionVariableSRW(&sys->wake_cv, &sys->wake_lock, 5u, 0u);
        }
        ReleaseSRWLockExclusive(&sys->wake_lock);
    }
    return 0u;
}

static uint32_t round_up_pow2_u32(uint32_t v) {
    if (v < 64u) {
        return 64u;
    }
    --v;
    v |= v >> 1u;
    v |= v >> 2u;
    v |= v >> 4u;
    v |= v >> 8u;
    v |= v >> 16u;
    return v + 1u;
}

TF_NODISCARD tf_result tf_job_sys_create(const tf_allocator* alloc, uint32_t worker_count,
                                         uint32_t queue_capacity_pow2, tf_job_sys** out_sys) {
    (void)g_worker_args_unused;
    if (!out_sys) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_job_sys_create requires out_sys");
    }
    *out_sys = NULL;

    const tf_allocator* a = alloc ? alloc : tf_mem_default_allocator();
    if (worker_count == 0u) {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        worker_count = si.dwNumberOfProcessors > 1u ? (si.dwNumberOfProcessors - 1u) : 1u;
    }
    if (worker_count > TF_MAX_JOB_WORKERS) {
        worker_count = TF_MAX_JOB_WORKERS;
    }
    const uint32_t cap = round_up_pow2_u32(queue_capacity_pow2);

    tf_result res = TF_OK;
    tf_job_sys* sys = (tf_job_sys*)TF_ALLOC_ALIGNED(a, sizeof(tf_job_sys), 64u);
    if (!sys) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Failed to allocate tf_job_sys");
    }
    memset(sys, 0, sizeof(*sys));
    sys->alloc = a;
    sys->mask = (size_t)cap - 1u;
    sys->worker_count = worker_count;
    InitializeSRWLock(&sys->wake_lock);
    InitializeConditionVariable(&sys->wake_cv);
    atomic_init(&sys->head, 0u);
    atomic_init(&sys->tail, 0u);
    atomic_init(&sys->stopping, false);

    size_t ring_bytes = 0u;
    if (tf_mul_overflow_sz((size_t)cap, sizeof(tf_mpmc_slot), &ring_bytes) != TF_OK) {
        TF_SET_ERROR(res, TF_ERR_OVERFLOW, "Job ring overflow");
        goto cleanup;
    }

    sys->ring = (tf_mpmc_slot*)TF_ALLOC_ALIGNED(a, ring_bytes, 64u);
    if (!sys->ring) {
        TF_SET_ERROR(res, TF_ERR_OUT_OF_MEMORY, "Failed allocating job queue");
        goto cleanup;
    }
    for (uint32_t i = 0u; i < cap; ++i) {
        atomic_init(&sys->ring[i].seq, (size_t)i);
    }

    uint32_t started = 0u;
    for (uint32_t i = 0u; i < worker_count; ++i) {
        tf_thread_ctx* tctx = (tf_thread_ctx*)TF_ALLOC(a, sizeof(tf_thread_ctx));
        if (!tctx) {
            TF_SET_ERROR(res, TF_ERR_OUT_OF_MEMORY, "Failed allocating thread context");
            sys->worker_count = started;
            goto cleanup;
        }
        tctx->sys = sys;
        tctx->index = i;
        sys->threads[i] = CreateThread(NULL, 0u, worker_thread_proc, tctx, 0u, NULL);
        if (!sys->threads[i]) {
            TF_FREE(a, tctx);
            TF_SET_ERROR(res, TF_ERR_PLATFORM, "CreateThread failed (%lu)",
                         (unsigned long)GetLastError());
            sys->worker_count = started;
            goto cleanup;
        }
        ++started;
    }

    *out_sys = sys;
    return TF_OK;

cleanup:
    tf_job_sys_destroy(sys);
    return res;
}

void tf_job_sys_destroy(tf_job_sys* sys) {
    if (!sys) {
        return;
    }
    atomic_store_explicit(&sys->stopping, true, memory_order_release);
    AcquireSRWLockExclusive(&sys->wake_lock);
    WakeAllConditionVariable(&sys->wake_cv);
    ReleaseSRWLockExclusive(&sys->wake_lock);

    for (uint32_t i = 0u; i < sys->worker_count && i < TF_MAX_JOB_WORKERS; ++i) {
        if (sys->threads[i]) {
            WaitForSingleObject(sys->threads[i], INFINITE);
            CloseHandle(sys->threads[i]);
            sys->threads[i] = NULL;
        }
    }
    if (sys->ring) {
        TF_FREE(sys->alloc, sys->ring);
    }
    const tf_allocator* a = sys->alloc;
    TF_FREE(a, sys);
}

TF_NODISCARD tf_result tf_job_submit(tf_job_sys* sys, const tf_job_desc* desc) {
    if (!sys || !desc || !desc->fn) {
        TF_FAIL(TF_ERR_INVALID_ARG, "tf_job_submit invalid args");
    }
    if (!mpmc_enqueue(sys, desc)) {
        TF_FAIL(TF_ERR_OUT_OF_MEMORY, "Job queue capacity exhausted");
    }
    AcquireSRWLockExclusive(&sys->wake_lock);
    WakeConditionVariable(&sys->wake_cv);
    ReleaseSRWLockExclusive(&sys->wake_lock);
    return TF_OK;
}

void tf_job_counter_init(tf_job_counter* counter, uint32_t initial) {
    if (counter) {
        atomic_init(&counter->pending, initial);
    }
}

void tf_job_wait(tf_job_sys* sys, tf_job_counter* counter) {
    if (!counter) {
        return;
    }
    while (atomic_load_explicit(&counter->pending, memory_order_acquire) > 0u) {
        tf_job_desc job = {0};
        if (sys && mpmc_dequeue(sys, &job)) {
            run_one_job(&job, sys->worker_count);
        } else {
            SwitchToThread();
        }
    }
}

uint32_t tf_job_worker_count(const tf_job_sys* sys) { return sys ? sys->worker_count : 0u; }
