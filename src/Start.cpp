// FTL: Rewind's module, the part there is once: everything else (Rewind's code, FTL's generated definitions, the hook
// runtime) is compiled once per FTL build, each copy in a namespace of its own (ftl_1_6_9, ftl_1_6_14, ftl_1_6_22;
// on Linux ftl_1_6_13), and only the copy for the game that runs does anything (RewindGameBuild).
//
// On Windows the module is dbghelp.dll: FTLGame.exe imports a DLL of that name and Windows looks for it in the game's
// folder first, so FTL: Rewind loads with the game, before FTL's own start-up code (its static constructors): its
// allocator then has all of the game's memory. FTL's six calls into dbghelp (its crash handler's stack walk) go on to
// Windows' own dbghelp.dll (src/dbghelp.def exports them).
#include "Prelude.h"

// The first of FTL: Rewind's own variables, initialized and zero-initialized (src/End.cpp has the last): a memory
// snapshot holds what lies between (RewindMemory.cpp). The linker lays objects out in link order (CMakeLists.txt):
// FTL's generated definitions (constant after start-up) before this file, Rewind's own after it, its libraries' last.
extern "C"
{
    __attribute__((used)) char RewindDataBegin[16] = {1};
    __attribute__((used)) char RewindBssBegin[16];
}

// The FTL build that runs, from its executable as loaded: no file is read (this runs before anything else of Rewind).
static int g_gameBuild = -1;

extern "C" int RewindGameBuild()
{
    if (g_gameBuild >= 0) return g_gameBuild;
#ifdef _WIN32
    // Steam's 1.6.14 and 1.6.22, and 1.6.9 as Hyperspace's downgrade makes it (with its debug information, or without
    // it as FTL-Version-Rollback's patch leaves it), by their headers. Any other: none (DllMain says so and stops).
    const uint8_t *exe = (const uint8_t *)GetModuleHandleA(nullptr);
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(exe + ((const IMAGE_DOS_HEADER *)exe)->e_lfanew);
    DWORD stamp = nt->FileHeader.TimeDateStamp, size = nt->OptionalHeader.SizeOfImage;
    if (stamp == 0x6978a25d && size == 0x0792f000) g_gameBuild = FTL_BUILD_1_6_22;
    else if (stamp == 0 && size == 0x00b77000) g_gameBuild = FTL_BUILD_1_6_14;
    else if (stamp == 0x5bf2ef92 || (stamp == 0x6aad21c6 && size == 0x00b27000)) g_gameBuild = FTL_BUILD_1_6_9;
    else g_gameBuild = FTL_BUILD_NONE;
#else
    g_gameBuild = FTL_BUILD_1_6_13;
#endif
    return g_gameBuild;
}

extern "C" void *RewindSelf()
{
#ifdef _WIN32
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)&RewindSelf, &self);
    return self;
#else
    Dl_info info;
    return dladdr((void *)&RewindSelf, &info) ? info.dli_fbase : nullptr;
#endif
}

// FTL: Rewind's operator new allocates through the module's malloc import, which the arena takes over: as Rewind's own
// code, not its libraries', its allocations are the game's (RewindMemory.cpp, ForArena). Like everything here, it
// stays inside the module (Linux: src/linux/exports.map).
void *operator new(size_t n)
{
    void *p = std::malloc(n ? n : 1);
    if (!p) std::abort();
    return p;
}
void *operator new[](size_t n) { return operator new(n); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, size_t) noexcept { std::free(p); }
void operator delete[](void *p, size_t) noexcept { std::free(p); }

#ifdef _WIN32
// Each copy's start (RewindBase.cpp): the hook runtime, the game folder's own lock, no controllers.
namespace ftl_1_6_9 { void RewindAttach(bool withTheGame); }
namespace ftl_1_6_14 { void RewindAttach(bool withTheGame); }
namespace ftl_1_6_22 { void RewindAttach(bool withTheGame); }

