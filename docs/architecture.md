# TextureForge Architecture

## Strict Layering Contract

Lower layers never `#include` headers from higher layers:

1. **`core`** (`src/core/`): Zero platform/D3D12 dependencies. Provides `Result<T, E>`, `spdlog`-backed logging, assertion macros, deterministic integer hashing (matching `shaders/common.hlsli`), and upcoming arena/ring/job primitives (M1+).
2. **`platform`** (`src/platform/`): Win32 window creation, DPI awareness v2 manifest, high-resolution `QueryPerformanceCounter` timer, `WM_POINTER` pen/mouse routing. Depends only on `core` + Win32.
3. **`rhi`** (`src/rhi/`): Direct3D 12 abstraction — DXGI factory, adapter selection (`--warp` / `--adapter`), debug layer & DXGI live-object reporting, 3-frame swapchain ring, CPU/shader-visible descriptor heaps, fences, resource tracking (M1), PSO cache (M1), and GPU timestamp queries (M1).
4. **`gpu`** (`src/gpu/`): Compute & graphics passes built strictly on `rhi` (`m0_clear` in M0; Albedo/Height/Blur/Sharpen/Normal/AO/Procedural/Packer in M2–M4). Every pass mirrors its constant buffer in C++ with `static_assert(sizeof/offsetof)`.
5. **`gfx` / `scene` / `io`** (`src/gfx/`, `src/scene/`, `src/io/`): Texture graph evaluation + tile cache (M2/M7), 3D PBR mesh + IBL scene (M5), and DirectXTex async import/export (M6).
6. **`ui`** (`src/ui/`): Dear ImGui docking workstation panels (`Win32` + `DX12` backends).
7. **`app`** (`src/app/`): Application lifecycle, CLI parsing, document/undo model (M7), and main loop.

## Thread & Synchronization Model (M0 Baseline)
- **Main / UI Thread**: Owns Win32 message pump, ImGui context, swapchain presentation, and command recording for up to 3 in-flight frames (`kFramesInFlight = 3`), synchronized via monotonically increasing `ID3D12Fence` values.
- **Worker Threads (M6+)**: Dedicated job system workers execute async DirectXTex image encoding and file IO without stalling the UI/render frame ring.
