#ifndef TF_CORE_HASH_H
#define TF_CORE_HASH_H

#include "hash_noise.h"

#include <stddef.h>
#include <stdint.h>

uint64_t tf_hash_fnv1a64(const void* data, size_t size);
uint32_t tf_crc32_ieee(const void* data, size_t size);

#endif /* TF_CORE_HASH_H */
