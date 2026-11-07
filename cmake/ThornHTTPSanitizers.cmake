include_guard(GLOBAL)

function(thornhttp_enable_sanitizers target)
    if(MSVC)
        message(WARNING "Sanitizers are not configured for MSVC; skipping ${target}")
        return()
    endif()

    target_compile_options(${target} PRIVATE
        -fsanitize=address,undefined
        -fno-omit-frame-pointer
        -fno-sanitize-recover=all
    )

    target_link_options(${target} PRIVATE
        -fsanitize=address,undefined
    )
endfunction()
