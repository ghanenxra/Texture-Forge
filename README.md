# TextureForge

[![Windows CI](https://github.com/kkktj/Texture-Forge/actions/workflows/build.yml/badge.svg)](https://github.com/kkktj/Texture-Forge/actions/workflows/build.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20%20(MSVC%20v143)-00599C?logo=cplusplus&logoColor=white)
![DirectX 12](https://img.shields.io/badge/DirectX-12%20(SM%206.6%20DXIL)-107C10?logo=xbox&logoColor=white)
![License](https://img.shields.io/github/license/kkktj/Texture-Forge)

Native Windows **C++20 / DirectX 12 / HLSL Shader Model 6.6** PBR texture authoring studio targeting real-time **4K** (scaling to **8K**) material generation, seamless procedural synthesis, RGBA channel packing, 2D/3D PBR inspection, and pressure-sensitive Windows Ink brush painting.

---

## Screenshots

| 2D PBR Canvas & Inspector | 3D GGX PBR Sphere & Painting |
| :---: | :---: |
| *Screenshot placeholder — updated in M2 (2D viewport)* | *Screenshot placeholder — updated in M5 (3D IBL PBR)* |

---

## Features

- **Compute-First DirectX 12 Pipeline (`RGBA16F` Linear)**: Albedo HSV/BC, Height extraction, separable groupshared Gaussian Blur (up to radius 64), Unsharp Sharpen, 3×3 Sobel Normal (`+Y` OpenGL / `-Y` DirectX), Horizon AO, Alpha Compositor, and RGBA Channel Packer.
- **Seamless Tileable Procedural Generators (HLSL 6.6)**: Voronoi (`F1`, `F2`, `F2-F1`, `Edge Distance`, `Smooth`), torus-mapped 4D Simplex, deterministic integer-hashed periodic Perlin, Cellular, Brick, and Hexagon.
- **2D & 3D Viewports**: Dockable Dear ImGui workstation, pan/zoom/channel isolate/`3×3` tile check, Cook-Torrance GGX PBR + prefiltered IBL 3D preview, Assimp mesh import (M5).
- **Export & Hardware/WARP Parity**: `DirectXTex` multi-threaded async export for 8/16-bit PNG, TGA, JPG, DDS (`BC7`/`BC5`/`BC4` with mips); headless **D3D12 WARP (`--warp`)** fallback matching hardware outputs.
- **Post-Parity Roadmap (M7–M8)**: Non-destructive layer stack + node graph, tile-delta undo/redo, and `WM_POINTER` pen-pressure / 3D projection painting.

---

## Tech Stack

| Layer | Choice | Notes |
| :--- | :--- | :--- |
| Language | C++20 (MSVC v143, `/std:c++20`) | `core::Result<T>` for fallible ops; RAII everywhere; no exceptions across module boundaries |
| Graphics API | Direct3D 12 (FL `12_0` min, `12_1+` when present) | Custom thin RHI layer; zero external engine dependency |
| Shaders | HLSL Shader Model 6.6, offline DXC -> DXIL | Compute-first; `.cso` compiled at build time |
| Windowing / Input | Win32 + `WM_POINTER` (Windows Ink) | Pen pressure, tilt, eraser flip, mouse fallback; DPI-aware v2 manifest |
| UI | Dear ImGui (`docking` + `win32` + `dx12`) | Dockable viewports, parameter panels, perf overlay, layer/node views |
| Math | DirectXMath | 16-byte aligned SIMD types |
| Model Import | Assimp (M5) | `.fbx`, `.obj`, `.gltf` preview meshes; built-in UV sphere default |
| Texture IO | DirectXTex | PNG, TGA, JPG, DDS, HDR, mipmaps, BC7/BC5/BC4 |
| Build | CMake `>= 3.28` + Ninja + `CMakePresets.json` | vcpkg manifest mode (`x64-windows-static`) |
| Tests | Catch2 v3 | Headless D3D12 WARP tests for CI without a physical GPU |
| Profiling | PIX markers + D3D12 timestamp queries | Per-pass GPU timings displayed in ImGui overlay |
| Packaging | Static CRT (`/MT`), single `TextureForge.exe`, CPack ZIP | `/SUBSYSTEM:WINDOWS`, zero console window |

---

## System Requirements

- **OS**: Windows 10 21H2+ or Windows 11 (x64)
- **GPU**: Direct3D 12 Feature Level `12_0` hardware adapter (or software **D3D12 WARP** via `--warp`)
- **Build Toolchain**: Visual Studio 2022 (`MSVC v143`), Windows 10/11 SDK (`10.0.26100.0` with `dxc.exe`), CMake `>= 3.28`, Ninja, and `vcpkg` (`VCPKG_ROOT` set)

---

## Build Instructions (VS2022 + CMake + vcpkg)

```powershell
# 1. Clone repository
git clone https://github.com/kkktj/Texture-Forge.git
cd Texture-Forge

# 2. Ensure vcpkg is bootstrapped and VCPKG_ROOT is set (e.g. E:\vcpkg)
$env:VCPKG_ROOT = "E:\vcpkg"

# 3. Configure, build, and run headless Catch2 + WARP tests
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests

# 4. Build Release executable (static CRT, LTCG, /SUBSYSTEM:WINDOWS)
powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-release -Package
```

Manual CMake commands inside a **x64 Native Tools Command Prompt for VS 2022**:
```powershell
cmake --preset windows-tests
cmake --build --preset windows-tests
ctest --preset windows-tests --output-on-failure
```

---

## CLI Flags

| Flag | Description |
| :--- | :--- |
| `--warp` | Force D3D12 WARP software rasterizer/compute adapter |
| `--adapter <index\|name>` | Select DXGI adapter by index or substring match |
| `--debug-layer` | Enable D3D12 debug layer (enabled automatically in Debug builds when Windows Graphics Tools are present) |
| `--gpu-validation` | Enable GPU-based validation (GBV) alongside debug layer |
| `--smoke-frames <N>` | Render `N` swapchain frames and exit cleanly (automated verification) |

---

## Keyboard Shortcuts

| Shortcut | Action | Status |
| :--- | :--- | :--- |
| `F1` | Toggle Diagnostics / Perf Overlay | M0 |
| `Esc` | Close active popup / exit smoke test | M0 |
| `1` – `7` | Inspect PBR channel (`Albedo`..`Packed`) | M2 |
| `R` | Reset 2D pan/zoom or 3D orbit camera | M2 / M5 |

---

## Architecture Diagram

```mermaid
flowchart TB
    APP["app (Application, Document, Undo/Redo, CLI)"] --> UI["ui (Dear ImGui Docking, Viewports, Panels)"]
    APP --> IO["io (DirectXTex Load/Save, Async Export)"]
    APP --> GFX["gfx (Texture Graph, Tile Cache, Dirty Tracking)"]
    APP --> SCENE["scene (UV Sphere / Assimp Mesh, GGX + IBL)"]
    UI --> GFX
    UI --> SCENE
    GFX --> GPU["gpu (HLSL 6.6 Compute Passes & Typed CBuffer Mirror)"]
    SCENE --> GPU
    GPU --> RHI["rhi (D3D12 Device, Queues, Swapchain, Descriptors, Barriers, Fences, WARP)"]
    IO --> RHI
    RHI --> PLAT["platform (Win32 Window, WM_POINTER, DPI v2, Timer)"]
    RHI --> CORE["core (Result<T>, Logging, Deterministic Hash, Allocators)"]
    PLAT --> CORE
```

---

## Performance Budgets

*Targets from [`docs/perf-budgets.md`](docs/perf-budgets.md). Measured hardware/WARP baselines will be populated starting in M2.*

| Workload | Resolution | Target Budget | Measured (M0) |
| :--- | :--- | :--- | :--- |
| Frame Pacing (UI + Idle/Scrub) | Viewport | `>= 60 FPS` (`<= 16.6 ms`) | M0 clear-screen active |
| Single Compute Pass (Blur / Sobel / AO) | `4096×4096` | `< 1.5 ms` (mid-range GPU) | *Pending M2/M3* |
| Full Default PBR Pipeline | `4096×4096` | `< 8.0 ms` | *Pending M3* |
| 16-bit PNG Batch Export (8 cores) | `4096×4096` | `< 1.5 s` (excl. readback) | *Pending M6* |

---

## Roadmap

- **M0** — Repo scaffold, CMake/vcpkg/presets, CI, Win32 + ImGui DX12 clear-screen, debug layer & WARP tests *(current)*
- **M1** — Full RHI: descriptor allocators, ring upload heaps, readback, resource-state tracker, PSO/root-sig cache, GPU timers, device-lost recovery
- **M2** — Pass framework + Albedo, Height, separable Blur, Sharpen + 2D viewport + golden tests
- **M3** — Sobel Normal (`+Y`/`-Y`), Horizon AO, Channel Packer, Alpha Compositor
- **M4** — Seamless Procedural Generators + `<= 1/255` boundary seamlessness tests
- **M5** — 3D Cook-Torrance GGX + IBL PBR viewport + Assimp mesh loading
- **M6** — Async DirectXTex export (8/16-bit PNG, TGA, JPG, BC7/BC5 DDS) + perf suite (`v0.1.0` parity tag)
- **M7** — Layer stack + non-destructive node graph + undo/redo + project files
- **M8** — `WM_POINTER` pen-pressure brush painting + 3D projection painting
- **M9** — PIX hotspot optimization, packaging, `v1.0.0`

---

## Migrated from the Python / OpenGL Version

TextureForge originally shipped in Python 3.12 (`PySide6` + `ModernGL` OpenGL 3.3 + `NumPy`/`OpenCV` + `Pillow`). That legacy implementation remains permanently accessible on the [`legacy-python`](https://github.com/kkktj/Texture-Forge/tree/legacy-python) branch and tags `v1.0.0`–`v1.2.0`. The C++20 / DirectX 12 rewrite replaces OpenGL fragment passes with HLSL 6.6 compute shaders, replaces CPU NumPy fallback with headless D3D12 WARP, and adds native Windows Ink pen pressure, docking UI, and asynchronous DirectXTex BC7/16-bit export.

---

## Contributing & License

1. Follow [`CLAUDE.md`](CLAUDE.md) and `.claude/skills/github-sync/SKILL.md`.
2. Ensure `.\tools\build.ps1 -Preset windows-tests` builds with `/W4 /WX` and all Catch2 WARP tests pass before pushing.
3. Licensed under the repository [`LICENSE`](LICENSE).
