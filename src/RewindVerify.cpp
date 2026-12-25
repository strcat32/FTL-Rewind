#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

// Verifying a demo: that it is a real, unedited run. A demo's checksums catch damage and a plain edit, not an edit
// sealed again, and a run played with its memory edited (scrap, a hull that never goes down) can only be seen by
// playing it again. So its input is played in this game, unmodified, from the demo's start to its end, in line (no
// keyframe, no seek from a checkpoint, no retry where it goes out of step: Player's), unseen and as fast as a seek
// goes, and checked:
// - every state hash the demo holds (SYNC): the first that differs is out of step;
// - each save it loads after its first (a checkpoint's, a continued session's) against the save the game itself made
//   where the run was left just before: an edited save would give the run what it never had;
// - the end against META: the result, the score, the ship, the sector, the run's summary (scrap, hull, items, ...),
//   the pauses, the timer's start and stop, the ticks, the seed, the difficulty, a cycle code's rules;
// - the markers (INDX) and the log (LOGS) against those the playback works out again (but the idle stretches and the
//   notes, which only the recording sees).
// What isn't checked: the run's start (save 0) is taken as the demo has it, and what only the player wrote (their
// name, comment, notes) or the clock said (start, end).
// The report is JSON (Report below). From the command line the game has no window, a Rewind folder of its own (in the
// system's temporary folder, removed after) and exits with 0 (verified), 1 (not) or 2 (it couldn't be checked).
namespace Rewind
{
    namespace Verify
    {
        typedef std::vector<std::pair<std::string, std::string>> PairList;

        // ---- The command line: FTLGame.exe -verify <demo> [<report>]

        struct CommandLineOptions
        {
            bool parsed = false, on = false;
            std::string demo, report, folder, log;
            std::string hindsight;   // -hindsight <folder>: the verified run into FTL Hindsight's database (RewindHindsight.cpp)
            bool hindsightForce = false;   // -hindsight-force: the run of a demo that isn't verified too (exit code 5)
        };

        static std::vector<std::string> Arguments()
        {
            std::vector<std::string> args;
#ifdef _WIN32
            // (Windows' rules: spaces part them, quotes group, a backslash before a quote escapes it.)
            const char *p = GetCommandLineA();
            while (p && *p)
            {
                while (*p == ' ' || *p == '\t') ++p;
                if (!*p) break;
                std::string arg;
                bool quoted = false;
                for (; *p && (quoted || (*p != ' ' && *p != '\t')); ++p)
                {
                    if (*p == '\\')
                    {
                        size_t n = 0;
                        while (p[n] == '\\') ++n;
                        if (p[n] == '"')
                        {
                            arg.append(n / 2, '\\');
                            p += n;
                            if (n % 2)
                            {
                                arg += '"';
                                continue;
                            }
                            --p;
                            continue;
                        }
                        arg.append(n, '\\');
                        p += n - 1;
                        continue;
                    }
                    if (*p == '"')
                    {
                        if (quoted && p[1] == '"')
                        {
                            arg += '"';
                            ++p;
                            continue;
                        }
                        quoted = !quoted;
                        continue;
                    }
                    arg += *p;
                }
                args.push_back(arg);
            }
#else
            FILE *f = std::fopen("/proc/self/cmdline", "rb");
            if (f)
            {
                std::string all;
                char buffer[4096];
                for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) all.append(buffer, n);
                std::fclose(f);
                for (size_t at = 0; at < all.size();)
                {
                    size_t end = all.find('\0', at);
                    if (end == std::string::npos) end = all.size();
                    args.push_back(all.substr(at, end - at));
                    at = end + 1;
                }
            }
#endif
            return args;
        }

        // An option of the command line and its value, whatever else the game was started for: "-gamefile <file>".
        std::string Option(const std::string &flag)
        {
            std::vector<std::string> args = Arguments();
            for (size_t i = 1; i + 1 < args.size(); ++i)
            {
                std::string arg = args[i];
                for (char &c : arg) c = (char)std::tolower((unsigned char)c);
                if (arg == flag || arg == "-" + flag || (arg[0] == '/' && "-" + arg.substr(1) == flag)) return args[i + 1];
            }
            return std::string();
        }

        static bool IsVerifyFlag(std::string arg)
        {
            for (char &c : arg) c = (char)std::tolower((unsigned char)c);
            return arg == "-verify" || arg == "--verify" || arg == "/verify";
        }

        static std::string Absolute(const std::string &path)
        {
            if (path.empty() || Files::IsAbsolute(path)) return path;
            return Files::CurrentFolder() + "/" + path;
        }

        static std::string WithoutExtension(const std::string &path, const char *extension)
        {
            size_t n = std::strlen(extension);
            if (path.size() > n)
            {
                std::string end = path.substr(path.size() - n);
                for (char &c : end) c = (char)std::tolower((unsigned char)c);
                if (end == extension) return path.substr(0, path.size() - n);
            }
            return path;
        }

        std::string ReportPath(const std::string &demo) { return WithoutExtension(demo, ".dem") + ".verify.json"; }

        static CommandLineOptions &Options()
        {
            static CommandLineOptions o;
            if (o.parsed) return o;
            o.parsed = true;
            std::vector<std::string> args = Arguments();
            for (size_t i = 1; i < args.size(); ++i)
            {
                if (!IsVerifyFlag(args[i])) continue;
                o.on = true;
                if (i + 1 < args.size()) o.demo = Absolute(args[i + 1]);
                if (i + 2 < args.size() && !args[i + 2].empty() && args[i + 2][0] != '-') o.report = Absolute(args[i + 2]);
                break;
            }
            if (!o.on) return o;
            for (size_t i = 1; i < args.size(); ++i)
            {
                std::string arg = args[i];
                for (char &c : arg) c = (char)std::tolower((unsigned char)c);
                if ((arg == "-hindsight" || arg == "--hindsight" || arg == "/hindsight") && i + 1 < args.size()) o.hindsight = Absolute(args[i + 1]);
                if (arg == "-hindsight-force" || arg == "--hindsight-force" || arg == "/hindsight-force") o.hindsightForce = true;
            }
            if (o.report.empty() && !o.demo.empty()) o.report = ReportPath(o.demo);
            if (o.report.empty()) o.report = Absolute("verify.json");
            o.log = WithoutExtension(o.report, ".json") + ".log";
#ifdef _WIN32
            char temp[MAX_PATH] = {};
            DWORD n = GetTempPathA(MAX_PATH, temp);
            std::string base = n && n < MAX_PATH ? std::string(temp, n) : Files::CurrentFolder() + "/";
            o.folder = base + "FTL-Rewind-verify-" + std::to_string((unsigned long)GetCurrentProcessId()) + "/";
#else
            // A folder made now, new and this user's alone (the user's runtime folder, else TMPDIR, else /tmp): a
            // name another user could know and make first, in a folder everyone writes, would be theirs to fill.
            // Without one the check doesn't run: never with the player's own folder.
            o.folder = Files::NewTempFolder("FTL-Rewind-verify");
            if (o.folder.empty())
            {
                std::fprintf(stderr, "FTL: Rewind can't verify: no temporary folder can be made (XDG_RUNTIME_DIR, TMPDIR, /tmp).\n");
                std::fflush(nullptr);
                std::_Exit(2);
            }
#endif
            for (char &c : o.folder)
            {
                if (c == '\\') c = '/';
            }
            return o;
        }

