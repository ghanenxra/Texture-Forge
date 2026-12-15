# Offline HLSL Shader Model 6.6 compilation via Windows SDK dxc.exe + bin2c embedding.

function(tf_find_dxc)
    if(TF_DXC_EXECUTABLE AND EXISTS "${TF_DXC_EXECUTABLE}")
        return()
    endif()

    find_program(TF_DXC_EXECUTABLE
        NAMES dxc dxc.exe
        HINTS
            "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64"
            "C:/Program Files (x86)/Windows Kits/10/bin/10.0.22621.0/x64"
            "C:/Program Files (x86)/Windows Kits/10/bin/x64"
    )
    if(NOT TF_DXC_EXECUTABLE)
        message(FATAL_ERROR "TextureForge requires Windows SDK dxc.exe (Shader Model 6.6).")
    endif()
    set(TF_DXC_EXECUTABLE "${TF_DXC_EXECUTABLE}" CACHE FILEPATH "Path to Windows SDK dxc.exe" FORCE)
endfunction()

function(tf_add_compute_shaders out_cso_var)
    tf_find_dxc()
    set(shader_out_dir "${CMAKE_BINARY_DIR}/shaders")
    file(MAKE_DIRECTORY "${shader_out_dir}")

    set(cso_outputs "")
    foreach(hlsl_rel IN LISTS ARGN)
        get_filename_component(shader_name "${hlsl_rel}" NAME_WE)
        set(hlsl_abs "${CMAKE_SOURCE_DIR}/${hlsl_rel}")
        set(cso_out "${shader_out_dir}/${shader_name}.cso")
        set(pdb_out "${shader_out_dir}/${shader_name}.pdb")
        set(dep_out "${shader_out_dir}/${shader_name}.d")

        # Two-step DXC invocation: Windows SDK dxc 1.9 writes -MD/-MF depfile without emitting -Fo.
        add_custom_command(
            OUTPUT "${cso_out}"
            COMMAND "${TF_DXC_EXECUTABLE}"
                -T cs_6_6
                -E main
                -Zpr
                -I "${CMAKE_SOURCE_DIR}/shaders"
                -MD
                -MF "${dep_out}"
                "${hlsl_abs}"
            COMMAND "${TF_DXC_EXECUTABLE}"
                -T cs_6_6
                -E main
                -Zpr
                -I "${CMAKE_SOURCE_DIR}/shaders"
                $<IF:$<CONFIG:Debug>,-Od,-O3>
                -Zi
                $<IF:$<CONFIG:Release>,-Qstrip_debug,-Zss>
                -Fo "${cso_out}"
                -Fd "${pdb_out}"
                "${hlsl_abs}"
            DEPENDS "${hlsl_abs}"
            DEPFILE "${dep_out}"
            COMMENT "Compiling HLSL (cs_6_6, -Zpr): ${hlsl_rel}"
            VERBATIM
        )
        list(APPEND cso_outputs "${cso_out}")
    endforeach()

    set(${out_cso_var} "${cso_outputs}" PARENT_SCOPE)
endfunction()

function(tf_embed_shaders target_name)
    set(gen_dir "${CMAKE_BINARY_DIR}/generated")
    file(MAKE_DIRECTORY "${gen_dir}")
    set(gen_hdr "${gen_dir}/tf_embedded_shaders.h")
    set(gen_src "${gen_dir}/tf_embedded_shaders.c")

    set(bin2c_args --hdr "${gen_hdr}" --src "${gen_src}")
    foreach(cso_file IN LISTS ARGN)
        get_filename_component(shader_name "${cso_file}" NAME_WE)
        list(APPEND bin2c_args --entry "${shader_name}=${cso_file}")
    endforeach()

    add_custom_command(
        OUTPUT "${gen_hdr}" "${gen_src}"
        COMMAND tf_bin2c ${bin2c_args}
        DEPENDS tf_bin2c ${ARGN}
        COMMENT "Embedding compiled DXIL shaders via tools/bin2c.c"
        VERBATIM
    )

    add_library(${target_name} STATIC "${gen_src}")
    target_include_directories(${target_name} PUBLIC "${gen_dir}")
    tf_apply_c17_options(${target_name})
endfunction()
