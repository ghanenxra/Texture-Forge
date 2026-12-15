#ifndef TF_APP_H
#define TF_APP_H

#include "core/tf_result.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct tf_launch_options {
    bool warp;
    bool has_adapter_index;
    uint32_t adapter_index;
    char adapter_name[128];
    bool debug_layer;
    bool gpu_validation;
    uint64_t smoke_frames;
} tf_launch_options;

tf_launch_options tf_app_parse_launch_options(int argc, const char* const* argv);
TF_NODISCARD tf_result tf_app_run(const tf_launch_options* opts);

#endif /* TF_APP_H */
