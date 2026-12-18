# FTL: Rewind: dbghelp.dll, which FTLGame.exe loads from its own folder (src/Start.cpp), or on Linux FTLRewind.so,
# preloaded into FTL.amd64. Built in the hs-devcontainer image with the toolchains in base/toolchain:
# clang for i686-w64-windows-gnu with MinGW's libraries, or clang for x86_64 Linux with GCC 4.8's libraries (the old
# string ABI, as FTL.amd64 has): the compiler and flags FTL's own code was built with, so the game's floating point and
# memory stay as they were.
cmake_minimum_required(VERSION 3.18)
project(FTLRewind C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ZLIB REQUIRED)
if(WIN32)
    find_package(OpenGL REQUIRED)
endif()
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# REWIND_LAZY_IMAGES (every build): FTL's images load the first time the game asks for one, not all at the start (the
# game starts seconds sooner, a demo watched in the browser most of all), and its image table lies outside the arena
# and the snapshots (src/RewindImages.cpp).
#
# The web player's build (REWIND_WEB; tools/build.sh with REWIND_PLATFORM=web: build/web/dbghelp.dll): the web player
# (a repository of its own) runs FTLGame.exe and this DLL translated into WebAssembly in a browser. Only the builds it
# plays (Steam's 1.6.14 and 1.6.22, whose code the site serves), and with:
# - REWIND_PAGE_COMPARE: the arena's pages written since a moment are those that differ from its shadow, compared, not
#   those Windows' write watch reports (the browser has none to give).
# It can be switched on in the Windows build too, to try it in the game (tools/build.sh's web-dev).
option(REWIND_WEB "The web player's build" OFF)
option(REWIND_LAZY_IMAGES "FTL's images loaded as the game first asks for them" ON)
option(REWIND_PAGE_COMPARE "The arena's written pages found by comparison with its shadow" ${REWIND_WEB})

# One module for every FTL build of the platform: dbghelp.dll for FTLGame.exe 1.6.9, 1.6.12 (Epic), 1.6.13 (GOG), 1.6.14 and 1.6.22 (32-bit
# Windows), FTLRewind.so for Steam's Linux FTL.amd64 1.6.13 (its 32-bit build is left out: its function lists are half
# complete). The builds lay FTL's structures out differently (FTLGameStripped.h's "#ifdef FTL_1_6_9" parts move every
# field after them, in CApp, MainMenu and CommandGui among others) and their functions are at other places, so Rewind's
# code, FTL's definitions generated from that build's function lists (base/libzhlgen) and the hook runtime are
# compiled once per build, each copy in a namespace of its own (ftl_1_6_9, ...: src/Prelude.h). src/Start.cpp tells
# which build runs, and only that copy does anything.
if(WIN32)
    set(REWIND_FTL_LISTS "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/functions/win32")
    set(REWIND_FTL_PLATFORM Win32)
    set(REWIND_FTL_TRIPLE i386-w64-mingw32)
    if(REWIND_WEB)
        set(REWIND_FTL_VERSIONS 1.6.14 1.6.22)
    else()
        set(REWIND_FTL_VERSIONS 1.6.9 1.6.12 1.6.13 1.6.14 1.6.22)
    endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(REWIND_FTL_LISTS "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/functions/ELF_amd64")
    set(REWIND_FTL_PLATFORM ELF64)
    set(REWIND_FTL_TRIPLE x86_64-pc-linux)
    set(REWIND_FTL_VERSIONS 1.6.13)
else()
    message(FATAL_ERROR "FTL: Rewind builds for 32-bit Windows and for amd64 Linux")
endif()
set(REWIND_FTL_GENERATED "FTLGame${REWIND_FTL_PLATFORM}")
find_program(REWIND_LUA NAMES lua5.3 lua REQUIRED)

