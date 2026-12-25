#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <initializer_list>
#include <map>
#include <sstream>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

// Input recording and playback at the level of CApp's input handlers. FTL's dispatcher (CEvent::OnEvent) turns the
// platform's events into calls of these handlers, asking the live mouse for its buttons on the way, so the handlers'
// arguments are what a recording must hold. Every event is stamped with the ticks run before it; playback calls the
// same handlers with the same arguments before the same tick. What the game polls besides (Shift and Ctrl) is
// recorded where it changes; the game's clock (time_now) runs on ticks.
//
// The text file: "<tick> <event> <arguments>" per line. Mouse positions are game coordinates (1280 x 720),
// whatever the window's size was; the middle button's position is never used and stays as it came.
namespace Rewind
{
    namespace Input
    {
        enum Kind
        {
            KEY_DOWN, KEY_UP, MOUSE_MOVE, L_DOWN, L_UP, R_DOWN, R_UP, M_DOWN, M_UP, WHEEL, TEXT_INPUT, TEXT_EVENT,
            FOCUS, BLUR, MODIFIERS, SEED, HANGAR, START_RUN, END, OPTIONS, HOTKEY, LOAD, LEAVE, SCROLL, FOCUS_PAUSE,
            CONSOLE, FREEZE, CHOICE, KIND_COUNT
        };
        static const char *const KIND_NAMES[KIND_COUNT] = {
            "KD", "KU", "MM", "LD", "LU", "RD", "RU", "MD", "MU", "WH", "TI", "TE",
            "FO", "BL", "MOD", "SEED", "HANGAR", "START", "END", "OPT", "HK", "LOAD", "LEAVE", "SCROLL", "FPAUSE", "CON", "FRZ", "CH"};

        // The options that change how a run plays, kept with the recording ("OPT <difficulty> <advanced edition>
        // <dialog keys> <language> <event text size> <choices said>", "HK <list> <index> <key>" per hotkey, "CON
        // <console>") and in force while it plays: the hangar starts from the difficulty and Advanced Edition, the
        // dialog keys decide what a number key does to an event, the recorded keys mean what the hotkeys say, the
        // language decides the texts' widths and the event text size the event box's lines, so where things are,
        // and FTL's debug console (closed: CON 0) decides what its key does. The player's own come back when the
        // playback stops. (The last two since 0.71. "Choices said" 1: from here on the recording says each event
        // choice its player took, CH.)
        static const char *const LANGUAGES[] = {"en", "de", "es", "fr", "it", "pl", "pt", "ru", "ja", "zh-Hans"};
        struct Options
        {
            bool kept = false;
            int difficulty = 0;
            bool advanced = false;
            int dialogKeys = 0;
            std::array<std::vector<HotkeyDesc>, 4> hotkeys;
            std::string language;
            int textSize = 0;
            bool textKept = false;       // (the game had its event box then)
            // (What the options screen sets besides, which a demo's clicks there change as they play: no part of how
            // the run plays, but the watching player's own again once the demo is over.)
            int sound = 0, music = 0;
            bool altPause = false, touchAutoPause = false, achPopups = false, frameLimit = false, showPaths = false,
                 colorblind = false, vsync = false, lowend = false;
        };
        static Options g_players;
        // REWIND's play: what the player set in FTL's options while playing on is their own (their keys, how they
        // answer an event, the volumes): kept when the demo is over, and written to their settings then.
        static bool g_ownChanged = false;

        // FTL's language for its texts and their fonts, as its options' language choice sets it (settings.ini's stays
        // the player's): CApp::OnLanguageChange labels the menus, the HUD and the rest anew.
        static void SwitchLanguage(const std::string &language)
        {
            TextLibrary *library = G_->GetTextLibrary();
            CApp *app = G_->GetCApp();
            if (!library || !app || library->currentLanguage == language) return;
            Log("Input: the language is now %s (it was %s)", language.c_str(), library->currentLanguage.c_str());
            Tick::ForgetTextSizes();   // (those remembered through an unseen seek were the other language's font's)
            library->currentLanguage = language;
            app->OnLanguageChange();
        }

        static std::string CurrentLanguage()
        {
            TextLibrary *library = G_->GetTextLibrary();
            return library ? library->currentLanguage : std::string();
        }

        // FTL's event box (the one CommandGui keeps for all its runs).
        static ChoiceBox *EventBox()
        {
            CApp *app = G_->GetCApp();
            return app && app->gui ? &app->gui->choiceBox : nullptr;
        }

        struct Event
        {
            uint32_t tick;
            int kind;
            int args[7];
            int count;
        };

        static Mode g_mode = Mode::Off;
        // The world (and its game over screen) is a watched demo's, from its playback's start to the next recording: what
        // FTL saves of it isn't the player's (CApp::OnRequestExit's ScoreKeeper::Save, below).
        static bool g_worldFromPlayback = false;
        static uint32_t g_origin = 0;            // Tick::Count() when the recording (playback) began
        static std::vector<Event> g_events;
        static size_t g_next = 0;                // playback: the next event due
        typedef std::vector<std::pair<std::string, std::string>> PairList;
        static std::string g_path;
        static std::string g_written;            // the demo the last recording was written to (named for its META)
        static bool g_name = false;              // the recording is named for its META when written (StartRecording)
        static bool g_ended = false;
        static bool g_skipped = false;           // playback: the rest of the input left out (a seek leaves the run)
        static bool g_frozen = false;            // an idle stretch frozen (FREEZE): the game's loop stands still
        static bool g_clockStarted = false;
        static int g_dispatchDepth = 0;          // in CEvent::OnEvent: the player's input
        static int g_injectedDepth = 0;          // in Rewind's own calls of the handlers (a playback's)
        static int g_playedDepth = 0;            // in the playback's: the demo's own input
        static int g_handlerDepth = 0;           // in one of the input handlers
        static int g_focusCheckDepth = 0;        // in CApp::GenInputEvents, which checks the window's focus
        static bool g_shift = false;             // the modifiers as last seen (recorded, played)
        static bool g_ctrl = false;
        static int g_lastX = 0;
        static int g_lastY = 0;
        static uint32_t g_handled = 0;

        // A recording into a demo (a path ending in ".dem"; others get the text format): its journal, how
        // much of it is written, and the state hashes (taken every SYNC_EVERY ticks; in a playback, the demo's, checked).
        static const uint32_t SYNC_EVERY = 120;
        static const uint32_t FREEZE_RUNNING = 3600;   // ticks idle while running before the stretch is frozen (a minute)
        static const uint32_t JOURNAL_EVERY = 600;   // ticks between the journal's chunks: what a crash can lose
        static bool g_demo = false;
        static Demo::Journal g_journal;
        static size_t g_journaledEvents = 0;
        static std::vector<std::pair<uint32_t, uint64_t>> g_sync;
        static size_t g_journaledSync = 0;
        static uint32_t g_journaledAt = 0;
        // The run's last save (FTL's own, or the one a session loaded), which a crash leaves for Continue, and the note
        // beside the journal that says so (NoteJournal), so the next start goes on with the demo (RecoverJournal).
        static std::string g_lastSaveCrc;
        static bool g_closingSave = false;          // (that save was made as the game closed)
        static std::string g_over;                  // the run is over (NoteRunOver): its result, victory or defeat
        static void NoteJournal();
        static void DropNote();

        // Real time the recorded run has no ticks for yet (NoteLost), in ticks.
        static const uint32_t LOST_LEAST = 60;   // a second of it goes into the demo at once, less waits for more
        static uint32_t g_lost = 0;

        // REWIND: a playback taken over at the branch tick; the player's input since (TakeOver).
        static bool g_takenOver = false;
        static uint32_t g_branchTick = 0;
        // A fragment watched: where the player took over (its META fragment_branch), the watch's start; the demo's input
        // before it (from the checkpoint the fragment's save is) runs unseen. 0: the run's start.
        static uint32_t g_startsAt = 0;
        static std::vector<std::pair<uint32_t, std::string>> g_takenNotes;   // REWIND's play's notes (F11): the fragment's
        static bool g_takenSpeed = false;            // REWIND's play used the speed keys: the fragment's META says so
        static size_t g_branchEvent = 0;             // the demo's first event not played
        static std::vector<Event> g_taken;           // the player's, ticks as the demo's
        static std::vector<std::pair<uint32_t, uint64_t>> g_takenSync;

        static size_t g_syncNext = 0;
        static size_t g_syncChecked = 0;             // (a playback's hashes compared so far)
        static bool g_desynced = false;
        static uint32_t g_seed = 0;
        static std::string g_startUtc;
        static std::vector<std::pair<std::string, std::string>> g_meta;   // what the recorder adds to META

        // Continue: a recording holds each save it loaded (INIT chunks, in order), a LOAD event names one by its index;
        // the sessions a run was played in are the times its recording began or resumed.
        static int g_saveCount = 0;
        static int g_sessions = 0;
        static std::vector<std::string> g_saves;     // a playback's: the demo's saves
        static std::string g_lastSave;               // a recording's: its last save (the next one's dictionary)
        static uint32_t g_loadSeed = 0;              // a playback's: the seed of the LOAD under way
        // A LOAD's third number (since issue #31's fix): 1 where the load is Rewind's own (a checkpoint, a new run's
        // start), whose quests keep their events (RewindQuests.cpp). A demo of before has two: its quests are made
        // anew at every load, and its playback's saves get no quests' block (they are compared with the demo's).
        // The number's bits: 1, Rewind's own; 2, the recording's saves have the block of what FTL's save leaves out, and
        // a load of Rewind's own keeps that too (RewindUnsaved.cpp).
        static const int LOAD_OWN = 1, LOAD_UNSAVED = 2;
        static bool g_loadKeep = false;              // a playback's: the LOAD under way is Rewind's own
        static bool g_questsKept = false;            // a playback's demo says it of its loads
        static bool g_unsavedKept = false;           // ...and has the block of what FTL's save leaves out
        static bool g_demoPlayed = false;            // a playback's: of a demo file (not a test's text recording)
        static int g_lastLoaded = -1;                // a playback being verified: the last save it loaded
        static bool g_keepSave = false;              // a playback after LEAVE 2: its game's own last save, which its Continue loads
        static std::string g_keptSave;
        static bool g_timerAtStart = false;           // a playback's demo began with its run's time (META timer_start 0)
        static int g_loadIndex = 0;                  // and its save
        // The profile's unlocked ships (below, before BeforeLoad), which a run must not play by: FTL's line for an
        // unlock, to take off the event's text again; a playback's table, and what it has learned of a demo of
        // before 0.69.
        static const int SHIPS = 12, LAYOUTS = 3;
        static bool g_unlockLine = false;            // FTL is adding an unlock's line to the event's text (UnlockAsked)
        static int64_t g_playersShips = -1;          // the watching player's own table, for when the playback stops
        static Unlocks g_unlocks;
        static bool g_boxOpen = false;               // the event box as the last tick left it (an unlock's place: its opening)
        static const void *g_boxEvent = nullptr;
        // (A playback's demo may have been recorded in FTL's low-end mode as it played before 0.70: one of before
        // then, or a fragment, whose demo's part may be as old.)
        static bool g_lowEndMayBe = false;
        // (A playback's demo was recorded before 0.70, when FTL's own counters (CarryOver::FreshCounters) went on
        // through a run's Continues in one game: its playback starts them again only where the recording's game was
        // started again, the Continue after it was closed.)
        static bool g_countersWentOn = false;
        static bool g_gameClosed = false;            // a playback: the recording's game was closed (LEAVE, a quit); a new FTL's Continue follows
        static bool g_directLoad = false;            // a playback: the next load is out of line (a seek's, a retry's: RestartPlaybackAt)
        // (Such a demo's counters where a load in line found them, by the load's save: a load of it out of line gets
        // them back. Known: they are the recording's, counted in line from where its game was started.)
        static std::map<int, std::pair<int, int>> g_countersAt;
        static bool g_countersKnown = false;
        static bool g_lowEndChanged = false;         // (OtherUnlocks last took the demo so, or took that back)
        // FTL's counters at a cut's start. A fragment or a clip begins at a save of its demo, and where that demo is
        // one of before 0.70 the recording's counters stood there wherever its game had counted them to: the cut
        // says so (META counters "<beam side> <space id> <until>": at its first load; its loads up to the tick
        // `until` go on counting as that demo's did, later ones, the player's own after REWIND, start again).
        // A cut that doesn't say (made before 0.70, or "? ?": its game hadn't come there in line): the playback
        // begins as a new FTL does, and where it differs after a beam was fired the other three sides are tried
        // (OtherUnlocks), each from the demo's save again.
        static uint32_t g_countersUntil = 0;         // (a demo that went on counting: for its loads up to this tick)
        static bool g_cut = false;                   // the playback's demo is a fragment or a clip
        static bool g_countersGiven = false;         // ... and says its counters at its first load:
        static std::pair<int, int> g_countersFirst;
        static std::map<int, std::pair<int, int>> g_countersSet;   // the counters each load of this playback got (by its save)
        static int g_guessAt = -1;                   // the load whose beam side was a guess, the game played on from it
        static bool g_beamFired = false;             // ... and a beam was fired since
        static int g_lastSide = 0;
        static bool g_sideChanged = false;           // (OtherUnlocks last took another side there)
        static std::string g_lastFragment;           // the fragment or clip last written (WritePart)
        // The event text size. FTL keeps it in its event box (ChoiceBox::fontSize: 12 as the game starts; its hotkeys
        // step it, and the box bounds it to 9..13 when it shows, so four sizes show: 9, 10, 12, 13), from run to run
        // until the game is closed; no save has it. The box's lines are as high as it says, so it decides where the
        // choices sit and what a click on one lands on. A recording says it with its options (OPT's fifth value: at
        // a session's start and wherever it changed) and a playback has it so. A demo of before 0.71 doesn't say
        // it, and its player may have changed it before the recording began. Its first session starts with FTL's
        // own, as one after a crash does (a new FTL for sure); a later one with the size the playback has (FTL kept
        // it if the player went by the main menu, and such a demo has played so since it was recorded). Where the
        // playback then takes an event's choice otherwise than the demo's log has it and goes out of step, the
        // other sizes are tried from that session's start (OtherUnlocks). A load in line of such a demo notes the
        // size the game has there, for a load of it out of line (a seek's).
        static const int TEXT_SIZES[5] = {0, 13, 10, 9, 12};   // (by a guess's number; 0: as above, no size of its own)
        static const int TEXT_OWN = 12;                         // FTL's own, as the game starts
        static long g_loadEvent = -1;                // a playback's LOAD under way: its event
        static bool g_textChanged = false;           // (OtherUnlocks last took another size there)
        static std::map<int, int> g_textAt;          // such a demo's size where a load in line found it, by the load's save
        // The event choices. A recording says each one as FTL takes it (CH <choice>, in the tick of the click or key
        // that took it), and a playback takes that one in that tick: what its own clicks and keys select in the
        // event box counts for nothing from where the recording says so (OPT's sixth value; g_saidFrom). So where
        // the choices sit (the text size, a font, a text's length) is no part of how the run plays. A demo of
        // before 0.71 has its choices in its log only (LOGS: the tick after, the choice's number from 1): there the
        // playback's own input decides as it always did, and where it then differs the log's are taken
        // (Unlocks::byLog), up to the log's last choice.
        static uint32_t g_saidFrom = NO_ACTION;      // a playback: the first tick its demo says its choices from
        static int g_choiceSaid = -1;                // the choice the demo says for the tick g_choiceTick
        static uint32_t g_choiceTick = NO_ACTION;
        static std::vector<std::pair<uint32_t, int>> g_logChoices;   // a demo's log's choices: (the tick taken, the choice)
        static bool g_byLogChanged = false;          // (OtherUnlocks last took the log's, or took that back)
        static unsigned g_overruled = 0;             // choices the playback's own input would have taken otherwise
        static uint32_t g_overruledFirst = NO_ACTION;

        Mode GetMode() { return g_mode; }
        bool WorldFromPlayback() { return g_worldFromPlayback; }
        uint32_t Handled() { return g_handled; }
        uint32_t RunTick() { return Tick::Count() - g_origin; }
        bool PlaybackEnded() { return g_mode == Mode::Play && g_ended && !g_takenOver; }
        bool Frozen() { return g_frozen; }
        uint32_t NextEventTick() { return g_mode == Mode::Play && g_next < g_events.size() ? g_events[g_next].tick : NO_ACTION; }
        uint32_t PlaybackLength() { return g_events.empty() ? 0 : g_events.back().tick; }
        bool ClockStarted() { return g_clockStarted; }

        static void Add(int kind, std::initializer_list<int> args)
        {
            Event event{RunTick(), kind, {0}, 0};
            for (int arg : args)
            {
                if (event.count < 7) event.args[event.count++] = arg;
            }
            g_events.push_back(event);
        }

        static bool IsAction(int kind)
        {
            return kind == KEY_DOWN || kind == L_DOWN || kind == R_DOWN || kind == M_DOWN || kind == WHEEL || kind == SCROLL || kind == TEXT_INPUT;
        }

        static void Take(int kind, std::initializer_list<int> args);
        static void Apply(const Event &event);
        static bool IsInput(int kind);

        static void Record(int kind, std::initializer_list<int> args)
        {
            // (The player's input ends a frozen idle stretch, AfterTick's: recorded, or played on after REWIND.)
            if (IsInput(kind) && (g_mode == Mode::Record || g_takenOver)) g_frozen = false;
            if (g_mode == Mode::Play && g_takenOver) Take(kind, args);
            if (g_mode != Mode::Record) return;
            Add(kind, args);
            Index::NoteInput();
        }

        uint32_t NextAction(uint32_t tick)
        {
            // (From the next event due: the ones before it are at or before the tick played.)
            for (size_t i = g_next > 0 ? g_next - 1 : 0; i < g_events.size(); ++i)
            {
                if (g_events[i].tick >= tick && IsAction(g_events[i].kind)) return g_events[i].tick;
            }
            return NO_ACTION;
        }

        uint32_t LastAction(uint32_t tick)
        {
            for (size_t i = std::min(g_next + 1, g_events.size()); i-- > 0;)
            {
                if (g_events[i].tick <= tick && IsAction(g_events[i].kind)) return g_events[i].tick;
            }
            return NO_ACTION;
        }

        // ---- The demo's chunks (docs/demo-format.md)

        // INPT: its first event's tick (varint), then per event: the ticks since the event before (varint), the kind
        // (a byte, KIND_NAMES' order), the argument count (varint) and the arguments (zigzag varints). A mouse move's
        // position is its distance from the chunk's move before (from 0, 0), its relative motion the difference from
        // that distance: mostly small, mostly zero.
        static std::string EncodeEvents(size_t from, size_t to)
        {
            std::string out;
            uint32_t tick = from < to ? g_events[from].tick : 0;
            Demo::PutVarint(out, tick);
            int x = 0, y = 0;
            for (size_t i = from; i < to; ++i)
            {
                const Event &e = g_events[i];
                Demo::PutVarint(out, e.tick - tick);
                tick = e.tick;
                out += (char)e.kind;
                Demo::PutVarint(out, (uint64_t)e.count);
                bool move = e.kind == MOUSE_MOVE && e.count >= 4;
                for (int k = 0; k < e.count; ++k)
                {
                    int64_t v = e.args[k];
                    if (move && k == 0) v -= x;
                    else if (move && k == 1) v -= y;
                    else if (move && k == 2) v -= e.args[0] - x;
                    else if (move && k == 3) v -= e.args[1] - y;
                    Demo::PutSigned(out, v);
                }
                if (move)
                {
                    x = e.args[0];
                    y = e.args[1];
                }
            }
            return out;
        }

        // A demo's event as the game's handlers can take it: FTL checks none of these itself. (The hangar's events are
        // a test recording's: a demo begins at its run's first beacon, from its save.)
        static const uint32_t MAX_DEMO_TICKS = 100u * 3600u * 60u;
        // (The development build's tests record runs from the hangar on, the hangar's events and its input in the
        // demo: played as they were, in a test's game only.)
        static bool FromTheHangar()
        {
            return false;
        }
        static bool ValidEvent(const Event &e)
        {
            const int *a = e.args;
            auto on = [](int v) { return v == 0 || v == 1; };
            auto close = [](int v) { return v >= -20000 && v <= 20000; };
            switch (e.kind)
            {
            case KEY_DOWN:
            case KEY_UP: return a[0] >= 0 && a[0] <= 322;   // (SDL 1.2's key codes)
            case MOUSE_MOVE: return close(a[0]) && close(a[1]) && close(a[2]) && close(a[3]);
            case L_DOWN:
            case L_UP:
            case R_DOWN:
            case R_UP:
            case M_DOWN:
            case M_UP: return close(a[0]) && close(a[1]);
            case TEXT_INPUT: return a[0] >= 0 && a[0] <= 0x10FFFF && !(a[0] >= 0xD800 && a[0] <= 0xDFFF);
            case TEXT_EVENT: return a[0] >= 0 && a[0] <= 16;
            case OPTIONS:
                return a[0] >= 0 && a[0] <= 2 && on(a[1]) && a[2] >= 0 && a[2] <= 2 && (e.count < 5 || close(a[4])) && (e.count < 6 || on(a[5]));
            case HOTKEY: return a[2] >= -1 && a[2] <= 322;
            case CHOICE: return e.count == 1 && a[0] >= 0 && a[0] < 100;
            case HANGAR:
            case START_RUN: return FromTheHangar();
            default: return true;
            }
        }

        static bool DecodeEvents(const std::string &data, std::vector<Event> &events)
        {
            size_t at = 0;
            uint64_t v;
            if (!Demo::GetVarint(data, at, v)) return data.empty();
            uint32_t tick = (uint32_t)v;
            int x = 0, y = 0;
            while (at < data.size())
            {
                if (events.size() >= 2000000) return false;   // (a real demo has a few hundred thousand)
                Event e{0, 0, {0}, 0};
                uint64_t delta, count;
                if (!Demo::GetVarint(data, at, delta) || at >= data.size()) return false;
                tick += (uint32_t)delta;
                e.tick = tick;
                e.kind = (uint8_t)data[at++];
                if (e.kind >= KIND_COUNT || !Demo::GetVarint(data, at, count) || count > 7) return false;
                // (Ticks go forward, to 100 hours at most: a playback, and a check of one, ends.)
                if (delta > MAX_DEMO_TICKS || tick > MAX_DEMO_TICKS) return false;
                e.count = (int)count;
                for (int k = 0; k < e.count; ++k)
                {
                    int64_t arg;
                    if (!Demo::GetSigned(data, at, arg)) return false;
                    if (arg < INT32_MIN || arg > INT32_MAX) return false;
                    e.args[k] = (int)arg;
                }
                if (!ValidEvent(e)) return false;
                if (e.kind == MOUSE_MOVE && e.count >= 4)
                {
                    int dx = e.args[0], dy = e.args[1];
                    e.args[0] = x + dx;
                    e.args[1] = y + dy;
                    e.args[2] += dx;
                    e.args[3] += dy;
                    x = e.args[0];
                    y = e.args[1];
                }
                events.push_back(e);
            }
            return true;
        }

        // SYNC: the first hash's tick (varint), then per hash: the ticks since the one before (varint) and the hash
        // (u64, little-endian).
        static std::string EncodeSync(size_t from, size_t to)
        {
            std::string out;
            uint32_t tick = from < to ? g_sync[from].first : 0;
            Demo::PutVarint(out, tick);
            for (size_t i = from; i < to; ++i)
            {
                Demo::PutVarint(out, g_sync[i].first - tick);
                tick = g_sync[i].first;
                Demo::PutU32(out, (uint32_t)g_sync[i].second);
                Demo::PutU32(out, (uint32_t)(g_sync[i].second >> 32));
            }
            return out;
        }

        static bool DecodeSync(const std::string &data, std::vector<std::pair<uint32_t, uint64_t>> &sync)
        {
            size_t at = 0;
            uint64_t v;
            if (!Demo::GetVarint(data, at, v)) return data.empty();
            uint32_t tick = (uint32_t)v;
            while (at < data.size())
            {
                uint64_t delta;
                if (sync.size() >= 1000000 || !Demo::GetVarint(data, at, delta) || data.size() - at < 8) return false;
                tick += (uint32_t)delta;
                uint64_t hash = 0;
                for (int i = 7; i >= 0; --i) hash = hash << 8 | (uint8_t)data[at + i];
                at += 8;
                sync.emplace_back(tick, hash);
            }
            return true;
        }

        static std::string UtcNow()
        {
            std::time_t now = Web::Now();   // (the computer's clock; in the web player, the viewer's)
            char text[32];
            std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&now));
            return text;
        }

        std::string Utc() { return UtcNow(); }

        // UtcNow's text back as a time (now, if it isn't one). (Days from the civil date: H. Hinnant's.)
        static std::time_t FromUtc(const std::string &text)
        {
            int y, mo, d, h, mi, s;
            if (std::sscanf(text.c_str(), "%d-%d-%dT%d:%d:%dZ", &y, &mo, &d, &h, &mi, &s) != 6 || mo < 1 || mo > 12)
                return std::time(nullptr);
            y -= mo <= 2;
            long long era = (y >= 0 ? y : y - 399) / 400;
            long long yoe = y - era * 400;
            long long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
            long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
            long long days = era * 146097 + doe - 719468;
            return (std::time_t)(days * 86400 + h * 3600 + mi * 60 + s);
        }

        // A part of a demo's file name: letters, digits and '.', anything else (a space) a '-'; at most `max`
        // characters. A name on every system, and in a link as it is.
        static std::string NamePart(const std::string &text, size_t max)
        {
            std::string part;
            for (char c : text)
            {
                unsigned char u = (unsigned char)c;
                if ((u < 128 && std::isalnum(u)) || c == '.') part += c;
                else if (!part.empty() && part.back() != '-') part += '-';
            }
            if (part.size() > max) part.resize(max);
            while (!part.empty() && (part.back() == '-' || part.back() == '.')) part.pop_back();
            return part;
        }

        std::string DemoFileName(const PairList &meta)
        {
            auto get = [&](const char *key) {
                for (const auto &p : meta)
                {
                    if (p.first == key) return p.second;
                }
                return std::string();
            };
            std::time_t start = FromUtc(get("start"));
            char when[32];
            // (A date no calendar has, a crafted META's: the name without it.)
            const std::tm *local = std::localtime(&start);
            if (!local || !std::strftime(when, sizeof(when), "%Y-%m-%d_%H-%M-%S", local)) std::snprintf(when, sizeof(when), "0000-00-00_00-00-00");
            std::string name = when;
            // (The ship's type, not the name it was given in the hangar: "Kestrel-A".)
            std::string ship = NamePart(Library::ShipType(get("ship")), 32);
            if (!ship.empty()) name += "_" + ship;
            if (get("result") == "fragment")
            {
                std::string title = NamePart(get("name"), 32);
                return name + "_fragment" + (title.empty() ? "" : "_" + title) + ".dem";
            }
            std::string player = NamePart(get("player"), 32);
            return name + "_" + (player.empty() ? "unnamed" : player) + ".dem";
        }

        // Where a demo with that META is written: its name (DemoFileName) in `path`'s folder; with another demo there
        // under that name, _2, _3 and so on. `path` itself when it has that name already.
        static std::string Named(const std::string &path, const Demo::Chunk &meta)
        {
            PairList pairs;
            if (!Demo::ParsePairs(meta.data, pairs)) return path;
            std::string folder = path.substr(0, path.find_last_of("/\\") + 1);
            std::string name = DemoFileName(pairs), stem = name.substr(0, name.size() - 4);
            std::string target = folder + name;
            for (int n = 2; target != path && Files::Exists(target) && n < 1000; ++n)
                target = folder + stem + "_" + std::to_string(n) + ".dem";
            return target;
        }

        // The game itself, so a demo says what played it.
        static std::string ExeChecksum()
        {
            static std::string checksum;
            if (!checksum.empty()) return checksum;
            std::string path = Files::GameExecutable();
            FILE *f = path.empty() ? nullptr : std::fopen(path.c_str(), "rb");
            uint32_t crc = 0;
            if (f)
            {
                char buffer[65536];
                size_t n;
                while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) crc = Demo::Crc32c(buffer, n, crc);
                std::fclose(f);
            }
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", crc);
            checksum = text;
            return checksum;
        }

        // (What every FTL build Rewind supports plays by: the game's code differs between them in what doesn't touch
        // a run, the store's achievements, the sound's backends, the options screen.)
        // Steam's Linux FTL (FTL.amd64, 1.6.13) plays by them too: demos of each play alike on the other.
        static const char *const RULES = "FTL 1.6";
