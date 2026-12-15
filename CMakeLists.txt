cmake_minimum_required(VERSION 3.28)

cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(TextureForge VERSION 0.1.0 LANGUAGES CXX)

option(TF_BUILD_TESTS "Build Catch2 test suite" ON)
option(TF_ENABLE_ASAN "Enable AddressSanitizer on MSVC" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(DxcShaders)

find_package(directx-headers CONFIG REQUIRED)
find_package(directxtex CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)

set(TF_SHADER_SOURCES
    shaders/m0_clear.hlsl
)
tf_add_hlsl_shaders(tf_shaders
    OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders"
    SHADERS ${TF_SHADER_SOURCES}
)

# ----------------------------------------------------------------------------
# Strict Layered Architecture: lower layers never depend on higher ones
# ----------------------------------------------------------------------------

# Layer 0: Core
add_library(tf_core STATIC
    src/core/Log.cpp
    src/core/Hash.cpp
)
target_include_directories(tf_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(tf_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_link_libraries(tf_core PUBLIC spdlog::spdlog)
tf_apply_project_options(tf_core)

# Layer 1: Platform (Win32, DPI, WM_POINTER, Timer)
add_library(tf_platform STATIC
    src/platform/Win32Window.cpp
    src/platform/HighResTimer.cpp
)
target_include_directories(tf_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_platform PUBLIC tf_core user32)
tf_apply_project_options(tf_platform)

# Layer 2: RHI (D3D12 Device, Queues, Swapchain, Descriptors, Barriers, Fences, WARP)
add_library(tf_rhi STATIC
    src/rhi/D3D12Context.cpp
    src/rhi/DescriptorHeap.cpp
)
target_include_directories(tf_rhi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_rhi PUBLIC
    tf_core
    tf_platform
    Microsoft::DirectX-Headers
    Microsoft::DirectX-Guids
    d3d12
    dxgi
    dxguid
)
tf_apply_project_options(tf_rhi)

# Layer 3: GPU Compute/Graphics Passes
add_library(tf_gpu STATIC
    src/gpu/ClearPass.cpp
)
target_include_directories(tf_gpu PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_gpu PUBLIC tf_rhi)
add_dependencies(tf_gpu tf_shaders)
tf_apply_project_options(tf_gpu)

# Layer 4: Texture-Graph Runtime (stubbed for M2+)
add_library(tf_gfx STATIC
    src/gfx/TextureGraph.cpp
)
target_include_directories(tf_gfx PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_gfx PUBLIC tf_gpu nlohmann_json::nlohmann_json)
tf_apply_project_options(tf_gfx)

# Layer 4: Scene / 3D Preview (stubbed for M5+)
add_library(tf_scene STATIC
    src/scene/PbrScene.cpp
)
target_include_directories(tf_scene PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_scene PUBLIC tf_gpu)
tf_apply_project_options(tf_scene)

# Layer 4: Texture IO (DirectXTex wrappers, stubbed for M6+)
add_library(tf_io STATIC
    src/io/TextureExporter.cpp
)
target_include_directories(tf_io PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_io PUBLIC tf_rhi Microsoft::DirectXTex)
tf_apply_project_options(tf_io)

# Layer 5: Dear ImGui Workstation UI
add_library(tf_ui STATIC
    src/ui/ImGuiLayer.cpp
)
target_include_directories(tf_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_ui PUBLIC tf_rhi tf_gfx tf_scene imgui::imgui)
tf_apply_project_options(tf_ui)

# Layer 6: Application Host
add_library(tf_app STATIC
    src/app/Application.cpp
)
target_include_directories(tf_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(tf_app PUBLIC tf_platform tf_rhi tf_gpu tf_gfx tf_scene tf_io tf_ui shell32)
tf_apply_project_options(tf_app)

# Native Windows Executable (no console window; DPI-aware v2 manifest)
add_executable(TextureForge WIN32
    src/app/main.cpp
    src/platform/app.manifest
)
target_link_libraries(TextureForge PRIVATE tf_app)
add_dependencies(TextureForge tf_shaders)
tf_apply_project_options(TextureForge)

# Headless Catch2 + WARP Test Suite
if(TF_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 3 CONFIG REQUIRED)
    include(Catch)

    add_executable(textureforge_tests
        tests/test_core.cpp
        tests/test_rhi_m0.cpp
    )
    target_link_libraries(textureforge_tests PRIVATE
        tf_core
        tf_rhi
        tf_gpu
        Catch2::Catch2WithMain
    )
    target_compile_definitions(textureforge_tests PRIVATE
        TF_SHADER_BUILD_DIR="${CMAKE_CURRENT_BINARY_DIR}/shaders"
    )
    add_dependencies(textureforge_tests tf_shaders)
    tf_apply_project_options(textureforge_tests)
    catch_discover_tests(textureforge_tests)
endif()

# Packaging (CPack ZIP)
install(TARGETS TextureForge RUNTIME DESTINATION .)
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shaders/" DESTINATION shaders FILES_MATCHING PATTERN "*.cso")
set(CPACK_PACKAGE_NAME "TextureForge")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_GENERATOR "ZIP")
include(CPack)
