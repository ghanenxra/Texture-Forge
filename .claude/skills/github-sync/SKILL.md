---
name: github-sync
description: "Mandatory TextureForge build, test, changelog/doc check, atomic commit, and push loop to origin on GitHub. Trigger after every change."
---

# GitHub Sync Skill (TextureForge C++20 / DX12)

Run after EVERY meaningful change (shader, RHI, pass, UI, test, build, or doc edit):

1. **Build & Test First (Never push broken code to `main`)**:
   ```powershell
   .\tools\build.ps1 -Preset windows-tests
   ```
   Confirm zero compiler warnings (`/W4 /WX`), clean DXC shader compilation, and all Catch2 WARP tests passing.

2. **Check Docs & Changelog**:
   - Update `CHANGELOG.md` (`[Unreleased]` or version section) for user-visible features/fixes.
   - Update `docs/architecture.md`, `docs/shader-catalog.md`, `docs/perf-budgets.md`, or `docs/test-parity.md` if interfaces, shaders, budgets, or tests changed.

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
   - On a feature branch: `git push -u origin <branch>` (or merge fast-forward/squash to `main` once milestone build + tests are green).
   - On `main`: `git push origin main --follow-tags`.
   - If tests fail and you must checkpoint work, push ONLY to a `wip/...` branch and explicitly mark it broken.
