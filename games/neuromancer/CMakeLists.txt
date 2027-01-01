cmake_minimum_required(VERSION 3.19)
option(GAME_LOCAL_MANGO "Build a minimal static Mango from source" OFF)
if(GAME_LOCAL_MANGO)
    include(../../cmake/GameMango.cmake)
endif()
project(neuromancer LANGUAGES CXX)
if(GAME_LOCAL_MANGO)
    enable_language(C)
    game_add_mango()
else()
    find_package(mango 3.20.0 REQUIRED)
endif()
find_package(Freetype REQUIRED)

add_executable(neuromancer WIN32 native/main.cpp native/crt.hpp ../../engine/crt.hpp native/cpu.hpp native/game.hpp native/video.hpp native/vga.hpp
    native/cyberspace.hpp native/matrix.hpp native/people.hpp native/panels.hpp native/pax.hpp native/type.hpp native/menu.hpp native/footer.hpp native/input.hpp native/notes.hpp native/tests.hpp)
target_compile_features(neuromancer PRIVATE cxx_std_20)
target_compile_definitions(neuromancer PRIVATE GAME_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(neuromancer PRIVATE mango::mango Freetype::Freetype)

if(GAME_LOCAL_MANGO)
    game_release_link(neuromancer)
endif()

enable_testing()
add_test(NAME gameplay COMMAND neuromancer --test)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/logic.inc"
    COMMAND Python3::Interpreter tools/translate.py "${CMAKE_CURRENT_BINARY_DIR}/logic.inc"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS tools/translate.py data/neuromancer1.d64 data/neuromancer2.d64 data/neuromancer3.d64 data/neuromancer4.d64
    VERBATIM)
target_sources(neuromancer PRIVATE native/logic.cpp "${CMAKE_CURRENT_BINARY_DIR}/logic.inc")
target_include_directories(neuromancer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

if(GAME_LOCAL_MANGO)
    add_custom_target(release COMMAND neuromancer --test DEPENDS neuromancer USES_TERMINAL VERBATIM)
endif()
