# ADR 0001: Direct3D 12 RHI, Compute-First SM 6.6, and SDK DXC

- **Status**: Accepted (M0)
- **Context**: Porting TextureForge from Python/ModernGL to native C++20 requires deterministic 4K/8K throughput, explicit GPU memory/lifetime control, headless CI verification without physical GPUs, and offline HLSL SM 6.6 shader compilation.
- **Decision**:
  1. Build a thin, custom D3D12 RHI (`src/rhi/`) with 3 frames in flight, fence-based retirement, explicit resource states, and `--warp` headless WARP adapter support.
  2. Implement all image filters, procedural generators, and channel packing as **HLSL SM 6.6 compute shaders** (`RWTexture2D<float4>` backed by `DXGI_FORMAT_R16G16B16A16_FLOAT`).
  3. Use the **Windows 10/11 SDK `dxc.exe`** (`10.0.26100.0`) directly in CMake (`cmake/DxcShaders.cmake`) with `-MD -MF` dependency tracking rather than building LLVM/DXC from source inside `vcpkg`.
  4. Use a small value-type `core::Result<T>` under strict `/std:c++20` instead of `std::expected` (C++23) or exceptions across module boundaries.
- **Consequences**: Zero runtime shader compilation hitches, clean static `/MT` distribution, ~60-minute faster cold builds by skipping source-built LLVM, and identical shader binaries across hardware GPUs and WARP CI runners.
