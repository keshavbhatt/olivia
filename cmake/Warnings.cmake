# The project-wide warning set, and clang-tidy when asked for, on one of the app's own targets.
# Usage: olivia_set_warnings(<target>)
function(olivia_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /w14640 /w14265 /w14062 /utf-8)
        if(OLIVIA_WERROR)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wconversion
            -Wsign-conversion
            -Wnon-virtual-dtor
            -Wold-style-cast
            -Woverloaded-virtual
            -Wnull-dereference
            -Wdouble-promotion
            -Wformat=2
        )
        if(OLIVIA_WERROR)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    if(OLIVIA_ENABLE_CLANG_TIDY)
        find_program(OLIVIA_CLANG_TIDY_EXE NAMES clang-tidy)
        if(NOT OLIVIA_CLANG_TIDY_EXE)
            message(FATAL_ERROR "OLIVIA_ENABLE_CLANG_TIDY is on but clang-tidy was not found")
        endif()
        set_target_properties(${target} PROPERTIES
            CXX_CLANG_TIDY "${OLIVIA_CLANG_TIDY_EXE};--quiet")
    endif()
endfunction()
