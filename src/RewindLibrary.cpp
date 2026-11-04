#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdlib>
#include <map>

#ifdef _WIN32
#include <windows.h>
#endif

// A folder's demos, as the browser lists them: a profile's, its fragments (a folder of their own), the external
// folder's. Each
// has a summary from the first chunks of its file: a finished demo begins with HEAD (what made it) and META (what the
// browser shows), so the rest isn't read. The summaries are kept in a cache file in each folder (library.cache), by
// each file's name, size and last write:
// a list of 1,000 demos opens without reading them. A run saved for Continue is listed by its partial demo (written at
// Save and Quit); a journal without one ("<demo>.saved") is listed itself, its summary from its
// SUSP chunk (the journal read whole: there are few).
// Whether a demo can be watched here is worked out as the list is made (it depends on this build, not the file).
namespace Rewind
{
    namespace Library
    {
        typedef std::vector<std::pair<std::string, std::string>> PairList;

        static const char *const CACHE = "library.cache";
        static const char *const CACHE_FORMAT = "1";   // the cache's own; another one is read as no cache

        static std::string Find(const PairList &pairs, const std::string &key)
        {
            for (const auto &pair : pairs)
            {
                if (pair.first == key) return pair.second;
            }
            return std::string();
        }

        static bool EndsWith(const std::string &text, const std::string &end)
        {
            return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
        }

        std::string Summary::Head(const std::string &key) const { return Find(head, key); }
        std::string Summary::Meta(const std::string &key) const { return Find(meta, key); }

        // The summary from the file itself.
        static void Read(Summary &s)
        {
            std::vector<Demo::Chunk> chunks;
            if (!s.waiting)
            {
                Demo::ReadStart(s.path, chunks, s.error);
            }
            else
            {
                bool complete = false;
                if (Demo::Read(s.path, chunks, complete, s.error)) s.error.clear();   // (a journal has no "END ")
            }
            for (const Demo::Chunk &chunk : chunks)
            {
                PairList pairs;
                if (!Demo::ParsePairs(chunk.data, pairs)) continue;
                if (chunk.tag == "HEAD") s.head = pairs;
                else if (chunk.tag == "META") s.meta = pairs;
                else if (chunk.tag == "SUSP")
                {
                    // A journal waiting for Continue: META as it would be if the run ended now.
                    s.meta = {{"start", Find(pairs, "start")}, {"end", Find(pairs, "end")}, {"seed", Find(pairs, "seed")},
                              {"ticks", Find(pairs, "tick")}, {"sessions", Find(pairs, "sessions")}, {"result", "waiting"}};
                    for (const auto &pair : pairs)
                    {
                        if (pair.first.compare(0, 5, "meta.") == 0 && pair.first != "meta.result") s.meta.emplace_back(pair.first.substr(5), pair.second);
                    }
                }
            }
            if (s.error.empty() && (s.head.empty() || s.meta.empty())) s.error = "it has no summary (HEAD and META)";
        }

        // Why a demo can't be watched here ("" when it can): it can't be read, its run goes on, or another build made it.
        static std::string Problem(const Summary &s)
        {
            if (!s.error.empty()) return "It can't be read: " + s.error + ".";
            if (s.waiting) return "The run goes on: Continue in the main menu resumes it. It can be watched once it is over.";
            PairList ours = Input::Head();
            std::string game = s.Head("game"), rewind = s.Head("rewind");
            // (Another FTL build of the same rules plays it alike: 1.6.9's demos play in 1.6.22.)
            if (Input::Rules(s.head) != Find(ours, "rules")) return "It was recorded with another game: " + game + ".";
            // (An older version's demo plays: Rewind keeps playing them as they were. A newer one's may need more.)
            if (!Input::PlaysVersion(rewind)) return "It was recorded with FTL: Rewind " + rewind + "; this is " + Find(ours, "rewind") + ".";
            return std::string();
        }

        // ---- The cache: META's pairs, one entry per file (its name: its size, last write, kind and summary)