#ifdef _WIN32
        static const char *const EXECUTABLE = "FTLGame.exe", *const PLATFORM = "windows-x86";
#else
        static const char *const EXECUTABLE = "FTL.amd64", *const PLATFORM = "linux-amd64";
#endif

        std::vector<std::pair<std::string, std::string>> Head()
        {
            return {{"format", "1"},
                    {"rewind", VERSION},
                    {"build", BUILD},   // (which commit: for the record, not checked)
                    {"game", std::string("FTL ") + REWIND_FTL_VERSION + " (" + EXECUTABLE + " " + ExeChecksum() + ")"},   // (for the record)
                    {"rules", RULES},   // (checked: what a demo needs of the game)
                    {"platform", PLATFORM},   // (for the record)
                    {"tick_rate", std::to_string(Tick::RATE)},
                    {"data", Data::Kind()}};   // (checked, with the rules: RewindData.cpp)
        }

        std::string Rules(const std::vector<std::pair<std::string, std::string>> &head)
        {
            std::string rules, game, data;
            for (const auto &p : head)
            {
                if (p.first == "rules") rules = p.second;
                else if (p.first == "game") game = p.second;
                else if (p.first == "data") data = p.second;
            }
            // (Modded rules, data/'s files: such a demo plays only where they are the same, HEAD's data a fingerprint of
            // them. Before 0.69 it said "modded", for any change: SameRules.)
            if (!rules.empty())
            {
                if (data.empty() || data == "vanilla") return rules;
                return data == "modded" ? rules + " with modded data" : rules + " with data " + data;
            }
            // (A demo without its rules in HEAD is one of FTL 1.6.9's.)
            return game.compare(0, 8, "FTL 1.6.") == 0 ? RULES : game;
        }

        bool SameRules(const std::vector<std::pair<std::string, std::string>> &theirs, const std::vector<std::pair<std::string, std::string>> &ours)
        {
            const std::string a = Rules(theirs), b = Rules(ours);
            if (a == b) return true;
            // (A demo of before 0.69 on modded data said only "modded": it plays on any modded data, as it did then.)
            const std::string old = " with modded data", now = " with data content-";
            if (a.size() <= old.size() || a.compare(a.size() - old.size(), old.size(), old) != 0) return false;
            const size_t base = a.size() - old.size();
            return b.size() > base + now.size() && b.compare(0, base, a, 0, base) == 0 && b.compare(base, now.size(), now) == 0;
        }

        // A version as a decimal number ("0.6", "0.61", "0.7", "1.0"): Rewind's versions count up as decimals, so 0.61
        // comes after 0.6 and before 0.7; "0.6.1" reads as 0.6. -1: none. (Worked out by hand: atof reads the decimal
        // point as the locale has it.)
        static double VersionNumber(const std::string &version)
        {
            size_t dot = version.find('.');
            if (dot == 0 || dot == std::string::npos || dot + 1 >= version.size()) return -1.;
            double whole = 0., fraction = 0., scale = 1.;
            for (size_t i = 0; i < dot; ++i)
            {
                if (!std::isdigit((unsigned char)version[i])) return -1.;
                whole = whole * 10. + (version[i] - '0');
            }
            size_t end = dot + 1;
            for (; end < version.size() && std::isdigit((unsigned char)version[end]); ++end)
            {
                scale /= 10.;
                fraction += (version[end] - '0') * scale;
            }
            return end > dot + 1 ? whole + fraction : -1.;
        }

        // (From this version on FTL's low-end mode doesn't change a run: LowEnd.)
        static const double LOW_END_FIXED = 0.70;
        // (From this version on FTL's own counters start again with every seed and Continue: CarryOver::FreshCounters.)
        static const double COUNTERS_FIXED = 0.70;
        // (FTL's world made anew before every load, CarryOver::FreshWorld: since 0.71.)
        static const double WORLD_FRESH = 0.71;
        static bool g_worldCarried = false;          // a demo of before: its loads in line went on in the run's world
        // What the run's log says has changed with Rewind's versions, and a playback makes its demo's log anew: by the
        // rules the demo's was made by, since the two are compared. They are its version's (HEAD's rewind). A fragment or
        // a clip cut from an older demo has that demo's log up to where its own play ends, and says so: META log_rules,
        // "<version> <until>", the tick up to which that version's rules hold in it.
        // Since 0.71 the log counts an item waiting over capacity once (Index: Holds; before, twice, as FTL's cargo list
        // does). Since 0.72 it follows a crew member through a rename, and has the fights and the stores (Index: byName).
        // Since 0.73 it has the fights' shots and close calls (Fights), and a fight that a jump to the next sector ended once.
        static const double OVER_ONCE = 0.71, LOG_RULES = 0.73;   // (LOG_RULES: the last change's)
        static std::string g_logVersion;             // the demo's log: the version whose rules it follows
        static uint32_t g_logUntil = NO_ACTION;      // ... up to this tick
        static double VersionNumber(const std::string &version);
        bool LogBefore(double version)
        {
            return g_mode == Mode::Play && !g_takenOver && RunTick() <= g_logUntil && VersionNumber(g_logVersion) < version - 1e-9;
        }
        // Since 0.72 the run's timer stops where the run is lost. In a demo of before it ran on to the demo's end, and
        // its playback's markers are made the same way. (By the demo's own markers: a fragment of such a demo too.)
        static bool g_timerRanOn = false;
        bool LossStopsTimer() { return !(g_mode == Mode::Play && !g_takenOver && g_timerRanOn); }
        // Up to 0.721 the summary counted a jump to the next sector twice (Index::Summary). A demo whose META has a summary
        // without jumps_rule is one of those, and its playback counts as it did: VERIFY compares the two.
        static bool g_jumpsTwice = false;
        bool JumpsTwice()
        {
            return g_mode == Mode::Play && !g_takenOver && g_jumpsTwice;
        }
        bool CargoOverTwice()
        {
            return LogBefore(OVER_ONCE);
        }

        bool PlaysVersion(const std::string &rewind)
        {
            const double FIRST = 0.6;   // (the first public release: older demos played by other rules)
            double theirs = VersionNumber(rewind), ours = VersionNumber(VERSION);
            return rewind == VERSION || (theirs >= FIRST - 1e-9 && theirs <= ours + 1e-9);
        }

        std::string VersionProblem(const std::string &rewind)
        {
            if (PlaysVersion(rewind)) return std::string();
            if (VersionNumber(rewind) >= 0. && VersionNumber(rewind) < VersionNumber(VERSION))
                return "It was recorded with FTL: Rewind " + rewind + ": this version plays demos of 0.6 and later.";
            return "It was recorded with FTL: Rewind " + rewind + "; this is " + VERSION + ": a newer version plays it.";
        }

        // The journal's next chunks: the events and hashes since the last ones.
        static void Journal()
        {
            if (!g_demo) return;
            if (g_journaledEvents < g_events.size())
            {
                g_journal.Append(Demo::Chunk{"INPT", EncodeEvents(g_journaledEvents, g_events.size())}, true);
                g_journaledEvents = g_events.size();
            }
            if (g_journaledSync < g_sync.size())
            {
                g_journal.Append(Demo::Chunk{"SYNC", EncodeSync(g_journaledSync, g_sync.size())}, false);
                g_journaledSync = g_sync.size();
            }
            std::string markers = Index::TakeMarkers();
            if (!markers.empty()) g_journal.Append(Demo::Chunk{"INDX", markers}, true);
            std::string log = Index::TakeLog();
            if (!log.empty()) g_journal.Append(Demo::Chunk{"LOGS", log}, true);
            g_journaledAt = RunTick();
            NoteJournal();
        }

        // While one of Rewind's windows is open, it takes the input (RewindWindows.cpp): before the game, the player
        // of a demo and the recorder. Focus and blur stay the game's.
        static bool TakenByWindows(int kind, const int *a)
        {
            switch (kind)
            {
            case MOUSE_MOVE: return Windows::MouseMove(a[0], a[1]);
            case L_DOWN: case L_UP: case R_DOWN: case R_UP:
                if (kind == L_DOWN && Menu::Click(a[0], a[1])) return true;   // (Rewind's panel on the title screen)
                if (kind == L_DOWN && Cycle::HangarClick(a[0], a[1])) return true;   // (the hangar's RUN CODE)
                return Windows::MouseButton(a[0], a[1], kind == R_DOWN || kind == R_UP, kind == L_DOWN || kind == R_DOWN);
            case KEY_DOWN: case KEY_UP: return Windows::Key(a[0], kind == KEY_DOWN);
            case WHEEL: return Windows::Wheel(a[0] ? -3 : a[1] ? 3 : 0);
            case SCROLL: return Windows::Wheel(a[0] < 0 ? -3 : a[0] > 0 ? 3 : 0);   // (up: less than 0)
            case TEXT_INPUT: return Windows::Text(a[0]);
            case M_DOWN: case M_UP: case TEXT_EVENT: return Windows::OtherInput();
            default: return false;
            }
        }

        // The viewer's input, watching a demo. While it runs ahead of their pause, unseen (Player::Ahead), any input ends
        // that and is kept until the game is back at the pause (GiveBack): true. And until they have been still for a
        // moment again, the demo doesn't run ahead (Player::Stirred). The mouse where it is already isn't any: Windows
        // says so now and then.
        static HeldBack g_heldBack = {};

        static bool HoldBack(int kind, std::initializer_list<int> args)
        {
            const int *a = args.begin();
            if (kind == MOUSE_MOVE && !g_heldBack.count && !Player::Moved(a[0], a[1])) return Player::Ahead();
            Player::Stirred();
            if (!Player::Ahead()) return false;
            const int last = g_heldBack.count - 1;
            const bool follows = kind == MOUSE_MOVE && last >= 0 && g_heldBack.list[last].kind == MOUSE_MOVE;
            if (!follows && g_heldBack.count == HeldBack::MAX) return true;   // (no room: it is lost)
            auto &event = g_heldBack.list[follows ? last : g_heldBack.count++];
            const int dx = follows ? event.args[2] : 0, dy = follows ? event.args[3] : 0;
            event.kind = kind;
            for (size_t i = 0; i < 7; ++i) event.args[i] = i < args.size() ? a[i] : 0;
            if (kind == MOUSE_MOVE)
            {
                event.args[2] += dx;
                event.args[3] += dy;
            }
            return true;
        }

        HeldBack TakeHeldBack()
        {
            const HeldBack held = g_heldBack;
            g_heldBack.count = 0;
            return held;
        }

        // Whether a handler's call goes on into the game. The player's input (from FTL's dispatcher) and Rewind's own
        // calls are recorded; calls nested in a handler are the game's own business and pass. Rewind's windows
        // take theirs first. While a recording plays, the player's input doesn't reach the game, and the demo's own
        // always does: nothing of Rewind's takes it. (The browser, closing as WATCH starts a demo, takes the input of
        // the next frame drawn: the hangar before the run, which runs unseen with a frame drawn now and then, lost
        // its clicks to it and went out of step.)
        bool Allow(int kind, std::initializer_list<int> args)
        {
            if (g_handlerDepth > 0 || (g_dispatchDepth == 0 && g_injectedDepth == 0)) return true;
            if (g_playedDepth > 0)
            {
                ++g_handled;
                if (Tick::Fixed()) Tick::EnforceFpu();
                return true;
            }
            if (g_mode == Mode::Play && !g_takenOver && g_injectedDepth == 0)
            {
                // (Back at the window: what it shows is drawn anew at once, which a demo running ahead doesn't do.)
                if (kind == FOCUS) Player::Stirred();
                else if (kind != BLUR && HoldBack(kind, args)) return false;
            }
            // (A key let go reaches the player even when one of Rewind's windows takes the keys: Ctrl stays down otherwise.)
            if (kind == KEY_UP && g_mode == Mode::Play && g_injectedDepth == 0) Player::KeyUp(*args.begin());
            // (A speed key's too: its hold ends, even where the key itself is a window's by now.)
            const bool speedKey = kind == KEY_UP && Speed::Key(*args.begin(), false);
            if (TakenByWindows(kind, args.begin()) || speedKey) return false;
            // (The REWIND page of FTL's controls: Rewind's own, as its windows are. Never the game's or the run's.)
            if (kind != FOCUS && kind != BLUR)
            {
                const int *a = args.begin();
                const size_t n = args.size();
                const Controls::PageEvent event = kind == MOUSE_MOVE ? Controls::PAGE_MOVE : kind == L_DOWN ? Controls::PAGE_LEFT :
                                                  kind == R_DOWN ? Controls::PAGE_RIGHT : kind == KEY_DOWN ? Controls::PAGE_KEY :
                                                  kind == L_UP ? Controls::PAGE_RELEASE : kind == WHEEL ? Controls::PAGE_WHEEL :
                                                  Controls::PAGE_OTHER;
                // (The wheel: up or down, as Rewind's windows take it.)
                const bool wheel = kind == WHEEL;
                if (Controls::PageInput(event, wheel ? (n > 0 && a[0] ? 1 : -1) : n > 0 ? a[0] : 0, !wheel && n > 1 ? a[1] : 0)) return false;
            }
            if (g_mode == Mode::Play && g_takenOver && g_injectedDepth == 0)
            {
                // (Taken over: the player plays; Rewind's keys while doing so first, the rest recorded as a run's is.
                // Not the pause menu's ways out of the run.)
                if (kind == KEY_DOWN && Player::Key(*args.begin())) return false;
                if (kind == MOUSE_MOVE) Player::Mouse(args.begin()[0], args.begin()[1]);
                if (kind == L_DOWN && Player::Press(args.begin()[0], args.begin()[1])) return false;
                if ((kind == L_DOWN || kind == L_UP) && Player::MenuBlocks(args.begin()[0], args.begin()[1])) return false;
            }
            else if (g_mode == Mode::Play && g_injectedDepth == 0)
            {
                // (The player's keys and mouse steer a demo they watch: its keys, its time line. What they don't take
                // goes into the game while the demo is paused, to look around: Player::Look, which undoes it all
                // before the demo goes on. It isn't recorded, nor counted as the demo's.)
                const int *a = args.begin();
                if (kind == KEY_DOWN && Player::Key(a[0])) return false;
                if (kind == MOUSE_MOVE) Player::Mouse(a[0], a[1]);
                if (kind == L_DOWN && Player::Press(a[0], a[1])) return false;
                if ((kind == L_UP || kind == BLUR) && Player::Release()) return false;   // (one of its windows dragged)
                bool key = kind == KEY_DOWN || kind == KEY_UP;
                bool button = kind == L_DOWN || kind == R_DOWN || kind == M_DOWN || kind == L_UP || kind == R_UP || kind == M_UP;
                if ((key || button) && !Player::LookAllows(key, kind == KEY_DOWN || kind == L_DOWN || kind == R_DOWN || kind == M_DOWN,
                                                           kind == L_DOWN, a[0], button ? a[1] : 0))
                    return false;   // (not one to look with: Player::LookAllows)
                bool begins = kind == KEY_DOWN || kind == MOUSE_MOVE || kind == L_DOWN || kind == R_DOWN || kind == M_DOWN;
                bool atPointer = kind == MOUSE_MOVE || kind == L_DOWN || kind == R_DOWN || kind == M_DOWN || kind == WHEEL ||
                                 kind == SCROLL;
                if (kind == FOCUS || kind == BLUR || !Player::Look(begins, atPointer)) return false;
                if (Tick::Fixed()) Tick::EnforceFpu();
                return true;
            }
            // (The web player's: outside the demo, before it opens, the game takes none of the viewer's input: its main
            // menu is only the way into the demo, never into a game of their own.)
            if (g_mode != Mode::Play && Web::ViewOnly()) return false;
            if (g_mode != Mode::Play && Recorder::Reloading()) return false;   // (the main menu, for a moment: not the player's)
            // (The hangar's seed box: its clipboard keys, and the key held down in it.)
            if (g_mode == Mode::Off && (kind == KEY_DOWN || kind == KEY_UP) && Seeds::Key(*args.begin(), kind == KEY_DOWN)) return false;
            if (g_mode == Mode::Off && kind == KEY_DOWN && Player::MenuKey(*args.begin())) return false;   // (F9: a demo)
            // (The speed keys, while playing: Rewind's, never the run's.)
            if (kind == KEY_DOWN && Speed::Key(*args.begin(), true)) return false;
            if (kind == KEY_DOWN && Cycle::PauseKey(*args.begin())) return false;   // (a no-pause cycle run, pausing off)
            if (kind == KEY_DOWN && Notes::Key(*args.begin())) return false;   // (a demo note: its box opens)
            // (The pause menu's HIDE/SHOW TIMER: the player's, not the run's.)
            if ((kind == L_DOWN || kind == L_UP) && Player::TimerSwitch(kind == L_DOWN, args.begin()[0], args.begin()[1])) return false;
            ++g_handled;
            if (Tick::Fixed()) Tick::EnforceFpu();   // input changes the game too: same floating point state as ticks
            Record(kind, args);
            return true;
        }

        struct Handler
        {
            Handler() { ++g_handlerDepth; }
            ~Handler() { --g_handlerDepth; }
        };

        struct Dispatch
        {
            Dispatch() { ++g_dispatchDepth; }
            ~Dispatch() { --g_dispatchDepth; }
        };

        struct Injected
        {
            Injected() { ++g_injectedDepth; }
            ~Injected() { --g_injectedDepth; }
        };

        struct Played
        {
            Played() { ++g_playedDepth; }
            ~Played() { --g_playedDepth; }
        };

        struct FocusCheck
        {
            FocusCheck() { ++g_focusCheckDepth; }
            ~FocusCheck() { --g_focusCheckDepth; }
        };

        // A pause the window's focus makes (see CApp::GenInputEvents below) that the game shouldn't take: a playback
        // acts as if the window had kept its focus, and so does a no-pause cycle run whose player switched pausing off
        // (FTL's pause there is the player's, and would fail the run).
        bool IgnoreFocusPause()
        {
            if (g_focusCheckDepth == 0) return false;
            if (g_mode == Mode::Play && !g_takenOver) return true;
            if (g_mode == Mode::Play || !Cycle::PausingOff()) return false;
            Log("Input: the window's focus changed at tick %u: no pause, pausing is off for this cycle run", RunTick());
            return true;
        }

        bool CheckingFocus() { return g_focusCheckDepth > 0 && g_mode == Mode::Record; }

        // One the game takes while recording: it is part of the run (FOCUS_PAUSE, played back as the same call).
        void NoteFocusPause(bool paused, bool autoPause)
        {
            if (g_focusCheckDepth > 0 && (g_mode == Mode::Record || g_takenOver)) Record(FOCUS_PAUSE, {paused ? 1 : 0, autoPause ? 1 : 0});
        }

        void NoteLost(uint32_t ticks, bool test)
        {
            (void)test;
            if (g_mode != Mode::Record || !g_demo || !Index::TimerRuns()) return;
            g_lost = std::min(g_lost, 0x7FFFFFFFu - std::min(ticks, 0x7FFFFFFFu)) + std::min(ticks, 0x7FFFFFFFu);
        }

        void SettleLost()
        {
            if (g_lost) Index::NoteAway(g_lost);
            g_lost = 0;
        }

        // Between two ticks: a frozen stretch (FREEZE), gone by at once, and the modifiers as they are, which as the
        // player's input end it. A playback's loop stands still there as the recording's did. (Frozen already, an idle
        // stretch: it only gets longer. With a checkpoint under way, or in the main menu: later.)
        void PlaceLost()
        {
            if (g_lost == 0) return;
            if (!Index::TimerRuns())
            {
                g_lost = 0;
                return;
            }
            CApp *app = G_->GetCApp();
            if (g_lost < LOST_LEAST || Recorder::CheckpointPending() || Reloading() || !app->Running || app->menu.bOpen ||
                !app->world || !app->world->bStartedGame)
                return;
            // (A demo is played up to MAX_DEMO_TICKS: what would make one too long for that is time away.)
            if (g_lost > MAX_DEMO_TICKS / 2 || RunTick() > MAX_DEMO_TICKS / 2)
            {
                SettleLost();
                return;
            }
            const uint32_t from = RunTick(), ticks = g_lost;
            g_lost = 0;
            if (!g_frozen) Add(FREEZE, {});
            Tick::Pass(ticks);
            Index::NoteStill(ticks);
            if (!g_frozen) Record(MODIFIERS, {g_shift ? 1 : 0, g_ctrl ? 1 : 0});
            Log("Input: the game didn't run for %.1f s: frozen from tick %u to %u", ticks / (double)Tick::RATE, from, RunTick());
        }

        void NoteMouse(int x, int y)
        {
            g_lastX = x;
            g_lastY = y;
        }

        // FTL's mouse handlers turn window coordinates into game coordinates (CApp::TranslateMouse, from the window's
        // offset and scale, which drawing keeps up to date). Recordings hold game coordinates, so a demo plays the same
        // in any window size. While it plays, the translation is the identity.
        struct GameCoordinates
        {
            CApp *app;
            int xBar, yBar, modifierX, modifierY;
            float scaleX, scaleY;

            explicit GameCoordinates(CApp *a)
                : app(a), xBar(a->x_bar), yBar(a->y_bar), modifierX(a->modifier_x), modifierY(a->modifier_y),
                  scaleX(a->mouseModifier_x), scaleY(a->mouseModifier_y)
            {
                app->x_bar = app->y_bar = 0;
                app->modifier_x = app->modifier_y = 0;
                app->mouseModifier_x = app->mouseModifier_y = 1.f;
            }

            ~GameCoordinates()
            {
                app->x_bar = xBar;
                app->y_bar = yBar;
                app->modifier_x = modifierX;
                app->modifier_y = modifierY;
                app->mouseModifier_x = scaleX;
                app->mouseModifier_y = scaleY;
            }
        };

        // The input kept while the demo ran ahead of a pause (HoldBack), as the platform layer would hand it over now.
        void GiveBack(const HeldBack &held)
        {
            if (!held.count) return;
            CApp *app = G_->GetCApp();
            Dispatch dispatch;
            GameCoordinates gameCoordinates(app);
            for (int i = 0; i < held.count; ++i)
            {
                const int *a = held.list[i].args;
                switch (held.list[i].kind)
                {
                case KEY_DOWN: app->OnKeyDown((SDLKey)a[0]); break;
                case KEY_UP: app->OnKeyUp((SDLKey)a[0]); break;
                case MOUSE_MOVE: app->OnMouseMove(a[0], a[1], a[2], a[3], a[4] != 0, a[5] != 0, a[6] != 0); break;
                case L_DOWN: app->OnLButtonDown(a[0], a[1]); break;
                case L_UP: app->OnLButtonUp(a[0], a[1]); break;
                case R_DOWN: app->OnRButtonDown(a[0], a[1]); break;
                case R_UP: app->OnRButtonUp(a[0], a[1]); break;
                case M_DOWN: app->OnMButtonDown(a[0], a[1]); break;
                case M_UP: app->OnMButtonUp(a[0], a[1]); break;
                case WHEEL: app->OnMouseWheel(a[0] != 0, a[1] != 0); break;
                case TEXT_INPUT: app->OnTextInput(a[0]); break;
                case TEXT_EVENT: app->OnTextEvent((CEvent::TextEvent)a[0]); break;
                default: break;
                }
            }
        }

        // Shift or Ctrl as the game sees it: recorded where it changes; while a recording plays, as recorded.
        bool Modifier(bool shift, bool live)
        {
            bool &value = shift ? g_shift : g_ctrl;
            if (g_mode == Mode::Play && !g_takenOver) return value;
            if (value != live)
            {
                value = live;
                Record(MODIFIERS, {g_shift ? 1 : 0, g_ctrl ? 1 : 0});
            }
            return live;
        }

        double VirtualTime()
        {
            uint32_t ticks = g_mode == Mode::Off ? Tick::Count() : RunTick();
            return 1000.0 + ticks / (double)Tick::RATE;
        }

        static void LogWindowTranslation()
        {
            CApp *app = G_->GetCApp();
            Log("Input: window to game coordinates: offset %d,%d, scale %.4f,%.4f, then %d,%d", app->x_bar, app->y_bar,
                app->mouseModifier_x, app->mouseModifier_y, app->modifier_x, app->modifier_y);
        }

        static void SaySettings(bool all);

        // What a session's input means, at its start: the modifiers held, the options, the hotkeys.
        static void RecordSettings()
        {
            Add(MODIFIERS, {g_shift ? 1 : 0, g_ctrl ? 1 : 0});
            SaySettings(true);
            Add(CONSOLE, {0});
        }

        bool StartRecording(const std::string &path, bool name)
        {
            LogWindowTranslation();
            g_mode = Mode::Record;
            g_frozen = false;
            g_worldFromPlayback = false;
            g_origin = Tick::Count();
            g_events.clear();
            g_lastSave.clear();   // (each recording's first save whole)
            g_path = path;
            g_written.clear();
            g_name = name;
            g_ended = false;
            g_sync.clear();
            g_journaledEvents = g_journaledSync = 0;
            g_journaledAt = 0;
            g_lastSaveCrc.clear();   // (until the first load)
            g_closingSave = false;
            g_over.clear();
            g_startUtc = UtcNow();
            g_meta.clear();
            // (A custom game file: its name and checksum, for the record. None: the game's own ftl.dat. What a demo
            // needs of the data is HEAD's data, the rules; these tell the files of the same rules apart.)
            if (!Data::InUse().empty())
            {
                g_meta.emplace_back("game_file", Data::InUse());
                if (!Data::InUseChecksum().empty()) g_meta.emplace_back("game_file_sha", Data::InUseChecksum());
#ifdef REWIND_MODS
                // (Made in the MODS tab: the mods it has, each by its file's name and the start of its checksum.)
                const std::string mods = Mods::Of(Data::InUse(), Data::InUseChecksum(), true);
                if (!mods.empty()) g_meta.emplace_back("game_mods", mods);
#endif
            }
            g_saveCount = 0;
            g_sessions = 1;
            g_seed = 0;
            g_lost = 0;
            Index::Reset();
            g_demo = path.size() > 4 && path.compare(path.size() - 4, 4, ".dem") == 0;
            if (g_demo)
            {
                if (!g_journal.Open(path + ".part"))
                {
                    Log("Input: can't write %s.part", path.c_str());
                    g_demo = false;
                }
                else
                {
                    g_journal.Append(Demo::Chunk{"HEAD", Demo::Pairs(Head())}, false);
                    // (No profile: a demo begins at its run's first beacon, with a save. Demos that begin with the
                    // hangar, whose offer depends on the profile, carry it ("INIT profile") and play on it: ReadDemo.)
                }
            }
            RecordSettings();
            Log("Input: recording to %s (tick %u of the game)", path.c_str(), g_origin);
            return true;
        }

        // The player's options back, after a playback.
        // The watching player's display mode (full screen or a window, FTL's three values of it), as FTL last applied
        // it (CApp::UpdateFullScreen's hook, below). A demo's input never changes it: FTL's options screen sets it
        // itself (its list of window modes, the "keep these settings?" countdown), not only through
        // Settings::ToggleFullScreen, and its next frame would switch the watching player's window.
        // (But the watching player's own switch there, in FTL's options opened from their menu, until that is closed: no
        // input of the demo's comes meanwhile. FTL ends its record of the switch as its options close.)
        static WindowMode g_windowMode;

        static void PutWindowModeBack()
        {
            SettingValues *settings = G_->GetSettings();
            if (!g_windowMode.known || (settings->fullscreen == g_windowMode.fullscreen && settings->currentFullscreen == g_windowMode.current &&
                                        settings->lastFullscreen == g_windowMode.last))
                return;
            Log("Input: the demo's display mode (%d) isn't applied: the window stays as the watching player has it (%d; %d %d for %d %d)",
                settings->fullscreen, g_windowMode.fullscreen, settings->currentFullscreen, settings->lastFullscreen, g_windowMode.current, g_windowMode.last);
            settings->fullscreen = g_windowMode.fullscreen;
            settings->currentFullscreen = g_windowMode.current;
            settings->lastFullscreen = g_windowMode.last;
        }

        void BeforeFullScreen()
        {
            if (Player::OwnMenuOpen()) return;
            if (g_mode == Mode::Play || Verify::CommandLine()) PutWindowModeBack();
        }

        // (After FTL applied it: the player's own switch, Alt+Enter, which FTL takes from the window, is theirs.)
        void AfterFullScreen()
        {
            SettingValues *settings = G_->GetSettings();
            if (g_windowMode.known && g_windowMode.fullscreen != settings->fullscreen && Player::OwnMenuOpen())
            {
                g_windowMode.own = true;
                Log("Input: the window's mode is now %d, set in FTL's options while watching", settings->fullscreen);
            }
            g_windowMode.fullscreen = settings->fullscreen;
            g_windowMode.current = settings->currentFullscreen;
            g_windowMode.last = settings->lastFullscreen;
            g_windowMode.known = true;
        }

        static void RestoreOptions()
        {
            if (!g_players.kept) return;
            PutWindowModeBack();   // (a demo that ends unseen, no frame drawn since its last change)
            SettingValues *settings = G_->GetSettings();
            settings->difficulty = g_players.difficulty;
            settings->bDlcEnabled = g_players.advanced;
            settings->dialogKeys = g_players.dialogKeys;
            settings->hotkeys = g_players.hotkeys;
            settings->sound = g_players.sound;
            settings->music = g_players.music;
            settings->altPause = g_players.altPause;
            settings->touchAutoPause = g_players.touchAutoPause;
            settings->achPopups = g_players.achPopups;
            settings->frameLimit = g_players.frameLimit;
            settings->showPaths = g_players.showPaths;
            settings->colorblind = g_players.colorblind;
            settings->vsync = g_players.vsync;
            settings->lowend = g_players.lowend;
            SwitchLanguage(g_players.language);
            if (ChoiceBox *box = g_players.textKept ? EventBox() : nullptr)
            {
                if (box->fontSize != g_players.textSize)
                    Log("Input: the event text size is the player's own again, %d (the demo's was %d)", g_players.textSize, box->fontSize);
                box->fontSize = g_players.textSize;
            }
            g_players.kept = false;
        }

        static void KeepOptions()
        {
            if (g_players.kept) return;
            SettingValues *settings = G_->GetSettings();
            g_players.difficulty = settings->difficulty;
            g_players.advanced = settings->bDlcEnabled;
            g_players.dialogKeys = settings->dialogKeys;
            g_players.hotkeys = settings->hotkeys;
            g_players.language = CurrentLanguage();
            g_players.sound = settings->sound;
            g_players.music = settings->music;
            g_players.altPause = settings->altPause;
            g_players.touchAutoPause = settings->touchAutoPause;
            g_players.achPopups = settings->achPopups;
            g_players.frameLimit = settings->frameLimit;
            g_players.showPaths = settings->showPaths;
            g_players.colorblind = settings->colorblind;
            g_players.vsync = settings->vsync;
            g_players.lowend = settings->lowend;
            const ChoiceBox *box = EventBox();
            g_players.textKept = box != nullptr;
            g_players.textSize = box ? box->fontSize : 0;
            g_players.kept = true;
            g_ownChanged = false;
        }

        static bool KeysOf(const std::array<std::vector<HotkeyDesc>, 4> &hotkeys, HotkeyKeys &keys)
        {
            std::memset(&keys, 0, sizeof keys);
            for (int list = 0; list < HotkeyKeys::LISTS; ++list)
            {
                if (hotkeys[list].size() > (size_t)HotkeyKeys::MAX) return false;
                keys.count[list] = (int)hotkeys[list].size();
                for (int i = 0; i < keys.count[list]; ++i) keys.key[list][i] = hotkeys[list][i].key;
            }
            return true;
        }

        // (A list of another length than the keys': left as it is.)
        // Before 0.70 the demo note's key was one of FTL's controls, the last on their second page (OLD_NOTE): a demo
        // of then says its key (HK 1 17), and its run's controls page had its button, which a click of the run may
        // have hit (a key set there took that key from another control, as FTL does). So while such a demo plays,
        // the control is in FTL's list again, as its recording had it (Apply), and it comes and goes with the keys
        // put in force: a list of keys with one more than FTL's second page has is such a demo's, one with one
        // less the watching player's own.
        static const char *const OLD_NOTE = "rewind_note";
        static void SetKeys(std::array<std::vector<HotkeyDesc>, 4> &hotkeys, const HotkeyKeys &keys)
        {
            const bool has = !hotkeys[1].empty() && hotkeys[1].back().name == OLD_NOTE;
            if (has && (int)hotkeys[1].size() == keys.count[1] + 1) hotkeys[1].pop_back();
            else if (!has && (int)hotkeys[1].size() + 1 == keys.count[1])
            {
                HotkeyDesc note;
                note.name = OLD_NOTE;
                note.key = 0;
                hotkeys[1].push_back(note);
            }
            for (int list = 0; list < HotkeyKeys::LISTS; ++list)
            {
                if ((int)hotkeys[list].size() != keys.count[list]) continue;
                for (int i = 0; i < keys.count[list]; ++i) hotkeys[list][i].key = keys.key[list][i];
            }
        }

        // The options and hotkeys as the recording said them last (OPT, HK). FTL's options screen and its controls
        // page change them in the middle of a run; the clicks that do so are the recording's and play as they came,
        // but a playback that doesn't come by them wouldn't know: a seek that loads a checkpoint further on, a
        // fragment or clip that begins at one. So where the game's differ after a tick, the recording says them
        // again (SaySettings), and a load takes them as they stand there (RestartPlaybackAt, WritePart).
        struct Said
        {
            bool keys;
            int options[6];
            HotkeyKeys hotkeys;
        };
        static Said g_said = {};

        static int LanguageNow()
        {
            const std::string current = CurrentLanguage();
            if (current.empty()) return 0;   // (none set: FTL shows its English texts)
            for (int i = 0; i < (int)(sizeof(LANGUAGES) / sizeof(LANGUAGES[0])); ++i)
            {
                if (current == LANGUAGES[i]) return i;
            }
            return -1;
        }

        // (A recording's own event, or the player's after REWIND, kept for the fragment.)
        static void Say(int kind, std::initializer_list<int> args)
        {
            if (g_mode == Mode::Play) Take(kind, args);
            else Add(kind, args);
        }

        // (Tests: rewind.cfg "options_said old" records as 0.70 did, neither the event text size nor the event choices
        // said: a demo of before 0.71.)
        static bool SaysOld()
        {
            return false;
        }

        // `all`: every one of them (a session's start, REWIND's branch); else those that changed since they were said.
        // (The texts' language: after REWIND in another's demo, the demo's, which the play goes on in.)
        static void SaySettings(bool all)
        {
            SettingValues *settings = G_->GetSettings();
            // (The event text size as the game has it, and that the choices are said from here: the last two. A game
            // without its event box, which no run is played in, says neither.)
            const ChoiceBox *box = SaysOld() ? nullptr : EventBox();
            const int options[6] = {settings->difficulty, settings->bDlcEnabled ? 1 : 0, settings->dialogKeys, LanguageNow(),
                                    box ? std::max(-20000, std::min(box->fontSize, 20000)) : 0, box ? 1 : 0};
            if (all || std::memcmp(options, g_said.options, sizeof options) != 0)
            {
                if (box) Say(OPTIONS, {options[0], options[1], options[2], options[3], options[4], options[5]});
                else Say(OPTIONS, {options[0], options[1], options[2], options[3]});
                if (!all)
                {
                    Log("Input: the options changed, tick %u: difficulty %d, Advanced Edition %d, event choices %d, language %d, event text size %d",
                        RunTick(), options[0], options[1], options[2], options[3], options[4]);
                }
            }
            std::memcpy(g_said.options, options, sizeof options);
            HotkeyKeys now;
            const bool known = KeysOf(settings->hotkeys, now);
            if (!all && !(known && g_said.keys)) return;   // (more hotkeys than HotkeyKeys holds: said at the session's start only)
            int changed = 0;
            for (int list = 0; list < (int)settings->hotkeys.size(); ++list)
            {
                for (int i = 0; i < (int)settings->hotkeys[list].size(); ++i)
                {
                    const int key = settings->hotkeys[list][i].key;
                    if (!all && i < g_said.hotkeys.count[list] && g_said.hotkeys.key[list][i] == key) continue;
                    Say(HOTKEY, {list, i, key});
                    ++changed;
                    if (!all) Log("Input: the hotkey %s is now key %d, tick %u", settings->hotkeys[list][i].name.c_str(), key, RunTick());
                }
            }
            g_said.keys = known;
            if (known) g_said.hotkeys = now;
        }

        // REWIND's play, after each tick: the player's own keys, their way to answer an event and their volumes as
        // FTL's options have them now, over the ones kept for the playback's end.
        static void KeepOwn()
        {
            if (!g_players.kept) return;
            SettingValues *settings = G_->GetSettings();
            HotkeyKeys now, own;
            bool changed = g_players.dialogKeys != settings->dialogKeys || g_players.sound != settings->sound || g_players.music != settings->music;
            if (KeysOf(settings->hotkeys, now) && KeysOf(g_players.hotkeys, own) && std::memcmp(&now, &own, sizeof now) != 0)
            {
                SetKeys(g_players.hotkeys, now);
                changed = true;
            }
            // (And the event text size, which FTL's hotkeys change.)
            const ChoiceBox *box = g_players.textKept ? EventBox() : nullptr;
            if (box && box->fontSize != g_players.textSize)
            {
                g_players.textSize = box->fontSize;
                changed = true;
            }
            if (!changed) return;
            g_players.dialogKeys = settings->dialogKeys;
            g_players.sound = settings->sound;
            g_players.music = settings->music;
            g_ownChanged = true;
            Log("Input: REWIND's play: the options set there are the player's own (tick %u)", RunTick());
        }

        Own KeptOwn()
        {
            Own own = {};
            own.changed = g_ownChanged && g_players.kept && KeysOf(g_players.hotkeys, own.keys);
            own.dialogKeys = g_players.dialogKeys;
            own.sound = g_players.sound;
            own.music = g_players.music;
            own.textSize = g_players.textSize;
            return own;
        }

        void PutBackOwn(const Own &own)
        {
            if (!own.changed || !g_players.kept) return;
            SetKeys(g_players.hotkeys, own.keys);
            g_players.dialogKeys = own.dialogKeys;
            g_players.sound = own.sound;
            g_players.music = own.music;
            g_players.textSize = own.textSize;
            g_ownChanged = true;
        }

        // (Set anew while a demo is watched, in FTL's options: saved as theirs when the playback ends, StopPlayback.)
        void SetPlayersVolumes(int sound, int music)
        {
            if (!g_players.kept || (g_players.sound == sound && g_players.music == music)) return;
            g_players.sound = sound;
            g_players.music = music;
            g_ownChanged = true;
        }

        void OwnSet() { if (g_players.kept) g_ownChanged = true; }

        OwnLook GameLook()
        {
            const SettingValues *s = G_->GetSettings();
            return OwnLook{s->vsync, s->frameLimit, s->lowend, s->colorblind, s->showPaths, s->achPopups, s->altPause};
        }

        static OwnLook PlayersLook()
        {
            return OwnLook{g_players.vsync, g_players.frameLimit, g_players.lowend, g_players.colorblind, g_players.showPaths,
                           g_players.achPopups, g_players.altPause};
        }

        static void SetGameLook(const OwnLook &look)
        {
            SettingValues *s = G_->GetSettings();
            s->vsync = look.vsync;
            s->frameLimit = look.frameLimit;
            s->lowend = look.lowend;
            s->colorblind = look.colorblind;
            s->showPaths = look.showPaths;
            s->achPopups = look.achPopups;
            s->altPause = look.altPause;
        }

        void ShowPlayersLook() { if (g_players.kept) SetGameLook(PlayersLook()); }

        // (The pause without the focus isn't put into the settings: a demo of before FOCUS_PAUSE has the game's own.)
        void SetPlayersLook(const OwnLook &look)
        {
            if (!g_players.kept) return;
            OwnLook now = look;
            now.altPause = G_->GetSettings()->altPause;
            SetGameLook(now);
            const OwnLook was = PlayersLook();
            if (std::memcmp(&was, &look, sizeof was) == 0) return;
            g_players.vsync = look.vsync;
            g_players.frameLimit = look.frameLimit;
            g_players.lowend = look.lowend;
            g_players.colorblind = look.colorblind;
            g_players.showPaths = look.showPaths;
            g_players.achPopups = look.achPopups;
            g_players.altPause = look.altPause;
            g_ownChanged = true;
        }

        WindowMode KeptWindowMode() { return g_windowMode; }

        void PutBackWindowMode(const WindowMode &mode)
        {
            if (!mode.known) return;
            SettingValues *settings = G_->GetSettings();
            g_windowMode = mode;
            settings->fullscreen = mode.fullscreen;
            settings->currentFullscreen = mode.current;
            settings->lastFullscreen = mode.last;
        }

        bool PlayersHotkeys(HotkeyKeys &keys) { return g_players.kept && KeysOf(g_players.hotkeys, keys); }
        void SetPlayersHotkeys(const HotkeyKeys &keys)
        {
            if (!g_players.kept) return;
            HotkeyKeys was;
            bool same = KeysOf(g_players.hotkeys, was);
            for (int list = 0; same && list < HotkeyKeys::LISTS; ++list)
            {
                same = was.count[list] == keys.count[list] && std::equal(was.key[list], was.key[list] + was.count[list], keys.key[list]);
            }
            if (same) return;
            SetKeys(g_players.hotkeys, keys);
            g_ownChanged = true;
        }
        bool GameHotkeys(HotkeyKeys &keys) { return KeysOf(G_->GetSettings()->hotkeys, keys); }
        void SetGameHotkeys(const HotkeyKeys &keys) { SetKeys(G_->GetSettings()->hotkeys, keys); }

        int PlayersHotkey(const std::string &name)
        {
            if (!g_players.kept) return (int)Settings::GetHotkey(name);
            for (const std::vector<HotkeyDesc> &list : g_players.hotkeys)
            {
                for (const HotkeyDesc &hotkey : list)
                {
                    if (hotkey.name == name) return hotkey.key;
                }
            }
            return 0;
        }

        const char *PlayersControl(int key)
        {
            const auto &lists = g_players.kept ? g_players.hotkeys : G_->GetSettings()->hotkeys;
            for (const std::vector<HotkeyDesc> &list : lists)
            {
                for (const HotkeyDesc &hotkey : list)
                {
                    if (hotkey.key == key && !hotkey.name.empty()) return hotkey.name.c_str();
                }
            }
            return nullptr;
        }

        // (An empty value takes the entry out.)
        void SetMeta(const std::string &key, const std::string &value)
        {
            for (auto pair = g_meta.begin(); pair != g_meta.end(); ++pair)
            {
                if (pair->first != key) continue;
                if (value.empty()) g_meta.erase(pair);
                else pair->second = value;
                return;
            }
            if (!value.empty()) g_meta.emplace_back(key, value);
        }

        std::string GetMeta(const std::string &key)
        {
            for (const auto &pair : g_meta)
            {
                if (pair.first == key) return pair.second;
            }
            return "";
        }

        // A recording that holds nothing worth keeping (a hangar left without a run): no demo, no journal.
        void DiscardRecording()
        {
            if (g_mode != Mode::Record) return;
            if (g_demo)
            {
                DropNote();
                g_journal.Close();
                std::remove((g_path + ".part").c_str());
            }
            Log("Input: recording to %s discarded", g_path.c_str());
            g_mode = Mode::Off;
            g_demo = false;
        }

        void NoteHangar() { Record(HANGAR, {}); }

        // A seek backwards re-simulates from the demo's start: the events from the first again, its ticks counted from
        // now. The game is at the main menu again, as when the playback began; what carries over between runs is put
        // back at the demo's seed.
        static void ApplyShips(bool load, bool restored = false);

        void RestartPlayback()
        {
            if (g_mode != Mode::Play) return;
            g_next = 0;
            g_origin = Tick::Count();
            g_ended = false;
            g_skipped = false;
            g_frozen = false;
            g_syncNext = 0;
            g_shift = g_ctrl = false;
            // (A verify's run from the start again, OtherUnlocks: its loads and its count of hashes begin anew.)
            g_lastLoaded = -1;
            g_keepSave = false;
            g_syncChecked = 0;
            g_overruled = 0;
            g_overruledFirst = g_choiceTick = NO_ACTION;
            g_loadEvent = -1;
            // (And its first load is the playback's first, as when it opened: no closed game before it, none out of line.)
            g_gameClosed = g_directLoad = false;
            Index::Reset();
            if (g_timerAtStart) Index::StartTimer();
            ApplyShips(false);
        }

        void SkipRest()
        {
            if (g_mode != Mode::Play) return;
            g_next = g_events.size();
            g_ended = true;
            g_skipped = true;
            // (Skipped to leave the run for the main menu, a seek's or the player's: FTL's Main Menu command needs the
            // game's loop, which a frozen idle stretch keeps standing still until an input that won't come now.)
            g_frozen = false;
        }

        static void PutShipsBack();

        void StopPlayback()
        {
            if (g_mode != Mode::Play) return;
            Player::RestoreProfile();   // (while the playback's sandbox still holds)
            PutShipsBack();
            std::remove(PlaybackSaveFile().c_str());   // the playback's own continue file, if its run saved
            const bool own = (g_ownChanged || g_windowMode.own) && g_players.kept;
            RestoreOptions();
            g_mode = Mode::Off;
            g_ownChanged = g_windowMode.own = false;
            Log("Input: playback stopped at tick %u; the player's options are back", RunTick());
            if (own)
            {
                // (What they set in FTL's options during REWIND's play, or in those of the menu while watching: FTL saves the
                // options as they close, which a playback keeps from settings.ini.)
                Log("Input: the options the player set while the demo was open are saved as their own");
                Settings::SaveSettings();
            }
        }

        // META: the run as the recorder saw it last (`meta`, which wins), over what the recording knows itself.
        static Demo::Chunk MetaChunk(const std::string &start, const std::string &end, uint32_t seed, uint32_t ticks,
                                     int sessions, const std::string &result, const PairList &meta)
        {
            PairList pairs = {{"start", start},
                              {"end", end},
                              {"seed", std::to_string(seed)},
                              {"ticks", std::to_string(ticks)},
                              {"sessions", std::to_string(sessions)},
                              {"result", result}};
            for (const auto &extra : meta)
            {
                auto same = [&](const std::pair<std::string, std::string> &p) { return p.first == extra.first; };
                auto at = std::find_if(pairs.begin(), pairs.end(), same);
                if (at != pairs.end()) at->second = extra.second;
                else pairs.push_back(extra);
            }
            return Demo::Chunk{"META", Demo::Pairs(pairs)};
        }

        void StopRecording()
        {
            if (g_mode != Mode::Record) return;
            SettleLost();
            // The demo's end, where its playback ends: the ticks after the last input (a game over screen) play too.
            if (g_events.empty() || g_events.back().kind != END) Add(END, {});
            if (g_demo)
            {
                DropNote();   // (first: a game that dies after the demo is written leaves no journal to go on with)
                Journal();
                g_journal.Close();
                Demo::Chunk meta = MetaChunk(g_startUtc, UtcNow(), g_seed, RunTick(), g_sessions, g_ended ? "ended" : "stopped", g_meta);
                std::string error, target = g_name ? Named(g_path, meta) : g_path;
                bool written = Demo::Finish(g_path + ".part", target, meta, error);
                if (written) std::remove((g_path + ".part").c_str());
                if (written && target != g_path) std::remove(g_path.c_str());   // (the partial demo of its sessions before)
                g_written = written ? target : std::string();
                Log("Input: recording stopped at tick %u, %u events, demo %s %s%s", RunTick(), (unsigned)g_events.size(),
                    written ? "written to" : "NOT written to", target.c_str(), written ? "" : (" (" + error + ")").c_str());
                g_mode = Mode::Off;
                g_demo = false;
                return;
            }
            FILE *out = fopen(g_path.c_str(), "w");
            if (out)
            {
                fprintf(out, "# FTL: Rewind input recording. <tick> <event> <arguments>; ticks since it began\n");
                for (const Event &event : g_events)
                {
                    fprintf(out, "%u %s", event.tick, KIND_NAMES[event.kind]);
                    for (int i = 0; i < event.count; ++i) fprintf(out, " %d", event.args[i]);
                    fputc('\n', out);
                }
                fclose(out);
            }
            Log("Input: recording stopped at tick %u, %u events %s %s", RunTick(), (unsigned)g_events.size(),
                out ? "written to" : "NOT written to", g_path.c_str());
            g_mode = Mode::Off;
        }

        // ---- A run played in several sessions: Save and Quit (or the Main Menu), then Continue

        // A run saved for Continue is a partial demo (META result "partial"): to watch, and to give away, as any demo.
        // Its META also says what Continue needs to go on with it: the save it waits for (continue_save, the save
        // file's CRC-32C) and how many saves it holds (saves). Continue makes it a journal again (without its END
        // event and META) and records on; the demo is written again when the run ends, or is given up.
        struct Waiting
        {
            bool ok = false;
            uint32_t tick = 0;
            std::string save, start, end, owner;
            int64_t left = 0;            // when the run was left (continue_left: ms since 1970), 0: it doesn't say
            uint32_t seed = 0;
            int saves = 0, sessions = 1;
            PairList meta;               // the rest of META: the run as the recorder saw it
        };

        static Waiting ReadWaiting(const std::string &demo)
        {
            Waiting w;
            std::vector<Demo::Chunk> chunks;
            std::string error;
            if (!Demo::ReadStart(demo, chunks, error)) return w;
            for (const Demo::Chunk &chunk : chunks)
            {
                PairList pairs;
                if (chunk.tag != "META" || !Demo::ParsePairs(chunk.data, pairs)) continue;
                for (const auto &p : pairs)
                {
                    if (p.first == "ticks") w.tick = (uint32_t)std::strtoul(p.second.c_str(), nullptr, 10);
                    else if (p.first == "continue_save") w.save = p.second;
                    else if (p.first == "start") w.start = p.second;
                    else if (p.first == "end") w.end = p.second;
                    else if (p.first == "seed") w.seed = (uint32_t)std::strtoul(p.second.c_str(), nullptr, 10);
                    else if (p.first == "saves") w.saves = std::atoi(p.second.c_str());
                    else if (p.first == "sessions") w.sessions = std::atoi(p.second.c_str());
                    else if (p.first == "continue_owner") w.owner = p.second;
                    else if (p.first == "continue_left") w.left = std::strtoll(p.second.c_str(), nullptr, 10);
                    else if (p.first != "result") w.meta.push_back(p);
                }
                w.ok = !w.save.empty();
            }
            return w;
        }

        static int64_t UnixMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        }

        // The time from a waiting run's end (Save and Quit, the Main Menu, a crash) to now, in ticks: the run's timer
        // counts it. (A demo of before 0.72 says its end to the second.) None where the computer's clock says a time
        // before the run was left: it was set back since, by `back` ms at least (a few seconds: the clock's own
        // corrections), which META says (clock_back, added up: NoteClock).
        static uint32_t AwayTicks(const Waiting &w, int64_t &back)
        {
            const int64_t left = w.left > 0 ? w.left : w.end.empty() ? 0 : (int64_t)FromUtc(w.end) * 1000;
            const int64_t ms = left > 0 ? UnixMs() - left : 0;
            back = ms < -5000 ? -ms : 0;
            if (back) Log("Input: the clock says %.0f s before the run was left: it was set back; no time away is counted", back / 1000.0);
            return ms > 0 ? (uint32_t)std::min<int64_t>(ms * Tick::RATE / 1000, 0x7FFFFFFF) : 0;
        }

        static void NoteClock(int64_t back)
        {
            if (back > 0) SetMeta("clock_back", std::to_string(std::strtoll(GetMeta("clock_back").c_str(), nullptr, 10) + back));
        }

        // A run's time at its waiting demo's end, in ticks (Index::RunTimer).
        static uint64_t TimeOf(const Waiting &w)
        {
            uint64_t start = 0, away = 0;
            for (const auto &p : w.meta)
            {
                if (p.first == "timer_start") start = std::strtoull(p.second.c_str(), nullptr, 10);
                else if (p.first == "timer_away") away = std::strtoull(p.second.c_str(), nullptr, 10);
            }
            return (w.tick > start ? w.tick - start : 0) + away;
        }
        static uint32_t g_carried = 0;           // such a run going on in a demo of its own: its time until then (CarryOn)
        static int64_t g_carriedBack = 0;        // ... and its clock's setting back

        // INPT with the END event alone, at a tick: where the playback of a partial demo ends.
        static Demo::Chunk EndChunk(uint32_t tick)
        {
            std::string data;
            Demo::PutVarint(data, tick);   // the chunk's first event's tick
            Demo::PutVarint(data, 0);      // its ticks since the one before
            data += (char)END;
            Demo::PutVarint(data, 0);      // no arguments
            return Demo::Chunk{"INPT", data};
        }

        // The profile's own list of the demo that waits for its Continue: the file's name and the CRC-32C of its
        // bytes, in the profile's folder (rewind_waiting.txt). A demo is this profile's waiting run only if it is the
        // one listed: its META's continue_owner alone doesn't make it so (that mark is in every partial demo the
        // profile gave away, so a stranger's demo could carry it and be gone on with, or finished, as the player's).
        static std::string WaitingList() { return Profiles::Folder(Profiles::ActiveId()) + "rewind_waiting.txt"; }

        static std::string FileCrc(const std::string &path)
        {
            std::string bytes;
            if (!Files::Exists(path) || !Demo::ReadFile(path, bytes) || bytes.size() > Demo::MAX_FILE) return std::string();
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", (unsigned)Demo::Crc32c(bytes.data(), bytes.size(), 0));
            return text;
        }

        static std::string BaseName(const std::string &path)
        {
            size_t slash = path.find_last_of("/\\");
            return slash == std::string::npos ? path : path.substr(slash + 1);
        }

        static void ListWaiting(const std::string &demo)
        {
            const std::string line = BaseName(demo) + "\t" + FileCrc(demo) + "\n", path = WaitingList();
            FILE *f = std::fopen((path + ".tmp").c_str(), "wb");
            if (!f) return;
            bool written = std::fwrite(line.data(), 1, line.size(), f) == line.size();
            if (std::fclose(f) == 0 && written) Files::Replace(path + ".tmp", path);
        }

        bool OwnWaiting(const std::string &demo)
        {
            std::string list;
            // (A profile of before 0.61 has no list yet: its waiting run is known by the mark, this once.)
            if (!Files::Exists(WaitingList())) return true;
            if (!Demo::ReadFile(WaitingList(), list) || list.size() > 4096) return false;
            size_t tab = list.find('\t'), end = list.find('\n');
            if (tab == std::string::npos || end == std::string::npos || end < tab) return false;
            return list.substr(0, tab) == BaseName(demo) && list.substr(tab + 1, end - tab - 1) == FileCrc(demo) && end - tab - 1 == 8;
        }

        // ---- A crash: the run's demo goes on in the next game
        //
        // FTL's Continue after a crash loads the run's last save, so the demo can go on as after the main menu: the
        // journal is a partial demo up to where it was written (its last flush), and its playback goes to the main menu
        // there (LEAVE 2: the game crashed) and loads the run's last save, which its own game made too (the input up to
        // that save is in the journal: each save flushes it). The note beside the journal (written again at every
        // flush) says how far it was written, the save, and META as it stood: META isn't in a journal.
        //
        // A run that was over when the game died (the game over screen had opened: NoteRunOver) is finished: the next
        // start writes its demo with its result, and no Continue goes on in it, whatever save is there by then.

        static std::string NoteFile() { return g_path + ".part.save"; }

        static void NoteJournal()
        {
            if (g_mode != Mode::Record || !g_demo || (g_lastSaveCrc.empty() && g_over.empty()) || !g_journal.file) return;
            PairList pairs = {{"journal", std::to_string(g_journal.size)},
                              {"tick", std::to_string(g_journaledAt)},
                              {"save", g_lastSaveCrc},
                              {"closing", g_closingSave ? "1" : "0"},
                              {"start", g_startUtc},
                              {"end", UtcNow()},
                              {"left", std::to_string(UnixMs())},
                              {"seed", std::to_string(g_seed)},
                              {"sessions", std::to_string(g_sessions)},
                              {"saves", std::to_string(g_saveCount)},
                              {"named", g_name ? "1" : "0"}};
            if (!g_over.empty()) pairs.emplace_back("over", g_over);
            PairList meta = g_meta;
            for (const auto &entry : Recorder::Description())
            {
                auto same = [&](const std::pair<std::string, std::string> &p) { return p.first == entry.first; };
                auto at = std::find_if(meta.begin(), meta.end(), same);
                if (at != meta.end()) at->second = entry.second;
                else meta.push_back(entry);
            }
            for (const auto &p : meta) pairs.emplace_back("meta." + p.first, p.second);
            // (Written whole or not at all: a crash while it is written leaves the one before.)
            const std::string bytes = Demo::Pairs(pairs), path = NoteFile();
            FILE *f = std::fopen((path + ".tmp").c_str(), "wb");
            if (!f) return;
            bool written = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
            if (std::fclose(f) == 0 && written) Files::Replace(path + ".tmp", path);
        }

        // (Before a demo is written from the journal: a game that dies just after leaves no journal to go on with.)
        static void DropNote()
        {
            g_lastSaveCrc.clear();
            g_over.clear();
            if (g_demo) std::remove(NoteFile().c_str());
        }

        void NoteRunOver(const std::string &result)
        {
            if (g_mode != Mode::Record || !g_demo) return;
            g_over = result;
            if (!result.empty())
            {
                Journal();   // (at once: the box that asks for the name may stay open for long, and no tick runs then)
                Log("Input: the run is over (%s) at tick %u: its demo is finished with that from here on", result.c_str(), RunTick());
            }
            // (FTL's Restart: the new run has no save yet. The note of before stays until it has one: a crash until
            // then leaves the demo to the end of the run before.)
            else g_lastSaveCrc.clear();
        }

        void NoteMeta() { NoteJournal(); }

        void NoteGameSave(bool closing)
        {
            if (g_mode != Mode::Record || !g_demo) return;
            std::string crc = FileCrc(FileHelper::getSaveFile());
            if (crc.empty()) return;
            g_lastSaveCrc = crc;
            g_closingSave = closing;
            Journal();   // (the input up to the save, and the note)
        }

        // INPT with one event alone, at a tick.
        static Demo::Chunk EventChunk(uint32_t tick, int kind, std::initializer_list<int> args)
        {
            std::string data;
            Demo::PutVarint(data, tick);   // the chunk's first event's tick
            Demo::PutVarint(data, 0);      // its ticks since the one before
            data += (char)kind;
            Demo::PutVarint(data, (uint64_t)args.size());
            for (int arg : args) Demo::PutSigned(data, arg);
            return Demo::Chunk{"INPT", data};
        }

        std::string RecoverJournal(const std::string &journal)
        {
            const std::string note = journal + ".save", demo = journal.substr(0, journal.size() - std::min<size_t>(5, journal.size()));
            std::string bytes;
            PairList pairs, meta;
            bool read = Files::Exists(note) && Demo::ReadFile(note, bytes) && bytes.size() <= Demo::MAX_SUMMARY && Demo::ParsePairs(bytes, pairs);
            auto get = [&](const char *key) {
                for (const auto &p : pairs)
                {
                    if (p.first == key) return p.second;
                }
                return std::string();
            };
            const std::string save = get("save"), now = FileCrc(FileHelper::getSaveFile()), over = get("over");
            const bool finished = over == "victory" || over == "defeat";   // (the run was over: no save of it counts)
            const uint64_t size = std::strtoull(get("journal").c_str(), nullptr, 10);
            uint64_t length = 0;
            if (FILE *f = std::fopen(journal.c_str(), "rb"))
            {
                if (std::fseek(f, 0, SEEK_END) == 0 && std::ftell(f) > 0) length = (uint64_t)std::ftell(f);
                std::fclose(f);
            }
            const char *why = !read ? "no note of the run's last save" : (save.empty() && !finished) || size < 10 ? "its note is no note"
                            : length < size ? "it is shorter than its note says"
                            : !finished && save != now ? "the run's save isn't the one it noted" : nullptr;
            if (why)
            {
                if (read) Log("Input: the journal %s can't go on in the next session: %s", journal.c_str(), why);
                std::remove(note.c_str());
                return std::string();
            }
            const bool closing = get("closing") == "1";
            const uint32_t tick = (uint32_t)std::strtoul(get("tick").c_str(), nullptr, 10);
            // (Closed: as SuspendRecording has it. Crashed: after the journal's last tick, the playback in step to it.)
            const uint32_t ticks = closing ? tick : tick + 1;
            for (const auto &p : pairs)
            {
                if (p.first.compare(0, 5, "meta.") == 0) meta.emplace_back(p.first.substr(5), p.second);
            }
            if (finished)
            {
                // (As StopRecording would have written it then: to the note's tick, with its name if one was entered.)
                const Demo::Chunk chunk = MetaChunk(get("start"), get("end"), (uint32_t)std::strtoul(get("seed").c_str(), nullptr, 10), tick,
                                                    std::atoi(get("sessions").c_str()), over, meta);
                std::string error, target = get("named") == "1" ? Named(demo, chunk) : demo;
                if (!Demo::Finish(journal, target, chunk, error, {EndChunk(tick)}, (size_t)size))
                {
                    Log("Input: the journal %s of a run that was over is NOT written as its demo (%s)", journal.c_str(), error.c_str());
                    return std::string();
                }
                std::remove(journal.c_str());
                std::remove(note.c_str());
                if (target != demo) std::remove(demo.c_str());   // (the partial demo of its sessions before)
                Log("Input: the journal %s is the demo %s of a run that was over (%s), to tick %u", journal.c_str(), target.c_str(),
                    over.c_str(), tick);
                return target;
            }
            meta.emplace_back("continue_save", save);
            meta.emplace_back("continue_owner", Profiles::Owner());
            if (!get("left").empty()) meta.emplace_back("continue_left", get("left"));
            meta.emplace_back("saves", get("saves"));
            Demo::Chunk chunk = MetaChunk(get("start"), get("end"), (uint32_t)std::strtoul(get("seed").c_str(), nullptr, 10), ticks,
                                          std::atoi(get("sessions").c_str()), "partial", meta);
            std::string error, target = get("named") == "1" ? Named(demo, chunk) : demo;
            std::vector<Demo::Chunk> extra = {closing ? EventChunk(ticks, LEAVE, {}) : EventChunk(ticks, LEAVE, {2}), EndChunk(ticks)};
            bool written = Demo::Finish(journal, target, chunk, error, extra, (size_t)size);
            if (written)
            {
                std::remove(journal.c_str());
                std::remove(note.c_str());
                if (target != demo) std::remove(demo.c_str());   // (the partial demo of its sessions before)
                ListWaiting(target);
            }
            if (written)
                Log("Input: the journal %s is the partial demo %s, to tick %u (the run %s): it waits for Continue (save %s)",
                    journal.c_str(), target.c_str(), ticks, closing ? "saved as the game closed" : "crashed", save.c_str());
            else
                Log("Input: the journal %s is NOT written as a partial demo (%s)", journal.c_str(), error.c_str());
            return written ? target : std::string();
        }

        // The run was saved and left: the partial demo, from the journal (which goes). Leaving by closing the game is
        // recorded (LEAVE): a playback, which never closes the game, goes to the main menu there.
        bool SuspendRecording(const std::string &saveCrc, bool closing)
        {
            if (g_mode != Mode::Record || !g_demo) return false;
            DropNote();   // (first: see StopRecording)
            if (closing) Add(LEAVE, {});
            SettleLost();
            g_lastSave.clear();   // (a session after this one begins with its save whole)
            Journal();
            g_journal.Close();
            PairList meta = g_meta;
            meta.emplace_back("continue_save", saveCrc);
            meta.emplace_back("continue_owner", Profiles::Owner());
            meta.emplace_back("continue_left", std::to_string(UnixMs()));
            meta.emplace_back("saves", std::to_string(g_saveCount));
            Demo::Chunk chunk = MetaChunk(g_startUtc, UtcNow(), g_seed, RunTick(), g_sessions, "partial", meta);
            std::string error, target = g_name ? Named(g_path, chunk) : g_path;
            bool written = Demo::Finish(g_path + ".part", target, chunk, error, {EndChunk(RunTick())});
            if (written) std::remove((g_path + ".part").c_str());
            if (written && target != g_path) std::remove(g_path.c_str());
            g_written = written ? target : std::string();
            if (written) ListWaiting(target);
            Log("Input: recording to %s suspended at tick %u: the run is saved (%s) for Continue; %s", target.c_str(), RunTick(),
                saveCrc.c_str(), written ? "a partial demo" : ("NOT written as a partial demo (" + error + "), its journal kept").c_str());
            g_mode = Mode::Off;
            g_demo = false;
            return written;
        }

        // Continue, in CApp::OnLoop (WorldManager::LoadGame's hook): the partial demo takes the next session, a journal
        // again. Its ticks go on from the last: the load is the input before the tick after the one the recording
        // stopped at, which is when a playback, at the main menu by then, chooses Continue.
        bool ResumeRecording(const std::string &demo)
        {
            Waiting w = ReadWaiting(demo);
            std::vector<Demo::Chunk> chunks;
            bool complete = false;
            std::string error;
            // (Where the run can't go on in this demo it goes on in one of its own, CarryOn, with its time until then,
            // and this one is finished as it stands.)
            int64_t back = 0;
            const uint32_t away = w.ok ? AwayTicks(w, back) : 0;
            g_carried = w.ok ? (uint32_t)std::min<uint64_t>(TimeOf(w) + away, 0x7FFFFFFF) : 0;
            g_carriedBack = back;
            if (!w.ok || !Demo::Read(demo, chunks, complete, error) || !complete)
            {
                Log("Input: %s is no partial demo to go on with (%s)", demo.c_str(), w.ok ? error.c_str() : "no continue_save");
                if (w.ok) FinishWaiting(demo, "split");
                return false;
            }
            // (A demo another version of Rewind began, or a game of other rules, can't go on in this one: it plays
            // as that build played, and a demo of two builds plays as neither. It is finished as it stands, and the
            // run goes on in a demo of its own. Another FTL build of the same rules goes on: 1.6.9's run continued in
            // 1.6.22 plays alike in either.)
            PairList head, ours = Head();
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "HEAD") Demo::ParsePairs(chunk.data, head);
            }
            for (const char *key : {"rewind", "rules"})
            {
                std::string theirs, mine;
                for (const auto &p : head) if (p.first == key) theirs = p.second;
                for (const auto &p : ours) if (p.first == key) mine = p.second;
                if (std::string(key) == "rules")
                {
                    theirs = Rules(head);
                    mine = Rules(ours);
                }
                if (theirs == mine) continue;
                Log("Input: %s was begun with %s %s, this is %s: it is finished as it stands, the run goes on in a demo of its own",
                    demo.c_str(), key, theirs.c_str(), mine.c_str());
                FinishWaiting(demo, "split");   // (CarryOn: the demo the run goes on in names it)
                return false;
            }
            // The journal: the demo's chunks without its META and its END event (the last chunk, as Suspend wrote it).
            if (!chunks.empty() && chunks.back().tag == "INPT" && chunks.back().data == EndChunk(w.tick).data) chunks.pop_back();
            if (!g_journal.Open(demo + ".part"))
            {
                Log("Input: can't write the journal of %s", demo.c_str());
                FinishWaiting(demo, "split");
                return false;
            }
            g_carried = 0;
            g_carriedBack = 0;
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "META") continue;
                bool compress = chunk.tag == "INPT" || chunk.tag == "LOGS" || chunk.tag == "INDX" || chunk.tag == "INIT";
                g_journal.Append(chunk, compress);
            }
            g_mode = Mode::Record;
            g_frozen = false;
            g_worldFromPlayback = false;
            g_demo = true;
            g_path = demo;
            g_written.clear();
            g_name = true;   // (a partial demo: the recorder's)
            g_events.clear();
            g_sync.clear();
            g_journaledEvents = g_journaledSync = 0;
            g_ended = false;
            g_origin = Tick::Count() - (w.tick + 1);
            g_journaledAt = RunTick();
            g_lastSaveCrc.clear();   // (until the session's load: the partial demo waits until then)
            g_closingSave = false;
            g_over.clear();
            g_startUtc = w.start;
            g_seed = w.seed;
            g_saveCount = w.saves;
            g_sessions = w.sessions + 1;
            g_meta = w.meta;
            Index::Reset();
            Index::Prior(chunks);   // (the summary is the whole run's)
            g_lost = 0;
            Index::NoteAway(away);   // (up to now, by the computer's clock; the load that follows is the session's)
            NoteClock(back);
            Tick::ClockFromHere();
            RecordSettings();
            Log("Input: recording to %s resumed at tick %u (session %d)", demo.c_str(), RunTick(), g_sessions);
            return true;
        }

        std::string WaitingFor(const std::string &demo) { return ReadWaiting(demo).save; }

        void CarryOn(const std::string &demo)
        {
            if (g_mode != Mode::Record || !g_demo) return;
            std::vector<Demo::Chunk> chunks;
            std::string error;
            PairList meta;
            if (Demo::ReadStart(demo, chunks, error))
            {
                for (const Demo::Chunk &chunk : chunks)
                {
                    if (chunk.tag == "META") Demo::ParsePairs(chunk.data, meta);
                }
            }
            size_t slash = demo.find_last_of("/\\");
            SetMeta("continues", slash == std::string::npos ? demo : demo.substr(slash + 1));
            for (const auto &p : meta)
            {
                if (p.first == "cycle_code") SetMeta(p.first, p.second);
            }
            // (The run's time goes on too: all of it until now is time this demo has no ticks for.)
            if (g_carried) SetMeta("timer_before", std::to_string(g_carried));
            Index::NoteAway(g_carried);
            NoteClock(g_carriedBack);
            g_carried = 0;
            g_carriedBack = 0;
            Log("Input: the run goes on from %s%s", demo.c_str(), meta.empty() ? " (its META can't be read)" : "");
        }

        // A partial demo whose run was given up (a new run, or another save): written once more, as finished.
        bool FinishWaiting(const std::string &demo, const std::string &result)
        {
            Waiting w = ReadWaiting(demo);
            std::string error = "it is no partial demo";
            bool written = w.ok && Demo::Finish(demo, demo, MetaChunk(w.start, w.end, w.seed, w.tick, w.sessions, result, w.meta), error);
            Log("Input: the partial demo %s %s (%s)%s", demo.c_str(), written ? "finished" : "NOT finished", result.c_str(),
                written ? "" : (": " + error).c_str());
            return written;
        }

        std::string RecordingPath() { return g_mode == Mode::Record && g_demo ? g_path : std::string(); }
        std::string WrittenDemo() { return g_written; }

        std::string SetDemoMeta(const std::string &demo, const PairList &entries)
        {
            std::vector<Demo::Chunk> chunks;
            std::string error;
            PairList meta;
            bool read = Demo::ReadStart(demo, chunks, error);
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "META") read = Demo::ParsePairs(chunk.data, meta);
            }
            if (!read || meta.empty())
            {
                Log("Input: can't set the META of %s (%s)", demo.c_str(), error.empty() ? "it has none" : error.c_str());
                return "";
            }
            for (const auto &entry : entries)
            {
                auto same = [&](const std::pair<std::string, std::string> &p) { return p.first == entry.first; };
                auto at = std::find_if(meta.begin(), meta.end(), same);
                if (at != meta.end()) at->second = entry.second;
                else meta.push_back(entry);
            }
            // (Named for its new META: a player given now is in its name.)
            Demo::Chunk chunk{"META", Demo::Pairs(meta)};
            std::string target = Named(demo, chunk);
            bool written = Demo::Finish(demo, target, chunk, error);
            if (written && target != demo) std::remove(demo.c_str());
            if (!written) Log("Input: can't write %s (%s)", target.c_str(), error.c_str());
            return written ? target : std::string();
        }

        static bool WriteFile(const std::string &path, const std::string &bytes)
        {
            FILE *f = std::fopen(path.c_str(), "wb");
            if (!f) return false;
            bool written = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
            return std::fclose(f) == 0 && written;
        }

        // The continue file of a playback: its saves (the run's autosaves, Save and Quit) go there and its Continue
        // loads from there, so the player's own save stays as it was (FileHelper::getSaveFile's hook). In the active
        // profile's folder of Rewind's: FTL's own profile's game folder is FTL's, which gets none of Rewind's files.
        std::string PlaybackSaveFile() { return Profiles::Folder(Profiles::ActiveId()) + "rewind_playback.sav"; }

        // Continue, in WorldManager::LoadGame's hook: the run goes on from the save as at a seed, with what carries over
        // between runs put back and the generators seeded (LoadGame itself runs the ships for a moment and draws
        // numbers). A recording records the seed and the save (LOAD, and INIT with the file); a playback has them
        // from its LOAD.
        static bool g_reloading = false;   // a playback between a checkpoint's LEAVE and its load (Reloading)

        // ---- The profile's unlocked ships
        //
        // A run must play the same whatever its player's profile holds: a demo has nothing of the profile, and is
        // watched with anyone's. FTL asks the profile in two places of a run. Arriving at a beacon of sector 5 with a
        // Kestrel unlocks the Engi cruiser, and an event with <unlockShip> unlocks its ship, unless the profile has
        // that ship already; where it does unlock one (ScoreKeeper::UnlockShip, which shows FTL's notice of it), a
        // line saying so goes under the event's text (WorldManager::CreateLocation, UpdateLocation). The box is laid
        // out for its text, and the state hash holds it: with the line, a run would play by its player's profile.
        //
        // So the line goes again before the box is made (BeforeChoiceBox, from WorldManager::CreateChoiceBox's hook,
        // after UnlockAsked from UnlockShip's): the ship is unlocked and FTL's notice shows, the event reads as it
        // does for a player who has the ship. A playback has every ship unlocked while it plays (ApplyShips), so FTL
        // never comes to that line there; the watching player's own table is back when it stops (StopPlayback).
        //
        // A demo of before 0.69 has the line where its player didn't have the ship. A place where FTL may have asked
        // is noted as a playback passes it: an event box that opens in sector 5 of a Kestrel's run, or for an event
        // that unlocks a ship. Where the playback then differs from the recording close after such a place, the ship
        // is taken as locked when the run began, until the run unlocks it (the line stays in a playback: FTL's own
        // way), and whoever plays the demo goes there again from a save (OtherUnlocks: the player's seek, the
        // verify's run). If that doesn't get it past that tick, the ship is as before, and the difference is one as
        // any other.
        static int64_t ShipsNow()
        {
            const auto &table = G_->GetScoreKeeper()->unlocked;
            int64_t ships = 0;
            for (size_t s = 0; s < table.size() && s < (size_t)SHIPS; ++s)
            {
                for (size_t l = 0; l < table[s].size() && l < (size_t)LAYOUTS; ++l)
                {
                    if (table[s][l]) ships |= (int64_t)1 << (s * LAYOUTS + l);
                }
            }
            return ships;
        }

        static void SetShip(int ship, int layout, bool unlocked)
        {
            auto &table = G_->GetScoreKeeper()->unlocked;
            if (ship < (int)table.size() && layout < (int)table[ship].size()) table[ship][layout] = unlocked;
        }

        static const char *ShipName(int ship)
        {
            static const char *const NAMES[SHIPS] = {"Kestrel", "Stealth", "Mantis", "Engi", "Federation", "Slug", "Rock",
                                                     "Zoltan", "Crystal", "Lanius", "slot 11", "slot 12"};
            return ship >= 0 && ship < SHIPS ? NAMES[ship] : "?";
        }

        static std::string ShipsText(int64_t ships)
        {
            std::string out;
            for (int s = 0; s < SHIPS; ++s)
            {
                std::string layouts;
                for (int l = 0; l < LAYOUTS; ++l)
                {
                    if (ships >> (s * LAYOUTS + l) & 1) layouts += "ABC"[l];
                }
                if (!layouts.empty()) out += (out.empty() ? "" : ", ") + std::string(ShipName(s)) + " " + layouts;
            }
            return out.empty() ? "none" : out;
        }

        static void ResetUnlocks()
        {
            g_unlocks = Unlocks{};
            for (uint32_t &tick : g_unlocks.unlockedAt) tick = NO_ACTION;
            g_boxOpen = false;
            g_boxEvent = nullptr;
        }

        // A demo's playback over: the table as the watching player's game had it before (as their profile's file has
        // it, read again just before: but that leaves alone what a file never sets, the table's unused slots for one).
        static void PutShipsBack()
        {
            if (g_playersShips < 0) return;
            for (int s = 0; s < SHIPS; ++s)
            {
                for (int l = 0; l < LAYOUTS; ++l) SetShip(s, l, (g_playersShips >> (s * LAYOUTS + l) & 1) != 0);
            }
            g_playersShips = -1;
        }

        Unlocks KeptUnlocks() { return g_unlocks; }
        void PutBackUnlocks(const Unlocks &unlocks) { g_unlocks = unlocks; }

        void ShipsAgain()
        {
            WorldManager *world = G_->GetWorld();
            if (g_mode != Mode::Play || !world || !world->bStartedGame) return;
            ApplyShips(false, true);
        }

        // A playback's start and each of its loads: every ship's layout A unlocked, whatever the watching player has,
        // but those a demo of before 0.69 is taken to have had locked and its run hasn't unlocked before then. (At the
        // start too: a demo that begins in the main menu, as the tests' do, starts its run with no load.)
        static void ApplyShips(bool load, bool restored)
        {
            if (!g_demoPlayed || g_takenOver) return;
            const int64_t before = ShipsNow();
            // (FTL's ten ships: the table's two unused slots stay as they are, which a profile read from its file
            // leaves alone too.)
            const uint32_t tick = RunTick();
            for (int s = 0; s < 10; ++s) SetShip(s, 0, !(g_unlocks.locked >> s & 1) || g_unlocks.unlockedAt[s] < tick);
            const int64_t now = ShipsNow();
            if (now != before && restored)
                Log("Input: after the restore at tick %u the ships unlocked are: %s (the keyframe had %s)", tick, ShipsText(now).c_str(), ShipsText(before).c_str());
            else if (now != before && load)
                Log("Input: save %d is loaded with the ships unlocked: %s (the game had %s)", g_loadIndex, ShipsText(now).c_str(), ShipsText(before).c_str());
            else if (now != before)
                Log("Input: the playback begins with the ships unlocked: %s (the game had %s)", ShipsText(now).c_str(), ShipsText(before).c_str());
        }

        // ScoreKeeper::UnlockShip's hook, as FTL calls it for a ship's first layout during a run: one of the two places
        // is about to add its line to the event's text. (Whether or not the ship is unlocked then: a run with a typed
        // seed unlocks none, and FTL adds the line all the same.)
        void UnlockAsked(int ship, int layout)
        {
            WorldManager *world = G_->GetWorld();
            CApp *app = G_->GetCApp();
            if (layout != 0 || ship < 0 || !world || !world->bStartedGame || !app || app->menu.bOpen) return;
            g_unlockLine = true;
        }

        // WorldManager::CreateChoiceBox's hook, before the box is made from the event's text: the line FTL has just
        // added for an unlock is taken off again (" \n\n" and the event's own unlock text, or the Engi cruiser's).
        void BeforeChoiceBox(LocationEvent *event)
        {
            if (!g_unlockLine) return;
            g_unlockLine = false;
            // (A playback plays as its recording did: with every ship unlocked FTL adds no line, and where one is
            // taken as locked, a demo of before 0.69, the recording had the line.)
            if (!event || (g_mode == Mode::Play && !g_takenOver)) return;
            std::string text = event->text.GetText();
            std::vector<std::string> lines;
            if (event->unlockShip >= 0) lines.push_back(event->unlockShipText.GetText());
            lines.push_back(G_->GetTextLibrary()->GetText("circle_ship"));
            int removed = 0;
            for (int pass = 0; pass < 2; ++pass)
            {
                for (const std::string &line : lines)
                {
                    const std::string suffix = " \n\n" + line;
                    if (line.empty() || text.size() < suffix.size() || text.compare(text.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
                    text.erase(text.size() - suffix.size());
                    ++removed;
                }
            }
            if (!removed)
            {
                Log("Input: a ship was unlocked at tick %u, but its line is NOT under the event's text: left as it is", RunTick());
                return;
            }
            event->text.data = text;
            event->text.isLiteral = true;
            Log("Input: a ship is unlocked at tick %u: its line taken off the event's text (%d), which reads as for a player who has the ship",
                RunTick(), removed);
        }

        // ScoreKeeper::UnlockShip's hook, where it is about to unlock a layout: in a playback, where its run unlocks a
        // ship that was taken as locked (the loads after it have the ship).
        void NoteUnlock(int ship, int layout)
        {
            if (g_mode != Mode::Play || g_takenOver || !g_demoPlayed || layout != 0 || ship < 0 || ship >= SHIPS) return;
            WorldManager *world = G_->GetWorld();
            // (Not the profile read from its file, nor a ship it has.)
            if (!world || !world->bStartedGame || (ShipsNow() >> (ship * LAYOUTS) & 1)) return;
            if (RunTick() >= g_unlocks.unlockedAt[ship]) return;
            g_unlocks.unlockedAt[ship] = RunTick();
            Log("Input: the run unlocks the %s at tick %u", ShipName(ship), RunTick());
        }

        static void NoteSite(int ship)
        {
            Unlocks &u = g_unlocks;
            if (ship < 0 || ship >= SHIPS || (u.tried >> ship & 1)) return;
            const uint32_t tick = RunTick();
            for (int i = 0; i < u.siteCount; ++i)
            {
                if (u.sites[i].tick == tick && u.sites[i].ship == ship) return;   // (passed again, after a seek back)
            }
            if (u.siteCount == Unlocks::SITES)
            {
                for (int i = 1; i < Unlocks::SITES; ++i) u.sites[i - 1] = u.sites[i];
                --u.siteCount;
            }
            u.sites[u.siteCount].tick = tick;
            u.sites[u.siteCount].ship = ship;
            ++u.siteCount;
        }

        // After a tick of such a demo's playback: an event box that opened in it is a place where FTL may have asked
        // the profile (the conditions of CreateLocation and UpdateLocation, but for the profile's answer).
        static void NoteUnlockSites()
        {
            if (!g_demoPlayed) return;
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world && world->bStartedGame ? world->commandGui : nullptr;
            const bool open = gui && gui->choiceBox.bOpen;
            const void *event = open ? (const void *)world->lastLocationEvent : nullptr;
            const bool opened = open && (!g_boxOpen || event != g_boxEvent);
            g_boxOpen = open;
            g_boxEvent = event;
            if (!opened) return;
            for (LocationEvent *e : {world->lastLocationEvent, world->baseLocationEvent})
            {
                if (e && e->unlockShip >= 0) NoteSite(e->unlockShip);
            }
            ShipManager *ship = world->playerShip ? world->playerShip->shipManager : nullptr;
            if (gui->starMap && gui->starMap->worldLevel == 4 && ship &&
                ship->myBlueprint.blueprintName.find("PLAYER_SHIP_HARD") != std::string::npos)
                NoteSite(3);   // (the Engi cruiser)
        }

        // (After FreshCounters, at a load whose counters the cut doesn't say: the beam side as the trial has it.)
        static void GuessSide()
        {
            const Unlocks &u = g_unlocks;
            int side = u.sideLoad == g_loadIndex ? u.side : 0;
            if (side) CarryOver::SetCounters(side, 0);
            g_guessAt = g_loadIndex;
            g_beamFired = false;
            Log("Input: the cut doesn't say FTL's counters at this Continue (save %d, tick %u): beam side %d%s", g_loadIndex, RunTick(), side,
                side ? ", on trial" : ", as a new FTL has it");
        }

        // ---- The event text size of a demo that doesn't say it, and the event choices ----

        // The save a load's session began with: its own, or (a checkpoint's load, after LEAVE 1) the one the
        // checkpoints before it go back to. FTL's event text size stays through a session's checkpoints.
        static int SessionOf(long load)
        {
            if (load < 0 || load >= (long)g_events.size() || g_events[(size_t)load].kind != LOAD) return -1;
            size_t at = (size_t)load;
            for (;;)
            {
                bool left = false, checkpoint = false;
                long before = -1;
                for (size_t i = at; i-- > 0;)
                {
                    const Event &e = g_events[i];
                    if (e.kind == LOAD)
                    {
                        before = (long)i;
                        break;
                    }
                    if (e.kind != LEAVE || left) continue;
                    left = true;   // (the one just before the load says how the run was left)
                    checkpoint = e.count > 0 && e.args[0] == 1;
                }
                if (!checkpoint || before < 0) return g_events[at].args[0];
                at = (size_t)before;
            }
        }

        // The recording says the event text size at that load (its options as last said before it: since 0.71).
        static bool TextSaid(long load)
        {
            for (long i = std::min(load, (long)g_events.size()); i-- > 0;)
            {
                if (g_events[(size_t)i].kind == OPTIONS) return g_events[(size_t)i].count >= 5;
            }
            return false;
        }

        // (The playback's last load at or before a tick: -1 none.)
        static long LoadBefore(uint32_t tick)
        {
            long load = -1;
            for (size_t i = 0; i < g_events.size() && g_events[i].tick <= tick; ++i)
            {
                if (g_events[i].kind == LOAD) load = (long)i;
            }
            return load;
        }

        // What a playback takes for a session's size: OtherUnlocks's guess, or what stayed for it before.
        static int GuessedText(int session)
        {
            const Unlocks &u = g_unlocks;
            if (u.textLoad == session) return u.text;
            for (int i = u.textCount; i-- > 0;)
            {
                if (u.texts[i].load == session) return u.texts[i].text;
            }
            return 0;
        }

        // BeforeLoad, a playback's, where the demo doesn't say the size. A checkpoint's load in line: the game has
        // the size its session came here with (its start's, and the hotkeys' steps since), noted for a load of it
        // out of line. A session's start, or a load out of line: the size noted there, else the session's guess.
        static void GuessTextSize()
        {
            ChoiceBox *box = EventBox();
            if (!box || !g_demoPlayed || g_takenOver || g_loadEvent < 0 || g_loadEvent >= (long)g_events.size() ||
                g_events[(size_t)g_loadEvent].kind != LOAD || TextSaid(g_loadEvent))
                return;
            if (g_reloading && !g_directLoad)
            {
                g_textAt[g_loadIndex] = box->fontSize;
                return;
            }
            KeepOptions();   // (the watching player's own, for when the playback stops: a demo with no options before its load)
            const int session = SessionOf(g_loadEvent), number = GuessedText(session);
            const auto known = g_textAt.find(g_loadIndex);
            // (A new FTL for sure: the demo's first load, and one after a crash.)
            bool fresh = true;
            for (long i = g_loadEvent; i-- > 0;)
            {
                const Event &e = g_events[(size_t)i];
                if (e.kind == LEAVE)
                {
                    fresh = e.count > 0 && e.args[0] == 2;
                    break;
                }
                if (e.kind == LOAD)
                {
                    fresh = false;
                    break;
                }
            }
            int size;
            const char *why;
            if (!g_directLoad && g_loadIndex == session)
            {
                // (The session's start in line.)
                size = number ? TEXT_SIZES[number] : fresh ? TEXT_OWN : box->fontSize;
                why = number ? ", on trial" : fresh ? ", as a new FTL has it" : ", as the playback has it";
            }
            else if (known != g_textAt.end())
            {
                size = known->second;
                why = ", as the playback had it here before";
            }
            else
            {
                size = number ? TEXT_SIZES[number] : TEXT_OWN;
                why = number ? ", on trial" : ", as a new FTL has it (the playback hasn't been here in line)";
            }
            if (box->fontSize != size || number)
            {
                Log("Input: the demo doesn't say the event text size at this Continue (save %d, tick %u): %d%s (the game had %d)", g_loadIndex,
                    RunTick(), size, why, box->fontSize);
            }
            box->fontSize = size;
            g_textAt[g_loadIndex] = size;
        }

        // The demo's log's choice taken in a tick (-1: none).
        static int LoggedChoice(uint32_t tick)
        {
            const auto at = std::lower_bound(g_logChoices.begin(), g_logChoices.end(), std::pair<uint32_t, int>(tick, -1));
            return at != g_logChoices.end() && at->first == tick ? at->second : -1;
        }

        // ChoiceBox::GetChoice's hook, before FTL asks its event box (CommandGui::OnLoop, once a tick) what the
        // player's clicks and keys of this tick selected there. A playback: the choice the demo says for this tick
        // is the one selected, or none; what the playback's own input selected is counted where it isn't the same.
        void BeforeChoice(ChoiceBox *box)
        {
            if (g_mode != Mode::Play || g_takenOver || g_skipped || !box || box != EventBox()) return;
            const uint32_t now = RunTick();
            const int own = box->selectedChoice;
            int said = -1;
            bool fromLog = false;
            if (now >= g_saidFrom) said = g_choiceTick == now ? g_choiceSaid : -1;
            else
            {
                // (A demo of before 0.71: its log, as far as that has choices.)
                if (!g_demoPlayed || g_logChoices.empty() || now > g_logChoices.back().first) return;
                said = LoggedChoice(now);
                fromLog = true;
                if (!g_unlocks.byLog)
                {
                    if (said == own) return;
                    g_unlocks.logSite = now + 1;
                    static int noted = 0;
                    if (++noted <= 20)
                        Log("Input: tick %u: the playback's input takes event choice %d, the demo's log has %d there (0: none)", now, own + 1, said + 1);
                    return;
                }
            }
            if (said == own) return;
            // (One the game can't take here, a box that isn't open or a choice greyed out: the playback isn't where
            // the recording was, or the demo isn't a recording. None is taken.)
            // And one sooner than FTL lets a click or a key take one: its "brief delay" (ChoiceBox::MouseClick and
            // KeyDown: none in the box's first 0.3 s; a few ticks' margin, for where in the tick the box's time counts).
            const bool early = G_->GetSettings()->dialogKeys == 2 && box->openTime < 0.3f - 0.05f;
            const bool can = said < 0 || (box->bOpen && said < (int)box->choices.size() && box->choices[(size_t)said].type != 1 && !early);
            if (g_overruledFirst == NO_ACTION) g_overruledFirst = now;
            if (++g_overruled <= 20)
            {
                Log("Input: tick %u: %s event choice %d, the playback's input takes %d (0: none): %s", now,
                    fromLog ? "the demo's log has" : "the demo says", said + 1, own + 1,
                    can ? "the demo's is taken" : "the game can't take the demo's here, none is taken");
            }
            box->selectedChoice = can ? said : -1;
        }

        // ... and after: the box gave a choice. A recording says it (CH), as REWIND's play does for its fragment.
        void NoteChoice(ChoiceBox *box, int choice)
        {
            if (!box || box != EventBox() || choice < 0 || SaysOld()) return;
            if (g_mode == Mode::Record) Add(CHOICE, {choice});
            else if (g_mode == Mode::Play && g_takenOver) Take(CHOICE, {choice});
        }

        bool ByLog() { return g_mode == Mode::Play && g_demoPlayed && g_unlocks.byLog; }
        bool ByLogChanged() { return g_byLogChanged; }
        bool TextSizeChanged() { return g_textChanged; }
        std::string TrialTextSize() { return g_unlocks.textLoad >= 0 && g_unlocks.text ? std::to_string(TEXT_SIZES[g_unlocks.text]) : std::string(); }
        // (A guess by its number, for the log.)
        static std::string TextName(int number) { return number ? std::to_string(TEXT_SIZES[number]) : std::string("the one it began with"); }
        void ChoicesOverruled(unsigned &count, uint32_t &first)
        {
            count = g_overruled;
            first = g_overruledFirst;
        }

        bool OtherUnlocks(uint32_t tick)
        {
            if (g_mode != Mode::Play || g_takenOver || !g_demoPlayed) return false;
            Unlocks &u = g_unlocks;
            bool changed = false;
            g_lowEndChanged = g_sideChanged = g_textChanged = g_byLogChanged = false;
            if (u.logTrial)
            {
                u.logTrial = false;
                if (tick > u.logTick)
                    Log("Input: with the event choices as the demo's log has them the playback got past tick %u: it stays so", u.logTick);
                else
                {
                    Log("Input: with the event choices as the demo's log has them the playback differs at tick %u all the same: as before again", tick);
                    u.byLog = false;
                    changed = g_byLogChanged = true;
                }
            }
            if (u.trial >= 0)
            {
                if (tick > u.trialTick)
                    Log("Input: with the %s locked at the run's start the playback got past tick %u: it stays so", ShipName(u.trial), u.trialTick);
                else
                {
                    Log("Input: with the %s locked at the run's start the playback differs at tick %u all the same: unlocked again",
                        ShipName(u.trial), tick);
                    u.locked &= ~(1u << u.trial);
                    changed = true;
                }
                u.trial = -1;
            }
            if (u.lowEndTrial)
            {
                u.lowEndTrial = false;
                if (tick > u.lowEndTick)
                    Log("Input: as FTL's low-end mode played, the playback got past tick %u: it stays so", u.lowEndTick);
                else
                {
                    Log("Input: as FTL's low-end mode played, the playback differs at tick %u all the same: as before again", tick);
                    u.lowEnd = false;
                    changed = g_lowEndChanged = true;
                }
            }
            // (The newest place first, not long before: a state hash every two seconds, a click a moment after the box
            // opened, the box's log entry as it closes.)
            const uint32_t WINDOW = 600;
            for (int i = u.siteCount; i-- > 0;)
            {
                const int ship = u.sites[i].ship;
                if (u.sites[i].tick > tick || u.sites[i].tick + WINDOW < tick || (u.tried >> ship & 1)) continue;
                u.tried |= 1u << ship;
                u.locked |= 1u << ship;
                u.unlockedAt[ship] = NO_ACTION;
                u.trial = ship;
                u.trialTick = tick;
                Log("Input: the playback differs at tick %u, after a place (tick %u) where the run unlocks the %s if its player "
                    "didn't have it: the demo doesn't say, so that is tried", tick, u.sites[i].tick, ShipName(ship));
                return true;
            }
            // FTL's low-end mode, likewise, once: where the playback differs after a place that mode played otherwise.
            // (Any such place since the demo's last save was loaded: a load puts the game back as the recording had
            // it, the generators too.)
            uint32_t loaded = 0;
            for (const Event &e : g_events)
            {
                if (e.tick > tick) break;
                if (e.kind == LOAD) loaded = e.tick;
            }
            if (g_lowEndMayBe && !u.lowEndTried && u.lowEndSite > loaded && u.lowEndSite - 1 <= tick)
            {
                u.lowEndTried = u.lowEnd = u.lowEndTrial = g_lowEndChanged = true;
                u.lowEndTick = tick;
                Log("Input: the playback differs at tick %u, after a place (tick %u) that FTL's low-end mode played otherwise before "
                    "0.70: the demo doesn't say how it was recorded, so that is tried", tick, u.lowEndSite - 1);
                return true;
            }
            // FTL's beam side, likewise: the playback played on from a load where it was a guess, and a beam was fired.
            // (Each of the four, from that load again: a wrong side may play on past one beam and differ at a later
            // one, so the side that got furthest stays. With the right one the playback doesn't come here again.)
            if (g_guessAt >= 0 && g_beamFired)
            {
                if (u.sideLoad != g_guessAt)
                {
                    u.sideLoad = g_guessAt;
                    u.side = u.sideTried = u.sideBest = 0;
                    u.sideBestTick = tick;
                    u.sideDone = false;
                }
                else if (!u.sideDone && tick > u.sideBestTick)
                {
                    u.sideBest = u.side;
                    u.sideBestTick = tick;
                }
                if (!u.sideDone && u.sideTried < 3)
                {
                    ++u.sideTried;
                    u.side = (u.side + 1) % 4;
                    g_sideChanged = true;
                    g_countersAt.clear();   // (what loads in line found after that guess)
                    Log("Input: the playback differs at tick %u, after a beam: the cut doesn't say how FTL's beam side stood at its "
                        "load of save %d (its demo is one of before 0.70), so %d is tried", tick, u.sideLoad, u.side);
                    return true;
                }
                if (!u.sideDone)
                {
                    u.sideDone = true;
                    Log("Input: the playback differs at tick %u with every beam side of FTL's at the load of save %d: %d got furthest (tick %u) "
                        "and stays", tick, u.sideLoad, u.sideBest, u.sideBestTick);
                    if (u.side != u.sideBest)
                    {
                        u.side = u.sideBest;
                        g_countersAt.clear();
                        changed = g_sideChanged = true;
                    }
                }
            }
            // FTL's event text size, likewise: the playback plays this stretch from a session's start whose size
            // the demo doesn't say, and took an event's choice otherwise than the demo's log has it. (Each of the
            // four from the demo's save again; the one that got furthest stays. With the right one the playback
            // doesn't come here again.)
            const bool odd = u.logSite > 0 && u.logSite - 1 <= tick;
            const long load = LoadBefore(odd ? u.logSite - 1 : tick);
            int session = load >= 0 && !TextSaid(load) ? SessionOf(load) : -1;
            if (session >= 0 && !u.byLog && !odd && u.textLoad == session && u.textTried > 0 && !u.textDone)
            {
                // (With this size every choice was taken as the log has it: it is the recording's, and stays. What the
                // playback differs in now is something else.)
                u.textDone = true;
                Log("Input: with the event text size %s the playback took every event choice as the demo's log has it, up to tick %u: it stays",
                    TextName(u.text).c_str(), tick);
            }
            else if (session >= 0 && !u.byLog && (odd || (u.textLoad == session && u.textTried > 0 && !u.textDone)))
            {
                if (u.textLoad != session)
                {
                    // (The session guessed before: what stayed for it is kept, for when the playback is there again.)
                    const int known = GuessedText(session);
                    if (u.textLoad >= 0)
                    {
                        if (u.textCount == Unlocks::TEXTS)
                        {
                            for (int i = 1; i < Unlocks::TEXTS; ++i) u.texts[i - 1] = u.texts[i];
                            --u.textCount;
                        }
                        u.texts[u.textCount].load = u.textLoad;
                        u.texts[u.textCount].text = u.text;
                        ++u.textCount;
                    }
                    u.textLoad = session;
                    u.text = u.textBest = known;
                    u.textTried = 0;
                    u.textBestTick = tick;
                    u.textDone = false;
                    // (The size the session began with, as its load in line noted it: not tried a second time.)
                    const auto began = g_textAt.find(session);
                    u.textOwn = began != g_textAt.end() ? std::max(9, std::min(began->second, 13)) : TEXT_OWN;
                }
                else if (!u.textDone && tick > u.textBestTick)
                {
                    u.textBest = u.text;
                    u.textBestTick = tick;
                }
                int next = u.text + 1;
                while (next < 5 && TEXT_SIZES[next] == u.textOwn) ++next;
                if (!u.textDone && next < 5)
                {
                    ++u.textTried;
                    u.text = next;
                    u.logSite = 0;
                    g_textChanged = true;
                    g_textAt.clear();   // (what loads in line found with the other size)
                    Log("Input: the playback differs at tick %u, after an event choice its input took otherwise than the demo's log has it: the "
                        "demo (one of before 0.71) doesn't say FTL's event text size at the session's start (save %d), so %d is tried", tick,
                        session, TEXT_SIZES[u.text]);
                    return true;
                }
                if (!u.textDone)
                {
                    u.textDone = true;
                    Log("Input: the playback differs at tick %u with every event text size of FTL's at the session's start (save %d): %s got "
                        "furthest (tick %u) and stays", tick, session, TextName(u.textBest).c_str(), u.textBestTick);
                    if (u.text != u.textBest)
                    {
                        u.text = u.textBest;
                        g_textAt.clear();
                        changed = g_textChanged = true;
                    }
                }
            }
            // The event choices as the demo's log has them, likewise, once: the playback's own input took one
            // otherwise, whatever the cause (a font, a text, anything that moves the choices), and it then differs.
            if (!u.logTried && !u.byLog && odd)
            {
                u.logTried = u.byLog = u.logTrial = g_byLogChanged = true;
                u.logTick = tick;
                Log("Input: the playback differs at tick %u, after an event choice its input took otherwise than the demo's log has it "
                    "(tick %u): the log's choices are tried", tick, u.logSite - 1);
                return true;
            }
            return changed;
        }

        std::string TrialShip() { return g_unlocks.trial >= 0 ? std::string(ShipName(g_unlocks.trial)) : std::string(); }

        bool LowEnd()
        {
            return g_mode == Mode::Play && g_demoPlayed && g_unlocks.lowEnd;
        }
        bool LowEndChanged() { return g_lowEndChanged; }
        bool SideChanged() { return g_sideChanged; }

        void NoteLowEndSite()
        {
            if (g_mode == Mode::Play && g_demoPlayed && g_lowEndMayBe && !g_unlocks.lowEndTried) g_unlocks.lowEndSite = RunTick() + 1;
        }

        void BeforeLoad(const std::string &file)
        {
            if (!Tick::Fixed()) return;
            uint32_t seed = g_mode == Mode::Play ? g_loadSeed : Random::FreshSeed();
            // (A checkpoint's load is no new session: no mark on the time line. A playback's: after a checkpoint's LEAVE.)
            if (g_mode == Mode::Play) Index::NoteSession(g_loadIndex, !g_reloading);
            else if (g_mode != Mode::Off) Index::NoteSession(g_saveCount, !Recorder::CheckpointLoad());
            if (g_mode == Mode::Play) ApplyShips(true);
            if (g_mode == Mode::Play) GuessTextSize();
            if (g_mode == Mode::Record)
            {
                std::string save;
                if (!Demo::ReadFile(file, save)) Log("Input: can't read the save %s to record it", file.c_str());
                // (The check a playback makes of this save, made here too: a save of the game's own that didn't pass
                // would be a demo that can't be watched. It is recorded all the same, and the log says so.)
                else if (!Save::Problem(save).empty()) Log("Input: SAVE CHECK: the game's own save doesn't pass the check: %s", Save::Problem(save).c_str());
                int index = g_saveCount++;
                if (!g_seed) g_seed = seed;   // (a demo that begins with this load: its seed)
                Add(LOAD, {index, (int)seed, LOAD_UNSAVED | (OwnLoad() ? LOAD_OWN : 0)});
                if (g_demo)
                {
                    // A save after another in this recording (a checkpoint's, mostly): zlib with the one before as its
                    // dictionary, 250 bytes or so instead of 1.5 KB (save_delta, save_from, save_size).
                    std::string delta = index > 0 && !g_lastSave.empty() ? Demo::DeflateWith(save, g_lastSave) : std::string();
                    PairList pairs = {{"tick", std::to_string(RunTick())}, {"seed", std::to_string(seed)}, {"load", std::to_string(index)}};
                    if (!delta.empty())
                    {
                        pairs.emplace_back("save_from", std::to_string(index - 1));
                        pairs.emplace_back("save_size", std::to_string(save.size()));
                        pairs.emplace_back("save_delta", delta);
                    }
                    else pairs.emplace_back("save", save);
                    g_journal.Append(Demo::Chunk{"INIT", Demo::Pairs(pairs)}, delta.empty());
                    // The input up to here (the load's LOAD with it) at once, not at the next 600 ticks: a game that
                    // crashes in the load, or soon after, leaves the demo whole up to it. The save loaded is the
                    // run's to go on from now (until FTL saves it again).
                    char crc[16];
                    std::snprintf(crc, sizeof(crc), "%08x", (unsigned)Demo::Crc32c(save.data(), save.size(), 0));
                    g_lastSaveCrc = save.empty() ? std::string() : crc;
                    g_closingSave = false;
                    Journal();
                }
                g_lastSave = save;
                Log("Input: Continue at tick %u: save %d recorded (%u bytes), seed %u", RunTick(), index, (unsigned)save.size(), seed);
            }
            CarryOver::Restore();
            CarryOver::BeforeLoad();
            // FTL's own counters with them (CarryOver::FreshCounters). A demo of before 0.70 went on counting through
            // its Continues in one game: they start again only where its game was started again (a LEAVE, a quit),
            // which its first save's Continue is taken for too. A load out of line (a seek's, a retry's) finds the
            // game's counters wherever its play left them: it gets them as a load in line found them there, and from
            // the start where none has yet (right unless the session's beams before it weren't a multiple of four).
            const bool wentOn = g_mode == Mode::Play && !g_takenOver && g_demoPlayed && g_countersWentOn && RunTick() <= g_countersUntil;
            // (A cut that doesn't say how they stood at its start: the beam side there is a guess, GuessSide.)
            const bool unknownStart = g_cut && !g_countersGiven;
            if (!wentOn)
            {
                CarryOver::FreshCounters(true);
                g_guessAt = -1;
            }
            else
            {
                const auto known = g_countersAt.find(g_loadIndex);
                if (g_gameClosed || g_loadIndex == 0)
                {
                    const bool given = !g_gameClosed && g_countersGiven, guess = !g_gameClosed && unknownStart;
                    CarryOver::FreshCounters(true);
                    g_guessAt = -1;
                    if (given) CarryOver::SetCounters(g_countersFirst.first, g_countersFirst.second);
                    if (guess) GuessSide();
                    g_countersKnown = true;
                    if (given)
                        Log("Input: the cut's first Continue (tick %u): FTL's counters as it says its recording had them (beam side %d, id %d)",
                            RunTick(), g_countersFirst.first, g_countersFirst.second);
                    else if (!guess)
                        Log("Input: the recording's game was started before this Continue (tick %u): FTL's counters start again, as in that game",
                            RunTick());
                }
                else if (g_directLoad)
                {
                    g_countersKnown = known != g_countersAt.end();
                    g_guessAt = -1;
                    if (g_countersKnown) CarryOver::SetCounters(known->second.first, known->second.second);
                    else
                    {
                        CarryOver::FreshCounters(true);
                        if (unknownStart) GuessSide();
                    }
                    Log("Input: a Continue out of line at tick %u: FTL's counters %s", RunTick(),
                        g_countersKnown ? "as the playback had them here before" : "from the start (the playback hasn't been here in line)");
                }
                else if (g_countersKnown && known == g_countersAt.end())
                {
                    int beamSide = 0, spaceId = 0;
                    CarryOver::Counters(beamSide, spaceId);
                    g_countersAt[g_loadIndex] = {beamSide, spaceId};
                    Log("Input: Continue in line at tick %u (save %d): FTL's counters went on, beam side %d, id %d", RunTick(), g_loadIndex, beamSide, spaceId);
                }
            }
            g_gameClosed = g_directLoad = false;
            if (g_mode == Mode::Play && !g_takenOver && g_demoPlayed)
            {
                int beamSide = 0, spaceId = 0;
                CarryOver::Counters(beamSide, spaceId);
                g_countersSet[g_loadIndex] = {beamSide, spaceId};
                g_lastSide = beamSide;
            }
            Random::SeedAll(seed);
        }

        // A playback that lost its ship where the run went on (out of step), then one of the demo's saves loaded: FTL
        // puts a game over away for a new game only (CommandGui::Restart), never for a Continue, which it can't come
        // to by itself after one. Its sign would stand over the game loaded here, and the game would take it for over.
        static void PutGameOverAway()
        {
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (!gui || (!gui->gameover && !gui->gameOverScreen.bOpen)) return;
            Log("Input: the playback's game was over before this Continue (tick %u; %s): put away, the game is the save's", RunTick(),
                gui->gameOverScreen.bOpen ? "its screen open" : "its screen not open yet");
            gui->gameover = gui->alreadyWon = gui->outOfFuel = false;
            gui->gameOverScreen.bOpen = false;
            gui->gameOverScreen.bShowingCredits = false;
        }

        // The load about to come (the main menu's Continue is chosen): one of a demo recorded before 0.71, in line
        // with the one before it, in the same game as the recording had it. Its recording went on in FTL's world
        // as the run had left it (CarryOver::FreshWorld), and so does its playback.
        bool WorldCarried()
        {
            return g_mode == Mode::Play && !g_takenOver && g_demoPlayed && g_worldCarried && g_loadIndex > 0 && !g_directLoad && !g_gameClosed;
        }

        // The load about to come is Rewind's own: the recorder's checkpoint or a new run's start, saved and loaded
        // again; in a playback, as its LOAD says (a seek's load of that save too). The player's own Continue is not:
        // there plain FTL makes a quest's event anew (RewindQuests.cpp) and deletes the save (FileHelper::deleteFile's hook,
        // RewindRecorder.cpp), and so does Rewind.
        bool OwnLoad()
        {
            if (g_mode == Mode::Record) return Recorder::OwnReload();
            if (g_mode == Mode::Play) return !g_takenOver && g_loadKeep;
            return false;
        }

        bool QuestBlock() { return g_mode != Mode::Play || g_takenOver || g_questsKept; }
        bool UnsavedBlock() { return g_mode != Mode::Play || g_takenOver || g_unsavedKept; }
        bool KeepsUnsaved() { return OwnLoad() && UnsavedBlock(); }

        void AfterLoad()
        {
            g_reloading = false;
            g_loadKeep = false;
            if (g_mode == Mode::Play && !g_takenOver) PutGameOverAway();
            if (g_mode == Mode::Play && !g_takenOver && g_loadIndex == 0) Verify::FirstSaveLoaded();
            if (g_mode == Mode::Play && !g_takenOver) Player::BackInStep();
        }

        static std::string Described(const Event &event);

        // The player's own input after REWIND, kept for a fragment; the input log shows it as it shows the demo's.
        static void Take(int kind, std::initializer_list<int> args)
        {
            Event event{RunTick(), kind, {0}, 0};
            for (int arg : args)
            {
                if (event.count < 7) event.args[event.count++] = arg;
            }
            g_taken.push_back(event);
            if (Player::InputLogShown())
            {
                std::string text = Described(event);
                if (!text.empty()) Player::NoteInput(text);
            }
        }

        bool TakenOver() { return g_mode == Mode::Play && g_takenOver; }
        uint32_t BranchTick() { return g_branchTick; }
        uint32_t PlaybackStartsAt() { return g_mode == Mode::Play && !g_events.empty() && g_startsAt < g_events.back().tick ? g_startsAt : 0; }

        // (Called between ticks, by the player: the tick's events, if any, were played before it ran; the game is FTL-
        // paused at once, recorded, so the fragment begins as the player found it.)
        bool TakeOver()
        {
            if (g_mode != Mode::Play || g_takenOver || g_reloading) return false;
            bool loaded = false;
            for (size_t i = 0; i < g_next && i < g_events.size(); ++i) loaded = loaded || g_events[i].kind == LOAD;
            if (!loaded) return false;   // (a demo's hangar, before any load: nothing to go from)
            g_takenOver = true;
            g_ended = false;
            g_skipped = false;
            // (g_frozen as it is: taken over in a frozen idle stretch, the game stands still until the player's first input, as the fragment plays it)
            g_branchTick = RunTick();
            g_branchEvent = g_next;
            g_taken.clear();
            g_takenSync.clear();
            g_takenNotes.clear();
            g_takenSpeed = false;
            // The player plays by their own keys, answers events their own way and hears their own volumes: FTL's
            // hotkeys and its event choice selection as their options have them (kept while the demo's were in
            // force), not the recording's. The fragment says them at the branch, all of them, as a recording does at
            // its start (the demo's part of it may be of before a recording said what changed on the way). The
            // difficulty, Advanced Edition and the language are the run's and stay. RETURN's keyframe has the demo's.
            if (g_players.kept)
            {
                SettingValues *settings = G_->GetSettings();
                HotkeyKeys own;
                if (KeysOf(g_players.hotkeys, own)) SetKeys(settings->hotkeys, own);
                settings->dialogKeys = g_players.dialogKeys;
                settings->sound = g_players.sound;
                settings->music = g_players.music;
                // (And their own event text size: the box is laid out anew with it, as after FTL's hotkeys.)
                if (ChoiceBox *box = g_players.textKept ? EventBox() : nullptr) box->fontSize = g_players.textSize;
                Log("Input: REWIND: the player's own hotkeys and event choice selection are in force (event choices %d, jump key %d)",
                    settings->dialogKeys, (int)Settings::GetHotkey("jump"));
            }
            SaySettings(true);
            CApp *app = G_->GetCApp();
            if (app->gui && !app->gui->bPaused)
            {
                Take(FOCUS_PAUSE, {1, 0});
                app->gui->SetPaused(true, false);
            }
            Log("Input: taken over at tick %u (REWIND): the demo's input stops, the player's is kept", g_branchTick);
            return true;
        }

        void NoteTaken(uint32_t tick, const std::string &text)
        {
            if (!TakenOver() || text.empty() || g_takenNotes.size() >= 1000) return;
            g_takenNotes.emplace_back(std::max(tick, g_branchTick), text.substr(0, 300));
        }

        void NoteTakenSpeed()
        {
            if (TakenOver()) g_takenSpeed = true;
        }

        // A stretch of the playback's demo as a demo of its own, a fragment (REWIND's SAVE FRAGMENT, CLIP): from the
        // demo's load `load` (its save the fragment's save 0), the demo's input after it up to the event `end` (not with
        // it), each save it loads on the way as the fragment's next one, then `more` (the watching player's, after
        // REWIND), to the tick `last` (END); its state hashes the demo's up to the tick `syncTo`, then `moreSync`. Its
        // ticks count from that load; `branch` is the demo's tick where its watch begins (META fragment_branch), and
        // `notes` (F11's, at ticks of the demo) are its own from that load to its end. `meta`: over what it knows itself.
        // `marks` and `lines`: the time line's markers and the log of all of it, at ticks of the demo and in their order
        // (the demo's own, then the player's after REWIND); those after that load become the fragment's, so a
        // fragment is watched as its demo is (its pauses, stores, event boxes, jumps and idle stretches known).
        // `target`: the file it was written to (named for its META), `error` why not.
        static bool WritePart(const std::string &path, const PairList &meta, size_t load, size_t end, const std::vector<Event> &more,
                              uint32_t syncTo, const std::vector<std::pair<uint32_t, uint64_t>> &moreSync, uint32_t last,
                              uint32_t branch, const std::vector<std::pair<uint32_t, std::string>> &notes, uint32_t offset,
                              const std::vector<Index::Mark> &marks, const std::vector<Index::LogLine> &lines, std::string &target,
                              std::string &error)
        {
            target = path;
            if (load >= g_events.size() || g_events[load].kind != LOAD)
            {
                error = "no load to begin with";
                return false;
            }
            const Event from = g_events[load];
            const uint32_t base = from.tick;
            if (last < base || branch < base || branch > last)
            {
                error = "nothing after its load";
                return false;
            }
            // The demo's saves it loads, by the fragment's numbers: the one it begins with, then each later load's.
            std::vector<int> saves = {from.args[0]};
            if (from.args[0] < 0 || from.args[0] >= (int)g_saves.size() || g_saves[from.args[0]].empty())
            {
                error = "the demo doesn't hold its save";
                return false;
            }
            // Its input: the options and hotkeys the demo plays with, the modifiers as they stand at that load, the load
            // (as the fragment's save 0), the demo's input after it (a later load by the fragment's number of its save),
            // the player's.
            std::vector<Event> events;
            bool shift = false, ctrl = false;
            long options = -1;
            for (size_t i = 0; i < load; ++i)
            {
                const Event &e = g_events[i];
                if (e.kind == OPTIONS) options = (long)events.size();
                if (e.kind == OPTIONS || e.kind == HOTKEY || e.kind == CONSOLE)
                    events.push_back(Event{0, e.kind, {e.args[0], e.args[1], e.args[2], e.args[3], e.args[4], e.args[5]}, e.count});
                if (e.kind == MODIFIERS) shift = e.args[0] != 0, ctrl = e.args[1] != 0;
            }
            // (A demo of before 0.71 doesn't say the event text size: the cut says it as the playback found it at that
            // load, where it has been there, and nothing of its choices: those are in its log, as the demo's are.)
            const auto size = g_textAt.find(from.args[0]);
            if (options >= 0 && events[(size_t)options].count == 4 && size != g_textAt.end())
            {
                events[(size_t)options].args[4] = size->second;
                events[(size_t)options].args[5] = 0;
                events[(size_t)options].count = 6;
            }
            events.push_back(Event{0, MODIFIERS, {shift ? 1 : 0, ctrl ? 1 : 0}, 2});
            // (A load of Rewind's own keeps its quests' events: the cut's first load too, LOAD's third number.)
            if (from.count > 2) events.push_back(Event{0, LOAD, {0, from.args[1], from.args[2]}, 3});
            else events.push_back(Event{0, LOAD, {0, from.args[1]}, 2});
            int sessions = 1;
            bool checkpoint = false;   // (a load after a checkpoint's LEAVE 1 is no new session)
            for (size_t i = load + 1; i < end && i < g_events.size(); ++i)
            {
                Event e = g_events[i];
                if (e.kind == END) continue;
                e.tick -= base;
                if (e.kind == LEAVE) checkpoint = e.count > 0 && e.args[0] == 1;
                if (e.kind == LOAD)
                {
                    if (e.args[0] < 0 || e.args[0] >= (int)g_saves.size() || g_saves[e.args[0]].empty())
                    {
                        error = "the demo doesn't hold save " + std::to_string(e.args[0]);
                        return false;
                    }
                    if (!checkpoint) ++sessions;
                    checkpoint = false;
                    saves.push_back(e.args[0]);
                    e.args[0] = (int)saves.size() - 1;
                }
                events.push_back(e);
            }
            for (Event e : more)
            {
                e.tick -= base;
                events.push_back(e);
            }
            const uint32_t ticks = last - base;
            events.push_back(Event{ticks, END, {0}, 0});
            std::vector<std::pair<uint32_t, uint64_t>> sync;
            for (const auto &s : g_sync)
            {
                if (s.first > base && s.first <= syncTo) sync.emplace_back(s.first - base, s.second);
            }
            for (const auto &s : moreSync) sync.emplace_back(s.first - base, s.second);
            std::vector<std::pair<uint32_t, std::string>> ownNotes;
            for (const auto &note : notes)
            {
                if (note.first >= base && note.first <= last) ownNotes.push_back(note);
            }
            // Its markers, as a playback of it works them out: the timer and the session from its first tick, then the
            // demo's after that load (a later session by the fragment's number of its save; the demo's own timer start
            // left out, but a restarted run's). A fight that goes on across that load is the fragment's from its start.
            std::vector<Index::Mark> ownMarks = {{0, Index::TIMER, 1}, {0, Index::SESSION, 0}};
            // (And its META's timer by them: the last run's, after FTL's Restart.)
            int restarts = 0;
            uint64_t timerAway = 0;
            std::string timerStart = "0", timerStop;
            bool fight = false;
            for (const Index::Mark &m : marks)
            {
                if (m.tick > base) break;
                if (m.kind == Index::FIGHT) fight = m.value != 0;
                if (m.kind == Index::RESTART) fight = false;
            }
            if (fight) ownMarks.push_back(Index::Mark{0, Index::FIGHT, 1});
            for (const Index::Mark &m : marks)
            {
                if (m.tick <= base) continue;
                if (m.tick > last) break;
                if (m.kind == Index::TIMER && m.value == 1 && !restarts) continue;
                Index::Mark own = {m.tick - base, m.kind, m.value};
                if (m.kind == Index::RESTART)
                {
                    ++restarts;
                    timerStart.clear();
                    timerStop.clear();
                    timerAway = 0;
                }
                else if (m.kind == Index::AWAY && m.value > 0) timerAway += (uint64_t)m.value;
                else if (m.kind == Index::TIMER)
                {
                    std::string &key = m.value == 1 ? timerStart : timerStop;
                    if (key.empty()) key = std::to_string(own.tick);
                }
                if (m.kind == Index::SESSION)
                {
                    auto save = std::find(saves.begin(), saves.end(), m.value);
                    if (save != saves.end()) own.value = (int)(save - saves.begin());
                }
                ownMarks.push_back(own);
            }
            // Its log: the demo's lines after that load, and its notes (Index's NOTE entries, the tick the line opened
            // as both the entry's tick and its value), in the order of their ticks.
            std::vector<Index::LogLine> ownLog;
            for (const Index::LogLine &l : lines)
            {
                if (l.kind != Index::LOG_NOTE && l.tick > base && l.tick <= last) ownLog.push_back(Index::LogLine{l.tick - base, l.kind, l.value, l.text});
            }
            for (const auto &note : ownNotes)
                ownLog.push_back(Index::LogLine{note.first - base, Index::LOG_NOTE, (int)(note.first - base), note.second});
            std::stable_sort(ownLog.begin(), ownLog.end(), [](const Index::LogLine &a, const Index::LogLine &b) { return a.tick < b.tick; });
            // Written as a recording is: its journal, then the demo (the encoders work on g_events and g_sync). A later
            // save's INIT comes before the input from its load on, as a recording has it.
            std::vector<Event> keptEvents;
            std::vector<std::pair<uint32_t, uint64_t>> keptSync;
            keptEvents.swap(g_events);
            keptSync.swap(g_sync);
            g_events.swap(events);
            g_sync.swap(sync);
            Demo::Journal journal;
            bool ok = journal.Open(path + ".part");
            if (ok)
            {
                journal.Append(Demo::Chunk{"HEAD", Demo::Pairs(Head())}, false);
                auto init = [&](size_t index, uint32_t tick, uint32_t seed) {
                    journal.Append(Demo::Chunk{"INIT", Demo::Pairs({{"tick", std::to_string(tick)}, {"seed", std::to_string(seed)},
                                                                     {"load", std::to_string(index)}, {"save", g_saves[saves[index]]}})},
                                   true);
                };
                init(0, 0, (uint32_t)from.args[1]);
                // (The input in chunks of at most PIECE events, well within a chunk's limit: a clip may be hours long.)
                const size_t PIECE = 20000;
                size_t piece = 0;
                for (size_t i = 0; i <= g_events.size(); ++i)
                {
                    const bool later = i < g_events.size() && g_events[i].kind == LOAD && g_events[i].args[0] > 0;
                    if (i == g_events.size() || later || i - piece >= PIECE)
                    {
                        if (i > piece) journal.Append(Demo::Chunk{"INPT", EncodeEvents(piece, i)}, true);
                        piece = i;
                    }
                    if (later && (size_t)g_events[i].args[0] < saves.size())
                        init((size_t)g_events[i].args[0], g_events[i].tick, (uint32_t)g_events[i].args[1]);
                }
                if (!g_sync.empty()) journal.Append(Demo::Chunk{"SYNC", EncodeSync(0, g_sync.size())}, false);
                // (Its markers and log, as the recorder's INDX and LOGS have them; ticks from the fragment's start.)
                journal.Append(Demo::Chunk{"INDX", Index::EncodeMarks(ownMarks)}, true);
                if (!ownLog.empty()) journal.Append(Demo::Chunk{"LOGS", Index::EncodeLog(ownLog)}, true);
                journal.Close();
            }
            g_events.swap(events);
            g_sync.swap(sync);
            g_events.swap(keptEvents);
            g_sync.swap(keptSync);
            if (!ok)
            {
                error = "its journal can't be written";
                return false;
            }
            PairList pairs = meta;
            pairs.emplace_back("fragment_from", std::to_string(offset + base));
            pairs.emplace_back("fragment_branch", std::to_string(branch - base));
            if (restarts) pairs.emplace_back("restarts", std::to_string(restarts));
            if (!timerStart.empty()) pairs.emplace_back("timer_start", timerStart);
            if (!timerStop.empty()) pairs.emplace_back("timer_stop", timerStop);
            if (timerAway) pairs.emplace_back("timer_away", std::to_string(timerAway));
            if (VersionNumber(g_logVersion) >= 0. && VersionNumber(g_logVersion) < LOG_RULES - 1e-9 && base <= g_logUntil)
                pairs.emplace_back("log_rules", g_logVersion + " " + std::to_string(std::min(g_logUntil, syncTo) - base));
            // FTL's counters at its first load, where the demo went on counting there ("FTL's counters at a cut's
            // start"): a fragment's as this game had them at that load, which the player's own play came from; a
            // clip's as the recording had them, where this playback knows (it came there in line, or the recording's
            // game was started there).
            if (g_countersWentOn && base <= g_countersUntil)
            {
                const int index = from.args[0];
                bool closed = false;
                for (size_t i = load; i-- > 0;)
                {
                    if (g_events[i].kind == LOAD) break;
                    if (g_events[i].kind != LEAVE) continue;
                    closed = g_events[i].count == 0 || g_events[i].args[0] != 1;
                    break;
                }
                const bool unknownStart = g_cut && !g_countersGiven;
                const auto set = g_countersSet.find(index), found = g_countersAt.find(index);
                std::string counters = "? ?";
                auto text = [](const std::pair<int, int> &c) { return std::to_string(c.first) + " " + std::to_string(c.second); };
                if (g_takenOver && set != g_countersSet.end()) counters = text(set->second);
                else if (closed) counters = "0 0";
                else if (index == 0 && g_countersGiven) counters = text(g_countersFirst);
                else if (index == 0 && !g_cut) counters = "0 0";
                else if (!unknownStart && found != g_countersAt.end()) counters = text(found->second);
                pairs.emplace_back("counters", counters + " " + std::to_string(std::min(g_countersUntil, syncTo) - base));
                Log("Input: the cut's demo went on counting FTL's counters: at its first load (save %d) they stood at %s", index, counters.c_str());
            }
            if (!ownNotes.empty())
            {
                std::string text;
                for (const auto &note : ownNotes)
                {
                    std::string line = note.second;
                    for (char &c : line)
                    {
                        if (c == '\n' || c == '\r') c = ' ';
                    }
                    text += (text.empty() ? "" : "\n") + line;
                }
                pairs.emplace_back("notes", text);
                std::string moments;
                for (const auto &note : ownNotes) moments += (moments.empty() ? "" : "\n") + std::to_string(note.first - base);
                pairs.emplace_back("note_ticks", moments);
            }
            Demo::Chunk chunk = MetaChunk(UtcNow(), UtcNow(), (uint32_t)from.args[1], ticks, sessions, "fragment", pairs);
            target = Named(path, chunk);
            bool written = Demo::Finish(path + ".part", target, chunk, error);
            std::remove((path + ".part").c_str());
            if (written) g_lastFragment = target;
            return written;
        }

        std::string LastFragment() { return g_lastFragment; }

        bool WriteFragment(const std::string &path, const PairList &meta, uint32_t offset, const std::vector<Index::Mark> &marks,
                           const std::vector<Index::LogLine> &log)
        {
            if (!TakenOver()) return false;
            // Its markers and log: the demo's up to REWIND, then what the player's own play added (the playback's
            // index goes on through it).
            std::vector<Index::Mark> allMarks, played;
            std::vector<Index::LogLine> allLog, playedLog;
            Index::Replayed(played, playedLog);
            for (const Index::Mark &m : marks)
            {
                if (m.tick <= g_branchTick) allMarks.push_back(m);
            }
            for (const Index::Mark &m : played)
            {
                if (m.tick > g_branchTick) allMarks.push_back(m);
            }
            for (const Index::LogLine &l : log)
            {
                if (l.tick <= g_branchTick) allLog.push_back(l);
            }
            for (const Index::LogLine &l : playedLog)
            {
                if (l.tick > g_branchTick) allLog.push_back(l);
            }
            // The demo's last load before the branch: where the fragment begins.
            size_t load = g_events.size();
            for (size_t i = 0; i < g_branchEvent && i < g_events.size(); ++i)
            {
                if (g_events[i].kind == LOAD) load = i;
            }
            std::string target, error;
            PairList own = meta;
            if (g_takenSpeed) own.emplace_back("speedhack", "1");
            bool written = WritePart(path, own, load, g_branchEvent, g_taken, g_branchTick, g_takenSync, RunTick(), g_branchTick,
                                     g_takenNotes, offset, allMarks, allLog, target, error);
            Log("Input: the fragment (ticks %u to %u of the demo, %u of them played) %s %s%s",
                load < g_events.size() ? g_events[load].tick : 0, RunTick(), RunTick() - g_branchTick, written ? "written to" : "NOT written to",
                target.c_str(), written ? "" : (" (" + error + ")").c_str());
            return written;
        }

        bool WriteClip(const std::string &path, const PairList &meta, uint32_t from, uint32_t to,
                       const std::vector<std::pair<uint32_t, std::string>> &notes, uint32_t offset,
                       const std::vector<Index::Mark> &marks, const std::vector<Index::LogLine> &log)
        {
            if (g_mode != Mode::Play || g_takenOver || to <= from) return false;
            // The demo's last load at or before the clip's start: where the fragment begins. Its input: the demo's events
            // before `to` (those played by then, paused there).
            size_t load = g_events.size(), end = 0;
            for (size_t i = 0; i < g_events.size() && g_events[i].tick <= from; ++i)
            {
                if (g_events[i].kind == LOAD) load = i;
            }
            while (end < g_events.size() && g_events[end].tick < to) ++end;
            std::vector<std::pair<uint32_t, std::string>> inClip;   // (its notes: those from its start to its end)
            for (const auto &note : notes)
            {
                if (note.first >= from && note.first <= to) inClip.push_back(note);
            }
            std::string target, error;
            bool written = WritePart(path, meta, load, end, {}, to, {}, to, from, inClip, offset, marks, log, target, error);
            Log("Input: the clip (ticks %u to %u of the demo, from its tick %u) %s %s%s", from, to,
                load < g_events.size() ? g_events[load].tick : 0, written ? "written to" : "NOT written to", target.c_str(),
                written ? "" : (" (" + error + ")").c_str());
            return written;
        }
        bool Reloading() { return g_mode == Mode::Play && g_reloading; }

        // A checkpoint (the recorder's): the run saved and loaded again in place, as FTL's Main Menu and Continue do it.
        // LEAVE 1 where the recorder takes the Main Menu command: a playback takes it there too, and loads the same
        // save at the LOAD that follows (whatever its own save was).
        void RecordCheckpointLeave()
        {
            if (g_mode == Mode::Record) Add(LEAVE, {1});
        }

        std::vector<std::pair<uint32_t, size_t>> Checkpoints()
        {
            std::vector<std::pair<uint32_t, size_t>> out;
            if (g_mode != Mode::Play) return out;
            for (size_t i = 0; i < g_events.size(); ++i)
            {
                if (g_events[i].kind == LOAD) out.emplace_back(g_events[i].tick, i);
            }
            return out;
        }

        // The playback on from one of its loads (the game in the main menu by now, as it is there in the recording):
        // its ticks counted from there, the state hashes and the modifiers as they stand there.
        void RestartPlaybackAt(size_t event)
        {
            if (g_mode != Mode::Play || event >= g_events.size()) return;
            // (FTL's counters at this load, BeforeLoad: out of line, and whether the recording's game was closed
            // before it, as the LEAVE before it says.)
            g_directLoad = true;
            g_gameClosed = false;
            for (size_t i = event; i-- > 0;)
            {
                if (g_events[i].kind == LOAD) break;
                if (g_events[i].kind != LEAVE) continue;
                g_gameClosed = g_events[i].count == 0 || g_events[i].args[0] != 1;
                break;
            }
            g_next = event;
            g_origin = Tick::Count() - g_events[event].tick;
            g_ended = false;
            g_skipped = false;
            g_frozen = false;
            g_syncNext = 0;
            g_shift = g_ctrl = false;
            // (And the options and hotkeys as the recording has them there: the game's are as the seek's starting
            // point left them, which may be after a change the recording's player made later, or before one made
            // on the way here.)
            long options = -1, console = -1;
            for (size_t i = 0; i < event; ++i)
            {
                if (g_events[i].kind == MODIFIERS)
                {
                    g_shift = g_events[i].args[0] != 0;
                    g_ctrl = g_events[i].args[1] != 0;
                }
                else if (g_events[i].kind == OPTIONS) options = (long)i;
                else if (g_events[i].kind == CONSOLE) console = (long)i;
                else if (g_events[i].kind == HOTKEY) Apply(g_events[i]);
            }
            if (options >= 0) Apply(g_events[options]);
            if (console >= 0) Apply(g_events[console]);
            Log("Input: the playback goes on from its load at tick %u, with the options and hotkeys as the recording has them there "
                "(event choices %d, jump key %d)", g_events[event].tick, G_->GetSettings()->dialogKeys, (int)Settings::GetHotkey("jump"));
            g_reloading = false;
            g_keepSave = false;
            Index::Reset();
        }

        // A playback's Continue: the save where its game loads from, and the main menu's choice (9), which CApp::OnLoop
        // takes in this tick, as it does a player's click.
        static void Load(int index, uint32_t seed, bool keep)
        {
            CApp *app = G_->GetCApp();
            bool useOwn = false;
            if (Verify::Active() && index <= g_lastLoaded)
            {
                // (A run's loads go forward: one of an earlier save again is a run played twice from there.)
                Verify::Problem(RunTick(), "save", "save " + std::to_string(index) + " is loaded after save " + std::to_string(g_lastLoaded));
            }
            if (index > g_lastLoaded) g_lastLoaded = index;
            if (Verify::Active() && index > 0)
            {
                // (Checked: the run was left there, and the game saved it as it was left. A save after the first is
                // that save, or the demo's run isn't the one played: an edited save loads what the game never had.)
                // The game's own save is what's loaded then, not the demo's: the run goes on from what the game
                // had, and the state hashes after it say whether the demo's run went on from the same.
                // (Out of step, a finding already: the game's own save is of a run that differs. The demo's is loaded,
                // which puts the replay back in step, and the check goes on from there for what else it finds.)
                if (g_desynced)
                    Log("Verify: save %d is loaded as the demo has it: the replay is out of step, and is the recording's again from here", index);
                else
                {
                    // (After a crash, LEAVE 2: the save the game made last before it, not the Main Menu command's.)
                    std::string own = g_keepSave ? g_keptSave : std::string();
                    bool saved = g_keepSave || (Demo::ReadFile(PlaybackSaveFile(), own) && !own.empty());
                    useOwn = Verify::CheckSave(index, own, saved, index < (int)g_saves.size() ? g_saves[index] : std::string());
                }
            }
            const bool kept = g_keepSave;
            g_keepSave = false;
            const char *problem = index < 0 || index >= (int)g_saves.size() || g_saves[index].empty() ? "the demo doesn't hold that save"
                                  : !app->menu.bOpen                        ? "the main menu isn't open"
                                  : !useOwn && !WriteFile(PlaybackSaveFile(), g_saves[index]) ? "it can't be written"
                                  : useOwn && kept && !WriteFile(PlaybackSaveFile(), g_keptSave) ? "it can't be written"
                                                                                              : nullptr;
            g_keptSave.clear();
            if (problem)
            {
                Log("Input: Continue (save %d) at tick %u: %s; the playback ends here", index, RunTick(), problem);
                g_next = g_events.size();
                g_ended = true;
                return;
            }
            g_loadSeed = seed;
            g_loadIndex = index;
            g_loadKeep = keep;
            app->menu.finalChoice = 9;
            Log("Input: Continue at tick %u: save %d", RunTick(), index);
        }

        // Where the game was closed during the run: FTL's Main Menu command (5), as the run's Save and Quit becomes one.
        // LEAVE 1: a checkpoint. LEAVE 2: the game crashed there (RecoverJournal): the Continue after it loads the
        // run's last save, the game's own before the Main Menu command saved it again (kept aside, g_keptSave).
        static void Leave(int how)
        {
            const bool checkpoint = how == 1, crashed = how == 2;
            CApp *app = G_->GetCApp();
            if (!checkpoint) g_gameClosed = true;   // (a new FTL went on from here: its counters, BeforeLoad)
            if (crashed) g_reloading = false;   // (a session of its own after it, a checkpoint's load the game crashed in too)
            if (app->menu.bOpen || !app->world || !app->world->commandGui) return;
            if (crashed) g_keepSave = Demo::ReadFile(PlaybackSaveFile(), g_keptSave) && !g_keptSave.empty();
            if (checkpoint && Verify::Active() && !g_desynced)   // (out of step, the game isn't where the recording was)
            {
                // (Checked: a checkpoint is the recorder's, taken where FTL's save holds the run as it is (Recorder's
                // StepCheckpoint: no fight, no box, not paused, not jumping). Anywhere else the load after it is a
                // run reloaded from its last save. The state can't be compared across the load: a load makes some
                // of it anew, a genuine checkpoint's too.)
                CommandGui *gui = app->world->commandGui;
                WorldManager *world = app->world;
                bool calm = !gui->gameOverScreen.bOpen && !gui->choiceBox.bOpen && !gui->IsPaused() && world->playerShip &&
                            world->playerShip->shipManager && !world->playerShip->shipManager->bJumping &&
                            !gui->combatControl.currentTarget;
                for (FocusWindow *window : gui->focusWindows) calm = calm && !(window && window->bOpen);
                if (!calm) Verify::Problem(RunTick(), "checkpoint", "a checkpoint where the recorder takes none (a fight, a box, a pause or a jump)");
            }
            app->world->commandGui->menuBox.command = 5;
            // (A playback that is out of step may have its game over screen up, which takes the command then: the
            // ship lost in what differs from the run. The save after this LEAVE couldn't be loaded otherwise. Not
            // out of step by a hash, the same where the demo goes on with a save: the run wasn't over here.)
            bool goesOn = false;
            for (size_t n = g_next; n < g_events.size() && !goesOn; ++n) goesOn = g_events[n].kind == LOAD;
            if (g_desynced || (goesOn && app->world->commandGui->gameOverScreen.bOpen)) app->world->commandGui->gameOverScreen.command = 5;
            if (checkpoint) g_reloading = true;   // (to the LOAD that follows: not drawn, silent)
            else if (crashed) Log("Input: the game crashed at tick %u; the playback goes to the main menu, and on from the run's last save", RunTick());
            else Log("Input: the game was closed at tick %u; the playback goes to the main menu", RunTick());
        }

        static bool IsMouse(int kind)
        {
            return kind == MOUSE_MOVE || kind == L_DOWN || kind == L_UP || kind == R_DOWN || kind == R_UP || kind == M_DOWN ||
                   kind == M_UP;
        }

        // The demo's buttons the game holds down now (pressed, not yet released), and where its mouse is: a pause
        // between a press and its release (or a stop where the playback went out of step) leaves FTL with the button
        // held, and the watching player's mouse, looking around, dragged the crew's selection box from the press.
        // A look lets them go first (Player::Look); its undo brings them back held, as the demo has them.
        static int g_heldButtons = 0;   // bits: 1 left, 2 right, 4 middle
        static int g_mouseX = 0, g_mouseY = 0;

        static void NoteButtons(const Event &event)
        {
            const int *a = event.args;
            if (!IsMouse(event.kind)) return;
            g_mouseX = a[0];
            g_mouseY = a[1];
            switch (event.kind)
            {
            case L_DOWN: g_heldButtons |= 1; break;
            case L_UP: g_heldButtons &= ~1; break;
            case R_DOWN: g_heldButtons |= 2; break;
            case R_UP: g_heldButtons &= ~2; break;
            case M_DOWN: g_heldButtons |= 4; break;
            case M_UP: g_heldButtons &= ~4; break;
            default: break;
            }
        }

        static bool BeginPlayback(const std::string &path, std::vector<Event> &events);

        // A demo's input and state hashes.
        static bool ReadDemo(const std::string &path, std::vector<Event> &events)
        {
            std::vector<Demo::Chunk> chunks;
            bool complete;
            std::string error;
            if (!Demo::Read(path, chunks, complete, error))
            {
                Log("Input: %s: %s", path.c_str(), error.c_str());
                return false;
            }
            if (!complete) Log("Input: %s is unfinished or damaged (%s); playing what it holds", path.c_str(), error.c_str());
            g_sync.clear();
            g_lowEndMayBe = false;
            g_countersWentOn = g_cut = g_countersGiven = false;
            g_worldCarried = false;
            g_logVersion = VERSION;
            g_logUntil = NO_ACTION;
            g_timerRanOn = Index::TimerRanOn(chunks);
            g_jumpsTwice = false;
            g_countersUntil = NO_ACTION;
            g_countersSet.clear();
            g_guessAt = -1;
            g_beamFired = false;
            g_gameClosed = g_directLoad = g_countersKnown = false;
            g_countersAt.clear();
            g_textAt.clear();
            g_logChoices.clear();
            size_t saved = 0;
            for (const Demo::Chunk &chunk : chunks)
            {
                bool ok = true;
                PairList pairs;
                if (chunk.tag == "INPT") ok = DecodeEvents(chunk.data, events);
                else if (chunk.tag == "SYNC") ok = DecodeSync(chunk.data, g_sync);
                else if (chunk.tag == "HEAD" && (ok = Demo::ParsePairs(chunk.data, pairs)))
                {
                    for (const auto &p : pairs)
                    {
                        if (p.first == "rewind" && VersionNumber(p.second) < LOW_END_FIXED - 1e-9) g_lowEndMayBe = true;
                        if (p.first == "rewind" && VersionNumber(p.second) < COUNTERS_FIXED - 1e-9) g_countersWentOn = true;
                        if (p.first == "rewind" && VersionNumber(p.second) < WORLD_FRESH - 1e-9) g_worldCarried = true;
                        if (p.first == "rewind") g_logVersion = p.second;
                    }
                }
                else if (chunk.tag == "META" && (ok = Demo::ParsePairs(chunk.data, pairs)))
                {
                    bool fragment = false, summary = false, once = false;
                    long branch = -1;
                    for (const auto &p : pairs)
                    {
                        summary = summary || p.first == "summary";
                        once = once || p.first == "jumps_rule";
                        g_timerAtStart = g_timerAtStart || (p.first == "timer_start" && p.second == "0");
                        if (p.first == "log_rules")
                        {
                            char version[12] = "";
                            unsigned until = 0;
                            if (std::sscanf(p.second.c_str(), "%11s %u", version, &until) == 2 && VersionNumber(version) >= 0.)
                            {
                                g_logVersion = version;
                                g_logUntil = until;
                            }
                        }
                        fragment = fragment || (p.first == "result" && p.second == "fragment");
                        if (p.first == "counters")
                        {
                            // ("<beam side> <space id> <until>", or "? ? <until>": the cut's game didn't know.)
                            char side[12] = "", id[12] = "";
                            unsigned until = 0;
                            if (std::sscanf(p.second.c_str(), "%11s %11s %u", side, id, &until) == 3)
                            {
                                g_countersWentOn = true;
                                g_countersUntil = until;
                                g_countersGiven = side[0] != '?' && std::atoi(side) >= 0 && std::atoi(side) <= 3 && std::atoi(id) >= 0;
                                g_countersFirst = {std::atoi(side), std::atoi(id)};
                            }
                        }
                        if (p.first == "fragment_branch" && !p.second.empty() && p.second.size() <= 9 &&
                            p.second.find_first_not_of("0123456789") == std::string::npos)
                            branch = std::atol(p.second.c_str());
                    }
                    g_jumpsTwice = summary && !once;
                    if (fragment && branch > 0) g_startsAt = (uint32_t)branch;
                    g_lowEndMayBe = g_lowEndMayBe || fragment;
                    g_cut = g_cut || fragment;
                }
                else if (chunk.tag == "INIT" && (ok = Demo::ParsePairs(chunk.data, pairs)))
                {
                    std::string *save = nullptr, *delta = nullptr;
                    int index = -1, from = -1;
                    size_t size = 0;
                    for (auto &p : pairs)
                    {
                        if (p.first == "load") index = std::atoi(p.second.c_str());
                        else if (p.first == "save") save = &p.second;
                        else if (p.first == "save_delta") delta = &p.second;
                        else if (p.first == "save_from") from = std::atoi(p.second.c_str());
                        else if (p.first == "save_size") size = (size_t)std::strtoul(p.second.c_str(), nullptr, 10);
                    }
                    if (index > 65535)   // (a checkpoint every minute: 65536 is 1000 hours)
                    {
                        Log("Input: %s: an INIT's load index %d is out of range", path.c_str(), index);
                        return false;
                    }
                    std::string unpacked;
                    if (delta && index >= 0)
                    {
                        if (from < 0 || from >= (int)g_saves.size() || !Demo::InflateWith(*delta, g_saves[from], size, unpacked))
                        {
                            Log("Input: %s: save %d doesn't unpack (from save %d)", path.c_str(), index, from);
                            return false;
                        }
                        save = &unpacked;
                    }
                    if (save && index >= 0)
                    {
                        // (A save is a few KB. One far larger, or all of them together beyond a demo's own limit,
                        // is no run's.)
                        saved += save->size();
                        if (save->empty() || save->size() > Demo::MAX_SAVE || saved > Demo::MAX_UNPACKED)
                        {
                            Log("Input: %s: save %d is %s", path.c_str(), index, save->empty() ? "empty" : "too large");
                            return false;
                        }
                        // (FTL's loader checks nothing of its file: a save that isn't whole and within what a run
                        // can hold never reaches it. RewindSave.cpp.)
                        const std::string problem = Save::Problem(*save);
                        if (!problem.empty())
                        {
                            Log("Input: %s: save %d isn't a save FTL can load: %s", path.c_str(), index, problem.c_str());
                            return false;
                        }
                        if (index >= (int)g_saves.size()) g_saves.resize(index + 1);
                        g_saves[index].swap(*save);
                    }
                }
                if (!ok)
                {
                    Log("Input: %s: a %s chunk doesn't decode", path.c_str(), chunk.tag.c_str());
                    return false;
                }
            }
            return true;
        }

        bool StartPlayback(const std::string &path)
        {
            std::vector<Event> events;
            g_sync.clear();
            g_syncNext = 0;
            g_syncChecked = 0;
            g_desynced = false;
            g_saves.clear();
            ResetUnlocks();
            g_timerAtStart = false;
            g_startsAt = 0;
            g_lastLoaded = -1;
            g_keepSave = false;
            g_demoPlayed = Demo::IsDemo(path);
            if (g_demoPlayed)
            {
                if (!ReadDemo(path, events))
                {
                    g_saves.clear();
                    g_sync.clear();
                    return false;
                }
                // (Its log's event choices: the tick each was taken in, the one before the log's, and the choice from 0.)
                for (const Index::LogLine &line : Index::ReadLog(path))
                {
                    if (line.kind == Index::LOG_CHOICE && line.tick > 0 && line.value >= 1) g_logChoices.emplace_back(line.tick - 1, line.value - 1);
                }
                return BeginPlayback(path, events);
            }
            std::ifstream in(path);
            if (!in)
            {
                Log("Input: can't read the recording %s", path.c_str());
                return false;
            }
            std::string line;
            while (std::getline(in, line))
            {
                if (line.empty() || line[0] == '#') continue;
                std::istringstream words(line);
                Event event{0, -1, {0}, 0};
                std::string name;
                if (!(words >> event.tick >> name)) continue;
                for (int kind = 0; kind < KIND_COUNT; ++kind)
                {
                    if (name == KIND_NAMES[kind]) event.kind = kind;
                }
                if (event.kind < 0)
                {
                    Log("Input: unknown event '%s' in %s", name.c_str(), path.c_str());
                    return false;
                }
                int arg;
                while (event.count < 7 && (words >> arg)) event.args[event.count++] = arg;
                events.push_back(event);
            }
            return BeginPlayback(path, events);
        }

        static bool BeginPlayback(const std::string &path, std::vector<Event> &events)
        {
            g_events.swap(events);
            g_next = 0;
            g_loadKeep = false;
            g_questsKept = g_unsavedKept = false;
            for (const Event &e : g_events)
            {
                if (e.kind != LOAD || e.count < 3) continue;
                g_questsKept = true;
                g_unsavedKept = g_unsavedKept || (e.args[2] & LOAD_UNSAVED);
            }
            LogWindowTranslation();
            g_playersShips = g_demoPlayed ? ShipsNow() : -1;
            g_mode = Mode::Play;
            g_worldFromPlayback = true;
            g_heldButtons = 0;
            g_meta.clear();
            Index::Reset();
            g_origin = Tick::Count();
            if (g_timerAtStart) Index::StartTimer();   // (as the recording's: the markers worked out again are the demo's)
            g_ended = false;
            g_skipped = false;
            g_frozen = false;
            g_takenOver = false;   // (a REWIND whose RETURN failed may have left it set)
            g_taken.clear();
            g_takenSync.clear();
            g_shift = g_ctrl = false;
            // (From where the recording says its event choices: its options' sixth value.)
            g_saidFrom = NO_ACTION;
            for (const Event &e : g_events)
            {
                if (e.kind != OPTIONS || e.count < 6 || !e.args[5]) continue;
                g_saidFrom = e.tick;
                break;
            }
            g_choiceTick = g_overruledFirst = NO_ACTION;
            g_overruled = 0;
            g_loadEvent = -1;
            ApplyShips(false);
            Log("Input: playing %s, %u events to tick %u%s%s", path.c_str(), (unsigned)g_events.size(),
                g_events.empty() ? 0u : g_events.back().tick,
                g_sync.empty() ? "" : (", " + std::to_string(g_sync.size()) + " state hashes to check").c_str(),
                g_saves.empty() ? "" : (", " + std::to_string(g_saves.size()) + " saves").c_str());
            return true;
        }

        // After every tick: a recording takes the state's hash every SYNC_EVERY ticks and journals what is new every
        // JOURNAL_EVERY; a playback checks the demo's hashes and reports the first that differs (the desync report).
        void AfterTick()
        {
            g_unlockLine = false;   // (an unlock no event's box followed: the test console's)
            if (g_mode == Mode::Record || (g_mode == Mode::Play && g_takenOver)) SaySettings(false);
            if (g_mode == Mode::Play && g_takenOver) KeepOwn();
            if (g_mode == Mode::Play && !g_takenOver && g_players.kept)
            {
                // (FTL's frame limit is the watching player's, whatever the demo's clicks in its options set: how
                // their game draws, no part of the run.)
                SettingValues *settings = G_->GetSettings();
                if (settings->frameLimit != g_players.frameLimit) settings->frameLimit = g_players.frameLimit;
            }
            if (g_mode == Mode::Record && g_demo)
            {
                // (Not once the game is closing: a playback goes to the main menu there instead. Nor while the run is
                // idle, nothing changing: an idle hour costs the demo nothing.)
                if (RunTick() % SYNC_EVERY == 0 && G_->GetCApp()->Running && !Index::Idle()) g_sync.emplace_back(RunTick(), Hash::Now());
                if (RunTick() - g_journaledAt >= JOURNAL_EVERY) Journal();
                // Idle stretches frozen (two idle hours must be quick to seek through): once the
                // run is idle (Index) and paused, or idle FREEZE_RUNNING ticks while it runs, the game's loop stands
                // still (Tick) until the player's next input, and the demo says where it began (FREEZE). The ticks go
                // on, so the run's time, the timer and the time line stay as they were; a playback stands still there
                // too, and a seek goes through such a stretch at once. Paused, nothing of it shows (FTL's pause holds
                // everything already); running, the crew's and the ship's animations hold too, until the player is back.
                // (Not while a checkpoint is under way: it needs the game's loop.)
                CommandGui *gui = G_->GetCApp()->gui;
                if (!g_frozen && Index::Idle() && !Recorder::CheckpointPending() && G_->GetCApp()->Running && gui &&
                    (gui->bPaused || Index::IdleFor() >= FREEZE_RUNNING))
                {
                    Add(FREEZE, {});
                    g_frozen = true;
                    Log("Input: the idle stretch is frozen from tick %u (%s)", RunTick(), gui->bPaused ? "paused" : "running");
                }
            }
            else if (g_mode == Mode::Play && g_takenOver)
            {
                if (RunTick() % SYNC_EVERY == 0) g_takenSync.emplace_back(RunTick(), Hash::Now());
            }
            else if (g_mode == Mode::Play && !g_skipped)
            {
                // (Not once the rest of the input is left out: a seek leaves the run over a few ticks without it, and
                // a state hash due then is no longer the recording's. The playback starts again after.)
                NoteUnlockSites();
                if (g_guessAt >= 0 && !g_beamFired)
                {
                    int beamSide = 0, spaceId = 0;
                    CarryOver::Counters(beamSide, spaceId);
                    g_beamFired = beamSide != g_lastSide;
                }
                while (g_syncNext < g_sync.size() && g_sync[g_syncNext].first < RunTick()) ++g_syncNext;
                if (g_syncNext < g_sync.size() && g_sync[g_syncNext].first == RunTick())
                {
                    uint64_t now = Hash::Now();
                    ++g_syncChecked;
                    if (now == g_sync[g_syncNext].second && g_unlocks.trial >= 0 && RunTick() >= g_unlocks.trialTick)
                    {
                        Log("Input: with the %s locked at the run's start the playback is the recording's at tick %u: it stays so",
                            ShipName(g_unlocks.trial), RunTick());
                        g_unlocks.trial = -1;
                    }
                    if (now == g_sync[g_syncNext].second && g_unlocks.lowEndTrial && RunTick() >= g_unlocks.lowEndTick)
                    {
                        Log("Input: as FTL's low-end mode played, the playback is the recording's at tick %u: it stays so", RunTick());
                        g_unlocks.lowEndTrial = false;
                    }
                    if (now == g_sync[g_syncNext].second && g_unlocks.logTrial && RunTick() >= g_unlocks.logTick)
                    {
                        Log("Input: with the event choices as the demo's log has them the playback is the recording's at tick %u: it stays so", RunTick());
                        g_unlocks.logTrial = false;
                    }
                    if (now != g_sync[g_syncNext].second && !g_desynced)
                    {
                        g_desynced = true;
                        Log("Input: DESYNC at tick %u: the recording's state was %016llx, the playback's is %016llx",
                            RunTick(), (unsigned long long)g_sync[g_syncNext].second, (unsigned long long)now);
                    }
                    ++g_syncNext;
                }
            }
        }

        bool Desynced() { return g_desynced; }

        // The tick of the next state hash the playback has yet to compare (NO_ACTION: none left).
        uint32_t NextHash()
        {
            if (g_mode != Mode::Play) return NO_ACTION;
            for (size_t n = g_syncNext; n < g_sync.size(); ++n)
            {
                if (g_sync[n].first >= RunTick()) return g_sync[n].first;
            }
            return NO_ACTION;
        }

        void SyncCounts(size_t &checked, size_t &total)
        {
            checked = g_syncChecked;
            total = g_mode == Mode::Play ? g_sync.size() : 0;
        }

        // (A load after a checkpoint's LEAVE 1 is that checkpoint's: no session of its own.)
        int PlaybackSessions()
        {
            // (A LEAVE at the main menu does nothing in the game, so it makes the load after it no checkpoint's.)
            int sessions = 0;
            bool checkpoint = false, inRun = false;
            for (const Event &e : g_events)
            {
                if (e.kind == START_RUN) inRun = true;
                if (e.kind == LEAVE && inRun)
                {
                    checkpoint = e.count > 0 && e.args[0] == 1;
                    inRun = false;
                }
                // (A crash: the load after it is a session's, after a checkpoint's LEAVE 1 too.)
                else if (e.kind == LEAVE && e.count > 0 && e.args[0] == 2) checkpoint = false;
                if (e.kind != LOAD) continue;
                if (!checkpoint) ++sessions;
                checkpoint = false;
                inRun = true;
            }
            return sessions;
        }

        uint32_t PlaybackSeed()
        {
            for (const Event &e : g_events)
            {
                if (e.kind == LOAD && e.count > 1) return (uint32_t)e.args[1];
                if (e.kind == SEED && e.count > 0) return (uint32_t)e.args[0];
            }
            return 0;
        }

        // (The player seeks again from further back, where it went out of step after a checkpoint's load.)
        void ClearDesync() { g_desynced = false; }

        // The player's input (keys, the mouse, text, the window's focus), not what the recorder put in the demo.
        static bool IsInput(int kind) { return kind <= MODIFIERS || kind == SCROLL || kind == FOCUS_PAUSE; }

        // The tick of the playback's last input of the player's (NO_ACTION: none).
        uint32_t LastInputTick()
        {
            for (auto e = g_events.rbegin(); e != g_events.rend(); ++e)
            {
                if (IsInput(e->kind)) return e->tick;
            }
            return NO_ACTION;
        }

        // The stretches from `from` to `to` without any of the player's input for at least `length` ticks.
        std::vector<std::pair<uint32_t, uint32_t>> QuietStretches(uint32_t from, uint32_t to, uint32_t length)
        {
            std::vector<std::pair<uint32_t, uint32_t>> out;
            uint32_t since = from;
            auto quiet = [&](uint32_t until) {
                if (until > since && until - since >= length) out.emplace_back(since, until);
            };
            for (const Event &e : g_events)
            {
                if (e.tick < from || !IsInput(e.kind)) continue;
                if (e.tick >= to) break;
                quiet(e.tick);
                since = e.tick + 1;
            }
            quiet(to);
            return out;
        }

        // A key's name, as FTL's controls list them, and the control it is FTL's key for (the recording's hotkeys are
        // the ones in force): for the input log.
        static std::string KeyName(int key)
        {
            static const std::pair<int, const char *> NAMES[] = {
                {8, "Backspace"}, {9, "Tab"}, {13, "Enter"}, {27, "Escape"}, {32, "Space"}, {127, "Delete"}, {266, "Keypad ."},
                {267, "Keypad /"}, {268, "Keypad *"}, {269, "Keypad -"}, {270, "Keypad +"}, {271, "Keypad Enter"}, {273, "Up"},
                {274, "Down"}, {275, "Right"}, {276, "Left"}, {277, "Insert"}, {278, "Home"}, {279, "End"}, {280, "Page Up"},
                {281, "Page Down"}, {303, "Shift"}, {304, "Shift"}, {305, "Ctrl"}, {306, "Ctrl"}, {307, "Alt"}, {308, "Alt"}};
            std::string name;
            for (const auto &n : NAMES)
            {
                if (n.first == key) name = n.second;
            }
            if (name.empty() && key > 32 && key < 127) name = std::string(1, (char)std::toupper(key));
            if (name.empty() && key >= 256 && key <= 265) name = "Keypad " + std::to_string(key - 256);
            if (name.empty() && key >= 282 && key <= 296) name = "F" + std::to_string(key - 281);
            if (name.empty()) name = "key " + std::to_string(key);
            // (One of FTL's controls: what it does, as FTL's controls page names it; which key the player had it on
            // says nothing of the run.)
            for (const auto &list : G_->GetSettings()->hotkeys)
            {
                for (const HotkeyDesc &hotkey : list)
                {
                    if (hotkey.key != key || hotkey.name.empty()) continue;
                    TextLibrary *library = G_->GetTextLibrary();
                    std::string control = library ? library->GetText("hotkey_" + hotkey.name) : std::string();
                    if (control.empty() || control.find("hotkey_") != std::string::npos || control.find("Could not find") != std::string::npos)
                    {
                        control = hotkey.name;
                        std::replace(control.begin(), control.end(), '_', ' ');
                    }
                    return control;
                }
            }
            return "Key " + name;
        }

        static std::string Described(const Event &event)
        {
            const int *a = event.args;
            switch (event.kind)
            {
            case KEY_DOWN: return KeyName(a[0]);
            case L_DOWN: return "Left click at " + std::to_string(a[0]) + "," + std::to_string(a[1]);
            case R_DOWN: return "Right click at " + std::to_string(a[0]) + "," + std::to_string(a[1]);
            case M_DOWN: return "Middle click at " + std::to_string(a[0]) + "," + std::to_string(a[1]);
            case WHEEL: return a[0] ? "Wheel up" : "Wheel down";
            case SCROLL: return a[0] < 0 ? "Wheel up" : "Wheel down";
            case FOCUS_PAUSE: return a[0] ? "Paused: the game's window lost focus" : std::string();
            default: return std::string();
            }
        }

        static void Apply(const Event &event)
        {
            if (IsInput(event.kind)) g_frozen = false;   // (a frozen idle stretch ends with the player's input)
            CApp *app = G_->GetCApp();
            const int *a = event.args;
            if (Player::InputLogShown())
            {
                std::string text = Described(event);
                if (!text.empty()) Player::NoteInput(text);
            }
            // A demo's input is its run's. At the main menu (before its first load, after its run was left) it has
            // none: FTL's menu there has Quit and the options, and a demo's clicks pressed them.
            if (g_demoPlayed && !FromTheHangar() && app->menu.bOpen && (event.kind <= BLUR || event.kind == SCROLL || event.kind == FOCUS_PAUSE)) return;
            Injected injected;
            Played played;
            GameCoordinates gameCoordinates(app);
            NoteButtons(event);
            switch (event.kind)
            {
            case KEY_DOWN: app->OnKeyDown((SDLKey)a[0]); break;
            case KEY_UP: app->OnKeyUp((SDLKey)a[0]); break;
            case MOUSE_MOVE: app->OnMouseMove(a[0], a[1], a[2], a[3], a[4] != 0, a[5] != 0, a[6] != 0); break;
            case L_DOWN:
                Player::RecordedClick(a[0], a[1], false);
                app->OnLButtonDown(a[0], a[1]);
                break;
            case L_UP: app->OnLButtonUp(a[0], a[1]); break;
            case R_DOWN:
                Player::RecordedClick(a[0], a[1], true);
                app->OnRButtonDown(a[0], a[1]);
                break;
            case R_UP: app->OnRButtonUp(a[0], a[1]); break;
            case M_DOWN: app->OnMButtonDown(a[0], a[1]); break;
            case M_UP: app->OnMButtonUp(a[0], a[1]); break;
            case WHEEL: app->OnMouseWheel(a[0] != 0, a[1] != 0); break;
            case SCROLL: break;   // (the game takes no mouse wheel: only Rewind's windows do, which a playback leaves be)
            case FOCUS_PAUSE:
                if (app->gui) app->gui->SetPaused(a[0] != 0, a[1] != 0);
                break;
            case TEXT_INPUT: app->OnTextInput(a[0]); break;
            case TEXT_EVENT: app->OnTextEvent((CEvent::TextEvent)a[0]); break;
            case FOCUS: app->OnInputFocus(); break;
            case BLUR: app->OnInputBlur(); break;
            case MODIFIERS:
                g_shift = a[0] != 0;
                g_ctrl = a[1] != 0;
                break;
            case SEED:
                CarryOver::Restore();
                CarryOver::FreshCounters(false);
                g_gameClosed = false;
                Random::SeedAll((uint32_t)a[0]);
                break;
            case HANGAR: app->menu.shipBuilder.Open(); break;
            case START_RUN: app->menu.shipBuilder.Finish(); break;
            case END: g_ended = true; break;
            case LOAD: Load(a[0], (uint32_t)a[1], event.count > 2 && (a[2] & LOAD_OWN)); break;
            case LEAVE: Leave(event.count > 0 ? a[0] : 0); break;
            case OPTIONS:
            {
                KeepOptions();
                SettingValues *settings = G_->GetSettings();
                settings->difficulty = a[0];
                settings->bDlcEnabled = a[1] != 0;
                settings->dialogKeys = a[2];
                // (Texts' widths decide where things sit, so what a click lands on: the demo's language plays.)
                if (a[3] >= 0 && a[3] < (int)(sizeof(LANGUAGES) / sizeof(LANGUAGES[0]))) SwitchLanguage(LANGUAGES[a[3]]);
                else
                {
                    // (None of FTL's own, or none set: what such a game shows is its English texts, whatever the
                    // watching player's language.)
                    Log("Input: the recording's language (%d) is none this game knows: it plays in English", a[3]);
                    SwitchLanguage(LANGUAGES[0]);
                }
                // (The event text size, since 0.71: the box's lines, so where its choices sit. A demo of before
                // then doesn't say it: BeforeLoad.)
                if (ChoiceBox *box = event.count >= 5 ? EventBox() : nullptr)
                {
                    if (box->fontSize != a[4]) Log("Input: the event text size is the recording's, %d (the game had %d), tick %u", a[4], box->fontSize, RunTick());
                    box->fontSize = a[4];
                }
                break;
            }
            case CHOICE:
                g_choiceSaid = a[0];
                g_choiceTick = RunTick();
                break;
            case HOTKEY:
            {
                KeepOptions();
                SettingValues *settings = G_->GetSettings();
                // (A demo of before 0.70: the note's control, one past FTL's own on the second page. See SetKeys.)
                if (a[0] == 1 && a[1] == (int)settings->hotkeys[1].size() && a[1] > 0 && settings->hotkeys[1].back().name != OLD_NOTE)
                {
                    HotkeyDesc note;
                    note.name = OLD_NOTE;
                    note.key = 0;
                    settings->hotkeys[1].push_back(note);
                }
                if (a[0] >= 0 && a[0] < (int)settings->hotkeys.size() && a[1] >= 0 && a[1] < (int)settings->hotkeys[a[0]].size())
                {
                    settings->hotkeys[a[0]][a[1]].key = a[2];
                }
                break;
            }
            case CONSOLE:
                KeepOptions();
                break;
            case FREEZE: g_frozen = true; break;
            default: break;
            }
        }

        // The game's mouse where the recording's was when its run reached one of its loads (`event`, a LOAD's index;
        // the run's first load if there is none), with no button held: a seek that goes to that load from somewhere
        // else (through the main menu) moves it there before it leaves the run. What FTL keeps from one run to the
        // next and sets as the mouse moves over it (the weapon boxes' hover, which a release of the button goes by) is
        // then as the recording had it, not as the seek's starting point left it (otherwise a release right after a
        // checkpoint, its press before it, arms the weapon the seek's start had the mouse on).
        // A demo that begins with its load (every demo since the run's first beacon became its start) has no mouse
        // event before it: the recorded game's mouse was where the demo's first mouse event finds it (a button's, or
        // where a move set out from). Watching it from the browser, the game's mouse was where the watching player
        // clicked WATCH or the row: a release right after the load (the click that answered the run's first event, its
        // press before the demo) went by what that left under the mouse, a weapon box armed, and the playback went out
        // of step at its first state hash. So a playback's start (Player::Open) puts it there too.
        void MouseAsRecorded(long event)
        {
            if (g_mode != Mode::Play || g_events.empty()) return;
            size_t at = event >= 0 ? (size_t)event : g_events.size();
            for (size_t i = 0; i < g_events.size() && event < 0; ++i)
            {
                if (g_events[i].kind != LOAD) continue;
                at = i;
                break;
            }
            if (at >= g_events.size()) return;   // (a demo that begins in the hangar: no load)
            for (size_t i = std::min(at, g_events.size()); i-- > 0;)
            {
                const Event &e = g_events[i];
                if (!IsMouse(e.kind)) continue;
                Apply(Event{e.tick, MOUSE_MOVE, {e.args[0], e.args[1], 0, 0, 0, 0, 0}, 7});
                return;
            }
            for (size_t i = at; i < g_events.size(); ++i)
            {
                const Event &e = g_events[i];
                if (!IsMouse(e.kind)) continue;
                int x = e.args[0], y = e.args[1];
                if (e.kind == MOUSE_MOVE) x -= e.args[2], y -= e.args[3];   // (where the move set out from)
                Apply(Event{e.tick, MOUSE_MOVE, {x, y, 0, 0, 0, 0, 0}, 7});
                return;
            }
        }

        void ReleaseHeldButtons()
        {
            if (g_mode != Mode::Play || !g_heldButtons) return;
            int held = g_heldButtons;
            Log("Input: the demo's %s let go at %d,%d for the look", held == 1 ? "left button" : "buttons", g_mouseX, g_mouseY);
            if (held & 1) Apply(Event{RunTick(), L_UP, {g_mouseX, g_mouseY, 0, 0, 0, 0, 0}, 2});
            if (held & 2) Apply(Event{RunTick(), R_UP, {g_mouseX, g_mouseY, 0, 0, 0, 0, 0}, 2});
            if (held & 4) Apply(Event{RunTick(), M_UP, {g_mouseX, g_mouseY, 0, 0, 0, 0, 0}, 2});
        }

        void BeforeTick()
        {
            g_clockStarted = true;
            if (g_mode != Mode::Play || g_takenOver) return;
            uint32_t now = RunTick();
            // A demo a crash cut short has no END: it is over once its input is.
            if (g_next >= g_events.size() && (g_events.empty() || now > g_events.back().tick)) g_ended = true;
            while (g_next < g_events.size() && g_events[g_next].tick <= now)
            {
                const Event &event = g_events[g_next++];
                if (event.tick < now)
                {
                    static int late = 0;
                    if (++late <= 5) Log("Input: event %s of tick %u played late, at tick %u", KIND_NAMES[event.kind], event.tick, now);
                }
                // Shift or Ctrl recorded right after a key or click of the same tick: the game asked for it while it
                // handled that one (pressed in the same tick, Shift+1 at once from a macro), so it has it there.
                if (event.kind <= WHEEL && g_next < g_events.size() && g_events[g_next].kind == MODIFIERS && g_events[g_next].tick == event.tick)
                {
                    g_shift = g_events[g_next].args[0] != 0;
                    g_ctrl = g_events[g_next].args[1] != 0;
                }
                if (event.kind == LOAD) g_loadEvent = (long)g_next - 1;
                Apply(event);
            }
        }

        // A new run's seed.
        void Seed(uint32_t seed)
        {
            Record(SEED, {(int)seed});
            if (g_mode == Mode::Record)
            {
                g_seed = seed;
                if (g_demo)
                {
                    g_journal.Append(Demo::Chunk{"INIT", Demo::Pairs({{"tick", std::to_string(RunTick())}, {"seed", std::to_string(seed)}})},
                                     false);
                }
            }
            CarryOver::Restore();
            CarryOver::FreshCounters(false);
            Random::SeedAll(seed);
        }

        void Key(int key)
        {
            CApp *app = G_->GetCApp();
            Injected injected;
            app->OnKeyDown((SDLKey)key);
            app->OnKeyUp((SDLKey)key);
        }

    }
}

