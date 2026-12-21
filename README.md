# TextureForge

**Native C17 · Direct3D 12 · HLSL Shader Model 6.6 PBR Texture Authoring Studio**

TextureForge is a GPU-compute-first Windows desktop workstation for real-time 4K (scaling to 8K) PBR material synthesis, procedural generators, channel packing, image-to-PBR conversion, 2D/3D PBR preview, and pen-pressure painting — engineered in **pure C17** + **DirectX 12** + **HLSL SM 6.6** with zero high-level runtime overhead.

---

## Key Features
- **Pure C17 + DirectX 12 Compute Architecture**: Strict ISO C17 (`/std:c17 /TC /W4 /WX /sdl`) calling Windows SDK D3D12 COM (`COBJMACROS`) directly, zero per-frame heap allocations, checked overflow math, linear/scratch/pool/free-list allocators, and lock-free MPMC Win32 worker threads.
- **Shared C/HLSL ABI + Offline DXIL Embedding**: Common headers in `shaders/shared/` compile verbatim under both C17 and `dxc -T cs_6_6 -Zpr`, verified via runtime DXC reflection (`ID3D12ShaderReflection`) and embedded statically via `tools/bin2c.c`.
- **Dockable Workstation UI**: Isolated `cimgui` (Dear ImGui docking) C interface driving DX12 + Win32 with PerMonitorV2 DPI scaling and `WM_POINTER` coalesced pen pressure/tilt capture.
- **PBR Feature Parity Roadmap (M0 → M6 → v1.0.0)**:
  - *M2–M3*: Image-to-PBR (Albedo HSV, Height levels, groupshared Gaussian blur, unsharp sharpen, 3x3 wrap-around Sobel Normal +Y/-Y, Horizon AO, layer alpha compositor, ORM RGBA channel packer).
  - *M4*: Seamless procedural generators (Voronoi, 4D Torus-Mapped Simplex, Periodic Perlin, Cellular, Brick, Hexagon).
  - *M5*: 3D Cook-Torrance GGX PBR + IBL viewport with `cgltf` / `fast_obj` mesh loading; the scene module now includes a configurable CPU UV-sphere primitive.
  - *M6*: Multi-threaded 1K/2K/4K/8K export (`stb`, 16-bit `lodepng`, GPU BC4/BC5/BC7 DDS + mips).
  - *M7–M9*: Lazy dirty-tracked node graph, layer stack, pen-pressure & 3D projection painting, PIX optimization pass.

## Screenshots
- *M0 Workstation Host (DX12 + cimgui)*: `[placeholder — captured in M2 when 2D viewport lands]`
- *2D/3D PBR Split Viewport*: `[placeholder — M5]`

---

## Tech Stack

| Layer | Choice | Notes |
|---|---|---|
| Language | **C17** (`MSVC v143` + `clang-cl`) | Strict `.c`/`.h` first-party code (`/std:c17 /TC /W4 /WX /sdl`) |
| Graphics API | **Direct3D 12** (`FL 12_0` min) | Windows SDK C bindings (`#define COBJMACROS`), own `rhi_helpers.h` & `c_abi.h` |
| Shading Language | **HLSL SM 6.6** (`DXC -> DXIL`) | Compute-first, `-Zpr` row-major, shared C/HLSL headers, embedded via `bin2c` |
| Windowing / Input | **Win32 + `WM_POINTER`** | Windows Ink pressure/tilt/eraser, `GetPointerPenInfoHistory`, DPI-aware v2 |
| UI | **Dear ImGui (docking) via `cimgui`** | Only C++ lib, isolated in `third_party/`, exposed via pure C headers |
| Math / SIMD | **Own `tf_math.h`** | Row-major `mat4`, SSE4.1 baseline + runtime CPUID AVX2 dispatch |
| Mesh Import | `cgltf` + `fast_obj` (+ optional Assimp C API) | Pure C glTF 2.0 & Wavefront OBJ importers (M5) |
| Image IO & BCn | `stb` + `lodepng` (C89 16-bit) + HLSL BC4/5/7 | Offline/GPU compute compression + DX10 DDS writer (M6) |
| Project Files | `cJSON` + CRC32 binary chunks | Crash-safe journaling (M7) |
| Threads / Tests | Win32 `CreateThread` + `stdatomic.h` + `utest.h` | Headless D3D12 WARP tests + MSVC `/analyze` + ASan + CI `clang-cl`/UBSan/libFuzzer |
| Build & Package | **CMake >= 3.28 + Ninja + vcpkg** | Static CRT (`/MT`), `/SUBSYSTEM:WINDOWS`, single zero-asset-dep `.exe` + CPack ZIP |

---

## System Requirements
- **OS**: Windows 10 21H2+ or Windows 11 (x64)
- **GPU**: Direct3D 12 Feature Level `12_0` hardware adapter **or** Microsoft D3D12 WARP (`--warp`)
- **Build Tools**: Visual Studio 2022 (`MSVC v143`), Windows 10/11 SDK (`dxc.exe` SM 6.6), CMake >= 3.28, Ninja, `vcpkg`, optional `clang-cl` / LLVM 19+

## Build & Run (Copy-Pasteable)

