#ifndef TF_IO_H
#define TF_IO_H

#include "core/tf_result.h"
#include <stdint.h>

/* TODO(M6): stb/lodepng image IO, DDS BC4/BC5/BC7 export, async job export. */
typedef struct tf_io_ctx {
    uint32_t placeholder;
} tf_io_ctx;

tf_result tf_io_init(tf_io_ctx* io);
void tf_io_shutdown(tf_io_ctx* io);

#endif /* TF_IO_H */