// FTL's debug console (its cheat commands) stays closed.
HOOK_STATIC(Settings, GetCommandConsole, () -> char)
{
    LOG_HOOK("HOOK_STATIC -> Settings::GetCommandConsole -> Begin (RewindInput.cpp)\n")
    return 0;
}

using Rewind::Input::Allow;
using Rewind::Input::Handler;

// The player's input: FTL's platform layer hands each event to SILEventHandler, which would call CApp::OnEvent through
// the virtual table, but when the table holds CApp's own (it always does) it runs CApp::OnEvent's body itself: a call
// of CEvent::OnEvent. A hook on CApp::OnEvent never sees an event, the one on CEvent::OnEvent sees them all.
//
// The mouse wheel: FTL has no use for it (it never calls CApp::OnMouseWheel for it). Only Rewind's windows take it,
// and Rewind's pages of FTL's controls; the event goes on into the game without it (its position still moves the
// mouse). Demos hold no SCROLL.
HOOK_METHOD_PRIORITY(CEvent, OnEvent, -9000, (const InputEvent *event) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CEvent::OnEvent -> Begin (RewindInput.cpp)\n")
    Rewind::Input::Dispatch dispatch;
    if (event->type == InputEventType::INPUT_EVENT_MOUSE && ((const MouseInputEvent *)&event->event)->scroll != 0.f)
    {
        float scroll = ((const MouseInputEvent *)&event->event)->scroll;
        const int steps[] = {scroll < 0.f ? -1000 : 1000};
        if (!Rewind::Input::TakenByWindows(Rewind::Input::SCROLL, steps))
            Rewind::Controls::PageInput(Rewind::Controls::PAGE_WHEEL, scroll < 0.f ? 1 : -1, 0);   // (up: less than 0)
        InputEvent without = *event;
        ((MouseInputEvent *)&without.event)->scroll = 0.f;
        super(&without);
        return;
    }
    super(event);
}

