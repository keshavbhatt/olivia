find_package(Qt6 ${OLIVIA_QT_MIN_VERSION} REQUIRED COMPONENTS Test)

# Every test runs headless and in one region, with the app's own logging quiet; a dev build
# against the snap SDK runs it on the kf6-core24 runtime snap's libraries.
set(OLIVIA_TEST_ENV
    "LC_ALL=en_IN"
    "QT_QPA_PLATFORM=offscreen"
    "QT_LOGGING_RULES=olivia.*.debug=false"
    "QT_FORCE_STDERR_LOGGING=1"
)
if(OLIVIA_SNAP_RUNTIME)
    list(APPEND OLIVIA_TEST_ENV
        "OLIVIA_DEV_RUN=1"
        "LD_LIBRARY_PATH=${OLIVIA_SNAP_RUNTIME_LIB_PATH}"
        "QT_PLUGIN_PATH=${OLIVIA_SNAP_RUNTIME}/usr/lib/x86_64-linux-gnu/qt6/plugins")
endif()

if(OLIVIA_TEST_LIBMPV)
    list(APPEND OLIVIA_TEST_ENV "OLIVIA_LIBMPV=${OLIVIA_TEST_LIBMPV}")
endif()

# olivia_add_test(<name> <library>...): tests/<name>.cpp linked to the given libraries.
function(olivia_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    olivia_set_warnings(${name})
    # Qt Test's slots and macros trip the readability checks; the tests are held to the warnings.
    set_target_properties(${name} PROPERTIES CXX_CLANG_TIDY "")
    target_link_libraries(${name} PRIVATE ${ARGN} Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${OLIVIA_TEST_ENV}" TIMEOUT 60)
endfunction()

olivia_add_test(tst_core olivia_core)
olivia_add_test(tst_catalogue olivia_services)
target_compile_definitions(tst_catalogue PRIVATE OLIVIA_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
olivia_add_test(tst_engine olivia_services)
target_compile_definitions(tst_engine PRIVATE OLIVIA_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
olivia_add_test(tst_player olivia_services)
olivia_add_test(tst_playback olivia_services)
olivia_add_test(tst_skips olivia_services)
olivia_add_test(tst_library olivia_services)
olivia_add_test(tst_playlists olivia_services)
olivia_add_test(tst_files olivia_services taglib::taglib)
olivia_add_test(tst_offline olivia_services)
olivia_add_test(tst_choices olivia_services)
olivia_add_test(tst_lyrics olivia_services)
olivia_add_test(tst_recap olivia_services)
olivia_add_test(tst_home olivia_services)
olivia_add_test(tst_queue olivia_core)
olivia_add_test(tst_live olivia_services)
set_tests_properties(tst_live PROPERTIES TIMEOUT 120)
olivia_add_test(tst_dye olivia_ui)
target_compile_definitions(tst_dye PRIVATE OLIVIA_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
olivia_add_test(tst_smoke olivia_ui ktechpit::style_testing)
target_compile_definitions(tst_smoke PRIVATE OLIVIA_VERSION="${PROJECT_VERSION}")
olivia_add_test(tst_listening olivia_ui ktechpit::style_testing)
olivia_add_test(tst_now_playing olivia_ui ktechpit::style_testing)
olivia_add_test(tst_settings olivia_ui ktechpit::style_testing)
olivia_add_test(tst_small_player olivia_ui ktechpit::style_testing)
olivia_add_test(tst_own_playlists olivia_ui ktechpit::style_testing taglib::taglib)

if(UNIX AND NOT APPLE)
    olivia_add_test(tst_desktop olivia_app)
endif()

olivia_add_test(tst_changelog Qt6::Core)
target_compile_definitions(tst_changelog PRIVATE
    OLIVIA_VERSION="${PROJECT_VERSION}"
    OLIVIA_CHANGELOG_PATH="${PROJECT_SOURCE_DIR}/CHANGELOG.md"
    OLIVIA_README_PATH="${PROJECT_SOURCE_DIR}/README.md"
)

# The design system's guards over the window's code: spacing and margins from tokens, and no
# colour or size of its own.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME ui_lint COMMAND Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/libs/ktechpit-style/scripts/ui_lint.py" "${PROJECT_SOURCE_DIR}/src/ui")
    add_test(NAME ui_literals COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/ui_literals.py" "${PROJECT_SOURCE_DIR}/src/ui")
endif()
