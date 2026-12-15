"""TextureForge desktop application entry point."""

from __future__ import annotations

import argparse
import io
import os
import sys
import traceback
from pathlib import Path

from PySide6.QtGui import QIcon, QSurfaceFormat
from PySide6.QtWidgets import QApplication, QMessageBox

from textureforge import APP_NAME
from textureforge.assets import resolve_asset
from textureforge.ui.main_window import MainWindow
from textureforge.ui.theme import DARK_STYLESHEET


def _ensure_std_streams() -> None:
    """Guard against sys.stdout/sys.stderr being None in --noconsole Windows builds."""
    if sys.stdout is None:
        sys.stdout = io.StringIO()
    if sys.stderr is None:
        sys.stderr = io.StringIO()


def _log_fatal(exc_text: str) -> Path | None:
    try:
        base = Path(os.environ.get("LOCALAPPDATA", Path.home())) / "TextureForge"
        base.mkdir(parents=True, exist_ok=True)
        log_file = base / "crash.log"
        log_file.write_text(exc_text, encoding="utf-8")
        return log_file
    except Exception:
        return None


def _configure_opengl_surface() -> None:
    fmt = QSurfaceFormat()
    fmt.setVersion(3, 3)
    fmt.setProfile(QSurfaceFormat.OpenGLContextProfile.CoreProfile)
    fmt.setRenderableType(QSurfaceFormat.RenderableType.OpenGL)
    fmt.setDepthBufferSize(24)
    fmt.setSwapBehavior(QSurfaceFormat.SwapBehavior.DoubleBuffer)
    fmt.setSwapInterval(1)
    QSurfaceFormat.setDefaultFormat(fmt)


def main(argv: list[str] | None = None) -> int:
    _ensure_std_streams()
    parser = argparse.ArgumentParser(description="TextureForge GPU PBR & Procedural Studio")
    parser.add_argument(
        "--cpu-fallback",
        action="store_true",
        help="Force NumPy/OpenCV CPU fallback backend instead of OpenGL 3.3+",
    )
    args, qt_args = parser.parse_known_args(argv)

    _configure_opengl_surface()
    app = QApplication([sys.argv[0], *qt_args])
    app.setApplicationName(APP_NAME)
    app.setStyle("Fusion")
    app.setStyleSheet(DARK_STYLESHEET)

    icon_path = resolve_asset("textureforge.ico")
    if icon_path is not None:
        app.setWindowIcon(QIcon(str(icon_path)))

    try:
        window = MainWindow(force_cpu=args.cpu_fallback)
        if icon_path is not None:
            window.setWindowIcon(QIcon(str(icon_path)))
        window.show()
        return app.exec()
    except Exception:
        tb = traceback.format_exc()
        log_path = _log_fatal(tb)
        msg = f"TextureForge encountered an unexpected startup error:\n\n{tb}"
        if log_path is not None:
            msg += f"\nCrash log saved to: {log_path}"
        QMessageBox.critical(None, f"{APP_NAME} Error", msg)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
