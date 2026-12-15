---
name: github-sync
description: "Mandatory TextureForge build, test, no-cpp check, changelog/doc check, atomic commit, and push loop to origin on GitHub. Trigger after every change."
---

# GitHub Sync Skill (TextureForge Pure C17 / DX12)

Run after EVERY meaningful change (shader, RHI, pass, UI, test, build, or doc edit):

1. **Build, Lint & Test First (Never push broken code to `main`)**:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests -CheckFormat
   ```
   Confirm `check-no-cpp` passes (0 C++ outside `third_party/`), `clang-format` passes, zero `/W4 /WX` warnings, clean DXC shader compilation + `bin2c` embed, and all `utest.h` WARP + reflection tests pass with 0 memory leaks.

2. **Check Docs & Changelog**:
   - Update `CHANGELOG.md` (`[Unreleased]` or version section) for user-visible features/fixes.
   - Update `docs/architecture.md`, `docs/shader-catalog.md`, `docs/perf-budgets.md`, `docs/test-parity.md`, `docs/c-conventions.md`, or `docs/adr/*.md` if interfaces, shaders, budgets, or tests changed.

3. **Inspect Working Tree**:
   ```powershell
   $env:PATH = "$env:LOCALAPPDATA\Programs\MinGit\cmd;$env:LOCALAPPDATA\Programs\gh\bin;$env:PATH"
   git status -sb
   git diff --stat
   ```
   Ensure `build/`, `vcpkg_installed/`, `out/`, `.venv/`, `dist/`, and `*.pdb` are excluded.

4. **Atomic Conventional Commit**:
   ```powershell
   git add <paths>
   git commit -m "<type>(<scope>): <imperative summary>" -m "<why + verification summary>"
   ```

5. **Push to GitHub**:
   - On `main`: `git push origin main --follow-tags`.
   - If tests fail and you must checkpoint work, push ONLY to a `wip/...` branch and explicitly mark it broken.
