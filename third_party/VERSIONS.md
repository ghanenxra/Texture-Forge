# Pinned Third-Party Dependencies

All third-party code under `third_party/` is pinned by commit SHA and exposed to first-party C17 code solely via C headers.

| Library | Upstream Repository | Branch / Pin | Commit SHA | License | Language | Role |
|---|---|---|---|---|---|---|
| `cimgui` | https://github.com/cimgui/cimgui | `docking_inter` | `dd1064ede97f3285e048fd857000dbb09b2a418d` | MIT | C++ wrapper exposing C ABI | C bindings for Dear ImGui docking |
| `imgui` | https://github.com/ocornut/imgui | `docking` (submodule of `cimgui`) | `144727fad6ded3055d388dadc4072c9c25ee1891` | MIT | C++ (isolated in `tf_cimgui`) | Dockable workstation UI + Win32/DX12 backends |
| `utest.h` | https://github.com/sheredom/utest.h | `master` | `5710fc544c70ca10b465e688057799ea32750222` | Unlicense | Pure C | Unit and headless D3D12 WARP tests |
| `stb` (`stb_image.h`, `stb_image_write.h`) | https://github.com/nothings/stb | `master` | `21866938dc8288aec83f31bb02e655a0d3847cd7` | MIT / Public Domain | Pure C | PNG8/TGA/JPG encode & image load (M6) |
| `lodepng` (`lodepng.c`, `lodepng.h`) | https://github.com/lvandeve/lodepng | `master` (C89 `.c` mode) | `95678a980e3f3d5633fa4a58a8d3e7b3854d64ee` | Zlib | Pure C89 | 16-bit PNG decode/encode (M6) |
| `cgltf` (`cgltf.h`) | https://github.com/jkuhlmann/cgltf | `master` | `85cd62382dfea638278962690cf515023f33ed00` | MIT | Pure C99 | glTF 2.0 / GLB mesh import (M5) |
| `fast_obj` (`fast_obj.h`) | https://github.com/thisistherk/fast_obj | `master` | `d620667f10a548dee94dbc8c144bb22f79162176` | MIT | Pure C | Wavefront `.obj` mesh import (M5) |
| `cJSON` (`cJSON.c`, `cJSON.h`) | https://github.com/DaveGamble/cJSON | `master` | `6d9f2443ab071f86e5d9b43025a40929ec41c46c` | MIT | Pure ANSI C | Project/preset JSON parsing (M7) |

- Optional `Assimp` C API (`cimport.h`) and `bc7enc` CPU fallback (`b9438627eef73a1157e84201b6fa6eb2ffd6d9f0` when added behind C wrapper) are deferred cleanly to M5/M6.
- `DirectX-Headers` (`1.621.0`) is managed via `vcpkg.json` where available.
