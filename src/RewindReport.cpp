#include "Global.h"
#include "Rewind.h"

#include <cmath>
#include <ctime>
#include <set>

// A run's report: one HTML file of a demo, to look at in a web browser or to pass on (the demo browser's REPORT). It
// shows the run as the demo site's page of it does: the page is drawn by the same code, which comes with the game as
// the file's template (ReportPage.cpp). The game puts into it what the demo says of its run (HEAD, META, the markers
// and the log), the player's own other runs to compare it with where they want that (counted here of their demos,
// below; the game asks nobody), and the demo itself, for the page's button that saves it again. FTL's own numbers a
// run's sectors are compared with (the sector yardsticks, the mean rewards) come with the template: every report
// has them, and its reader switches them on. The page loads nothing: it allows its own style and script alone. Every
// text of a demo is a stranger's: it goes in as JSON, and the page's script writes it as text.
//
// Its choices are the profile's (report_own, report_own_profile, report_own_days, report_demo, report_log,
// report_names, report_technical, report_legacy). Without the names a report says nothing of who played: the player's and the ship's
// name, the comment, the notes and the run code are left out, the demo isn't embedded (it holds them all), and the
// file is named by the run's start and ship. The legacy report is the run as the demo site drew it before 0.72: its
// tables alone, whatever the other choices say.
namespace Rewind
{
    namespace Report
    {
        namespace Page = ::Rewind::ReportPage;
        typedef std::vector<std::pair<std::string, std::string>> PairList;

        // The most of a demo's markers and log lines that go into a report, and of one line's text (a real run of
        // hours has a few thousand of each).
        static const size_t MAX_MARKS = 100000, MAX_LINES = 50000, MAX_ACTS = 2000000;
        static const uint64_t MAX_TEXT = 4096;
        // What names the player, in META.
        static const char *const NAMING[] = {"player", "ship_name", "comment", "notes", "note_ticks", "continues", "cycle_code"};

        static std::string Find(const PairList &pairs, const std::string &key)
        {
            for (const auto &pair : pairs)
            {
                if (pair.first == key) return pair.second;
            }
            return std::string();
        }

        static bool On(const char *key, bool byDefault)
        {
            const std::string value = Setting(key);
            return value.empty() ? byDefault : value == "on";
        }

        static std::string Lower(std::string text)
        {
            for (char &c : text) c = (char)std::tolower((unsigned char)c);
            return text;
        }

        // The periods REPORT's window offers for the player's own runs, in days (0: whenever they were played).
        static bool IsPeriod(int days)
        {
            for (const int offered : OWN_DAYS)
            {
                if (days == offered) return true;
            }
            return false;
        }

        Options Saved()
        {
            Options o;
            o.own = On("report_own", o.own);
            o.demo = On("report_demo", o.demo);
            o.log = On("report_log", o.log);
            o.names = On("report_names", o.names);
            o.technical = On("report_technical", o.technical);
            o.legacy = On("report_legacy", o.legacy);
            // (A profile that is no longer there: every profile's.)
            o.ownProfile = Setting("report_own_profile");
            bool known = false;
            for (const auto &profile : Profiles::All()) known = known || profile.first == o.ownProfile;
            if (!known) o.ownProfile.clear();
            const std::string days = Setting("report_own_days");
            o.ownDays = days.empty() || days.size() > 4 ? 0 : std::atoi(days.c_str());
            if (!IsPeriod(o.ownDays)) o.ownDays = 0;
            return o;
        }

        void Save(const Options &o)
        {
            const Options was = Saved();
            auto set = [](const char *key, bool now, bool before) {
                if (now != before) SetSetting(key, now ? "on" : "off");
            };
            set("report_own", o.own, was.own);
            set("report_demo", o.demo, was.demo);
            set("report_log", o.log, was.log);
            set("report_names", o.names, was.names);
            set("report_technical", o.technical, was.technical);
            set("report_legacy", o.legacy, was.legacy);
            if (o.ownProfile != was.ownProfile) SetSetting("report_own_profile", o.ownProfile);
            if (o.ownDays != was.ownDays) SetSetting("report_own_days", std::to_string(o.ownDays));
        }

        std::string Problem(const Library::Summary &demo)
        {
            if (!demo.error.empty()) return "It can't be read: " + demo.error + ".";
            if (demo.waiting) return "Its run isn't over: its demo comes with Save and Quit, or with the run's end.";
            if (demo.head.empty()) return "It can't be read.";
            if (demo.Meta("result") == "fragment")
                return demo.Meta("clip") == "1" ? "A clip has no report: the demo it comes from has." : "A fragment has no report.";
            return std::string();
        }

        // A file name's part of a text: letters, digits and '-' (anything else is a '-'), at most `most` of them.
        static std::string Named(const std::string &text, size_t most)
        {
            std::string out;
            for (char c : text)
            {
                if (out.size() >= most) break;
                const bool plain = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
                if (plain) out += c;
                else if (!out.empty() && out.back() != '-') out += '-';
            }
            while (!out.empty() && out.back() == '-') out.pop_back();
            return out;
        }

        // When a run began, as META's start says it ("2026-12-09T09:15:23Z"): seconds since 1970, UTC. 0: it doesn't say.
        static long long Began(const std::string &start)
        {
            if (start.size() != 20 || start[10] != 'T' || start[19] != 'Z') return 0;
            const std::string day = start.substr(0, 10), time = start.substr(11, 8);
            bool plain = true;
            for (size_t i = 0; i < day.size(); ++i) plain = plain && (i == 4 || i == 7 ? day[i] == '-' : day[i] >= '0' && day[i] <= '9');
            for (size_t i = 0; i < time.size(); ++i) plain = plain && (i == 2 || i == 5 ? time[i] == ':' : time[i] >= '0' && time[i] <= '9');
            if (!plain) return 0;
            // (Days by the calendar.)
            int year = std::atoi(day.c_str());
            const int month = std::atoi(day.c_str() + 5), dayOf = std::atoi(day.c_str() + 8);
            const int seconds = std::atoi(time.c_str()) * 3600 + std::atoi(time.c_str() + 3) * 60 + std::atoi(time.c_str() + 6);
            if (month < 1 || month > 12) return 0;
            year -= month <= 2;
            const long long era = (year >= 0 ? year : year - 399) / 400, ofEra = year - era * 400;
            const long long ofYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + dayOf - 1;
            const long long days = era * 146097 + ofEra * 365 + ofEra / 4 - ofEra / 100 + ofYear - 719468;
            return std::max(0LL, days * 86400 + seconds);
        }

