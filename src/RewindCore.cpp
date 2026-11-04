#include "Global.h"
#include "Rewind.h"
#if __has_include("RewindBuild.h")
#include "RewindBuild.h"   // (tools/build.sh writes it: REWIND_BUILD)
#endif
#ifndef REWIND_BUILD
#define REWIND_BUILD "unknown"
#endif

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace Rewind
{
    const char *const BUILD = REWIND_BUILD;

    // Rewind's version, small, at the top right of the loading screen: "Rewind-0.47 4e268e5"; and in the main menu's
    // version line (the TextLibrary::GetText hook below).
    void RenderVersion()
    {
        CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        freetype::easy_printRightAlign(51, 1270.f, 0.f, std::string("Rewind-") + VERSION + " " + BUILD);
    }

    const char *OwnText(const std::string &name)
    {
        static const std::map<std::string, const char *> texts = {
            {"hotkey_rewind_note", "Write a demo note"},   // Options > Controls (RewindNotes.cpp)
            {"rewind_seed_prompt", "Seed"},                // the hangar's seed box, empty (RewindSeeds.cpp)
            {"rewind_unlocks_disabled", "Unlocks Disabled"},   // under it, with a seed typed in
            {"rewind_status_seed", "Seed"},                // the pause menu's and the game over screen's box
        };
        auto found = texts.find(name);
        return found == texts.end() ? nullptr : found->second;
    }

    static FILE *g_log = nullptr;
    static const std::chrono::steady_clock::time_point g_start = std::chrono::steady_clock::now();
    static unsigned long g_mainThread = 0;

    double RealMs()
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - g_start).count();
    }

    void Log(const char *format, ...)
    {
        // (A line longer than the buffer is written whole: a demo's META, listed, runs past 1,024 bytes.)
        char small[1024];
        std::vector<char> large;
        char *buffer = small;
        va_list args, again;
        va_start(args, format);
        va_copy(again, args);
        int length = vsnprintf(small, sizeof(small), format, args);
        if (length >= (int)sizeof(small))
        {
            large.resize((size_t)length + 1);
            vsnprintf(large.data(), large.size(), format, again);
            buffer = large.data();
        }
        va_end(again);
        va_end(args);

        if (!g_log)
        {
            // The last two sessions' logs stay.
            std::remove("rewind_log.2.txt");
            std::rename("rewind_log.1.txt", "rewind_log.2.txt");
            std::rename("rewind_log.txt", "rewind_log.1.txt");
            g_log = fopen("rewind_log.txt", "w");
        }
        if (g_log)
        {
            fprintf(g_log, "[%10.1f ms] %s\n", RealMs(), buffer);
            fflush(g_log);
        }
    }

    static std::map<std::string, std::string> &ConfigValues()
    {
        static std::map<std::string, std::string> values;
        static bool loaded = false;
        if (loaded) return values;
        loaded = true;
        std::ifstream in("rewind.cfg");
        std::string line;
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            std::istringstream words(line);
            std::string key, value;
            words >> key;
            std::getline(words >> std::ws, value);
            values[key] = value;
        }
        return values;
    }

    std::string Config(const std::string &key)
    {
        const std::map<std::string, std::string> &values = ConfigValues();
        auto found = values.find(key);
        return found == values.end() ? std::string() : found->second;
    }

    bool MainThread()
    {
#ifdef _WIN32
        return g_mainThread != 0 && GetCurrentThreadId() == g_mainThread;
#else
        return true;
#endif
    }

#ifdef _WIN32
    // The largest visible top-level window of this process (a library may make small helper windows).
    static BOOL CALLBACK FindGameWindow(HWND window, LPARAM param)
    {
        DWORD processId = 0;
        GetWindowThreadProcessId(window, &processId);
        if (processId != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) != NULL) return TRUE;
        HWND *best = reinterpret_cast<HWND *>(param);
        RECT rect, bestRect;
        GetWindowRect(window, &rect);
        if (*best) GetWindowRect(*best, &bestRect);
        long area = (long)(rect.right - rect.left) * (rect.bottom - rect.top);
        if (!*best || area > (long)(bestRect.right - bestRect.left) * (bestRect.bottom - bestRect.top)) *best = window;
        return TRUE;
    }
