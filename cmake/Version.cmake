# Derives version metadata for the build.
#
# APP_VERSION        -> "1.2.0" (from project(VERSION))
# APP_GIT_REVISION   -> short hash or "unknown"
#
# These are handed to the code via a generated header (see src/app/CMakeLists.txt),
# never via string literals in sources.

set(APP_VERSION "${PROJECT_VERSION}")

find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        OUTPUT_VARIABLE APP_GIT_REVISION
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
endif()
if(NOT APP_GIT_REVISION)
    set(APP_GIT_REVISION "unknown")
endif()

message(STATUS "${PROJECT_NAME} ${APP_VERSION} (${APP_GIT_REVISION})")
