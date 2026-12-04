#pragma once
// FTL Hindsight (codeberg.org/jicka/FTL-Hindsight, v4.0.5: its database's structure version 6): a run of a demo
// written into Hindsight's database as Hindsight itself would have tracked it live.
// Hindsight reads FTL's continue.sav once a second, parses it (source/parser.py) and keeps its run in SQLite
// (source/run.py, Run.process). The export plays the demo through as VERIFY does, has the game write its save once
// a second of the run, and gives each to ports of those two: RewindHindsightParse.cpp (parser.py) and
// RewindHindsightTrack.cpp (run.py), which write into a database of the export's own. RewindHindsight.cpp then
// copies that run into the player's database in one short transaction, after a backup.
//
// The ports only use what this header gives (no FTL types): they compile on their own as well, to be checked
// against Hindsight's own Python code.

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Rewind
{
    namespace Hindsight
    {
        // A value as Hindsight's Python code has one: None, a bool, an int, a float, a str, a list or a dict (its keys
        // in the order they were added). The save's numbers are read unsigned (parser.py's read_int), so an int holds
        // 0 to 2^32 - 1 from a save, and anything Python's arithmetic makes of it.
        struct Value
        {
            enum class Kind
            {
                None,
                Bool,
                Int,
                Real,
                Text,
                List,
                Dict
            };
            Kind kind = Kind::None;
            bool b = false;
            int64_t i = 0;
            double r = 0.0;
            std::string s;
            std::vector<Value> list;
            std::vector<std::pair<std::string, Value>> dict;

            Value() {}
            static Value Null() { return Value(); }
            static Value Bool(bool v)
            {
                Value x;
                x.kind = Kind::Bool;
                x.b = v;
                return x;
            }
            static Value Int(int64_t v)
            {
                Value x;
                x.kind = Kind::Int;
                x.i = v;
                return x;
            }
            static Value Real(double v)
            {
                Value x;
                x.kind = Kind::Real;
                x.r = v;
                return x;
            }
            static Value Text(const std::string &v)
            {
                Value x;
                x.kind = Kind::Text;
                x.s = v;
                return x;
            }
            static Value List()
            {
                Value x;
                x.kind = Kind::List;
                return x;
            }
            static Value Dict()
            {
                Value x;
                x.kind = Kind::Dict;
                return x;
            }

            bool IsNone() const { return kind == Kind::None; }
            // Python's truth: None, False, 0, 0.0, "", [] and {} are false.
            bool Truthy() const
            {
                switch (kind)
                {
                case Kind::None: return false;
                case Kind::Bool: return b;
                case Kind::Int: return i != 0;
                case Kind::Real: return r != 0.0;
                case Kind::Text: return !s.empty();
                case Kind::List: return !list.empty();
                case Kind::Dict: return !dict.empty();
                }
                return false;
            }
            // As a number: a bool as 0 or 1 (Python's True + 1 == 2); a float truncated; anything else 0.
            int64_t AsInt() const { return kind == Kind::Int ? i : kind == Kind::Bool ? (b ? 1 : 0) : kind == Kind::Real ? (int64_t)r : 0; }
            double AsReal() const { return kind == Kind::Real ? r : (double)AsInt(); }
            const std::string &AsText() const { return s; }

            // A dict's entry (a missing one, or not a dict: None, where Python would raise KeyError).
            bool Has(const std::string &key) const
            {
                for (const auto &e : dict)
                {
                    if (e.first == key) return true;
                }
                return false;
            }
            const Value &operator[](const std::string &key) const
            {
                for (const auto &e : dict)
                {
                    if (e.first == key) return e.second;
                }
                return NoneValue();
            }
            // ... set or added (a dict, or None made one).
            Value &operator[](const std::string &key)
            {
                if (kind == Kind::None) kind = Kind::Dict;
                for (auto &e : dict)
                {
                    if (e.first == key) return e.second;
                }
                dict.emplace_back(key, Value());
                return dict.back().second;
            }
            const Value &operator[](size_t index) const { return index < list.size() ? list[index] : NoneValue(); }
            Value &At(size_t index) { return list[index]; }
            size_t Size() const { return kind == Kind::List ? list.size() : kind == Kind::Dict ? dict.size() : kind == Kind::Text ? s.size() : 0; }
            void Append(const Value &v)
            {
                if (kind == Kind::None) kind = Kind::List;
                list.push_back(v);
            }

            static const Value &NoneValue()
            {
                static const Value none;
                return none;
            }
        };

        // A database as Run.process uses Python's sqlite3: statements with "?" parameters, bound as Python binds them
        // (None as NULL, a bool as 0 or 1, an int as INTEGER, a float as REAL, a str as TEXT); a row's columns come
        // back as None, Int, Real or Text. A failed statement returns false (the export stops, with Error()).
        struct Db
        {
            virtual ~Db() {}
            virtual bool Exec(const std::string &sql, const std::vector<Value> &params = std::vector<Value>()) = 0;
            virtual bool Query(const std::string &sql, const std::vector<Value> &params, std::vector<std::vector<Value>> &rows) = 0;
            virtual int64_t LastRowid() = 0;
            virtual std::string Error() = 0;
        };

        // A ship's layout as parser.py's ship_info has it: each room's size in squares (tiles_x, tiles_y), the doors,
        // and how many artillery systems the ship's blueprint has room for (at least 1).
        struct LayoutInfo
        {
            std::vector<std::pair<int, int>> rooms;
            int doors = 0;
            int artillery = 1;
        };
        // The game's own layout of a ship (by its blueprint and its gfx name, as the save has them): true when it
        // knows it. The game's data, where Hindsight has a table of the vanilla ships; the table where this has none.
        typedef std::function<bool(const std::string &blueprint, const std::string &gfx, LayoutInfo &layout)> LayoutSource;

        // parser.py's parse_ftl for a save's bytes (FTL's file format 11; the 40 bytes Rewind adds after it, its seeds,
        // left unread as parser.py does): the dict it returns, with the same keys and values. False, with `problem`,
        // where parse_ftl returns None or would raise.
        bool ParseSave(const std::string &bytes, const LayoutSource &layouts, Value &save, std::string &problem);

        // The sector the save is in, as the game has it: FTL's sector type (0 civilian, 1 hostile, 2 nebula: "CIVILIAN",
        // "HOSTILE", "NEBULA") and its sector description's name (CIVILIAN_SECTOR, ENGI_HOME, ..., FINAL). Hindsight
        // works them out with a port of FTL's sector tree (sector_tree.py); Rewind's runs have their own random numbers,
        // so the game's are taken.
        struct SectorInfo
        {
            std::string type, id;
        };

        // Hindsight's tracker (run.py's Run) over one database: Process is Run.process for one poll's save, at `now`
        // (local time, "YYYY-MM-DD HH:MM:SS", as Hindsight's datetime.fromtimestamp(int(time.time())) is stored).
        // It writes what Run.process writes for that poll. False when a statement fails or the save can't be taken
        // (the export stops; `error` says why).
        class Tracker
        {
        public:
            explicit Tracker(Db &db);
            ~Tracker();
            // The database made as Hindsight's init_db makes a new one (its tables, indexes, db_info and the
            // "Default" profile, structure version 6), at `now`.
            static bool CreateSchema(Db &db, const std::string &now, std::string &error);
            bool Process(const Value &save, const std::string &now, const SectorInfo &sector);
            std::string error;
            // After Process: whether that poll wrote a beacon row (Run.new_beacon), and its backup save's folder and
            // file names (Run.foldername, Run.filename: saveparsing.py copies the save there when it did).
            bool newBeacon = false;
            std::string folderName, fileName;
            // The run's rowid in the database (-1: none yet).
            int64_t RunId() const;

        private:
            struct State;
            State *m;
            Tracker(const Tracker &) = delete;
            Tracker &operator=(const Tracker &) = delete;
        };
    }
}
