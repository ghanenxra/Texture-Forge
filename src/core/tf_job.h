#ifndef TF_CORE_JOB_H
#define TF_CORE_JOB_H

#include "core/tf_mem.h"
#include "core/tf_result.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * Lock-free bounded MPMC worker job system (Win32 CreateThread + C11 stdatomic +
 * CONDITION_VARIABLE idle parking).
 *
 * Ownership & synchronization contract:
 *  - Any thread may call tf_job_submit concurrently on an active tf_job_sys*.
 *  - Each submitted tf_job_desc.user_data MUST outlive completion of its associated
 *    tf_job_counter (verified via tf_job_wait).
 *  - Worker threads dequeue lock-free via sequence-stamped MPMC ring slots and run jobs
 *    until shutdown; calling thread assists with pending jobs during tf_job_wait.
 */

typedef struct tf_job_sys tf_job_sys;

typedef void (*tf_job_fn)(void* user_data, uint32_t worker_index);

typedef struct tf_job_counter {
    atomic_uint pending;
} tf_job_counter;

typedef struct tf_job_desc {
    tf_job_fn fn;
    void* user_data;
    tf_job_counter* counter; /* optional atomic decrement upon completion */
} tf_job_desc;

TF_NODISCARD tf_result tf_job_sys_create(const tf_allocator* alloc, uint32_t worker_count,
                                         uint32_t queue_capacity_pow2, tf_job_sys** out_sys);

void tf_job_sys_destroy(tf_job_sys* sys);

TF_NODISCARD tf_result tf_job_submit(tf_job_sys* sys, const tf_job_desc* desc);
void tf_job_counter_init(tf_job_counter* counter, uint32_t initial);
void tf_job_wait(tf_job_sys* sys, tf_job_counter* counter);
uint32_t tf_job_worker_count(const tf_job_sys* sys);

#endif /* TF_CORE_JOB_H */
