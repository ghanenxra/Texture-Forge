"""Application icon and asset path resolver for source and frozen builds."""

from __future__ import annotations

import sys
from pathlib import Path


def resolve_asset(filename: str) -> Path | None:
    local_path = Path(__file__).resolve().parent / filename
    if local_path.is_file():
        return local_path
    meipass = getattr(sys, "_MEIPASS", None)
    if meipass:
        frozen_path = Path(meipass) / "textureforge" / "assets" / filename
        if frozen_path.is_file():
            return frozen_path
    return None
