# HLSL Shader Model 6.6 Catalog

All shaders target `cs_6_6` compiled with `-E main -Zpr` and shared ABI headers in `shaders/shared/`.

| Shader | ABI Header | Threadgroup | Bindings | Purpose | Milestone |
|---|---|---|---|---|---|
| `shaders/m0_clear.hlsl` | `shaders/shared/m0_clear_abi.h` | `[8, 8, 1]` | `b0` (32B root constants), `u0` (`RWTexture2D<float4>`) | M0 C/HLSL ABI proof & deterministic PCG hash fill | **M0** (Shipped & Reflected) |
| `albedo.hlsl` | Planned | `[8, 8, 1]` | `t0`, `b0`, `u0` | Linear HSV shift + brightness/contrast | M2 |
| `height.hlsl` | Planned | `[8, 8, 1]` | `t0`, `b0`, `u0` | Luminance height extraction + curve/levels | M2 |
| `gaussian_blur_h/v.hlsl` | Planned | `[16, 16, 1]` / TGSM | `t0`, `b0`, `u0` | Separable groupshared tiled blur (radius <= 64) | M2 |
| `sharpen.hlsl` | Planned | `[8, 8, 1]` | `t0`, `t1`, `b0`, `u0` | Unsharp mask | M2 |
| `normal_sobel.hlsl` | Planned | `[16, 16, 1]` | `t0`, `b0`, `u0` | Wrap-around 3x3 Sobel normal (+Y OpenGL / -Y DirectX) | M3 |
| `horizon_ao.hlsl` | Planned | `[16, 16, 1]` | `t0`, `b0`, `u0` | Height horizon-based ambient occlusion | M3 |
| `channel_pack.hlsl` | Planned | `[8, 8, 1]` | `t0..t3`, `b0`, `u0` | Configurable RGBA packing + per-channel invert | M3 |
| `alpha_compose.hlsl` | Planned | `[8, 8, 1]` | `t0`, `t1`, `b0`, `u0` | Layer blend modes + alpha mask compositor | M3 |
| `proc_*.hlsl` | Planned | `[8, 8, 1]` | `b0`, `u0` | Seamless Voronoi, 4D Simplex, Perlin, Cellular, Brick, Hex | M4 |