HOOK_METHOD_PRIORITY(CApp, OnKeyDown, -9000, (SDLKey key) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnKeyDown -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::KEY_DOWN, {(int)key})) return;
    Handler handler;
    super(key);
}

HOOK_METHOD_PRIORITY(CApp, OnKeyUp, -9000, (SDLKey key) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnKeyUp -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::KEY_UP, {(int)key})) return;
    Handler handler;
    super(key);
}

HOOK_METHOD_PRIORITY(CApp, OnMouseMove, -9000, (int x, int y, int xdiff, int ydiff, bool holdingLMB, bool holdingRMB, bool holdingMMB) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnMouseMove -> Begin (RewindInput.cpp)\n")
    Point at = TranslateMouse(x, y);
    if (!Allow(Rewind::Input::MOUSE_MOVE, {at.x, at.y, xdiff, ydiff, holdingLMB ? 1 : 0, holdingRMB ? 1 : 0, holdingMMB ? 1 : 0})) return;
    Rewind::Input::NoteMouse(at.x, at.y);
    Handler handler;
    super(x, y, xdiff, ydiff, holdingLMB, holdingRMB, holdingMMB);
}

HOOK_METHOD_PRIORITY(CApp, OnLButtonDown, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnLButtonDown -> Begin (RewindInput.cpp)\n")
    Point at = TranslateMouse(x, y);
    if (!Allow(Rewind::Input::L_DOWN, {at.x, at.y})) return;
    Handler handler;
    super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnLButtonUp, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnLButtonUp -> Begin (RewindInput.cpp)\n")
    Point at = TranslateMouse(x, y);
    if (!Allow(Rewind::Input::L_UP, {at.x, at.y})) return;
    Handler handler;
    super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnRButtonDown, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnRButtonDown -> Begin (RewindInput.cpp)\n")
    Point at = TranslateMouse(x, y);
    if (!Allow(Rewind::Input::R_DOWN, {at.x, at.y})) return;
    Handler handler;
    super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnRButtonUp, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnRButtonUp -> Begin (RewindInput.cpp)\n")
    Point at = TranslateMouse(x, y);
    if (!Allow(Rewind::Input::R_UP, {at.x, at.y})) return;
    Handler handler;
    super(x, y);
}

