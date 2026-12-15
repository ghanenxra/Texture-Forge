---
name: git-auto-push
description: "Alias to .claude/skills/github-sync/SKILL.md: build, run Catch2 WARP tests, update docs/CHANGELOG, commit atomically, and push to origin/main."
---

# Git Auto-Commit & Push Workflow

Follow [`.claude/skills/github-sync/SKILL.md`](../../../.claude/skills/github-sync/SKILL.md):

1. Build and test: `powershell -ExecutionPolicy Bypass -File .\tools\build.ps1 -Preset windows-tests`
2. Ensure `CHANGELOG.md` and `docs/` are up to date.
3. Inspect `git status -sb` (verify `build/`, `vcpkg_installed/`, `*.pdb`, `imgui.ini` are excluded).
4. Commit atomically with Conventional Commits and push to `origin main`.
