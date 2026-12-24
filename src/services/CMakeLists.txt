# services: what Olivia talks to, each behind an interface of its own. No widgets here.
qt_add_library(olivia_services STATIC
    catalogue/catalogue.h
    catalogue/match.cpp
    catalogue/match.h
    catalogue/youtube_music.cpp
    catalogue/youtube_music.h
    catalogue/youtube_music_answers.cpp
    catalogue/youtube_music_answers.h
    catalogue/youtube_music_pages.cpp
    catalogue/youtube_music_rows.cpp
    catalogue/youtube_music_rows.h
    covers/covers.cpp
    covers/covers.h
    engine/engine.cpp
    engine/engine.h
    engine/engine_release.cpp
    engine/engine_release.h
    engine/sound_finder.cpp
    engine/sound_finder.h
    files/folder_reader.cpp
    files/folder_reader.h
    files/own_files.cpp
    files/own_files.h
    files/own_sounds.cpp
    files/own_sounds.h
    files/tags.cpp
    files/tags.h
    home/home_music.cpp
    home/home_music.h
    library/backup.cpp
    library/backup.h
    library/library.cpp
    library/library.h
    library/listening_log.cpp
    library/listening_log.h
    library/playlist_import.cpp
    library/playlist_import.h
    library/playlists.cpp
    library/playlists.h
    library/store.cpp
    library/store.h
    logging.cpp
    logging.h
    offline/connection.cpp
    offline/connection.h
    offline/offline_songs.cpp
    offline/offline_songs.h
    playback/playback.cpp
    playback/playback.h
    player/mpv_handle.cpp
    player/mpv_handle.h
    player/mpv_library.cpp
    player/mpv_library.h
    player/player.cpp
    player/player.h
    player/sound_source.cpp
    player/sound_source.h
)
olivia_set_warnings(olivia_services)
target_link_libraries(olivia_services PUBLIC olivia_core Qt6::Gui Qt6::Network Qt6::Sql
    PRIVATE taglib::taglib)
# libmpv is opened while the app runs, so only its headers are needed.
target_include_directories(olivia_services SYSTEM PUBLIC "${PROJECT_SOURCE_DIR}/libs/mpv/include")
