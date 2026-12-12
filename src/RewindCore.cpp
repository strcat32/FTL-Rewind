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
#else
#include <algorithm>
#include <cerrno>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <string>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#endif

namespace Rewind
{
    const char *const BUILD = REWIND_BUILD;

    // Rewind's version, small, at the top right of the loading screen: "Rewind-0.5 4e268e5"; and in the main menu's
    // version line (the TextLibrary::GetText hook below).
    void RenderVersion()
    {
        CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        freetype::easy_printRightAlign(51, 1270.f, 0.f, std::string("Rewind-") + VERSION + " " + BUILD);
    }

    const char *OwnText(const std::string &name)
    {
        static const std::map<std::string, const char *> texts = {
            {"hotkey_rewind_note", "Write a demo note"},   // FTL's controls page in a demo of before 0.70 (Input's SetKeys)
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

    // The log names files, and their paths name the user (C:\Users\<name>\Documents\..., /home/<name>/...): a log
    // goes into reports that players post. Every line is written with Rewind's folder as <rewind>, the game's as
    // <game> and the user's home folder as <home>, whichever kind of slash and (on Windows) case the path was written
    // with. In place and without allocating: the crash logger writes through here too.
    namespace
    {
        struct LogFolder
        {
            const char *tag;
            char path[512];      // without a slash at its end; "" while it isn't known
            size_t length;
        };
        LogFolder g_logFolders[3] = {{"<rewind>", "", 0}, {"<game>", "", 0}, {"<home>", "", 0}};
        bool g_logFoldersSet = false, g_logRootSet = false;

        void SetLogFolder(LogFolder &folder, const std::string &path)
        {
            std::string p = path;
            while (!p.empty() && (p.back() == '/' || p.back() == '\\')) p.pop_back();
            // (Not one shorter than its tag, which wouldn't fit in place, nor a drive's root: they name no one.)
            if (p.size() < 8 || p.size() >= sizeof(folder.path)) return;
            std::memcpy(folder.path, p.c_str(), p.size() + 1);
            folder.length = p.size();
        }

        bool SamePathChar(char a, char b)
        {
            if ((a == '/' || a == '\\') && (b == '/' || b == '\\')) return true;
#ifdef _WIN32
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
#endif
            return a == b;
        }

        void HideFolders(char *line)
        {
            if (!g_logFoldersSet)
            {
                g_logFoldersSet = true;
                SetLogFolder(g_logFolders[1], Files::CurrentFolder());
#ifdef _WIN32
                const char *home = std::getenv("USERPROFILE");
#else
                const char *home = std::getenv("HOME");
#endif
                if (home) SetLogFolder(g_logFolders[2], home);
            }
            if (!g_logRootSet && MainThread())
            {
                // (Known once the profiles have started. Rewind's folder is in the home folder: looked for first.)
                const std::string root = Profiles::Root();
                if (!root.empty())
                {
                    g_logRootSet = true;
                    SetLogFolder(g_logFolders[0], root);
                }
            }
            char *out = line;
            for (const char *in = line; *in;)
            {
                const LogFolder *found = nullptr;
                // (A path begins where the text before it isn't part of a name.)
                if (in == line || !std::isalnum((unsigned char)in[-1]))
                {
                    for (const LogFolder &folder : g_logFolders)
                    {
                        if (!folder.length) continue;
                        size_t i = 0;
                        while (i < folder.length && in[i] && SamePathChar(in[i], folder.path[i])) ++i;
                        if (i < folder.length) continue;
                        const unsigned char after = (unsigned char)in[i];
                        if (std::isalnum(after) || after == '_' || after == '-' || after == '.') continue;   // (a longer name)
                        found = &folder;
                        break;
                    }
                }
                if (!found)
                {
                    *out++ = *in++;
                    continue;
                }
                for (const char *t = found->tag; *t; ++t) *out++ = *t;
                in += found->length;
            }
            *out = 0;
        }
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
        HideFolders(buffer);

        if (!g_log && Verify::CommandLine())
        {
            // (A game started to verify a demo: its log beside the report, the game folder's left to the player's.)
            g_log = fopen(Verify::LogFile().c_str(), "w");
        }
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
        return g_mainThread != 0 && pthread_equal(pthread_self(), (pthread_t)g_mainThread);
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
        return false;
#else
        // An ELF module's slots for `name`: its PLT's (R_X86_64_JUMP_SLOT, the calls) and its GOT's (GLOB_DAT, an
        // address taken), as the dynamic linker fills them. A slot that hasn't been bound yet (lazy binding) never
        // will be: the call goes straight to `replacement`. Slots under RELRO (read-only once bound) are written
        // through mprotect.
        (void)dll;
        const link_map *map = (const link_map *)module;
        if (!map || !map->l_ld) return false;
        const ElfW(Addr) bias = map->l_addr;
        // (glibc has relocated most of .dynamic's pointers in place, but not on every system: one below the
        // module's base is still an offset.)
        auto at = [bias](ElfW(Addr) p) { return p < bias ? p + bias : p; };
        const ElfW(Sym) *symbols = nullptr;
        const char *strings = nullptr;
        const ElfW(Rela) *plt = nullptr, *rela = nullptr;
        size_t pltBytes = 0, relaBytes = 0;
        for (const ElfW(Dyn) *d = map->l_ld; d->d_tag != DT_NULL; ++d)
        {
            switch (d->d_tag)
            {
                case DT_SYMTAB: symbols = (const ElfW(Sym) *)at(d->d_un.d_ptr); break;
                case DT_STRTAB: strings = (const char *)at(d->d_un.d_ptr); break;
                case DT_JMPREL: plt = (const ElfW(Rela) *)at(d->d_un.d_ptr); break;
                case DT_PLTRELSZ: pltBytes = d->d_un.d_val; break;
                case DT_RELA: rela = (const ElfW(Rela) *)at(d->d_un.d_ptr); break;
                case DT_RELASZ: relaBytes = d->d_un.d_val; break;
                default: break;
            }
        }
        if (!symbols || !strings) return false;
        // The module's RELRO range, from its program headers.
        struct Relro
        {
            const link_map *map;
            uintptr_t begin, end;
        } relro{map, 0, 0};
        dl_iterate_phdr(
            [](dl_phdr_info *info, size_t, void *data) -> int {
                Relro *r = (Relro *)data;
                if (info->dlpi_addr != r->map->l_addr || std::strcmp(info->dlpi_name ? info->dlpi_name : "", r->map->l_name ? r->map->l_name : "") != 0)
                    return 0;
                for (int i = 0; i < info->dlpi_phnum; ++i)
                {
                    if (info->dlpi_phdr[i].p_type != PT_GNU_RELRO) continue;
                    r->begin = info->dlpi_addr + info->dlpi_phdr[i].p_vaddr;
                    r->end = r->begin + info->dlpi_phdr[i].p_memsz;
                }
                return 1;
            },
            &relro);
        const uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
        bool patched = false;
        auto patch = [&](const ElfW(Rela) *table, size_t bytes, unsigned type) {
            for (size_t i = 0; table && i < bytes / sizeof(ElfW(Rela)); ++i)
            {
                if (ELF64_R_TYPE(table[i].r_info) != type) continue;
                const ElfW(Sym) &symbol = symbols[ELF64_R_SYM(table[i].r_info)];
                if (std::strcmp(strings + symbol.st_name, name) != 0) continue;
                void **slot = (void **)(bias + table[i].r_offset);
                bool readOnly = (uintptr_t)slot >= relro.begin && (uintptr_t)slot < relro.end;
                void *first = (void *)((uintptr_t)slot & ~(page - 1));
                if (readOnly && mprotect(first, page, PROT_READ | PROT_WRITE) != 0) continue;
                *slot = replacement;
                if (readOnly) mprotect(first, page, PROT_READ);
                patched = true;
            }
        };
        patch(plt, pltBytes, R_X86_64_JUMP_SLOT);
        patch(rela, relaBytes, R_X86_64_GLOB_DAT);
        return patched;
#endif
    }

    void *GameModule()
    {
#ifdef _WIN32
        return GetModuleHandleA(nullptr);
#else
        static link_map *map = nullptr;
        if (!map)
        {
            void *handle = dlopen(nullptr, RTLD_LAZY);
            if (handle && dlinfo(handle, RTLD_DI_LINKMAP, &map) != 0) map = nullptr;
        }
        return map;
#endif
    }

    void *RewindModule()
    {
#ifdef _WIN32
        return RewindSelf();   // (dbghelp.dll: src/Start.cpp)
#else
        static link_map *map = nullptr;
        if (!map)
        {
            Dl_info info = {};
            if (!dladdr((void *)&RewindModule, &info) || !info.dli_fname) return nullptr;
            void *handle = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
            if (handle && dlinfo(handle, RTLD_DI_LINKMAP, &map) != 0) map = nullptr;
        }
        return map;
#endif
    }

#ifndef _WIN32
    bool GameCodeIs(uintptr_t at, const void *expected, size_t n)
    {
        // (Inside FTL.amd64, loaded at its link address 0x400000: its first and last byte in one of its segments.)
        Dl_info first = {}, last = {};
        if (!dladdr((void *)at, &first) || !dladdr((void *)(at + n - 1), &last)) return false;
        if ((uintptr_t)first.dli_fbase != 0x400000 || (uintptr_t)last.dli_fbase != 0x400000) return false;
        return std::memcmp((const void *)at, expected, n) == 0;
    }

    bool WriteGameCode(uintptr_t at, const void *expected, const void *bytes, size_t n)
    {
        if (!GameCodeIs(at, expected, n)) return false;
        const uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
        void *begin = (void *)(at & ~(page - 1));
        const size_t length = ((at + n + page - 1) & ~(page - 1)) - (uintptr_t)begin;
        if (mprotect(begin, length, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) return false;
        std::memcpy((void *)at, bytes, n);
        mprotect(begin, length, PROT_READ | PROT_EXEC);
        __builtin___clear_cache((char *)at, (char *)at + n);
        return true;
    }
#endif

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

    // A code address as "module+offset" into `where` (the address alone outside any module). (Fixed buffers only, in
    // the crash logger: the arena may be what failed.)
    static bool InModule(DWORD address, char *where, size_t size)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                (LPCSTR)(uintptr_t)address, &module))
        {
            std::snprintf(where, size, "%lu", (unsigned long)address);
            return false;
        }
        char path[MAX_PATH] = "?";
        GetModuleFileNameA(module, path, MAX_PATH);
        const char *name = std::strrchr(path, '\\') ? std::strrchr(path, '\\') + 1 : path;
        std::snprintf(where, size, "%s+%lx", name, (unsigned long)(address - (DWORD)(uintptr_t)module));
        return true;
    }

