# Strict C17 compiler warning, sanitization, static analysis, and release options.

function(tf_apply_c17_options target_name)
    set_target_properties(${target_name} PROPERTIES
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
    )

    target_compile_definitions(${target_name} PRIVATE UNICODE _UNICODE)

    if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(${target_name} PRIVATE
            /std:c17
            /Zc:preprocessor
            /TC
            /W4
            /WX
            /sdl
            /permissive-
            /utf-8
            /MP
            /experimental:c11atomics
            /external:anglebrackets
            /external:W0
            $<$<CONFIG:Debug>:/Od /Zi /RTC1>
            $<$<CONFIG:RelWithDebInfo>:/O2 /Zi /Gy>
            $<$<CONFIG:Release>:/O2 /GL /Gy /Zi /guard:cf>
        )
        target_link_options(${target_name} PRIVATE
            $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /GUARD:CF /DEBUG:FULL>
            $<$<CONFIG:RelWithDebInfo>:/DEBUG:FULL>
        )
        if(TF_ENABLE_ANALYZE)
            target_compile_options(${target_name} PRIVATE /analyze /analyze:external-)
        endif()
        if(TF_ENABLE_ASAN)
            target_compile_options(${target_name} PRIVATE /fsanitize=address)
        endif()
    elseif(CMAKE_C_COMPILER_ID STREQUAL "Clang")
        target_compile_options(${target_name} PRIVATE
            /std:c17
            /TC
            /W4
            /WX
            -Wall
            -Wextra
            -Werror
            -Wno-unused-command-line-argument
            -Wno-language-extension-token
            -Wno-nonportable-include-path
            -Wno-missing-braces
            -Wno-microsoft-enum-value
            /external:anglebrackets
            /external:W0
            $<$<CONFIG:Debug>:/Od /Zi>
            $<$<CONFIG:RelWithDebInfo>:/O2 /Zi /Gy>
            $<$<CONFIG:Release>:/O2 /Gy /Zi /guard:cf>
        )
        target_link_options(${target_name} PRIVATE
            $<$<CONFIG:Release>:/OPT:REF /OPT:ICF /GUARD:CF /DEBUG:FULL>
        )
        if(TF_ENABLE_UBSAN)
            target_compile_options(${target_name} PRIVATE -fsanitize=undefined)
            target_link_options(${target_name} PRIVATE -fsanitize=undefined)
        endif()
    endif()
endfunction()