```powershell
# Clone repository
git clone https://github.com/kkktj/Texture-Forge.git
cd Texture-Forge

# Ensure vcpkg root is set (if installed elsewhere, adjust path)
$env:VCPKG_ROOT = "E:\vcpkg"

# Build & run pure-C17 checks + Catch/utest headless D3D12 WARP suite
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests

# Build Debug with MSVC /analyze static analysis + clang-format gate
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-debug -Analyze -CheckFormat

# Build AddressSanitizer suite
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-asan

# Build standalone static Release executable & ZIP package
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-release -Package

# Launch TextureForge
.\build\windows-release\TextureForge.exe
```

## CLI Flags
| Flag | Description |
|---|---|
| `--warp` | Force Microsoft D3D12 WARP software rasterizer/compute device |
| `--adapter <index \| name>` | Select hardware DXGI adapter by index or case-insensitive substring |
| `--debug-layer` | Enable D3D12 validation debug layer & DXGI live-object report |
| `--gpu-validation` | Enable GPU-Based Validation (GBV, implies `--debug-layer`) |
| `--smoke-frames <N>` | Run `N` swapchain frames and exit cleanly cleanly (`0` = normal interactive mode) |

## Keyboard Shortcuts (M0 -> Parity)
| Shortcut | Action |
|---|---|
| `F1` | Reserved / pass-through host key |
| `Ctrl+O` / `Ctrl+S` | Open image / Save project *(M2 / M7)* |
| `Ctrl+Shift+E` | Batch export PBR map set *(M6)* |
| `1`–`5` | Isolate Albedo / Normal / Roughness / Height / AO *(M2)* |

---

## Architecture Diagram

```mermaid
flowchart TD
    APP["app (wWinMain, tf_app)"] --> UI["ui (tf_ui -> cimgui C API)"]
    APP --> GFX["gfx (texture graph, pool)"]
    APP --> SCENE["scene (GGX PBR + IBL)"]
    APP --> IO["io (stb, lodepng, DDS)"]
    APP --> GPU["gpu (compute passes)"]
    GFX --> GPU
    GPU --> RHI["rhi (c_abi, rhi_helpers, DXC C reflect, D3D12)"]
    UI --> RHI
    UI --> PLAT["platform (Win32, WM_POINTER, DPI v2, timer)"]
    RHI --> CORE["core (result, mem allocators, str, job MPMC, SIMD math)"]
    PLAT --> CORE
    CORE --> ABI["shaders/shared (tf_abi.h, hash_noise.h, *_abi.h)"]
    GPU --> ABI
    HLSL["shaders/*.hlsl (DXC cs_6_6 -Zpr)"] --> BIN2C["tools/bin2c.c -> embedded C bytes"]
    BIN2C --> GPU
```

---

## Performance Budgets & Measured Baseline

| Check / Pass | Budget | M0 Measured (WARP) |
|---|---|---|
| Single 4K pass (`blur` / `normal` / `ao`) | `< 1.5 ms` (mid-range GPU) | *M2–M3* |
| Full default 4K PBR pipeline | `< 8.0 ms` (mid-range GPU) | *M6* |
| Export 4K PNG-16 on 8 cores | `< 1.5 s` (excl. readback) | *M6* |
| `rhi.embedded_bin2c_and_dxc_reflection_match_c_abi` | Match C/HLSL ABI | `~3.0 ms` (Pass) |
| `rhi.warp_clear_pass_roundtrip_matches_c_hash_reference` | Bit-exact / `< 1e-6f` | `~7.3 ms` (Pass) |
| `textureforge_c17_suite` (all 10 tests + leak check) | `0` leaks, `0` `/analyze` warns | `0.09–0.15 s` (Pass) |

## Milestone Roadmap
- **M0 (Done)**: Pure C17 scaffold, `check-no-cpp`, pinned `third_party/`, `core` allocators/job system/SIMD, `tools/bin2c.c`, shared C/HLSL ABI + DXC reflection test, `c_abi.h` wrappers, D3D12 + `cimgui` clear-screen, MSVC `/analyze` + ASan + CI.
- **M1**: Full RHI (upload ring, readback, resource state tracker, PSO cache, D3D12 timestamps, DRED device-lost recovery).
- **M2–M4**: Compute pass framework, Albedo/Height/Blur/Sharpen, Normal/AO/Packer/Blend, Seamless Procedural Generators, 2D Viewport.
- **M5–M6**: 3D GGX+IBL Viewport, glTF/OBJ import, PNG8/16/TGA/JPG/BC7 DDS export & `v0.1.0` parity release.
- **M7–M9**: Layers, node graph, pen-pressure & 3D projection painting, PIX optimization pass → `v1.0.0`.

## Migrated from the Python/OpenGL & C++20 Prototypes
- Original Python 3.12 + PySide6 + ModernGL implementation (`v1.0.0`–`v1.2.0`) is preserved on branch `legacy-python` and tags `v1.0.0`–`v1.2.0`.
- Intermediate C++20 M0 prototype is preserved on branch `legacy-cpp20`.

## License & Contributing
Licensed under the MIT License (`LICENSE`). PRs must keep zero C++ outside `third_party/`, pass `tools/check-no-cpp.ps1`, pass `clang-format --dry-run --Werror`, pass MSVC `/W4 /WX /sdl /analyze`, ASan, `clang-cl`, and show zero memory/DXGI leaks.