    // `text` added to `line` (size bytes), as far as it fits.
    static void Append(char *line, size_t size, const char *text)
    {
        size_t used = std::strlen(line);
        if (used + 1 < size) std::snprintf(line + used, size - used, "%s", text);
    }

    // Access violations and the like, as they happen (first chance: before any handler, so one the code handles, as a
    // graphics driver's probes are, is logged too, and the game goes on): where, and what the stack holds. FTL and
    // Rewind keep frame pointers in most functions; the raw stack's code addresses fill the gaps. One nothing handles
    // comes back to OnUnhandled, which says so.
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
        char at[MAX_PATH + 16], where[MAX_PATH + 16], frames[1200] = "", stack[1600] = "";
        InModule(c->Eip, at, sizeof(at));
        const ULONG_PTR *info = e->ExceptionRecord->ExceptionInformation;
        Log("CRASH: exception %08lx at %s (thread %lu%s, %s %08lx; first chance: a crash unless the code handles it)",
            (unsigned long)code, at, GetCurrentThreadId(), GetCurrentThreadId() == g_mainThread ? ", the main one" : "",
            code == EXCEPTION_ACCESS_VIOLATION ? (info[0] == 1 ? "writing" : info[0] == 8 ? "executing" : "reading") : "-",
            (unsigned long)(code == EXCEPTION_ACCESS_VIOLATION ? info[1] : 0));
        Log("CRASH: eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx", c->Eax, c->Ebx, c->Ecx,
            c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
        DWORD ebp = c->Ebp;
        for (int i = 0; i < 32 && Readable((void *)(uintptr_t)ebp, 8); ++i)
        {
            const DWORD *frame = (const DWORD *)(uintptr_t)ebp;
            InModule(frame[1], where, sizeof(where));
            Append(frames, sizeof(frames), " ");
            Append(frames, sizeof(frames), where);
            if (frame[0] <= ebp) break;
            ebp = frame[0];
        }
        Log("CRASH: frames%s", frames);
        int found = 0;
        for (DWORD at = c->Esp; found < 48 && Readable((void *)(uintptr_t)at, 4) && at < c->Esp + 16384; at += 4)
        {
            DWORD value = *(const DWORD *)(uintptr_t)at;
            if (value > 0x10000 && InModule(value, where, sizeof(where)) &&
                (std::strncmp(where, "FTLGame", 7) == 0 || std::strncmp(where, "FTLRewind", 9) == 0))
            {
                Append(stack, sizeof(stack), " ");
                Append(stack, sizeof(stack), where);
                ++found;
            }
        }
        Log("CRASH: stack%s", stack);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    // An exception nothing handled: the game stops (Windows' unhandled-exception filter; the lines before are where).
    static LPTOP_LEVEL_EXCEPTION_FILTER g_unhandledBefore = nullptr;
    static LONG WINAPI OnUnhandled(EXCEPTION_POINTERS *e)
    {
        char at[MAX_PATH + 16];
        InModule(e->ContextRecord->Eip, at, sizeof(at));
        Log("CRASH: unhandled: exception %08lx at %s: the game stops", (unsigned long)e->ExceptionRecord->ExceptionCode, at);
        return g_unhandledBefore ? g_unhandledBefore(e) : EXCEPTION_CONTINUE_SEARCH;
    }
#else
    // Linux: the same, from a signal handler put in front of FTL's (which only prints "Caught crash seg fault"): where,
    // the unwound frames (FTL.amd64 has its .eh_frame) and the stack's code addresses; then FTL's handler, as before.
    // FTL.amd64 is not position-independent: its addresses are given as they are (addr2line), the .so's as offsets.
    static struct sigaction g_crashBefore[32];
    static uintptr_t g_mainStackEnd = 0;

    static std::string Where(uintptr_t address)
    {
        Dl_info info = {};
        char text[256];
        if (!dladdr((void *)address, &info) || !info.dli_fname) std::snprintf(text, sizeof(text), "%#lx", (unsigned long)address);
        else
        {
            const char *name = std::strrchr(info.dli_fname, '/') ? std::strrchr(info.dli_fname, '/') + 1 : info.dli_fname;
            if (!*name) name = "FTL.amd64";
            if ((uintptr_t)info.dli_fbase == 0x400000) std::snprintf(text, sizeof(text), "%s:%#lx", name, (unsigned long)address);
            else std::snprintf(text, sizeof(text), "%s+%#lx%s%s", name, (unsigned long)(address - (uintptr_t)info.dli_fbase),
                               info.dli_sname ? " " : "", info.dli_sname ? info.dli_sname : "");
        }
        return text;
    }

    static void OnCrash(int signal, siginfo_t *info, void *context)
    {
        static int logged = 0;
        if (logged++ < 3)
        {
            const greg_t *r = ((ucontext_t *)context)->uc_mcontext.gregs;
            Log("CRASH: signal %d (code %d) at %s (thread %lu%s, address %p)", signal, info->si_code, Where((uintptr_t)r[REG_RIP]).c_str(),
                (unsigned long)pthread_self(), (unsigned long)pthread_self() == g_mainThread ? ", the main one" : "", info->si_addr);
            Log("CRASH: rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx rbp %llx rsp %llx", (unsigned long long)r[REG_RAX],
                (unsigned long long)r[REG_RBX], (unsigned long long)r[REG_RCX], (unsigned long long)r[REG_RDX], (unsigned long long)r[REG_RSI],
                (unsigned long long)r[REG_RDI], (unsigned long long)r[REG_RBP], (unsigned long long)r[REG_RSP]);
            void *frames[40];
            int count = backtrace(frames, 40);
            std::string unwound;
            for (int i = 0; i < count; ++i) unwound += " " + Where((uintptr_t)frames[i]);
            Log("CRASH: frames%s", unwound.c_str());
            std::string stack;
            int found = 0;
            const uintptr_t *sp = (const uintptr_t *)(uintptr_t)r[REG_RSP];
            // (Within the stack: the main thread's end is known; another thread's top holds its own structures.)
            uintptr_t words = 256;
            if ((unsigned long)pthread_self() == g_mainThread && g_mainStackEnd > (uintptr_t)sp)
                words = std::min<uintptr_t>(2048, (g_mainStackEnd - (uintptr_t)sp) / sizeof(uintptr_t));
            for (uintptr_t i = 0; i < words && found < 32; ++i)
            {
                uintptr_t value = sp[i];
                if (value < 0x400000) continue;
                Dl_info where = {};
                if (!dladdr((void *)value, &where) || !where.dli_fname) continue;
                if ((uintptr_t)where.dli_fbase != 0x400000 && !std::strstr(where.dli_fname, "FTLRewind")) continue;
                stack += " " + Where(value);
                ++found;
            }
            Log("CRASH: stack%s", stack.c_str());
        }
        // FTL's handler, as the instruction runs again.
        if (signal > 0 && signal < 32) sigaction(signal, &g_crashBefore[signal], nullptr);
    }

    static void LogCrashes()
    {
        // (backtrace loads libgcc_s the first time: here, not in a signal handler.)
        void *frames[4];
        backtrace(frames, 4);
        pthread_attr_t attributes;
        if (pthread_getattr_np(pthread_self(), &attributes) == 0)
        {
            void *low = nullptr;
            size_t size = 0;
            if (pthread_attr_getstack(&attributes, &low, &size) == 0) g_mainStackEnd = (uintptr_t)low + size;
            pthread_attr_destroy(&attributes);
        }
        struct sigaction action = {};
        action.sa_sigaction = OnCrash;
        action.sa_flags = SA_SIGINFO;
        sigemptyset(&action.sa_mask);
        for (int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE}) sigaction(signal, &action, &g_crashBefore[signal]);
    }
#endif

#if defined(_WIN32) && !defined(FTL_1_6_9) && !defined(FTL_1_6_12)
    // In 1.6.14 and 1.6.22, FTL reports to its store (Steam: achievements) through steam_wrapper.dll (GOG's 1.6.13:
    // galaxy_wrapper.dll, the same calls; Epic's 1.6.12 has no store layer, as 1.6.9). A game with Rewind counts
    // for nothing there: the wrapper never starts (FTL ignores whether it did, and goes on as without Steam), and takes
    // no achievements. Before CApp::OnInit, which starts it.
    static bool __cdecl NoStoreInit(void *, void *) { return false; }
    static void __cdecl NoStoreRun() {}
    static bool __cdecl NoStoreAchievement(const char *) { return false; }
    static bool __cdecl NoStoreAchievements() { return false; }

