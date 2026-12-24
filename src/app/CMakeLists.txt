# app: the program itself. Version metadata is generated from CMake, never hand-written.
configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/app/version.h" @ONLY)

qt_add_executable(olivia
    debug_hooks.cpp
    debug_hooks.h
    main.cpp
)
olivia_set_warnings(olivia)
target_include_directories(olivia PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(olivia PRIVATE olivia_ui ktechpit::style_testing)
set_target_properties(olivia PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

install(TARGETS olivia RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
