# Olivia: a music player for the desktop. The app is layered static libraries under src/, on the
# shared modules under libs/.
cmake_minimum_required(VERSION 3.21)

project(olivia
    VERSION 2.0.0
    DESCRIPTION "Music player"
    HOMEPAGE_URL "https://github.com/keshavbhatt/olivia"
    LANGUAGES CXX
)

option(OLIVIA_BUILD_TESTS "Build the tests" ON)
option(OLIVIA_WERROR "Treat warnings as errors" OFF)
option(OLIVIA_ENABLE_CLANG_TIDY "Run clang-tidy on the app's own sources while building" OFF)
set(OLIVIA_QT_MIN_VERSION "6.11" CACHE STRING "Minimum required Qt6 version")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(GNUInstallDirs)
include(Warnings)
include(Version)

# Dev builds against the snap SDK run their tests against the kf6-core24 runtime snap
# (scripts/dev-build.sh fills these); plain host builds leave them empty.
set(OLIVIA_SNAP_RUNTIME "" CACHE PATH "kf6-core24 runtime snap root for running tests (dev builds)")
set(OLIVIA_SNAP_RUNTIME_LIB_PATH "" CACHE STRING "LD_LIBRARY_PATH for the snap runtime (dev builds)")

find_package(Qt6 ${OLIVIA_QT_MIN_VERSION} REQUIRED COMPONENTS Core Network Sql Widgets)
qt_standard_project_setup()
include(SnapSdkWorkaround)

add_compile_definitions(
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_NO_CAST_FROM_BYTEARRAY
    QT_NO_KEYWORDS
    QT_NO_FOREACH
    QT_DISABLE_DEPRECATED_UP_TO=0x060B00
    QT_USE_QSTRINGBUILDER
)

# Shared modules (git subtrees).
add_subdirectory(libs/ktechpit-style)
add_subdirectory(libs/ktechpit-apps)

add_subdirectory(libs/taglib)

add_subdirectory(src)

if(UNIX AND NOT APPLE)
    install(FILES dist/linux/com.ktechpit.olivia.desktop
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES dist/linux/com.ktechpit.olivia.metainfo.xml
            DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
    install(DIRECTORY dist/linux/icons/hicolor
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons")
endif()

if(OLIVIA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