    static void CutStore()
    {
        void *game = GetModuleHandleA(nullptr);
#ifdef FTL_1_6_13
        const char *const DLL = "galaxy_wrapper.dll";
#else
        const char *const DLL = "steam_wrapper.dll";
#endif
        int cut = PatchImport(game, DLL, "StoreWrapper_Init", (void *)&NoStoreInit) +
                  PatchImport(game, DLL, "StoreWrapper_Run", (void *)&NoStoreRun) +
                  PatchImport(game, DLL, "StoreWrapper_InitAchievements", (void *)&NoStoreRun) +
                  PatchImport(game, DLL, "StoreWrapper_AchievementsInitialized", (void *)&NoStoreAchievements) +
                  PatchImport(game, DLL, "StoreWrapper_SetAchievement", (void *)&NoStoreAchievement) +
                  PatchImport(game, DLL, "StoreWrapper_ClearAchievement", (void *)&NoStoreAchievement);
        Log("Store: %s cut off (%d of its 6 imports): no store, no achievements", DLL, cut);
    }
#endif

#ifndef _WIN32
    // Steam's FTL.amd64 (1.6.13) has its Steam wrapper built in (SteamWrapper_*, on libsteam_api.so). As on Windows a
    // game with Rewind counts for nothing there: the wrapper never starts (its SteamAPI_Init fails, as without Steam:
    // FTL ignores it and goes on), and takes no achievements. Unstarted, the wrapper would keep them for later, in
    // lists of its own (g_PendingAchievementsToSet and ToClear, beside FTL's variables, not in the snapshots) of
    // strings in the arena: a rewind past an achievement left them pointing into the arena of a later time, and the
    // game crashed as it closed (their destructors). Before CApp::OnInit, which starts it.
    static bool NoSteamInit() { return false; }

