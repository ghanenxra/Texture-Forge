# ADR 0001: Pure C17 First-Party Architecture with Isolated `cimgui` Boundary

- **Status**: Accepted
- **Date**: 2026-12-15

## Context
TextureForge requires deterministic memory layout, zero hidden runtime abstractions, C-ABI shared structs directly matching HLSL SM 6.6 constant buffers, and direct Windows SDK Direct3D 12 COM programming. Earlier Python 3.12 (`legacy-python`) and C++20 (`legacy-cpp20`) prototypes have been superseded by a strict pure-C17 implementation.

## Decision
1. All first-party source (`src/`, `tools/`, `tests/`) is written in strict ISO **C17** (`/std:c17 /TC /W4 /WX /sdl` on MSVC; `-Wall -Wextra -Werror` on `clang-cl`). `tools/check-no-cpp.ps1` enforces zero C++ files outside `third_party/`.
2. Direct3D 12 uses Windows SDK C bindings (`#define COBJMACROS`), with COM struct-by-value methods wrapped once in `src/rhi/c_abi.h` and DXIL reflection called via pure-C vtable structs in `src/rhi/dxc_c_abi.h`.
3. Dear ImGui (docking) is the **only** permitted C++ dependency and is isolated inside `third_party/cimgui` + `third_party/cimgui_backend`, linked as a static library and exposed to `src/ui/` strictly through C headers (`cimgui.h`, `tf_cimgui_dx12.h`).

## Consequences
- Predictable ABI, fast clean rebuilds, and trivial MSVC/clang-cl cross-compiler checking.
- Pure-C fallback (`Nuklear` + custom DX12 backend) remains an easy drop-in swap behind `src/ui/tf_ui.h` if complete removal of vendored UI C++ is ever needed.
