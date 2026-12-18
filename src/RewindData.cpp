#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <zlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

// The game's data, modded or not: the game's own ftl.dat (beside the executable) or a custom game file
// (<Rewind's folder>/custom_gamefiles/<name>.dat, a complete package of its own). Two things are checked once, at the
// start:
// - complete: it has every file FTL's own data has (RewindDataFiles.inc, made by tools/data-files.py from FTL's
//   ftl.dat files); a mod manager's data has them too, changed or not, and files of its own besides. That is all
//   asked of the assets: images, sound, music, fonts and translations may be anyone's, and the game uses them;
// - its fingerprint: the SHA-256 of the game's rules, data/'s files but the translations and the menus' words
//   (tools/data-files.py is the reference: both must give the same). A mod that changes only assets plays FTL's own
//   demos. HEAD's `data` is "vanilla" when the fingerprint is FTL's own data's (1.6.9, 1.6.13, 1.6.14 and 1.6.22
//   have the same), else "content-" and its first 16 hex digits: demos play where the fingerprint is the same.
//   (Before 0.69 `data` said "vanilla", by the file's size, or "modded".)
// The package is FTL 1.6's PKG, big-endian: "PKG\n", the header's size (u16), an entry's (u16), the entries (u32),
// the names' size (u32); an entry: the name's hash, flags (top byte; 1: deflated) and the name's offset in the names,
// the data's offset in the file, its size as stored, unpacked; then the names, zero-ended.
//
// Which file (Choose): the command line's (-gamefile <file>), rewind.cfg's (game_file <file>: the tests'), then
// gamefiles.ini in Rewind's folder: its "once" line (the next start alone: a demo of another game file watched,
// then back) and its "default" line; none of them: the game's own ftl.dat. A custom file that isn't there, lacks
// files of FTL's own or holds FTL: Hyperspace's data is never started with: the game plays its own ftl.dat and
// says why at the main menu.
//
// The game's own ftl.dat is never written. FTL opens the literal name twice: its package (SIL, through CreateFileW;
// Linux: open) and the music (BASS by the file's name, FileHelper::getResourceFile's; Linux: fopen). With a custom
// file in use those calls of the game get its path instead (the game's imports, patched as the instance lock's is).
namespace Rewind
{
    namespace Data
    {
        static const char *const VANILLA[] = {
#define REWIND_DATA_VANILLA(fingerprint) fingerprint,
#define REWIND_DATA_FILE(name)
#include "RewindDataFiles.inc"
#undef REWIND_DATA_VANILLA
#undef REWIND_DATA_FILE
        };
        static const char *const FILES[] = {
#define REWIND_DATA_VANILLA(fingerprint)
#define REWIND_DATA_FILE(name) name,
#include "RewindDataFiles.inc"
#undef REWIND_DATA_VANILLA
#undef REWIND_DATA_FILE
        };

        // (The result in fixed buffers: Rewind's strings in the arena would be undone by a restore.)
        static bool g_done = false, g_read = false, g_hyperspace = false;
        static int g_files = 0, g_missing = 0;
        static char g_kind[32] = "", g_fingerprint[65] = "", g_firstMissing[160] = "", g_problem[200] = "";
        static char g_file[1024] = "";       // the custom game file in use, its path ("": the game's own ftl.dat)
        static char g_name[200] = "ftl.dat"; // the file in use by its name
        static char g_fallback[500] = "";    // why the file chosen isn't the one in use ("": it is)
        static volatile long g_opens = 0, g_musicOpens = 0;   // FTL's opens that got the custom file

        struct Entry
        {
            std::string name;
            uint32_t flags, offset, size, unpacked;
        };

        static uint32_t BigU32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

        std::string OwnFile()
        {
            std::string path = Files::GameExecutable();
            size_t slash = path.find_last_of("/\\");
            return slash == std::string::npos ? std::string("ftl.dat") : path.substr(0, slash + 1) + "ftl.dat";
        }

        // An entry's bytes, the first `most` of them (0: all), unpacked, to `use` in pieces. False: it can't be read.
        template <typename Use>
        static bool ReadEntry(FILE *f, const Entry &e, size_t most, Use use)
        {
            static unsigned char in[65536], out[65536];
            if (std::fseek(f, (long)e.offset, SEEK_SET) != 0) return false;
            size_t left = e.size;
            if (!(e.flags & 1))
            {
                if (most && most < left) left = most;
                while (left)
                {
                    size_t n = std::fread(in, 1, left < sizeof(in) ? left : sizeof(in), f);
                    if (!n) return false;
                    use(in, n);
                    left -= n;
                }
                return true;
            }
            z_stream z;
            std::memset(&z, 0, sizeof(z));
            if (inflateInit(&z) != Z_OK) return false;
            size_t given = 0;
            int status = Z_OK;
            while (status != Z_STREAM_END && (!most || given < most))
            {
                if (!z.avail_in && left)
                {
                    size_t n = std::fread(in, 1, left < sizeof(in) ? left : sizeof(in), f);
                    if (!n) break;
                    left -= n;
                    z.next_in = in;
                    z.avail_in = (uInt)n;
                }
                z.next_out = out;
                z.avail_out = sizeof(out);
                status = inflate(&z, Z_NO_FLUSH);
                if (status != Z_OK && status != Z_STREAM_END) break;
                size_t n = sizeof(out) - z.avail_out;
                if (most && given + n > most) n = most - given;
                if (n) use(out, n);
                given += n;
                if (!n && !z.avail_in && !left) break;
            }
            inflateEnd(&z);
            return status == Z_STREAM_END || (most && given >= most);
        }

