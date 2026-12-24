# services: what Olivia talks to, each behind an interface of its own. No widgets here.
qt_add_library(olivia_services STATIC
    catalogue/catalogue.h
    catalogue/youtube_music.cpp
    catalogue/youtube_music.h
    catalogue/youtube_music_answers.cpp
    catalogue/youtube_music_answers.h
    logging.cpp
    logging.h
)
olivia_set_warnings(olivia_services)
target_link_libraries(olivia_services PUBLIC olivia_core Qt6::Network)