        bool CommandLine() { return Options().on; }
        std::string Folder() { return Options().on ? Options().folder : std::string(); }
        std::string LogFile() { return Options().on ? Options().log : std::string(); }

#ifdef _WIN32
        // The game's window off every screen, never activated, not on the taskbar: FTL makes, shows and moves it
        // through FTLGame.exe's imports of user32, patched here. (Shown, not hidden: FTL's start-up can wait forever
        // on a hidden window.)
        static void OffScreen(int &x, int &y)
        {
            x = GetSystemMetrics(SM_XVIRTUALSCREEN) - 4000;
            y = GetSystemMetrics(SM_YVIRTUALSCREEN) - 4000;
        }

        static HWND WINAPI OffScreenCreate(DWORD exStyle, LPCWSTR className, LPCWSTR name, DWORD style, int x, int y, int width,
                                           int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID param)
        {
            if (!(style & WS_CHILD))
            {
                exStyle |= WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
                exStyle &= ~WS_EX_APPWINDOW;
                OffScreen(x, y);
            }
            return CreateWindowExW(exStyle, className, name, style, x, y, width, height, parent, menu, instance, param);
        }

        static BOOL WINAPI OffScreenShow(HWND window, int command)
        {
            switch (command)
            {
            case SW_HIDE: break;
            case SW_SHOWMINIMIZED: case SW_MINIMIZE: case SW_SHOWMINNOACTIVE: case SW_FORCEMINIMIZE: command = SW_SHOWMINNOACTIVE; break;
            default: command = SW_SHOWNOACTIVATE; break;
            }
            return ShowWindow(window, command);
        }

        static BOOL WINAPI OffScreenMove(HWND window, HWND after, int x, int y, int width, int height, UINT flags)
        {
            if (!(GetWindowLongW(window, GWL_STYLE) & WS_CHILD) && !(flags & SWP_NOMOVE)) OffScreen(x, y);
            return SetWindowPos(window, after, x, y, width, height, flags | SWP_NOACTIVATE);
        }

        static BOOL WINAPI NoForeground(HWND) { return FALSE; }

        // FTL runs no frame while its window hasn't the focus, and its window procedure takes that from WM_ACTIVATE:
        // a window no one uses may still be deactivated (another game starting, say), and the check would wait for
        // ever. Its class's procedure is wrapped so that the window is always the active one.
        static WNDPROC g_gameProc = nullptr;

        static LRESULT CALLBACK AlwaysActive(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            if (message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE) wParam = MAKEWPARAM(WA_ACTIVE, HIWORD(wParam));
            if (message == WM_ACTIVATEAPP && !wParam) return 0;
            return CallWindowProcW(g_gameProc, window, message, wParam, lParam);
        }

        static ATOM WINAPI WrappedRegister(const WNDCLASSEXW *wanted)
        {
            if (!wanted || !wanted->lpfnWndProc || g_gameProc) return RegisterClassExW(wanted);
            WNDCLASSEXW copy = *wanted;
            g_gameProc = copy.lpfnWndProc;
            copy.lpfnWndProc = &AlwaysActive;
            return RegisterClassExW(&copy);
        }
#endif

        void InstallWindow()
        {
            if (!CommandLine()) return;
            Files::MakeFolder(Options().folder);
#ifdef _WIN32
            void *game = GetModuleHandleA(nullptr);
            PatchImport(game, "user32.dll", "CreateWindowExW", (void *)&OffScreenCreate);
            PatchImport(game, "user32.dll", "ShowWindow", (void *)&OffScreenShow);
            PatchImport(game, "user32.dll", "SetWindowPos", (void *)&OffScreenMove);
            PatchImport(game, "user32.dll", "SetForegroundWindow", (void *)&NoForeground);
            PatchImport(game, "user32.dll", "RegisterClassExW", (void *)&WrappedRegister);
#endif
        }

        // ---- The check

        struct Value
        {
            std::string key, claimed, replayed;
            bool ok;
        };

        struct Found
        {
            uint32_t tick;
            std::string kind, detail;
            uint32_t until;       // out of step: the tick of the demo's save that put the replay back in step (0: none did)
        };

        enum class State { Idle, Waiting, Running, Done };
        static State g_state = State::Idle;
        static bool g_fromCommandLine = false;
        // VERIFY ANYWAY (the browser's, after its warning): a demo of other rules than the game plays is checked all
        // the same, for what the report says. Never "verified": in step to its end, it says so and no more.
        static bool g_anyway = false;
        static std::string g_demo, g_report;
        static PairList g_head, g_meta;
        static std::vector<Found> g_found;
        static int g_savesChecked = 0;
        static int g_savesDiffering = 0;   // (the demo's save not byte for byte the game's: the game's was loaded)
        static int g_firstLevel = -1, g_firstVisited = -1;   // the first save's sector (from 0) and beacons visited
        static double g_started = 0.0;
        static uint32_t g_menuTicks = 0;
        static unsigned g_progressShown = 0;
        // A demo of before 0.69 whose run unlocks a ship, played again from its start with that ship locked (Again):
        // the ship, for the progress box ("" in the first run through).
        static std::string g_againShip;
        // ... or a demo of before 0.70, played again as FTL's low-end mode played then (Input::LowEnd).
        static bool g_againLowEnd = false;
        static bool g_againSide = false;   // (... with another beam side of FTL's at a cut's start: Input::SideChanged)
        // ... or a demo of before 0.71, with another event text size of FTL's (the size, "" none), or with its event
        // choices as its log has them (Input::TextSizeChanged, Input::ByLogChanged).
        static std::string g_againText;
        static bool g_againLog = false;
        // The result, for the browser's notice once the playback is left.
        static int g_code = -1;                         // 0 verified, 1 not, 2 not checked, 3 stopped
        static std::string g_summary;
        static std::string g_reportFolder;   // the report folder written for the browser's check (the option "verify_report")

        bool Active() { return g_state == State::Running; }

        static bool HasKey(const PairList &pairs, const std::string &key)
        {
            for (const auto &p : pairs)
            {
                if (p.first == key) return true;
            }
            return false;
        }

        static std::string Find(const PairList &pairs, const std::string &key)
        {
            for (const auto &p : pairs)
            {
                if (p.first == key) return p.second;
            }
            return std::string();
        }