    static void CutStore()
    {
        const bool init = PatchImport(GameModule(), "libsteam_api.so", "SteamAPI_Init", (void *)&NoSteamInit);
        // SteamWrapper_SetAchievement and ClearAchievement, where FTL.amd64's symbols put them, if they begin as
        // there ("push rbx; mov rbx, rdi; sub rsp, 32; mov rdi, [g_pSteamAchievements]"): "return false" (xor eax,
        // eax; ret) in place of their first bytes.
        static const uint8_t ENTRY[] = {0x53, 0x48, 0x89, 0xfb, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x3d};
        static const uint8_t RETURN_FALSE[] = {0x31, 0xc0, 0xc3};
        int cut = 0;
        for (uintptr_t at : {(uintptr_t)0x655600, (uintptr_t)0x6556f0})
        {
            if (GameCodeIs(at, ENTRY, sizeof(ENTRY)) && WriteGameCode(at, ENTRY, RETURN_FALSE, sizeof(RETURN_FALSE))) ++cut;
        }
        Log("Store: FTL.amd64's Steam wrapper cut off (SteamAPI_Init %s; %d of its 2 achievement calls): no Steam, no achievements",
            init ? "fails" : "NOT found", cut);
    }
#endif

#ifdef _WIN32
    // In 1.6.14 and 1.6.22 one FTL runs at a time: its main (sil_main) makes the mutex "com_subsetgames_apps_ftl" and
    // stops with "There is another FTL instance running!" when it is there already. A game with Rewind keeps its
    // saves apart from FTL's, so it runs beside a normal FTL, and games in other folders beside each other: its mutex
    // is its game folder's. Two games from one folder, which share their saves, are
    // still kept apart, as FTL does. 1.6.9 has no such lock: Rewind makes the folder's itself.
    static const char *const FTL_INSTANCE = "com_subsetgames_apps_ftl";

