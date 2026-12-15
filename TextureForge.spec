# -*- mode: python ; coding: utf-8 -*-
"""PyInstaller spec for standalone no-console Windows TextureForge.exe."""

from PyInstaller.utils.hooks import collect_all

moderngl_datas, moderngl_bins, moderngl_hidden = collect_all("moderngl")
glctx_datas, glctx_bins, glctx_hidden = collect_all("glcontext")

datas = [
    ("textureforge/shaders/*.vert", "textureforge/shaders"),
    ("textureforge/shaders/*.frag", "textureforge/shaders"),
    ("textureforge/assets/*.ico", "textureforge/assets"),
    *moderngl_datas,
    *glctx_datas,
]

binaries = [
    *moderngl_bins,
    *glctx_bins,
]

hiddenimports = [
    "glcontext.wgl",
    "moderngl",
    "PIL.Image",
    "PIL.TgaImagePlugin",
    "PIL.PngImagePlugin",
    "PIL.JpegImagePlugin",
    "PIL.WebPImagePlugin",
    "cv2",
    *moderngl_hidden,
    *glctx_hidden,
]

excludes = [
    "PySide6.QtWebEngineCore",
    "PySide6.QtWebEngineWidgets",
    "PySide6.QtWebEngineQuick",
    "PySide6.QtWebChannel",
    "PySide6.QtPdf",
    "PySide6.QtPdfWidgets",
    "PySide6.QtMultimedia",
    "PySide6.QtMultimediaWidgets",
    "PySide6.Qt3DCore",
    "PySide6.Qt3DRender",
    "PySide6.Qt3DInput",
    "PySide6.Qt3DLogic",
    "PySide6.Qt3DAnimation",
    "PySide6.Qt3DExtras",
    "PySide6.QtCharts",
    "PySide6.QtDataVisualization",
    "PySide6.QtGraphs",
    "PySide6.QtQuick",
    "PySide6.QtQuickWidgets",
    "PySide6.QtQml",
    "PySide6.QtSql",
    "PySide6.QtTest",
    "PySide6.QtBluetooth",
    "PySide6.QtNfc",
    "PySide6.QtPositioning",
    "PySide6.QtSensors",
    "PySide6.QtSerialPort",
    "PySide6.QtSpatialAudio",
    "PySide6.QtTextToSpeech",
    "tkinter",
    "pytest",
]

a = Analysis(
    ["main.py"],
    pathex=[],
    binaries=binaries,
    datas=datas,
    hiddenimports=hiddenimports,
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=excludes,
    noarchive=False,
    optimize=0,
)

pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name="TextureForge",
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    upx_exclude=[],
    runtime_tmpdir=None,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon="textureforge/assets/textureforge.ico",
)