extern "C" BOOL APIENTRY DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)module;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    // (Windows passes a non-null "reserved" when it loads the DLL as an import: with the game, before its start-up.)
    bool withTheGame = reserved != nullptr;
    switch (RewindGameBuild())
    {
    case FTL_BUILD_1_6_9: ftl_1_6_9::RewindAttach(withTheGame); break;
    case FTL_BUILD_1_6_14: ftl_1_6_14::RewindAttach(withTheGame); break;
    case FTL_BUILD_1_6_22: ftl_1_6_22::RewindAttach(withTheGame); break;
    default:
        // (Before FTL has started anything: its memory map, its allocator and its functions would be another build's.)
        MessageBoxA(nullptr,
                    "FTL: Rewind doesn't know this FTL (FTLGame.exe), so it can't start.\n\n"
                    "It runs with Steam's FTL 1.6.14 or 1.6.22, or FTL 1.6.9 as FTL: Hyperspace's installer leaves it. "
                    "Install FTL: Rewind again from one of those (INSTALL.md says how).",
                    "FTL: Rewind", MB_OK | MB_ICONERROR);
        TerminateProcess(GetCurrentProcess(), 1);
        break;
    }
    return TRUE;
}

// Windows' own dbghelp.dll's function of that name, loaded the first time one is called.
static FARPROC RealDbghelp(const char *name)
{
    static HMODULE real = nullptr;
    if (!real)
    {
        char path[MAX_PATH];
        UINT n = GetSystemDirectoryA(path, MAX_PATH - 16);
        if (!n || n >= MAX_PATH - 16) return nullptr;
        lstrcatA(path, "\\dbghelp.dll");
        real = LoadLibraryA(path);
        if (!real) return nullptr;
    }
    return GetProcAddress(real, name);
}

// (Their parameters as dbghelp.h has them, the structures by pointer: they are only passed on.)
extern "C" BOOL WINAPI RewindStackWalk(DWORD machine, HANDLE process, HANDLE thread, void *frame, void *context,
                                       void *readMemory, void *functionTableAccess, void *getModuleBase,
                                       void *translateAddress)
{
    auto f = (BOOL(WINAPI *)(DWORD, HANDLE, HANDLE, void *, void *, void *, void *, void *, void *))RealDbghelp("StackWalk");
    return f ? f(machine, process, thread, frame, context, readMemory, functionTableAccess, getModuleBase, translateAddress) : FALSE;
}

extern "C" BOOL WINAPI RewindSymCleanup(HANDLE process)
{
    auto f = (BOOL(WINAPI *)(HANDLE))RealDbghelp("SymCleanup");
    return f ? f(process) : FALSE;
}

extern "C" void *WINAPI RewindSymFunctionTableAccess(HANDLE process, DWORD address)
{
    auto f = (void *(WINAPI *)(HANDLE, DWORD))RealDbghelp("SymFunctionTableAccess");
    return f ? f(process, address) : nullptr;
}

extern "C" DWORD WINAPI RewindSymGetModuleBase(HANDLE process, DWORD address)
{
    auto f = (DWORD(WINAPI *)(HANDLE, DWORD))RealDbghelp("SymGetModuleBase");
    return f ? f(process, address) : 0;
}

extern "C" BOOL WINAPI RewindSymGetSymFromAddr(HANDLE process, DWORD address, DWORD *displacement, void *symbol)
{
    auto f = (BOOL(WINAPI *)(HANDLE, DWORD, DWORD *, void *))RealDbghelp("SymGetSymFromAddr");
    return f ? f(process, address, displacement, symbol) : FALSE;
}

extern "C" BOOL WINAPI RewindSymInitialize(HANDLE process, const char *searchPath, BOOL invadeProcess)
{
    auto f = (BOOL(WINAPI *)(HANDLE, const char *, BOOL))RealDbghelp("SymInitialize");
    return f ? f(process, searchPath, invadeProcess) : FALSE;
}
#endif