        static std::string Clock(uint32_t ticks)
        {
            unsigned seconds = ticks / Tick::RATE;
            char text[32];
            std::snprintf(text, sizeof(text), "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
            return text;
        }

        void Problem(uint32_t tick, const std::string &kind, const std::string &detail)
        {
            if (g_state != State::Running) return;
            Log("Verify: PROBLEM at tick %u (%s): %s", tick, kind.c_str(), detail.c_str());
            if (g_found.size() < 50) g_found.push_back(Found{tick, kind, detail, 0});
        }

        // A save after the first is loaded where the game left the run and saved it. True: the game's own save is
        // loaded, not the demo's. (A few of a save's bytes are the game's drawing, an animation's time, and differ
        // between a game drawn and one run unseen; the state hashes after the load are the check.)
        bool CheckSave(int index, const std::string &own, bool saved, const std::string &demos)
        {
            if (g_state != State::Running) return false;
            ++g_savesChecked;
            uint32_t tick = Input::RunTick();
            if (!saved)
            {
                Problem(tick, "save", "save " + std::to_string(index) + " is loaded where the game saved nothing (the run wasn't left there)");
                return false;
            }
            if (own == demos)
            {
                Log("Verify: save %d is the game's own save there (%u bytes)", index, (unsigned)own.size());
                return true;
            }
            size_t differ = 0;
            std::string where;
            for (size_t i = 0; i < std::max(own.size(), demos.size()); ++i)
            {
                if (i < own.size() && i < demos.size() && own[i] == demos[i]) continue;
                if (++differ <= 6)
                {
                    char at[48];
                    std::snprintf(at, sizeof(at), "%s%u: %02x/%02x", where.empty() ? "" : ", ", (unsigned)i,
                                  i < demos.size() ? (unsigned)(uint8_t)demos[i] : 0u, i < own.size() ? (unsigned)(uint8_t)own[i] : 0u);
                    where += at;
                }
            }
            ++g_savesDiffering;
            Log("Verify: save %d differs from the game's own save there in %u of %u bytes (at %s, the demo's/the game's); "
                "the game's is loaded", index, (unsigned)differ, (unsigned)demos.size(), where.c_str());
            return true;
        }

        // The first save is taken as the demo has it (no game saved it here). One that doesn't say it begins with a
        // save (begins=save) is its run's start, as the recorder's demos begin: the first sector, its first beacon.
        void FirstSaveLoaded()
        {
            if (g_state != State::Running || g_firstLevel >= 0) return;
            WorldManager *world = G_->GetWorld();
            StarMap *map = world && world->commandGui ? world->commandGui->starMap : nullptr;
            if (!map) return;
            g_firstLevel = map->worldLevel;
            g_firstVisited = 0;
            for (Location *l : map->locations)
            {
                if (l && l->visited) ++g_firstVisited;
            }
            Log("Verify: the first save is sector %d with %d beacons visited", g_firstLevel + 1, g_firstVisited);
            // A run's start has its ship as its blueprint makes it: no more hull, weapons, augments, missiles, drone
            // parts, scrap, fuel or crew than a new run gives. (No game saved this save here, so this is all that
            // says it wasn't made up: a first save with a better ship replays in step.)
            ShipManager *ship = world->playerShip ? world->playerShip->shipManager : nullptr;
            if (ship && g_firstLevel == 0 && g_firstVisited <= 1 && Find(g_meta, "begins") != "save" && Find(g_meta, "result") != "fragment")
            {
                const ShipBlueprint &b = ship->myBlueprint;
                std::string more;
                auto over = [&](const char *what, int has, int may) {
                    if (has > may) more += std::string(more.empty() ? "" : ", ") + what + " " + std::to_string(has) + " (a new run: " + std::to_string(may) + ")";
                };
                over("hull", ship->ship.hullIntegrity.first, b.health);
                over("hull maximum", ship->ship.hullIntegrity.second, b.health);
                over("weapons", (int)ship->GetWeaponList().size(), (int)b.weapons.size());
                over("augments", (int)ship->GetAugmentationList().size(), (int)b.augments.size());
                over("missiles", ship->GetMissileCount(), b.missiles);
                over("drone parts", ship->GetDroneCount(), b.drone_count);
                over("scrap", ship->currentScrap, 30);
                over("fuel", ship->fuel_count, 16);
                over("crew", ship->CountCrew(false), 4);
                Log("Verify: the first save's ship %s", more.empty() ? "is no more than a new run's" : ("has more than a new run's: " + more).c_str());
                if (!more.empty()) Problem(0, "begins", "the first save's ship has more than a new run's: " + more);
            }
        }

        // ---- JSON

        static std::string Json(const std::string &text)
        {
            std::string out = "\"";
            for (unsigned char c : text)
            {
                switch (c)
                {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20)
                    {
                        char esc[8];
                        std::snprintf(esc, sizeof(esc), "\\u%04x", c);
                        out += esc;
                    }
                    else out += (char)c;   // (UTF-8 as it is)
                }
            }
            return out + "\"";
        }

        static std::string JsonPairs(const PairList &pairs, const char *indent)
        {
            std::string out = "{";
            for (size_t i = 0; i < pairs.size(); ++i)
            {
                out += std::string(i ? "," : "") + "\n" + indent + "  " + Json(pairs[i].first) + ": " + Json(pairs[i].second);
            }
            return out + (pairs.empty() ? "}" : std::string("\n") + indent + "}");
        }

        // ---- The end of the run against META

        static std::vector<Index::Mark> Filtered(const std::vector<Index::Mark> &marks)
        {
            std::vector<Index::Mark> out;
            for (const Index::Mark &m : marks)
            {
                if (m.kind != Index::IDLE && m.kind != Index::SESSION && m.kind != Index::AWAY) out.push_back(m);   // (the recording's alone)
            }
            return out;
        }

        static const char *const MARK_NAMES[] = {"sector", "beacon", "fight", "store", "event", "pause", "session", "outcome", "timer",
                                                 "restart", "idle", "dive", "away"};
        static const char *const LOG_NAMES[] = {"choice", "bought", "sold", "gained", "lost", "upgraded", "note", "died",
                                                "dismissed", "cloned", "speed", "renamed", "left", "offered", "fought", "shots", "moment", "gave"};

        static std::string MarkText(const Index::Mark &m)
        {
            return std::string(m.kind >= 0 && m.kind < Index::MARK_KINDS ? MARK_NAMES[m.kind] : "?") + " " + std::to_string(m.value) +
                   " at tick " + std::to_string(m.tick);
        }

        static std::string LogText(const Index::LogLine &l)
        {
            std::string text = l.text;
            std::replace(text.begin(), text.end(), '\n', ' ');
            if (text.size() > 80) text = text.substr(0, 80) + "...";
            return std::string(l.kind >= 0 && l.kind <= Index::LOG_GAVE ? LOG_NAMES[l.kind] : "?") + " " + std::to_string(l.value) +
                   " \"" + text + "\" at tick " + std::to_string(l.tick);
        }

        // The markers and the log as the demo has them, against the playback's.
        static void CompareIndex(int &markers, int &lines)
        {
            std::vector<Index::Mark> replayedMarks;
            std::vector<Index::LogLine> replayedLog, recordedLog;
            Index::Replayed(replayedMarks, replayedLog);
            std::vector<Index::Mark> recorded = Filtered(Index::ReadMarks(g_demo)), replayed = Filtered(replayedMarks);
            markers = (int)recorded.size();
            for (size_t i = 0; i < std::max(recorded.size(), replayed.size()); ++i)
            {
                if (i < recorded.size() && i < replayed.size() && recorded[i].tick == replayed[i].tick &&
                    recorded[i].kind == replayed[i].kind && recorded[i].value == replayed[i].value)
                    continue;
                uint32_t tick = i < recorded.size() ? recorded[i].tick : replayed[i].tick;
                if (i < recorded.size() && i < replayed.size()) tick = std::min(recorded[i].tick, replayed[i].tick);
                Problem(tick, "index", "time line marker " + std::to_string(i + 1) + ": the demo has " +
                                           (i < recorded.size() ? MarkText(recorded[i]) : std::string("none")) + ", the replay " +
                                           (i < replayed.size() ? MarkText(replayed[i]) : std::string("none")));
                break;
            }
            for (const Index::LogLine &l : Index::ReadLog(g_demo))
            {
                if (l.kind != Index::LOG_NOTE && l.kind != Index::LOG_SPEED) recordedLog.push_back(l);   // (the player's: a replay has none)
            }
            std::vector<Index::LogLine> mine;
            for (const Index::LogLine &l : replayedLog)
            {
                if (l.kind != Index::LOG_NOTE && l.kind != Index::LOG_SPEED) mine.push_back(l);
            }
            lines = (int)recordedLog.size();
            for (size_t i = 0; i < std::max(recordedLog.size(), mine.size()); ++i)
            {
                if (i < recordedLog.size() && i < mine.size() && recordedLog[i].tick == mine[i].tick &&
                    recordedLog[i].kind == mine[i].kind && recordedLog[i].value == mine[i].value && recordedLog[i].text == mine[i].text)
                    continue;
                uint32_t tick = i < recordedLog.size() ? recordedLog[i].tick : mine[i].tick;
                if (i < recordedLog.size() && i < mine.size()) tick = std::min(recordedLog[i].tick, mine[i].tick);
                Problem(tick, "log", "log entry " + std::to_string(i + 1) + ": the demo has " +
                                         (i < recordedLog.size() ? LogText(recordedLog[i]) : std::string("none")) + ", the replay " +
                                         (i < mine.size() ? LogText(mine[i]) : std::string("none")));
                break;
            }
        }