#endif

    bool PatchImport(void *module, const char *dll, const char *name, void *replacement)
    {
#ifdef _WIN32
        if (!module) return false;
        uint8_t *base = (uint8_t *)module;
        IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
        IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (!dir.VirtualAddress) return false;
        for (IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); imp->Name; ++imp)
        {
            if (_stricmp((const char *)(base + imp->Name), dll) != 0 || !imp->OriginalFirstThunk) continue;
            IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
            IMAGE_THUNK_DATA *slots = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
            for (; names->u1.AddressOfData; ++names, ++slots)
            {
                if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
                IMAGE_IMPORT_BY_NAME *byName = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
                if (std::strcmp((const char *)byName->Name, name) != 0) continue;
                DWORD old;
                VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), PAGE_READWRITE, &old);
                slots->u1.Function = (decltype(slots->u1.Function))(uintptr_t)replacement;
                VirtualProtect(&slots->u1.Function, sizeof(slots->u1.Function), old, &old);
                return true;
            }
        }
#endif
        return false;
    }

    void *GameWindow()
    {
#ifdef _WIN32
        HWND window = NULL;
        EnumWindows(FindGameWindow, reinterpret_cast<LPARAM>(&window));
        return window;
#else
        return nullptr;
#endif
    }

#ifdef _WIN32
    // A crash's place, for the log: an address as module+offset (FTL's map to its source with addr2line on the 1.6.9
    // executable with symbols; ours on the build).
    static bool Readable(const void *p, size_t size)
    {
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(p, &info, sizeof(info)) || info.State != MEM_COMMIT) return false;
        if (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
        return (const char *)p + size <= (const char *)info.BaseAddress + info.RegionSize;
    }

    static bool InModule(DWORD address, std::string *where)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                (LPCSTR)(uintptr_t)address, &module))
        {
            if (where) *where = std::to_string(address);
            return false;
        }
        char path[MAX_PATH] = "?";
        GetModuleFileNameA(module, path, MAX_PATH);
        const char *name = std::strrchr(path, '\\') ? std::strrchr(path, '\\') + 1 : path;
        char text[MAX_PATH + 16];
        std::snprintf(text, sizeof(text), "%s+%lx", name, (unsigned long)(address - (DWORD)(uintptr_t)module));
        if (where) *where = text;
        return true;
    }

    // Access violations and the like, as they happen (first chance): where, and what the stack holds. FTL and
    // Rewind keep frame pointers in most functions; the raw stack's code addresses fill the gaps.
    static LONG CALLBACK OnCrash(EXCEPTION_POINTERS *e)
    {
        static int logged = 0;
        DWORD code = e->ExceptionRecord->ExceptionCode;
        if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_INT_DIVIDE_BY_ZERO &&
            code != EXCEPTION_STACK_OVERFLOW && code != EXCEPTION_PRIV_INSTRUCTION)
        {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        if (logged++ >= 3) return EXCEPTION_CONTINUE_SEARCH;
        const CONTEXT *c = e->ContextRecord;
        std::string at, frames, stack;
        InModule(c->Eip, &at);
        const ULONG_PTR *info = e->ExceptionRecord->ExceptionInformation;
        Log("CRASH: exception %08lx at %s (thread %lu%s, %s %08lx)", (unsigned long)code, at.c_str(), GetCurrentThreadId(),
            GetCurrentThreadId() == g_mainThread ? ", the main one" : "",
            code == EXCEPTION_ACCESS_VIOLATION ? (info[0] == 1 ? "writing" : info[0] == 8 ? "executing" : "reading") : "-",
            (unsigned long)(code == EXCEPTION_ACCESS_VIOLATION ? info[1] : 0));
        Log("CRASH: eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx", c->Eax, c->Ebx, c->Ecx,
            c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
        DWORD ebp = c->Ebp;
        for (int i = 0; i < 32 && Readable((void *)(uintptr_t)ebp, 8); ++i)
        {
            const DWORD *frame = (const DWORD *)(uintptr_t)ebp;
            std::string where;
            InModule(frame[1], &where);
            frames += " " + where;
            if (frame[0] <= ebp) break;
            ebp = frame[0];
        }
        Log("CRASH: frames%s", frames.c_str());
        int found = 0;
        for (DWORD at = c->Esp; found < 48 && Readable((void *)(uintptr_t)at, 4) && at < c->Esp + 16384; at += 4)
        {
            std::string where;
            DWORD value = *(const DWORD *)(uintptr_t)at;
            if (value > 0x10000 && InModule(value, &where) && (where.find("FTLGame") == 0 || where.find("FTLRewind") == 0))
            {
                stack += " " + where;
                ++found;
            }
        }
        Log("CRASH: stack%s", stack.c_str());
        return EXCEPTION_CONTINUE_SEARCH;
    }
#endif

#if defined(_WIN32) && !defined(FTL_1_6_9)
    // In 1.6.14 and 1.6.22, FTL reports to its store (Steam: achievements) through steam_wrapper.dll. A game with Rewind counts
    // for nothing there: the wrapper never starts (FTL ignores whether it did, and goes on as without Steam), and takes
    // no achievements. Before CApp::OnInit, which starts it.
    static bool __cdecl NoStoreInit(void *, void *) { return false; }
    static void __cdecl NoStoreRun() {}
    static bool __cdecl NoStoreAchievement(const char *) { return false; }
    static bool __cdecl NoStoreAchievements() { return false; }

    static void CutStore()
    {
        void *game = GetModuleHandleA(nullptr);
        const char *const DLL = "steam_wrapper.dll";
        int cut = PatchImport(game, DLL, "StoreWrapper_Init", (void *)&NoStoreInit) +
                  PatchImport(game, DLL, "StoreWrapper_Run", (void *)&NoStoreRun) +
                  PatchImport(game, DLL, "StoreWrapper_InitAchievements", (void *)&NoStoreRun) +
                  PatchImport(game, DLL, "StoreWrapper_AchievementsInitialized", (void *)&NoStoreAchievements) +
                  PatchImport(game, DLL, "StoreWrapper_SetAchievement", (void *)&NoStoreAchievement) +
                  PatchImport(game, DLL, "StoreWrapper_ClearAchievement", (void *)&NoStoreAchievement);
        Log("Store: %s cut off (%d of its 6 imports): no Steam, no achievements", DLL, cut);
    }

    // In 1.6.14 and 1.6.22 one FTL runs at a time: its main (sil_main) makes the mutex "com_subsetgames_apps_ftl" and
    // stops with "There is another FTL instance running!" when it is there already. A game with Rewind keeps its
    // saves apart from FTL's, so it runs beside a normal FTL, and games in other folders beside each other: its mutex
    // is its game folder's. Two games from one folder, which share their saves, are
    // still kept apart, as FTL does. (1.6.9 has no such lock.)
    static const char *const FTL_INSTANCE = "com_subsetgames_apps_ftl";
    static bool g_ownLock = false;

    static HANDLE WINAPI OwnMutex(LPSECURITY_ATTRIBUTES security, BOOL owner, LPCSTR name)
    {
        if (!name || std::strcmp(name, FTL_INSTANCE) != 0) return CreateMutexA(security, owner, name);
        char path[MAX_PATH] = {};
        DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
        while (n > 0 && path[n - 1] != '\\' && path[n - 1] != '/') --n;   // (the folder)
        uint64_t hash = 14695981039346656037ULL;   // (FNV-1a of its path, in lower case: a name never too long)
        for (DWORD i = 0; i < n; ++i)
        {
            char c = path[i] == '\\' ? '/' : path[i];
            hash = (hash ^ (uint8_t)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c)) * 1099511628211ULL;
        }
        char own[96];
        std::snprintf(own, sizeof(own), "%s_rewind_%016llx", FTL_INSTANCE, (unsigned long long)hash);
        g_ownLock = true;
        return CreateMutexA(security, owner, own);   // (its GetLastError is what FTL reads next)
    }