        // What of a file the fingerprint counts (tools/data-files.py's part): false when it counts nothing.
        static bool Part(FILE *f, const Entry &e, std::string &part)
        {
            const std::string &n = e.name;
            auto ends = [&](const char *s) { size_t k = std::strlen(s); return n.size() >= k && n.compare(n.size() - k, k, s) == 0; };
            auto whole = [&]() {
                Demo::Sha256 sha;
                bool ok = ReadEntry(f, e, 0, [&](const unsigned char *p, size_t k) { sha.Add(p, k); });
                part = ok ? sha.Digest() : std::string("unreadable");
                return true;
            };
            if (n.compare(0, 5, "data/") == 0)
            {
                std::string base = n.substr(5);
                if ((base.compare(0, 5, "text-") == 0 && ends(".xml")) || base == "text_misc.xml") return false;
                return whole();
            }
            return false;   // (img/, audio/, fonts/: anyone's, as the file has them)
        }

        // (By its name alone: the same rule as Part's.)
        bool InRules(const std::string &name)
        {
            if (name.compare(0, 5, "data/") != 0) return false;
            const std::string base = name.substr(5);
            const bool xml = base.size() >= 4 && base.compare(base.size() - 4, 4, ".xml") == 0;
            return !((base.compare(0, 5, "text-") == 0 && xml) || base == "text_misc.xml");
        }

        // What a package file is: Inspect's answer.
        struct Found
        {
            bool read = false;           // its index was read
            bool hyperspace = false;     // it holds FTL: Hyperspace's data (data/hyperspace.xml)
            bool vanilla = false;        // its rules are FTL's own
            int files = 0, missing = 0, counted = 0;
            long ms = 0;
            std::string firstMissing, fingerprint, kind = "unreadable", problem;
        };

        static void Inspect(const std::string &path, const std::string &name, Found &found)
        {
            Memory::OutsideArena outside;   // (megabytes read and dropped: none of it in the game's memory)
            auto began = std::chrono::steady_clock::now();
            auto fail = [&](const char *what) { found.problem = name + what; };
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return fail(" isn't there");
            uint8_t head[16];
            std::vector<Entry> entries;
            if (std::fread(head, 1, 16, f) != 16 || std::memcmp(head, "PKG\n", 4) != 0)
            {
                std::fclose(f);
                return fail(" isn't in FTL 1.6's package format");
            }
            uint32_t headerSize = (uint32_t)head[4] << 8 | head[5], entrySize = (uint32_t)head[6] << 8 | head[7];
            uint32_t count = BigU32(head + 8), namesSize = BigU32(head + 12);
            // (The index's size worked out in 64 bits: in 32, a large entry size times the count comes round to a small
            // table, and the entries would be read past its end.)
            if (entrySize < 20 || count > 1000000 || (uint64_t)count * entrySize > (64u << 20) || namesSize > (64u << 20) ||
                std::fseek(f, (long)headerSize, SEEK_SET) != 0)
            {
                std::fclose(f);
                return fail("'s package header doesn't make sense");
            }
            std::vector<uint8_t> table((size_t)count * entrySize), names(namesSize);
            if ((count && std::fread(table.data(), 1, table.size(), f) != table.size()) ||
                (namesSize && std::fread(names.data(), 1, names.size(), f) != names.size()))
            {
                std::fclose(f);
                return fail("'s package index is cut short");
            }
            entries.reserve(count);
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint8_t *p = table.data() + (size_t)i * entrySize;
                uint32_t flagsName = BigU32(p + 4), at = flagsName & 0xffffff;
                if (at >= namesSize) continue;
                const uint8_t *end = (const uint8_t *)std::memchr(names.data() + at, 0, namesSize - at);
                if (!end) continue;
                entries.push_back({std::string((const char *)names.data() + at, (size_t)(end - names.data() - at)), flagsName >> 24,
                                   BigU32(p + 8), BigU32(p + 12), BigU32(p + 16)});
            }
            found.read = true;
            found.files = (int)entries.size();

            // Complete: every file of FTL's own data. And Hyperspace's own file, which only its mods have.
            std::vector<std::string> have;
            have.reserve(entries.size());
            for (const Entry &e : entries) have.push_back(e.name);
            std::sort(have.begin(), have.end());
            for (const char *want : FILES)
            {
                if (std::binary_search(have.begin(), have.end(), std::string(want))) continue;
                if (!found.missing++) found.firstMissing = want;
            }
            found.hyperspace = std::binary_search(have.begin(), have.end(), std::string("data/hyperspace.xml"));

            // The fingerprint: the files read in the order they lie in the file, then the records sorted by name.
            std::vector<const Entry *> order;
            order.reserve(entries.size());
            for (const Entry &e : entries) order.push_back(&e);
            std::sort(order.begin(), order.end(), [](const Entry *a, const Entry *b) { return a->offset < b->offset; });
            std::vector<std::pair<std::string, std::string>> records;
            for (const Entry *e : order)
            {
                std::string part;
                if (Part(f, *e, part)) records.emplace_back(e->name, part);
            }
            std::fclose(f);
            std::sort(records.begin(), records.end());
            Demo::Sha256 sha;
            for (const auto &r : records)
            {
                uint32_t length = (uint32_t)(r.first.size() + 1 + r.second.size());
                uint8_t be[4] = {(uint8_t)(length >> 24), (uint8_t)(length >> 16), (uint8_t)(length >> 8), (uint8_t)length};
                sha.Add(be, 4);
                sha.Add(r.first.data(), r.first.size());
                sha.Add("", 1);
                sha.Add(r.second.data(), r.second.size());
            }
            std::string digest = sha.Digest();
            char hex[65] = "";
            for (size_t i = 0; i < 32; ++i) std::snprintf(hex + 2 * i, 3, "%02x", (unsigned char)digest[i]);
            found.fingerprint = hex;
            for (const char *v : VANILLA) found.vanilla = found.vanilla || found.fingerprint == v;
            found.kind = found.vanilla ? std::string("vanilla") : "content-" + found.fingerprint.substr(0, 16);
            found.counted = (int)records.size();
            found.ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
        }

