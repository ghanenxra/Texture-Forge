# 4K Offscreen GPU Rendering & Batch Export

## Sub-features
- Resolution selector: `1K (1024×1024)`, `2K (2048×2048)`, `4K (4096×4096)`
- Format selector: `PNG (8-bit)`, `PNG (16-bit)`, `TGA`, `JPG`
- Single-map export (`Export Current Map`) and batch `Export All Maps` (`_Albedo`, `_Normal`, `_Roughness`, `_Height`, `_AO`)

## How to get to it (user POV)
Configure `Export Res`, `Format`, and `Prefix` in the bottom `ExportBar` -> click `Export All Maps` -> choose output folder.

## Driving it with pytest / Qt
Run `export_all_maps(backend, state, dir, prefix, 4096, fmt)` (wrapped in `backend_context()` when running inside `MainWindow`). Verify `render_ms < 1000.0`, 5 output files created, and 16-bit PNG reloads as `uint16`.

## Gotchas
- On Windows Unicode paths, always use `cv2.imencode` + `Path.write_bytes` instead of `cv2.imwrite`.