#endif

    void OwnInstanceLock()
    {
#if defined(_WIN32) && !defined(FTL_1_6_9)
        PatchImport(GetModuleHandleA(nullptr), "kernel32.dll", "CreateMutexA", (void *)&OwnMutex);
#endif
    }

#ifdef _WIN32
    // No game controllers: as FTL's platform layer sets up its input (sys_input_init), it loads XInput (xinput1_4.dll,
    // else xinput1_3.dll) through FTLGame.exe's import of LoadLibraryW, and plays a controller it finds. Rewind records
    // the keyboard and the mouse, so FTL finds no XInput, as on a PC without it: the game's input stays what Rewind
    // records. Every other library loads as it would.
    static int g_noXInput = 0;   // (FTL's loads of XInput refused)
    static bool g_noXInputSet = false;

    static HMODULE WINAPI NoXInput(LPCWSTR name)
    {
        if (name)
        {
            const wchar_t *file = name;
            for (const wchar_t *p = name; *p; ++p)
                if (*p == L'\\' || *p == L'/') file = p + 1;
            if (_wcsnicmp(file, L"xinput", 6) == 0)
            {
                ++g_noXInput;
                SetLastError(ERROR_MOD_NOT_FOUND);
                return NULL;
            }
        }
        return LoadLibraryW(name);
    }