        // (Without the names: by the run's start, written as demos' names have it, and its ship. The legacy report has
        // the names, as the site's page had.)
        std::string Path(const Library::Summary &demo, const Options &options)
        {
            if (options.names || options.legacy) return Library::ReportPath(demo.path);
            std::string name = "run";
            // (UTC there; here the computer's time, as the demos' own names have it.)
            const std::time_t when = (std::time_t)Began(demo.Meta("start"));
            char text[32] = "";
            const std::tm *local = when > 0 ? std::localtime(&when) : nullptr;
            if (local && std::strftime(text, sizeof(text), "%Y-%m-%d_%H-%M-%S", local)) name = text;
            const std::string ship = Named(Library::ShipType(demo.Meta("ship")), 40);
            return Library::ReportFolder() + name + (ship.empty() ? "" : "_" + ship) + ".html";
        }

        static std::string Hex(const std::string &bytes)
        {
            static const char DIGITS[] = "0123456789abcdef";
            std::string out;
            for (unsigned char c : bytes)
            {
                out += DIGITS[c >> 4];
                out += DIGITS[c & 15];
            }
            return out;
        }

        // The SHA-256 a demo ends with, of all before its "END " chunk (the demo site's name for the demo): the file's
        // chunks walked by their frames. Nothing, if it has none.
        static std::string EndHash(const std::string &bytes)
        {
            for (size_t at = 10; at + 13 <= bytes.size();)
            {
                const uint8_t *p = (const uint8_t *)bytes.data() + at;
                const uint32_t length = (uint32_t)p[5] | (uint32_t)p[6] << 8 | (uint32_t)p[7] << 16 | (uint32_t)p[8] << 24;
                if (length > bytes.size() - at - 13) break;
                if (std::memcmp(p, "END ", 4) == 0)
                {
                    Demo::Sha256 sha;
                    sha.Add(bytes.data(), at);
                    return Hex(sha.Digest());
                }
                at += 13 + (size_t)length;
            }
            return std::string();
        }

        // A chunk's pairs as a JSON object (`named`: with those that name the player).
        static std::string Object(const PairList &pairs, bool named)
        {
            std::string out = "{";
            for (const auto &pair : pairs)
            {
                bool naming = false;
                for (const char *key : NAMING) naming = naming || pair.first == key;
                if (naming && !named) continue;
                if (out.size() > 1) out += ',';
                out += Page::Text(pair.first) + ":" + Page::Text(pair.second);
            }
            return out + "}";
        }

        // The demo's markers (INDX) and log (LOGS) as the file has them, in its order: [tick, kind, value] and
        // [tick, kind, value, text]. (Not Index::ReadLog's, which is the log as the player shows it: its notes moved to
        // where they were begun.) Without the names, the notes are left out.
        static void Entries(const std::vector<Demo::Chunk> &chunks, bool named, std::string &marks, std::string &log)
        {
            size_t markCount = 0, lineCount = 0;
            marks = "[";
            log = "[";
            for (const Demo::Chunk &chunk : chunks)
            {
                const bool text = chunk.tag == "LOGS";
                if (!text && chunk.tag != "INDX") continue;
                size_t at = 0;
                uint64_t tick;
                if (!Demo::GetVarint(chunk.data, at, tick)) continue;
                while (at < chunk.data.size())
                {
                    uint64_t delta, length = 0;
                    int64_t value;
                    if (!Demo::GetVarint(chunk.data, at, delta) || at >= chunk.data.size()) break;
                    tick += delta;
                    const int kind = (uint8_t)chunk.data[at++];
                    if (!Demo::GetSigned(chunk.data, at, value)) break;
                    if (!text)
                    {
                        if (markCount >= MAX_MARKS) break;
                        marks += (markCount++ ? ",[" : "[") + std::to_string(tick) + "," + std::to_string(kind) + "," + std::to_string(value) + "]";
                        continue;
                    }
                    if (!Demo::GetVarint(chunk.data, at, length) || length > chunk.data.size() - at) break;
                    const std::string said = chunk.data.substr(at, (size_t)std::min<uint64_t>(length, MAX_TEXT));
                    at += (size_t)length;
                    if (kind == Index::LOG_NOTE && !named) continue;
                    if (lineCount >= MAX_LINES) break;
                    log += (lineCount++ ? ",[" : "[") + std::to_string(tick) + "," + std::to_string(kind) + "," + std::to_string(value) + "," + Page::Text(said) + "]";
                }
            }
            marks += "]";
            log += "]";
        }

