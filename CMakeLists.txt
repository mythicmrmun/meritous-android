#
#   CMakeLists.txt - SDL2 build of Meritous (desktop and Android)
#
#   Copyright 2026 Meritous Android port contributors
#
#   This file is part of Meritous.
#
#   Meritous is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation, either version 3 of the License, or
#   (at your option) any later version.
#
#   Meritous is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with Meritous.  If not, see <http://www.gnu.org/licenses/>.
#
# SDL2, SDL2_image, SDL2_mixer (and zlib, except on Android where the NDK
# provides it) are downloaded at configure time at pinned versions and built
# statically into the game.

cmake_minimum_required(VERSION 3.16)
project(meritous C CXX)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# Keep the build machine's folder names out of the binaries (__FILE__ strings
# and debug info): paths are recorded relative to the source/build tree.
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(
        "-ffile-prefix-map=${CMAKE_SOURCE_DIR}/="
        "-ffile-prefix-map=${CMAKE_BINARY_DIR}/=")
endif()

# Gradle's debug variant builds with CMAKE_BUILD_TYPE=Debug, which the NDK
# compiles at -O0. The game then spends about half a core converting frames, so
# optimise native code in debug APKs too (debug info is kept).
if(ANDROID)
    foreach(lang C CXX)
        string(REPLACE "-O0" "-O2" CMAKE_${lang}_FLAGS_DEBUG "${CMAKE_${lang}_FLAGS_DEBUG}")
        if(NOT CMAKE_${lang}_FLAGS_DEBUG MATCHES "-O2")
            string(APPEND CMAKE_${lang}_FLAGS_DEBUG " -O2")
        endif()
    endforeach()
endif()

# --- SDL2 -------------------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_SDL2MAIN OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
    URL_HASH SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165)
FetchContent_MakeAvailable(SDL2)

# --- SDL2_image: PNG only, via the built-in stb_image backend ----------------
set(SDL2IMAGE_VENDORED OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
foreach(fmt AVIF BMP GIF JPG JXL LBM PCX PNM QOI SVG TGA TIF WEBP XCF XPM XV)
    set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL2IMAGE_PNG ON CACHE BOOL "" FORCE)
set(SDL2IMAGE_PNG_SAVE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2_image
    URL https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.12/SDL2_image-2.8.12.tar.gz
    URL_HASH SHA256=393f5efb50536ec13ca4f4affb69cc9966d3c3f969e6c5e701faddf9f9785381)
FetchContent_MakeAvailable(SDL2_image)

# --- SDL2_mixer: WAV + header-only OGG/MP3/FLAC decoders, no external libs ---
# (The original tracker music is not redistributable and is not bundled; users
# may supply dat/m/trackN.ogg or .mp3 themselves.)
set(SDL2MIXER_VENDORED OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_DEPS_SHARED OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_CMD OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_GME OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_MOD OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_MIDI OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_OPUS OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_WAVPACK OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_FLAC ON CACHE BOOL "" FORCE)
set(SDL2MIXER_FLAC_DRFLAC ON CACHE BOOL "" FORCE)
set(SDL2MIXER_FLAC_LIBFLAC OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_MP3 ON CACHE BOOL "" FORCE)
set(SDL2MIXER_MP3_MINIMP3 ON CACHE BOOL "" FORCE)
set(SDL2MIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_VORBIS "STB" CACHE STRING "" FORCE)
set(SDL2MIXER_WAVE ON CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2_mixer
    URL https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-2.8.2.tar.gz
    URL_HASH SHA256=938dff531d00ace2296557a6599abe6f34599e2f34f0a4a08a397e2ccac8b8f7)
FetchContent_MakeAvailable(SDL2_mixer)

# --- zlib (savegames are gzip files) -----------------------------------------
if(ANDROID)
    find_package(ZLIB REQUIRED)
    set(MERITOUS_ZLIB ZLIB::ZLIB)
else()
    set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)
    set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(zlib
        URL https://github.com/madler/zlib/releases/download/v1.3.2/zlib-1.3.2.tar.gz
        URL_HASH SHA256=bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16)
    FetchContent_MakeAvailable(zlib)
    if(TARGET ZLIB::ZLIBSTATIC)
        set(MERITOUS_ZLIB ZLIB::ZLIBSTATIC)
    elseif(TARGET zlibstatic)
        set(MERITOUS_ZLIB zlibstatic)
        target_include_directories(zlibstatic INTERFACE ${zlib_SOURCE_DIR} ${zlib_BINARY_DIR})
    else()
        message(FATAL_ERROR "zlib static target not found")
    endif()
endif()

# --- The game ----------------------------------------------------------------
set(MERITOUS_SOURCES
    src/levelblit.c src/mapgen.c src/demon.c src/gamemap.c src/tiles.c
    src/save.c src/help.c src/audio.c src/boss.c src/ending.c src/i18n.c
    src/platform.c src/input.c)

if(ANDROID)
    # SDLActivity loads libmain.so, which calls SDL_main().
    add_library(main SHARED ${MERITOUS_SOURCES})
    set(MERITOUS_TARGET main)
    # SDL2's Android hidapi code is C++, so link with the C++ driver
    # (pulls in the static libc++ runtime).
    set_target_properties(main PROPERTIES LINKER_LANGUAGE CXX)
else()
    add_executable(meritous WIN32 ${MERITOUS_SOURCES})
    set(MERITOUS_TARGET meritous)
    target_link_libraries(meritous PRIVATE SDL2::SDL2main)
endif()

target_compile_definitions(${MERITOUS_TARGET} PRIVATE
    DATADIR="dat"
    _USE_MATH_DEFINES
    _CRT_SECURE_NO_WARNINGS
    _CRT_NONSTDC_NO_WARNINGS)
target_link_libraries(${MERITOUS_TARGET} PRIVATE
    SDL2_mixer::SDL2_mixer-static SDL2_image::SDL2_image-static SDL2::SDL2-static
    ${MERITOUS_ZLIB})
if(NOT MSVC)
    target_link_libraries(${MERITOUS_TARGET} PRIVATE m)
endif()
if(ANDROID)
    target_link_libraries(${MERITOUS_TARGET} PRIVATE android log)
endif()

# Desktop: copy the data folder next to the executable.
if(NOT ANDROID)
    add_custom_command(TARGET meritous POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/dat $<TARGET_FILE_DIR:meritous>/dat)
endif()
