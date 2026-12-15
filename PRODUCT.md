# Product Definition — TextureForge

## Target Users & Domain
3D environment artists, technical artists, material designers, and indie game developers on Windows who need rapid, offline PBR texture extraction from photographs and seamless procedural material authoring.

## Core Jobs to Be Done
1. **Image-to-PBR Conversion**: Drop any `PNG`, `JPG`, `WEBP`, `TGA`, `BMP`, or `TIFF` texture and adjust **Albedo**, **Height/Displacement**, **Normal** (OpenGL `+Y` / DirectX `-Y`), **Roughness**, and **Horizon AO** in real time on the GPU.
2. **Seamless Procedural Authoring**: Generate 100% tileable **Voronoi**, **Noise (`fBm` / `Perlin` / `Simplex`)**, **Cellular**, **Brick**, and **Hexagonal Grid** materials with automatically derived PBR maps.
3. **Alpha Masking & Channel Packing**: Author custom alpha channels (`Solid`, `Luminance Threshold`, `Mask Image`) and pack **R/G/B/A** maps (`ORM`, `ARM`, `HDRP Mask`, or custom images) in one tool.
4. **Live Inspection & High-Res Export**: Inspect maps in 2D (`Zoom`, `Pan`, `1x1`/`2x2`/`3x3` seamless tiling, draggable `Split Before/After`) or on a **3D Cook-Torrance GGX PBR Sphere**, then export `1K / 2K / 4K` maps in `PNG (8-bit / 16-bit)`, `TGA`, or `JPG`.

## Non-Negotiable Product Constraints
- **GPU-First, Zero-Failure Fallback**: Run all filtering, Sobel, AO, and procedural math in OpenGL 3.3+ ModernGL FBO shaders; fall back cleanly to NumPy/OpenCV CPU processing only if OpenGL 3.3+ initialization fails.
- **Responsive Operate Mode**: Viewport scrubbing at ~60 FPS (`1024px` preview default) and `< 1s` offscreen 4K FBO generation.
- **Local & Self-Contained**: Works completely offline with no cloud dependency, packaged cleanly as both Python source and standalone `--noconsole` `TextureForge.exe`.
