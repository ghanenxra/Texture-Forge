# TextureForge

[![Python](https://img.shields.io/badge/Python-3.10%20--%203.12-3776AB?logo=python&logoColor=white)](https://www.python.org/)
[![PySide6](https://img.shields.io/badge/GUI-PySide6%20(Qt6)-41CD52?logo=qt&logoColor=white)](https://doc.qt.io/qtforpython-6/)
[![ModernGL](https://img.shields.io/badge/GPU-ModernGL%20%2B%20GLSL%203.30-5586A4?logo=opengl&logoColor=white)](https://moderngl.readthedocs.io/)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6?logo=windows&logoColor=white)](https://github.com/kkktj/Texture-Forge)

A GPU-accelerated, dark-themed Windows desktop studio for real-time **PBR texture map generation**, **100% seamless tileable procedural textures**, **alpha masking**, and **RGBA channel packing** — powered by **PySide6** and **ModernGL (OpenGL 3.3+ GLSL shaders)**.

---

## Repository Info

| Field | Details |
| :--- | :--- |
| **Project** | TextureForge (`v1.0.0`) |
| **Maintainer** | [@kkktj](https://github.com/kkktj) |
| **Target OS** | Windows 10 / 11 (64-bit) |
| **Execution Backends** | GPU (`OpenGL 3.3+ / ModernGL` primary) + Automatic CPU Fallback (`NumPy + OpenCV`) |
| **Distribution** | Source (`main.py`) & Standalone `--noconsole` Executable (`TextureForge.spec`) |
| **Test Suite** | `21` automated tests in [`tests/test_textureforge.py`](tests/test_textureforge.py) |

---

## Tech Stack

| Layer | Technology | Role in TextureForge |
| :--- | :--- | :--- |
| **Language** | Python `3.12` | Application core, state dataclasses, pipeline orchestration |
| **Desktop UI** | `PySide6` (Qt 6, Fusion Dark QSS) | Windowing, custom sliders, drag-and-drop, `QOpenGLWidget` hosting |
| **GPU Rendering** | `ModernGL` + `glcontext` (WGL) | OpenGL 3.3 Core offscreen `RGBA16` FBO pipeline & live viewport |
| **Shaders** | GLSL `#version 330 core` (13 shaders) | Sobel normals, HBAO, separable Gaussian blur, 4D Simplex/Perlin/Voronoi, GGX PBR sphere |
| **CPU Fallback & Math** | `NumPy` + `OpenCV` (`cv2`) | Full software fallback when OpenGL 3.3+ is unavailable; image I/O & 16-bit PNG encoding |
| **Image Export** | `Pillow` (`PIL`) + `ThreadPoolExecutor` | Multi-threaded batch export to 8-bit/16-bit PNG, TGA, and JPG |
| **Packaging** | `PyInstaller` | Standalone `--noconsole` Windows executable (`TextureForge.exe`) |
| **Testing** | `pytest` | Shader math, seamlessness, 4K GPU speed, CPU fallback, and GUI smoke tests |

---

## Architecture Overview

```mermaid
flowchart LR
    A["Input Mode<br/>• Image-to-PBR (PNG/JPG/WEBP)<br/>• Procedural GLSL (Seamless)<br/>• Channel Packer"] --> B{"OpenGL 3.3+<br/>Available?"}
    B -- Yes --> C["GPUBackend (ModernGL)<br/>RGBA16 Offscreen FBOs<br/>~1.5 ms @ 1K • ~50 ms @ 4K"]
    B -- No / --cpu-fallback --> D["CPUBackend<br/>Vectorized NumPy + OpenCV"]
    C --> E["Live Interactive Viewport<br/>• 2D Zoom / Pan / Tiling / Split<br/>• 3D GGX PBR Sphere Preview"]
    D --> E
    C --> F["Batch & Single Export<br/>1K / 2K / 4K<br/>PNG 8/16-bit • TGA • JPG"]
    D --> F
```

---

## Features

### 1. GPU Acceleration Architecture
- **All-GPU Shader Pipeline**: Image adjustments, separable Gaussian blur/sharpen, 3×3 Sobel normals, height-based horizon Ambient Occlusion (AO), procedural synthesis, alpha composition, and channel packing run inside ModernGL offscreen FBOs (`RGBA16` normalized precision).
- **60 FPS Viewport & Sub-Second 4K Rendering**: Interactive scrubbing updates at ~1–2 ms at 1024px preview quality, while offscreen `4096×4096` FBO generation runs in ~41–55 ms on discrete GPUs.
- **Automatic CPU Fallback**: Falls back to `CPUBackend` (`NumPy + OpenCV`) if OpenGL 3.3+ initialization fails (or test explicitly with `--cpu-fallback`).

### 2. Input Modes & Tools
- **Mode A — Image-to-PBR Converter**:
  - Drag-and-drop or browse `PNG`, `JPG`, `WEBP`, `TGA`, `BMP`, or `TIFF` files onto the window or dropzone.
  - **Albedo / Base Color**: Brightness, Contrast, Saturation, and Hue Shift.
  - **Normal Map**: GPU 3×3 Sobel filter on processed height luminance with Strength slider and **Invert Y** toggle (DirectX `-Y` vs OpenGL `+Y`).
  - **Roughness Map**: Luminance inversion, Brightness, Contrast, and Levels (`Min`, `Max`, `Gamma`).
  - **Height / Displacement Map**: Luminance depth extraction with Invert, Contrast, Brightness, separable GPU Gaussian Blur, and Unsharp Sharpen.
  - **Ambient Occlusion (AO)**: Seamless height-based Horizon AO shader (12 directions × 8 steps with 4×4 periodic Bayer dithering).
- **Mode B — Procedural Texture Generator (100% Seamless Tileable GLSL)**:
  - **Voronoi**: `F1`, `F2`, `F2 - F1 (Crackle)`, `Distance to Edge`, and `Smooth Voronoi` with Scale, Randomness/Jitter, Seed, and periodic Distortion.
  - **Noise**: `fBm (Perlin)`, `Perlin`, and `Simplex` (4D Clifford-torus seamless mapping) with Scale, Octaves, Lacunarity, Gain, Seed, and Distortion.
  - **Cellular / Brick / Hexagonal Grid**: 100% tileable patterns with mortar, bevel, even-row brick stagger, seed, and surface variation.
  - Customizable Albedo palette plus real-time derived Normal, Roughness, Height, and AO maps.
- **Alpha Channel Tool**:
  - Apply an Alpha channel to `Albedo`, `Height`, `Roughness`, `AO`, or `Normal` via **Solid Opacity**, **Luminance Threshold** (with softness), or an **Uploaded Mask Image** (+ Invert).
- **Mode C — Channel Packer**:
  - Pack any generated PBR map, constant value, or custom uploaded image (`Lum / R / G / B / A`) into **R, G, B, A** channels with per-channel inversion and presets (`ORM (UE)`, `ARM (Unity/Godot)`, `Mask (HDRP)`, `Albedo + Rough`).

### 3. Interactive Viewport & Export
- **2D Canvas**: Cursor-centered Zoom, Pan, Seamless Tiling Check (`1×1`, `2×2`, `3×3`), Alpha checkerboard, channel isolator (`RGBA / R / G / B / A`), and draggable **Split Before/After** slider.
- **3D PBR Sphere Preview**: Cook-Torrance GGX PBR shader with vertex height displacement, TBN normal mapping, metallic & displacement sliders, orbit camera, and orbitable directional studio light (`Shift+Drag` or `Right-Drag`).
- **Export**: `1K (1024×1024)`, `2K (2048×2048)`, `4K (4096×4096)` offscreen FBO rendering to `PNG (8-bit)`, `PNG (16-bit)`, `TGA`, and `JPG`, plus batch **Export All Maps** (`_Albedo`, `_Normal`, `_Roughness`, `_Height`, `_AO`).

---

## Project Structure

```text
TextureForge/
├── main.py                        # Desktop entry point & OpenGL 3.3 Core setup
├── requirements.txt               # Core runtime dependencies
├── TextureForge.spec              # PyInstaller --noconsole Windows build spec
├── textureforge/
│   ├── params.py                  # Typed dataclasses & parameter enums
│   ├── assets/textureforge.ico    # Multi-resolution application icon
│   ├── shaders/                   # 13 GLSL 3.30 Core vertex & fragment shaders
│   ├── engine/
│   │   ├── base.py                # Backend abstraction & sample generator
│   │   ├── gpu_backend.py         # ModernGL offscreen FBO pipeline
│   │   ├── cpu_backend.py         # NumPy + OpenCV fallback backend
│   │   └── export.py              # Multi-format & batch 8/16-bit exporter
│   └── ui/
│       ├── theme.py               # Dark workstation QSS theme
│       ├── widgets.py             # Sliders, drop zones, color swatches, sections
│       ├── viewport.py            # QOpenGLWidget + CPU software viewport
│       ├── panels.py              # Mode A/B/C tabs, Alpha panel, Export bar
│       └── main_window.py         # Studio layout & shortcuts
└── tests/
    └── test_textureforge.py       # Automated GPU, CPU, seamlessness, export & GUI tests
```

---

## Setup & Usage (Windows)

1. **Prerequisites**:
   - Python `3.10` – `3.12` (64-bit)
   - GPU drivers supporting OpenGL 3.3+ (NVIDIA, AMD, or Intel UHD/Iris)

2. **Create a virtual environment & install dependencies**:
   ```powershell
   python -m venv .venv
   .\.venv\Scripts\Activate.ps1
   pip install -r requirements.txt
   ```

3. **Run the app**:
   ```powershell
   python main.py
   ```
   To force the NumPy/OpenCV CPU fallback path:
   ```powershell
   python main.py --cpu-fallback
   ```

4. **Run automated tests**:
   ```powershell
   pip install pytest
   pytest -v tests/test_textureforge.py
   ```

## Packaging Standalone Windows `.exe`
Build a single self-contained `--noconsole` executable (`dist\TextureForge.exe`) with all GLSL shaders and assets bundled:
```powershell
pip install pyinstaller
pyinstaller --clean --noconfirm TextureForge.spec
```

## Keyboard Shortcuts
- `1` – `7`: Inspect map (`Albedo`, `Normal`, `Roughness`, `Height`, `AO`, `Alpha`, `Packed`)
- `V`: Toggle 2D / 3D PBR Sphere preview
- `R`: Reset viewport camera / zoom / pan
- `Double-click slider`: Reset slider to default value
