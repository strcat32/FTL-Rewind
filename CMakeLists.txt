# FTL: Rewind: FTLRewind.dll, the module FTL loads (through the loader in loader/, built by tools/build.sh).
# Built in the hs-devcontainer image (clang for i686-w64-windows-gnu with MinGW's libraries), with the toolchain in
# base/toolchain: the compiler and flags FTL's own code was built with, so the game's floating point and memory stay
# as they were.
cmake_minimum_required(VERSION 3.18)
project(FTLRewind CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ZLIB REQUIRED)
find_package(OpenGL REQUIRED)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# FTL's structures and functions (base/libzhlgen: the generator and the function lists), for the game build
# Rewind runs on: generated into the build folder. One build of Rewind per build of FTL (-DREWIND_FTL_VERSION=1.6.22,
# tools/build.sh): its function lists, its structures (the header's "#ifdef FTL_1_6_22" parts) and its code (the same
# macro, FTL_1_6_22, and REWIND_FTL_VERSION, the version as a string).
set(REWIND_FTL_LISTS "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/functions/win32")
set(REWIND_FTL_VERSION "1.6.9" CACHE STRING "The FTL build Rewind is built for (1.6.9, 1.6.14 or 1.6.22)")
string(REPLACE "." "_" REWIND_FTL_MACRO "FTL_${REWIND_FTL_VERSION}")
set(REWIND_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
find_program(REWIND_LUA NAMES lua5.3 lua REQUIRED)
file(GLOB REWIND_FTL_ZHL CONFIGURE_DEPENDS "${REWIND_FTL_LISTS}/${REWIND_FTL_VERSION}/*.zhl")
add_custom_command(
    OUTPUT "${REWIND_GENERATED}/FTLGameWin32.cpp" "${REWIND_GENERATED}/FTLGameWin32.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${REWIND_GENERATED}"
    # (It names every file it writes: all of them, every time.)
    COMMAND sh -c "\"$0\" parsefuncs.lua \"$1\" \"$2\" \"$3\" \"$4\" i386-w64-mingw32 \"$5\" > /dev/null"
        ${REWIND_LUA}
        "${REWIND_FTL_LISTS}/FTLGameStripped.h" "${REWIND_FTL_LISTS}/${REWIND_FTL_VERSION}"
        "${REWIND_GENERATED}/FTLGameWin32.cpp" "${REWIND_GENERATED}/FTLGameWin32.h" "${REWIND_FTL_VERSION}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua"
    DEPENDS ${REWIND_FTL_ZHL} "${REWIND_FTL_LISTS}/FTLGameStripped.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua/parsefuncs.lua"
        "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua/cparser.lua"
    COMMENT "Generating FTL's definitions for ${REWIND_FTL_VERSION} (FTLGameWin32.h, FTLGameWin32.cpp)"
    VERBATIM
)

# Rewind's own sources, in name order (the order their hooks register in), then the hook runtime.
file(GLOB REWIND_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/musl/*.cpp"
)
add_library(FTLRewind SHARED
    "${REWIND_GENERATED}/FTLGameWin32.cpp"
    ${REWIND_SOURCES}
    base/zhl/zhl.cpp
    base/zhl/zhl_definitions.cpp
    base/zhl/SigScan.cpp
    base/third_party/detours/hde.cpp
)
# FTLRewind.dll, not libFTLRewind.dll
set_target_properties(FTLRewind PROPERTIES PREFIX "" OUTPUT_NAME "FTLRewind")

target_include_directories(FTLRewind PRIVATE
    src                          # "Rewind.h", "Global.h"
    base                         # "FTLGame.h", "helpers/PALMemoryProtection.h"
    base/zhl                     # "zhl.h", "SigScan.h"
    base/third_party/detours     # "detours.h", "hde.h"
    base/third_party/rapidxml    # "rapidxml.hpp" (the generated header includes it)
    "${REWIND_GENERATED}"        # "FTLGameWin32.h"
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
target_link_libraries(FTLRewind PRIVATE ZLIB::ZLIB OpenGL::GL Threads::Threads)
