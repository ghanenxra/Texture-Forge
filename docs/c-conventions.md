# C17 Engineering Conventions (`TextureForge`)

## 1. Compiler & Standard Subset
- **MSVC v143+**: `/std:c17 /Zc:preprocessor /TC /W4 /WX /sdl /permissive- /experimental:c11atomics` (+ `/analyze` gate in Debug/CI).
- **Clang-cl**: `/std:c17 /TC -Wall -Wextra -Werror` (+ UBSan & libFuzzer targets in CI).
- **First-party boundary**: Only `.c` and `.h` outside `third_party/`. Enforced by `tools/check-no-cpp.ps1`.
- **Forbidden**: VLAs, unbounded `alloca`, `setjmp`/`longjmp`, `gets`/`strcpy`/`sprintf`, implicit declarations, raw `malloc`/`free` outside `src/core/tf_mem.c`.

## 2. Error Handling & Resource Cleanup
- All fallible APIs return `TF_NODISCARD tf_result` (`TF_OK` or `TF_ERR_*`) and write outputs via out-parameters.
- Every resource-acquiring function follows single-exit `goto cleanup;` unwinding.

## 3. Memory Management
- Every size multiplication/addition passes `tf_mul_overflow_sz` / `tf_add_overflow_sz` before allocation.
- Four allocators in `src/core/tf_mem.h`:
  1. `tf_mem_default_allocator()` — thread-safe (`SRWLOCK`) heap allocator with Debug call-site tracking and `tf_mem_report_leaks()` shutdown gate.
  2. `tf_arena` — linear & scratch/frame bump allocator (`tf_arena_save`/`tf_arena_restore`).
  3. `tf_pool` — intrusive O(1) fixed-size slab allocator.
  4. `tf_freelist` — address-ordered coalescing free-list sub-allocator.
- Zero heap allocations permitted in per-frame render or per-dispatch hot paths.

## 4. Naming & Containers
- Types: `tf_<module>_<noun>`; Functions: `tf_<module>_<verb>`; Macros/Constants: `TF_*`.
- Non-NUL-dependent `tf_str_view` / `tf_str` and `tf_span`.
- Typed containers via `TF_ARRAY_DECLARE(prefix, T)` and `TF_MAP_DECLARE(prefix, V)` with Debug `TF_ASSERT` bounds checks.

## 5. Direct3D 12 C COM Discipline
- Define `COBJMACROS` once via `src/rhi/c_abi.h`; release COM pointers exclusively with `TF_RELEASE(p)`.
- Never call COM struct-by-value methods (`GetDesc`, `GetCPUDescriptorHandleForHeapStart`, `GetGPUDescriptorHandleForHeapStart`, `GetAdapterLuid`) raw — always call the `tf_d3d12_*` wrappers in `src/rhi/c_abi.h`.
- DXC reflection (`src/rhi/tf_dxc_reflect.c`) loads `dxcompiler.dll` via `tf_idxc_utils` C vtable bindings in `src/rhi/dxc_c_abi.h` and queries standard C `ID3D12ShaderReflection`.

## 6. Math & Shared C/HLSL ABI
- Matrices (`tf_mat4`) are **row-major** in C; `dxc.exe` is always invoked with `-Zpr` so HLSL matches.
- `shaders/shared/*.h` is compiled cleanly by both C17 and HLSL SM 6.6 (`#ifdef __HLSL_VERSION`), checked at compile time with `_Static_assert` / negative-size HLSL array checks and at runtime via DXC reflection tests.
