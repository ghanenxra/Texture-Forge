#ifndef TF_SCENE_H
#define TF_SCENE_H

#include "core/tf_result.h"
#include <stdint.h>

/* TODO(M5): PBR UV-sphere / cgltf / fast_obj scene + orbit camera + IBL prefiltering. */
typedef struct tf_scene {
    uint32_t placeholder;
} tf_scene;

tf_result tf_scene_init(tf_scene* scene);
void tf_scene_shutdown(tf_scene* scene);

#endif /* TF_SCENE_H */