        static void Compare(std::vector<Value> &values, const std::string &key, const std::string &replayed)
        {
            std::string claimed = Find(g_meta, key);
            values.push_back(Value{key, claimed, replayed, claimed == replayed});
        }

        // META's keys the replay works out, against it (an empty one counts as missing: META leaves those out).
        static void CompareMeta(std::vector<Value> &values)
        {
            std::vector<Index::Mark> marks;
            std::vector<Index::LogLine> log;
            Index::Replayed(marks, log);
            // (After FTL's Restart, the last run's: its outcome and timer.)
            int restarts = 0;
            size_t from = 0;
            for (size_t i = 0; i < marks.size(); ++i)
            {
                if (marks[i].kind != Index::RESTART) continue;
                ++restarts;
                from = i;
            }
            std::string outcome, timerStart, timerStop;
            for (size_t i = from; i < marks.size(); ++i)
            {
                const Index::Mark &m = marks[i];
                if (m.kind == Index::OUTCOME && outcome.empty()) outcome = m.value ? "victory" : "defeat";
                if (m.kind == Index::TIMER && m.value == 1 && timerStart.empty()) timerStart = std::to_string(m.tick);
                if (m.kind == Index::TIMER && m.value == 0 && timerStop.empty()) timerStop = std::to_string(m.tick);
            }
            // The result: won or lost as the game over screen said; any other (partial, abandoned, left, ...) is a run
            // that wasn't over.
            // A fragment (a clip, REWIND's play) is one whether or not a run ends in it.
            std::string result = Find(g_meta, "result");
            const bool fragment = result == "fragment";
            bool over = result == "victory" || result == "defeat";
            std::string replayedResult = fragment ? result : !outcome.empty() ? outcome : over ? std::string("not over") : result;
            values.push_back(Value{"result", result, replayedResult, result == replayedResult});
            // (The demo's length is its END event's tick, which the replay ran to: it ends after that tick.)
            uint32_t length = Input::PlaybackLength();
            Compare(values, "ticks", std::to_string(Input::RunTick() >= length ? length : Input::RunTick()));
            Compare(values, "seed", std::to_string(Input::PlaybackSeed()));
            Compare(values, "sessions", std::to_string(Input::PlaybackSessions()));
            // (A fragment of before 0.72 says nothing of a Restart, a timer stopped or time away in it: compared where it does.)
            auto says = [&](const char *key) { return !fragment || HasKey(g_meta, key); };
            std::string claimedRestarts = Find(g_meta, "restarts");
            if (says("restarts"))
                values.push_back(Value{"restarts", claimedRestarts, restarts ? std::to_string(restarts) : std::string(),
                                       (claimedRestarts.empty() ? 0 : std::atoi(claimedRestarts.c_str())) == restarts});
            int pauses = 0, autoPauses = 0;
            Index::PauseCounts(pauses, autoPauses);
            if (!fragment)
            {
                Compare(values, "pauses", std::to_string(pauses));
                Compare(values, "auto_pauses", std::to_string(autoPauses));
                Compare(values, "paused", pauses > 0 ? "1" : "0");
            }
            if (Find(g_meta, "pausing_off") == "1") values.push_back(Value{"pausing_off", "1", pauses ? "paused" : "1", pauses == 0});
            // A demo of a run from its start (not begun with a save, nor REWIND's fragment) begins with the run's
            // first beacon, and the run's time begins at its first tick (the recorder's start; only a Restart moves it
            // on, to the new run's first answer). The demo's META isn't taken for it.
            if (Find(g_meta, "begins") != "save" && !fragment)
            {
                std::string first = g_firstLevel < 0 ? std::string("no save loaded")
                                                     : "sector " + std::to_string(g_firstLevel + 1) + ", " +
                                                           std::to_string(g_firstVisited) + " beacons visited";
                values.push_back(Value{"begins", "the run's start", first, g_firstLevel == 0 && g_firstVisited <= 1});
                if (restarts == 0) timerStart = "0";
            }
            if (!fragment || !restarts || says("restarts")) Compare(values, "timer_start", timerStart);
            if (says("timer_stop")) Compare(values, "timer_stop", timerStop);
            // (The time away is real time, which no replay has: META's total against the demo's own markers.)
            uint64_t away = 0;
            for (const Index::Mark &m : Index::ReadMarks(g_demo))
            {
                if (m.kind == Index::RESTART) away = 0;
                else if (m.kind == Index::AWAY) away += (uint64_t)std::max(0, m.value);
            }
            if (says("timer_away")) Compare(values, "timer_away", away ? std::to_string(away) : std::string());

            // The game as the run's end left it.
            WorldManager *world = G_->GetWorld();
            SettingValues *settings = G_->GetSettings();
            CommandGui *gui = world ? world->commandGui : nullptr;
            ShipManager *ship = world && world->playerShip ? world->playerShip->shipManager : nullptr;
            std::string shipName = ship ? ship->myBlueprint.blueprintName : std::string();
            Compare(values, "ship", shipName);
            Compare(values, "ship_name", ship ? ship->myBlueprint.name.GetText() : std::string());
            Compare(values, "sector", gui && gui->starMap ? std::to_string(gui->starMap->worldLevel + 1) : std::string());
            Compare(values, "score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            Compare(values, "difficulty", std::to_string(settings->difficulty));
            Compare(values, "advanced_edition", settings->bDlcEnabled ? "1" : "0");
            if (!Find(g_meta, "run_seed").empty())
            {
                Compare(values, "run_seed", std::to_string(Global::currentSeed));
                Compare(values, "run_seed_picked", Global::isCustomSeed ? "1" : "0");
            }
            // A cycle code: the run as it says (the ship, the difficulty, Advanced Edition, the seed). A no-pause
            // code's run that paused is still the demo as recorded: its pauses (checked above) are the demo server's
            // to judge, which lets the player choose after such a win.
            std::string cycle = Find(g_meta, "cycle_code");
            if (!cycle.empty())
            {
                Cycle::Code code;
                std::string text, problem, differs;
                if (!Cycle::Decode(cycle, code, text, problem)) differs = "not a code: " + problem;
                else
                {
                    if (Cycle::ShipBlueprint(code.ship) != shipName) differs += " ship";
                    if (code.difficulty != settings->difficulty) differs += " difficulty";
                    if (code.advanced != settings->bDlcEnabled) differs += " advanced_edition";
                    if (code.seed != (uint32_t)Global::currentSeed || !Global::isCustomSeed) differs += " seed";
                }
                values.push_back(Value{"cycle_code", cycle, differs.empty() ? cycle : "differs:" + differs, differs.empty()});
            }
            // The run's summary (summary=1): the playback works it out as the recording did.
            if (Find(g_meta, "summary") == "1")
            {
                // (Keys newer than the demo's FTL: Rewind, which its META doesn't have: 0.58's hull and kills, 0.72's fights,
                // stores, pauses and levels.)
                static const std::set<std::string> NEWER = {"sector_damage", "sector_repaired", "kills_hull", "kills_crew", "paused_fight",
                                                            "paused_calm", "sector_hull_low", "sector_ceiling", "systems_start", "levels", "offers", "enemies"};
                for (const auto &pair : Index::Summary())
                {
                    if (NEWER.count(pair.first) && !HasKey(g_meta, pair.first)) continue;
                    Compare(values, pair.first, pair.second);
                }
            }
        }

        // ---- The report

        // (Beside a demo that may come from elsewhere: a link under the report's name is replaced, never written
        // through.)
        static bool WriteText(const std::string &path, const std::string &text) { return Files::Write(path, text); }

        static std::string Cut(const std::string &text)
        {
            const size_t MOST = 16384;   // (a value of the report: the whole report stays far below 256 KB)
            return text.size() <= MOST ? text : text.substr(0, MOST) + "...";
        }

        // `code`: 0 verified, 1 not, 2 not checked. `why`: what kept it from being checked.
        static std::string Report(int code, const std::string &why, const std::vector<Value> &values, size_t hashes,
                                  size_t hashesTotal, int markers, int lines, bool reachedEnd)
        {
            std::sort(g_found.begin(), g_found.end(), [](const Found &a, const Found &b) { return a.tick < b.tick; });
            const uint32_t ticks = Input::GetMode() == Input::Mode::Play ? Input::RunTick() : 0;
            int differ = 0;
            for (const Value &v : values) differ += v.ok ? 0 : 1;
            // (Event choices the replay took as the demo says them where its own clicks and keys pick another one, or
            // none: no problem of the run, which is the recording's all the same, but said: the event box's choices
            // sat elsewhere when it was recorded.)
            unsigned overruled = 0;
            uint32_t overruledFirst = Input::NO_ACTION;
            if (code != 2) Input::ChoicesOverruled(overruled, overruledFirst);
            if (code == 2) g_summary = "Not checked: " + why;
            else if (g_found.empty() && g_anyway)
            {
                g_summary = "In step under other rules, which is no verification: " + Clock(ticks) + " of the demo replayed as recorded (" +
                            std::to_string(hashes) + " state hashes, " + std::to_string(g_savesChecked) + " saves) with " +
                            Input::Rules(Input::Head()) + "; it was recorded with " + Input::Rules(g_head);
            }
            else if (g_found.empty())
            {
                g_summary = "Verified: " + Clock(ticks) + " of the demo replayed as recorded (" + std::to_string(hashes) +
                            " state hashes, " + std::to_string(g_savesChecked) + " saves, " + std::to_string(values.size()) +
                            " META values, " + std::to_string(markers) + " markers, " + std::to_string(lines) + " log entries)";
                if (overruled)
                {
                    g_summary += "; " + std::to_string(overruled) + " event choice" + (overruled > 1 ? "s" : "") +
                                 " taken as the demo says, not as its clicks land here (first at " + Clock(overruledFirst) + ")";
                }
            }
            else
            {
                const Found &first = g_found.front();
                g_summary = "NOT verified: " + first.detail + " (tick " + std::to_string(first.tick) + ", " + Clock(first.tick) + ")";
                if (g_found.size() > 1) g_summary += "; " + std::to_string(g_found.size() - 1) + " more problem" + (g_found.size() > 2 ? "s" : "");
                if (g_anyway) g_summary += "; checked under other rules (" + Input::Rules(Input::Head()) + ") than the demo's (" + Input::Rules(g_head) + ")";
            }
            std::string out = "{\n";
            out += "  \"format\": 1,\n";
            // (Under other rules never ok: in step is said apart.)
            out += std::string("  \"ok\": ") + (code == 0 && !g_anyway ? "true" : "false") + ",\n";
            if (g_anyway) out += std::string("  \"other_rules\": true,\n  \"in_step\": ") + (g_found.empty() && code != 2 ? "true" : "false") + ",\n";
            out += std::string("  \"checked\": ") + (code == 2 ? "false" : "true") + ",\n";
            out += "  \"summary\": " + Json(g_summary) + ",\n";
            std::string file = g_demo.substr(g_demo.find_last_of("/\\") + 1);
            out += "  \"demo\": " + Json(file) + ",\n";
            if (g_found.empty()) out += "  \"first_problem\": null,\n";
            else
            {
                const Found &f = g_found.front();
                out += "  \"first_problem\": {\"tick\": " + std::to_string(f.tick) + ", \"time\": " + Json(Clock(f.tick)) +
                       ", \"kind\": " + Json(f.kind) + ", \"detail\": " + Json(f.detail) + "},\n";
            }
            out += "  \"problems\": [";
            for (size_t i = 0; i < g_found.size(); ++i)
            {
                const Found &f = g_found[i];
                out += std::string(i ? "," : "") + "\n    {\"tick\": " + std::to_string(f.tick) + ", \"time\": " + Json(Clock(f.tick)) +
                       ", \"kind\": " + Json(f.kind) + ", \"detail\": " + Json(f.detail);
                // (An out-of-step stretch: where the demo's next save put the replay back in step.)
                if (f.until) out += ", \"in_step_again\": {\"tick\": " + std::to_string(f.until) + ", \"time\": " + Json(Clock(f.until)) + "}";
                out += "}";
            }
            out += g_found.empty() ? "],\n" : "\n  ],\n";
            out += "  \"replay\": {\"ticks\": " + std::to_string(ticks) + ", \"reached_end\": " + (reachedEnd ? "true" : "false") +
                   ", \"state_hashes_checked\": " + std::to_string(hashes) + ", \"state_hashes\": " + std::to_string(hashesTotal) +
                   ", \"saves_checked\": " + std::to_string(g_savesChecked) +
                   ", \"saves_differing\": " + std::to_string(g_savesDiffering) + ", \"markers\": " + std::to_string(markers) +
                   ", \"log_entries\": " + std::to_string(lines) + ", \"choices_overruled\": " + std::to_string(overruled) +
                   (overruled ? ", \"first_choice_overruled\": " + std::to_string(overruledFirst) : std::string()) +
                   ", \"seconds\": " + std::to_string((int)((RealMs() - g_started) / 1000.0)) + "},\n";
            out += "  \"meta\": {";
            for (size_t i = 0; i < values.size(); ++i)
            {
                const Value &v = values[i];
                out += std::string(i ? "," : "") + "\n    " + Json(v.key) + ": {\"claimed\": " + Json(Cut(v.claimed)) +
                       ", \"replayed\": " + Json(Cut(v.replayed)) + ", \"ok\": " + (v.ok ? "true" : "false") + "}";
            }
            out += values.empty() ? "},\n" : "\n  },\n";
            // META's other keys: what only the player wrote or the clock said, as the demo has them.
            PairList other;
            for (const auto &p : g_meta)
            {
                bool compared = false;
                for (const Value &v : values) compared = compared || v.key == p.first;
                if (!compared) other.emplace_back(p.first, Cut(p.second));
            }
            out += "  \"meta_not_checked\": " + JsonPairs(other, "  ") + ",\n";
            out += "  \"not_checked\": \"the run's start (save 0) is taken as the demo has it; META's other keys as listed\",\n";
#ifdef REWIND_HINDSIGHT
            if (Export::Active()) out += "  \"hindsight\": " + Export::ReportJson() + ",\n";
#endif
            out += "  \"recorded_with\": " + JsonPairs(g_head, "  ") + ",\n";
            PairList ours = Input::Head();
            out += "  \"verified_with\": " + JsonPairs(ours, "  ") + "\n";
            out += "}\n";
            (void)differ;
            return out;
        }

        // The check over: the report written; from the command line, the game ends there.
        static void Finish(int code, const std::string &why, const std::vector<Value> &values = std::vector<Value>(), size_t hashes = 0,
                           size_t hashesTotal = 0, int markers = 0, int lines = 0, bool reachedEnd = false)
        {
            // (An export with the check: the run into FTL Hindsight's database if the demo is verified. If it isn't,
            // only at the player's word: the command line's -hindsight-force, or the notice's FORCE EXPORT, which the
            // export holds the run for.)
            bool exportFailed = false, exportForced = false;
#ifdef REWIND_HINDSIGHT
            if (Export::Active())
            {
                const bool force = code == 1 && g_fromCommandLine && Options().hindsightForce;
                if (code == 0 || force) Export::Write(force);
                else if (code == 1 && !g_fromCommandLine) Export::Hold();
                else Export::Discard();
                exportFailed = code == 0 && !Export::Written();
                exportForced = force && Export::Written();
            }
#endif
            std::string report = Report(code, why, values, hashes, hashesTotal, markers, lines, reachedEnd);
            bool written = WriteText(g_report, report);
            g_code = code;
            g_state = State::Done;
            Log("Verify: %s; the report %s %s", g_summary.c_str(), written ? "is in" : "can't be written to", g_report.c_str());
            if (!written && code != 2) g_code = 2;
            // (The browser's VERIFY: a report folder too, as an out-of-step watch writes one (the demo, the log so far,
            // this report), for a demo not verified or not checkable; with the option "verify_report" for every demo.)
            g_reportFolder.clear();
            if (!g_fromCommandLine && written && (code == 1 || code == 2 || g_anyway || (code == 0 && Setting("verify_report") == "on")))
                g_reportFolder = Player::WriteVerifyReport(g_demo, g_report, g_summary);
            if (!g_fromCommandLine) return;
            // (The command line's game: no save, no profile, no settings written; its own folder removed.)
            std::string folder = Options().folder;
            if (!folder.empty()) Files::RemoveTree(folder);   // (a link in it is removed, never entered)
            // (Verified, the export's write failed: 4. Not verified, its run exported by -hindsight-force: 5.)
            const int exitCode = exportFailed && g_code == 0 ? 4 : exportForced && g_code == 1 ? 5 : g_code;
            Log("Verify: the game ends (exit code %d)", exitCode);
#ifdef _WIN32
            TerminateProcess(GetCurrentProcess(), (UINT)exitCode);
#else
            std::fflush(nullptr);
            std::_Exit(exitCode);
#endif
        }

        // The run once more from the demo's start, what was found so far put aside: the playback takes the demo's
        // player to have had other ships unlocked (Input::OtherUnlocks; a demo of before 0.69 doesn't say), or
        // FTL's low-end mode on (one of before 0.70).
        static void Again()
        {
            Log("Verify: the demo is played again from its start (%u problems of the run before put aside)", (unsigned)g_found.size());
            g_found.clear();
            g_savesChecked = g_savesDiffering = 0;
            g_firstLevel = g_firstVisited = -1;
            g_progressShown = 0;
            g_againShip = Input::TrialShip();
            g_againLowEnd = g_againShip.empty() && Input::LowEndChanged() && Input::LowEnd();
            g_againSide = g_againShip.empty() && !g_againLowEnd && Input::SideChanged();
            const bool other = !g_againShip.empty() || g_againLowEnd || g_againSide;
            g_againLog = !other && Input::ByLogChanged() && Input::ByLog();
            g_againText = !other && !g_againLog && Input::TextSizeChanged() ? Input::TrialTextSize() : std::string();
            std::remove(Input::PlaybackSaveFile().c_str());   // (the game's own saves from the start again)
#ifdef REWIND_HINDSIGHT
            Export::Again();
#endif
            Player::VerifyAgain();
        }

        // The replay's state differs from the recording's at this tick. A demo of before 0.69 may differ for the ship
        // its player hadn't unlocked: then the demo is replayed from its start with that ship locked. Otherwise it
        // is a finding, and the replay goes on: out of step until the demo's next save is loaded (Input's Load takes
        // the demo's there, not the game's own), then checked again, so the report lists every stretch that differs.
        void OutOfStep(uint32_t tick)
        {
            if (g_state != State::Running) return;
            // (Under other rules nothing is tried again: the rules are why.)
            if (!g_anyway && Input::OtherUnlocks(tick))
            {
                Again();
                return;
            }
            Problem(tick, "out_of_step", "the game's state differs from the recording's state hash");
        }

        // One of the demo's saves is loaded while the replay was out of step: in step again from here.
        void InStepAgain(uint32_t tick)
        {
            if (g_state != State::Running) return;
            for (size_t i = g_found.size(); i-- > 0;)
            {
                if (g_found[i].kind != "out_of_step") continue;
                if (!g_found[i].until) g_found[i].until = tick;
                break;
            }
            Log("Verify: in step again at tick %u, with the demo's save there", tick);
        }

        void Ended(bool cancelled)
        {
            if (g_state != State::Running) return;
            if (cancelled)
            {
                g_state = State::Done;
                g_code = 3;
                g_summary = "Stopped: the demo wasn't checked.";
                Log("Verify: stopped at tick %u", Input::RunTick());
#ifdef REWIND_HINDSIGHT
                Export::Discard();
#endif
                Player::StopVerifying();
                return;
            }
            size_t hashes = 0, total = 0;
            Input::SyncCounts(hashes, total);
            const bool reachedEnd = Input::PlaybackEnded();
            std::vector<Value> values;
            int markers = 0, lines = 0;
            bool outOfStep = false, outAtEnd = false;
            uint32_t lastOut = 0;
            for (const Found &f : g_found)
            {
                if (f.kind != "out_of_step") continue;
                outOfStep = true;
                outAtEnd = !f.until;   // (the last stretch: never back in step)
                lastOut = f.tick;
            }
            // Every check runs, out of step or not, so that the report lists all that differs: META's end where the
            // replay is in step at its end (out of step there, the end's values would only follow from it), the
            // markers and the log but where a stretch was out of step (they follow from it there).
            if (reachedEnd)
            {
                if (!outAtEnd)
                {
                    CompareMeta(values);
                    for (const Value &v : values)
                    {
                        if (!v.ok) Problem(Input::RunTick(), "meta", "META's " + v.key + " is \"" + Cut(v.claimed).substr(0, 60) + "\", the replay's \"" +
                                                                       Cut(v.replayed).substr(0, 60) + "\"");
                    }
                }
                else Problem(Input::RunTick(), "meta", "META's end not compared: the replay was out of step from tick " + std::to_string(lastOut) + " to its end");
                // (A fragment, REWIND's or a clip: its time line and log are cut from its demo's, for watching it, and
                // it has no pause counts of its own: its state hashes, saves and META's other keys are what it claims.)
                if (Find(g_meta, "result") != "fragment")
                {
                    const size_t before = g_found.size();
                    CompareIndex(markers, lines);
                    // (Out of step: what the stretches put there differs because of them.)
                    std::vector<Found> kept(g_found.begin(), g_found.begin() + (long)before);
                    size_t dropped = 0;
                    for (size_t i = before; i < g_found.size(); ++i)
                    {
                        bool inStretch = false;
                        for (size_t j = 0; j < before; ++j)
                        {
                            const Found &o = g_found[j];
                            if (o.kind == "out_of_step" && o.tick <= g_found[i].tick && (!o.until || g_found[i].tick < o.until)) inStretch = true;
                        }
                        if (inStretch) ++dropped;
                        else kept.push_back(g_found[i]);
                    }
                    if (dropped) Log("Verify: %u marker or log differences left out: inside a stretch out of step", (unsigned)dropped);
                    g_found.swap(kept);
                }
                // (The state hashes' count: not after a stretch out of step, whose hashes weren't checked.)
                if (!outOfStep && total == 0 && Input::RunTick() > 1200) Problem(0, "sync", "the demo holds no state hashes");
                else if (!outOfStep && hashes + 1 < total)
                {
                    // (A recording's are all at ticks its replay reaches: one past the end at most.)
                    Problem(0, "sync", std::to_string(total - hashes) + " of the demo's " + std::to_string(total) +
                                           " state hashes are at ticks the replay never checked");
                }
                else if (!outOfStep && hashes < total)
                    Log("Verify: %u of the demo's %u state hashes were at ticks the replay didn't check", (unsigned)(total - hashes), (unsigned)total);
            }
            else Problem(Input::RunTick(), "end", "the replay stopped before the demo's end");
            // In step to the end, but a marker or a log entry differs: a demo of before 0.69 may differ there for the
            // ship its player hadn't unlocked (the event's text, with no state hash while its box was open). Then it
            // is replayed from its start with that ship locked, and what that run finds is the finding.
            uint32_t differs = Input::NO_ACTION;
            for (const Found &f : g_found)
            {
                if (!outOfStep && (f.kind == "index" || f.kind == "log")) differs = std::min(differs, f.tick);
            }
            if (differs != Input::NO_ACTION && Input::OtherUnlocks(differs))
            {
                Again();
                return;
            }
            Finish(g_found.empty() ? 0 : 1, std::string(), values, hashes, total, markers, lines, reachedEnd);
            if (!g_fromCommandLine) Player::StopVerifying();
        }

        // Before the playback: the file, its HEAD and META, whether this game plays it.
        static bool Begin(const std::string &demo, const std::string &report, bool fromCommandLine)
        {
            g_demo = demo;
            g_report = report;
            g_fromCommandLine = fromCommandLine;
            g_head.clear();
            g_meta.clear();
            g_found.clear();
            g_savesChecked = g_savesDiffering = 0;
            g_firstLevel = g_firstVisited = -1;
            g_started = RealMs();
            g_progressShown = 0;
            g_againShip.clear();
            g_againText.clear();
            g_againLowEnd = g_againSide = g_againLog = false;
            g_summary.clear();
            g_state = State::Running;
            Log("Verify: %s, the report to %s", demo.c_str(), report.c_str());
            std::vector<Demo::Chunk> chunks;
            bool complete = false;
            std::string error;
            if (demo.empty() || !Files::Exists(demo))
            {
                Finish(2, "the demo isn't there (" + demo + ")");
                return false;
            }
            if (!Demo::Read(demo, chunks, complete, error) && chunks.empty())
            {
                Finish(2, "it isn't a demo that can be read (" + error + ")");
                return false;
            }
            // HEAD and META once each, each key once: a reader that takes the last of two (the demo site did, the
            // browser's list does for chunks) would show what this check never compared.
            int heads = 0, metas = 0;
            std::string twice;
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag != "HEAD" && chunk.tag != "META") continue;
                PairList pairs;
                bool read = Demo::ParsePairs(chunk.data, pairs);
                int &count = chunk.tag == "HEAD" ? heads : metas;
                if (!read || ++count > 1) twice = !read ? chunk.tag + " can't be read" : "it has " + chunk.tag + " twice";
                std::set<std::string> keys;
                for (const auto &p : pairs)
                {
                    if (!keys.insert(p.first).second && twice.empty()) twice = chunk.tag + " gives \"" + p.first.substr(0, 40) + "\" twice";
                }
                if (count == 1) (chunk.tag == "HEAD" ? g_head : g_meta) = pairs;
            }
            if (!complete)
            {
                // (A demo the checksums don't hold for was changed after it was written, and not sealed again: an edit.)
                Problem(0, "damaged", "the file isn't a finished demo, or was changed after it was written: " + error);
                Finish(1, std::string());
                return false;
            }
            if (!twice.empty())
            {
                Problem(0, "meta", "the file isn't as FTL: Rewind writes demos: " + twice);
                Finish(1, std::string());
                return false;
            }
            PairList ours = Input::Head();
            const bool sameRules = Input::SameRules(g_head, ours);
            if (sameRules) g_anyway = false;   // (nothing to waive)
            if (g_anyway) Log("Verify: checked under other rules (%s) than the demo's (%s)", Input::Rules(ours).c_str(), Input::Rules(g_head).c_str());
            if (!sameRules && !g_anyway)
            {
                Finish(2, "it was recorded with another game (" + Find(g_head, "game") + ", " + Input::Rules(g_head) +
                              "; this game plays by " + Input::Rules(ours) + ")");
                return false;
            }
            if (!Input::PlaysVersion(Find(g_head, "rewind")))
            {
                Finish(2, "it was recorded with FTL: Rewind " + Find(g_head, "rewind") + "; this is " + VERSION +
                              ", which plays demos of 0.6 and later");
                return false;
            }
#ifdef REWIND_HINDSIGHT
            if (fromCommandLine && !Options().hindsight.empty())
            {
                std::string problem;
                if (!Export::Prepare(demo, Options().hindsight, problem))
                {
                    Finish(2, "the run can't be exported to FTL Hindsight: " + problem);
                    return false;
                }
            }
#endif
            std::remove(Input::PlaybackSaveFile().c_str());   // (a save there is the game's own from now on)
            if (!Player::OpenToVerify(demo))
            {
                Finish(2, "its playback didn't start (the log says why)");
                return false;
            }
            // (A run is as long as its META says, give or take the ticks around its end: input far beyond it is a
            // check that would run for ever.)
            const uint32_t claimed = (uint32_t)std::strtoul(Find(g_meta, "ticks").c_str(), nullptr, 10);
            if (Input::PlaybackLength() > claimed + 36000 && Input::PlaybackLength() > 2 * (claimed + 600))
            {
                Problem(0, "meta", "its input runs to tick " + std::to_string(Input::PlaybackLength()) + ", META's ticks say " + std::to_string(claimed));
                Ended(false);
                return false;
            }
            return true;
        }

        bool Start(const std::string &demo, bool anyway)
        {
            if (g_state == State::Running || g_state == State::Waiting) return false;
            g_code = -1;
            g_anyway = anyway;
            if (Begin(demo, ReportPath(demo), false)) return true;
            AfterLeft();   // (not started: its notice at once)
            return false;
        }

        // The command line's game closing with its check not over (nothing of Rewind's closes it: whatever did, the
        // demo isn't verified, and the exit code says so).
        void GameClosed()
        {
            if (!g_fromCommandLine || g_state != State::Running) return;
            Problem(Input::RunTick(), "closed", "the game closed while the demo was checked");
#ifdef REWIND_HINDSIGHT
            Export::Discard();   // (not a run played through: none to export, forced or not)
#endif
            Finish(1, std::string());
        }

        void AfterTick()
        {
            if (!CommandLine()) return;
            if (g_state == State::Idle) g_state = State::Waiting;
            if (g_state == State::Running)
            {
                // (Six hours: a run of 100 hours replays in under one.)
                if (RealMs() - g_started > 6.0 * 3600 * 1000)
                {
                    Problem(Input::RunTick(), "time", "the check took more than six hours");
                    Finish(1, std::string());
                    return;
                }
                // (A line in the log every tenth of the way.)
                uint32_t length = Input::PlaybackLength();
                unsigned tenth = length ? (unsigned)(10ull * Input::RunTick() / length) : 0;
                if (tenth > g_progressShown && tenth < 10)
                {
                    g_progressShown = tenth;
                    Log("Verify: %u0%% (tick %u of %u, %.0f s)", tenth, Input::RunTick(), length, (RealMs() - g_started) / 1000.0);
                }
                return;
            }
            if (g_state != State::Waiting) return;
            // At the main menu, a moment after it opened (FTL's start-up done), nothing playing.
            CApp *app = G_->GetCApp();
            if (!app || !app->menu.bOpen || app->menu.shipBuilder.bOpen || Input::GetMode() != Input::Mode::Off)
            {
                g_menuTicks = 0;
                return;
            }
            if (++g_menuTicks < 30) return;
            Begin(Options().demo, Options().report, true);
        }

        std::string ProgressText(float &done)
        {
            uint32_t length = Input::PlaybackLength(), now = Input::RunTick();
            done = length ? std::min(1.f, (float)now / (float)length) : 0.f;
            if (g_state != State::Running) return "Done.";
            // (Played again from the start: said, as the bar begins anew.)
            const std::string again = !g_againShip.empty() ? ", again from the start with the " + g_againShip + " locked"
                                      : g_againLowEnd ? std::string(", again from the start with dynamic backgrounds off")
                                      : g_againSide ? std::string(", again from the start with another beam side")
                                      : g_againLog ? std::string(", again from the start with the event choices of its log")
                                      : !g_againText.empty() ? ", again from the start with the event text size " + g_againText : std::string();
#ifdef REWIND_HINDSIGHT
            if (Export::Active()) return "Checked " + Clock(now) + " of " + Clock(length) + again + "." + Export::Progress();
#endif
            return "Checked " + Clock(now) + " of " + Clock(length) + (again.empty() ? ", every state hash." : again + ".");
        }

        std::string Title()
        {
#ifdef REWIND_HINDSIGHT
            if (Export::Active()) return "EXPORTING TO FTL HINDSIGHT";
#endif
            return "VERIFYING";
        }

        std::string StopHint()
        {
            // (Why it goes again: a demo of before 0.69 doesn't say which ships its player had.)
            const std::string why = !g_againShip.empty() ? "Its run unlocks the " + g_againShip + ", and this demo (recorded before 0.69) doesn't say "
                                                           "whether its player had it. "
                                    : g_againLowEnd ? std::string("This demo (recorded before 0.70) doesn't say whether FTL's dynamic backgrounds were "
                                                                  "off, which changed a run then. ")
                                    : g_againSide ? std::string("This fragment (of a demo recorded before 0.70) doesn't say which side FTL's "
                                                                "next beam came from at its start. ")
                                    : g_againLog || !g_againText.empty()
                                        ? std::string("This demo (recorded before 0.71) doesn't say FTL's event text size, which decides where "
                                                      "an event's choices sit. ")
                                        : std::string();
#ifdef REWIND_HINDSIGHT
            if (Export::Active()) return why + "Escape stops it: nothing is written then.";
#endif
            return why + "Escape stops the check.";
        }

        void AfterLeft()
        {
            if (g_fromCommandLine || g_code < 0) return;
            const int code = g_code;
            g_code = -1;
            g_state = State::Idle;
            std::string file = g_report.substr(g_report.find_last_of("/\\") + 1);
            const char *title = code == 0 && g_anyway ? "IN STEP, OTHER RULES" : code == 0 ? "VERIFIED" : code == 1 ? "NOT VERIFIED"
                              : code == 2 ? "NOT CHECKED" : "VERIFY";
            std::string text = g_summary + (code <= 2 ? ". The report is beside the demo: " + file : std::string());
            const std::string folder = g_reportFolder;
            g_reportFolder.clear();
#ifdef REWIND_HINDSIGHT
            if (Export::AfterLeft(code, g_summary, folder)) return;   // (the export's notice: written, or why not)
#endif
            if (!folder.empty()) text += ". A report folder is ready too: REPORT shows it.";
            Log("Verify: the notice %s: %s", title, text.c_str());
            if (folder.empty()) Windows::ShowNotice(title, text, {"OK"});
            else Windows::ShowNotice(title, text, {"REPORT", "OK"}, [folder](int button) { if (button == 0) Files::Explore(folder); });
        }
    }
}

