# Strict warning, optimization, static CRT, and sanitizer rules for TextureForge targets.

function(tf_apply_project_options target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE
            /std:c++20
            /W4
            /WX
            /permissive-
            /Zc:__cplusplus
            /Zc:preprocessor
            /utf-8
            /MP
            /EHsc
            $<$<CONFIG:Debug>:/Od /Zi /RTC1>
            $<$<CONFIG:RelWithDebInfo>:/O2 /Zi /Gy>
            $<$<CONFIG:Release>:/O2 /GL /Gy /Zi /guard:cf>
        )
        target_link_options(${target_name} PRIVATE
            $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /GUARD:CF /DEBUG:FULL>
            $<$<CONFIG:RelWithDebInfo>:/DEBUG:FULL>
        )
        if(TF_ENABLE_ASAN)
            target_compile_options(${target_name} PRIVATE /fsanitize=address)
        endif()
    endif()
endfunction()
