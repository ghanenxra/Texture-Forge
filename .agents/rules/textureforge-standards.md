# TextureForge Engineering & Craft Standards

1. **Minimal Complete Changes (`ponytail`)**: Solve the full problem (callers, edge cases, barriers, tests) with the smallest clean diff; avoid speculative abstractions or dead code.
2. **D3D12 & C++20 Discipline**: Strict layering (`core -> platform -> rhi -> gpu -> gfx/scene/io -> ui -> app`), RAII/`ComPtr`, `core::Result<T>`, `/W4 /WX`, zero leaks.
3. **Verification & GitHub Sync (`github-sync`)**: Run `powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests` and verify green before committing or pushing to `main`.
