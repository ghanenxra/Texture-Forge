# Image-to-PBR Converter

## Sub-features
- Drag-and-drop / browse PNG, JPG, WEBP, TGA, BMP, TIFF
- Albedo adjustments (Brightness, Contrast, Saturation, Hue Shift)
- Height extraction (Invert, Contrast, Brightness, GPU Gaussian Blur, Sharpen)
- Sobel Normal map (`Strength`, `Invert Y` DirectX `-Y` vs OpenGL `+Y`)
- Roughness map (Invert Luminance, Brightness, Contrast, Levels Min/Max/Gamma)
- Height-based Horizon AO (`Radius`, `Strength`, `Bias`, `Height Scale`)

## How to get to it (user POV)
Open TextureForge -> select `Image to PBR` tab (default) -> drop an image onto the viewport or `DropZoneWidget` -> inspect maps via top `MapPill` buttons (`1`–`5`).

## Driving it with pytest / Qt
Drop a centered Gaussian bump image via `win._load_source_image(path)` or `backend.set_source_image(arr)` and inspect `read_map(MapType.NORMAL / HEIGHT / ROUGHNESS / AO / ALBEDO)`.

## Gotchas
- `QOpenGLWidget` requires `with viewport.backend_context():` (`makeCurrent()` / `doneCurrent()`) whenever uploading textures or reading FBOs outside `paintGL()`.
