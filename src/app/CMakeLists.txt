# app: the program itself. Version metadata is generated from CMake, never hand-written.
configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/app/version.h" @ONLY)

qt_add_library(olivia_app STATIC
    commands.cpp
    commands.h
    debug_hooks.cpp
    debug_hooks.h
    desktop.cpp
    desktop.h
    parts.cpp
    parts.h
)
olivia_set_warnings(olivia_app)
target_link_libraries(olivia_app PUBLIC olivia_platform olivia_ui PRIVATE ktechpit::style_testing)

qt_add_executable(olivia main.cpp)
olivia_set_warnings(olivia)
target_include_directories(olivia PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(olivia PRIVATE olivia_app)
set_target_properties(olivia PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

install(TARGETS olivia RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
