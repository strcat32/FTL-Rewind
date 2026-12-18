#include "Global.h"
#include "Rewind.h"

#include <ctime>

// A run's report: one HTML file of a demo, to look at in a web browser or to pass on (the demo browser's REPORT). It
// shows the run as the demo site's page of it does: the page is drawn by the same code, which comes with the game as
// the file's template (ReportPage.cpp). The game puts into it what the demo says of its run (HEAD, META, the markers
// and the log), the numbers of other runs to compare it with (a file of the "means" folder, below; the game asks
// nobody), and the demo itself, for the page's button that saves it again. The page loads nothing: it allows its own
// style and script alone. Every text of a demo, and of a file of numbers, is a stranger's: it goes in as JSON, and the
// page's script writes it as text.
//
// Its choices are the profile's (report_compare, report_numbers, report_demo, report_log, report_names,
// report_technical, report_legacy). Without the names a report says nothing of who played: the player's and the ship's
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
        static const size_t MAX_MARKS = 100000, MAX_LINES = 50000;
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

        // A file of numbers by its name: in the folder itself, and a .csv.
        static bool IsCsv(const std::string &name)
        {
            return name.size() > 4 && name.size() <= 120 && Lower(name.substr(name.size() - 4)) == ".csv" && name.find_first_of("/\\:") == std::string::npos;
        }

        Options Saved()
        {
            Options o;
            o.compare = On("report_compare", o.compare);
            o.demo = On("report_demo", o.demo);
            o.log = On("report_log", o.log);
            o.names = On("report_names", o.names);
            o.technical = On("report_technical", o.technical);
            o.legacy = On("report_legacy", o.legacy);
            o.numbers = Setting("report_numbers");
            if (!IsCsv(o.numbers)) o.numbers.clear();
            return o;
        }

        void Save(const Options &o)
        {
            const Options was = Saved();
            auto set = [](const char *key, bool now, bool before) {
                if (now != before) SetSetting(key, now ? "on" : "off");
            };
            set("report_compare", o.compare, was.compare);
            set("report_demo", o.demo, was.demo);
            set("report_log", o.log, was.log);
            set("report_names", o.names, was.names);
            set("report_technical", o.technical, was.technical);
            set("report_legacy", o.legacy, was.legacy);
            if (o.numbers != was.numbers) SetSetting("report_numbers", o.numbers);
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

        // (Without the names: by the run's start, written as demos' names have it, and its ship. The legacy report has
        // the names, as the site's page had.)
        std::string Path(const Library::Summary &demo, const Options &options)
        {
            if (options.names || options.legacy) return Library::ReportPath(demo.path);
            std::string name = "run";
            const std::string start = demo.Meta("start");
            if (start.size() == 20 && start[10] == 'T' && start[19] == 'Z')
            {
                const std::string day = start.substr(0, 10), time = start.substr(11, 8);
                bool plain = true;
                for (size_t i = 0; i < day.size(); ++i) plain = plain && (i == 4 || i == 7 ? day[i] == '-' : day[i] >= '0' && day[i] <= '9');
                for (size_t i = 0; i < time.size(); ++i) plain = plain && (i == 2 || i == 5 ? time[i] == ':' : time[i] >= '0' && time[i] <= '9');
                if (plain)
                {
                    // (UTC there; here the computer's time, as the demos' own names have it. Days by the calendar.)
                    int year = std::atoi(day.c_str());
                    const int month = std::atoi(day.c_str() + 5), dayOf = std::atoi(day.c_str() + 8);
                    const int seconds = std::atoi(time.c_str()) * 3600 + std::atoi(time.c_str() + 3) * 60 + std::atoi(time.c_str() + 6);
                    year -= month <= 2;
                    const long long era = (year >= 0 ? year : year - 399) / 400, ofEra = year - era * 400;
                    const long long ofYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + dayOf - 1;
                    const long long days = era * 146097 + ofEra * 365 + ofEra / 4 - ofEra / 100 + ofYear - 719468;
                    const std::time_t when = (std::time_t)(days * 86400 + seconds);
                    char text[32] = "";
                    const std::tm *local = month >= 1 && month <= 12 && when > 0 ? std::localtime(&when) : nullptr;
                    if (local && std::strftime(text, sizeof(text), "%Y-%m-%d_%H-%M-%S", local)) name = text;
                }
            }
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

        static std::string Now()
        {
            const std::time_t now = std::time(nullptr);
            char text[32] = "";
            if (const std::tm *utc = std::gmtime(&now)) std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", utc);
            return text;
        }

        // ---- The numbers a run is compared with: files of means in Rewind's folder "means"
        //
        // A file is CSV, to read and to change with a spreadsheet or a text editor. What is in one, the report's page
        // reads (the demo site's src/meansfile.ts: the same code reads them there); the game reads only what a file
        // says of itself, for REPORT's window, and writes two: the community's numbers, which come with the game
        // (ReportPage.cpp), as community.csv, and the player's own, made here of their demos, as own.csv. Any other
        // .csv put into the folder is offered too.
        //
        // A file the game wrote begins with a line that holds a hash of the rest. While that fits, nobody changed the
        // file, and the game may write it anew (a later version's community numbers). One that was changed is the
        // player's: the community's is left as it is, their own kept under another name before it is made again.

        static const uint64_t MAX_NUMBERS = 1u << 20;   // a file's most, in bytes
        static const size_t MAX_FILES = 40, MAX_SOURCES = 12, MAX_HEAD_LINES = 200;
        static const char *const WRITTEN = "# FTL: Rewind wrote this file. Check: ";
        static const size_t CHECK_DIGITS = 16;

        std::string NumbersFolder() { return Profiles::Root() + "means/"; }

        std::string Numbers::Title() const
        {
            if (!name.empty()) return name;
            return IsCsv(file) ? file.substr(0, file.size() - 4) : file;
        }

        // A file's text, if it is no bigger than a file of numbers may be.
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

        static std::string Check(const std::string &rest)
        {
            Demo::Sha256 sha;
            sha.Add(rest.data(), rest.size());
            return Hex(sha.Digest()).substr(0, CHECK_DIGITS);
        }

        static std::string Marked(const std::string &rest) { return WRITTEN + Check(rest) + "\n" + rest; }

        // The file is as the game wrote it.
        static bool Unchanged(const std::string &bytes)
        {
            const size_t mark = std::strlen(WRITTEN), end = bytes.find('\n');
            return end == mark + CHECK_DIGITS && bytes.compare(0, mark, WRITTEN) == 0 && bytes.compare(mark, CHECK_DIGITS, Check(bytes.substr(end + 1))) == 0;
        }

        // The community's numbers in the folder: written where the file isn't there, and anew where it is one the game
        // wrote and nobody changed, with other numbers than this version's.
        static void Keep(const char *file, const std::string &text, const char *what)
        {
            const std::string folder = NumbersFolder(), path = folder + file, ours = Marked(text);
            const bool there = Files::Exists(path);
            std::string bytes;
            if (there && (!ReadNumbers(path, bytes) || bytes == ours || !Unchanged(bytes))) return;
            if (Files::MakeFolder(folder) && Files::Write(path, ours))
                Log("Report: %s written: %s%s", path.c_str(), what, there ? " of this version (the file was an older one's, unchanged)" : "");
            else Log("Report: %s NOT written (error %lu)", path.c_str(), Files::LastError());
        }

        static void KeepCommunity()
        {
            Keep(COMMUNITY_NUMBERS, Page::Community(), "the community's numbers");
            // (A file of rewards an earlier build wrote there, which none reads now: to the bin, unless it was changed.)
            const std::string old = NumbersFolder() + "mikehopley.csv";
            std::string bytes;
            if (Files::Exists(old) && ReadNumbers(old, bytes) && Unchanged(bytes) && Files::Trash(old)) Log("Report: %s removed: no longer used", old.c_str());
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

        // A text of a file as the window shows it: one line, no longer than `most` bytes (cut between characters).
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

        // What a file says of itself, in the lines before its table: its numbers' name, whose runs they are, and where
        // they come from.
        static void Describe(const std::string &bytes, Numbers &numbers)
        {
            std::vector<std::string> lines;
            char by = ',';
            for (size_t at = bytes.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; at < bytes.size() && lines.size() < MAX_HEAD_LINES;)
            {
                size_t end = bytes.find('\n', at);
                if (end == std::string::npos) end = bytes.size();
                const std::string line = Trimmed(bytes.substr(at, end - at));
                at = end + 1;
                if (HeadLine(line, by)) break;
                if (!line.empty() && line[0] != '#') lines.push_back(line);
            }
            for (const std::string &line : lines)
            {
                const std::vector<std::string> cells = Cells(line, by);
                const std::string what = Lower(cells[0]), first = cells.size() > 1 ? cells[1] : std::string();
                if (what == "name") numbers.name = Said(first, 60);
                else if (what == "about") numbers.about = Said(first, 400);
                else if (what == "source" && cells.size() > 2 && Files::WebLink(cells[2]) && numbers.sources.size() < MAX_SOURCES)
                    numbers.sources.push_back({Said(first, 160).empty() ? cells[2] : Said(first, 160), cells[2]});
            }
        }

        std::vector<Sheet> NumbersTables(const std::string &file)
        {
            std::vector<Sheet> sheets;
            std::string bytes;
            if (!IsCsv(file) || file.find_first_of("/\\") != std::string::npos || !ReadNumbers(NumbersFolder() + file, bytes)) return sheets;
            char by = ',';
            for (size_t at = bytes.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; at < bytes.size();)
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

        std::vector<Numbers> NumbersFiles()
        {
            KeepCommunity();
            const std::string folder = NumbersFolder();
            std::vector<Numbers> files;
            for (const Files::Entry &e : Files::List(folder, "*.csv"))
            {
                // (Windows matches a file's short name too: the name must end so itself.)
                if (e.folder || e.size > MAX_NUMBERS || !IsCsv(e.name)) continue;
                Numbers numbers;
                std::string bytes;
                numbers.file = e.name;
                if (!ReadNumbers(folder + e.name, bytes)) continue;
                Describe(bytes, numbers);
                files.push_back(numbers);
            }
            auto rank = [](const Numbers &n) {
                const std::string name = Lower(n.file);
                return name == COMMUNITY_NUMBERS ? 0 : name == OWN_NUMBERS ? 1 : 2;
            };
            std::sort(files.begin(), files.end(), [&](const Numbers &a, const Numbers &b) {
                return rank(a) != rank(b) ? rank(a) < rank(b) : Lower(a.file) < Lower(b.file);
            });
            if (files.size() > MAX_FILES) files.resize(MAX_FILES);
            return files;
        }

        // ---- The player's own numbers: the means of their demos' runs
        //
        // Every profile's demos count that hold a whole run which was won or lost, played by FTL's own rules (a mod's
        // runs are another game's). A number a demo doesn't have (an older version's) is left out of that number's
        // mean. Sector by sector, a run counts where it got past the sector, or won: the sector a run was lost in
        // isn't a whole one.

        // A run's numbers, by their column in a file.
        enum Column { SCORE, SHIPS_DEFEATED, BEACONS_EXPLORED, SCRAP_COLLECTED, JUMPS, FIGHTS, STORES, EVENTS, DIVES, SPENT_IN_STORES, SCRAP_SPENT,
                      SCRAP_FROM_SALES, CREW_GAINED, CREW_LOST, HULL_LOST, HULL_REPAIRED, LOWEST_HULL, HULL_LEFT, PAUSED_IN_FIGHTS, PAUSED_OUTSIDE, TIME,
                      NUMBER_COLUMNS };
        static const char *const COLUMN_NAMES[NUMBER_COLUMNS] = {
            "score", "ships defeated", "beacons explored", "scrap collected", "jumps", "fights", "stores", "events", "dives", "spent in stores", "scrap spent",
            "scrap from sales", "crew gained", "crew lost", "hull lost", "hull repaired", "lowest hull", "hull left", "paused in fights", "paused outside", "time"};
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
        // A ship's runs of a difficulty, or every ship's: those won, those lost, and each sector's.
        struct Set
        {
            Sums won, lost, sectors[LAST_SECTOR + 1];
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
            set(JUMPS, (double)orZero("jumps"));
            set(FIGHTS, (double)orZero("fights"));
            set(STORES, (double)orZero("stores"));
            set(EVENTS, (double)orZero("events"));
            if (number("dives", v)) set(DIVES, (double)v);
            set(SPENT_IN_STORES, (double)orZero("scrap_spent"));
            set(SCRAP_FROM_SALES, (double)orZero("scrap_sold"));
            // (Before 0.72 a renamed crew member was written as one dismissed and one gained: counted as the demo says.)
            set(CREW_GAINED, (double)orZero("crew_gained"));
            set(CREW_LOST, (double)orZero("crew_lost"));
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
                    Sums &here = into.sectors[sector.n];
                    ++here.runs;
                    if (sector.scrap >= 0) here.Add(SCRAP_COLLECTED, (double)sector.scrap);
                    if (sector.hull >= 0) here.Add(HULL_LEFT, (double)sector.hull);
                    if (sector.damage >= 0) here.Add(HULL_LOST, (double)sector.damage);
                    here.Add(TIME, (double)sector.time);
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

        bool MakeOwnNumbers(int &runs, std::string &said)
        {
            const double started = RealMs();
            Sets sets;
            Kinds kinds;
            int demos = 0, modded = 0, wins = 0;
            runs = 0;
            for (const auto &profile : Profiles::All())
            {
                for (const Library::Summary &s : Library::List(Profiles::DemosFolderOf(profile.first)))
                {
                    if (!s.error.empty() || s.waiting || s.head.empty()) continue;
                    ++demos;
                    const std::string data = s.Head("data");
                    if (!data.empty() && data != "vanilla")
                    {
                        ++modded;
                        continue;
                    }
                    if (!AddRun(s, sets, kinds)) continue;
                    ++runs;
                    wins += s.Meta("result") == "victory" ? 1 : 0;
                }
            }
            if (runs == 0)
            {
                said = demos == 0 ? "No demos yet: your own numbers are made of your demos' runs."
                                  : "None of your " + std::to_string(demos) + " demos holds a whole run that was won or lost.";
                Log("Report: no own numbers: %d demos, none with a whole run that was won or lost (%d of modded rules)", demos, modded);
                return false;
            }
            std::string text = "# Your own numbers: the means of the runs in your demos, made by FTL: Rewind. REPORT compares a run with them.\n"
                               "# Counted: every profile's demos that hold a whole run which was won or lost, by vanilla rules.\n"
                               "# what: wins or losses = the means of the runs that ended so; sector = of one sector, of the runs that got past it or won.\n"
                               "# ship: a ship's name, or all. runs: how many runs the row is the mean of (fewer than 3 aren't used).\n"
                               "# An empty cell: no number. A number an older demo doesn't have is left out of that mean. Times as h:mm:ss.\n"
                               "# kind = the sectors of one kind: how many, and in rewards: the median of their scrap in rewards (a sector's scrap divided\n"
                               "# by the mean reward for its sector: what a medium scrap reward pays on average in a sector of that number on that difficulty).\n"
                               "# Deeper sectors pay more: in rewards, sectors compare, and a run's sector is compared with the sectors of its own kind.\n"
                               "# A run is compared with the runs of its own difficulty alone.\n"
                               "# MAKE MY OWN in REPORT's window writes this file anew. One changed by hand is kept under another name first.\n";
            text += "name,My own numbers\n";
            text += "about," + Cell(std::to_string(runs) + (runs == 1 ? " run" : " runs") + " of my own demos (" + std::to_string(wins) + (wins == 1 ? " win, " : " wins, ") +
                                    std::to_string(runs - wins) + (runs - wins == 1 ? " loss" : " losses") + "), as of " + Today() + ".") + "\n";
            text += "what,ship,difficulty,sector,runs";
            for (const char *name : COLUMN_NAMES) text += std::string(",") + name;
            text += "\n";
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
                if (set.won.runs > 0) text += Row("wins", key.second, key.first, 0, set.won);
                if (set.lost.runs > 0) text += Row("losses", key.second, key.first, 0, set.lost);
                for (int n = 1; n <= LAST_SECTOR; ++n)
                {
                    if (set.sectors[n].runs > 0) text += Row("sector", key.second, key.first, n, set.sectors[n]);
                }
            }
            if (!kinds.empty())
            {
                static const char *const DIFFICULTIES[] = {"Easy", "Normal", "Hard"};
                text += "what,difficulty,kind,sectors,in rewards\n";
                for (auto &kind : kinds)
                {
                    std::vector<double> &pays = kind.second;
                    std::sort(pays.begin(), pays.end());
                    const size_t middle = pays.size() / 2;
                    const double median = pays.size() % 2 ? pays[middle] : (pays[middle - 1] + pays[middle]) / 2.0;
                    text += std::string("kind,") + DIFFICULTIES[kind.first.first] + "," + Cell(kind.first.second) + "," + std::to_string(pays.size()) + "," + Decimal(median) + "\n";
                }
            }
            // (One the player changed by hand stays theirs, beside the new one.)
            const std::string folder = NumbersFolder(), path = folder + OWN_NUMBERS;
            std::string there, kept;
            if (Files::Exists(path) && ReadNumbers(path, there) && !Unchanged(there))
            {
                const std::time_t now = std::time(nullptr);
                char when[32] = "";
                if (const std::tm *local = std::localtime(&now)) std::strftime(when, sizeof(when), "%Y-%m-%d_%H-%M-%S", local);
                kept = std::string("own-before-") + when + ".csv";
                if (!Files::Move(path, folder + kept)) kept.clear();
            }
            if (!Files::MakeFolder(folder) || !Files::Write(path, Marked(text)))
            {
                said = "Your own numbers can't be written (" + path + ").";
                Log("Report: %s NOT written (error %lu)", path.c_str(), Files::LastError());
                return false;
            }
            said = "Your own numbers: " + std::to_string(runs) + (runs == 1 ? " run (" : " runs (") + std::to_string(wins) + (wins == 1 ? " win" : " wins") + ") of " +
                   std::to_string(demos) + (demos == 1 ? " demo." : " demos.") + (kept.empty() ? "" : " The file changed by hand is kept as " + kept + ".");
            Log("Report: %s written: %d runs (%d won) of %d demos, %d of modded rules left out, %u sets%s%s, in %.0f ms", path.c_str(), runs, wins, demos, modded,
                (unsigned)sets.size(), kept.empty() ? "" : "; the one changed by hand kept as ", kept.c_str(), RealMs() - started);
            return true;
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
            // (A run is compared with the runs that ended as it did: one that isn't over with none.)
            if (options.compare && !legacy && (result == "victory" || result == "defeat"))
            {
                KeepCommunity();
                compared = IsCsv(options.numbers) ? options.numbers : std::string(COMMUNITY_NUMBERS);
                std::string csv;
                if (!ReadNumbers(NumbersFolder() + compared, csv))
                {
                    error = "The numbers to compare with can't be read (" + NumbersFolder() + compared + "): pick others, or none.";
                    return false;
                }
                numbers = "{\"file\":" + Page::Text(compared) + ",\"csv\":" + Page::Text(csv) + "}";
            }
            std::string run = "{\"file\":" + Page::Text(file) + ",\"size\":" + std::to_string(bytes.size()) + ",\"sha256\":" + Page::Text(sha) +
                              ",\"made\":" + Page::Text(Now()) + ",\"by\":" + Page::Text(VERSION) + ",\"head\":" + Object(head, true) +
                              ",\"meta\":" + Object(meta, named) + ",\"marks\":" + marks + ",\"log\":" + log +
                              ",\"fullLog\":" + (options.log && !legacy ? "true" : "false") + ",\"technical\":" + (options.technical && !legacy ? "true" : "false") +
                              ",\"numbers\":" + (numbers.empty() ? "null" : numbers) + ",\"legacy\":" + (legacy ? "true" : "false") + "}";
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