#endif

    void NoControllers()
    {
#ifdef _WIN32
        g_noXInputSet = PatchImport(GetModuleHandleA(nullptr), "kernel32.dll", "LoadLibraryW", (void *)&NoXInput);
#endif
    }

    static void Startup()
    {
#ifdef _WIN32
        g_mainThread = GetCurrentThreadId();
        AddVectoredExceptionHandler(1, OnCrash);
#endif
        Profiles::Startup();   // (the active profile's folder: the game's user folder)
        Log("FTL: Rewind module loaded; the tick is %s", Tick::Fixed() ? "fixed at 60 Hz" : "FTL's own (vanilla)");
#if defined(_WIN32) && !defined(FTL_1_6_9)
        CutStore();
        Log("Instances: %s", g_ownLock ? "FTL's one-game lock is this game folder's (a normal FTL runs beside it)"
                                       : "FTL's one-game lock wasn't seen (Rewind loaded after FTL's main started?)");
#endif
#ifdef _WIN32
        if (!g_noXInputSet) Log("Controllers: FTLGame.exe's LoadLibraryW import wasn't found: FTL may take a controller");
        else Log("Controllers: none (FTL's XInput refused%s)", g_noXInput ? "" : "; FTL hasn't asked for it yet");
#endif
        Memory::LogStart();
        Random::InstallImports();
        Math::Install();
    }
}

HOOK_METHOD_PRIORITY(CApp, OnExecute, -9000, () -> int)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnExecute -> Begin (RewindCore.cpp)\n")
    Rewind::Startup();
    int result = super();
    // The game closes. FTL never calls CApp::OnCleanup (OnExecute ends with the sound's cleanup only), so the world is
    // still there; a run in progress was saved by CApp::OnRequestExit or Save and Quit.
    Rewind::Recorder::Close();
    Rewind::Profiles::AfterExit();   // (a switch of profiles: the game starts again)
    return result;
}

HOOK_METHOD_PRIORITY(ResourceControl, RenderLoadingBar, -9000, (float initialProgress, float finalProgress) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::RenderLoadingBar -> Begin (RewindCore.cpp)\n")
    Rewind::RenderVersion();
    super(initialProgress, finalProgress);
}

// FTL's version line in the main menu ("Steam 1.6.9"), in every language: "Steam 1.6.9 (Rewind 0.47)". And Rewind's own
// texts in FTL's screens (English in every language, Rewind::OwnText).
HOOK_METHOD_PRIORITY(TextLibrary, GetText, -9000, (const std::string &name, const std::string &lang) -> std::string)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> TextLibrary::GetText -> Begin (RewindCore.cpp)\n")
    if (const char *own = Rewind::OwnText(name)) return own;
    std::string text = super(name, lang);
    if (name == "version")
    {
        const std::string rewind = std::string("Rewind ") + Rewind::VERSION;
        if (!text.empty() && text.back() == ')') text.insert(text.size() - 1, ", " + rewind);
        else text += " (" + rewind + ")";
    }
    return text;
}

