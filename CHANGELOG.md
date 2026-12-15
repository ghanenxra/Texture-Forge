# Changelog

All notable changes to **TextureForge** (C++20 / DirectX 12 / HLSL 6.6) will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added (M0 — Scaffold, Build System & ImGui DX12 Clear-Screen)
- CMake (`>= 3.28`) + Ninja + `CMakePresets.json` (`windows-debug`, `windows-release`, `windows-relwithdebinfo`, `windows-asan`, `windows-tests`) and `vcpkg.json` manifest (`directx-headers`, `directxtex`, `imgui`, `catch2`, `nlohmann-json`, `spdlog`).
- Offline HLSL SM 6.6 DXC compiler integration (`cmake/DxcShaders.cmake`) with depfile tracking and starter `shaders/common.hlsli` + `shaders/m0_clear.hlsl`.
- Layered C++20 runtime (`core`, `platform`, `rhi`, `gpu`, `gfx`, `scene`, `io`, `ui`, `app`) with `core::Result<T>`, DPI-aware v2 Win32 window + `WM_POINTER` scaffolding, D3D12 3-frame swapchain ring + fence retirement + WARP (`--warp`) + debug layer diagnostics + DXGI live-object reporting, and Dear ImGui docking clear-screen host.
- Headless Catch2 unit & D3D12 WARP tests (`tests/test_core.cpp`, `tests/test_rhi_m0.cpp`).
- GitHub Actions Windows CI workflow (`.github/workflows/build.yml`), `tools/build.ps1`, architecture/shader/perf/test-parity docs, ADR-0001, and `.claude/skills/github-sync/SKILL.md`.

### Changed
- Replaced `std::function` (`<functional>`) callbacks in `platform::Win32Window` and `rhi::D3D12Context` with zero-allocation function pointers/templates, and codified the strict native low-level (`C++20`/`HLSL`/`Win32`/`D3D12`) rule in `CLAUDE.md` and `AGENTS.md`.
- Updated `.github/workflows/build.yml` to fetch missing vcpkg baseline commits on shallow runner images and use `actions/cache@v4` file binary caching without Node/JavaScript `github-script`.

*(Note: Previous Python 3.12 + PySide6 + ModernGL implementation `v1.0.0`–`v1.2.0` is preserved on branch `legacy-python` and tags `v1.0.0`–`v1.2.0`.)*
