#include "scene/tf_scene.h"

tf_result tf_scene_init(tf_scene* scene) {
    if (!scene) {
        return TF_ERR_INVALID_ARG;
    }
    scene->placeholder = 0u;
    /* TODO(M5): Procedural UV sphere & PBR IBL resources live here. */
    return TF_OK;
}

void tf_scene_shutdown(tf_scene* scene) {
    if (scene) {
        scene->placeholder = 0u;
    }
}
