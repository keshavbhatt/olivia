# core: settings, paths, profiles, logging categories, the single-instance channel. Depends on Qt
# only.
qt_add_library(olivia_core STATIC
    app_paths.cpp
    app_paths.h
    logging.cpp
    logging.h
    music/lyrics.cpp
    music/lyrics.h
    music/page.h
    music/picks.cpp
    music/picks.h
    music/queue.cpp
    music/queue.h
    music/recap.cpp
    music/recap.h
    music/song.h
    music/song_search.cpp
    music/song_search.h
    music/song_table.cpp
    music/song_table.h
    profile.cpp
    profile.h
    release_notes.cpp
    release_notes.h
    settings/settings.cpp
    settings/settings.h
    settings/settings_keys.h
    single_instance.cpp
    single_instance.h
)
olivia_set_warnings(olivia_core)
target_include_directories(olivia_core PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(olivia_core PUBLIC Qt6::Core Qt6::Network)
