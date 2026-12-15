# Performance & Quality Budgets

## Target Quality Bars (Parity Gate v0.1.0)
| Metric | Budget | Enforcement |
|---|---|---|
| Single 4K compute pass (`blur`, `normal`, `ao`) | **< 1.5 ms** (mid-range GPU @ 4096x4096) | `[perf]` D3D12 timestamp test (M6) |
| Default full 4K PBR pipeline | **< 8.0 ms** total | `[perf]` D3D12 timestamp test (M6) |
| Interactive viewport frame rate (slider drag) | **>= 60 FPS** (half-res interactive, full-res settle) | App frame timer overlay (M2+) |
| Procedural tiling seam delta (2x2 boundary) | **<= 1/255** per linear channel | Seamless boundary test (M4) |
| GPU vs C17 Reference / Golden WARP PSNR | **>= 60 dB** | Golden & CPU-twin tests (M2–M4) |
| Export 4K 16-bit PNG (`lodepng` + `tf_job_sys`) | **< 1.5 s** on 8 cores (excluding GPU readback) | Async export benchmark (M6) |
| Heap & DXGI leaks | **0 leaked allocs / 0 live DXGI objects** | `tf_mem_report_leaks()` + `IDXGIDebug` |
| Static analysis & sanitizer gates | **0 `/analyze` warnings, 0 ASan/UBSan faults** | CI (`windows-debug`, `windows-asan`, `windows-clangcl`) |

## M0 Measured Baseline
- Host test suite (`textureforge_tests.exe`, MSVC RelWithDebInfo + WARP):
  - `rhi.embedded_bin2c_and_dxc_reflection_match_c_abi`: **~3.0 ms**
  - `rhi.c_abi_struct_return_wrappers_on_warp`: **~15.7 ms** (includes WARP device create)
  - `rhi.warp_clear_pass_roundtrip_matches_c_hash_reference`: **~7.3 ms** (includes WARP device create + dispatch + readback)
  - Full `textureforge_c17_suite` (10 tests): **0.09–0.15 sec** total wall time, **0 leaked allocations**.
