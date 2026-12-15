# Performance Budgets

| Metric | Target | Enforcement | Status |
| :--- | :--- | :--- | :--- |
| Interactive Viewport Frame Time | `<= 16.6 ms` (`60+ FPS`) while dragging sliders | ImGui frame timer + live preview downscale/progressive pass | Active (M0 clear-screen) |
| Single 4K Compute Pass (`4096×4096`, `RGBA16F`) | `< 1.5 ms` on mid-range DX12 GPU | D3D12 timestamp queries + Catch2 `[perf]` | Target (enforced M2+) |
| Full Default 4K PBR Pipeline | `< 8.0 ms` | D3D12 timestamp queries + Catch2 `[perf]` | Target (enforced M3+) |
| Seamlessness Boundary Delta (`2×2` tile check) | `<= 1/255` max per-channel across seams | Headless WARP Catch2 test | Target (enforced M4) |
| Golden Image PSNR vs CPU Reference | `>= 60 dB` on WARP | Headless WARP Catch2 test | Target (enforced M2–M4) |
| 4K 16-bit PNG Export (8 CPU cores, excl. GPU readback) | `< 1.5 s` | Catch2 `[perf]` benchmark | Target (enforced M6) |
| Shutdown Leak Check | `0` live DXGI/D3D12 objects | `IDXGIDebug1::ReportLiveObjects` at shutdown | Active (M0) |