    // The folder's lock: FNV-1a of its path, in lower case (a name never too long). (A game that verifies a demo shares
    // nothing with another game: as many as wanted, beside the player's.)
    static void FolderLock(char *own, size_t size)
    {
        char path[MAX_PATH] = {};
        DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
        while (n > 0 && path[n - 1] != '\\' && path[n - 1] != '/') --n;   // (the folder)
        uint64_t hash = 14695981039346656037ULL;
        for (DWORD i = 0; i < n; ++i)
        {
            char c = path[i] == '\\' ? '/' : path[i];
            hash = (hash ^ (uint8_t)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c)) * 1099511628211ULL;
        }
        std::snprintf(own, size, "%s_rewind_%016llx", FTL_INSTANCE, (unsigned long long)hash);
        if (Verify::CommandLine()) std::snprintf(own, size, "%s_rewind_verify_%lu", FTL_INSTANCE, (unsigned long)GetCurrentProcessId());
    }
#endif

#if defined(_WIN32) && !defined(FTL_1_6_9)
    static bool g_ownLock = false;

    static HANDLE WINAPI OwnMutex(LPSECURITY_ATTRIBUTES security, BOOL owner, LPCSTR name)
    {
        if (!name || std::strcmp(name, FTL_INSTANCE) != 0) return CreateMutexA(security, owner, name);
        char own[96];
        FolderLock(own, sizeof(own));
        g_ownLock = true;
        return CreateMutexA(security, owner, own);   // (its GetLastError is what FTL reads next)
    }
