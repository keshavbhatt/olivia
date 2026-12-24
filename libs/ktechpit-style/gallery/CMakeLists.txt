qt_add_executable(ktechpit-style-gallery
    main.cpp
    gallery.cpp
    gallery.h
    layouts.h
    sections.cpp
    sections.h
)
set_target_properties(ktechpit-style-gallery PROPERTIES AUTOMOC ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(ktechpit-style-gallery PRIVATE ${KSTYLE_DEFINITIONS})
target_link_libraries(ktechpit-style-gallery PRIVATE ktechpit_style ktechpit_style_testing)
kstyle_set_warnings(ktechpit-style-gallery)
