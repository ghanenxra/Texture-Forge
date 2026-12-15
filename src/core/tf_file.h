#ifndef TF_CORE_FILE_H
#define TF_CORE_FILE_H

#include "core/tf_mem.h"
#include "core/tf_result.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct tf_byte_buf {
    uint8_t* data;
    size_t size;
    const tf_allocator* alloc;
} tf_byte_buf;

TF_NODISCARD tf_result tf_file_read_all_w(const wchar_t* path, const tf_allocator* alloc,
                                          tf_byte_buf* out_buf);

TF_NODISCARD tf_result tf_file_write_all_w(const wchar_t* path, const void* data, size_t size);

void tf_byte_buf_destroy(tf_byte_buf* buf);

bool tf_file_exists_w(const wchar_t* path);

#endif /* TF_CORE_FILE_H */