        // Why a package isn't one to start the game with ("": it is).
        static std::string Unfit(const Found &found, const std::string &name)
        {
            if (!found.read) return found.problem;
            if (found.missing)
            {
                return name + " lacks " + std::to_string(found.missing) + " of FTL's own files (" + found.firstMissing +
                       (found.missing > 1 ? ", ..." : "") + ")";
            }
            if (found.hyperspace) return name + " holds FTL: Hyperspace's data, which doesn't play in FTL: Rewind";
            return std::string();
        }

        // ---- The game files Rewind keeps, and which one a start plays.
        std::string Folder() { return Profiles::Root() + "custom_gamefiles/"; }

        // A custom game file's name: a plain file name ending in .dat, nothing of a path.
        bool IsName(const std::string &name)
        {
            if (name.size() < 5 || name.size() > 120 || name.find_first_of("/\\:*?\"<>|") != std::string::npos || name[0] == '.') return false;
            std::string end = name.substr(name.size() - 4);
            for (char &c : end) c = (char)std::tolower((unsigned char)c);
            return end == ".dat";
        }

        // gamefiles.ini: "default <name>" and "once <name>" lines; "*" for the game's own ftl.dat.
        static std::string IniPath() { return Profiles::Root() + "gamefiles.ini"; }
        static void ReadIni(std::string &defaultName, std::string &onceName, bool &once)
        {
            defaultName.clear();
            onceName.clear();
            once = false;
            FILE *f = std::fopen(IniPath().c_str(), "rb");
            if (!f) return;
            std::string all;
            char buffer[4096];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0 && all.size() < 65536;) all.append(buffer, n);
            std::fclose(f);
            for (size_t at = 0; at < all.size();)
            {
                size_t end = all.find('\n', at);
                if (end == std::string::npos) end = all.size();
                std::string line = all.substr(at, end - at);
                at = end + 1;
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                size_t space = line.find(' ');
                if (space == std::string::npos) continue;
                std::string key = line.substr(0, space), value = line.substr(space + 1);
                if (value == "*") value.clear();
                else if (!IsName(value)) continue;
                if (key == "default") defaultName = value;
                else if (key == "once")
                {
                    onceName = value;
                    once = true;
                }
            }
        }
        static bool WriteIni(const std::string &defaultName, const std::string &onceName, bool once)
        {
            std::string text = "default " + (defaultName.empty() ? std::string("*") : defaultName) + "\n";
            if (once) text += "once " + (onceName.empty() ? std::string("*") : onceName) + "\n";
            return Files::Write(IniPath(), text);
        }

        std::string Default()
        {
            std::string defaultName, onceName;
            bool once;
            ReadIni(defaultName, onceName, once);
            return defaultName;
        }
        bool SetDefault(const std::string &name)
        {
            if (!name.empty() && !IsName(name)) return false;
            std::string defaultName, onceName;
            bool once;
            ReadIni(defaultName, onceName, once);
            Log("Data: the default game file is %s from now on", name.empty() ? "the game's own ftl.dat" : name.c_str());
            return WriteIni(name, onceName, once);
        }
        bool StartOnceWith(const std::string &name)
        {
            if (!name.empty() && !IsName(name)) return false;
            std::string defaultName, onceName;
            bool once;
            ReadIni(defaultName, onceName, once);
            Log("Data: the next start plays %s, once", name.empty() ? "the game's own ftl.dat" : name.c_str());
            return WriteIni(defaultName, name, true);
        }

#ifdef _WIN32
        // FTL's "ftl.dat", by a path's last part.
        static bool IsOwnName(const wchar_t *path)
        {
            size_t n = std::wcslen(path);
            return n >= 7 && _wcsicmp(path + n - 7, L"ftl.dat") == 0 && (n == 7 || path[n - 8] == L'\\' || path[n - 8] == L'/');
        }
        static bool IsOwnName(const char *path)
        {
            size_t n = std::strlen(path);
            return n >= 7 && _stricmp(path + n - 7, "ftl.dat") == 0 && (n == 7 || path[n - 8] == '\\' || path[n - 8] == '/');
        }
        static wchar_t g_fileW[1024] = L"";
        static HANDLE WINAPI OpenPackage(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD how, DWORD flags, HANDLE model)
        {
            if (name && g_fileW[0] && how == OPEN_EXISTING && IsOwnName(name))
            {
                InterlockedIncrement(&g_opens);
                name = g_fileW;
            }
            return OpenGameFile(name, access, share, security, how, flags, model);   // (the saves' sharing: SharedSaves)
        }
        // BASS_StreamCreateFile(mem, file, offset, length, flags): the music, each piece a stretch of the package,
        // which BASS opens by its name (not a wide one: no BASS_UNICODE in the flags).
        typedef DWORD(WINAPI *StreamCreateFile)(BOOL, const void *, uint64_t, uint64_t, DWORD);
        static StreamCreateFile g_streamCreateFile = nullptr;
        static DWORD WINAPI OpenMusic(BOOL memory, const void *file, uint64_t offset, uint64_t length, DWORD flags)
        {
            if (!memory && file && g_file[0] && !(flags & 0x80000000u) && IsOwnName((const char *)file))
            {
                InterlockedIncrement(&g_musicOpens);
                file = g_file;
            }
            return g_streamCreateFile(memory, file, offset, length, flags);
        }
        const char *Redirect(const char *path) { return path; }
#else
        const char *Redirect(const char *path)
        {
            if (!path || !g_file[0]) return path;
            size_t n = std::strlen(path);
            if (n < 7 || std::strcmp(path + n - 7, "ftl.dat") != 0 || (n > 7 && path[n - 8] != '/')) return path;
            __sync_fetch_and_add(&g_opens, 1);
            return g_file;
        }
        static FILE *OpenStream(const char *path, const char *mode) { return fopen(Redirect(path), mode); }
