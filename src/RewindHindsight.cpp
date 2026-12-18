#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <utility>
#include <vector>

// A demo's run into FTL Hindsight's database (codeberg.org/jicka/FTL-Hindsight, v4.0.5, database structure 6).
// Hindsight follows a run by reading FTL's continue.sav once a second and keeps
// what it sees in SQLite. A demo holds no saves of that kind, so the export makes them: the demo is played through as
// VERIFY plays it (RewindVerify.cpp), and once a second of the run (Hindsight's poll) the game saves the run between
// two ticks, then a keyframe takes it back to before the save (FTL's save changes the game a little: the upgrades
// confirmed, a new beacon arrived at). Each save goes through the ports of Hindsight's own parser and tracker
// (RewindHindsight.h) into a database of the export's own, made as Hindsight makes one; the verify's state hashes
// show that the polls changed nothing.
//
// A verified demo's run goes into Hindsight's database; one that isn't verified only at the player's word (the
// notice's FORCE EXPORT after its warning, the command line's -hindsight-force): as the replay played it, the stretches
// that didn't play as recorded with it (the polls go on through them), "not verified" in its comment. Either way
// safely while Hindsight runs (its tracker writes once
// a second, its window reads, a player may click about in it): one short transaction (BEGIN IMMEDIATE: no other
// writer until it ends), inside it a backup of the whole database (SQLite's backup, from a second connection: a
// consistent copy, made under a temporary name and renamed once complete and checked), the database's version and
// tables checked, the run's rows copied in with new rowids after every row already there (each table's own, and
// every link between them moved along), then COMMIT. Anything wrong before COMMIT: ROLLBACK, the database as it was.
// The run's beacon saves go into Hindsight's backup folder after (as Hindsight copies them), never over a file there.
//
// Where SQLite's memory and the game's are: SQLite is a library (CMakeLists.txt), so what it allocates is outside the
// arena; the ports and this file are Rewind's code, in the arena with the game. A keyframe's restore brings back
// Rewind's variables and the arena together, and the export only ever goes back to the keyframe it took just before
// the save: what it did since the one before (the tracker's state, the database's handle) is in that keyframe.
namespace Rewind
{
    namespace Export
    {
        namespace HS = ::Rewind::Hindsight;

        // ---- Text and time

#ifdef _WIN32
        // Rewind's paths are in Windows' ANSI code page (its file functions are the -A ones), SQLite's in UTF-8, as is
        // what the player types.
        static std::string Convert(const std::string &text, UINT from, UINT to)
        {
            if (text.empty()) return text;
            int n = MultiByteToWideChar(from, 0, text.data(), (int)text.size(), nullptr, 0);
            if (n <= 0) return text;
            std::wstring wide((size_t)n, L'\0');
            MultiByteToWideChar(from, 0, text.data(), (int)text.size(), &wide[0], n);
            int m = WideCharToMultiByte(to, 0, wide.data(), n, nullptr, 0, nullptr, nullptr);
            if (m <= 0) return text;
            std::string out((size_t)m, '\0');
            WideCharToMultiByte(to, 0, wide.data(), n, &out[0], m, nullptr, nullptr);
            return out;
        }
        static std::string Utf8(const std::string &ansi) { return Convert(ansi, CP_ACP, CP_UTF8); }
        // (Text that isn't UTF-8 is ANSI already: a path from the command line, GetCommandLineA's.)
        static std::string Ansi(const std::string &utf8)
        {
            if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), (int)utf8.size(), nullptr, 0) <= 0) return utf8;
            return Convert(utf8, CP_UTF8, CP_ACP);
        }
#else
        static std::string Utf8(const std::string &path) { return path; }
        static std::string Ansi(const std::string &utf8) { return utf8; }
