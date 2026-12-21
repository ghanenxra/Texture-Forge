# Changelog

All notable changes to **TextureForge** (Pure C17 / Direct3D 12 / HLSL 6.6) will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- **Configurable 3D Sphere Mesh (`src/scene/`)**: Added a CPU UV-sphere generator with configurable radius and longitude/latitude resolution, seam-aware UVs, unit normals, indexed triangles, checked allocation sizing, and safe replacement/cleanup. This provides a reusable primitive for the future PBR viewport.

### Added (M0 — Pure C17 Rewrite, C/HLSL ABI, bin2c & `cimgui` DX12 Host)
- **Strict Pure C17 Build & Policy**: Replaced earlier C++20 code on `main` (preserved on `origin/legacy-cpp20`) with ISO **C17** (`/std:c17 /TC /W4 /WX /sdl /analyze` + `clang-cl` preset & libFuzzer/UBSan CI smoke check) enforced by `tools/check-no-cpp.ps1`.
- **Vendored `third_party/` Isolation**: Pinned `cimgui` (`docking_inter`) + `imgui` behind pure-C `tf_cimgui_dx12.h` inside `third_party/`, alongside pure-C `utest.h`, `stb`, `lodepng` (C89 `.c` mode), `cgltf`, `fast_obj`, and `cJSON`.
- **Core Runtime (`src/core/`)**: `tf_result` (`TF_NODISCARD` + `goto cleanup`), checked overflow helpers (`tf_mul_overflow_sz` / `tf_add_overflow_sz`), tracked heap + linear/scratch `tf_arena` + fixed `tf_pool` + coalescing `tf_freelist` allocators with Debug leak reports, `tf_str` / `TF_ARRAY_DECLARE` / `TF_MAP_DECLARE`, Win32 `CreateThread` + `stdatomic.h` MPMC job queue (`tf_job`), and row-major SSE4.1 / runtime-CPUID AVX2 math (`tf_math`).
- **Offline Shader Embedding & Reflection (`tools/bin2c.c`, `shaders/shared/`)**: Shared C/HLSL ABI headers (`tf_abi.h`, `hash_noise.h`, `m0_clear_abi.h`) compiled offline by `dxc.exe -T cs_6_6 -Zpr`, embedded into the static executable by `tools/bin2c.c`, and verified against DXIL bytecode via pure-C `IDxcUtils::CreateReflection` -> `ID3D12ShaderReflection`.
- **D3D12 C COM RHI & UI (`src/rhi/`, `src/platform/`, `src/ui/`)**: `c_abi.h` struct-return wrappers, `rhi_helpers.h`, WARP (`--warp`) + debug layer + DXGI live-object reporting, 3-frame swapchain ring, PerMonitorV2 DPI + `WM_POINTER` pen history capture, and `cimgui` docking clear-screen host.
- **Verification**: 11/11 `utest.h` unit + reflection + headless WARP compute round-trip tests pass under `windows-tests`, `windows-debug -Analyze`, and `windows-asan` with 0 leaks.

### Fixed
- **Launch Argument Parsing (`src/app/tf_app.c`)**: Rejects signed, non-decimal, and overflowing values for numeric CLI options, and safely returns defaults when the argument array is unavailable.
- **Memory & Realloc Safety (`src/core/tf_mem.c`)**: Added `tf_heap_hdr` magic/size/alignment tracking to eliminate `_aligned_realloc` alignment-mismatch crashes and Release `realloc(p, 0)` leak-count drift; bounded `arena_realloc_adapter` copy length to live initialized arena bytes to prevent out-of-bounds reads when growing containers inside tight arenas; freed `ptr` cleanly in `fl_realloc_adapter` when shrinking to 0 and guarded `tf_freelist_free` slab bounds.
- **Container & Win32 Robustness (`src/core/tf_str.h`, `src/platform/tf_window.c`, `src/app/tf_app.c`)**: Bounded hash-map probe loops (`TF_MAP_DECLARE`) with load-factor overflow guards; cleared `GWLP_USERDATA` / `hwnd` on `WM_NCDESTROY` and skipped 0x0 frame rendering while minimized.
- **`clang-cl` Portability (`src/core/tf_assert.h`, `.c`)**: Switched to the C17 `_Noreturn` keyword directly instead of `<stdnoreturn.h>` to avoid macro collisions with UCRT `__declspec(noreturn)`.