#endif

        // FTL's opens of its package go to the custom file from now on.
        static void RedirectOpens()
        {
#ifdef _WIN32
            for (char &c : g_file)
            {
                if (c == '/') c = '\\';
            }
            if (!MultiByteToWideChar(CP_ACP, 0, g_file, -1, g_fileW, (int)(sizeof(g_fileW) / sizeof(g_fileW[0])))) g_fileW[0] = 0;
            HMODULE game = GetModuleHandleA(nullptr), bass = GetModuleHandleA("bass.dll");
            g_streamCreateFile = bass ? (StreamCreateFile)(void *)GetProcAddress(bass, "BASS_StreamCreateFile") : nullptr;
            bool package = g_fileW[0] && PatchImport(game, "kernel32.dll", "CreateFileW", (void *)&OpenPackage);
            bool music = g_streamCreateFile && PatchImport(game, "bass.dll", "BASS_StreamCreateFile", (void *)&OpenMusic);
            Log("Data: FTL's opens of ftl.dat go to %s (the package%s, the music%s)", g_file, package ? "" : ": its import was NOT found",
                music ? "" : ": its import was NOT found");
#else
            // (FTL.amd64's open is patched already, for the controllers: it asks Redirect. See NoInputDevices.)
            bool stream = PatchImport(GameModule(), "libc.so.6", "fopen", (void *)&OpenStream);
            bool stream64 = PatchImport(GameModule(), "libc.so.6", "fopen64", (void *)&OpenStream);
            Log("Data: FTL's opens of ftl.dat go to %s (open; fopen%s, fopen64%s)", g_file, stream ? "" : ": not imported",
                stream64 ? "" : ": not imported");
#endif
        }

        static void Keep(const Found &found)
        {
            g_read = found.read;
            g_hyperspace = found.hyperspace;
            g_files = found.files;
            g_missing = found.missing;
            std::snprintf(g_kind, sizeof(g_kind), "%s", found.kind.c_str());
            std::snprintf(g_fingerprint, sizeof(g_fingerprint), "%s", found.fingerprint.c_str());
            std::snprintf(g_firstMissing, sizeof(g_firstMissing), "%s", found.firstMissing.c_str());
            std::snprintf(g_problem, sizeof(g_problem), "%s", found.problem.c_str());
        }

        static void LogFound(const std::string &path, const Found &found)
        {
            if (!found.read) return Log("Data: %s", found.problem.c_str());
            Log("Data: %s: %d files, %s; %s (fingerprint %s, %d files counted, %ld ms)", path.c_str(), found.files,
                found.missing ? "INCOMPLETE" : "complete", found.vanilla ? "FTL's own run data" : "modded rules",
                found.fingerprint.c_str(), found.counted, found.ms);
            if (found.missing) Log("Data: %d of FTL's own files are missing, the first %s", found.missing, found.firstMissing.c_str());
            if (found.hyperspace) Log("Data: it holds FTL: Hyperspace's data (data/hyperspace.xml)");
        }

        // The file this start plays: a custom one that is fit, else the game's own.
        // ---- The active profile's own game file. A profile is played with one game file's rules: its unlocked ships,
        // its scores and its saved run are of those. profiles.ini keeps the file for each profile ("gamefile <name>";
        // "*" or none: the game's own ftl.dat, which every profile of before 0.70 was played with).
        std::string Linked()
        {
            const std::string link = Setting("gamefile");
            return IsName(link) ? link : std::string();
        }

        // A file's rules as HEAD's data says them ("": it can't be read), kept for the last file asked.
        static std::string KindOf(const std::string &name)
        {
            static char kind[32] = "", of[200] = "?";
            if (name != of)
            {
                Found found;
                Inspect(name.empty() ? OwnFile() : Folder() + name, name.empty() ? std::string("ftl.dat") : name, found);
                std::snprintf(kind, sizeof(kind), "%s", found.read ? found.kind.c_str() : "");
                std::snprintf(of, sizeof(of), "%s", name.c_str());
            }
            return kind;
        }

        // ---- A demo of other rules, watched with a game file that has them (the browser's WATCH): the game starts
        // again with that file for once, offers the demo at the main menu, and starts again with the file of before
        // when the demo is left. gamefiles.watch in Rewind's folder, for that one start: the demo's path, and the
        // file to come back to.
        static char g_watch[1024] = "", g_back[200] = "";
        static bool g_return = false, g_answered = false;
        static std::string WatchPath() { return Profiles::Root() + "gamefiles.watch"; }

        static void ReadWatch(bool once)
        {
            FILE *f = std::fopen(WatchPath().c_str(), "rb");
            if (!f) return;
            char text[1400] = "";
            const size_t n = std::fread(text, 1, sizeof(text) - 1, f);
            std::fclose(f);
            std::remove(WatchPath().c_str());
            text[n] = 0;
            // (Without the start it was written for, it is nothing.)
            if (!once) return;
            const std::string all = text;
            const size_t first = all.find('\n'), second = first == std::string::npos ? first : all.find('\n', first + 1);
            if (second == std::string::npos || first == 0 || first >= sizeof(g_watch) || second - first - 1 >= sizeof(g_back)) return;
            std::snprintf(g_watch, sizeof(g_watch), "%s", all.substr(0, first).c_str());
            std::snprintf(g_back, sizeof(g_back), "%s", all.substr(first + 1, second - first - 1).c_str());
            g_return = true;
        }

        std::string FileFor(const std::string &kind, const std::string &name)
        {
            // (Demos of before 0.69 said only "modded": no file can be told to have their rules.)
            if (kind.empty() || kind == "modded") return std::string();
            std::vector<std::string> names;
            for (const Files::Entry &e : Files::List(Folder(), "*.dat"))
            {
                if (!e.folder && IsName(e.name) && e.name != name) names.push_back(e.name);
            }
            std::sort(names.begin(), names.end());
            names.insert(names.begin(), std::string());   // (the game's own)
            if (IsName(name)) names.insert(names.begin(), name);
            for (const std::string &n : names)
            {
                Found found;
                const std::string shown = n.empty() ? std::string("ftl.dat") : n;
                Inspect(n.empty() ? OwnFile() : Folder() + n, shown, found);
                if (Unfit(found, shown).empty() && found.kind == kind) return n.empty() ? std::string("*") : n;
            }
            return std::string();
        }

        bool WatchWith(const std::string &file, const std::string &demo)
        {
            const std::string back = g_file[0] ? std::string(g_name) : std::string("*");
            if (demo.empty() || demo.size() >= sizeof(g_watch) || demo.find('\n') != std::string::npos) return false;
            if (!Files::Write(WatchPath(), demo + "\n" + back + "\n")) return false;
            Log("Data: %s is to be watched with %s; afterwards %s again", demo.c_str(), file == "*" ? "the game's own ftl.dat" : file.c_str(),
                back == "*" ? "the game's own ftl.dat" : back.c_str());
            return StartOnceWith(file == "*" ? std::string() : file);
        }

        // The start for such a demo: asked at the main menu (a click, as the browser's WATCH is one).
        static void OfferWatch()
        {
            if (!g_watch[0]) return;
            std::string demo = g_watch;
            const size_t slash = demo.find_last_of("/\\");
            const std::string file = slash == std::string::npos ? demo : demo.substr(slash + 1);
            const std::string back = std::strcmp(g_back, "*") == 0 ? std::string("its own ftl.dat") : std::string(g_back);
            Log("Data: the game started with %s to watch %s; afterwards %s again", g_file[0] ? g_name : "its own ftl.dat", g_watch, back.c_str());
            Windows::ShowNotice("WATCH A DEMO",
                                "The game started with " + std::string(g_file[0] ? g_name : "its own ftl.dat") + " to watch " + file +
                                    ". When you leave the demo, the game starts again with " + back + ".",
                                {"WATCH", "CANCEL"}, [demo](int choice) {
                                    g_answered = true;
                                    if (choice == 0 && !Player::Open(demo))
                                        Windows::ShowNotice("DEMOS", "The demo didn't start: the log (rewind_log.txt) says why.", {"OK"});
                                });
        }

        void MenuShown()
        {
            if (!g_return || !g_answered || Player::Watching() || Windows::IsOpen()) return;
            g_return = false;
            Log("Data: the demo is left: back to %s", std::strcmp(g_back, "*") == 0 ? "the game's own ftl.dat" : g_back);
            if (!StartOnceWith(std::strcmp(g_back, "*") == 0 ? std::string() : std::string(g_back))) return;
            Profiles::StartAgain("back to the game file of before the demo");
        }

        static void Choose()
        {
            std::string wanted, source;   // a name in Folder(), or a path
            std::string defaultName, onceName;
            bool once = false;
            // (A game that verifies from the command line or plays in the browser has no folder of the player's.)
            if (!Verify::CommandLine() && !Web::ViewOnly())
            {
                ReadIni(defaultName, onceName, once);
                if (once) WriteIni(defaultName, std::string(), false);   // (this start's alone)
                ReadWatch(once);
            }
            std::string given = Verify::Option("-gamefile");
            if (!given.empty())
            {
                wanted = given;
                source = "the command line's game file";
            }
            else if (!Config("game_file").empty())
            {
                wanted = Config("game_file");
                source = "rewind.cfg's game file";
            }
            else if (once)
            {
                wanted = onceName;
                source = "the game file for this start";
            }
            else
            {
                wanted = defaultName;
                source = "the default game file";
                // The profile's own game file plays where the default's rules are others (the same rules: the
                // default, whose looks may be others).
                const std::string linked = Verify::CommandLine() || Web::ViewOnly() ? defaultName : Linked();
                if (linked != defaultName)
                {
                    const std::string shown = linked.empty() ? std::string("ftl.dat") : linked;
                    Found ofDefault, ofLinked;
                    Inspect(defaultName.empty() ? OwnFile() : Folder() + defaultName, defaultName.empty() ? std::string("ftl.dat") : defaultName, ofDefault);
                    Inspect(linked.empty() ? OwnFile() : Folder() + linked, shown, ofLinked);
                    const std::string unfit = Unfit(ofLinked, shown);
                    if (!unfit.empty())
                    {
                        std::snprintf(g_fallback, sizeof(g_fallback),
                                      "%s, the profile's game file, wasn't loaded: %s. The game plays the default game file: the "
                                      "profile's unlocked ships, scores and saved run may be of other rules.",
                                      shown.c_str(), unfit.c_str());
                        Log("Data: %s", g_fallback);
                    }
                    else if (!defaultName.empty() && !Unfit(ofDefault, defaultName).empty())
                    {
                        // (A default that can't be played: said, and the profile's plays.)
                        std::snprintf(g_fallback, sizeof(g_fallback), "%s, the default game file, wasn't loaded: %s. The game plays %s%s.",
                                      defaultName.c_str(), Unfit(ofDefault, defaultName).c_str(),
                                      linked.empty() ? "its own ftl.dat" : "the profile's game file, ", linked.c_str());
                        Log("Data: %s", g_fallback);
                        wanted = linked;
                        source = "the profile's game file";
                    }
                    else if (ofLinked.fingerprint != ofDefault.fingerprint)
                    {
                        Log("Data: the default game file (%s) has other rules than the profile's (%s): the profile's plays",
                            defaultName.empty() ? "the game's own ftl.dat" : defaultName.c_str(), linked.empty() ? "the game's own ftl.dat" : linked.c_str());
                        wanted = linked;
                        source = "the profile's game file";
                    }
                }
            }
            Found found;
            if (!wanted.empty())
            {
                const bool named = IsName(wanted);
                std::string path = named ? Folder() + wanted : wanted;
                if (!named && !Files::IsAbsolute(path)) path = Files::CurrentFolder() + "/" + path;
                std::string name = wanted.substr(wanted.find_last_of("/\\") == std::string::npos ? 0 : wanted.find_last_of("/\\") + 1);
                Inspect(path, name, found);
                LogFound(path, found);
                std::string unfit = path.size() >= sizeof(g_file) ? name + "'s path is too long" : Unfit(found, name);
                if (unfit.empty())
                {
                    std::snprintf(g_file, sizeof(g_file), "%s", path.c_str());
                    std::snprintf(g_name, sizeof(g_name), "%s", name.c_str());
                    Log("Data: the game plays %s, %s", g_name, source.c_str());
                    Keep(found);
                    RedirectOpens();
                    return;
                }
                std::snprintf(g_fallback, sizeof(g_fallback), "%s, %s, wasn't loaded: %s. The game plays its own ftl.dat.",
                              name.c_str(), source.c_str(), unfit.c_str());
                Log("Data: %s", g_fallback);
                found = Found();
            }
            std::string own = OwnFile();
            Inspect(own, "ftl.dat", found);
            LogFound(own, found);
            Keep(found);
        }

        // The custom game file in use: its checksum, which its demos say (META game_file_sha). From gamefiles.cache,
        // or worked out now (a second, once per file).
        static char g_checksum[65] = "";
        static std::vector<std::string> CacheLines();
        static std::string Cached(const FileInfo &file, const std::vector<std::string> &lines);
        static void SumInUse()
        {
            if (!g_file[0] || Verify::CommandLine() || Web::ViewOnly()) return;
            FileInfo file;
            file.name = g_name;
            file.path = g_file;
            std::replace(file.path.begin(), file.path.end(), '\\', '/');
            const size_t slash = file.path.find_last_of('/');
            for (const Files::Entry &e : Files::List(slash == std::string::npos ? std::string("./") : file.path.substr(0, slash + 1), file.name))
            {
                if (!e.folder) file.size = e.size;
            }
            file.written = Files::Written(file.path);
            file.read = true;
            file.checksum = Cached(file, CacheLines());
            if (file.checksum.empty()) Checksum(file);
            std::snprintf(g_checksum, sizeof(g_checksum), "%s", file.checksum.c_str());
        }

        static void Once()
        {
            if (g_done) return;
            g_done = true;
            Choose();
            SumInUse();
            if (g_read && std::strcmp(g_kind, "vanilla") != 0)
                Log("Data: its demos say data=%s: they play where the data's fingerprint is the same", g_kind);
        }

        void Start() { Once(); }
        std::string InUseChecksum()
        {
            Once();
            return g_checksum;
        }

        // The program of the FTL this game was copied from, as it is now ("": not found). The installers put the game into
        // that FTL's folder, as FTLRewind, or somewhere else where Windows doesn't let them write there: then that FTL's
        // folder is in installed_from.txt beside the game (since 0.72).
        static std::string InstalledFrom()
        {
            std::string own = OwnFile();
            std::replace(own.begin(), own.end(), '\\', '/');
            const std::string here = own.substr(0, own.rfind('/') + 1);
            std::vector<std::string> folders;
            if (FILE *f = std::fopen((here + "installed_from.txt").c_str(), "rb"))
            {
                char line[1024] = {};
                std::string from = std::fgets(line, sizeof(line), f) ? line : "";
                std::fclose(f);
                while (!from.empty() && (from.back() == '\n' || from.back() == '\r' || from.back() == ' ')) from.pop_back();
                if (!from.empty()) folders.push_back(from);
            }
            if (here.size() > 11 && here.compare(here.size() - 11, 11, "/FTLRewind/") == 0) folders.push_back(here.substr(0, here.size() - 11));
            for (const std::string &folder : folders)
            {
#ifdef _WIN32
                const std::string program = folder + "/FTLGame.exe";
#else
                const std::string program = folder + "/data/FTL.amd64";
#endif
                if (Files::Exists(program)) return program;
            }
            return std::string();
        }

        // Two files that aren't the same, byte for byte (false too where one can't be read).
        static bool Differ(const std::string &a, const std::string &b)
        {
            FILE *f = std::fopen(a.c_str(), "rb"), *g = f ? std::fopen(b.c_str(), "rb") : nullptr;
            bool differ = false;
            if (f && g)
            {
                static unsigned char first[1 << 16], second[1 << 16];
                size_t n;
                do
                {
                    n = std::fread(first, 1, sizeof(first), f);
                    differ = std::fread(second, 1, sizeof(second), g) != n || std::memcmp(first, second, n) != 0;
                } while (!differ && n == sizeof(first));
            }
            if (f) std::fclose(f);
            if (g) std::fclose(g);
            return differ;
        }

        // That FTL is another program than this game's now: its store has updated it (Steam does so by itself). The two
        // are compared only where that file was written since the last look (ftl_changed.txt in Rewind's folder: a line
        // "<when it was written> <its path>" for each): a change is said once, and a start needn't read them.
        static std::string Changed()
        {
            const std::string theirs = InstalledFrom();
            if (theirs.empty()) return std::string();
            const std::string path = Profiles::Root() + "ftl_changed.txt";
            const std::string now = std::to_string((unsigned long long)Files::Written(theirs)) + " " + theirs;
            std::string others;
            bool seen = false;
            if (FILE *f = std::fopen(path.c_str(), "rb"))
            {
                char text[1200];
                while (others.size() < 16384 && std::fgets(text, sizeof(text), f))
                {
                    std::string line = text;
                    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
                    const size_t space = line.find(' ');
                    if (line == now) seen = true;
                    else if (space != std::string::npos && line.compare(space + 1, std::string::npos, theirs) != 0) others += line + "\n";
                }
                std::fclose(f);
            }
            if (seen) return std::string();
            const bool changed = Differ(theirs, Files::GameExecutable());
            Log("Data: %s %s", theirs.c_str(), changed ? "isn't the program this game was copied from any more" : "is the program this game was copied from");
            // (Where that can't be kept, it would be said at every start: not at all, then.)
            if (!Files::Write(path, others + now + "\n") || !changed) return std::string();
            return "The FTL that FTL: Rewind was installed from has changed since (an update by its store, or a mod): " + theirs +
                   "\n\nFTL: Rewind has its own copy of the game, FTL " REWIND_FTL_VERSION ", and plays on as before. To play the changed FTL with it, run "
                   "FTL: Rewind's installer again (it says if it can't run that one). Your profiles and demos stay.";
        }

        // The first time the main menu opens: a game file that wasn't loaded, an incomplete ftl.dat or one with
        // Hyperspace's data, said in a notice (the installers copy the game's ftl.dat as it is, modded or not), or an FTL
        // that has changed since the install. Not in the web player or a check from the command line: no one to read it.
        void MenuOpened()
        {
            static bool said = false;
            if (said) return;
            said = true;
            if (g_file[0])
            {
                Log("Data: FTL opened %s %ld times for its package and %ld times for its music so far", g_name, (long)g_opens, (long)g_musicOpens);
            }
            if (Web::ViewOnly() || Verify::CommandLine()) return;
            OfferWatch();
            std::string problem = Problem();
            std::string text = g_fallback;
            if (!problem.empty())
            {
                text += std::string(text.empty() ? "" : "\n\n") + problem +
                        ". FTL may fail where it needs them. A mod may change FTL's files, but not leave them out: restore "
                        "FTL's own (in Steam: FTL's Properties, Installed Files, Verify integrity) and apply the mod again.";
            }
            else if (g_hyperspace)
            {
                text += std::string(text.empty() ? "" : "\n\n") +
                        "ftl.dat holds FTL: Hyperspace's data. Mods made for Hyperspace don't play in FTL: Rewind: the game may "
                        "fail or play wrong. Restore FTL's own ftl.dat (your mod manager's, or in Steam: FTL's Properties, "
                        "Installed Files, Verify integrity) and run FTL: Rewind's installer again.";
            }
            if (!text.empty()) Windows::ShowNotice(g_fallback[0] ? "GAME FILE" : "GAME DATA", text, {"OK"});
            else if (!g_watch[0])
            {
                const std::string changed = Changed();
                if (!changed.empty()) Windows::ShowNotice("FTL HAS CHANGED", changed, {"OK"});
            }
        }

        const char *Kind()
        {
            Once();
            return g_kind;
        }

        bool Complete()
        {
            Once();
            return g_read && !g_missing;
        }

        std::string Problem()
        {
            Once();
            if (g_problem[0]) return g_problem;
            if (g_missing)
            {
                char text[300];
                std::snprintf(text, sizeof(text), "%s is incomplete: %d of FTL's own files are missing (%s%s)", g_name, g_missing,
                              g_firstMissing, g_missing > 1 ? ", ..." : "");
                return text;
            }
            return std::string();
        }

        std::string File()
        {
            Once();
            return g_file[0] ? std::string(g_file) : OwnFile();
        }
        std::string InUse()
        {
            Once();
            return g_file[0] ? std::string(g_name) : std::string();
        }
        std::string Fallback()
        {
            Once();
            return g_fallback;
        }

        // ---- The run saved for Continue: under which rules. Mostly the profile's game file's; where a run is saved
        // under others (a file loaded for once), profiles.ini says so ("run_data <rules> <file>", "*": the game's own),
        // and Continue is refused while other rules play. A save without Rewind's seeds after it is vanilla FTL's,
        // made with the game's own ftl.dat (FTL's own profile, or an imported one).
        void RunSaved()
        {
            Once();
            if (Verify::CommandLine() || Web::ViewOnly()) return;
            const std::string now = std::string(g_kind) + " " + (g_file[0] ? g_name : "*");
            const std::string kept = Setting("run_data");
            if (kept.empty() ? KindOf(Linked()) == g_kind : kept == now) return;
            Log("Data: the run is saved under %s (%s): noted for Continue", g_kind, g_file[0] ? g_name : "the game's own ftl.dat");
            SetSetting("run_data", now);
        }

        std::string RunOf(const std::string &save)
        {
            Once();
            if (Verify::CommandLine() || Web::ViewOnly()) return std::string();
            std::string kind, file;
            const std::string kept = Setting("run_data");
            if (!Seeds::IsRewinds(save)) kind = KindOf(std::string());
            else if (kept.find(' ') != std::string::npos)
            {
                kind = kept.substr(0, kept.find(' '));
                file = kept.substr(kept.find(' ') + 1);
                if (!IsName(file)) file.clear();
            }
            else
            {
                file = Linked();
                kind = KindOf(file);
            }
            // (Rules that can't be told: not refused.)
            if (kind.empty() || kind == g_kind) return std::string();
            return file.empty() ? std::string("ftl.dat (the game's own)") : file;
        }

        // ---- The game files as the GAME FILES tab lists them: the game's own ftl.dat, then the custom ones by name.

        // The ftl.dat files FTL ships, by the whole file's SHA-256 (installer/builds.txt has the same).
        static const char *const SHIPPED[][2] = {
            {"d7c4744f91f96303c0342b30c2dcb63843050e0f489426200c683d02fb8abc7d", "FTL's own (1.6.9 to 1.6.14)"},
            {"5a4c570d5d21c2cdb5919c8ffb0b067aac188d2ebe330a07f1ff824e267061cc", "FTL's own (1.6.22)"},
            {"2f2d7107ced7498af188016fc2944e29572d9065119482803e094fc80b306b1d", "FTL's own (GOG 1.6.13)"},
            {"d4ae090884d567a7fd148760211b9da85c24a7fe983a9e2ad93b687613fc7830", "FTL's own (Epic 1.6.12)"},
        };

        // A file's checksum takes a second for FTL's 280 MB: kept in gamefiles.cache by the file's path, size and
        // date ("<sha256> <size> <written> <path>" lines), and worked out one file at a time (Checksum).
        static std::string CachePath() { return Profiles::Root() + "gamefiles.cache"; }
        static std::vector<std::string> CacheLines()
        {
            std::vector<std::string> lines;
            FILE *f = std::fopen(CachePath().c_str(), "rb");
            if (!f) return lines;
            std::string all;
            char buffer[4096];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0 && all.size() < (1u << 20);) all.append(buffer, n);
            std::fclose(f);
            for (size_t at = 0; at < all.size();)
            {
                size_t end = all.find('\n', at);
                if (end == std::string::npos) end = all.size();
                if (end > at) lines.push_back(all.substr(at, end - at));
                at = end + 1;
            }
            return lines;
        }
        static std::string CacheKey(const FileInfo &file) { return std::to_string(file.size) + " " + std::to_string(file.written) + " " + file.path; }
        static std::string Cached(const FileInfo &file, const std::vector<std::string> &lines)
        {
            const std::string key = CacheKey(file);
            for (const std::string &line : lines)
            {
                if (line.size() == 65 + key.size() && line.compare(65, std::string::npos, key) == 0) return line.substr(0, 64);
            }
            return std::string();
        }

        static void Describe(FileInfo &file)
        {
            file.kind = !file.read ? "not a game file"
                      : file.missing ? "incomplete: " + std::to_string(file.missing) + (file.missing == 1 ? " file" : " files") + " missing"
                      : file.hyperspace ? "needs FTL: Hyperspace"
                      : !file.vanilla ? "modded rules"
                      : file.checksum.empty() ? "vanilla rules"   // (the checksum says whether it is a file FTL ships)
                                              : "vanilla rules, other looks";
            if (file.read && !file.missing && !file.hyperspace && file.vanilla)
            {
                for (const auto &shipped : SHIPPED)
                {
                    if (file.checksum == shipped[0]) file.kind = shipped[1];
                }
            }
        }

        std::vector<FileInfo> List()
        {
            Once();
            std::vector<FileInfo> files;
            const std::string defaultName = Default();
            auto add = [&](const std::string &path, const std::string &name, bool own, uint64_t size, uint64_t written) {
                FileInfo file;
                file.name = name;
                file.path = path;
                file.own = own;
                file.size = size;
                file.written = written;
                // (The path in use has Windows' separators: compared without them.)
                std::string used = g_file, here = path;
                std::replace(used.begin(), used.end(), '\\', '/');
                std::replace(here.begin(), here.end(), '\\', '/');
                file.inUse = own ? !g_file[0] : here == used;
                file.isDefault = own ? defaultName.empty() : name == defaultName;
                Found found;
                Inspect(path, name, found);
                file.read = found.read;
                file.hyperspace = found.hyperspace;
                file.vanilla = found.vanilla;
                file.files = found.files;
                file.missing = found.missing;
                file.fingerprint = found.fingerprint;
                file.unfit = Unfit(found, name);
                files.push_back(file);
            };
            const std::string own = OwnFile();
            const size_t slash = own.find_last_of("/\\");
            uint64_t size = 0;
            for (const Files::Entry &e : Files::List(slash == std::string::npos ? std::string("./") : own.substr(0, slash + 1), "ftl.dat"))
            {
                if (!e.folder) size = e.size;
            }
            add(own, "ftl.dat", true, size, Files::Written(own));
            std::vector<Files::Entry> custom = Files::List(Folder(), "*.dat");
            std::sort(custom.begin(), custom.end(), [](const Files::Entry &a, const Files::Entry &b) { return a.name < b.name; });
            for (const Files::Entry &e : custom)
            {
                if (!e.folder && IsName(e.name)) add(Folder() + e.name, e.name, false, e.size, e.written);
            }
            const std::vector<std::string> cache = CacheLines();
            for (FileInfo &file : files)
            {
                file.checksum = Cached(file, cache);
                Describe(file);
            }
            return files;
        }

        bool Checksum(FileInfo &file)
        {
            if (!file.checksum.empty()) return true;
            FILE *f = std::fopen(file.path.c_str(), "rb");
            if (!f) return false;
            Demo::Sha256 sha;
            static unsigned char buffer[1 << 16];
            for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) sha.Add(buffer, n);
            std::fclose(f);
            const std::string digest = sha.Digest();
            char hex[65] = "";
            for (size_t i = 0; i < 32; ++i) std::snprintf(hex + 2 * i, 3, "%02x", (unsigned char)digest[i]);
            file.checksum = hex;
            Describe(file);
            Log("Data: %s%s: checksum %s (%s)", file.own ? "the game's own " : "", file.name.c_str(), hex, file.kind.c_str());
            // (The cache: this file's older lines out, at most 64 lines kept.)
            std::vector<std::string> lines = CacheLines();
            std::string text = file.checksum + " " + CacheKey(file) + "\n";
            int kept = 0;
            for (const std::string &line : lines)
            {
                const size_t size = line.size() > 65 ? line.find(' ', 65) : std::string::npos;
                const size_t path = size == std::string::npos ? size : line.find(' ', size + 1);
                if (path == std::string::npos || line.compare(path + 1, std::string::npos, file.path) == 0 || ++kept > 63) continue;
                text += line + "\n";
            }
            Files::Write(CachePath(), text);
            return true;
        }
    }
}
