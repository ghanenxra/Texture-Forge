#include "io/tf_io.h"

tf_result tf_io_init(tf_io_ctx* io) {
    if (!io) {
        return TF_ERR_INVALID_ARG;
    }
    io->placeholder = 0u;
    /* TODO(M6): stb_image, lodepng 16-bit PNG, and DDS writer integration. */
    return TF_OK;
}

void tf_io_shutdown(tf_io_ctx* io) {
    if (io) {
        io->placeholder = 0u;
    }
}
