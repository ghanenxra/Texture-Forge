# HLSL Shader Catalog

All shaders target **Shader Model 6.6** (`cs_6_6` compute-first, compiled offline with `dxc.exe` to `.cso`).

| Shader | Profile | Stage / Purpose | Threadgroup | CBuffer Layout | Cost Estimate (4K) | Milestone |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `shaders/common.hlsli` | Include | Constants, color math, deterministic integer PCG hashes | — | — | — | M0 |
| `shaders/m0_clear.hlsl` | `cs_6_6` | M0 pipeline smoke & test pattern compute pass | `8×8×1` | `ClearParams` (`16 B`) | `< 0.1 ms` | M0 |
| `albedo.hlsl` | `cs_6_6` | HSV shift, saturation, brightness/contrast | `8×8×1` | *Planned M2* | `< 0.5 ms` | M2 |
| `height_extract.hlsl` | `cs_6_6` | Luminance height extraction + levels | `8×8×1` | *Planned M2* | `< 0.5 ms` | M2 |
| `gaussian_blur.hlsl` | `cs_6_6` | Groupshared separable H/V blur (up to radius 64) | `64×1` / `1×64` | *Planned M2* | `< 1.5 ms` | M2 |
| `sharpen.hlsl` | `cs_6_6` | Unsharp mask sharpening | `8×8×1` | *Planned M2* | `< 0.5 ms` | M2 |
| `normal_sobel.hlsl` | `cs_6_6` | 3×3 wrap-around Sobel (`+Y` / `-Y`) | `16×16×1` | *Planned M3* | `< 0.8 ms` | M3 |
| `ao_horizon.hlsl` | `cs_6_6` | Heightfield horizon ambient occlusion | `8×8×1` | *Planned M3* | `< 1.5 ms` | M3 |
| `channel_pack.hlsl` | `cs_6_6` | RGBA channel packer with per-slot invert | `8×8×1` | *Planned M3* | `< 0.4 ms` | M3 |
| `procedural.hlsl` | `cs_6_6` | Voronoi, 4D Simplex, Perlin, Cellular, Brick, Hex | `8×8×1` | *Planned M4* | `< 1.5 ms` | M4 |