        static std::map<std::string, Summary> LoadCache(const std::string &folder)
        {
            std::map<std::string, Summary> cached;
            std::string bytes;
            PairList entries;
            if (!Demo::ReadFile(folder + CACHE, bytes) || !Demo::ParsePairs(bytes, entries)) return cached;
            if (entries.empty() || entries[0].first != "format" || entries[0].second != CACHE_FORMAT) return cached;
            for (size_t i = 1; i < entries.size(); ++i)
            {
                PairList fields;
                if (!Demo::ParsePairs(entries[i].second, fields)) return std::map<std::string, Summary>();
                Summary s;
                s.file = entries[i].first;
                for (const auto &field : fields)
                {
                    if (field.first == "size") s.size = std::strtoull(field.second.c_str(), nullptr, 10);
                    else if (field.first == "written") s.written = std::strtoull(field.second.c_str(), nullptr, 10);
                    else if (field.first == "waiting") s.waiting = field.second == "1";
                    else if (field.first == "error") s.error = field.second;
                    else if (field.first.compare(0, 2, "h.") == 0) s.head.emplace_back(field.first.substr(2), field.second);
                    else if (field.first.compare(0, 2, "m.") == 0) s.meta.emplace_back(field.first.substr(2), field.second);
                }
                cached[s.file] = s;
            }
            return cached;
        }

        static void SaveCache(const std::string &folder, const std::vector<Summary> &list)
        {
            PairList entries = {{"format", CACHE_FORMAT}};
            for (const Summary &s : list)
            {
                PairList fields = {{"size", std::to_string(s.size)}, {"written", std::to_string(s.written)},
                                   {"waiting", s.waiting ? "1" : "0"}, {"error", s.error}};
                for (const auto &pair : s.head) fields.emplace_back("h." + pair.first, pair.second);
                for (const auto &pair : s.meta) fields.emplace_back("m." + pair.first, pair.second);
                entries.emplace_back(s.file, Demo::Pairs(fields));
            }
            std::string bytes = Demo::Pairs(entries);
            std::string path = folder + CACHE, temporary = path + ".tmp";
            FILE *f = std::fopen(temporary.c_str(), "wb");
            bool written = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
            if (f) std::fclose(f);
            std::remove(path.c_str());
            if (!written || std::rename(temporary.c_str(), path.c_str()) != 0) Log("Library: can't write %s", path.c_str());
        }

        std::vector<Summary> List() { return List(Profiles::DemosFolder()); }

        std::vector<Summary> List(const std::string &folder)
        {
            double started = RealMs();
            std::map<std::string, Summary> cached = LoadCache(folder);
            std::vector<Summary> list;
            int read = 0;
#ifdef _WIN32
            // (Every file, sorted out here: Windows' wildcards also match the short 8.3 names.)
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA((folder + "*").c_str(), &found);
            if (search != INVALID_HANDLE_VALUE)
            {
                do
                {
                    std::string name = found.cFileName;
                    bool waiting = EndsWith(name, ".dem.saved");
                    if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (!waiting && !EndsWith(name, ".dem"))) continue;
                    Summary s;
                    s.file = name;
                    s.size = (uint64_t)found.nFileSizeHigh << 32 | found.nFileSizeLow;
                    s.written = (uint64_t)found.ftLastWriteTime.dwHighDateTime << 32 | found.ftLastWriteTime.dwLowDateTime;
                    s.waiting = waiting;
                    auto at = cached.find(name);
                    if (at != cached.end() && at->second.size == s.size && at->second.written == s.written && at->second.waiting == waiting)
                    {
                        s = at->second;
                    }
                    else
                    {
                        s.path = folder + name;
                        Read(s);
                        ++read;
                    }
                    list.push_back(s);
                } while (FindNextFileA(search, &found));
                FindClose(search);
            }
#endif
            // A run saved for Continue: its partial demo stands for it, the journal behind it isn't listed.
            std::vector<Summary> shown;
            for (Summary &s : list)
            {
                bool demo = false;
                for (const Summary &other : list)
                {
                    demo = demo || (s.waiting && !other.waiting && other.file + ".saved" == s.file);
                }
                if (demo) continue;
                s.path = folder + s.file;
                s.problem = Problem(s);
                shown.push_back(s);
            }
            if (read > 0 || list.size() != cached.size()) SaveCache(folder, list);
            Log("Library: %u demos in %s (%d read, %u from the cache) in %.0f ms", (unsigned)shown.size(), folder.c_str(), read,
                (unsigned)(list.size() - read), RealMs() - started);
            return shown;
        }

        std::vector<std::string> Subfolders(const std::string &folder)
        {
            std::vector<std::string> names;
#ifdef _WIN32
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA((folder + "*").c_str(), &found);
            if (search == INVALID_HANDLE_VALUE) return names;
            do
            {
                std::string name = found.cFileName;
                if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && name != "." && name != "..") names.push_back(name);
            } while (FindNextFileA(search, &found));
            FindClose(search);
#endif
            std::sort(names.begin(), names.end());
            return names;
        }
    }
}