HOOK_METHOD_PRIORITY(CApp, OnMButtonDown, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnMButtonDown -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::M_DOWN, {x, y})) return;
    Handler handler;
    super(x, y);
}

// CApp doesn't override these two: they are CEvent's.
HOOK_METHOD_PRIORITY(CEvent, OnMButtonUp, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CEvent::OnMButtonUp -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::M_UP, {x, y})) return;
    Handler handler;
    super(x, y);
}

HOOK_METHOD_PRIORITY(CEvent, OnMouseWheel, -9000, (bool up, bool down) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CEvent::OnMouseWheel -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::WHEEL, {up ? 1 : 0, down ? 1 : 0})) return;
    Handler handler;
    super(up, down);
}

HOOK_METHOD_PRIORITY(CApp, OnTextInput, -9000, (int ch) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnTextInput -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::TEXT_INPUT, {ch})) return;
    Handler handler;
    super(ch);
}

HOOK_METHOD_PRIORITY(CApp, OnTextEvent, -9000, (CEvent::TextEvent textEvent) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnTextEvent -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::TEXT_EVENT, {(int)textEvent})) return;
    Handler handler;
    super(textEvent);
}

HOOK_METHOD_PRIORITY(CApp, OnInputFocus, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnInputFocus -> Begin (RewindInput.cpp)\n")
    if (!Allow(Rewind::Input::FOCUS, {})) return;
    Handler handler;
    super();
}

