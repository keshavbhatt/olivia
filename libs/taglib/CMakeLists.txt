# TagLib 2.3.2 (https://taglib.org): the release's own sources, without tracker modules, Shorten
# and Matroska, as a static library of the app. This file is ours.
file(GLOB_RECURSE TAGLIB_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/taglib/*.cpp")
add_library(taglib_static STATIC EXCLUDE_FROM_ALL ${TAGLIB_SOURCES})
add_library(taglib::taglib ALIAS taglib_static)

set(TAGLIB_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(TAGLIB_FORMATS "")
foreach(format APE ASF DSF MP4 RIFF TRUEAUDIO VORBIS)
    string(APPEND TAGLIB_FORMATS "#define TAGLIB_WITH_${format} 1\n")
endforeach()
file(CONFIGURE OUTPUT "${TAGLIB_GENERATED}/taglib_config.h" CONTENT "#pragma once\n${TAGLIB_FORMATS}" @ONLY)

file(GLOB_RECURSE TAGLIB_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/taglib/*.h")
set(TAGLIB_FOLDERS "")
foreach(header ${TAGLIB_HEADERS})
    get_filename_component(folder "${header}" DIRECTORY)
    list(APPEND TAGLIB_FOLDERS "${folder}")
endforeach()
list(REMOVE_DUPLICATES TAGLIB_FOLDERS)
target_include_directories(taglib_static SYSTEM
    PUBLIC ${TAGLIB_FOLDERS} "${TAGLIB_GENERATED}"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/utfcpp/source")
target_compile_definitions(taglib_static PUBLIC TAGLIB_STATIC)
target_compile_options(taglib_static PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/W0,-w>)
set_target_properties(taglib_static PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_CLANG_TIDY "")