// A game that verifies a demo from the command line runs in a window, whatever the player's settings.ini says: full
// screen would take their screen from the game they play. It is silent too, its main menu as well: no music or sound
// over the game they play. (Never saved: Settings::SaveSettings's hook.)
HOOK_STATIC_PRIORITY(Settings, LoadSettings, -9100, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::LoadSettings -> Begin (RewindVerify.cpp)\n")
    super();
    if (!Rewind::Verify::CommandLine()) return;
    SettingValues *settings = G_->GetSettings();
    if (settings->fullscreen || settings->currentFullscreen)
        Rewind::Log("Verify: the game runs in a window (settings.ini's full screen, %d, is the player's)", settings->fullscreen);
    settings->fullscreen = settings->currentFullscreen = settings->lastFullscreen = 0;
    Rewind::Log("Verify: the game is silent (settings.ini's volumes, sound %d and music %d, are the player's)", settings->sound,
                settings->music);
    settings->sound = settings->music = 0;
    if (SoundControl *sound = G_->GetSoundControl())
    {
        sound->SetSoundVolume(0.f);
        sound->SetMusicVolume(0.f);
    }
}

// A game that verifies a demo from the command line never waits for a player: should FTL find no language in its
// settings (settings.ini missing, or caught half written by another game), it would open its language chooser and
// wait there. The main menu opens instead, in the language the game has.
HOOK_METHOD_PRIORITY(LanguageChooser, Open, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> LanguageChooser::Open -> Begin (RewindVerify.cpp)\n")
    if (!Rewind::Verify::CommandLine())
    {
        super();
        return;
    }
    Rewind::Log("Verify: FTL's language chooser skipped (no language in its settings): the main menu");
    G_->GetCApp()->menu.Open();
}
