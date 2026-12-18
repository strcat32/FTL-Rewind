// Every system and library header FTL: Rewind's code uses, included first in each of its files (CMakeLists.txt,
// -include). Rewind's code and FTL's generated definitions are compiled once per FTL build, each copy in a namespace
// of its own (ftl_1_6_9, ...): these headers must be outside it, and their include guards then keep them there.
#pragma once

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <io.h>
#include <GL/gl.h>
#else
#include <dirent.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <link.h>
#include <malloc.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>
extern char **environ;   // (here, outside the copies' namespaces: RewindFiles.cpp)
#endif

#include <emmintrin.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cmath>
#include <csignal>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <queue>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

#include "rapidxml.hpp"

#ifdef REWIND_HINDSIGHT
// FTL Hindsight's database (src/RewindHindsight.cpp): SQLite, and the ports of Hindsight's parser and tracker, compiled
// once outside the copies (::Rewind::Hindsight).
#include "sqlite3.h"
#include "RewindHindsight.h"
#endif

#ifdef REWIND_MODS
// The mod engine (src/ModEngine.cpp), compiled once outside the copies (::Rewind::ModEngine).
#include "ModEngine.h"
#endif

#ifdef REWIND_REPORTS
// A run's report: its page's template (src/ReportPage.cpp), compiled once outside the copies (::Rewind::ReportPage).
#include "ReportPage.h"
#endif

// The FTL build this process runs (FTL_BUILD_1_6_9, ...; 0: none of Rewind's, and the game stops at once), from the
// game's executable as loaded (src/Start.cpp). Each copy of Rewind's code acts only when it is its own
// (REWIND_GAME_BUILD).
enum
{
    FTL_BUILD_NONE = 0,
    FTL_BUILD_1_6_9 = 169,
    FTL_BUILD_1_6_14 = 1614,
    FTL_BUILD_1_6_22 = 1622,
    FTL_BUILD_1_6_13 = 1613,   // Windows: GOG's FTLGame.exe; Linux: Steam's FTL.amd64
    FTL_BUILD_1_6_12 = 1612,   // the Epic Games Store's FTLGame.exe
};
extern "C" int RewindGameBuild();
// FTL: Rewind's own module (dbghelp.dll on Windows, FTLRewind.so on Linux) and its parts, as src/Start.cpp and
// src/End.cpp mark them: the linker lays objects out in link order, Rewind's first, its libraries' after.
extern "C" void *RewindSelf();
extern "C" char RewindDataBegin[], RewindDataEnd[], RewindBssBegin[], RewindBssEnd[];
extern "C" void RewindCodeEnd();
