# CLAUDE.md — TextureForge Engineering Contract

Native C++20 / DirectX 12 / HLSL 6.6 PBR Texture Studio.

## Hard Rules
- **Tech Stack**: MSVC v143 (`/std:c++20`, `/W4 /WX`), Direct3D 12 (`FL 12_0` min), HLSL SM 6.6 compiled offline via `dxc.exe`, Win32 + `WM_POINTER`, Dear ImGui (`docking` + `win32` + `dx12`), DirectXMath, DirectXTex, Assimp (M5+), CMake + Ninja + vcpkg manifest mode, Catch2 v3.
- **Layering**: `core` -> `platform` -> `rhi` -> `gpu` -> `gfx`/`scene`/`io` -> `ui` -> `app`. Lower layers NEVER include higher ones.
- **D3D12 Correctness**: Debug layer + GPU validation in Debug; explicit resource-state tracking & batched barriers; frame ring of 3 frames in flight with fence retirement; clean DXGI live-object report at shutdown; WARP (`--warp`) support for headless CI.
- **HLSL & C++**: Mirror constant-buffer structs with `static_assert(sizeof/offsetof)`; integer deterministic hashing; no heap allocations on hot per-frame paths; use `core::Result<T>` instead of exceptions across module boundaries.
- **Verification & GitHub Sync**: Follow `.claude/skills/github-sync/SKILL.md` and `AGENTS.md` on every change (`.\tools\build.ps1 -Preset windows-tests` green -> commit -> push).