#endif

    void OwnInstanceLock()
    {
#if defined(_WIN32) && !defined(FTL_1_6_9)
        PatchImport(GetModuleHandleA(nullptr), "kernel32.dll", "CreateMutexA", (void *)&OwnMutex);
#elif defined(_WIN32)
        // (Kept for as long as the game runs.)
        char own[96];
        FolderLock(own, sizeof(own));
        HANDLE lock = CreateMutexA(nullptr, FALSE, own);
        if (lock && GetLastError() == ERROR_ALREADY_EXISTS)
        {
            MessageBoxA(nullptr, "FTL: Rewind is running from this folder already. A second game would share its saves.",
                        "FTL: Rewind", MB_OK | MB_ICONERROR);
            TerminateProcess(GetCurrentProcess(), 1);
        }
#endif
    }

#ifdef _WIN32
    // No game controllers: as FTL's platform layer sets up its input (sys_input_init), it loads XInput (xinput1_4.dll,
    // else xinput1_3.dll) through FTLGame.exe's import of LoadLibraryW, and plays a controller it finds. Rewind records
    // the keyboard and the mouse, so FTL finds no XInput, as on a PC without it: the game's input stays what Rewind
    // records. Every other library loads as it would.
    static int g_noControllers = 0;   // (FTL's loads of XInput refused)
    static bool g_noControllersSet = false;

    static HMODULE WINAPI NoXInput(LPCWSTR name)
    {
        if (name)
        {
            const wchar_t *file = name;
            for (const wchar_t *p = name; *p; ++p)
                if (*p == L'\\' || *p == L'/') file = p + 1;
            if (_wcsnicmp(file, L"xinput", 6) == 0)
            {
                ++g_noControllers;
                SetLastError(ERROR_MOD_NOT_FOUND);
                return NULL;
            }
        }
        return LoadLibraryW(name);
    }
#else
    // Linux: FTL.amd64's SIL reads controllers itself, from /dev/input/event<n> (scan_joystick, for each device inotify
    // reports there), opened through FTL.amd64's import of open. Those opens fail as for a device that isn't there
    // (ENOENT; on EACCES SIL would try again, read-only); every other open is FTL's as before.
    static int g_noControllers = 0;   // (SIL's opens of input devices refused: on its scanning thread)
    static bool g_noControllersSet = false;

    static int NoInputDevices(const char *path, int flags, ...)
    {
        if (path && std::strncmp(path, "/dev/input/", 11) == 0)
        {
            __sync_fetch_and_add(&g_noControllers, 1);
            errno = ENOENT;
            return -1;
        }
        int mode = 0;   // (given only when the flags need one, as open reads it)
#ifdef __OPEN_NEEDS_MODE
        if (__OPEN_NEEDS_MODE(flags))
#else
        if (flags & O_CREAT)
#endif
        {
            va_list args;
            va_start(args, flags);
            mode = va_arg(args, int);
            va_end(args);
        }
        // (FTL's package: a custom game file in its place, where one is in use. RewindData.cpp)
        return open(Data::Redirect(path), flags, mode);
    }
#endif

    void NoControllers()
    {
#ifdef _WIN32
        g_noControllersSet = PatchImport(GetModuleHandleA(nullptr), "kernel32.dll", "LoadLibraryW", (void *)&NoXInput);
#else
        g_noControllersSet = PatchImport(GameModule(), "libc.so.6", "open", (void *)&NoInputDevices);
#endif
    }

