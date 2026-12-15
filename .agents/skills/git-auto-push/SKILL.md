---
name: git-auto-push
description: "Verify, atomically commit, and push every TextureForge codebase change to https://github.com/kkktj/Texture-Forge on origin/main. Trigger after every code, shader, test, build, or doc change in this repository."
---

# Git Auto-Commit & Push Workflow

Run this exact checklist after any change in `E:\Textures Generator`:

1. **Ensure `git` / `gh` in session PATH** (if needed):
   ```powershell
   $env:PATH = "$env:LOCALAPPDATA\Programs\MinGit\cmd;$env:LOCALAPPDATA\Programs\gh\bin;$env:PATH"
   ```
2. **Verify before committing**:
   - Run `.\.venv\Scripts\python.exe -m pytest -v tests/test_textureforge.py` for any code, shader, or test change.
   - Check `git status` and `git diff` to confirm only intended files changed and no build/secret artifacts (`dist/`, `build/`, `.venv/`) are included.
3. **Atomic Conventional Commit**:
   ```powershell
   git add <changed-files>
   git commit -m "<type>(<scope>): <imperative summary>" -m "<why this change was made>"
   ```
   Optional semantic tag when shipping a version bump:
   ```powershell
   git tag -a vX.Y.Z -m "vX.Y.Z - <summary>"
   ```
4. **Push to GitHub (`kkktj/Texture-Forge`)**:
   ```powershell
   git push origin main --follow-tags
   ```
5. **Confirm sync**:
   Run `git status -sb` and `git log -n 2 --oneline --decorate` and report the commit SHA in the reply.
