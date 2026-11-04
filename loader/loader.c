// FTL: Rewind's loader, dbghelp.dll: it loads FTLRewind.dll into FTL (loader/build.sh builds it).
//
// FTLGame.exe imports dbghelp.dll, and Windows looks for it in the game's folder first. This one imports FTLRewind.dll
// in turn, so Windows loads Rewind with the game, before FTL's own start-up code runs (its static constructors):
// Rewind's allocator is then in place for all of the game's memory. FTL's six calls into dbghelp (its crash handler's
// stack walk) go on to Windows' own dbghelp.dll.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// FTLRewind.dll's (src/RewindMemory.cpp): Rewind notes that it was loaded with the game.
__declspec(dllimport) void __cdecl RewindLoader(void);

static HMODULE g_real;

// Windows' own dbghelp.dll's function of that name, loaded the first time one is called.
static FARPROC Real(const char *name)
{
    if (!g_real)
    {
        char path[MAX_PATH];
        UINT n = GetSystemDirectoryA(path, MAX_PATH - 16);
        if (!n || n >= MAX_PATH - 16) return NULL;
        lstrcatA(path, "\\dbghelp.dll");
        g_real = LoadLibraryA(path);
        if (!g_real) return NULL;
    }
    return GetProcAddress(g_real, name);
}

// (Their parameters as dbghelp.h has them, the structures by pointer: they are only passed on.)
__declspec(dllexport) BOOL WINAPI StackWalk(DWORD machine, HANDLE process, HANDLE thread, void *frame, void *context,
                                            void *readMemory, void *functionTableAccess, void *getModuleBase,
                                            void *translateAddress)
{
    BOOL(WINAPI * f)(DWORD, HANDLE, HANDLE, void *, void *, void *, void *, void *, void *) = (void *)Real("StackWalk");
    return f ? f(machine, process, thread, frame, context, readMemory, functionTableAccess, getModuleBase, translateAddress)
             : FALSE;
}

__declspec(dllexport) BOOL WINAPI SymCleanup(HANDLE process)
{
    BOOL(WINAPI * f)(HANDLE) = (void *)Real("SymCleanup");
    return f ? f(process) : FALSE;
}

__declspec(dllexport) void *WINAPI SymFunctionTableAccess(HANDLE process, DWORD address)
{
    void *(WINAPI * f)(HANDLE, DWORD) = (void *)Real("SymFunctionTableAccess");
    return f ? f(process, address) : NULL;
}

__declspec(dllexport) DWORD WINAPI SymGetModuleBase(HANDLE process, DWORD address)
{
    DWORD(WINAPI * f)(HANDLE, DWORD) = (void *)Real("SymGetModuleBase");
    return f ? f(process, address) : 0;
}

__declspec(dllexport) BOOL WINAPI SymGetSymFromAddr(HANDLE process, DWORD address, DWORD *displacement, void *symbol)
{
    BOOL(WINAPI * f)(HANDLE, DWORD, DWORD *, void *) = (void *)Real("SymGetSymFromAddr");
    return f ? f(process, address, displacement, symbol) : FALSE;
}

__declspec(dllexport) BOOL WINAPI SymInitialize(HANDLE process, const char *searchPath, BOOL invadeProcess)
{
    BOOL(WINAPI * f)(HANDLE, const char *, BOOL) = (void *)Real("SymInitialize");
    return f ? f(process, searchPath, invadeProcess) : FALSE;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)self;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) RewindLoader();   // (Windows loaded FTLRewind.dll before this one: its import)
    return TRUE;
}
