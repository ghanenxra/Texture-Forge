# TextureForge Feature Verification Map

| Feature | Entry Point / Surface | Primary Proof |
| :--- | :--- | :--- |
| [Image-to-PBR Converter](image-to-pbr.md) | Tab `Image to PBR` + Viewport DropZone | `test_gpu_normal_sobel_opengl_vs_directx`, `test_gpu_ao_crevice_darker_than_peak`, `test_albedo_height_roughness_controls` |
| [Seamless Procedural Generator](procedural-textures.md) | Tab `Procedural` + 3D Sphere / Tile `2×2` | `test_procedural_patterns_seamless_and_non_empty` (12 cases) |
| [Alpha & Channel Packer](alpha-and-channel-packer.md) | `Alpha Channel Tool` + Tab `Channel Packer` | `test_alpha_channel_modes`, `test_channel_packer_orm_and_custom_image` |
| [4K GPU FBO & Batch Export](export-4k.md) | Bottom `ExportBar` (`1K / 2K / 4K`, `PNG/TGA/JPG`) | `test_gpu_4k_performance_and_batch_export`, `test_gui_smoke_gpu_and_cpu_fallback` |
