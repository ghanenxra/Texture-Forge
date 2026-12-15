# CLAUDE.md — TextureForge Engineering Contract

Native C++20 / DirectX 12 / HLSL 6.6 PBR Texture Studio.

## Hard Rules
- **Tech Stack**: MSVC v143 (`/std:c++20`, `/W4 /WX`), Direct3D 12 (`FL 12_0` min), HLSL SM 6.6 compiled offline via `dxc.exe`, Win32 + `WM_POINTER`, Dear ImGui (`docking` + `win32` + `dx12`), DirectXMath, DirectXTex, Assimp (M5+), CMake + Ninja + vcpkg manifest mode, Catch2 v3.
- **Strict Low-Level Policy (No High-Level Languages)**: Application source, shaders, tests, and shipped runtime binaries must stay strictly in native systems languages (**C++20**, **HLSL SM 6.6**, **Win32/DX12**). Never add Python, JavaScript/TypeScript, C#/.NET/CLR, Lua, JVM, or embedded scripting engines into `src/`, `shaders/`, `tests/`, or shipped executables.
- **Zero-Overhead C++ Discipline**: In low-level layers (`core`, `platform`, `rhi`, `gpu`), avoid `<functional>` (`std::function`), exceptions (`throw`/`try`/`catch`), RTTI (`dynamic_cast`/`typeid`), `<iostream>`, `<regex>`, and per-frame heap allocations; use `core::Result<T>`, function pointers + `void*` / templates, `static_assert(sizeof/offsetof)` cbuffer mirrors, and integer deterministic hashing.
- **Layering**: `core` -> `platform` -> `rhi` -> `gpu` -> `gfx`/`scene`/`io` -> `ui` -> `app`. Lower layers NEVER include higher ones.
- **D3D12 Correctness**: Debug layer + GPU validation in Debug; explicit resource-state tracking & batched barriers; frame ring of 3 frames in flight with fence retirement; clean DXGI live-object report at shutdown; WARP (`--warp`) support for headless CI.
- **Verification & GitHub Sync**: Follow `.claude/skills/github-sync/SKILL.md` and `AGENTS.md` on every change (`.\tools\build.ps1 -Preset windows-tests` green -> commit -> push).
