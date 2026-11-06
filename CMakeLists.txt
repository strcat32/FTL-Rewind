# FTL: Rewind: FTLRewind.dll, the module FTL loads (through the loader in loader/, built by tools/build.sh), or on
# Linux FTLRewind.so, preloaded into FTL.amd64. Built in the hs-devcontainer image with the toolchains in base/toolchain:
# clang for i686-w64-windows-gnu with MinGW's libraries, or clang for x86_64 Linux with GCC 4.8's libraries (the old
# string ABI, as FTL.amd64 has): the compiler and flags FTL's own code was built with, so the game's floating point and
# memory stay as they were.
cmake_minimum_required(VERSION 3.18)
project(FTLRewind CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ZLIB REQUIRED)
if(WIN32)
    find_package(OpenGL REQUIRED)
endif()
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# FTL's structures and functions (base/libzhlgen: the generator and the function lists), for the game build
# Rewind runs on: generated into the build folder. One build of Rewind per build of FTL (-DREWIND_FTL_VERSION=1.6.22,
# tools/build.sh): its function lists, its structures (the header's "#ifdef FTL_1_6_22" parts) and its code (the same
# macro, FTL_1_6_22, and REWIND_FTL_VERSION, the version as a string).
# Windows: FTLGame.exe, 32-bit (1.6.9, 1.6.14, 1.6.22). Linux: Steam's FTL.amd64 (1.6.13); its 32-bit build is left
# out (its function lists are half complete).
if(WIN32)
    set(REWIND_FTL_LISTS "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/functions/win32")
    set(REWIND_FTL_PLATFORM Win32)
    set(REWIND_FTL_TRIPLE i386-w64-mingw32)
    set(REWIND_FTL_DEFAULT 1.6.9)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(REWIND_FTL_LISTS "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/functions/ELF_amd64")
    set(REWIND_FTL_PLATFORM ELF64)
    set(REWIND_FTL_TRIPLE x86_64-pc-linux)
    set(REWIND_FTL_DEFAULT 1.6.13)
else()
    message(FATAL_ERROR "FTL: Rewind builds for 32-bit Windows and for amd64 Linux")
endif()
set(REWIND_FTL_VERSION "${REWIND_FTL_DEFAULT}" CACHE STRING "The FTL build Rewind is built for (1.6.9, 1.6.14 or 1.6.22; Linux: 1.6.13)")
string(REPLACE "." "_" REWIND_FTL_MACRO "FTL_${REWIND_FTL_VERSION}")
set(REWIND_FTL_GENERATED "FTLGame${REWIND_FTL_PLATFORM}")
set(REWIND_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
find_program(REWIND_LUA NAMES lua5.3 lua REQUIRED)
file(GLOB REWIND_FTL_ZHL CONFIGURE_DEPENDS "${REWIND_FTL_LISTS}/${REWIND_FTL_VERSION}/*.zhl")
add_custom_command(
    OUTPUT "${REWIND_GENERATED}/${REWIND_FTL_GENERATED}.cpp" "${REWIND_GENERATED}/${REWIND_FTL_GENERATED}.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${REWIND_GENERATED}"
    # (It names every file it writes: all of them, every time.)
    COMMAND sh -c "\"$0\" parsefuncs.lua \"$1\" \"$2\" \"$3\" \"$4\" \"$5\" \"$6\" > /dev/null"
        ${REWIND_LUA}
        "${REWIND_FTL_LISTS}/FTLGameStripped.h" "${REWIND_FTL_LISTS}/${REWIND_FTL_VERSION}"
        "${REWIND_GENERATED}/${REWIND_FTL_GENERATED}.cpp" "${REWIND_GENERATED}/${REWIND_FTL_GENERATED}.h"
        ${REWIND_FTL_TRIPLE} "${REWIND_FTL_VERSION}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua"
    DEPENDS ${REWIND_FTL_ZHL} "${REWIND_FTL_LISTS}/FTLGameStripped.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua/parsefuncs.lua"
        "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua/cparser.lua"
    COMMENT "Generating FTL's definitions for ${REWIND_FTL_VERSION} (${REWIND_FTL_GENERATED}.h, .cpp)"
    VERBATIM
)

# Rewind's own sources, in name order (the order their hooks register in), then the hook runtime.
file(GLOB REWIND_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/musl/*.cpp"
)
add_library(FTLRewind SHARED
    "${REWIND_GENERATED}/${REWIND_FTL_GENERATED}.cpp"
    ${REWIND_SOURCES}
    base/zhl/zhl.cpp
    base/zhl/zhl_definitions.cpp
    base/zhl/SigScan.cpp
    base/third_party/detours/hde.cpp
)
# Linux: the start (a constructor in place of DllMain), linked last so that it runs after every hook has registered.
if(NOT WIN32)
    target_sources(FTLRewind PRIVATE src/linux/RewindStart.cpp)
endif()
# FTLRewind.dll (FTLRewind.so), not libFTLRewind.dll
set_target_properties(FTLRewind PROPERTIES PREFIX "" OUTPUT_NAME "FTLRewind")

target_include_directories(FTLRewind PRIVATE
    src                          # "Rewind.h", "Global.h"
    base                         # "FTLGame.h", "helpers/PALMemoryProtection.h"
    base/zhl                     # "zhl.h", "SigScan.h"
    base/third_party/detours     # "detours.h", "hde.h"
    base/third_party/rapidxml    # "rapidxml.hpp" (the generated header includes it)
    "${REWIND_GENERATED}"        # "FTLGameWin32.h" or "FTLGameELF64.h"
)
target_compile_features(FTLRewind PRIVATE cxx_std_11)
target_compile_options(FTLRewind PRIVATE
    -msse -msse2 -mfpmath=sse
    -Werror=narrowing
    -Werror=return-type
    # FTL's code calls methods on null pointers that check for it (ShipSystem::GetPowerCap)
    -fno-delete-null-pointer-checks
    -std=c++11
)
target_compile_definitions(FTLRewind PRIVATE _REENTRANT ${REWIND_FTL_MACRO} REWIND_FTL_VERSION="${REWIND_FTL_VERSION}")
# Steam's 1.6.13 (FTL.amd64): its options screen has the achievements' sync button (the header's
# Steam1613OptionsScreenStructAdditions, in OptionsScreen and so in MainMenu, CApp and CommandGui).
if(NOT WIN32)
    target_compile_definitions(FTLRewind PRIVATE STEAM_1_6_13_BUILD)
    # Nothing exported (src/linux/exports.map): a preloaded library's symbols would replace glibc's for the whole game.
    # The C++ library inside, as in FTLRewind.dll: what it allocates and frees goes through FTLRewind.so's imports,
    # which the arena takes over (RewindMemory.cpp). The linker's map (FTLRewind.map) gives the memory map
    # (tools/memory-map.py) Rewind's own variables and its libraries' code.
    set_property(TARGET FTLRewind APPEND_STRING PROPERTY LINK_FLAGS
        " -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/src/linux/exports.map -static-libstdc++ -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/FTLRewind.map")
    set_property(TARGET FTLRewind APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/exports.map")
endif()
if(WIN32)
    target_link_libraries(FTLRewind PRIVATE ZLIB::ZLIB OpenGL::GL Threads::Threads)
else()
    # OpenGL's and SDL's functions come from the game, which has them loaded (SDL is inside FTL.amd64).
    target_link_libraries(FTLRewind PRIVATE ZLIB::ZLIB Threads::Threads ${CMAKE_DL_LIBS})
endif()
