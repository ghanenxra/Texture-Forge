---
name: verify-textureforge
description: "Verification harness for TextureForge (PySide6 + ModernGL desktop PBR studio): run doctor checks, drive Image-to-PBR, Procedural, Alpha/Channel Packer, 3D Sphere, and 4K offscreen FBO export end-to-end with visual screenshot & output file verification."
---

# Verify TextureForge

Repo-local verification skill generated per `create-verification-skill`. Drives the real TextureForge application (both GPU OpenGL 3.3+ and `--cpu-fallback` paths) and checks generated map precision, seamlessness, UI rendering, and standalone `TextureForge.exe` launch.

## 1. Doctor Check (Read-Only)

Run before driving any test or UI capture:

```powershell
.\.venv\Scripts\python.exe -c "import moderngl, PySide6, cv2, PIL, numpy; ctx = moderngl.create_standalone_context(require=330); print('GL:', ctx.version_code, ctx.info['GL_RENDERER']); ctx.release()"
```

Expected: `GL: 330 ...` (or higher) with zero import errors. If no OpenGL 3.3+ device is present, run the app with `--cpu-fallback`.

## 2. Launch & Teardown

- **Source Desktop UI**: `.\.venv\Scripts\python.exe main.py`
- **CPU Fallback UI**: `.\.venv\Scripts\python.exe main.py --cpu-fallback`
- **Standalone Executable**: `.\dist\TextureForge.exe`
- **Teardown**: Close via `win.close()` in automated Qt checks or `$proc.CloseMainWindow()` on launched processes (kill only the PID you started).

## 3. Drive & Evidence

1. **Automated Full Pipeline & UI Smoke Suite**:
   ```powershell
   .\.venv\Scripts\python.exe -m pytest -v tests/test_textureforge.py
   ```
   Verifies Sobel OpenGL (`+Y`) vs DirectX (`-Y`), Horizon AO, 12 procedural seamless tiling combinations, Alpha modes, ORM Channel Packing, 4K GPU pipeline latency (`< 1000 ms`), 8/16-bit PNG + TGA + JPG exports, and `MainWindow` in both GPU and `--cpu-fallback` modes.

2. **Visual UI Verification Capture**:
   Capture `MainWindow` in 2D (`Image to PBR` + `Split Compare`) and `3D Sphere` (`Procedural`) to temporary scratch PNGs and inspect visually with `read_file` for contrast, layout edge alignment, tabular numeric readouts, and rendered OpenGL output.

3. **Executable Launch Verification**:
   Launch `dist\TextureForge.exe`, verify a visible Win32 window titled `TextureForge 1.0.0` appears with no `%LOCALAPPDATA%\TextureForge\crash.log` and no console window, then close cleanly.

## Feature Map
See [`features/README.md`](features/README.md) for per-feature verification recipes:
- [`features/image-to-pbr.md`](features/image-to-pbr.md)
- [`features/procedural-textures.md`](features/procedural-textures.md)
- [`features/alpha-and-channel-packer.md`](features/alpha-and-channel-packer.md)
- [`features/export-4k.md`](features/export-4k.md)
