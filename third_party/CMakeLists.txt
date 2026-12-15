# Isolated third-party targets.
# Only C++ target in the entire repository is tf_cimgui (Dear ImGui + cimgui C API),
# exposed strictly via C headers (`cimgui.h`, `tf_cimgui_dx12.h`). See docs/adr/0001-pure-c.md.
enable_language(CXX)

add_library(tf_cimgui STATIC
    cimgui/cimgui.cpp
    cimgui/imgui/imgui.cpp
    cimgui/imgui/imgui_demo.cpp
    cimgui/imgui/imgui_draw.cpp
    cimgui/imgui/imgui_tables.cpp
    cimgui/imgui/imgui_widgets.cpp
    cimgui/imgui/backends/imgui_impl_win32.cpp
    cimgui/imgui/backends/imgui_impl_dx12.cpp
    cimgui_backend/tf_cimgui_dx12.cpp
)
target_include_directories(tf_cimgui SYSTEM
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/cimgui"
        "${CMAKE_CURRENT_SOURCE_DIR}/cimgui_backend"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/cimgui/imgui"
        "${CMAKE_CURRENT_SOURCE_DIR}/cimgui/imgui/backends"
)
target_compile_definitions(tf_cimgui
    INTERFACE
        CIMGUI_DEFINE_ENUMS_AND_STRUCTS
    PUBLIC
        CIMGUI_NO_EXPORT
    PRIVATE
        IMGUI_DISABLE_OBSOLETE_FUNCTIONS
)
if(MSVC OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(tf_cimgui PRIVATE /W0 /EHsc)
endif()
set_target_properties(tf_cimgui PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

# Pure C third-party libraries
add_library(tf_cjson STATIC
    cjson/cJSON.c
)
target_include_directories(tf_cjson SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/cjson")
set_target_properties(tf_cjson PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON)
if(MSVC OR CMAKE_C_COMPILER_ID STREQUAL "Clang")
    target_compile_options(tf_cjson PRIVATE /W0 /TC)
endif()

add_library(tf_lodepng STATIC
    lodepng/lodepng.c
)
target_include_directories(tf_lodepng SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/lodepng")
set_target_properties(tf_lodepng PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON)
if(MSVC OR CMAKE_C_COMPILER_ID STREQUAL "Clang")
    target_compile_options(tf_lodepng PRIVATE /W0 /TC)
endif()

# Header-only pure C third-party interface targets
add_library(tf_utest INTERFACE)
target_include_directories(tf_utest SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/utest")

add_library(tf_stb INTERFACE)
target_include_directories(tf_stb SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/stb")

add_library(tf_cgltf INTERFACE)
target_include_directories(tf_cgltf SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/cgltf")

add_library(tf_fast_obj INTERFACE)
target_include_directories(tf_fast_obj SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/fast_obj")