HOOK_METHOD_PRIORITY(CApp, OnInputBlur, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnInputBlur -> Begin (RewindInput.cpp)\n")
    Rewind::Windows::LostFocus();   // (a key held in one of Rewind's fields: its release won't come)
    Rewind::Seeds::LostFocus();
    Rewind::Player::LostFocus();
    Rewind::Speed::LostFocus();
    if (!Allow(Rewind::Input::BLUR, {})) return;
    Handler handler;
    super();
}

HOOK_STATIC_PRIORITY(CEvent, GetShiftState, -9000, () -> bool)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CEvent::GetShiftState -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play) return Rewind::Input::Modifier(true, false);
    return Rewind::Input::Modifier(true, super());
}

HOOK_STATIC_PRIORITY(CEvent, GetCtrlState, -9000, () -> bool)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> CEvent::GetCtrlState -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play) return Rewind::Input::Modifier(false, false);
    return Rewind::Input::Modifier(false, super());
}

#ifdef __linux__
// Linux: FTL's frame timing (CFPS::GetTime: the frame limiter in CApp::OnExecute, the frame rate) asks SIL's time_now
// below, where Windows' FTL reads the system's clock itself: it keeps real time, as on Windows. (With the ticks' clock,
// the frame limiter would wait for ever: that clock stands still between ticks.)
static bool g_frameTiming = false;

