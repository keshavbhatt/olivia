# ui: the windows and their parts, on ktechpit-style.
qt_add_library(olivia_ui STATIC
    cover_colours.cpp
    cover_colours.h
    dye.cpp
    dye.h
    look.cpp
    look.h
    music.h
    pages/browse_page.cpp
    pages/browse_page.h
    pages/catalogue_page.cpp
    pages/catalogue_page.h
    pages/files_page.cpp
    pages/files_page.h
    pages/home_page.cpp
    pages/home_page.h
    pages/offline_page.cpp
    pages/offline_page.h
    pages/recap_page.cpp
    pages/recap_page.h
    pages/own_page.cpp
    pages/own_page.h
    pages/playlists_page.cpp
    pages/playlists_page.h
    pages/liked_page.cpp
    pages/liked_page.h
    pages/mood_page.cpp
    pages/mood_page.h
    pages/saved_page.cpp
    pages/saved_page.h
    pages/search_page.cpp
    pages/search_page.h
    pages/shelf_page.cpp
    pages/shelf_page.h
    parts/app_mark.cpp
    parts/app_mark.h
    parts/country.cpp
    parts/country.h
    parts/cover.cpp
    parts/cover.h
    parts/failed.cpp
    parts/failed.h
    parts/lyrics_line.cpp
    parts/lyrics_line.h
    parts/lyrics_sheet.cpp
    parts/lyrics_sheet.h
    parts/lyrics_view.cpp
    parts/lyrics_view.h
    parts/mood_grid.cpp
    parts/mood_grid.h
    parts/play_button.cpp
    parts/play_button.h
    parts/band_slider.cpp
    parts/band_slider.h
    parts/card_grid.cpp
    parts/card_grid.h
    parts/picture_button.cpp
    parts/picture_button.h
    parts/places.h
    parts/playlist_cards.cpp
    parts/playlist_cards.h
    parts/playlist_sheets.cpp
    parts/playlist_sheets.h
    parts/import_sheet.cpp
    parts/import_sheet.h
    parts/music_folders.cpp
    parts/music_folders.h
    parts/grip.cpp
    parts/grip.h
    parts/hero.cpp
    parts/hero.h
    parts/backup_sheet.cpp
    parts/backup_sheet.h
    parts/recap_view.cpp
    parts/recap_view.h
    parts/offline_parts.cpp
    parts/offline_parts.h
    parts/play_actions.cpp
    parts/play_actions.h
    parts/scrolled.cpp
    parts/scrolled.h
    parts/seek_line.cpp
    parts/seek_line.h
    parts/seek_row.cpp
    parts/seek_row.h
    parts/song_state.cpp
    parts/song_state.h
    parts/volume_line.cpp
    parts/volume_line.h
    parts/shelf.cpp
    parts/shelf.h
    parts/song_actions.cpp
    parts/song_actions.h
    parts/song_list.cpp
    parts/song_list.h
    parts/song_row.cpp
    parts/song_row.h
    parts/time_text.cpp
    parts/time_text.h
    parts/transport.cpp
    parts/transport.h
    parts/visualizer_looks.cpp
    parts/visualizer_looks.h
    parts/visualizer_motion.cpp
    parts/visualizer_motion.h
    parts/visualizer_view.cpp
    parts/visualizer_view.h
    shell/equalizer_menu.cpp
    shell/equalizer_menu.h
    shell/file_drop.cpp
    shell/file_drop.h
    shell/backdrop.cpp
    shell/backdrop.h
    shell/full_visualizer.cpp
    shell/full_visualizer.h
    shell/info_sheets.cpp
    shell/now_playing.cpp
    shell/now_playing.h
    shell/info_sheets.h
    shell/main_window.cpp
    shell/main_window.h
    shell/picks_menu.cpp
    shell/picks_menu.h
    shell/player_keys.cpp
    shell/player_keys.h
    shell/player_bar.cpp
    shell/player_bar.h
    shell/queue_column.cpp
    shell/queue_column.h
    shell/search_box.cpp
    shell/search_box.h
    small/slim_body.cpp
    small/slim_body.h
    small/small_body.cpp
    small/small_body.h
    small/small_menu.cpp
    small/small_menu.h
    small/small_player.cpp
    small/small_player.h
    small/veil.cpp
    small/veil.h
    shell/sleep_menu.cpp
    shell/sleep_menu.h
    shell/suggestion_list.cpp
    shell/suggestion_list.h
    shell/top_bar.cpp
    shell/top_bar.h
    shell/tray.cpp
    shell/tray.h
    shell/volume_menu.cpp
    shell/volume_menu.h
)
olivia_set_warnings(olivia_ui)
target_link_libraries(olivia_ui PUBLIC olivia_services Qt6::Widgets ktechpit::style ktechpit_apps)

# Lucide glyphs the module does not carry, under the module's own prefix so that every icon call
# finds them by name.
file(GLOB glyph_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/glyphs/*.svg")
foreach(file IN LISTS glyph_files)
    get_filename_component(glyph "${file}" NAME)
    set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${glyph}")
endforeach()
qt_add_resources(olivia_ui "olivia_glyphs" PREFIX "/tk/icons" FILES ${glyph_files})

# What's new reads the changelog itself.
set_source_files_properties("${PROJECT_SOURCE_DIR}/CHANGELOG.md" PROPERTIES QT_RESOURCE_ALIAS "CHANGELOG.md")
qt_add_resources(olivia_ui "olivia_changelog" PREFIX "/olivia" FILES "${PROJECT_SOURCE_DIR}/CHANGELOG.md")

set_source_files_properties(resources/olivia.svg PROPERTIES QT_RESOURCE_ALIAS "olivia.svg")
qt_add_resources(olivia_ui "olivia_pictures" PREFIX "/olivia" FILES resources/olivia.svg)
