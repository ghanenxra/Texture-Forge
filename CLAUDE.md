# CLAUDE.md — TextureForge Engineering Contract

Native **Pure C17** / Direct3D 12 / HLSL SM 6.6 PBR Texture Studio.

## Hard Rules
- **Compiler & Language (Pure C17)**: MSVC v143 (`/std:c17 /Zc:preprocessor /TC /W4 /WX /sdl /experimental:c11atomics` + `/analyze` gate) and `clang-cl` (`-Wall -Wextra -Werror`). First-party code is `.c`/`.h` ONLY; zero `.cpp`/`.cc`/`.hpp` outside `third_party/` (enforced by `tools/check-no-cpp.ps1`). Zero Python, Node/JS, C#/.NET, Lua, or high-level embeds in runtime binaries.
- **Third-Party Boundary**: Dear ImGui (`cimgui` docking) is the sole C++ library, isolated inside `third_party/` (`tf_cimgui`) and exposed strictly through C headers (`cimgui.h`, `tf_cimgui_dx12.h`).
- **Error Handling & Memory**: Every fallible function returns `TF_NODISCARD tf_result` matching on both `.h` and `.c` (`goto cleanup` single exit). All allocations use `tf_allocator` (`src/core/tf_mem.c`) with `tf_mul_overflow_sz`/`tf_add_overflow_sz`; no raw `malloc`/`free` outside `src/core/tf_mem.c`; zero per-frame/per-dispatch heap allocations; 0 leaks at shutdown.
- **Layering**: `core` -> `platform` -> `rhi` -> `gpu` -> `gfx`/`scene`/`io` -> `ui` -> `app`. Lower layers NEVER include higher ones.
- **D3D12 from C**: `#define COBJMACROS`, release via `TF_RELEASE(p)`. Wrap every COM struct-returning method (`GetDesc`, `GetCPUDescriptorHandleForHeapStart`, `GetGPUDescriptorHandleForHeapStart`, `GetAdapterLuid`) ONCE in `src/rhi/c_abi.h` — never call them raw.
- **Shaders & Math**: Matrices are row-major in C; `dxc.exe` ALWAYS receives `-Zpr`. `shaders/shared/*.h` is the single ABI source of truth verified by compile-time assertions and runtime DXC reflection (`src/rhi/tf_dxc_reflect.c`). Shaders compile offline and embed via `tools/bin2c.c`.
- **Verification & GitHub Sync**: Run `.\tools\build.ps1 -Preset windows-tests -CheckFormat` cleanly before committing and pushing to `origin main` per `.claude/skills/github-sync/SKILL.md` and `AGENTS.md`.
