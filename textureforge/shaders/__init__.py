"""GLSL shader file loader for TextureForge (source and PyInstaller frozen safe)."""

from __future__ import annotations

import sys
from functools import lru_cache
from pathlib import Path


def _resolve_shader_dir() -> Path:
    local_dir = Path(__file__).resolve().parent
    if (local_dir / "fullscreen_quad.vert").is_file():
        return local_dir
    meipass = getattr(sys, "_MEIPASS", None)
    if meipass:
        frozen_dir = Path(meipass) / "textureforge" / "shaders"
        if frozen_dir.is_dir():
            return frozen_dir
    return local_dir


@lru_cache(maxsize=None)
def load_shader(filename: str) -> str:
    """Load and cache GLSL shader source code from textureforge/shaders/."""
    path = _resolve_shader_dir() / filename
    return path.read_text(encoding="utf-8")
