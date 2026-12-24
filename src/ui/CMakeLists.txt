# ui: the windows and their parts, on ktechpit-style.
qt_add_library(olivia_ui STATIC
    dye.cpp
    dye.h
    look.cpp
    look.h
    parts/app_mark.cpp
    parts/app_mark.h
    shell/main_window.cpp
    shell/main_window.h
    shell/player_bar.cpp
    shell/player_bar.h
)
olivia_set_warnings(olivia_ui)
target_link_libraries(olivia_ui PUBLIC olivia_core Qt6::Widgets ktechpit::style)

# Lucide glyphs the module does not carry, under the module's own prefix so that every icon call
# finds them by name.
file(GLOB glyph_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/glyphs/*.svg")
foreach(file IN LISTS glyph_files)
    get_filename_component(glyph "${file}" NAME)
    set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${glyph}")
endforeach()
qt_add_resources(olivia_ui "olivia_glyphs" PREFIX "/tk/icons" FILES ${glyph_files})
