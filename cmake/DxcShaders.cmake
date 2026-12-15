# Offline HLSL Shader Model 6.6 compilation via Windows SDK DXC.

function(tf_find_dxc out_var)
    if(DEFINED DXC_EXECUTABLE AND EXISTS "${DXC_EXECUTABLE}")
        set(${out_var} "${DXC_EXECUTABLE}" PARENT_SCOPE)
        return()
    endif()

    file(GLOB _win10_dxc "C:/Program Files (x86)/Windows Kits/10/bin/*/x64/dxc.exe")
    if(_win10_dxc)
        list(SORT _win10_dxc ORDER DESCENDING)
        list(GET _win10_dxc 0 _latest_dxc)
        set(${out_var} "${_latest_dxc}" PARENT_SCOPE)
        return()
    endif()

    find_program(_path_dxc NAMES dxc dxc.exe)
    if(_path_dxc)
        set(${out_var} "${_path_dxc}" PARENT_SCOPE)
        return()
    endif()

    message(FATAL_ERROR "dxc.exe (Windows 10/11 SDK) not found. Set DXC_EXECUTABLE.")
endfunction()

function(tf_add_hlsl_shaders target_name)
    set(options)
    set(oneValueArgs OUTPUT_DIR)
    set(multiValueArgs SHADERS)
    cmake_parse_arguments(ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    tf_find_dxc(TF_DXC_EXE)
    file(MAKE_DIRECTORY "${ARG_OUTPUT_DIR}")

    set(_cso_outputs "")
    foreach(_shader_rel IN LISTS ARG_SHADERS)
        get_filename_component(_shader_abs "${CMAKE_CURRENT_SOURCE_DIR}/${_shader_rel}" ABSOLUTE)
        get_filename_component(_stem "${_shader_rel}" NAME_WE)
        set(_cso "${ARG_OUTPUT_DIR}/${_stem}.cso")
        set(_pdb "${ARG_OUTPUT_DIR}/${_stem}.pdb")
        set(_dep "${ARG_OUTPUT_DIR}/${_stem}.d")

        # Profile convention: cs_* default; future vs_/ps_ matched by suffix if added.
        set(_profile "cs_6_6")
        if(_stem MATCHES "_vs$")
            set(_profile "vs_6_6")
        elseif(_stem MATCHES "_ps$")
            set(_profile "ps_6_6")
        endif()

        add_custom_command(
            OUTPUT "${_cso}"
            COMMAND "${TF_DXC_EXE}"
                -T ${_profile}
                -E main
                -I "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
                -MD -MF "${_dep}"
                -Fo "${_cso}"
                "${_shader_abs}"
            COMMAND "${TF_DXC_EXE}"
                -T ${_profile}
                -E main
                -I "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
                $<$<CONFIG:Debug>:-Od>
                $<$<NOT:$<CONFIG:Debug>>:-O3>
                -Zi
                $<$<NOT:$<CONFIG:Debug>>:-Qstrip_debug>
                -Fd "${_pdb}"
                -Fo "${_cso}"
                "${_shader_abs}"
            DEPENDS "${_shader_abs}"
            DEPFILE "${_dep}"
            COMMENT "Compiling HLSL (${_profile}): ${_shader_rel}"
            VERBATIM
        )
        list(APPEND _cso_outputs "${_cso}")
    endforeach()

    add_custom_target(${target_name} ALL DEPENDS ${_cso_outputs})
endfunction()
