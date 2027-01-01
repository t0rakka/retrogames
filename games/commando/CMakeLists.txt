cmake_minimum_required(VERSION 3.19)
option(GAME_LOCAL_MANGO "Build a minimal static Mango from source" OFF)
if(GAME_LOCAL_MANGO)
    include(../../cmake/GameMango.cmake)
endif()
project(commando VERSION 0.8.1 LANGUAGES CXX)

add_subdirectory(../../engine engine)

if(EMSCRIPTEN)
    enable_language(C)
    include(web/browser.cmake)
    return()
endif()

if(GAME_LOCAL_MANGO)
    enable_language(C)
    game_add_mango()
else()
    find_package(mango 3.20.0 REQUIRED)
endif()
set(game_archive "${PROJECT_NAME}.hbs")
add_executable(commando WIN32
    source/main.cpp source/assets.cpp source/assets.hpp
    source/game.hpp source/logic.inc source/controls.hpp source/tests.hpp
    source/effects.hpp source/wavetable.hpp source/export.hpp
    source/render.hpp source/renderer.hpp source/intro.hpp source/intro_art.hpp
    source/boombox.hpp source/title_layout.hpp source/bridge_fixture.hpp source/remix.hpp source/textures.hpp
    source/raster.hpp source/scenery.hpp source/jungle.hpp source/units.hpp source/cast.hpp)
target_compile_features(commando PRIVATE cxx_std_20)
target_compile_definitions(commando PRIVATE
    GAME_VERSION="${PROJECT_VERSION}"
    GAME_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data"
    GAME_ARCHIVE="${game_archive}")
target_link_libraries(commando PRIVATE retro::engine mango::mango)
if(MSVC)
    # The gameplay tests keep multiple game states and render buffers on the stack.
    target_link_options(commando PRIVATE /STACK:8388608)
endif()

if(GAME_LOCAL_MANGO)
    game_release_link(commando)
    if(MSVC)
        # The Win32 backend registers via a static initializer with no direct references.
        target_link_options(commando PRIVATE "/WHOLEARCHIVE:$<TARGET_FILE:mango-window>")
    endif()
endif()

enable_testing()
add_test(NAME gameplay COMMAND commando --test)

# Deliberately opt-in. Always rebuild from runtime files, including
# removals, without attaching the archive to the normal build graph.
find_program(MANGO_COMPRESS NAMES mango-compress)
set(COMMANDO_ZSTD_LEVEL 22 CACHE STRING "Zstd level for the pack target (0-22)")
if(MANGO_COMPRESS)
    set(archive_path "$<TARGET_FILE_DIR:commando>/${game_archive}")
    set(stage "${CMAKE_CURRENT_BINARY_DIR}/pack-runtime")
    add_custom_target(pack
        COMMAND "${CMAKE_COMMAND}" "-Dgame=${CMAKE_CURRENT_SOURCE_DIR}" "-Dstage=${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/StageRuntime.cmake"
        COMMAND "${CMAKE_COMMAND}" -E rm -f "${archive_path}"
        COMMAND "${CMAKE_COMMAND}" -E chdir "${stage}" "${MANGO_COMPRESS}" --method zstd --level "${COMMANDO_ZSTD_LEVEL}" --output "${archive_path}" data
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        DEPENDS commando
        COMMENT "Packing data/ into ${game_archive} (zstd-${COMMANDO_ZSTD_LEVEL})"
        VERBATIM)
else()
    add_custom_target(pack
        COMMAND "${CMAKE_COMMAND}" -E echo "Install mango-compress and reconfigure to enable packing."
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM)
endif()

if(GAME_LOCAL_MANGO)
    if(NOT MANGO_COMPRESS)
        message(FATAL_ERROR "Install mango-compress or set -DMANGO_COMPRESS to its executable path.")
    endif()
    include(cmake/ReleaseNotes.cmake)
endif()

if(WIN32)
    enable_language(RC)
    configure_file(cmake/version.rc.in version.rc @ONLY)
    target_sources(commando PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/version.rc")
    if(CMAKE_HOST_WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.21 AND MANGO_COMPRESS)
        include(cmake/WindowsPortable.cmake)
    endif()
endif()

if(GAME_LOCAL_MANGO)
    if(TARGET portable)
        add_custom_target(release DEPENDS portable)
    else()
        set(stage "${CMAKE_CURRENT_BINARY_DIR}/dist/Commando")
        add_custom_target(release
            COMMAND "${CMAKE_COMMAND}" -E rm -rf "${stage}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${stage}"
            COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:commando>" "${archive_path}" "${release_notes}" "${stage}"
            COMMAND "${CMAKE_COMMAND}" -E chdir "${stage}" "./$<TARGET_FILE_NAME:commando>" --test
            DEPENDS pack USES_TERMINAL VERBATIM)
    endif()
endif()
