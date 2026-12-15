cmake_minimum_required(VERSION 3.28)

project(TextureForge
    VERSION 0.1.0
    DESCRIPTION "Native C17 / Direct3D 12 / HLSL 6.6 PBR Texture Authoring Studio"
    LANGUAGES C
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(TF_BUILD_TESTS "Build Catch/utest C17 and headless D3D12 WARP tests" ON)
option(TF_ENABLE_ASAN "Enable AddressSanitizer on first-party C17 targets" OFF)
option(TF_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer on clang-cl C17 targets" OFF)
option(TF_ENABLE_ANALYZE "Enable MSVC /analyze static analysis on first-party C17 targets" OFF)
option(TF_ENABLE_ASSIMP "Enable optional Assimp C API for .fbx import (M5+)" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(DxcShaders)

find_package(directx-headers CONFIG QUIET)

# 1. Build pure C17 bin2c host tool first
add_executable(tf_bin2c tools/bin2c.c)
tf_apply_c17_options(tf_bin2c)

# 2. Isolated third-party dependencies (tf_cimgui isolates Dear ImGui C++ behind C headers)
add_subdirectory(third_party)

# 3. Compile HLSL SM 6.6 compute shaders & embed as C arrays via tf_bin2c
tf_add_compute_shaders(TF_CSO_SHADERS
    shaders/m0_clear.hlsl
)
tf_embed_shaders(tf_shaders ${TF_CSO_SHADERS})
target_include_directories(tf_shaders PUBLIC "${CMAKE_SOURCE_DIR}/shaders/shared")

# 4. Strict layered first-party C17 libraries (core -> platform -> rhi -> gpu -> gfx/scene/io -> ui -> app)
add_library(tf_core STATIC
    src/core/tf_assert.c
    src/core/tf_file.c
    src/core/tf_hash.c
    src/core/tf_job.c
    src/core/tf_log.c
    src/core/tf_math.c
    src/core/tf_mem.c
    src/core/tf_result.c
    src/core/tf_str.c
)
target_include_directories(tf_core
    PUBLIC
        "${CMAKE_SOURCE_DIR}/src"
        "${CMAKE_SOURCE_DIR}/shaders/shared"
)
target_link_libraries(tf_core PUBLIC kernel32)
tf_apply_c17_options(tf_core)

add_library(tf_platform STATIC
    src/platform/tf_timer.c
    src/platform/tf_window.c
)
target_include_directories(tf_platform PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_platform PUBLIC tf_core user32 gdi32)
tf_apply_c17_options(tf_platform)

add_library(tf_rhi STATIC
    src/rhi/tf_dxc_reflect.c
    src/rhi/tf_rhi_dx12.c
)
target_include_directories(tf_rhi PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_rhi
    PUBLIC
        tf_core
        tf_shaders
        d3d12
        dxgi
        dxguid
)
tf_apply_c17_options(tf_rhi)

add_library(tf_gpu STATIC
    src/gpu/tf_clear_pass.c
)
target_include_directories(tf_gpu PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_gpu PUBLIC tf_core tf_rhi tf_shaders)
tf_apply_c17_options(tf_gpu)

add_library(tf_gfx STATIC
    src/gfx/tf_graph.c
)
target_include_directories(tf_gfx PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_gfx PUBLIC tf_core tf_rhi tf_gpu)
tf_apply_c17_options(tf_gfx)

add_library(tf_scene STATIC
    src/scene/tf_scene.c
)
target_include_directories(tf_scene PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_scene PUBLIC tf_core tf_rhi)
tf_apply_c17_options(tf_scene)

add_library(tf_io STATIC
    src/io/tf_io.c
)
target_include_directories(tf_io PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_io PUBLIC tf_core tf_stb tf_lodepng)
tf_apply_c17_options(tf_io)

add_library(tf_ui STATIC
    src/ui/tf_ui.c
)
target_include_directories(tf_ui PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_ui PUBLIC tf_core tf_platform tf_rhi tf_cimgui)
tf_apply_c17_options(tf_ui)

add_library(tf_app STATIC
    src/app/tf_app.c
)
target_include_directories(tf_app PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(tf_app
    PUBLIC
        tf_core
        tf_platform
        tf_rhi
        tf_gpu
        tf_gfx
        tf_scene
        tf_io
        tf_ui
        shell32
)
tf_apply_c17_options(tf_app)

# 5. Native Win32 executable (zero console in Release/Debug WinMain subsystem)
add_executable(TextureForge WIN32
    src/app/main.c
    src/platform/app.manifest
)
target_link_libraries(TextureForge PRIVATE tf_app)
tf_apply_c17_options(TextureForge)

# Copy compiled .cso next to binary for Debug shader hot-reload & offline inspection
add_custom_command(TARGET TextureForge POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:TextureForge>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${TF_CSO_SHADERS} "$<TARGET_FILE_DIR:TextureForge>/shaders"
    COMMENT "Copying compiled DXIL shaders next to TextureForge.exe"
)

# 6. Headless unit & D3D12 WARP test runner
if(TF_BUILD_TESTS)
    enable_testing()

    add_executable(textureforge_tests
        tests/main.c
        tests/test_core.c
        tests/test_rhi_abi.c
    )
    target_include_directories(textureforge_tests
        PRIVATE
            "${CMAKE_SOURCE_DIR}/src"
            "${CMAKE_SOURCE_DIR}/tests"
    )
    target_compile_definitions(textureforge_tests
        PRIVATE
            TF_SHADER_BUILD_DIR="${CMAKE_BINARY_DIR}/shaders"
            TF_DXC_BIN_DIR="$<PATH:GET_PARENT_PATH,${TF_DXC_EXECUTABLE}>"
    )
    target_link_libraries(textureforge_tests PRIVATE tf_app tf_utest)
    tf_apply_c17_options(textureforge_tests)

    add_custom_command(TARGET textureforge_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:textureforge_tests>/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${TF_CSO_SHADERS} "$<TARGET_FILE_DIR:textureforge_tests>/shaders"
        COMMENT "Staging DXIL shaders for headless WARP & reflection tests"
    )

    add_test(NAME textureforge_c17_suite COMMAND textureforge_tests)
endif()

# 7. Packaging (single static exe; shaders embedded in binary via bin2c)
install(TARGETS TextureForge RUNTIME DESTINATION .)
set(CPACK_GENERATOR "ZIP")
set(CPACK_PACKAGE_NAME "TextureForge")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_SYSTEM_NAME "win64-c17")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
include(CPack)
