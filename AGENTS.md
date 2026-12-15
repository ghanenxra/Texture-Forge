# TextureForge Workspace Rules

These rules are always active when working in the **TextureForge** repository (`https://github.com/kkktj/Texture-Forge`).

## 1. Mandatory Verify-Commit-Push Workflow
Whenever any modification is made in this codebase, complete `.claude/skills/github-sync/SKILL.md` before finishing the turn:
1. Build and pass tests first (`powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests -CheckFormat`, plus `windows-debug -Analyze`, `windows-asan`, and `windows-release -Package` on milestone boundaries). Never push failing builds to `main`.
2. Update `CHANGELOG.md` and `docs/` (`architecture.md`, `shader-catalog.md`, `perf-budgets.md`, `test-parity.md`, `c-conventions.md`, ADRs) when applicable.
3. Inspect `git status` and `git diff` to ensure `build/`, `vcpkg_installed/`, `.venv/`, `dist/`, and `*.pdb` are excluded, and `tools/check-no-cpp.ps1` passes.
4. Commit atomically with Conventional Commits (`feat:`, `fix:`, `refactor:`, `perf:`, `test:`, `docs:`, `build:`, `chore:`) and push immediately to `origin main` (or `wip/...` if checkpointing an incomplete branch).
5. Include pushed commit SHA(s), build output, and test results in the milestone report.

## 2. Engineering Rules
- Follow [`CLAUDE.md`](CLAUDE.md) for strict ISO **C17** (`.c`/`.h` only outside `third_party/`), zero high-level languages (`C17` + `HLSL SM 6.6` + `Win32` + `D3D12` only), COM `c_abi.h` struct-return wrappers, checked allocator arithmetic, DXC `-Zpr` shared ABI, and performance/quality bars.