# Rewind's own sources, in name order (the order their hooks register in), and the hook runtime. (Not src/Start.cpp
# and src/End.cpp: once, around the copies. Linux's start, a constructor in place of DllMain, last: it runs after every
# hook has registered.)
file(GLOB REWIND_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/Rewind*.cpp")
# The ports of FTL Hindsight's save parser and tracker (src/RewindHindsight.h): no FTL in them, compiled once, outside
# the copies' namespaces (src/Prelude.h includes their header first, so every copy has ::Rewind::Hindsight).
set(REWIND_HINDSIGHT_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/RewindHindsightParse.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/RewindHindsightTrack.cpp"
)
list(REMOVE_ITEM REWIND_SOURCES ${REWIND_HINDSIGHT_SOURCES})
list(APPEND REWIND_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/base/zhl/zhl.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/base/zhl/zhl_definitions.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/base/zhl/SigScan.cpp"
)
if(NOT WIN32)
    list(APPEND REWIND_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/RewindStart.cpp")
endif()
# C functions, once, for every copy: musl's math (src/musl) and the hook runtime's disassembler (hde).
file(GLOB REWIND_MUSL CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/musl/*.cpp")
list(APPEND REWIND_MUSL "${CMAKE_CURRENT_SOURCE_DIR}/base/third_party/detours/hde.cpp")

set(REWIND_INCLUDES
    "${CMAKE_CURRENT_SOURCE_DIR}/src"                          # "Rewind.h", "Global.h", "Prelude.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/base"                         # "FTLGame.h", "helpers/PALMemoryProtection.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/base/zhl"                     # "zhl.h", "SigScan.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/base/third_party/detours"     # "detours.h", "hde.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/base/third_party/rapidxml"    # "rapidxml.hpp"
)
set(REWIND_OPTIONS
    -msse -msse2 -mfpmath=sse
    -Werror=narrowing
    -Werror=return-type
    # FTL's code calls methods on null pointers that check for it (ShipSystem::GetPowerCap)
    -fno-delete-null-pointer-checks
    -std=c++11
    -include "${CMAKE_CURRENT_SOURCE_DIR}/src/Prelude.h"
)
set(REWIND_DEFINITIONS _REENTRANT)
# Steam's 1.6.13 (FTL.amd64): its options screen has the achievements' sync button (the header's
# Steam1613OptionsScreenStructAdditions, in OptionsScreen and so in MainMenu, CApp and CommandGui).
if(NOT WIN32)
    list(APPEND REWIND_DEFINITIONS STEAM_1_6_13_BUILD)
endif()
# REWIND_HINDSIGHT (all but the web player's build): a demo's run exported into FTL Hindsight's database
# (src/RewindHindsight.cpp), with SQLite (base/third_party/sqlite: its amalgamation, public domain). SQLite is a
# library, linked after End.cpp: what it allocates is outside the arena and the snapshots (RewindMemory.cpp).
if(REWIND_WEB)
    list(FILTER REWIND_SOURCES EXCLUDE REGEX "/src/RewindHindsight\\.cpp$")
else()
    list(APPEND REWIND_DEFINITIONS REWIND_HINDSIGHT)
    list(APPEND REWIND_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/base/third_party/sqlite")
    add_library(rewind_sqlite STATIC "${CMAKE_CURRENT_SOURCE_DIR}/base/third_party/sqlite/sqlite3.c")
    set_target_properties(rewind_sqlite PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_definitions(rewind_sqlite PRIVATE SQLITE_DQS=0 SQLITE_THREADSAFE=2 SQLITE_DEFAULT_MEMSTATUS=0
                               SQLITE_OMIT_LOAD_EXTENSION SQLITE_OMIT_DEPRECATED SQLITE_OMIT_SHARED_CACHE)
    target_compile_options(rewind_sqlite PRIVATE -O2 -w)
endif()
# REWIND_MODS (all but the web player's build): mods made into a game file (src/RewindMods.cpp, the MODS tab), by the
# mod engine (src/ModEngine.cpp): no FTL in it, compiled once, outside the copies' namespaces (src/Prelude.h includes
# its header first, so every copy has ::Rewind::ModEngine).
if(REWIND_WEB)
    list(FILTER REWIND_SOURCES EXCLUDE REGEX "/src/RewindMods\\.cpp$")
else()
    list(APPEND REWIND_DEFINITIONS REWIND_MODS)
endif()
# REWIND_REPORTS (all but the web player's build): a run's report, one HTML file of a demo (src/RewindReport.cpp, the
# demo browser's REPORT). Its template and the numbers a run is compared with come from the demo site's build
# (src/RewindReportPage.inc, src/RewindReportMeans.inc), in src/ReportPage.cpp: no FTL in it, compiled once, outside
# the copies' namespaces (src/Prelude.h includes its header first, so every copy has ::Rewind::ReportPage).
if(REWIND_WEB)
    list(FILTER REWIND_SOURCES EXCLUDE REGEX "/src/RewindReport\\.cpp$")
else()
    list(APPEND REWIND_DEFINITIONS REWIND_REPORTS)
endif()
foreach(feature REWIND_WEB REWIND_LAZY_IMAGES REWIND_PAGE_COMPARE)
    if(${feature})
        list(APPEND REWIND_DEFINITIONS ${feature})
    endif()
endforeach()

# Per FTL build: its definitions (generated/<version>/), and two object libraries in a namespace of their own: the
# definitions, and Rewind's code with the hook runtime. Each source goes in through a small file of its own,
# "namespace ftl_<version> { #include <source> }"; src/Prelude.h, included first, keeps the system's headers outside.
set(REWIND_DEFINITION_OBJECTS)
set(REWIND_CODE_OBJECTS)
foreach(version ${REWIND_FTL_VERSIONS})
    string(REPLACE "." "_" id "${version}")
    string(REPLACE "." "" number "${version}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated/${version}")
    file(GLOB zhl CONFIGURE_DEPENDS "${REWIND_FTL_LISTS}/${version}/*.zhl")
    add_custom_command(
        OUTPUT "${generated}/${REWIND_FTL_GENERATED}.cpp" "${generated}/${REWIND_FTL_GENERATED}.h"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${generated}"
        # (It names every file it writes: all of them, every time.)
        COMMAND sh -c "\"$0\" parsefuncs.lua \"$1\" \"$2\" \"$3\" \"$4\" \"$5\" \"$6\" > /dev/null"
            ${REWIND_LUA}
            "${REWIND_FTL_LISTS}/FTLGameStripped.h" "${REWIND_FTL_LISTS}/${version}"
            "${generated}/${REWIND_FTL_GENERATED}.cpp" "${generated}/${REWIND_FTL_GENERATED}.h"
            ${REWIND_FTL_TRIPLE} "${version}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua"
        DEPENDS ${zhl} "${REWIND_FTL_LISTS}/FTLGameStripped.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua/parsefuncs.lua"
            "${CMAKE_CURRENT_SOURCE_DIR}/base/libzhlgen/lua/cparser.lua"
        COMMENT "Generating FTL's definitions for ${version} (${REWIND_FTL_GENERATED}.h, .cpp)"
        VERBATIM
    )
    set(wrapped_definitions "${generated}/wrap/${REWIND_FTL_GENERATED}.cpp")
    file(CONFIGURE OUTPUT "${wrapped_definitions}"
         CONTENT "namespace ftl_${id} {\n#include \"${generated}/${REWIND_FTL_GENERATED}.cpp\"\n}\n" @ONLY)
    set_source_files_properties("${wrapped_definitions}" PROPERTIES OBJECT_DEPENDS "${generated}/${REWIND_FTL_GENERATED}.cpp")
    set(wrapped_code)
    foreach(source ${REWIND_SOURCES})
        get_filename_component(name "${source}" NAME)
        set(wrapper "${generated}/wrap/${name}")
        file(CONFIGURE OUTPUT "${wrapper}" CONTENT "namespace ftl_${id} {\n#include \"${source}\"\n}\n" @ONLY)
        set_source_files_properties("${wrapper}" PROPERTIES OBJECT_DEPENDS "${generated}/${REWIND_FTL_GENERATED}.h")
        list(APPEND wrapped_code "${wrapper}")
    endforeach()
    foreach(part definitions code)
        set(target "rewind_${part}_${id}")
        if(part STREQUAL "definitions")
            # (The generated files themselves only as dependencies: compiled through the wrapper.)
            set_source_files_properties("${generated}/${REWIND_FTL_GENERATED}.cpp" "${generated}/${REWIND_FTL_GENERATED}.h"
                                        PROPERTIES HEADER_FILE_ONLY ON)
            add_library(${target} OBJECT "${wrapped_definitions}" "${generated}/${REWIND_FTL_GENERATED}.cpp"
                        "${generated}/${REWIND_FTL_GENERATED}.h")
            list(APPEND REWIND_DEFINITION_OBJECTS "$<TARGET_OBJECTS:${target}>")
        else()
            add_library(${target} OBJECT ${wrapped_code})
            add_dependencies(${target} rewind_definitions_${id})
            list(APPEND REWIND_CODE_OBJECTS "$<TARGET_OBJECTS:${target}>")
        endif()
        set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
        target_include_directories(${target} PRIVATE ${REWIND_INCLUDES} "${generated}")
        target_compile_options(${target} PRIVATE ${REWIND_OPTIONS})
        target_compile_definitions(${target} PRIVATE ${REWIND_DEFINITIONS} FTL_${id} REWIND_FTL_VERSION="${version}"
                                   REWIND_GAME_BUILD=${number})
        target_link_libraries(${target} PRIVATE ZLIB::ZLIB)
    endforeach()
endforeach()

# Start.cpp and End.cpp mark where Rewind's own variables and code begin and end: the link order is the generated
# definitions, Start, Rewind's code (every copy), musl, End, then the libraries.
foreach(part Start End)
    add_library(rewind_${part} OBJECT "src/${part}.cpp")
    set_target_properties(rewind_${part} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(rewind_${part} PRIVATE ${REWIND_INCLUDES})
    target_compile_options(rewind_${part} PRIVATE ${REWIND_OPTIONS})
    target_compile_definitions(rewind_${part} PRIVATE ${REWIND_DEFINITIONS})
    target_link_libraries(rewind_${part} PRIVATE ZLIB::ZLIB)
endforeach()
add_library(rewind_musl OBJECT ${REWIND_MUSL})
set_target_properties(rewind_musl PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(rewind_musl PRIVATE ${REWIND_INCLUDES})
target_compile_options(rewind_musl PRIVATE -msse -msse2 -mfpmath=sse -fno-delete-null-pointer-checks -std=c++11)

set(REWIND_HINDSIGHT_OBJECTS)
if(NOT REWIND_WEB)
    add_library(rewind_hindsight OBJECT ${REWIND_HINDSIGHT_SOURCES})
    set_target_properties(rewind_hindsight PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(rewind_hindsight PRIVATE ${REWIND_INCLUDES})
    target_compile_options(rewind_hindsight PRIVATE ${REWIND_OPTIONS})
    target_compile_definitions(rewind_hindsight PRIVATE ${REWIND_DEFINITIONS})
    target_link_libraries(rewind_hindsight PRIVATE ZLIB::ZLIB)
    set(REWIND_HINDSIGHT_OBJECTS "$<TARGET_OBJECTS:rewind_hindsight>")
endif()

set(REWIND_MODS_OBJECTS)
if(NOT REWIND_WEB)
    add_library(rewind_modengine OBJECT "${CMAKE_CURRENT_SOURCE_DIR}/src/ModEngine.cpp")
    set_target_properties(rewind_modengine PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(rewind_modengine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_options(rewind_modengine PRIVATE -msse -msse2 -mfpmath=sse -std=c++11 -Wall -Wextra)
    set(REWIND_MODS_OBJECTS "$<TARGET_OBJECTS:rewind_modengine>")
endif()

set(REWIND_REPORT_OBJECTS)
if(NOT REWIND_WEB)
    add_library(rewind_reportpage OBJECT "${CMAKE_CURRENT_SOURCE_DIR}/src/ReportPage.cpp")
    set_target_properties(rewind_reportpage PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(rewind_reportpage PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_options(rewind_reportpage PRIVATE -msse -msse2 -mfpmath=sse -std=c++11 -Wall -Wextra)
    set(REWIND_REPORT_OBJECTS "$<TARGET_OBJECTS:rewind_reportpage>")
endif()

add_library(FTLRewind SHARED
    ${REWIND_DEFINITION_OBJECTS}
    $<TARGET_OBJECTS:rewind_Start>
    ${REWIND_CODE_OBJECTS}
    ${REWIND_HINDSIGHT_OBJECTS}
    ${REWIND_MODS_OBJECTS}
    ${REWIND_REPORT_OBJECTS}
    $<TARGET_OBJECTS:rewind_musl>
    $<TARGET_OBJECTS:rewind_End>
)
set_target_properties(FTLRewind PROPERTIES LINKER_LANGUAGE CXX PREFIX "")
if(WIN32)
    # dbghelp.dll: the name FTLGame.exe imports (src/Start.cpp), with dbghelp's six functions (src/dbghelp.def).
    set_target_properties(FTLRewind PROPERTIES OUTPUT_NAME "dbghelp")
    set_property(TARGET FTLRewind APPEND_STRING PROPERTY LINK_FLAGS " ${CMAKE_CURRENT_SOURCE_DIR}/src/dbghelp.def")
    set_property(TARGET FTLRewind APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/dbghelp.def")
else()
    set_target_properties(FTLRewind PROPERTIES OUTPUT_NAME "FTLRewind")
endif()
if(NOT WIN32)
    # Nothing exported (src/linux/exports.map): a preloaded library's symbols would replace glibc's for the whole game.
    # The C++ library inside, as on Windows: what it allocates and frees goes through FTLRewind.so's imports, which the
    # arena takes over (RewindMemory.cpp). The linker's map (FTLRewind.map) shows the layout Start.cpp and End.cpp mark.
    set_property(TARGET FTLRewind APPEND_STRING PROPERTY LINK_FLAGS
        " -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/src/linux/exports.map -static-libstdc++ -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/FTLRewind.map")
    set_property(TARGET FTLRewind APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/linux/exports.map")
else()
    # The linker's map (dbghelp.map), to check the layout Start.cpp and End.cpp mark.
    set_property(TARGET FTLRewind APPEND_STRING PROPERTY LINK_FLAGS " -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/dbghelp.map")
endif()
if(NOT REWIND_WEB)
    target_link_libraries(FTLRewind PRIVATE rewind_sqlite)
endif()
if(WIN32)
    target_link_libraries(FTLRewind PRIVATE ZLIB::ZLIB OpenGL::GL Threads::Threads)
else()
    # OpenGL's and SDL's functions come from the game, which has them loaded (SDL is inside FTL.amd64).
    target_link_libraries(FTLRewind PRIVATE ZLIB::ZLIB Threads::Threads ${CMAKE_DL_LIBS})
endif()
