# TextureForge Workspace Rules

These rules are always active when working in the **TextureForge** repository (`https://github.com/kkktj/Texture-Forge`).

## 1. Mandatory Verify-Commit-Push Workflow
Whenever any modification is made in this codebase, complete `.claude/skills/github-sync/SKILL.md` before finishing the turn:
1. Build and pass tests first (`.\tools\build.ps1 -Preset windows-tests`, plus Release check on milestone boundaries). Never push failing builds to `main`.
2. Update `CHANGELOG.md` and `docs/` (`architecture.md`, `shader-catalog.md`, `perf-budgets.md`, `test-parity.md`, ADRs) when applicable.
3. Inspect `git status` and `git diff` to ensure `build/`, `vcpkg_installed/`, `.venv/`, `dist/`, and `*.pdb` are excluded.
4. Commit atomically with Conventional Commits (`feat:`, `fix:`, `refactor:`, `perf:`, `test:`, `docs:`, `build:`, `chore:`) and push immediately to `origin main` (or short-lived feature branch while iterating, merged fast-forward/squash once green).
5. Include pushed commit SHA(s), build output, and test results in the milestone report.

## 2. Engineering Rules
- Follow [`CLAUDE.md`](CLAUDE.md) for strict module layering, zero high-level language runtimes (`C++20` + `HLSL SM 6.6` + `Win32` + `D3D12` only), D3D12 barrier/fence invariants, HLSL SM 6.6 cbuffer alignment, and performance/quality bars.