HOOK_METHOD_PRIORITY(CFPS, GetTime, -9000, () -> double)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CFPS::GetTime -> Begin (RewindInput.cpp)\n")
    bool was = g_frameTiming;
    g_frameTiming = true;
    double time = super();
    g_frameTiming = was;
    return time;
}
#endif

// The game's clock on the main thread counts ticks, once the main loop runs (other threads, like the sound's, keep
// real time).
HOOK_GLOBAL_PRIORITY(time_now, -9000, () -> double)
{
    LOG_HOOK("HOOK_GLOBAL_PRIORITY -> time_now -> Begin (RewindInput.cpp)\n")
#ifdef __linux__
    if (g_frameTiming) return super();
#endif
    if (Rewind::Tick::Fixed() && Rewind::Input::ClockStarted() && Rewind::MainThread()) return Rewind::Input::VirtualTime();
    return super();
}

// FTL pauses when its window loses focus, and puts the pause back as it was when it gets it again: CApp::GenInputEvents
// asks the platform layer about the focus once a frame (WM_ACTIVATE sets it) and runs OnInputBlur or OnInputFocus
// inlined, where their hooks don't see it. Of what they do, only CommandGui::SetPaused(paused, false) reaches the game
// (the rest is the mouse pointer's). Recording, that call is recorded (FOCUS_PAUSE) and a playback makes it at the same
// tick; the watching player's own focus is ignored.
HOOK_METHOD_PRIORITY(CApp, GenInputEvents, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::GenInputEvents -> Begin (RewindInput.cpp)\n")
    Rewind::Input::FocusCheck check;
    super();
}

