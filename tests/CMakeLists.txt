find_package(Qt6 ${KSTYLE_QT_MIN_VERSION} REQUIRED COMPONENTS Test)
find_package(Python3 COMPONENTS Interpreter)

# Dev builds run against the kf6-core24 runtime snap; elsewhere the tests use the Qt they find.
set(KSTYLE_SNAP_RUNTIME "" CACHE PATH "kf6-core24 runtime snap root for running tests (dev builds)")
set(KSTYLE_SNAP_RUNTIME_LIB_PATH "" CACHE STRING "LD_LIBRARY_PATH for the snap runtime (dev builds)")
set(KSTYLE_TEST_ENV "QT_QPA_PLATFORM=offscreen")
if(KSTYLE_SNAP_RUNTIME)
    list(APPEND KSTYLE_TEST_ENV
        "LD_LIBRARY_PATH=${KSTYLE_SNAP_RUNTIME_LIB_PATH}"
        "QT_PLUGIN_PATH=${KSTYLE_SNAP_RUNTIME}/usr/lib/x86_64-linux-gnu/qt6/plugins"
    )
endif()

function(kstyle_add_test name)
    qt_add_executable(${name} ${ARGN})
    set_target_properties(${name} PROPERTIES AUTOMOC ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
    target_compile_definitions(${name} PRIVATE ${KSTYLE_DEFINITIONS})
    target_link_libraries(${name} PRIVATE ktechpit_style ktechpit_style_testing Qt6::Test)
    kstyle_set_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${KSTYLE_TEST_ENV}")
endfunction()

kstyle_add_test(tst_contrast tst_contrast.cpp)
kstyle_add_test(tst_accent tst_accent.cpp)
kstyle_add_test(tst_text_roles tst_text_roles.cpp)
kstyle_add_test(tst_shared tst_shared.cpp)
kstyle_add_test(tst_popups tst_popups.cpp)
kstyle_add_test(tst_progress tst_progress.cpp)

if(KSTYLE_BUILD_GALLERY)
    kstyle_add_test(tst_guards
        tst_guards.cpp
        ${CMAKE_SOURCE_DIR}/gallery/gallery.cpp
        ${CMAKE_SOURCE_DIR}/gallery/gallery.h
        ${CMAKE_SOURCE_DIR}/gallery/layouts.h
        ${CMAKE_SOURCE_DIR}/gallery/sections.cpp
        ${CMAKE_SOURCE_DIR}/gallery/sections.h
    )
    target_include_directories(tst_guards PRIVATE ${CMAKE_SOURCE_DIR}/gallery)
endif()

if(Python3_FOUND)
    add_test(NAME ui_lint
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/ui_lint.py ${CMAKE_SOURCE_DIR}/src
                ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/gallery ${CMAKE_SOURCE_DIR}/tests)
    add_test(NAME ui_lint_self_test COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/ui_lint.py --self-test)
endif()
