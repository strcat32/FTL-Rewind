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

// The game's data (ftl.dat beside the executable), modded or not. Two things are checked once, at the start:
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
        static bool g_done = false, g_read = false;
        static int g_files = 0, g_missing = 0;
        static char g_kind[32] = "", g_fingerprint[65] = "", g_firstMissing[160] = "", g_problem[200] = "";

        struct Entry
        {
            std::string name;
            uint32_t flags, offset, size, unpacked;
        };

        static uint32_t BigU32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

        static std::string Path()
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

        static void Fail(const char *what)
        {
            std::snprintf(g_problem, sizeof(g_problem), "%s", what);
            std::snprintf(g_kind, sizeof(g_kind), "unreadable");
        }

        static void Compute()
        {
            Memory::OutsideArena outside;   // (megabytes read and dropped: none of it in the game's memory)
            auto began = std::chrono::steady_clock::now();
            std::string path = Path();
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return Fail("ftl.dat isn't there");
            uint8_t head[16];
            std::vector<Entry> entries;
            if (std::fread(head, 1, 16, f) != 16 || std::memcmp(head, "PKG\n", 4) != 0)
            {
                std::fclose(f);
                return Fail("ftl.dat isn't in FTL 1.6's package format");
            }
            uint32_t headerSize = (uint32_t)head[4] << 8 | head[5], entrySize = (uint32_t)head[6] << 8 | head[7];
            uint32_t count = BigU32(head + 8), namesSize = BigU32(head + 12);
            if (entrySize < 20 || count > 1000000 || namesSize > (64u << 20) || std::fseek(f, (long)headerSize, SEEK_SET) != 0)
            {
                std::fclose(f);
                return Fail("ftl.dat's package header doesn't make sense");
            }
            std::vector<uint8_t> table((size_t)count * entrySize), names(namesSize);
            if ((count && std::fread(table.data(), 1, table.size(), f) != table.size()) ||
                (namesSize && std::fread(names.data(), 1, names.size(), f) != names.size()))
            {
                std::fclose(f);
                return Fail("ftl.dat's package index is cut short");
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
            g_read = true;
            g_files = (int)entries.size();

            // Complete: every file of FTL's own data.
            std::vector<std::string> have;
            have.reserve(entries.size());
            for (const Entry &e : entries) have.push_back(e.name);
            std::sort(have.begin(), have.end());
            for (const char *want : FILES)
            {
                if (std::binary_search(have.begin(), have.end(), std::string(want))) continue;
                if (!g_missing++) std::snprintf(g_firstMissing, sizeof(g_firstMissing), "%s", want);
            }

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
            for (size_t i = 0; i < 32; ++i) std::snprintf(g_fingerprint + 2 * i, 3, "%02x", (unsigned char)digest[i]);
            bool vanilla = false;
            for (const char *v : VANILLA) vanilla = vanilla || std::strcmp(v, g_fingerprint) == 0;
            std::snprintf(g_kind, sizeof(g_kind), vanilla ? "vanilla" : "content-%.16s", g_fingerprint);
            long ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
            Log("Data: %s: %d files, %s; %s (fingerprint %s, %d files counted, %ld ms)", path.c_str(), g_files,
                g_missing ? "INCOMPLETE" : "complete", vanilla ? "FTL's own run data" : "modded rules", g_fingerprint,
                (int)records.size(), ms);
            if (!vanilla) Log("Data: its demos say data=%s: they play where the data's fingerprint is the same", g_kind);
            if (g_missing) Log("Data: %d of FTL's own files are missing, the first %s", g_missing, g_firstMissing);
        }

        static void Once()
        {
            if (g_done) return;
            g_done = true;
            Compute();
        }

        void Start() { Once(); }

        // The first time the main menu opens: an incomplete ftl.dat said in a notice (the installers copy the game's
        // ftl.dat as it is, modded or not). Not in the web player or a check from the command line: no one to read it.
        void MenuOpened()
        {
            static bool said = false;
            if (said) return;
            said = true;
            std::string problem = Problem();
            if (problem.empty() || Web::ViewOnly() || Verify::CommandLine()) return;
            Windows::ShowNotice("GAME DATA", problem + ". FTL may fail where it needs them. A mod may change FTL's files, but not leave "
                                "them out: restore FTL's own (in Steam: FTL's Properties, Installed Files, Verify integrity) and apply the mod again.",
                                {"OK"});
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
                std::snprintf(text, sizeof(text), "ftl.dat is incomplete: %d of FTL's own files are missing (%s%s)", g_missing,
                              g_firstMissing, g_missing > 1 ? ", ..." : "");
                return text;
            }
            return std::string();
        }
    }
}
