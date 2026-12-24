cmake_minimum_required(VERSION 3.21)

project(ktechpit_style
    VERSION 0.2.0
    DESCRIPTION "The shared look and behaviour of Ktechpit's Qt desktop apps"
    LANGUAGES CXX
)

# Built on its own (the gallery and the tests) or inside an app with add_subdirectory, where
# only the library is built unless the app asks for more.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(KSTYLE_TOP_LEVEL ON)
else()
    set(KSTYLE_TOP_LEVEL OFF)
endif()

option(KSTYLE_BUILD_GALLERY "Build the gallery of every part in every state" ${KSTYLE_TOP_LEVEL})
option(KSTYLE_BUILD_TESTS "Build the tests" ${KSTYLE_TOP_LEVEL})
option(KSTYLE_WERROR "Treat warnings as errors" OFF)
set(KSTYLE_QT_MIN_VERSION "6.11" CACHE STRING "Minimum required Qt6 version")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
# By path: an app that adds this directory may have a Warnings module of its own.
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Warnings.cmake)

if(KSTYLE_TOP_LEVEL)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type" FORCE)
    endif()
endif()

# GuiPrivate: on Wayland a popup tells the compositor which part of it is the shadow, through
# Qt's private native interface. Each app builds against the Qt it runs with, so this holds.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 ${KSTYLE_QT_MIN_VERSION} REQUIRED COMPONENTS Widgets Svg GuiPrivate)
if(KSTYLE_TOP_LEVEL)
    qt_standard_project_setup()
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SnapSdkWorkaround.cmake)
    if(MSVC)
        add_compile_options(/utf-8)
    endif()
endif()

set(KSTYLE_DEFINITIONS
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_NO_CAST_FROM_BYTEARRAY
    QT_NO_KEYWORDS
    QT_NO_FOREACH
    QT_DISABLE_DEPRECATED_UP_TO=0x060B00
    QT_USE_QSTRINGBUILDER
)

set(KSTYLE_HEADERS
    include/tk/ui/buttons.h
    include/tk/ui/choices.h
    include/tk/ui/fields.h
    include/tk/ui/icons.h
    include/tk/ui/lists.h
    include/tk/ui/overlays.h
    include/tk/ui/progress.h
    include/tk/ui/shared.h
    include/tk/ui/sliders.h
    include/tk/ui/style.h
    include/tk/ui/surfaces.h
    include/tk/ui/text.h
    include/tk/ui/tokens.h
    include/tk/ui/ui.h
)

qt_add_library(ktechpit_style STATIC
    ${KSTYLE_HEADERS}
    src/buttons.cpp
    src/choices.cpp
    src/fields.cpp
    src/focus_ring.cpp
    src/icons.cpp
    src/internal.h
    src/lists.cpp
    src/overlays.cpp
    src/paint.cpp
    src/paint.h
    src/popups.cpp
    src/progress.cpp
    src/proxy_style.cpp
    src/rail.cpp
    src/rescale.cpp
    src/shared.cpp
    src/sheet.cpp
    src/sliders.cpp
    src/style.cpp
    src/surfaces.cpp
    src/table.cpp
    src/text.cpp
    src/tokens.cpp
)
add_library(ktechpit::style ALIAS ktechpit_style)
set_target_properties(ktechpit_style PROPERTIES AUTOMOC ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_include_directories(ktechpit_style PUBLIC include PRIVATE src)
target_compile_definitions(ktechpit_style PRIVATE ${KSTYLE_DEFINITIONS})
target_link_libraries(ktechpit_style PUBLIC Qt6::Widgets PRIVATE Qt6::Svg Qt6::GuiPrivate)
kstyle_set_warnings(ktechpit_style)

# On X11 a window can only have see-through parts while a compositor runs; asking needs libxcb.
if(UNIX AND NOT APPLE)
    find_path(KSTYLE_XCB_INCLUDE_DIR xcb/xcb.h)
    find_library(KSTYLE_XCB_LIBRARY xcb)
    if(KSTYLE_XCB_INCLUDE_DIR AND KSTYLE_XCB_LIBRARY)
        target_compile_definitions(ktechpit_style PRIVATE KSTYLE_HAVE_XCB)
        target_include_directories(ktechpit_style SYSTEM PRIVATE ${KSTYLE_XCB_INCLUDE_DIR})
        target_link_libraries(ktechpit_style PRIVATE ${KSTYLE_XCB_LIBRARY})
    endif()
endif()

file(GLOB KSTYLE_ICONS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/*.svg)
qt_add_resources(ktechpit_style tk_icons
    PREFIX /tk
    BASE resources
    FILES ${KSTYLE_ICONS}
)

# The guards an app's tests link to check its own windows.
qt_add_library(ktechpit_style_testing STATIC
    include/tk/ui/testing.h
    src/testing.cpp
)
add_library(ktechpit::style_testing ALIAS ktechpit_style_testing)
set_target_properties(ktechpit_style_testing PROPERTIES AUTOMOC ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(ktechpit_style_testing PRIVATE ${KSTYLE_DEFINITIONS})
target_link_libraries(ktechpit_style_testing PUBLIC ktechpit_style)
kstyle_set_warnings(ktechpit_style_testing)

if(KSTYLE_BUILD_GALLERY)
    add_subdirectory(gallery)
endif()

if(KSTYLE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
