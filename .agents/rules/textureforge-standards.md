# TextureForge Engineering & Craft Standards

1. **Minimal Complete Changes (`ponytail`)**: Solve the full problem (callers, edge cases, barriers, tests) with the smallest clean diff; avoid speculative abstractions or dead code.
2. **D3D12 & Pure C17 Discipline**: Strict layering (`core -> platform -> rhi -> gpu -> gfx/scene/io -> ui -> app`), `TF_RELEASE`/`goto cleanup`, `TF_NODISCARD tf_result`, `c_abi.h` struct-return wrappers, `/W4 /WX /sdl /analyze`, zero leaks.
3. **Verification & GitHub Sync (`github-sync`)**: Run `powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests -CheckFormat` and verify green before committing or pushing to `main`.
