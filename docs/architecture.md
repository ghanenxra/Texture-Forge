# TextureForge C17 Architecture

## Strict Layering DAG
Lower layers must never `#include` headers from higher layers:

```
  app (main.c, tf_app.c)
   ├── ui (tf_ui.c -> cimgui C API + tf_cimgui_dx12.h)
   ├── gfx (tf_graph.c — M2 graph & transient pooling)
   ├── scene (tf_scene.c — M5 PBR sphere/glTF/OBJ + IBL)
   ├── io (tf_io.c — M6 stb/lodepng/DDS export)
   └── gpu (tf_clear_pass.c -> embedded bin2c DXIL passes)
        └── rhi (c_abi.h, rhi_helpers.h, dxc_c_abi.h, tf_dxc_reflect.c, tf_rhi_dx12.c)
             ├── platform (tf_window.c + WM_POINTER + DPI v2, tf_timer.c)
             └── core (tf_result, tf_mem, tf_str, tf_assert, tf_log, tf_hash, tf_file, tf_job, tf_math)
                  └── shaders/shared (tf_abi.h, hash_noise.h, m0_clear_abi.h)
```

## Shader Compilation & Embedding Pipeline
1. `dxc.exe -T cs_6_6 -E main -Zpr` compiles each `shaders/*.hlsl` offline to DXIL `.cso` with Ninja `.d` depfile tracking on `shaders/shared/*.h`.
2. `tools/bin2c.c` (`tf_bin2c`) packages every `.cso` into `tf_embedded_shaders.h/.c` linked statically into `TextureForge.exe` (`tf_shader_registry_find`).
3. Release binaries carry zero external shader files or runtime DLL dependencies beyond standard Windows OS / D3D12 DLLs.

## Concurrency & Ownership Model
- **Main / UI Thread**: Pumps Win32 + `WM_POINTER` events, executes `cimgui` frame, drives swapchain present with a 3-frame fence ring (`TF_RHI_FRAMES_IN_FLIGHT = 3`).
- **Worker Pool (`tf_job_sys`)**: Fixed array of up to 64 `CreateThread` workers consuming from a cacheline-padded bounded Vyukov MPMC `stdatomic` ring queue (`SRWLOCK` + `CONDITION_VARIABLE` wakeup). Job callers own `user_data` through `tf_job_wait(sys, counter)`.

## Scene Mesh Foundation
- `tf_scene_create_uv_sphere` builds an indexed CPU mesh from a `tf_scene_sphere_desc`. Radius and latitude/longitude segment counts are explicit inputs, so preview quality can be chosen by the caller without hidden global settings.
- Each vertex stores position, unit normal, and UV coordinates. Longitude seam vertices are duplicated so both sides of the sphere can use the full `[0, 1]` texture range; pole fans avoid degenerate pole quads.
- Mesh buffers are allocated through the scene allocator. New mesh data is built before replacing the current mesh, so invalid parameters or allocation failure preserve the existing scene.
