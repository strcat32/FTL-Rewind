#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <sstream>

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

        // (Up to 0.721 a jump to the next sector counted twice: one too many in each sector after the list's first. META's
        // jumps_rule says that it doesn't: Index::Summary. The site: src/runsum.ts, fromMeta.)
        std::string Summary::Jumps() const
        {
            const std::string jumps = Meta("jumps"), sectors = Meta("sector_ticks");
            if (jumps.empty() || !Meta("jumps_rule").empty()) return jumps;
            return std::to_string(std::max(0L, std::strtol(jumps.c_str(), nullptr, 10) - (long)std::count(sectors.begin(), sectors.end(), ',')));
        }

        std::vector<std::string> Summary::SectorJumps() const
        {
            std::vector<std::string> out;
            std::istringstream list(Meta("sector_jumps"));
            const bool twice = Meta("jumps_rule").empty();
            for (std::string n; std::getline(list, n, ',');)
            {
                const long jumps = std::strtol(n.c_str(), nullptr, 10);
                out.push_back(twice && !out.empty() && jumps > 0 ? std::to_string(jumps - 1) : n);
            }
            return out;
        }

        std::string ShipType(const std::string &blueprint)
        {
            static const char *const SHIPS[][2] = {
                {"PLAYER_SHIP_HARD", "Kestrel"}, {"PLAYER_SHIP_STEALTH", "Stealth"}, {"PLAYER_SHIP_MANTIS", "Mantis"},
                {"PLAYER_SHIP_CIRCLE", "Engi"},  {"PLAYER_SHIP_FED", "Federation"},  {"PLAYER_SHIP_JELLY", "Slug"},
                {"PLAYER_SHIP_ROCK", "Rock"},    {"PLAYER_SHIP_ENERGY", "Zoltan"},   {"PLAYER_SHIP_CRYSTAL", "Crystal"},
                {"PLAYER_SHIP_ANAEROBIC", "Lanius"}};
            std::string base = blueprint;
            char layout = 'A';
            if (base.size() > 2 && base[base.size() - 2] == '_' && base.back() >= '2' && base.back() <= '3')
            {
                layout = (char)('A' + (base.back() - '1'));
                base.resize(base.size() - 2);
            }
            for (const auto &ship : SHIPS)
            {
                if (base == ship[0]) return std::string(ship[1]) + " " + layout;
            }
            return blueprint;
        }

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
                // (The first of each, as a playback's check reads them: VERIFY refuses a demo with two.)
                if (chunk.tag == "HEAD") { if (s.head.empty()) s.head = pairs; }
                else if (chunk.tag == "META") { if (s.meta.empty()) s.meta = pairs; }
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

        // A demo of this game and a version that plays, recorded with other game data's rules: a game file that has
        // them plays it (the browser's WATCH looks for one; the web player, which has the viewer's one file, plays it
        // under this file's rules and says so).
        bool OtherData(const PairList &head)
        {
            PairList ours = Input::Head();
            if (Input::SameRules(head, ours)) return false;
            std::string rewind;
            for (const auto &p : head)
            {
                if (p.first == "rewind") rewind = p.second;
            }
            auto base = [](const std::string &rules) { return rules.substr(0, rules.find(" with ")); };
            return base(Input::Rules(head)) == base(Input::Rules(ours)) && Input::PlaysVersion(rewind);
        }

        // Why a demo can't be watched here ("" when it can): it can't be read, its run goes on, or another build made it.
        static std::string Problem(const Summary &s)
        {
            if (!s.error.empty()) return "It can't be read: " + s.error + ".";
            if (s.waiting) return "The run goes on: its profile's Continue (in the main menu) resumes it. It can be watched once it is over.";
            return HeadProblem(s.head);
        }

        std::string HeadProblem(const PairList &head)
        {
            PairList ours = Input::Head();
            std::string game, rewind;
            for (const auto &p : head)
            {
                if (p.first == "game") game = p.second;
                else if (p.first == "rewind") rewind = p.second;
            }
            // (Another FTL build of the same rules plays it alike: 1.6.9's demos play in 1.6.22.)
            const std::string theirs = Input::Rules(head), mine = Input::Rules(ours);
            if (!Input::SameRules(head, ours))
            {
                // (Modded rules, data/'s files of a mod manager's ftl.dat, play by other rules than vanilla's. Modded
                // images, sound or translations don't: such data plays FTL's own demos.)
                const bool myMod = mine.find(" with ") != std::string::npos, theirMod = theirs.find(" with ") != std::string::npos;
                if (myMod && !theirMod) return "This game's data (ftl.dat) has modded rules: it plays demos of vanilla FTL out of step.";
                if (theirMod && !myMod) return "It was recorded with modded rules in its game data (ftl.dat).";
                if (myMod && theirMod) return "It was recorded with other modded rules in its game data (ftl.dat) than this game's.";
                return "It was recorded with another game: " + game + ".";
            }
            // (An older version's demo plays: Rewind keeps playing them as they were. A newer one's may need more.)
            if (!Input::PlaysVersion(rewind)) return Input::VersionProblem(rewind);
            return std::string();
        }

        // ---- The cache: META's pairs, one entry per file (its name: its size, last write, kind and summary)

        // A cache file is kept only in the profiles' own demos folders. Any other folder's (the external folder's and
        // its subfolders': files from elsewhere) summaries are kept in memory, for this game: no cache file found
        // there is believed (it could say anything of the demos beside it), and none is written there.
        static bool OwnFolder(const std::string &folder)
        {
            const std::string demos = Profiles::Root() + "demos/";
            return folder.size() > demos.size() && folder.compare(0, demos.size(), demos) == 0 && folder.find("..") == std::string::npos;
        }

        static std::map<std::string, std::map<std::string, Summary>> &SessionCache()
        {
            static std::map<std::string, std::map<std::string, Summary>> cache;
            return cache;
        }

        static std::map<std::string, Summary> LoadCache(const std::string &folder)
        {
            if (!OwnFolder(folder)) return SessionCache()[folder];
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
            if (!OwnFolder(folder))
            {
                std::map<std::string, Summary> &kept = SessionCache()[folder];
                kept.clear();
                for (const Summary &s : list) kept[s.file] = s;
                return;
            }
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
            // (Through a new file that takes the name: a link under either name is replaced, never written through.)
            std::string path = folder + CACHE;
            if (!Files::Write(path, bytes)) Log("Library: can't write %s", path.c_str());
        }

        std::vector<Summary> List() { return List(Profiles::DemosFolder()); }

        std::vector<Summary> List(const std::string &folder)
        {
            double started = RealMs();
            std::map<std::string, Summary> cached = LoadCache(folder);
            std::vector<Summary> list;
            int read = 0;
            // (Every file, sorted out here: Windows' wildcards also match the short 8.3 names.)
            for (const Files::Entry &e : Files::List(folder))
            {
                bool waiting = EndsWith(e.name, ".dem.saved");
                if (e.folder || (!waiting && !EndsWith(e.name, ".dem"))) continue;
                Summary s;
                s.file = e.name;
                s.size = e.size;
                s.written = e.written;
                s.waiting = waiting;
                auto at = cached.find(e.name);
                if (at != cached.end() && at->second.size == s.size && at->second.written == s.written && at->second.waiting == waiting)
                {
                    s = at->second;
                }
                else
                {
                    s.path = folder + e.name;
                    Read(s);
                    ++read;
                }
                list.push_back(s);
            }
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
                s.otherData = s.error.empty() && !s.waiting && OtherData(s.head);
                shown.push_back(s);
            }
            if (read > 0 || list.size() != cached.size()) SaveCache(folder, list);
            Log("Library: %u demos in %s (%d read, %u from the cache) in %.0f ms", (unsigned)shown.size(), folder.c_str(), read,
                (unsigned)(list.size() - read), RealMs() - started);
            return shown;
        }

        std::string ReportFolder() { return Profiles::Root() + "stats/"; }

        std::string ReportPath(const std::string &demo)
        {
            std::string name = demo.substr(demo.find_last_of("/\\") + 1);
            if (EndsWith(name, ".dem")) name.resize(name.size() - 4);
            return ReportFolder() + name + ".html";
        }

        std::vector<std::string> Subfolders(const std::string &folder)
        {
            std::vector<std::string> names;
            for (const Files::Entry &e : Files::List(folder))
            {
                if (e.folder) names.push_back(e.name);
            }
            std::sort(names.begin(), names.end());
            return names;
        }
    }
}
