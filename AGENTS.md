# TextureForge Workspace Rules

These rules are always active when working in the **TextureForge** repository (`https://github.com/kkktj/Texture-Forge`).

## 1. Mandatory Version Control Workflow (Every Change)
Whenever any modification is made in this codebase — including small fixes, UI tweaks, shader edits, tests, or documentation updates — complete this sequence before finishing the turn:

1. **Verify first**:
   - For any Python, GLSL shader, spec, or test change, run `.\.venv\Scripts\python.exe -m pytest -v tests/test_textureforge.py` and confirm all tests pass.
   - Inspect `git status` and `git diff` to ensure no unintended files (`dist/`, `build/`, `.venv/`, scratch files, or credentials) are staged.
2. **Atomic Conventional Commit**:
   - Stage only the files belonging to the change (`git add <paths>`).
   - Write a clear, standalone Conventional Commit message (`feat:`, `fix:`, `refactor:`, `perf:`, `test:`, `docs:`, `build:`, `chore:`) summarizing both what changed and why.
   - For milestone/feature releases, create an annotated semantic tag (`git tag -a vX.Y.Z -m "..."`).
3. **Push to GitHub immediately**:
   - Push every commit to `origin main` (`git push origin main`, plus `--tags` when a new tag is created).
   - If `git` or `gh` is missing from a shell's `PATH`, prepend `%LOCALAPPDATA%\Programs\MinGit\cmd` and `%LOCALAPPDATA%\Programs\gh\bin`.
   - Include the pushed commit SHA and branch status in the final response.

## 2. Engineering & UI Craft Standards
- Follow [`PRODUCT.md`](PRODUCT.md), [`DESIGN.md`](DESIGN.md), and [`.agents/rules/textureforge-standards.md`](.agents/rules/textureforge-standards.md).
- Drive end-to-end verification using [`.agents/skills/verify-textureforge/SKILL.md`](.agents/skills/verify-textureforge/SKILL.md) whenever modifying rendering, UI, or export flows.
