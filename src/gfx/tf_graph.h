#ifndef TF_GFX_GRAPH_H
#define TF_GFX_GRAPH_H

#include "core/tf_result.h"
#include <stdint.h>

/* TODO(M2): Texture graph runtime, tile cache, dirty propagation, and transient aliasing. */
typedef struct tf_gfx_graph {
    uint32_t placeholder;
} tf_gfx_graph;

tf_result tf_gfx_graph_init(tf_gfx_graph* graph);
void tf_gfx_graph_shutdown(tf_gfx_graph* graph);

#endif /* TF_GFX_GRAPH_H */