#if defined(_WIN32) && !defined(REWIND_WEB)
    // Saves another program reads (issue #22). FTL opens its save files (continue.sav, the profiles) for itself alone:
    // CreateFileW with no sharing, in SIL's do_load and do_save and FileHelper's reads, in every Windows build; and it
    // puts a new save in place with MoveFileExW over the old one. While another program reads the save (a run tracker
    // following the run, as FTL Hindsight or the FTL Stats Tracker do), either fails with a sharing violation: a save
    // that isn't made, or a load that leaves FTL without a ship and crashes it a frame later. FTL itself loads only at
    // Continue, so it rarely meets one; Rewind's checkpoints load the run every few minutes. So, for FTL's .sav files:
    // a read lets other readers in (FILE_SHARE_READ: a tracker reading at the same time is no conflict), and an open or
    // a move that another program blocks is tried again for up to 5 seconds (the game waits). Writes still keep the
    // file to themselves, so a tracker never reads half a save.
    static bool g_saveOpensShared = false, g_saveMovesShared = false;
    static volatile LONG g_saveWaits = 0;   // (opens and moves that waited for another program)
    static const DWORD SAVE_WAIT_MS = 5000, SAVE_STEP_MS = 20;

    static bool SaveFile(const wchar_t *path)
    {
        const size_t n = path ? wcslen(path) : 0;
        return n >= 4 && _wcsicmp(path + n - 4, L".sav") == 0;
    }

    // (A wait logged with the file's name only: never the folders, which name the player's account.)
    static void LogSaveWait(const char *what, const wchar_t *path, bool done, DWORD waited, DWORD error)
    {
        const wchar_t *name = path;
        for (const wchar_t *p = path; *p; ++p)
            if (*p == L'\\' || *p == L'/') name = p + 1;
        char utf8[MAX_PATH];
        if (!WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, sizeof(utf8), nullptr, nullptr)) std::strcpy(utf8, "?");
        if (done) Log("Saves: %s %s waited %lu ms for another program that had it open", what, utf8, (unsigned long)waited);
        else Log("Saves: %s %s failed after %lu ms: another program keeps it open (error %lu)", what, utf8, (unsigned long)waited, (unsigned long)error);
    }

    static HANDLE WINAPI SharedSaveOpen(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE templateFile)
    {
        if (!SaveFile(path)) return CreateFileW(path, access, share, security, creation, flags, templateFile);
        const DWORD reading = GENERIC_READ | FILE_READ_DATA | FILE_READ_ATTRIBUTES | FILE_READ_EA | READ_CONTROL | SYNCHRONIZE;
        if (!(access & ~reading)) share |= FILE_SHARE_READ;
        for (DWORD waited = 0;; waited += SAVE_STEP_MS)
        {
            HANDLE file = CreateFileW(path, access, share, security, creation, flags, templateFile);
            const DWORD error = GetLastError();   // (also an open's ERROR_ALREADY_EXISTS, which FTL may read)
            if (file != INVALID_HANDLE_VALUE || (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) || waited >= SAVE_WAIT_MS)
            {
                if (waited) LogSaveWait("opening", path, file != INVALID_HANDLE_VALUE, waited, error);
                SetLastError(error);
                return file;
            }
            if (!waited) InterlockedIncrement(&g_saveWaits);
            Sleep(SAVE_STEP_MS);
        }
    }

    static BOOL WINAPI SharedSaveMove(LPCWSTR from, LPCWSTR to, DWORD flags)
    {
        if (!SaveFile(to)) return MoveFileExW(from, to, flags);
        for (DWORD waited = 0;; waited += SAVE_STEP_MS)
        {
            const BOOL moved = MoveFileExW(from, to, flags);
            const DWORD error = GetLastError();
            // (A file another program has open, and doesn't let be deleted, can't be replaced: access denied, or a
            // sharing violation. Denied for good, as in a read-only folder, the save fails as before, 5 s later.)
            const bool held = error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_ACCESS_DENIED;
            if (moved || !held || waited >= SAVE_WAIT_MS)
            {
                if (waited) LogSaveWait("replacing", to, moved != FALSE, waited, error);
                SetLastError(error);
                return moved;
            }
            if (!waited) InterlockedIncrement(&g_saveWaits);
            Sleep(SAVE_STEP_MS);
        }
    }

    void SharedSaves()
    {
        HMODULE game = GetModuleHandleA(nullptr);
        g_saveOpensShared = PatchImport(game, "kernel32.dll", "CreateFileW", (void *)&SharedSaveOpen);
        g_saveMovesShared = PatchImport(game, "kernel32.dll", "MoveFileExW", (void *)&SharedSaveMove);
    }

    void *__stdcall OpenGameFile(const wchar_t *path, unsigned long access, unsigned long share, void *security,
                                 unsigned long creation, unsigned long flags, void *templateFile)
    {
        return SharedSaveOpen(path, access, share, (LPSECURITY_ATTRIBUTES)security, creation, flags, (HANDLE)templateFile);
    }
