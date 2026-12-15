#include "gfx/tf_graph.h"

tf_result tf_gfx_graph_init(tf_gfx_graph* graph) {
    if (!graph) {
        return TF_ERR_INVALID_ARG;
    }
    graph->placeholder = 0u;
    /* TODO(M2): Graph evaluation and transient resource pool initialization. */
    return TF_OK;
}

void tf_gfx_graph_shutdown(tf_gfx_graph* graph) {
    if (graph) {
        graph->placeholder = 0u;
    }
}
