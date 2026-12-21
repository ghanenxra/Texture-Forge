# Test Parity Matrix (Python -> Pure C17 / Headless D3D12 WARP)

| # | Legacy Python Test Intent | C17 `utest.h` Test Case | Status |
|---|---|---|---|
| 1 | Default parameter creation & clamping bounds | `core.checked_overflow_arithmetic` + `rhi.embedded_bin2c...` | Partial (M0) / M2 |
| 2 | CPU fallback Albedo HSV/Brightness/Contrast parity | `shaders.albedo_vs_cpu_ref` | Scheduled (M2) |
| 3 | CPU fallback Height extraction & Blur/Sharpen parity | `shaders.height_blur_sharpen_vs_cpu_ref` | Scheduled (M2) |
| 4 | Sobel Normal Map OpenGL (+Y) vs DirectX (-Y) conventions | `shaders.normal_conventions` | Scheduled (M3) |
| 5 | Normal Map wrap-around edge continuity | `shaders.normal_wrap_edges` | Scheduled (M3) |
| 6 | Height Horizon AO occlusion accuracy | `shaders.horizon_ao_vs_cpu_ref` | Scheduled (M3) |
| 7 | Procedural Voronoi F1/F2/F2-F1 seamless tiling | `seamless.voronoi_2x2_tile` | Scheduled (M4) |
| 8 | Procedural 4D Simplex / Periodic Perlin seamless tiling | `seamless.noise_2x2_tile` | Scheduled (M4) |
| 9 | Procedural Cellular / Brick / Hex seamless tiling | `seamless.patterns_2x2_tile` | Scheduled (M4) |
| 10 | Procedural auto-derived PBR map chain | `gfx.procedural_derived_chain` | Scheduled (M4) |
| 11 | Alpha mask attachment (upload/luminance/solid opacity) | `shaders.alpha_compositor` | Scheduled (M3) |
| 12 | Channel Packer custom R/G/B/A ORM packing + invert | `shaders.channel_packer_orm` | Scheduled (M3) |
| 13 | 8-bit PNG export & readback round-trip | `export.png8_roundtrip` | Scheduled (M6) |
| 14 | 16-bit PNG (`lodepng`) export precision round-trip | `export.png16_roundtrip` | Scheduled (M6) |
| 15 | TGA & JPG export formats | `export.tga_jpg_roundtrip` | Scheduled (M6) |
| 16 | Export resolution scaling (1K / 2K / 4K offscreen FBO) | `export.offscreen_4k` | Scheduled (M6) |
| 17 | Batch "Export All Maps" suffixes (`_Albedo`, etc.) | `export.batch_naming` | Scheduled (M6) |
| 18 | Software fallback matches hardware output | `rhi.warp_clear_pass_roundtrip_matches_c_hash_reference` (M0 proof; full in M2–M6) | M0 Active |
| 19 | OpenGL/D3D12 shader load/compile/reflection validity | `rhi.embedded_bin2c_and_dxc_reflection_match_c_abi` | **Done (M0)** |
| 20 | 3D PBR lighting shader & camera state sanity | `scene.pbr_ibl_sanity` | Scheduled (M5) |
| 21 | Deterministic hashing & allocator/ABI safety checks | `core.deterministic_hash_and_crc32`, `core.allocators_arena_pool_freelist`, `rhi.c_abi_struct_return_wrappers_on_warp`, `core.simd_math_row_major_and_dispatch`, `core.mpmc_job_system_executes_all_jobs` | **Done (M0)** |
| 22 | Configurable CPU UV-sphere mesh counts, normals, and index bounds | `scene.configurable_uv_sphere_mesh` | **Done (M0)** |