        // The player's input as the report's page counts it (the site's src/pace.ts, packedActs): the keys and buttons
        // pressed, the turns of the wheel, how far the mouse went between them (in the game's pixels), and FTL's hotkeys as
        // they were set. Varints: the ticks since the act before, its kind (INPT's), then the key (0: a button, or a letter
        // typed, whose key no report says), the distance, or a hotkey's list, its place there and its key.
        static std::string Acts(const std::vector<Demo::Chunk> &chunks)
        {
            enum { KEY = 0, KEY_UP = 1, MOVE = 2, LEFT = 3, RIGHT = 5, MIDDLE = 7, WHEEL = 9, TEXT = 10, BLUR = 13, HOTKEY = 20 };
            struct Act { uint64_t tick; int kind; uint64_t a, b, c; };
            std::vector<Act> acts;
            std::set<int64_t> down;   // (a key held down repeats: one press)
            double way = 0.0;
            int64_t x = 0, y = 0;
            bool seen = false;
            const auto add = [&](uint64_t tick, int kind, uint64_t a) {
                if (way >= 1.0) acts.push_back({tick, MOVE, (uint64_t)std::floor(way + 0.5), 0, 0});
                if (way >= 1.0) way = 0.0;
                acts.push_back({tick, kind, a, 0, 0});
            };
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag != "INPT") continue;
                size_t at = 0;
                uint64_t tick;
                int64_t px = 0, py = 0;
                if (!Demo::GetVarint(chunk.data, at, tick)) continue;
                while (at < chunk.data.size() && acts.size() < MAX_ACTS)
                {
                    uint64_t delta, count;
                    int64_t a[7] = {};
                    if (!Demo::GetVarint(chunk.data, at, delta) || at >= chunk.data.size()) break;
                    tick += delta;
                    const int kind = (uint8_t)chunk.data[at++];
                    if (!Demo::GetVarint(chunk.data, at, count) || count > 7) break;
                    bool whole = true;
                    for (size_t i = 0; i < count; ++i) whole = whole && Demo::GetSigned(chunk.data, at, a[i]);
                    if (!whole) break;
                    if (kind == MOVE)
                    {
                        px += a[0];
                        py += a[1];
                        if (seen) way += std::hypot((double)(px - x), (double)(py - y));
                        x = px;
                        y = py;
                        seen = true;
                    }
                    else if (kind == KEY)
                    {
                        if (down.insert(a[0]).second) add(tick, KEY, (uint64_t)std::max<int64_t>(a[0], 0));
                    }
                    else if (kind == KEY_UP) down.erase(a[0]);
                    else if (kind == BLUR) down.clear();
                    else if (kind == TEXT && !acts.empty() && acts.back().kind == KEY && acts.back().tick == tick) acts.back().a = 0;
                    else if (kind == LEFT || kind == RIGHT || kind == MIDDLE || kind == WHEEL) add(tick, kind, 0);
                    else if (kind == HOTKEY && count == 3)
                        acts.push_back({tick, HOTKEY, (uint64_t)std::max<int64_t>(a[0], 0), (uint64_t)std::max<int64_t>(a[1], 0), (uint64_t)std::max<int64_t>(a[2], 0)});
                }
            }
            std::string out;
            uint64_t last = 0;
            for (const Act &act : acts)
            {
                Demo::PutVarint(out, act.tick > last ? act.tick - last : 0);
                last = std::max(last, act.tick);
                Demo::PutVarint(out, (uint64_t)act.kind);
                Demo::PutVarint(out, act.a);
                if (act.kind != HOTKEY) continue;
                Demo::PutVarint(out, act.b);
                Demo::PutVarint(out, act.c);
            }
            return out;
        }

        static std::string Now()
        {
            const std::time_t now = std::time(nullptr);
            char text[32] = "";
            if (const std::tm *utc = std::gmtime(&now)) std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", utc);
            return text;
        }

        // ---- The numbers a run is compared with
        //
        // FTL's own come with the report's template: the sector yardsticks and the mean rewards. The player's own
        // other runs are counted here when a report is made (OwnRuns, below) and go into it as a text of tables
        // (CSV: the demo site's src/meansfile.ts says what is in one, and the report's page reads it with that code).
        // Other players' runs are never compared with: how they play isn't known, so their numbers say little.
        //
        // Up to 0.72 the numbers were files in Rewind's folder "means": the community's (community.csv), FTL's
        // rewards (mikehopley.csv) and the player's own (own.csv), each written by the game with a first line that
        // holds a hash of the rest. Those nobody changed go to the bin, and the folder with them if nothing else is
        // in it; a file a player changed or put there is left alone.

        static const uint64_t MAX_NUMBERS = 1u << 20;   // such a file's most, in bytes
        static const char *const WRITTEN = "# FTL: Rewind wrote this file. Check: ";
        static const size_t CHECK_DIGITS = 16;

        static bool ReadNumbers(const std::string &path, std::string &bytes)
        {
            bytes.clear();
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return false;
            char buffer[65536];
            size_t n;
            while (bytes.size() <= MAX_NUMBERS && (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) bytes.append(buffer, n);
            std::fclose(f);
            return bytes.size() <= MAX_NUMBERS;
        }

        // The file is as the game wrote it.
        static bool Unchanged(const std::string &bytes)
        {
            const size_t mark = std::strlen(WRITTEN), end = bytes.find('\n');
            if (end != mark + CHECK_DIGITS || bytes.compare(0, mark, WRITTEN) != 0) return false;
            Demo::Sha256 sha;
            sha.Add(bytes.data() + end + 1, bytes.size() - end - 1);
            return bytes.compare(mark, CHECK_DIGITS, Hex(sha.Digest()).substr(0, CHECK_DIGITS)) == 0;
        }

        void RemoveOldNumbers()
        {
            static bool looked = false;
            if (looked) return;
            looked = true;
            const std::string folder = Profiles::Root() + "means/";
            if (!Files::Exists(folder)) return;
            for (const char *name : {"community.csv", "mikehopley.csv", "own.csv"})
            {
                const std::string path = folder + name;
                std::string bytes;
                if (!Files::Exists(path) || !ReadNumbers(path, bytes) || !Unchanged(bytes)) continue;
                if (Files::Trash(path)) Log("Report: %s removed: no longer used (the file was as the game wrote it)", path.c_str());
                else Log("Report: %s NOT removed (error %lu)", path.c_str(), Files::LastError());
            }
            if (!Files::List(folder, "*").empty()) Log("Report: %s kept: it has files the game didn't write, or that were changed", folder.c_str());
            else if (Files::Trash(folder)) Log("Report: %s removed: empty, and no longer used", folder.c_str());
        }

        static std::string Trimmed(const std::string &text)
        {
            size_t from = 0, to = text.size();
            while (from < to && (text[from] == ' ' || text[from] == '\t')) ++from;
            while (to > from && (text[to - 1] == ' ' || text[to - 1] == '\t' || text[to - 1] == '\r')) --to;
            return text.substr(from, to - from);
        }

        // A line's cells, apart by `by`: a cell in quotes as it is (two quotes in it: one).
        static std::vector<std::string> Cells(const std::string &line, char by)
        {
            std::vector<std::string> cells;
            std::string cell;
            bool quoted = false;
            for (size_t i = 0; i < line.size(); ++i)
            {
                const char c = line[i];
                if (quoted)
                {
                    if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') cell += line[++i];
                    else if (c == '"') quoted = false;
                    else cell += c;
                }
                else if (c == '"' && Trimmed(cell).empty())
                {
                    quoted = true;
                    cell.clear();
                }
                else if (c == by)
                {
                    cells.push_back(Trimmed(cell));
                    cell.clear();
                }
                else cell += c;
            }
            cells.push_back(Trimmed(cell));
            return cells;
        }

        // The table's head ("what,ship,..."): the cells' separator is the one after its first cell (a spreadsheet may
        // save a file with semicolons or tabs).
        static bool HeadLine(const std::string &line, char &by)
        {
            const size_t quote = !line.empty() && line[0] == '"' ? 1 : 0;
            if (line.size() < quote + 4 || Lower(line.substr(quote, 4)) != "what") return false;
            size_t at = quote + 4;
            if (quote && (at >= line.size() || line[at++] != '"')) return false;
            while (at < line.size() && line[at] == ' ') ++at;
            if (at >= line.size() || (line[at] != ',' && line[at] != ';' && line[at] != '\t')) return false;
            by = line[at];
            return true;
        }

        // A text's tables as its lines have them, for the windows that show them.
        std::vector<Sheet> NumbersTables(const std::string &bytes)
        {
            std::vector<Sheet> sheets;
            char by = ',';
            for (size_t at = 0; at < bytes.size();)
            {
                size_t end = bytes.find('\n', at);
                if (end == std::string::npos) end = bytes.size();
                const std::string line = Trimmed(bytes.substr(at, end - at));
                at = end + 1;
                if (line.empty() || line[0] == '#') continue;
                if (HeadLine(line, by))
                {
                    sheets.push_back(Sheet());
                    for (const std::string &cell : Cells(line, by)) sheets.back().head.push_back(Lower(cell));
                }
                else if (!sheets.empty()) sheets.back().rows.push_back(Cells(line, by));
            }
            return sheets;
        }

        double MeanReward(int difficulty, int sector) { return Page::MediumReward(difficulty, sector); }

        // ---- The player's own other runs: the means of their demos' runs
        //
        // The demos count that hold a whole run which was won or lost on the reported run's difficulty, played by
        // FTL's own rules (a mod's runs are another game's): every profile's or one's, played whenever or in the last
        // so many days, as the player chose. The reported run itself is left out, and a run that is there twice (a
        // demo copied to another profile) counts once. A number a demo doesn't have (an older version's) is left out
        // of that number's mean. Sector by sector, a run counts where it got past the sector, or won: the sector a
        // run was lost in isn't a whole one. The demo site counts a player's uploaded runs the same way (its
        // src/means.ts), so a report's page and the site's page of a run read alike.

        // A run's numbers, by their column in a file.
        enum Column { SCORE, SHIPS_DEFEATED, BEACONS_EXPLORED, SCRAP_COLLECTED, SCRAP_REWARDS, JUMPS, FIGHTS, STORES, EVENTS, DIVES, SPENT_IN_STORES, SCRAP_SPENT,
                      SCRAP_FROM_SALES, CREW_GAINED, CREW_LOST, CREW_DISMISSED, HULL_LOST, HULL_REPAIRED, LOWEST_HULL, HULL_LEFT, PAUSED_IN_FIGHTS, PAUSED_OUTSIDE, TIME,
                      NUMBER_COLUMNS };
        static const char *const COLUMN_NAMES[NUMBER_COLUMNS] = {
            "score", "ships defeated", "beacons explored", "scrap collected", "scrap in rewards", "jumps", "fights", "stores", "events", "dives", "spent in stores", "scrap spent",
            "scrap from sales", "crew gained", "crew lost", "crew dismissed", "hull lost", "hull repaired", "lowest hull", "hull left", "paused in fights", "paused outside", "time"};
        static const int LAST_SECTOR = 8;
        static const size_t MAX_SECTORS = 20;   // of a demo's lists

        static bool IsTime(int column) { return column == PAUSED_IN_FIGHTS || column == PAUSED_OUTSIDE || column == TIME; }

        // Runs' numbers summed: each column's sum, and of how many runs.
        struct Sums
        {
            int runs = 0;
            double sum[NUMBER_COLUMNS] = {};
            int count[NUMBER_COLUMNS] = {};
            void Add(int column, double value)
            {
                sum[column] += value;
                ++count[column];
            }
        };
        // A ship's runs of a difficulty, or every ship's: those won, those lost, each sector's, and each sector's of
        // the won runs alone (the pace a run is compared with).
        struct Set
        {
            Sums won, lost, sectors[LAST_SECTOR + 1], wonSectors[LAST_SECTOR + 1];
        };
        typedef std::map<std::pair<int, std::string>, Set> Sets;   // by difficulty and ship ("*": every ship)
        // The sectors of each kind, by difficulty and the kind's name: each one's scrap in medium rewards (its scrap
        // divided by FTL's medium scrap reward in a sector of that number: deeper sectors pay more). A run's sector is
        // compared with the sectors of its own kind, by their median.
        typedef std::map<std::pair<int, std::string>, std::vector<double>> Kinds;

        // A kind of sector by its name, as the report's page has it (the demo site's src/names.ts): the first sector
        // is the starting sector whatever its map says, the eighth the Last Stand. A kind the table doesn't have: as
        // the demo names it. Nothing: the demo doesn't say.
        static std::string KindName(long long n, const std::string &type)
        {
            static const char *const NAMES[][2] = {
                {"STANDARD_SPACE", "Civilian"},  {"CIVILIAN_SECTOR", "Civilian"}, {"ENGI_SECTOR", "Engi"},    {"ENGI_HOME", "Engi Homeworlds"},
                {"ZOLTAN_SECTOR", "Zoltan"},     {"ZOLTAN_HOME", "Zoltan Homeworlds"}, {"MANTIS_SECTOR", "Mantis"}, {"MANTIS_HOME", "Mantis Homeworlds"},
                {"ROCK_SECTOR", "Rock"},         {"ROCK_HOME", "Rock Homeworlds"}, {"PIRATE_SECTOR", "Pirate"}, {"REBEL_SECTOR", "Rebel"},
                {"REBEL_SECTOR_MINIBOSS", "Rebel Stronghold"}, {"LANIUS_SECTOR", "Abandoned"}, {"NEBULA_SECTOR", "Uncharted Nebula"},
                {"SLUG_SECTOR", "Slug"},         {"SLUG_HOME", "Slug Homeworlds"}, {"CRYSTAL_HOME", "Hidden Crystal Worlds"}, {"FINAL", "The Last Stand"}};
            if (n == 1) return "Starting sector";
            if (n == 8 && (type.empty() || type == "FINAL")) return "The Last Stand";
            if (type.empty() || type.size() > 40) return std::string();
            for (const char c : type)
            {
                if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return std::string();
            }
            for (const auto &name : NAMES)
            {
                if (type == name[0]) return name[1];
            }
            return type;
        }

        // A whole number as META writes one (at most `digits` of them).
        static bool Whole(const std::string &text, long long &value, size_t digits = 12, bool negative = true)
        {
            const size_t from = negative && !text.empty() && text[0] == '-' ? 1 : 0;
            if (text.size() == from || text.size() - from > digits) return false;
            for (size_t i = from; i < text.size(); ++i)
            {
                if (text[i] < '0' || text[i] > '9') return false;
            }
            value = std::atoll(text.c_str());
            return true;
        }

        // A list of META's ("12,0,,7"), entry by entry: -1 for one that isn't a number of at most `digits` digits.
        static std::vector<long long> Listed(const std::string &text, size_t digits = 6)
        {
            std::vector<long long> out;
            for (size_t at = 0; at <= text.size();)
            {
                size_t end = text.find(',', at);
                if (end == std::string::npos) end = text.size();
                long long value = -1;
                out.push_back(Whole(text.substr(at, end - at), value, digits, false) ? value : -1);
                at = end + 1;
            }
            return out;
        }

        // How many of the crew the run's player sent away: the summary's lines "<sector> dismissed <scrap> crew ...".
        static long long Dismissed(const std::string &items)
        {
            long long count = 0;
            for (size_t from = 0; from < items.size();)
            {
                const size_t to = std::min(items.find('\n', from), items.size());
                const std::string line = items.substr(from, to - from);
                const size_t kind = line.find(' '), scrap = kind == std::string::npos ? kind : line.find(' ', kind + 1);
                const size_t name = scrap == std::string::npos ? scrap : line.find(' ', scrap + 1);
                if (name != std::string::npos && line.compare(kind + 1, scrap - kind - 1, "dismissed") == 0 && line.compare(name + 1, 5, "crew ") == 0) ++count;
                from = to + 1;
            }
            return count;
        }

        // The run of a demo added to its ship's sets and every ship's. False: its run doesn't count.
        static bool AddRun(const Library::Summary &s, Sets &sets, Kinds &kinds)
        {
            auto number = [&](const char *key, long long &value) { return Whole(s.Meta(key), value); };
            auto orZero = [&](const char *key) {
                long long value = 0;
                return number(key, value) ? value : 0;
            };
            const std::string result = s.Meta("result"), ship = s.Meta("ship");
            const bool won = result == "victory";
            long long difficulty = -1, v = 0;
            if ((!won && result != "defeat") || s.Meta("summary") != "1" || ship.empty() || ship == "*") return false;
            // (Not a run's rest alone: a demo that begins with a save has only what came after it.)
            if (s.Meta("begins") == "save" && orZero("restarts") <= 0) return false;
            if (!number("difficulty", difficulty) || difficulty < 0 || difficulty > 2) return false;

            double value[NUMBER_COLUMNS] = {};
            bool has[NUMBER_COLUMNS] = {};
            auto set = [&](int column, double x) {
                value[column] = x;
                has[column] = true;
            };
            if (number("score", v)) set(SCORE, (double)v);
            if (number("ships_defeated", v)) set(SHIPS_DEFEATED, (double)v);
            if (number("beacons_explored", v)) set(BEACONS_EXPLORED, (double)v);
            if (number("scrap_collected", v)) set(SCRAP_COLLECTED, (double)v);
            set(JUMPS, Whole(s.Jumps(), v) ? (double)v : 0.0);
            set(FIGHTS, (double)orZero("fights"));
            set(STORES, (double)orZero("stores"));
            set(EVENTS, (double)orZero("events"));
            if (number("dives", v)) set(DIVES, (double)v);
            set(SPENT_IN_STORES, (double)orZero("scrap_spent"));
            set(SCRAP_FROM_SALES, (double)orZero("scrap_sold"));
            // (Before 0.72 a renamed crew member was written as one dismissed and one gained: counted as the demo says.)
            set(CREW_GAINED, (double)orZero("crew_gained"));
            // (Lost: dead for good, or taken by an event. META's crew_lost has those dismissed in it too. Since 0.72 the
            // summary's lines tell them apart; in an older demo they are among the dead. The site: src/runsum.ts, fromMeta.)
            const bool told = !s.Meta("systems_start").empty() && s.Meta("log_rules").empty();
            const long long dismissed = told ? Dismissed(s.Meta("items")) : 0;
            set(CREW_LOST, (double)std::max(0LL, orZero("crew_lost") - dismissed));
            if (told) set(CREW_DISMISSED, (double)dismissed);
            long long fought = 0, calm = 0;
            const bool hasFought = number("paused_fight", fought), hasCalm = number("paused_calm", calm);
            if (hasFought || hasCalm)
            {
                set(PAUSED_IN_FIGHTS, (double)fought);
                set(PAUSED_OUTSIDE, (double)calm);
            }
            // The run's time: real time from the timer's start to its stop (or the demo's end), with the time between its
            // sessions (as the demo browser's PLAY TIME).
            long long ticks = 0, from = 0, to = 0, away = 0;
            const bool hasTicks = number("ticks", ticks), hasFrom = number("timer_start", from), hasTo = number("timer_stop", to);
            if (hasFrom && (hasTo || hasTicks)) set(TIME, (double)((hasTo ? to : ticks) - from + std::max(0LL, number("timer_away", away) ? away : 0LL)));

            // The sectors' lists end with the sector the run was last in; a sector's time ends where the next begins.
            // (When each began: an empty entry is none, one that isn't a number keeps its place.)
            std::vector<long long> ats;
            const std::string began = s.Meta("sector_ticks");
            for (size_t from = 0; from < began.size();)
            {
                size_t to = began.find(',', from);
                if (to == std::string::npos) to = began.size();
                long long tick = -1;
                if (to > from) ats.push_back(Whole(began.substr(from, to - from), tick, 12, false) ? tick : -1);
                from = to + 1;
            }
            long long last = -1;
            const bool hasLast = number("sector", last);
            const long long first = std::min(99LL, std::max(1LL, (hasLast ? last : (long long)ats.size()) - (long long)ats.size() + 1));
            const long long end = (hasTo ? to : hasTicks ? ticks : 0) - (hasFrom ? from : 0);
            const std::vector<long long> scrap = Listed(s.Meta("sector_scrap")), hull = Listed(s.Meta("sector_hull")), damage = Listed(s.Meta("sector_damage")),
                                         repaired = Listed(s.Meta("sector_repaired")), low = Listed(s.Meta("sector_hull_low"));
            static const char *const SPENT[] = {"upgrades", "reactor", "systems", "equipment", "crew", "supplies", "repair", "events"};
            std::vector<std::vector<long long>> spent;
            for (const char *kind : SPENT)
            {
                const std::string list = s.Meta(std::string("sector_spent_") + kind);
                if (!list.empty()) spent.push_back(Listed(list));
            }
            auto at = [](const std::vector<long long> &list, size_t i) -> long long { return i < list.size() ? list[i] : -1; };
            std::vector<size_t> kept;
            for (size_t i = 0; i < ats.size() && kept.size() < MAX_SECTORS; ++i)
            {
                if (ats[i] >= 0) kept.push_back(i);
            }
            struct Sector
            {
                long long n, scrap, hull, damage, time;
                std::string type;
            };
            // (The sectors' kinds: a list as the others, of names.)
            std::vector<std::string> types;
            const std::string typed = s.Meta("sector_types");
            for (size_t from = 0; from <= typed.size();)
            {
                size_t to = typed.find(',', from);
                if (to == std::string::npos) to = typed.size();
                types.push_back(typed.substr(from, to - from));
                from = to + 1;
            }
            std::vector<Sector> sectors;
            long long lowest = -1, spentAll = 0;
            for (size_t k = 0; k < kept.size(); ++k)
            {
                const size_t i = kept[k];
                const long long next = k + 1 < kept.size() ? ats[kept[k + 1]] : end > 0 ? end : ats[i];
                sectors.push_back({first + (long long)i, at(scrap, i), at(hull, i), at(damage, i), std::max(0LL, next - ats[i]), i < types.size() ? types[i] : std::string()});
                if (at(low, i) >= 0 && (lowest < 0 || at(low, i) < lowest)) lowest = at(low, i);
                for (const auto &list : spent) spentAll += std::max(0LL, at(list, i));
            }
            if (!spent.empty() && !kept.empty()) set(SCRAP_SPENT, (double)spentAll);
            // (The run's scrap in medium rewards: its sectors' added up, the one it was lost in too: all it collected.)
            double inRewards = 0.0;
            bool anyRewards = false;
            for (const Sector &sector : sectors)
            {
                const double unit = sector.n >= 1 && sector.n <= LAST_SECTOR ? Page::MediumReward((int)difficulty, (int)sector.n) : 0.0;
                if (sector.scrap < 0 || unit <= 0.0) continue;
                inRewards += (double)sector.scrap / unit;
                anyRewards = true;
            }
            if (anyRewards) set(SCRAP_REWARDS, inRewards);
            if (number("kills_hull", v))
            {
                long long lost = 0, back = 0;
                for (const long long x : damage) lost += std::max(0LL, x);
                for (const long long x : repaired) back += std::max(0LL, x);
                set(HULL_LOST, (double)lost);
                set(HULL_REPAIRED, (double)back);
            }
            if (lowest >= 0) set(LOWEST_HULL, (double)lowest);

            for (const std::string &of : {ship, std::string("*")})
            {
                Set &into = sets[{(int)difficulty, of}];
                Sums &sums = won ? into.won : into.lost;
                ++sums.runs;
                for (int c = 0; c < NUMBER_COLUMNS; ++c)
                {
                    if (has[c]) sums.Add(c, value[c]);
                }
                for (const Sector &sector : sectors)
                {
                    if (sector.n < 1 || sector.n > LAST_SECTOR || !(won || (hasLast && sector.n < last))) continue;
                    for (Sums *here : {&into.sectors[sector.n], won ? &into.wonSectors[sector.n] : nullptr})
                    {
                        if (!here) continue;
                        ++here->runs;
                        if (sector.scrap >= 0) here->Add(SCRAP_COLLECTED, (double)sector.scrap);
                        if (sector.hull >= 0) here->Add(HULL_LEFT, (double)sector.hull);
                        if (sector.damage >= 0) here->Add(HULL_LOST, (double)sector.damage);
                        here->Add(TIME, (double)sector.time);
                    }
                }
            }
            // (The sectors by kind: those the run got past, as above.)
            for (const Sector &sector : sectors)
            {
                if (sector.n < 1 || sector.n > LAST_SECTOR || !(won || (hasLast && sector.n < last)) || sector.scrap < 0) continue;
                const double unit = Page::MediumReward((int)difficulty, (int)sector.n);
                const std::string kind = KindName(sector.n, sector.type);
                if (unit > 0.0 && !kind.empty()) kinds[{(int)difficulty, kind}].push_back((double)sector.scrap / unit);
            }
            return true;
        }

        // A number as a file has it: to two decimals at most.
        static std::string Decimal(double value)
        {
            char text[48];
            std::snprintf(text, sizeof(text), "%.2f", value);
            std::string out = text;
            while (out.back() == '0') out.pop_back();
            if (out.back() == '.') out.pop_back();
            return out == "-0" ? "0" : out;
        }

        // A cell of a file: in quotes where it has a separator, a quote or a line's end in it.
        static std::string Cell(const std::string &text)
        {
            if (text.find_first_of(",;\"\r\n") == std::string::npos && text == Trimmed(text)) return text;
            std::string out = "\"";
            for (const char c : text)
            {
                if (c == '"') out += '"';
                out += c;
            }
            return out + "\"";
        }

        // A mean as a file has it: to two decimals at most; a time as h:mm:ss (kept in ticks of a 60th of a second).
        static std::string Mean(const Sums &sums, int column)
        {
            if (sums.count[column] <= 0) return std::string();
            const double mean = sums.sum[column] / sums.count[column];
            char text[48];
            if (IsTime(column))
            {
                const long long seconds = (long long)std::floor(mean / 60.0 + 0.5);
                std::snprintf(text, sizeof(text), "%lld:%02lld:%02lld", seconds / 3600, seconds / 60 % 60, seconds % 60);
                return text;
            }
            std::snprintf(text, sizeof(text), "%.2f", mean);
            std::string out = text;
            while (out.back() == '0') out.pop_back();
            if (out.back() == '.') out.pop_back();
            return out == "-0" ? "0" : out;
        }

        // A row: what it is, whose runs, of which sector, how many, then the numbers (the last empty cells left out).
        static std::string Row(const char *what, const std::string &ship, int difficulty, int sector, const Sums &sums)
        {
            static const char *const DIFFICULTIES[] = {"Easy", "Normal", "Hard"};
            std::vector<std::string> cells = {what, ship == "*" ? std::string("all") : Library::ShipType(ship), DIFFICULTIES[difficulty],
                                              sector > 0 ? std::to_string(sector) : std::string(), std::to_string(sums.runs)};
            for (int c = 0; c < NUMBER_COLUMNS; ++c) cells.push_back(Mean(sums, c));
            while (cells.size() > 5 && cells.back().empty()) cells.pop_back();
            std::string line;
            for (const std::string &cell : cells) line += (line.empty() ? "" : ",") + Cell(cell);
            return line + "\n";
        }

        // A ship's place among FTL's, as the game's hangar has them; another blueprint's after them all.
        static int ShipOrder(const std::string &ship)
        {
            static const char *const ORDER[] = {"PLAYER_SHIP_HARD",   "PLAYER_SHIP_CIRCLE", "PLAYER_SHIP_FED",     "PLAYER_SHIP_ENERGY",    "PLAYER_SHIP_MANTIS",
                                                "PLAYER_SHIP_JELLY", "PLAYER_SHIP_ROCK",   "PLAYER_SHIP_STEALTH", "PLAYER_SHIP_ANAEROBIC", "PLAYER_SHIP_CRYSTAL"};
            if (ship == "*") return -1;
            std::string base = ship;
            int layout = 0;
            if (base.size() > 2 && base[base.size() - 2] == '_' && base.back() >= '2' && base.back() <= '3')
            {
                layout = base.back() - '1';
                base.resize(base.size() - 2);
            }
            for (int i = 0; i < (int)(sizeof(ORDER) / sizeof(ORDER[0])); ++i)
            {
                if (base == ORDER[i]) return i * 3 + layout;
            }
            return 1000;
        }

        static std::string Today()
        {
            const std::time_t now = std::time(nullptr);
            char text[32] = "";
            if (const std::tm *local = std::localtime(&now)) std::strftime(text, sizeof(text), "%Y-%m-%d", local);
            return text;
        }

        // A text in a line of the numbers: one line, no longer than `most` bytes (cut between characters).
        static std::string Said(std::string text, size_t most)
        {
            for (char &c : text)
            {
                if ((unsigned char)c < 0x20 || c == 0x7F) c = ' ';
            }
            text = Trimmed(text);
            if (text.size() > most)
            {
                size_t to = most;
                while (to > 0 && ((unsigned char)text[to] & 0xC0) == 0x80) --to;
                text.resize(to);
            }
            return text;
        }

        static std::string Counted(int n, const char *one, const char *many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

        Own OwnRuns(const Library::Summary &demo, const Options &options)
        {
            static const char *const DIFFICULTIES[] = {"Easy", "Normal", "Hard"};
            const double started = RealMs();
            Own own;
            long long level = -1;
            const std::string result = demo.Meta("result");
            if ((result != "victory" && result != "defeat") || !Whole(demo.Meta("difficulty"), level) || level < 0 || level > 2)
            {
                own.said = "This run was neither won nor lost: a report compares it with no runs.";
                return own;
            }
            // (A demo from elsewhere is another player's run: the runs here aren't that player's other runs.)
            const std::string elsewhere = Profiles::ExternalFolder();
            if (!elsewhere.empty() && demo.path.compare(0, elsewhere.size(), elsewhere) == 0)
            {
                own.said = "This demo is from elsewhere, another player's run: a report doesn't compare it with your own runs.";
                return own;
            }
            // Whose demos, and since when.
            std::vector<std::pair<std::string, std::string>> profiles;
            for (const auto &profile : Profiles::All())
            {
                if (options.ownProfile.empty() || profile.first == options.ownProfile) profiles.push_back(profile);
            }
            const long long since = options.ownDays > 0 ? (long long)std::time(nullptr) - (long long)options.ownDays * 86400 : 0;
            // A run by what names it: when it began, its seed and its ship. (One that says neither: its file.)
            auto runOf = [](const Library::Summary &s) {
                const std::string start = s.Meta("start"), seed = s.Meta("run_seed");
                return start.empty() && seed.empty() ? "file " + s.path : start + " " + seed + " " + s.Meta("ship");
            };
            const std::string reported = runOf(demo);
            // The runs that count, each once: of a run that is there twice, the demo that holds more of it.
            std::map<std::string, Library::Summary> runs;
            for (const auto &profile : profiles)
            {
                for (const Library::Summary &s : Library::List(Profiles::DemosFolderOf(profile.first)))
                {
                    if (!s.error.empty() || s.waiting || s.head.empty()) continue;
                    ++own.demos;
                    long long difficulty = -1, ticks = 0, others = 0;
                    if (s.path == demo.path || runOf(s) == reported) continue;
                    if (!Whole(s.Meta("difficulty"), difficulty) || difficulty != level) continue;
                    const std::string ended = s.Meta("result"), data = s.Head("data");
                    if (ended != "victory" && ended != "defeat") continue;
                    if (!data.empty() && data != "vanilla")
                    {
                        ++own.modded;
                        continue;
                    }
                    if (since > 0 && Began(s.Meta("start")) < since) continue;
                    const std::string key = runOf(s);
                    const auto there = runs.find(key);
                    Whole(s.Meta("ticks"), ticks);
                    if (there != runs.end() && (!Whole(there->second.Meta("ticks"), others) || others >= ticks)) continue;
                    runs[key] = s;
                }
            }
            Sets sets;
            Kinds kinds;
            for (const auto &run : runs)
            {
                if (!AddRun(run.second, sets, kinds)) continue;
                ++own.runs;
                const bool won = run.second.Meta("result") == "victory";
                own.wins += won ? 1 : 0;
                own.like += won == (result == "victory") ? 1 : 0;
            }
            const std::string levelName = DIFFICULTIES[level];
            // (Where from and since when, as the window and the report say it. A report without the names names no profile.)
            std::string from = "every profile", played = options.ownDays > 0 ? "in the last " + std::to_string(options.ownDays) + " days" : "at any time";
            if (!options.ownProfile.empty())
            {
                from = "one profile";
                for (const auto &profile : profiles)
                {
                    if (options.names && !options.legacy && !Said(profile.second, 40).empty()) from = "the profile \"" + Said(profile.second, 40) + "\"";
                }
            }
            if (own.runs == 0)
            {
                own.said = "No other runs on " + levelName + " that were won or lost, from " + from + ", played " + played + ": the report compares with none.";
                Log("Report: no own runs for %s: %d demos of %u profiles looked at, %d of modded rules, in %.0f ms", demo.file.c_str(), own.demos, (unsigned)profiles.size(),
                    own.modded, RealMs() - started);
                return own;
            }
            // Whose runs they are: the demo's player, where the report names anybody (and the name fits the line).
            const std::string player = options.names && !options.legacy ? Said(demo.Meta("player"), 40) : std::string();
            const bool named = !player.empty() && player.find_first_of("\"',;") == std::string::npos;
            own.name = (named ? player : std::string("this player")) + "'s other runs";
            own.about = "The other runs in " + (named ? player + "'s" : std::string("this player's")) + " own demos on " + levelName + ": " + Counted(own.runs, "run", "runs") + " (" +
                        Counted(own.wins, "win", "wins") + ", " + Counted(own.runs - own.wins, "loss", "losses") + ") from " + from + ", played " + played +
                        ", as FTL: Rewind counted them on " + Today() + ". Counted: runs that were won or lost and whose whole course is in the demo, by vanilla rules. This run itself is left out. Fewer than " +
                        std::to_string(FEWEST) + " runs or sectors say nothing: they aren't used.";
            own.said = Counted(own.runs, "other run", "other runs") + " on " + levelName + " (" + Counted(own.wins, "win", "wins") + ", " + Counted(own.runs - own.wins, "loss", "losses") + ") from " +
                       from + ", played " + played + ".";

            std::string csv = "# The player's own other runs, as FTL: Rewind counted them of their demos for this report (the demo site's src/meansfile.ts says how such a text is read).\n";
            csv += "name," + Cell(own.name) + "\n";
            csv += "about," + Cell(own.about) + "\n";
            csv += "what,ship,difficulty,sector,runs";
            for (const char *name : COLUMN_NAMES) csv += std::string(",") + name;
            csv += "\n";
            std::vector<std::pair<int, std::string>> keys;
            for (const auto &set : sets) keys.push_back(set.first);
            std::sort(keys.begin(), keys.end(), [](const std::pair<int, std::string> &a, const std::pair<int, std::string> &b) {
                if (a.first != b.first) return a.first < b.first;
                const int x = ShipOrder(a.second), y = ShipOrder(b.second);
                return x != y ? x < y : a.second < b.second;
            });
            for (const auto &key : keys)
            {
                const Set &set = sets[key];
                if (set.won.runs > 0) csv += Row("wins", key.second, key.first, 0, set.won);
                if (set.lost.runs > 0) csv += Row("losses", key.second, key.first, 0, set.lost);
                for (int n = 1; n <= LAST_SECTOR; ++n)
                {
                    if (set.sectors[n].runs > 0) csv += Row("sector", key.second, key.first, n, set.sectors[n]);
                }
                // (The won runs' sectors: every ship's alone, as the page reads them.)
                for (int n = 1; n <= LAST_SECTOR && key.second == "*"; ++n)
                {
                    if (set.wonSectors[n].runs > 0) csv += Row("sector of wins", key.second, key.first, n, set.wonSectors[n]);
                }
            }
            if (!kinds.empty())
            {
                csv += "what,difficulty,kind,sectors,in rewards\n";
                for (auto &kind : kinds)
                {
                    std::vector<double> &pays = kind.second;
                    std::sort(pays.begin(), pays.end());
                    const size_t middle = pays.size() / 2;
                    const double median = pays.size() % 2 ? pays[middle] : (pays[middle - 1] + pays[middle]) / 2.0;
                    csv += std::string("kind,") + DIFFICULTIES[kind.first.first] + "," + Cell(kind.first.second) + "," + std::to_string(pays.size()) + "," + Decimal(median) + "\n";
                }
            }
            own.csv = csv;
            Log("Report: own runs for %s: %d runs on %s (%d won, %d ended as this one) of %d demos of %u profiles%s%s, %d of modded rules left out, %u sets, %u bytes, in %.0f ms",
                demo.file.c_str(), own.runs, levelName.c_str(), own.wins, own.like, own.demos, (unsigned)profiles.size(), options.ownProfile.empty() ? "" : " (one picked)",
                options.ownDays > 0 ? (", the last " + std::to_string(options.ownDays) + " days").c_str() : "", own.modded, (unsigned)sets.size(), (unsigned)csv.size(), RealMs() - started);
            return own;
        }

        // ---- The report

        bool Write(const Library::Summary &demo, const Options &options, std::string &path, std::string &error)
        {
            const double started = RealMs();
            path = Path(demo, options);
            error = Problem(demo);
            if (!error.empty()) return false;
            if (demo.size > Demo::MAX_FILE)
            {
                error = "The demo is too big.";
                return false;
            }
            std::string bytes, why;
            std::vector<Demo::Chunk> chunks;
            bool complete = false;
            if (!Demo::ReadFile(demo.path, bytes) || !Demo::Read(demo.path, chunks, complete, why))
            {
                error = "The demo can't be read" + (why.empty() ? std::string(".") : ": " + why + ".");
                return false;
            }
            const std::string sha = complete ? EndHash(bytes) : std::string();
            if (sha.empty())
            {
                error = "The demo isn't whole" + (why.empty() ? std::string(".") : ": " + why + ".");
                return false;
            }
            PairList head, meta;
            bool hasHead = false, hasMeta = false;
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "HEAD" && !hasHead) hasHead = Demo::ParsePairs(chunk.data, head);
                else if (chunk.tag == "META" && !hasMeta) hasMeta = Demo::ParsePairs(chunk.data, meta);
            }
            if (!hasHead || !hasMeta)
            {
                error = "The demo doesn't say what its run was.";
                return false;
            }
            // (The legacy report: the run as the site's page had it, with its names, and nothing more.)
            const bool legacy = options.legacy, named = options.names || legacy, embedded = options.demo && named && !legacy;
            const std::string file = named ? demo.file : std::string(), result = Find(meta, "result"), ship = Find(meta, "ship");
            std::string marks, log, numbers, compared;
            Entries(chunks, named, marks, log);
            // (The player's own other runs: for a run that was won or lost, where there are any. The page opens with
            // them switched on: the player asked for them.)
            if (options.own && !legacy && (result == "victory" || result == "defeat"))
            {
                const Own own = OwnRuns(demo, options);
                if (!own.csv.empty())
                {
                    numbers = "{\"file\":\"\",\"csv\":" + Page::Text(own.csv) + "}";
                    compared = Counted(own.runs, "own run", "own runs");
                }
            }
            std::string run = "{\"file\":" + Page::Text(file) + ",\"size\":" + std::to_string(bytes.size()) + ",\"sha256\":" + Page::Text(sha) +
                              ",\"made\":" + Page::Text(Now()) + ",\"by\":" + Page::Text(VERSION) + ",\"head\":" + Object(head, true) +
                              ",\"meta\":" + Object(meta, named) + ",\"marks\":" + marks + ",\"log\":" + log +
                              ",\"acts\":\"" + (legacy ? std::string() : Page::Base64(Acts(chunks))) + "\"" +
                              ",\"fullLog\":" + (options.log && !legacy ? "true" : "false") + ",\"technical\":" + (options.technical && !legacy ? "true" : "false") +
                              ",\"numbers\":" + (numbers.empty() ? "null" : numbers) + ",\"vs\":" + (numbers.empty() ? "\"\"" : "\"player\"") +
                              ",\"legacy\":" + (legacy ? "true" : "false") + "}";
            const std::string title = (named ? demo.file : Library::ShipType(ship) + (result.empty() ? "" : ", " + result)) + " \xC2\xB7 FTL: Rewind";
            const std::string page = Page::Fill(title, run, embedded ? Page::Base64(bytes) : std::string());
            if (!Files::MakeFolder(Library::ReportFolder()) || !Files::Write(path, page))
            {
                error = "The report can't be written (" + path + ").";
                Log("Report: %s NOT written (error %lu)", path.c_str(), Files::LastError());
                return false;
            }
            Log("Report: %s written for %s: %u KB%s%s%s%s%s%s%s, in %.0f ms", path.c_str(), demo.file.c_str(), (unsigned)(page.size() >> 10),
                legacy ? ", the legacy report" : "", embedded ? ", the demo in it" : "", numbers.empty() ? "" : ", compared with ", compared.c_str(),
                options.log && !legacy ? ", the full log" : "", named ? "" : ", no names", options.technical && !legacy ? ", technical details" : "", RealMs() - started);
            return true;
        }
    }
}
