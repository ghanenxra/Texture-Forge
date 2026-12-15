# Test Parity Map (Python -> C++20 / Catch2 WARP)

Maps all 21 tests from the original Python suite (`legacy-python:tests/test_textureforge.py`) to native Catch2 headless D3D12 WARP tests.

| Legacy Python Test | Target C++20 / Catch2 Suite | Milestone |
| :--- | :--- | :--- |
| `test_gpu_normal_sobel_opengl_vs_directx` | `[rhi][shader][normal]` Sobel `+Y` vs `-Y` on WARP vs CPU ref | M3 |
| `test_cpu_normal_sobel_matches_opengl_and_directx` | `[core][ref][normal]` CPU SIMD/scalar ref matches convention | M3 |
| `test_gpu_ao_crevice_darker_than_peak` | `[shader][ao]` Horizon AO trench occlusion vs plateau on WARP | M3 |
| `test_procedural_patterns_seamless_and_non_empty` (12 parameterized cases) | `[shader][procedural][seamless]` All Voronoi, Noise, Cellular, Brick, Hex (`<= 1/255` seam) | M4 |
| `test_alpha_channel_modes` | `[shader][alpha]` Solid, threshold, mask, invert compositing | M3 |
| `test_channel_packer_orm_and_custom_image` | `[shader][packer]` ORM + custom sub-channel packing | M3 |
| `test_gpu_4k_performance_and_batch_export` | `[perf][export]` 4K compute dispatch timing + 8/16-bit PNG/TGA/JPG round-trip | M6 |
| `test_albedo_height_roughness_controls` | `[shader][pbr]` Albedo HSV/BC, Height blur/sharpen, Roughness levels | M2 |
| `test_cpu_fallback_all_modes_and_export` | `[warp]` Headless D3D12 WARP parity across all modes | M1–M6 |
| `test_gui_smoke_gpu_and_cpu_fallback` | `[app][smoke]` Win32 + DX12 ImGui clear-screen & `--warp --smoke-frames` | M0 |