#endif

        static std::string Trim(const std::string &text)
        {
            size_t a = 0, b = text.size();
            while (a < b && (text[a] == ' ' || text[a] == '\t' || text[a] == '\r' || text[a] == '\n')) ++a;
            while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '\r' || text[b - 1] == '\n')) --b;
            return text.substr(a, b - a);
        }

        static std::string Lower(std::string text)
        {
            for (char &c : text) c = (char)std::tolower((unsigned char)c);
            return text;
        }

        // META's start ("YYYY-MM-DDTHH:MM:SSZ", Input's UtcNow) as a time; 0 if it isn't one.
        static std::time_t FromUtc(const std::string &text)
        {
            int y, mo, d, h, mi, s;
            if (std::sscanf(text.c_str(), "%d-%d-%dT%d:%d:%dZ", &y, &mo, &d, &h, &mi, &s) != 6 || mo < 1 || mo > 12) return 0;
            y -= mo <= 2;
            long long era = (y >= 0 ? y : y - 399) / 400;
            long long yoe = y - era * 400;
            long long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
            long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
            long long days = era * 146097 + doe - 719468;
            return (std::time_t)(days * 86400 + h * 3600 + mi * 60 + s);
        }

        // A time as Hindsight stores one: local, whole seconds, "YYYY-MM-DD HH:MM:SS" (Python's str of a datetime).
        static std::string LocalText(std::time_t t)
        {
            char text[32] = "1970-01-01 00:00:00";
            const std::tm *local = std::localtime(&t);
            if (local) std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", local);
            return text;
        }

        // ... and back (0 if it isn't one).
        static std::time_t FromLocal(const std::string &text)
        {
            std::tm t = {};
            if (std::sscanf(text.c_str(), "%d-%d-%d %d:%d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec) != 6) return 0;
            t.tm_year -= 1900;
            t.tm_mon -= 1;
            t.tm_isdst = -1;
            std::time_t r = std::mktime(&t);
            return r == (std::time_t)-1 ? 0 : r;
        }

        static std::string JsonText(const std::string &text)
        {
            std::string out = "\"";
            for (unsigned char c : text)
            {
                if (c == '"' || c == '\\')
                {
                    out += '\\';
                    out += (char)c;
                }
                else if (c < 0x20)
                {
                    char hex[8];
                    std::snprintf(hex, sizeof(hex), "\\u%04x", c);
                    out += hex;
                }
                else out += (char)c;
            }
            return out + "\"";
        }

        static std::string Quoted(const std::string &name)
        {
            std::string out = "\"";
            for (char c : name) out += c == '"' ? std::string("\"\"") : std::string(1, c);
            return out + "\"";
        }

        // ---- SQLite, as Hindsight's ports use a database (RewindHindsight.h's Db)

        struct SqliteDb : HS::Db
        {
            sqlite3 *db = nullptr;
            std::string error;
            bool outer = false;   // the export holds a transaction: the tracker's BEGIN and COMMIT are its
            std::map<std::string, sqlite3_stmt *> cache;

            ~SqliteDb() { Close(); }

            bool Open(const std::string &pathUtf8, int flags, std::string &problem)
            {
                Close();
                int rc = sqlite3_open_v2(pathUtf8.c_str(), &db, flags, nullptr);
                if (rc != SQLITE_OK)
                {
                    problem = db ? sqlite3_errmsg(db) : sqlite3_errstr(rc);
                    Close();
                    return false;
                }
                sqlite3_extended_result_codes(db, 1);
                return true;
            }

            void Close()
            {
                for (auto &e : cache) sqlite3_finalize(e.second);
                cache.clear();
                if (db) sqlite3_close_v2(db);
                db = nullptr;
            }

            bool Fail(const char *what)
            {
                error = std::string(what) + ": " + (db ? sqlite3_errmsg(db) : "no database");
                return false;
            }

            bool Bind(sqlite3_stmt *s, const std::vector<HS::Value> &params)
            {
                if ((int)params.size() != sqlite3_bind_parameter_count(s))
                {
                    // (Python's sqlite3: "Incorrect number of bindings supplied".)
                    error = std::to_string(params.size()) + " values for a statement with " + std::to_string(sqlite3_bind_parameter_count(s)) + " places";
                    return false;
                }
                for (size_t i = 0; i < params.size(); ++i)
                {
                    const HS::Value &v = params[i];
                    const int at = (int)i + 1;
                    int rc = SQLITE_OK;
                    switch (v.kind)
                    {
                    case HS::Value::Kind::None: rc = sqlite3_bind_null(s, at); break;
                    case HS::Value::Kind::Bool: rc = sqlite3_bind_int(s, at, v.b ? 1 : 0); break;
                    case HS::Value::Kind::Int: rc = sqlite3_bind_int64(s, at, (sqlite3_int64)v.i); break;
                    case HS::Value::Kind::Real: rc = sqlite3_bind_double(s, at, v.r); break;
                    case HS::Value::Kind::Text: rc = sqlite3_bind_text(s, at, v.s.data(), (int)v.s.size(), SQLITE_TRANSIENT); break;
                    default:
                        // (Python's sqlite3 refuses a list or a dict as well.)
                        error = "a list or a dict as a statement's value";
                        return false;
                    }
                    if (rc != SQLITE_OK) return Fail("a value bound");
                }
                return true;
            }

            static bool IsTransaction(const std::string &sql)
            {
                size_t a = 0;
                while (a < sql.size() && std::isspace((unsigned char)sql[a])) ++a;
                std::string word;
                while (a < sql.size() && std::isalpha((unsigned char)sql[a])) word += (char)std::toupper((unsigned char)sql[a++]);
                return word == "BEGIN" || word == "COMMIT" || word == "END" || word == "ROLLBACK";
            }

            // A statement made once and kept (the tracker runs the same few hundred again and again).
            sqlite3_stmt *Prepared(const std::string &sql, bool &script)
            {
                script = false;
                auto found = cache.find(sql);
                if (found != cache.end())
                {
                    sqlite3_reset(found->second);
                    sqlite3_clear_bindings(found->second);
                    return found->second;
                }
                sqlite3_stmt *s = nullptr;
                const char *tail = nullptr;
                if (sqlite3_prepare_v2(db, sql.c_str(), (int)sql.size() + 1, &s, &tail) != SQLITE_OK)
                {
                    Fail("a statement prepared");
                    error += " (" + sql.substr(0, 160) + ")";
                    return nullptr;
                }
                while (tail && *tail && (std::isspace((unsigned char)*tail) || *tail == ';')) ++tail;
                if (tail && *tail)
                {
                    script = true;   // (several statements, the first perhaps empty: run one by one, not kept)
                    return s;
                }
                if (cache.size() >= 1024)
                {
                    for (auto &e : cache) sqlite3_finalize(e.second);
                    cache.clear();
                }
                if (s) cache[sql] = s;
                return s;
            }

            bool Run(sqlite3_stmt *s, std::vector<std::vector<HS::Value>> *rows)
            {
                for (;;)
                {
                    int rc = sqlite3_step(s);
                    if (rc == SQLITE_DONE) return true;
                    if (rc != SQLITE_ROW) return Fail("a statement run");
                    if (!rows) continue;
                    std::vector<HS::Value> row;
                    const int n = sqlite3_column_count(s);
                    for (int c = 0; c < n; ++c)
                    {
                        switch (sqlite3_column_type(s, c))
                        {
                        case SQLITE_INTEGER: row.push_back(HS::Value::Int((int64_t)sqlite3_column_int64(s, c))); break;
                        case SQLITE_FLOAT: row.push_back(HS::Value::Real(sqlite3_column_double(s, c))); break;
                        case SQLITE_NULL: row.push_back(HS::Value()); break;
                        default:
                        {
                            const char *text = (const char *)sqlite3_column_text(s, c);
                            row.push_back(HS::Value::Text(text ? std::string(text, (size_t)sqlite3_column_bytes(s, c)) : std::string()));
                        }
                        }
                    }
                    rows->push_back(row);
                }
            }

            bool Statement(const std::string &sql, const std::vector<HS::Value> &params, std::vector<std::vector<HS::Value>> *rows)
            {
                error.clear();
                if (!db) return Fail("a statement");
                if (outer && IsTransaction(sql)) return true;
                bool script = false;
                sqlite3_stmt *s = Prepared(sql, script);
                if (!s && !script) return error.empty();   // (nothing but spaces or a comment: nothing to do)
                if (!script)
                {
                    bool ok = Bind(s, params) && Run(s, rows);
                    sqlite3_reset(s);
                    if (!ok && error.find(sql.substr(0, 40)) == std::string::npos) error += " (" + sql.substr(0, 160) + ")";
                    return ok;
                }
                // A script: each statement in turn (none takes values).
                if (s) sqlite3_finalize(s);
                if (!params.empty())
                {
                    error = "values for several statements";
                    return false;
                }
                char *message = nullptr;
                if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &message) != SQLITE_OK)
                {
                    error = std::string("a script run: ") + (message ? message : "?");
                    sqlite3_free(message);
                    return false;
                }
                return true;
            }

            bool Exec(const std::string &sql, const std::vector<HS::Value> &params) override { return Statement(sql, params, nullptr); }
            bool Query(const std::string &sql, const std::vector<HS::Value> &params, std::vector<std::vector<HS::Value>> &rows) override
            {
                rows.clear();
                return Statement(sql, params, &rows);
            }
            int64_t LastRowid() override { return db ? (int64_t)sqlite3_last_insert_rowid(db) : 0; }
            std::string Error() override { return error; }

            // (The export's own: a statement with no values, or a number from a query's first row.)
            bool Do(const std::string &sql) { return Statement(sql, std::vector<HS::Value>(), nullptr); }
            bool Number(const std::string &sql, const std::vector<HS::Value> &params, int64_t &value)
            {
                std::vector<std::vector<HS::Value>> rows;
                if (!Query(sql, params, rows)) return false;
                value = !rows.empty() && !rows[0].empty() ? rows[0][0].AsInt() : 0;
                return true;
            }
        };

        // ---- Ship layouts, from the game's data (parser.py needs each room's size and the doors to read a ship)

        static bool LayoutOf(const std::string &blueprintName, const std::string &gfx, HS::LayoutInfo &layout)
        {
            static std::map<std::string, std::pair<bool, HS::LayoutInfo>> known;
            const std::string key = blueprintName + "\n" + gfx;
            auto found = known.find(key);
            if (found != known.end())
            {
                layout = found->second.second;
                return found->second.first;
            }
            std::pair<bool, HS::LayoutInfo> &entry = known[key];
            entry.first = false;
            BlueprintManager *blueprints = G_->GetBlueprints();
            std::string file = gfx;
            int artillery = 1;
            auto blueprint = blueprints->shipBlueprints.find(blueprintName);
            if (blueprint != blueprints->shipBlueprints.end())
            {
                if (!blueprint->second.layoutFile.empty()) file = blueprint->second.layoutFile;
                auto info = blueprint->second.systemInfo.find(11);
                if (info != blueprint->second.systemInfo.end())
                    artillery = (int)std::max<size_t>(1, std::max(info->second.location.size(), info->second.weapon.size()));
            }
            bool plain = !file.empty() && file.size() <= 64;
            for (char c : file) plain = plain && (std::isalnum((unsigned char)c) || c == '_');
            if (!plain) return false;
            size_t size = 0;
            char *text = G_->GetResources()->LoadFromResourceFile("data/" + file + ".txt", size, nullptr);
            if (!text || size == 0 || size > (1u << 20)) return false;
            std::vector<std::string> lines;
            std::string line;
            for (size_t i = 0; i <= size; ++i)
            {
                char c = i < size ? text[i] : '\n';
                if (c == '\r') continue;
                if (c != '\n')
                {
                    line += c;
                    continue;
                }
                lines.push_back(Trim(line));
                line.clear();
            }
            HS::LayoutInfo made;
            made.artillery = artillery;
            for (size_t i = 0; i < lines.size(); ++i)
            {
                if (lines[i] == "ROOM" && i + 5 < lines.size())
                {
                    made.rooms.emplace_back(std::atoi(lines[i + 4].c_str()), std::atoi(lines[i + 5].c_str()));
                    i += 5;
                }
                else if (lines[i] == "DOOR" && i + 5 < lines.size())
                {
                    ++made.doors;
                    i += 5;
                }
            }
            if (made.rooms.empty()) return false;
            entry.first = true;
            entry.second = made;
            layout = made;
            return true;
        }

        static const HS::LayoutSource &Layouts()
        {
            static const HS::LayoutSource source = [](const std::string &blueprint, const std::string &gfx, HS::LayoutInfo &layout) {
                return LayoutOf(blueprint, gfx, layout);
            };
            return source;
        }

        // ---- Where Hindsight is: its database, and what its config.ini says (read_config.py)

        struct Place
        {
            std::string db;              // the database file (Rewind's paths: '/', the ANSI code page)
            std::string config;          // config.ini ("": none found)
            std::string backups;         // save_files_backup_path
            bool backupSaves = true;     // backup_savefiles
            std::string target;          // target_path: the continue.sav Hindsight follows
            int every = 1;               // update_frequency: seconds between its polls
        };

        static std::string Slashed(std::string path)
        {
            for (char &c : path)
            {
                if (c == '\\') c = '/';
            }
            while (path.size() > 1 && path.back() == '/' && !(path.size() == 3 && path[1] == ':')) path.pop_back();
            return path;
        }

        static std::string Folder(const std::string &path)
        {
            size_t at = path.find_last_of('/');
            return at == std::string::npos ? std::string(".") : path.substr(0, at);
        }

        static std::string NameOf(const std::string &path)
        {
            size_t at = path.find_last_of('/');
            return at == std::string::npos ? path : path.substr(at + 1);
        }

        static std::string Join(const std::string &folder, const std::string &name)
        {
            return folder.empty() || folder.back() == '/' ? folder + name : folder + "/" + name;
        }

        static bool SamePath(const std::string &a, const std::string &b)
        {
#ifdef _WIN32
            return Lower(Slashed(a)) == Lower(Slashed(b));
#else
            return Slashed(a) == Slashed(b);
#endif
        }

        // Python's os.path.expanduser, and a path relative to Hindsight's folder (its working folder) made whole.
        static std::string PathFrom(std::string value, const std::string &base)
        {
            value = Trim(value);
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
            if (!value.empty() && value[0] == '~' && (value.size() == 1 || value[1] == '/' || value[1] == '\\'))
            {
#ifdef _WIN32
                const char *home = std::getenv("USERPROFILE");
#else
                const char *home = std::getenv("HOME");
#endif
                if (home) value = std::string(home) + value.substr(1);
            }
            value = Slashed(value);
            if (!value.empty() && !Files::IsAbsolute(value)) value = Join(base, value);
            return value;
        }

        // configparser's way: [sections], "key = value" or "key: value" (the first of the two), keys in any case,
        // whole-line comments (# ;). Keys as "section/key", the key in lower case.
        static std::map<std::string, std::string> ReadIni(const std::string &path)
        {
            std::map<std::string, std::string> values;
            std::string bytes;
            if (!Demo::ReadFile(path, bytes) || bytes.size() > (1u << 20)) return values;
            if (bytes.compare(0, 3, "\xEF\xBB\xBF") == 0) bytes.erase(0, 3);
            std::string section;
            size_t at = 0;
            while (at < bytes.size())
            {
                size_t end = bytes.find('\n', at);
                if (end == std::string::npos) end = bytes.size();
                std::string line = Trim(bytes.substr(at, end - at));
                at = end + 1;
                if (line.empty() || line[0] == '#' || line[0] == ';') continue;
                if (line[0] == '[')
                {
                    size_t close = line.find(']');
                    section = close == std::string::npos ? line.substr(1) : line.substr(1, close - 1);
                    continue;
                }
                size_t split = line.find_first_of("=:");
                if (split == std::string::npos) continue;
                values[section + "/" + Lower(Trim(line.substr(0, split)))] = Trim(line.substr(split + 1));
            }
            return values;
        }

        static bool IniBool(const std::string &value, bool otherwise)
        {
            const std::string v = Lower(Trim(value));
            if (v == "1" || v == "yes" || v == "true" || v == "on") return true;
            if (v == "0" || v == "no" || v == "false" || v == "off") return false;
            return otherwise;
        }

        // A config.ini's database (db_path + db_filename) and the rest of what the export uses.
        static void FromConfig(const std::string &config, Place &place)
        {
            const std::map<std::string, std::string> ini = ReadIni(config);
            auto get = [&](const char *key) {
                auto found = ini.find(key);
                return found == ini.end() ? std::string() : found->second;
            };
            const std::string base = Folder(config);
            std::string folder = get("PATHS/db_path"), name = get("ADVANCED/db_filename");
            folder = folder.empty() ? Join(base, "data") : PathFrom(folder, base);
            name = Trim(name).empty() ? std::string("FTL_Hindsight_data.db") : Trim(name);
            place.config = config;
            place.db = Slashed(Join(folder, name));
            std::string backups = get("PATHS/save_files_backup_path");
            place.backups = backups.empty() ? Join(Join(base, "data"), "saves") : PathFrom(backups, base);
            place.backupSaves = IniBool(get("SETTINGS/backup_savefiles"), true);
            std::string target = get("PATHS/target_path");
            if (!target.empty()) place.target = PathFrom(target, base);
            int every = std::atoi(get("SETTINGS/update_frequency").c_str());
            place.every = every >= 1 && every <= 3600 ? every : 1;
        }

        // What the player gave (Hindsight's folder, its data folder, its config.ini or its database file): the database
        // Hindsight uses, and its settings where its config.ini is found beside it.
        static bool Find(const std::string &typed, Place &place, std::string &problem)
        {
            place = Place();
            std::string given = Trim(typed);
            if (given.size() >= 2 && given.front() == '"' && given.back() == '"') given = given.substr(1, given.size() - 2);
            given = Slashed(Ansi(given));
            if (given.empty())
            {
                problem = "No folder was given.";
                return false;
            }
            if (!Files::IsAbsolute(given)) given = Join(Files::CurrentFolder(), given);
            const bool folder = Files::IsFolder(given);
            if (!folder && !Files::Exists(given))
            {
                problem = "There is no such folder or file: " + typed + ".";
                return false;
            }
            std::vector<std::string> configs;
            std::string direct;
            if (folder)
            {
                configs = {Join(given, "config.ini"), Join(Folder(given), "config.ini")};
                for (const std::string &db : {Join(given, "FTL_Hindsight_data.db"), Join(Join(given, "data"), "FTL_Hindsight_data.db")})
                {
                    if (direct.empty() && Files::Exists(db) && !Files::IsFolder(db)) direct = db;
                }
            }
            else if (Lower(NameOf(given)) == "config.ini") configs = {given};
            else
            {
                direct = given;
                configs = {Join(Folder(given), "config.ini"), Join(Folder(Folder(given)), "config.ini")};
            }
            for (const std::string &config : configs)
            {
                if (!Files::Exists(config) || Files::IsFolder(config)) continue;
                Place from;
                FromConfig(config, from);
                if (!Files::Exists(from.db) || Files::IsFolder(from.db)) continue;
                // (A database named by the player is the one: a config.ini beside it counts if it names that one.)
                if (!direct.empty() && !folder && !SamePath(from.db, direct)) continue;
                place = from;
                return true;
            }
            if (direct.empty())
            {
                problem = "There is no FTL Hindsight database there: neither a config.ini of Hindsight's that names one nor "
                          "FTL_Hindsight_data.db was found in " + typed + ".";
                return false;
            }
            // (Without its config.ini: Hindsight's defaults, its folder being the database's folder's parent.)
            place.db = direct;
            place.backups = Join(Folder(direct), "saves");
            const std::string games = Files::GamesFolder();
            if (!games.empty()) place.target = Slashed(Join(Join(games, "FasterThanLight"), "continue.sav"));
            return true;
        }

        // ---- The export's state (Rewind's variables: in the keyframes, as the game is)

        enum class State
        {
            Off,      // no export
            Running,  // set up, the check under way
            Held,     // the check over, the demo not verified: its run kept for the player's FORCE EXPORT
            Done      // the check over: written or not, its notice still to come
        };
        static State g_state = State::Off;
        static std::string g_demo, g_demoFile;      // the demo, its file's name
        static std::vector<std::pair<std::string, std::string>> g_meta;
        static Place g_place;
        static std::string g_backupFolder;          // where the database's backups go
        static std::string g_work;                  // the export's own folder (temporary): its database, its saves
        static SqliteDb *g_staging = nullptr;
        static HS::Tracker *g_tracker = nullptr;
        static std::time_t g_start = 0;             // the run's start (META's)
        static uint32_t g_every = 60, g_nextPoll = 0;
        static bool g_capturing = false;            // FTL's save now is the export's (FileHelper::getSaveFile)
        static uint32_t g_polls = 0;
        static double g_pollMs = 0.0, g_maxPollMs = 0.0;
        static std::string g_failure;               // why the export stopped ("" while it goes on)
        static bool g_written = false;
        static bool g_forced = false;               // written though the demo isn't verified (the player's FORCE EXPORT)
        static std::string g_problem;               // why nothing was written (the check's result aside)
        static int64_t g_runId = -1;                // the run in Hindsight's database
        static std::string g_backupFile;
        static int g_savesCopied = 0;
        static std::string g_shipName;
        static int64_t g_beacons = 0, g_sectors = 0;
        static std::string g_note;                  // a remark for the notice ("" none)

        struct BeaconSave
        {
            std::string folder, file;   // Hindsight's names for it (UTF-8)
            std::string path;           // the save, in the export's folder
        };
        static std::vector<BeaconSave> g_beaconSaves;

        static std::string Meta(const char *key)
        {
            for (const auto &p : g_meta)
            {
                if (p.first == key) return p.second;
            }
            return std::string();
        }

        static void CloseStaging()
        {
            delete g_tracker;
            g_tracker = nullptr;
            if (g_staging && g_staging->db && !sqlite3_get_autocommit(g_staging->db)) g_staging->Do("COMMIT");
            delete g_staging;
            g_staging = nullptr;
        }

        static std::string StagingPath() { return g_work + "staging.db"; }

        // The export's own database, new: made as Hindsight's init_db makes one.
        static bool OpenStaging(std::string &problem)
        {
            CloseStaging();
            std::remove(StagingPath().c_str());
            for (const BeaconSave &b : g_beaconSaves) std::remove(b.path.c_str());
            g_beaconSaves.clear();
            g_polls = 0;
            g_nextPoll = 0;
            g_pollMs = g_maxPollMs = 0.0;
            g_staging = new SqliteDb();
            if (!g_staging->Open(Utf8(StagingPath()), SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, problem))
            {
                problem = "the export's database can't be made in " + g_work + ": " + problem;
                return false;
            }
            // (Its own, thrown away after: no journal, nothing waited for on the disk.)
            if (!g_staging->Do("PRAGMA journal_mode=OFF") || !g_staging->Do("PRAGMA synchronous=OFF") || !g_staging->Do("PRAGMA temp_store=MEMORY"))
            {
                problem = g_staging->error;
                return false;
            }
            std::string error;
            if (!HS::Tracker::CreateSchema(*g_staging, LocalText(g_start), error))
            {
                problem = "the export's database can't be made as Hindsight makes one: " + error;
                return false;
            }
            g_tracker = new HS::Tracker(*g_staging);
            return true;
        }

        static void RemoveWork()
        {
            CloseStaging();
            g_beaconSaves.clear();
            if (!g_work.empty()) Files::RemoveTree(g_work);
            g_work.clear();
        }

        static void Fail(const std::string &why)
        {
            if (!g_failure.empty()) return;
            g_failure = why;
            Log("Export: stopped at tick %u: %s (the check goes on; nothing will be written)", Input::RunTick(), why.c_str());
        }

        bool Active() { return g_state != State::Off; }
        bool Written() { return g_written; }

        bool Prepare(const std::string &demo, const std::string &hindsight, std::string &problem)
        {
            if (g_state == State::Running)
            {
                problem = "an export is under way.";
                return false;
            }
            RemoveWork();
            g_state = State::Off;
            g_failure.clear();
            g_problem.clear();
            g_note.clear();
            g_written = false;
            g_forced = false;
            g_runId = -1;
            g_backupFile.clear();
            g_savesCopied = 0;
            g_beacons = g_sectors = 0;
            g_shipName.clear();
            g_demo = demo;
            g_demoFile = NameOf(Slashed(demo));
            if (!Find(hindsight, g_place, problem)) return false;
            if (!Memory::Active())
            {
                problem = "the export needs the game's keyframes, and its memory arena is off (rewind.cfg).";
                return false;
            }
            std::vector<Demo::Chunk> chunks;
            std::string error;
            g_meta.clear();
            if (!Demo::ReadStart(demo, chunks, error))
            {
                problem = "the demo can't be read (" + error + ").";
                return false;
            }
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "META") Demo::ParsePairs(chunk.data, g_meta);
            }
            if (Meta("result") == "fragment")
            {
                problem = "only a demo's whole run goes into FTL Hindsight: this is a fragment (a REWIND play or a clip).";
                return false;
            }
            g_start = FromUtc(Meta("start"));
            if (!g_start) g_start = std::time(nullptr);
            g_work = Files::NewTempFolder("FTL-Rewind-hindsight");
            if (g_work.empty())
            {
                problem = "no folder for the export's files can be made in the system's temporary folder.";
                return false;
            }
            // (The database's backups beside it, in Hindsight's own folder: where its player looks for its data.)
            g_backupFolder = Slashed(Folder(g_place.db)) + "/";
            g_every = (uint32_t)g_place.every * Tick::RATE;
            g_state = State::Running;
            if (!OpenStaging(problem))
            {
                RemoveWork();
                g_state = State::Off;
                return false;
            }
            Log("Export: %s into FTL Hindsight's database %s (config %s; a poll every %d s; backups to %s)", demo.c_str(),
                g_place.db.c_str(), g_place.config.empty() ? "none" : g_place.config.c_str(), g_place.every, g_backupFolder.c_str());
            return true;
        }

        bool SaveFile(std::string &path)
        {
            if (!g_capturing) return false;
            path = g_work + "continue.sav";
            return true;
        }

        // A poll: the run as Hindsight would have read it at this second of the demo.
        void BeforeTick()
        {
            if (g_state != State::Running || !g_failure.empty()) return;
            if (Input::GetMode() != Input::Mode::Play || Input::PlaybackEnded()) return;
            const uint32_t tick = Input::RunTick();
            if (tick < g_nextPoll) return;
            CApp *app = G_->GetCApp();
            WorldManager *world = app ? app->world : nullptr;
            CommandGui *gui = app ? app->gui : nullptr;
            // (A run in play, as Index sees one; not its game over: FTL saves none then, and removes the one there.)
            if (!app || !app->Running || app->menu.bOpen || !world || !world->bStartedGame || !gui || !world->playerShip ||
                !world->playerShip->shipManager || !gui->starMap || !gui->starMap->currentSector || gui->gameOverScreen.bOpen)
                return;
            g_nextPoll = tick + g_every;
            const double started = RealMs();
            const std::string capture = g_work + "continue.sav";
            std::remove(capture.c_str());
            // FTL's save, between two ticks, and the game back to before it.
            Memory::TakeKeyframe(tick, true);
            if (Memory::Position() != tick)
            {
                Fail("the game's memory couldn't take a keyframe to save the run from (" + Memory::Report() + ")");
                return;
            }
            Tick::Keep keepTick = Tick::Kept();
            Sound::Keep keepSound = Sound::Kept();
            g_capturing = true;
            world->SaveGame();
            g_capturing = false;
            const bool back = Memory::GoTo(tick);
            g_capturing = false;
            Sound::PutBack(keepSound);
            Tick::PutBack(keepTick);
            if (!back)
            {
                Fail("the game couldn't go back to before the save");
                return;
            }
            Memory::KeepOnlyPosition();
            std::string bytes;
            if (!Demo::ReadFile(capture, bytes) || bytes.empty()) return;   // (FTL saved nothing: nothing to see)
            Sector *sector = gui->starMap->currentSector;
            HS::SectorInfo info;
            info.type = sector->type == 0 ? "CIVILIAN" : sector->type == 1 ? "HOSTILE" : "NEBULA";
            info.id = sector->description.type;
            HS::Value save;
            std::string problem;
            if (!HS::ParseSave(bytes, Layouts(), save, problem))
            {
                Fail("the run's save at tick " + std::to_string(tick) + " can't be read as Hindsight reads it: " + problem);
                return;
            }
            const std::string now = LocalText(g_start + (std::time_t)(tick / Tick::RATE));
            const bool own = sqlite3_get_autocommit(g_staging->db) != 0;
            if (own) g_staging->Do("BEGIN");
            g_staging->outer = own;
            const bool ok = g_tracker->Process(save, now, info);
            g_staging->outer = false;
            if (own && !sqlite3_get_autocommit(g_staging->db)) g_staging->Do("COMMIT");
            if (!ok)
            {
                Fail("Hindsight's tracker stopped at tick " + std::to_string(tick) + ": " + g_tracker->error);
                return;
            }
            ++g_polls;
            if (g_tracker->newBeacon)
            {
                // (Kept for Hindsight's backup folder, as its tracker copies the save it made a beacon row of.)
                BeaconSave b;
                b.folder = g_tracker->folderName;
                b.file = g_tracker->fileName;
                b.path = g_work + "beacon-" + std::to_string(g_beaconSaves.size()) + ".sav";
                if (Files::Write(b.path, bytes)) g_beaconSaves.push_back(b);
            }
            const double ms = RealMs() - started;
            g_pollMs += ms;
            g_maxPollMs = std::max(g_maxPollMs, ms);
        }

        void Again()
        {
            if (g_state != State::Running) return;
            std::string problem;
            g_failure.clear();
            if (!OpenStaging(problem)) Fail(problem);
            Log("Export: the run from the demo's start again: the export's database made again");
        }

        std::string Progress()
        {
            if (g_state != State::Running) return std::string();
            if (!g_failure.empty()) return " The export stopped (nothing will be written): " + g_failure;
            return " " + std::to_string(g_polls) + " polls for FTL Hindsight.";
        }

        // ---- The write

        typedef std::vector<std::vector<HS::Value>> Rows;

        static std::vector<std::string> Columns(SqliteDb &db, const std::string &schema, const std::string &table)
        {
            std::vector<std::string> names;
            Rows rows;
            if (db.Query("PRAGMA " + schema + ".table_info(" + Quoted(table) + ")", {}, rows))
            {
                for (const auto &r : rows) names.push_back(r.size() > 1 ? r[1].AsText() : std::string());
            }
            return names;
        }

        // A consistent copy of the database, from a connection of its own while ours holds the write lock (no other
        // writer can commit, readers may read): under a temporary name until it is complete and checked.
        static bool Backup(int64_t runs, std::string &problem)
        {
            if (!Files::MakeFolder(g_backupFolder.substr(0, g_backupFolder.size() - 1)))
            {
                problem = "the backup's folder can't be made: " + g_backupFolder;
                return false;
            }
            // (Beside the database: "FTL_Hindsight_data backup 2026-12-04 17-32-00.db", Hindsight reads only its own.)
            std::string base = NameOf(g_place.db);
            if (base.size() > 3 && Lower(base.substr(base.size() - 3)) == ".db") base.resize(base.size() - 3);
            base += " backup";
            char when[32];
            std::time_t now = std::time(nullptr);
            std::strftime(when, sizeof(when), "%Y-%m-%d %H-%M-%S", std::localtime(&now));
            std::string path = g_backupFolder + base + " " + when + ".db";
            for (int i = 2; Files::Exists(path) && i < 100; ++i) path = g_backupFolder + base + " " + when + "-" + std::to_string(i) + ".db";
            const std::string part = path + ".part";
            std::remove(part.c_str());
            SqliteDb source, copy;
            if (!source.Open(Utf8(g_place.db), SQLITE_OPEN_READONLY, problem) || !copy.Open(Utf8(part), SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, problem))
            {
                problem = "the backup can't be made: " + problem;
                std::remove(part.c_str());
                return false;
            }
            sqlite3_busy_timeout(source.db, 10000);
            sqlite3_backup *b = sqlite3_backup_init(copy.db, "main", source.db, "main");
            int rc = b ? sqlite3_backup_step(b, -1) : SQLITE_ERROR;
            int finished = b ? sqlite3_backup_finish(b) : SQLITE_ERROR;
            if (rc != SQLITE_DONE || finished != SQLITE_OK)
            {
                problem = std::string("the backup failed: ") + sqlite3_errmsg(copy.db);
                copy.Close();
                std::remove(part.c_str());
                return false;
            }
            int64_t counted = -1;
            Rows check;
            bool ok = copy.Query("PRAGMA quick_check", {}, check) && !check.empty() && check[0][0].AsText() == "ok" &&
                      copy.Number("SELECT COUNT(*) FROM runs", {}, counted) && counted == runs;
            copy.Close();
            source.Close();
            if (!ok || !Files::Move(part, path))
            {
                problem = ok ? "the backup couldn't be named " + path : "the backup doesn't read back as the database (" + std::to_string(counted) + " runs)";
                std::remove(part.c_str());
                return false;
            }
            g_backupFile = path;
            // (The ten newest of the export's backups of this database kept: only files named as it names them.)
            std::vector<std::string> mine;
            for (const Files::Entry &e : Files::List(g_backupFolder, "*.db"))
            {
                if (!e.folder && e.name.size() > base.size() + 4 && e.name.compare(0, base.size() + 1, base + " ") == 0 &&
                    Lower(e.name.substr(e.name.size() - 3)) == ".db")
                    mine.push_back(e.name);
            }
            std::sort(mine.begin(), mine.end());
            for (size_t i = 0; i + 10 < mine.size(); ++i) std::remove((g_backupFolder + mine[i]).c_str());
            return true;
        }

        // The run's last change kept before that of the run Hindsight follows in continue.sav, if that one is in the
        // database: Hindsight, as it starts, goes on with the run changed last; were it this one, the next poll of
        // continue.sav would take that run for a new one, and split it in two.
        static std::string EndBefore(SqliteDb &t, const std::string &ship, int64_t seed, const std::string &start, std::string end)
        {
            if (g_place.target.empty() || !Files::Exists(g_place.target)) return end;
            std::string bytes;
            HS::Value live;
            std::string problem;
            if (!Demo::ReadFile(g_place.target, bytes) || !HS::ParseSave(bytes, Layouts(), live, problem))
            {
                Log("Export: %s can't be read as Hindsight reads it (%s): the run's end left as it is", g_place.target.c_str(), problem.c_str());
                return end;
            }
            const std::string liveShip = live["ship_name"].AsText();
            const int64_t liveSeed = live["sector_tree_seed"].AsInt();
            if (liveShip == ship && liveSeed == seed) return end;   // (this run: Hindsight goes on with it)
            Rows rows;
            if (!t.Query("SELECT run_end FROM main.runs WHERE ship_name = ? AND sector_tree_seed = ? ORDER BY run_end DESC LIMIT 1",
                         {HS::Value::Text(liveShip), HS::Value::Int(liveSeed)}, rows) ||
                rows.empty())
                return end;
            const std::string liveEnd = rows[0][0].AsText();
            if (end < liveEnd) return end;
            std::time_t before = FromLocal(liveEnd) - 1;
            std::string moved = LocalText(before);
            if (moved < start)
            {
                moved = start;
                g_note = "FTL Hindsight's run in continue.sav (" + liveShip + ") ended before this one began there: Hindsight may split it in two as it next starts.";
            }
            Log("Export: the run's end %s moved to %s, before %s's (%s, the run in %s)", end.c_str(), moved.c_str(), liveShip.c_str(),
                liveEnd.c_str(), g_place.target.c_str());
            return moved;
        }

        static bool WriteRun(std::string &problem)
        {
            SqliteDb t;
            // (Never made: a database that isn't there isn't Hindsight's.)
            if (!t.Open(Utf8(g_place.db), SQLITE_OPEN_READWRITE, problem))
            {
                problem = "FTL Hindsight's database can't be opened: " + problem;
                return false;
            }
            // (Hindsight's tracker writes once a second for a few milliseconds; its window's edits are as short.)
            sqlite3_busy_timeout(t.db, 10000);
            if (!t.Exec("ATTACH DATABASE ? AS s", {HS::Value::Text(Utf8(StagingPath()))}))
            {
                problem = "the export's database can't be read: " + t.error;
                return false;
            }
            if (!t.Do("BEGIN IMMEDIATE"))
            {
                problem = "FTL Hindsight's database is busy (" + t.error + ")";
                return false;
            }
            struct Undo
            {
                SqliteDb &t;
                bool done;
                explicit Undo(SqliteDb &db) : t(db), done(false) {}
                ~Undo()
                {
                    if (!done) t.Do("ROLLBACK");
                }
            } undo(t);
            // Hindsight's database, structure 6, its profile 1, and every table and column the run has.
            int64_t version = 0, profile = 0, runsBefore = 0;
            if (!t.Number("SELECT db_structure_version FROM main.db_info ORDER BY rowid DESC LIMIT 1", {}, version) || version != 6)
            {
                problem = "it isn't a database of FTL Hindsight's structure 6 (Hindsight 4.0): " + (t.error.empty() ? "structure " + std::to_string(version) : t.error);
                return false;
            }
            if (!t.Number("SELECT COUNT(*) FROM main.profiles WHERE rowid = 1", {}, profile) || profile != 1 ||
                !t.Number("SELECT COUNT(*) FROM main.runs", {}, runsBefore))
            {
                problem = "its profiles or runs can't be read" + (t.error.empty() ? std::string() : ": " + t.error);
                return false;
            }
            std::vector<std::string> tables;
            Rows rows;
            if (!t.Query("SELECT name FROM s.sqlite_master WHERE type = 'table' AND name NOT IN ('sqlite_sequence', 'db_info', 'profiles', 'fork_tracking') ORDER BY rowid",
                         {}, rows))
            {
                problem = t.error;
                return false;
            }
            for (const auto &r : rows) tables.push_back(r[0].AsText());
            for (const std::string &table : tables)
            {
                const std::vector<std::string> ours = Columns(t, "s", table), theirs = Columns(t, "main", table);
                for (const std::string &column : ours)
                {
                    if (std::find(theirs.begin(), theirs.end(), column) == theirs.end())
                    {
                        problem = "its table " + table + " has no column " + column + " (another version of Hindsight?)";
                        return false;
                    }
                }
            }
            // The run.
            if (!t.Query("SELECT rowid, run_start, run_end, ship_name, sector_tree_seed FROM s.runs", {}, rows) || rows.size() != 1)
            {
                problem = rows.empty() ? "the demo's run was never seen in play" : "the export's database holds " + std::to_string(rows.size()) + " runs";
                return false;
            }
            const int64_t stagedRun = rows[0][0].AsInt();
            std::string start = rows[0][1].AsText(), end = rows[0][2].AsText();
            const std::string startBefore = start;
            g_shipName = rows[0][3].AsText();
            const HS::Value seed = rows[0][4];
            // Exported before? (Its comment says so, or a run of the same start, ship and seed.)
            const std::string comment = "FTL: Rewind demo " + Utf8(g_demoFile);
            if (!t.Query("SELECT rowid FROM main.runs WHERE substr(comment, 1, length(?1)) = ?1 OR (run_start = ?2 AND ship_name = ?3 AND sector_tree_seed IS ?4)",
                         {HS::Value::Text(comment), HS::Value::Text(start), HS::Value::Text(g_shipName), seed}, rows))
            {
                problem = t.error;
                return false;
            }
            if (!rows.empty())
            {
                problem = "this demo's run is in FTL Hindsight's database already (run " + std::to_string(rows[0][0].AsInt()) + ")";
                return false;
            }
            // A start of its own for this ship (Hindsight finds a run by the two), and its end where it does no harm.
            for (int i = 0; i < 3600; ++i)
            {
                int64_t taken = 0;
                if (!t.Number("SELECT COUNT(*) FROM main.runs WHERE run_start = ? AND ship_name = ?", {HS::Value::Text(start), HS::Value::Text(g_shipName)}, taken))
                {
                    problem = t.error;
                    return false;
                }
                if (!taken) break;
                start = LocalText(FromLocal(start) + 1);
            }
            if (end < start) end = start;
            end = EndBefore(t, g_shipName, seed.AsInt(), start, end);
            // The backup, before anything changes.
            if (!Backup(runsBefore, problem)) return false;
            // Each table's rows after all of its own there (its sequence, or its largest rowid), the links moved along.
            std::map<std::string, int64_t> offset;
            for (const std::string &table : tables)
            {
                int64_t sequence = 0, largest = 0;
                if (!t.Number("SELECT seq FROM main.sqlite_sequence WHERE name = ?", {HS::Value::Text(table)}, sequence) ||
                    !t.Number("SELECT MAX(rowid) FROM main." + Quoted(table), {}, largest))
                {
                    problem = t.error;
                    return false;
                }
                offset[table] = std::max<int64_t>(0, std::max(sequence, largest));
            }
            // (savefolder_name begins with the run's start, its colons as underscores: run.py.)
            std::string oldPrefix = startBefore, newPrefix = start;
            for (char &c : oldPrefix) c = c == ':' ? '_' : c;
            for (char &c : newPrefix) c = c == ':' ? '_' : c;
            const bool victory = Meta("result") == "victory";
            std::string fullComment = comment;
            if (g_forced) fullComment += " (not verified)";
            const std::string playersComment = Trim(Meta("comment"));
            if (!playersComment.empty()) fullComment += ": " + playersComment;
            for (const std::string &table : tables)
            {
                std::map<std::string, std::string> links;
                if (!t.Query("PRAGMA s.foreign_key_list(" + Quoted(table) + ")", {}, rows))
                {
                    problem = t.error;
                    return false;
                }
                for (const auto &r : rows)
                {
                    if (r.size() > 3) links[r[3].AsText()] = r[2].AsText();   // (from -> table)
                }
                std::string names, values;
                std::vector<HS::Value> params;
                for (const std::string &column : Columns(t, "s", table))
                {
                    std::string value = Quoted(column);
                    auto link = links.find(column);
                    if (column == "rowid") value += " + " + std::to_string(offset[table]);
                    else if (link != links.end() && offset.count(link->second)) value += " + " + std::to_string(offset[link->second]);
                    else if (table == "runs" && (column == "run_start" || column == "run_end" || column == "comment" || column == "victory"))
                    {
                        params.push_back(column == "run_start" ? HS::Value::Text(start)
                                         : column == "run_end" ? HS::Value::Text(end)
                                         : column == "comment" ? HS::Value::Text(fullComment)
                                                               : HS::Value::Int(victory ? 1 : 0));
                        value = "?" + std::to_string(params.size());
                    }
                    else if (table == "beacons" && column == "savefolder_name" && newPrefix != oldPrefix)
                    {
                        params.push_back(HS::Value::Text(newPrefix));
                        params.push_back(HS::Value::Int((int64_t)oldPrefix.size() + 1));
                        value = "?" + std::to_string(params.size() - 1) + " || substr(" + Quoted(column) + ", ?" + std::to_string(params.size()) + ")";
                    }
                    names += (names.empty() ? "" : ", ") + Quoted(column);
                    values += (values.empty() ? "" : ", ") + value;
                }
                if (!t.Exec("INSERT INTO main." + Quoted(table) + " (" + names + ") SELECT " + values + " FROM s." + Quoted(table) + " ORDER BY rowid", params))
                {
                    problem = "the run's " + table + " can't be written: " + t.error;
                    return false;
                }
            }
            g_runId = stagedRun + offset["runs"];
            t.Number("SELECT COUNT(*) FROM main.beacons WHERE run_id = ?", {HS::Value::Int(g_runId)}, g_beacons);
            t.Number("SELECT COUNT(*) FROM main.sectors WHERE run_id = ?", {HS::Value::Int(g_runId)}, g_sectors);
            if (!t.Do("COMMIT"))
            {
                problem = "FTL Hindsight's database didn't take the run (" + t.error + ")";
                return false;
            }
            undo.done = true;
            Log("Export: run %lld written into %s (%lld beacons, %lld sectors; %s to %s; tables moved by %lld runs, %lld beacons, %lld ships); the backup %s",
                (long long)g_runId, g_place.db.c_str(), (long long)g_beacons, (long long)g_sectors, start.c_str(), end.c_str(),
                (long long)offset["runs"], (long long)offset["beacons"], (long long)offset["ships"], g_backupFile.c_str());
            // Its beacon saves into Hindsight's backup folder, as its tracker copies them: never over a file there.
            if (g_place.backupSaves && !g_place.backups.empty())
            {
                for (const BeaconSave &b : g_beaconSaves)
                {
                    std::string folder = b.folder;
                    if (folder.compare(0, oldPrefix.size(), oldPrefix) == 0) folder = newPrefix + folder.substr(oldPrefix.size());
                    const std::string where = Join(g_place.backups, Ansi(folder));
                    if (!Files::MakeFolder(where)) continue;
                    const std::string to = Join(where, Ansi(b.file) + ".sav");
                    if (!Files::Exists(to) && Files::CopyNew(b.path, to)) ++g_savesCopied;
                }
            }
            return true;
        }

        // `forced`: of a demo that isn't verified, at the player's word (FORCE EXPORT, -hindsight-force): the run as the
        // replay played it, the stretches that didn't play as recorded with it; its comment says "not verified".
        void Write(bool forced)
        {
            if (g_state != State::Running && g_state != State::Held) return;
            g_state = State::Done;
            g_forced = forced;
            double began = RealMs();
            if (!g_failure.empty()) g_problem = g_failure;
            else if (!g_polls) g_problem = "the demo's run was never seen in play";
            else
            {
                CloseStaging();
                std::string problem;
                g_written = WriteRun(problem);
                if (!g_written) g_problem = problem;
            }
            Log("Export: %s%s (%u polls, %.0f ms in them, %.1f at most; the write %.0f ms)", g_written ? "written" : ("NOT written: " + g_problem).c_str(),
                forced ? " (forced: the demo isn't verified)" : "", g_polls, g_pollMs, g_maxPollMs, RealMs() - began);
            RemoveWork();
        }

        void Discard()
        {
            if (g_state != State::Running && g_state != State::Held) return;
            g_state = State::Done;
            Log("Export: nothing written (%u polls)", g_polls);
            RemoveWork();
        }

        // The check over, the demo not verified (the browser's export): the run as the replay saw it stays in the
        // export's own database until the player has said whether it goes into Hindsight's all the same (AfterLeft).
        // Nothing to keep where the export itself stopped, or never saw the run.
        void Hold()
        {
            if (g_state != State::Running) return;
            if (!g_failure.empty() || !g_polls)
            {
                Discard();
                return;
            }
            CloseStaging();
            g_state = State::Held;
            Log("Export: the demo isn't verified: its run is kept (%u polls) for the player's word", g_polls);
        }

        std::string ReportJson()
        {
            std::string out = "{\"database\": " + JsonText(Utf8(g_place.db)) + ", \"written\": " + (g_written ? "true" : "false");
            out += ", \"run\": " + (g_written ? std::to_string(g_runId) : std::string("null"));
            out += ", \"beacons\": " + std::to_string(g_beacons) + ", \"sectors\": " + std::to_string(g_sectors);
            out += ", \"polls\": " + std::to_string(g_polls) + ", \"poll_ms\": " + std::to_string((long long)g_pollMs);
            out += ", \"backup\": " + (g_backupFile.empty() ? std::string("null") : JsonText(Utf8(g_backupFile)));
            out += ", \"saves_copied\": " + std::to_string(g_savesCopied);
            out += ", \"problem\": " + (g_problem.empty() ? std::string("null") : JsonText(g_problem)) + "}";
            return out;
        }

        // The export's last notice: written, or why not.
        static void ShowResult(int code, const std::string &summary, const std::string &reportFolder)
        {
            g_state = State::Off;
            std::string title, text;
            std::vector<std::string> buttons = {"OK"};
            std::string open;
            if (g_written)
            {
                title = "IN FTL HINDSIGHT";
                text = "The run is in FTL Hindsight's database: " + g_shipName + ", " + std::to_string(g_beacons) + " beacon saves in " +
                       std::to_string(g_sectors) + " sector" + (g_sectors == 1 ? "" : "s") + " (run " + std::to_string(g_runId) + ").";
                if (g_forced) text += " The demo isn't verified: the run's comment there says so.";
                if (g_savesCopied) text += " Its saves are in Hindsight's backup folder too.";
                text += "\n\nThe database as it was before, beside it: " + NameOf(g_backupFile) + ".";
                text += "\n\nIf FTL Hindsight is open, its run list shows it within 15 s (Auto Update UI) or at Refresh Run List.";
                if (!g_note.empty()) text += "\n\n" + g_note;
            }
            else
            {
                title = "NOT EXPORTED";
                if (code == 3 && g_problem.empty() && g_failure.empty()) text = "Stopped: nothing was written to FTL Hindsight's database.";
                else if (code == 0) text = "The demo is verified, but its run couldn't be written: " + g_problem + ". FTL Hindsight's database is as it was.";
                else if (g_forced) text = "The run couldn't be written: " + g_problem + ". FTL Hindsight's database is as it was.";
                else if (!g_failure.empty()) text = "The export stopped: " + g_failure + ". Nothing was written to FTL Hindsight's database.";
                else if (!g_problem.empty()) text = summary + ". Nothing was written to FTL Hindsight's database: " + g_problem + ".";
                else
                    text = summary + ". Nothing was written to FTL Hindsight's database.";
                if (!reportFolder.empty())
                {
                    buttons = {"OK", "REPORT"};
                    open = reportFolder;
                }
            }
            Log("Export: the notice %s: %s", title.c_str(), text.c_str());
            Windows::ShowNotice(title, text, buttons, [open](int button) {
                if (button == 1 && !open.empty()) Files::Explore(open);
            });
        }

        // The demo isn't verified, its run is held: the warning, and the player's word. FORCE EXPORT writes the run as
        // the replay played it; REPORT shows the check's report folder and asks again; anything else writes nothing.
        static void AskForce(const std::string &summary, const std::string &reportFolder)
        {
            std::string text = summary + ".\n\nWARNING: this demo isn't verified. Its run didn't play here as it was recorded, so what "
                               "FTL Hindsight would get may differ from the run as it was played: the stretches that went another way are "
                               "in it as they played here.\n\nFORCE EXPORT writes the run to FTL Hindsight's database all the same, after a "
                               "backup of it, with \"not verified\" in the run's comment.";
            std::vector<std::string> buttons = {"CANCEL", "FORCE EXPORT"};
            if (!reportFolder.empty()) buttons.push_back("REPORT");
            Log("Export: the notice NOT VERIFIED: %s", text.c_str());
            Windows::ShowNotice("NOT VERIFIED", text, buttons, [summary, reportFolder](int button) {
                if (g_state != State::Held) return;
                if (button == 2)
                {
                    Files::Explore(reportFolder);
                    AskForce(summary, reportFolder);
                    return;
                }
                if (button != 1)
                {
                    Discard();
                    g_state = State::Off;
                    return;
                }
                Write(true);
                ShowResult(1, summary, std::string());
            });
        }

        bool AfterLeft(int code, const std::string &summary, const std::string &reportFolder)
        {
            if (g_state == State::Off) return false;
            if (g_state == State::Held)
            {
                AskForce(summary, reportFolder);
                return true;
            }
            if (g_state == State::Running) Discard();
            ShowResult(code, summary, reportFolder);
            return true;
        }

        // ---- The browser's HINDSIGHT

        static void Confirm(const std::string &demo, const std::string &folder);

        static void AskFolder(const std::string &demo, const std::string &why)
        {
            std::string text = (why.empty() ? std::string() : why + "\n\n") +
                               "Where is FTL Hindsight? Its folder (with config.ini), its data folder, or its database file:";
            Windows::ShowPrompt("FTL HINDSIGHT", text, AnySetting("hindsight_folder"), 260, [demo](const std::string &value) {
                const std::string given = Trim(value);
                if (given.empty()) return;
                SetSetting("hindsight_folder", given);
                Confirm(demo, given);
            }, true);
        }

        static void Begin(const std::string &demo, const std::string &folder)
        {
            std::string problem;
            if (!Prepare(demo, folder, problem))
            {
                Windows::ShowNotice("NOT EXPORTED", "The export can't begin: " + problem, {"OK"});
                return;
            }
            Log("Browser: exporting %s to FTL Hindsight", g_demoFile.c_str());
            Windows::CloseNamed("demo browser");
            if (!Verify::Start(demo) && g_state == State::Running)
            {
                // (The check didn't begin and said nothing: another is under way.)
                Discard();
                g_state = State::Off;
            }
        }

        // What Hindsight's database has of this run already, read only; then the player's go-ahead.
        static void Confirm(const std::string &demo, const std::string &folder)
        {
            Place place;
            std::string problem;
            if (!Find(folder, place, problem))
            {
                Windows::ShowNotice("FTL HINDSIGHT", problem, {"FOLDER", "CANCEL"}, [demo](int button) {
                    if (button == 0) AskFolder(demo, std::string());
                });
                return;
            }
            std::vector<Demo::Chunk> chunks;
            std::vector<std::pair<std::string, std::string>> meta;
            std::string error;
            if (Demo::ReadStart(demo, chunks, error))
            {
                for (const Demo::Chunk &chunk : chunks)
                {
                    if (chunk.tag == "META") Demo::ParsePairs(chunk.data, meta);
                }
            }
            auto get = [&](const char *key) {
                for (const auto &p : meta)
                {
                    if (p.first == key) return p.second;
                }
                return std::string();
            };
            if (get("result") == "fragment")
            {
                Windows::ShowNotice("FTL HINDSIGHT", "Only a demo's whole run goes into FTL Hindsight: this is a fragment (a REWIND play or a clip).", {"OK"});
                return;
            }
            SqliteDb db;
            std::string similar;
            if (!db.Open(Utf8(place.db), SQLITE_OPEN_READONLY, problem))
            {
                Windows::ShowNotice("FTL HINDSIGHT", "FTL Hindsight's database can't be opened: " + problem, {"FOLDER", "CANCEL"}, [demo](int button) {
                    if (button == 0) AskFolder(demo, std::string());
                });
                return;
            }
            sqlite3_busy_timeout(db.db, 5000);
            int64_t version = 0;
            if (!db.Number("SELECT db_structure_version FROM db_info ORDER BY rowid DESC LIMIT 1", {}, version) || version != 6)
            {
                Windows::ShowNotice("FTL HINDSIGHT", place.db + " isn't a database of FTL Hindsight's structure 6 (Hindsight 4.0): " +
                                                         (db.error.empty() ? "structure " + std::to_string(version) : db.error) + ".",
                                    {"FOLDER", "CANCEL"}, [demo](int button) {
                                        if (button == 0) AskFolder(demo, std::string());
                                    });
                return;
            }
            const std::string file = NameOf(Slashed(demo)), comment = "FTL: Rewind demo " + Utf8(file);
            Rows rows;
            if (db.Query("SELECT rowid FROM runs WHERE substr(comment, 1, length(?1)) = ?1", {HS::Value::Text(comment)}, rows) && !rows.empty())
            {
                Windows::ShowNotice("FTL HINDSIGHT", "This demo's run is in FTL Hindsight's database already: run " + std::to_string(rows[0][0].AsInt()) + ".", {"OK"});
                return;
            }
            // (A run Hindsight followed itself as it was played: the same ship, its seed or its start within half an hour.)
            const std::time_t start = FromUtc(get("start"));
            const std::string ship = get("ship_name"), seed = get("run_seed");
            if (!ship.empty() && db.Query("SELECT rowid, run_start, sector_tree_seed FROM runs WHERE ship_name = ?", {HS::Value::Text(ship)}, rows))
            {
                for (const auto &r : rows)
                {
                    const std::time_t at = FromLocal(r[1].AsText());
                    const bool sameSeed = !seed.empty() && std::to_string(r[2].AsInt()) == seed;
                    if (sameSeed || (start && at && std::llabs((long long)(at - start)) <= 1800))
                    {
                        similar = "Run " + std::to_string(r[0].AsInt()) + " there (" + ship + ", " + r[1].AsText() +
                                  ") may be this very run, followed by Hindsight as it was played: exported, it would be there twice.";
                        break;
                    }
                }
            }
            db.Close();
            std::string text = "The demo is played through and checked, as VERIFY does. If it is verified, its run goes into FTL Hindsight's "
                               "database, after a backup of it:\n\n" + place.db + "\n\nFTL Hindsight may stay open. If the demo isn't "
                               "verified, you are asked first whether its run goes there all the same.";
            if (!similar.empty()) text += "\n\n" + similar;
            Windows::ShowNotice("FTL HINDSIGHT", text, {"EXPORT", "FOLDER", "CANCEL"}, [demo, folder](int button) {
                if (button == 0) Begin(demo, folder);
                else if (button == 1) AskFolder(demo, std::string());
            });
        }

        void Ask(const std::string &demo)
        {
            if (Verify::Active() || g_state == State::Running) return;
            // (Asked once: the folder is kept, and known in the player's other profiles too.)
            const std::string folder = AnySetting("hindsight_folder");
            if (folder.empty()) AskFolder(demo, std::string());
            else Confirm(demo, folder);
        }
    }
}
