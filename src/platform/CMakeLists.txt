# platform: what the desktop offers and asks for, over D-Bus where there is one.
qt_add_library(olivia_platform STATIC
    autostart.cpp
    autostart.h
    logging.cpp
    logging.h
    media_controls.cpp
    media_controls.h
    notifier.cpp
    notifier.h
)
if(UNIX AND NOT APPLE)
    find_package(Qt6 ${OLIVIA_QT_MIN_VERSION} REQUIRED COMPONENTS DBus)
    target_sources(olivia_platform PRIVATE
        autostart_portal.cpp
        autostart_portal.h
        mpris.cpp
        mpris.h
    )
    target_link_libraries(olivia_platform PUBLIC Qt6::DBus)
    target_compile_definitions(olivia_platform PUBLIC OLIVIA_HAVE_DBUS)
endif()
olivia_set_warnings(olivia_platform)
target_link_libraries(olivia_platform PUBLIC olivia_core Qt6::Gui)