#else
    void SharedSaves() {}
#ifdef _WIN32
    void *__stdcall OpenGameFile(const wchar_t *path, unsigned long access, unsigned long share, void *security,
                                 unsigned long creation, unsigned long flags, void *templateFile)
    {
        return CreateFileW(path, access, share, (LPSECURITY_ATTRIBUTES)security, creation, flags, (HANDLE)templateFile);
    }
#endif
#endif

    void DevAppData()
    {
    }

    static void Startup()
    {
#ifdef _WIN32
        g_mainThread = GetCurrentThreadId();
        AddVectoredExceptionHandler(1, OnCrash);
        g_unhandledBefore = SetUnhandledExceptionFilter(OnUnhandled);
#else
        g_mainThread = (unsigned long)pthread_self();
        LogCrashes();
#endif
        Profiles::Startup();   // (the active profile's folder: the game's user folder)
        Log("FTL: Rewind module loaded; the tick is %s", Tick::Fixed() ? "fixed at 60 Hz" : "FTL's own (vanilla)");
#if !defined(_WIN32) || (!defined(FTL_1_6_9) && !defined(FTL_1_6_12))
        CutStore();
#endif
#if defined(_WIN32) && !defined(FTL_1_6_9)
        Log("Instances: %s", g_ownLock ? "FTL's one-game lock is this game folder's (a normal FTL runs beside it)"
                                       : "FTL's one-game lock wasn't seen (Rewind loaded after FTL's main started?)");
#endif
#ifdef _WIN32
        if (!g_noControllersSet) Log("Controllers: FTLGame.exe's LoadLibraryW import wasn't found: FTL may take a controller");
        else Log("Controllers: none (FTL's XInput refused%s)", g_noControllers ? "" : "; FTL hasn't asked for it yet");
#ifndef REWIND_WEB
        if (g_saveOpensShared && g_saveMovesShared) Log("Saves: shared with programs that read them (run trackers); %ld waits for one so far", (long)g_saveWaits);
        else Log("Saves: FTLGame.exe's %s import wasn't found: a program reading a save may make FTL's save or load fail",
                 g_saveOpensShared ? "MoveFileExW" : "CreateFileW");
#endif
#else
        if (!g_noControllersSet) Log("Controllers: FTL.amd64's open import wasn't found: FTL may take a controller");
        else Log("Controllers: none (SIL's opens of /dev/input refused: %d so far)", __sync_fetch_and_add(&g_noControllers, 0));
#endif
        Memory::LogStart();
        Data::Start();   // (ftl.dat: complete, and its rules' fingerprint, logged)
        Random::InstallImports();
        Math::Install();
    }
}

HOOK_METHOD_PRIORITY(CApp, OnExecute, -9000, () -> int)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnExecute -> Begin (RewindCore.cpp)\n")
    Rewind::Startup();
    int result = super();
    Rewind::Verify::GameClosed();    // (a demo being checked from the command line: not verified, by its exit code too)
    // The game closes. On Windows FTL never calls CApp::OnCleanup (OnExecute ends with the sound's cleanup only), so the
    // world is still there; a run in progress was saved by CApp::OnRequestExit or Save and Quit. (Linux: below.)
    Rewind::Recorder::Close();
    Rewind::Profiles::AfterExit();   // (a switch of profiles: the game starts again)
    Rewind::Memory::Exit(result);    // (after a seek, the game ends here)
    return result;
}

#ifndef _WIN32
// FTL.amd64's OnExecute ends with CApp::OnCleanup (inlined, the only caller of WorldManager::OnCleanup): the world,
// the command GUI and the event generator are deleted before it returns. The recorder's close reads the run (the
// ship, the sector, the score: Recorder::Describe), so it comes first. (Closed already, the call above does nothing.)
// Not where Rewind itself takes the world down to make it anew before a load (CarryOver::FreshWorld): the game goes
// on there, and a recording with it. (Closed there, every checkpoint ended the demo's session: a Continue followed.)
HOOK_METHOD_PRIORITY(WorldManager, OnCleanup, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::OnCleanup -> Begin (RewindCore.cpp)\n")
    if (!Rewind::CarryOver::TakingWorldDown()) Rewind::Recorder::Close();
    super();
}
#endif

HOOK_METHOD_PRIORITY(ResourceControl, RenderLoadingBar, -9000, (float initialProgress, float finalProgress) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::RenderLoadingBar -> Begin (RewindCore.cpp)\n")
    Rewind::RenderVersion();
    super(initialProgress, finalProgress);
}

// FTL's version line in the main menu ("Steam 1.6.9"), in every language: "Steam 1.6.9 (Rewind 0.5)". And Rewind's own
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

