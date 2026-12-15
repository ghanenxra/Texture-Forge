# TextureForge Engineering & Craft Standards

Distilled from `ponytail`, `agent-skills`, `taste-skill`, `impeccable`, and `paperclip` for permanent application in this repository:

1. **Minimal Complete Changes (`ponytail`)**: Solve the full problem (including callers, edge cases, and tests) with the smallest clean diff; avoid speculative abstractions, wrappers, or dead code.
2. **Operate-Mode UI Craft (`impeccable` + `taste-skill`)**: Follow `PRODUCT.md` and `DESIGN.md`. Every interactive control must style default, hover, focus, active/checked, and disabled states; use tabular monospace (`#NumericReadout`) strictly for measurements/timings; keep spacing balanced and edges aligned; never add decorative one-sided bars or nested card slop.
3. **Five-Axis Quality & Verification (`agent-skills` + `paperclip`)**: Verify correctness, readability, architecture, security (path/input hygiene), and 60 FPS / `<1s` 4K GPU performance; run `.agents/skills/verify-textureforge/SKILL.md` (`pytest` + visual check) before claiming completion.
4. **Verify-Commit-Push Discipline (`agent-skills` + `AGENTS.md`)**: Every completed change — even a small edit — must be verified, committed atomically using Conventional Commits (`feat:`, `fix:`, `refactor:`, `test:`, `docs:`, `build:`, `chore:`), and immediately pushed to `origin main` on `https://github.com/kkktj/Texture-Forge` (excluding `dist/`, `build/`, `.venv/`).
