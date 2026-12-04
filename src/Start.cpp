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

// The FTL build that runs, from its executable: its header as loaded says which build it claims to be, and its file's
// CRC-32 that it is that build, byte for byte. (This runs before anything else of Rewind: no allocation, Windows'
// calls only.) Rewind puts its hooks at fixed places of 1.6.14 and 1.6.22: an executable of the same header with
// other code would be changed in the wrong places.
static int g_gameBuild = -1;

#ifdef _WIN32
// The CRC-32 (zlib's) of the game's executable file; false if the file can't be read.
static bool GameFileCrc(uint32_t &crc)
{
    wchar_t path[1024];
    DWORD n = GetModuleFileNameW(nullptr, path, 1024);
    if (!n || n >= 1024) return false;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                              FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    unsigned char buffer[1 << 16];
    uLong sum = crc32(0L, Z_NULL, 0);
    DWORD got = 0;
    BOOL ok;
    while ((ok = ReadFile(file, buffer, sizeof(buffer), &got, nullptr)) && got > 0) sum = crc32(sum, buffer, got);
    CloseHandle(file);
    crc = (uint32_t)sum;
    return ok != FALSE;
}
#endif

extern "C" int RewindGameBuild()
{
    if (g_gameBuild >= 0) return g_gameBuild;
#ifdef _WIN32
    // Steam's 1.6.14 and 1.6.22, GOG's 1.6.13, Epic's 1.6.12, and 1.6.9 as Hyperspace's downgrade makes it (with its debug information, or without
    // it as FTL-Version-Rollback's patch leaves it), by their headers and their files' CRC-32. Any other: none
    // (DllMain says so and stops). (A file that can't be read at all, which the running game's should never be, is
    // taken by its header, as before 0.6.)
    static const struct
    {
        DWORD stamp, size;      // the header's TimeDateStamp and SizeOfImage
        uint32_t crc;           // the file's CRC-32
        int build;
    } KNOWN[] = {
        {0x6978a25d, 0x0792f000, 0xeea4a08f, FTL_BUILD_1_6_22},   // Steam's 1.6.22 (122,446,535 bytes)
        {0x00000000, 0x00b77000, 0x1199eeeb, FTL_BUILD_1_6_14},   // Steam's 1.6.14 (5,497,856 bytes)
#ifndef REWIND_WEB
        {0x5e5541c3, 0x07e87000, 0x39379d62, FTL_BUILD_1_6_13},   // GOG's 1.6.13 (128,019,802 bytes)
        {0x350734e5, 0x00b29000, 0xebfb6528, FTL_BUILD_1_6_12},   // Epic's 1.6.12 (5,178,880 bytes)
        {0x5bf2ef92, 0x07bac000, 0x37702bf9, FTL_BUILD_1_6_9},    // 1.6.9 with its debug information (125,087,845 bytes)
        {0x6aad21c6, 0x00b27000, 0xb0d039f4, FTL_BUILD_1_6_9},    // 1.6.9 without it (5,168,640 bytes)
#endif
    };
    const uint8_t *exe = (const uint8_t *)GetModuleHandleA(nullptr);
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(exe + ((const IMAGE_DOS_HEADER *)exe)->e_lfanew);
    DWORD stamp = nt->FileHeader.TimeDateStamp, size = nt->OptionalHeader.SizeOfImage;
    g_gameBuild = FTL_BUILD_NONE;
    for (const auto &known : KNOWN)
    {
        if (stamp != known.stamp || size != known.size) continue;
        // (Steam's two are one file each for everyone, and Rewind's hooks sit at fixed places in them: the file
        // must be that file. 1.6.9 is made on each player's PC by a downgrade, whose output may differ in bytes
        // that don't matter, and its hooks are found by their code: it is taken by its header.)
        uint32_t crc = 0;
        if (known.build == FTL_BUILD_1_6_9 || !GameFileCrc(crc) || crc == known.crc) g_gameBuild = known.build;
        break;
    }
#ifndef REWIND_WEB
    // (1.6.9 with its debug information, by its time stamp alone, as before 0.61: its size varies with the downgrade.)
    if (g_gameBuild == FTL_BUILD_NONE && stamp == 0x5bf2ef92) g_gameBuild = FTL_BUILD_1_6_9;
#endif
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
// Each copy's start (RewindBase.cpp): the hook runtime, the game folder's own lock, no controllers. (The web player's
// build has no copy for 1.6.9: CMakeLists.txt.)
#ifndef REWIND_WEB
namespace ftl_1_6_9 { void RewindAttach(bool withTheGame); }
#endif
#ifndef REWIND_WEB
namespace ftl_1_6_12 { void RewindAttach(bool withTheGame); }
namespace ftl_1_6_13 { void RewindAttach(bool withTheGame); }
#endif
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
#ifndef REWIND_WEB
    case FTL_BUILD_1_6_9: ftl_1_6_9::RewindAttach(withTheGame); break;
    case FTL_BUILD_1_6_12: ftl_1_6_12::RewindAttach(withTheGame); break;
    case FTL_BUILD_1_6_13: ftl_1_6_13::RewindAttach(withTheGame); break;
#endif
    case FTL_BUILD_1_6_14: ftl_1_6_14::RewindAttach(withTheGame); break;
    case FTL_BUILD_1_6_22: ftl_1_6_22::RewindAttach(withTheGame); break;
    default:
        // (Before FTL has started anything: its memory map, its allocator and its functions would be another build's.)
        MessageBoxA(nullptr,
                    "FTL: Rewind doesn't know this FTL (FTLGame.exe), so it can't start.\n\n"
                    "It runs with Steam's FTL 1.6.14 or 1.6.22, GOG's FTL 1.6.13, the Epic Games Store's FTL 1.6.12, or "
                    "FTL 1.6.9 as FTL: Hyperspace's "
                    "installer leaves it. "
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