HOOK_METHOD_PRIORITY(CommandGui, SetPaused, -9000, (bool val, bool isAutoPause) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CommandGui::SetPaused -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::IgnoreFocusPause()) return;
    // (Back from full screen left with Alt+Tab, where the game ran no tick: that time first, still paused.)
    if (Rewind::Input::CheckingFocus()) Rewind::Tick::Settle();
    Rewind::Input::NoteFocusPause(val, isAutoPause);
    super(val, isAutoPause);
}

// While a recording plays, the options in force are the recording's: none of them may reach settings.ini.
HOOK_STATIC_PRIORITY(Settings, SaveSettings, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::SaveSettings -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play) return;
    // (Nor from a game that verifies a demo: the game folder's settings.ini is the player's, and other games read it.)
    if (Rewind::Verify::CommandLine()) return;
    super();
}

// Nor does a demo change the watching player's window: full screen and vsync, which its clicks in FTL's options
// screen would switch (FTL's only caller, OptionsScreen::CheckSelection). Not in REWIND's play either: RETURN's
// keyframe would take the setting back and leave the window as it is.
HOOK_STATIC_PRIORITY(Settings, ToggleFullScreen, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::ToggleFullScreen -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play && !Rewind::Player::OwnOptionsOpen())
    {
        Rewind::Log("Input: full screen isn't switched while a demo plays, at tick %u (the window is the watching player's)", Rewind::Input::RunTick());
        return;
    }
    super();
}

// Nor any other way FTL's options screen has of switching it (Input::BeforeFullScreen): FTL applies the display mode
// here, at the start of every frame it draws.
HOOK_METHOD_PRIORITY(CApp, UpdateFullScreen, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::UpdateFullScreen -> Begin (RewindInput.cpp)\n")
    Rewind::Input::BeforeFullScreen();
    super();
    Rewind::Input::AfterFullScreen();
}

HOOK_STATIC_PRIORITY(Settings, ToggleVSync, -9000, () -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> Settings::ToggleVSync -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play && !Rewind::Player::OwnOptionsOpen())
    {
        Rewind::Log("Input: vsync isn't switched while a demo plays, at tick %u (the window is the watching player's)", Rewind::Input::RunTick());
        return;
    }
    super();
}

// While a recording plays, nothing reaches the player's profile (scores, achievements, unlocks): ScoreKeeper::Save
// writes it all.
HOOK_METHOD_PRIORITY(ScoreKeeper, Save, -9000, (bool newHighScore) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ScoreKeeper::Save -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play) return;
    if (newHighScore && Rewind::Input::WorldFromPlayback())
    {
        // (Quitting the game: FTL saves the profile with a high score when its game over screen is up. After a demo
        // that ended in a game over, that screen is the demo's: its score isn't the player's.)
        Rewind::Log("Input: the profile saved without the watched demo's score (its game over is still on screen)");
        newHighScore = false;
    }
    super(newHighScore);
}

// An event's box is made from its text: FTL's line for a ship unlocked just before is taken off it first (Input,
// "The profile's unlocked ships"), so the box is the same for every profile.
// (CreateChoiceBox1 in the lists is FTL's WorldManager::CreateChoiceBox, which CreateLocation and UpdateLocation call;
// the lists' CreateChoiceBox is the part GCC split off it.)
HOOK_METHOD_PRIORITY(WorldManager, CreateChoiceBox1, -9000, (LocationEvent *event) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::CreateChoiceBox1 -> Begin (RewindInput.cpp)\n")
    Rewind::Input::BeforeChoiceBox(event);
    super(event);
}

// Continue (CApp::OnLoop, the main menu's choice 9, is LoadGame's only caller): the recorder resumes the run's demo,
// then the load is seeded and recorded, or played.
HOOK_METHOD_PRIORITY(WorldManager, LoadGame, -9000, (const std::string &fileName) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::LoadGame -> Begin (RewindInput.cpp)\n")
    Rewind::Recorder::BeforeLoad(fileName);
    Rewind::Input::BeforeLoad(fileName);
    super(fileName);
    Rewind::Input::AfterLoad();
    Rewind::Recorder::AfterLoad();
}

// A playback's run saves, loads and deletes its own continue file, never the player's (WorldManager::SaveGame,
// Continue and FileHelper::deleteAllSaveFiles all ask this for the file). An export's poll saves to a file of its own
// (RewindHindsight.cpp): the playback's file stays the game's own save, which a check compares.
HOOK_STATIC_PRIORITY(FileHelper, getSaveFile, -9000, () -> std::string)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> FileHelper::getSaveFile -> Begin (RewindInput.cpp)\n")
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play)
    {
#ifdef REWIND_HINDSIGHT
        std::string exported;
        if (Rewind::Export::SaveFile(exported)) return exported;
#endif
        return Rewind::Input::PlaybackSaveFile();
    }
    return super();
}

// A playback never closes the game: where the recording's player chose Save and Quit (8) or Quit (2), the playback
// takes FTL's Main Menu command (5) instead, and goes on from the main menu (in CApp::OnLoop's switch).
HOOK_METHOD_PRIORITY(CommandGui, GetCommand, -9000, () -> int)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CommandGui::GetCommand -> Begin (RewindInput.cpp)\n")
    int command = super();
    if ((command == 8 || command == 2) && Rewind::Input::GetMode() == Rewind::Input::Mode::Play)
    {
        Rewind::Log("Input: the recording quits the game at tick %u; the playback goes to the main menu", Rewind::Input::RunTick());
        Rewind::Input::g_gameClosed = true;   // (a new FTL went on from here: its counters, BeforeLoad)
        return 5;
    }
    return command;
}
