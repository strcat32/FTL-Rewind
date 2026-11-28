#include "Global.h"
#include "Rewind.h"

#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

// Watching a demo. The player starts a playback from the main menu (the demo browser; F9 plays the newest demo) and
// the game plays it back; the player's own input doesn't reach the game (but while paused, below), and Rewind's keys
// steer the playback:
//   Space        pause or play
//   + and -      faster or slower: 1/4x, 1/2x, 1x, 2x, 4x, 8x, 16x (Up and Down too)
//   .            one tick on, while paused
//   Ctrl+Right   a second on; Ctrl+Left: a second back
//   Left, Right  the previous or the next beacon; Home: the start
//   Escape       leave the demo (asked first)
//   S            skip the store or the event box open in the demo, its pause, or its idle stretch
//   F            the player's view or full sensors
//   Enter        REWIND: play on from here yourself (Escape, or the REWIND button again: back to the demo)
//   C            CLIP: a clip of the demo begins here; again, it ends here and is kept (named) as a fragment
// and the controls above the weapons, in FTL's look, across the screen (the enemy window ends above them while a demo
// is watched): the previous beacon, play or pause, the next beacon, a second on, the speed, SKIP, and the time line,
// where a click goes to that moment, with CLIP over their left end; leaving is Escape, or the pause menu's MAIN MENU. The sensors' two buttons sit in the enemy window's header,
// beside TARGET and the enemy's hull: the player's view (what the player's sensors showed) or full sensors (the
// enemy's interior, crew and power, in drawing only). FTL draws its own controls dimmed while one of its windows is
// open; Rewind's are drawn with them, dimmed alike, the time line in front while the pointer is on it. While the demo
// is paused, the watching player's own mouse and keys reach the game: its tooltips, the ship's screens, whatever FTL
// shows, to look at; a keyframe taken there undoes all of it as the demo plays on, steps, seeks or is left (Look). The
// game's cursor shows the recorded mouse (the ghost), with rings where it clicks (OPTIONS' "click_marks", on unless
// switched off); the watching player's own pointer is drawn as a small dot.
// Watching begins with the run: what comes before it (the load of the run's start; the hangar, in a demo that begins
// there) runs unseen, as fast as it goes, and the time line, the clock, Home and the seeks count from the run's
// beginning. A demo plays as it was played, in real time. Where nothing happened for ten seconds and more, no input
// and no change in the game (Index's idle stretches, from the recorder; in demos without them, the pauses without
// input), the time line leaves the stretch out: a thin mark stands for it. SKIP (grey otherwise) skips the store or
// the event box open in the demo, to where it closes, the log panel saying what was decided there (bought, sold, the
// choice taken), or the pause or the idle stretch the demo is in.
// A seek runs the game on, as fast as it goes, to the tick sought: the game isn't drawn meanwhile, a small box says
// where the seek goes and how far it has got, and the game's sounds and music are silent. Backwards it goes from the
// newest keyframe before the tick sought, or else from the demo's start: the run in the playback goes to the main
// menu, and the demo starts over.
// At its end the demo stops, paused at its last tick. When the player leaves it (Escape, once they say so), the game
// goes back to the main menu as it was before: a run in the playback is left the way FTL's Main Menu command leaves
// it, while the playback's sandbox still holds (its save goes to the playback's own continue file), then the player's
// options and the main menu come back.
namespace Rewind
{
    namespace Player
    {
        static const double SPEEDS[] = {0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0};
        static const int NORMAL_SPEED = 2;
        static const int SPEED_COUNT = (int)(sizeof(SPEEDS) / sizeof(SPEEDS[0]));

        static bool g_watching = false;
        static bool g_leaving = false;
        static bool g_paused = false;
        static int g_speed = NORMAL_SPEED;
        static std::vector<Index::Mark> g_marks;    // the demo's time line

        enum class Seek { None, Leaving, Running, ToRun };   // (ToRun: through the hangar, to the run's beginning)
        static Seek g_seek = Seek::None;
        static uint32_t g_seekTarget = 0;
        static uint32_t g_seekFrom = 0;                 // where the seek's way began (its box's progress)
        static double g_seekStarted = 0.0;
        static bool g_muted = false;                    // the game's sounds and music silenced for a seek
        static uint32_t g_runStart = 0;                 // the tick the run begins (after the hangar)
        static uint32_t g_afterRun = Input::NO_ACTION;  // a seek asked for before the run began
        static uint32_t g_retriedAt = Input::NO_ACTION; // the tick a playback in line went out of step at, tried again once (SeekAgain)

        static bool g_fullSensors = false;              // drawn as if the player's sensors showed everything
        static bool g_fullMap = false;                  // the star map drawn as if every beacon and sector were known
        static bool g_sectorView = false;               // the beacon map drawn as the sector map (the watcher's choice)
        static bool g_looking = false;                  // paused, the watching player's input reaches the game (Look)
        static uint32_t g_lookTick = 0;                 // where: the keyframe that undoes it
        static bool g_lookUndo = false;                 // the look over: back to its keyframe, between ticks (UndoLook)
        static bool g_lookWanted = false;               // a look's keyframe asked for, at the frame's end (PausedFrame)
        static uint32_t g_lookWindows = 0;              // FTL's windows open as the look began (a bit each): the demo's
        // A sector's preview (a look's): its beacon map as the run would find it there, from a click on it on the
        // sector map (Preview). What a click asked for, at the frame's end: a sector (its index in StarMap::sectors),
        // back to the demo's sector, or the preview's map closed. The preview's sector, and the demo's (-1: none).
        static const int NO_PREVIEW = -1, PREVIEW_BACK = -2, PREVIEW_CLOSED = -3;
        static int g_previewWanted = NO_PREVIEW;
        static int g_preview = -1, g_previewHome = -1;
        // FTL's pause menu while watching (a look's: the run's difficulty and seed to see), with CONTINUE WATCHING and
        // MAIN MENU (out of the demo) only, in the web player CONTINUE WATCHING and OPTIONS (its page is the demo's:
        // nothing to leave to): asked for by its button or Escape (at the frame's end), open, and whether the demo
        // played as it was asked for (CONTINUE WATCHING plays on then). The ship's screens asked for by SHIP.
        static bool g_watchMenuWanted = false, g_watchMenu = false, g_watchMenuResume = false;
        static bool g_shipScreensWanted = false;
        // The web player's OPTIONS, opened in that look: FTL's options screen, for the sound's and the music's volume
        // and the viewer's own hotkeys; its other options off (WatchOptionsTick).
        static bool g_watchOptions = false;
        // What the viewer set there (set: they did), kept for the watch: a restore (a seek, the look undone) puts the
        // game's settings back as the keyframe had them, so these go over them after each (PutBack). And in the web
        // player a look has the viewer's own hotkeys in force (LookBegun), the recording's kept to be put back where
        // a seek through a checkpoint ends the look without a restore (g_lookHotkeys, g_demoHotkeys).
        struct ViewerOptions
        {
            bool set;
            int sound, music;                 // FTL's settings (SettingValues)
            float soundVolume, musicVolume;   // its sound control's (BASS's global volumes)
            bool hotkeys;
            Input::HotkeyKeys keys;
        };
        static ViewerOptions g_viewer = {};
        static bool g_lookHotkeys = false;
        static Input::HotkeyKeys g_demoHotkeys = {};
        static long g_jumpTo = -1;                      // a seek through the main menu: the load it goes on from (-1: the start)
        static bool g_leaveWanted = false;              // leaving asked for during a look: once it is undone (PausedFrame)
        static bool g_askingLeave = false;              // the question whether to leave open
        static bool g_askLeaveWanted = false;           // (asked for during a look: once it is undone)
        static bool g_ctrl = false;                     // the watching player's Ctrl held (a second on or back)

        // Stretches of the demo (from, to: ticks of the run) where nothing happened: the recorder's idle stretches
        // (Index: ten seconds and more without input or change), and in demos without them, the pauses without
        // input as long. The time line leaves them out; SKIP skips them, as it skips the demo's pauses.
        struct Stretch
        {
            uint32_t from, to;
        };
        static std::vector<Stretch> g_idle, g_pauses;
        // And where SKIP takes the watcher past a store or an event box (FindVisits): a store from its opening to its
        // closing (the markers), an event box from its opening, or the choice before it in a chain of boxes, to the
        // choice taken in it (the run's log). Their decisions are shown in the log panel once SKIP is there.
        static std::vector<Stretch> g_stores, g_events;
        static uint32_t g_skipFrom = Input::NO_ACTION, g_skipTo = Input::NO_ACTION;   // (the SKIP under way)

        // REWIND (it counts for nothing): paused, the watching player takes the game over where
        // it is and plays on (Input::TakeOver: the demo's input stops, theirs is kept, the playback's sandbox stays);
        // RETURN asks whether to keep that play as a fragment (a demo of its own, from the demo's last checkpoint), then
        // goes back to the keyframe taken at the branch: the demo there, paused, as it was.
        static bool g_rewound = false;
        static bool g_rewindWanted = false;             // (between ticks: PausedFrame, once a look is undone)
        static bool g_returnWanted = false;
        static bool g_asking = false;                   // RETURN's question open (the game held, no tick)
        static uint32_t g_rewindTick = 0;               // the branch
        // CLIP (over the controls' left end): a stretch of the demo itself kept as a fragment, nothing of the watching
        // player's in it. The first click begins it where the demo is, the second ends it there: the demo pauses, and
        // the clip's name and a comment are asked for (KEEP, DISCARD, or BACK: the clip goes on). A clip is the demo's
        // own stretch between the two clicks, whichever came first (a seek between them is fine). Leaving the demo
        // drops it (STOP WATCHING says so). REWIND's play in between isn't in it: back at the demo, the clip goes on.
        static bool g_clipping = false;
        static uint32_t g_clipFrom = 0;                 // where it began (a tick of the demo)
        static bool g_clipAsking = false;               // its name asked for, the demo paused at its end
        static std::string g_demoPath;                  // the demo watched
        // Keyframes (Memory): every KEYFRAME_TICKS of the run, and where it begins, while watching; a seek back to a
        // tick after one restores it (between ticks: BeforeTick) and runs on from there.
        static const uint32_t KEYFRAME_TICKS = 120;
        // A seek's start, in ticks run (about 2,000 a second unseen): a keyframe's restore ~50 ms, a checkpoint's load
        // through the main menu ~300 ms.
        static const uint64_t KEYFRAME_COST = 100, CHECKPOINT_COST = 600;
        // (Undoing keyframes runs at about 0.6 GB/s, a tick of a seek takes about 0.5 ms: a tick's worth is 300 KB of
        // records to undo.)
        static const uint64_t UNDO_BYTES_PER_TICK = 300 << 10;
        static bool g_backPending = false;
        // Checkpoints a seek can't go from (SeekTo, SeekAgain).
        static uint32_t g_badCheckpoint = 0;            // the checkpoint that went out of step after a seek's load (0: none)
        static bool g_checkpointsDoubtful = false;      // (two did: seeks go from keyframes or the start only)
        static uint32_t g_routeLoad = 0;                // the checkpoint the playback's state was loaded from by a seek (0: the start)
        static uint32_t g_routePending = 0;             // (the one a seek under way goes to)
        static bool g_forceBack = false;                // (a seek again: not on from here)
        // The prepared pass (OPTIONS' "prepare_demos", on unless switched off; rewind.cfg "prepare_demos on|off" goes
        // before it, QuickSeeks): as the run begins, the demo is run through to its end, fast and unseen, a keyframe every
        // so often (PrepareSpacing), then back to the run's start through them, where watching begins: every seek after
        // it goes from a keyframe. Escape, a click or Space stops it where it has got to, back to the start with what it
        // kept; a seek asked for takes over from it.
        static bool g_prepare = false;                  // the option, as the demo opened
        static bool g_preparing = false;                // the pass under way (a seek to the demo's end)
        static bool g_prepared = false;                 // it ran, or ran some way: seeks keep to the keyframes
        static bool g_prepareBack = false;              // its end: back to the run's start, in a frame without a tick
        static uint32_t g_prepareNext = 0;              // the tick of its next keyframe
        static uint32_t g_prepareEvery = 0;             // (the spacing it took last)
        static uint32_t g_preparedTo = 0;               // how far it got (a stopped pass: not to the end)

        // Verifying (Verify): the demo run through from the start to its end in line, unseen, as one seek; nothing of
        // the watching player's reaches it but Escape, which stops it.
        static bool g_verifying = false;
        static bool g_verifyOver = false;               // (its result is in: the playback is being left)

        static uint32_t g_outOfStepAt = 0;              // where Input's state hashes saw the playback go out of step
        static bool g_playOnOutOfStep = false;          // out of step, not put right by going there again: it plays on
        static int64_t g_reported = 0;                  // this watch's out-of-step report: when it was written (its folder's
                                                        // name); 0 none, -1 it couldn't be written

        // The demo's notes (the ticks their boxes opened): each shown for a while when its moment comes.
        static std::vector<std::pair<uint32_t, std::string>> g_notes;
        static size_t g_noteNext = 0;                   // the next one to come
        static std::string g_noteShown;
        static double g_noteSince = -1e9;
        static double g_noteFor = 0.0;                  // how long it shows: a demo's, NOTE_MS; one just written, longer
        static const double NOTE_MS = 6000.0, NOTE_WRITTEN_MS = 9000.0;

        // The log panel: what the run did, as it plays (the demo's annotation log: event choices, the store, equipment
        // and crew gained and lost, upgrades, the notes), and, an option, its keys, clicks and wheel: a console at the
        // bottom left, the last lines, each for a while, fading at the end.
        struct Logged
        {
            std::string text;
            double at;
            GL_Color color;
        };
        static unsigned g_loggedCount = 0;              // (lines added so far)
        static bool g_inputLog = false, g_runLogShown = true;
        static std::vector<Logged> g_logged;
        static std::vector<Index::LogLine> g_runLog;
        static size_t g_runLogNext = 0;                 // the next one to come
        static const double LOGGED_MS = 10000.0;     // a line stays this long (the last 2 s fading)
        static const size_t LOGGED_SHOWN = 6;

        bool Watching() { return g_watching; }
        bool Seeking() { return g_seek != Seek::None; }
        bool Quiet() { return g_watching && (g_seek != Seek::None || g_verifying); }
        bool SeekScreen() { return g_watching && (g_seek != Seek::None || g_verifying); }
        bool Verifying() { return g_watching && g_verifying; }
        uint32_t SeekingTo() { return g_watching && g_seek == Seek::Running && !g_backPending ? g_seekTarget : Input::NO_ACTION; }

        bool FullSensors() { return g_watching && g_fullSensors && !g_rewound; }
        bool FullMap() { return g_watching && g_fullMap && !g_rewound; }
        bool SectorView() { return g_watching && g_sectorView && !g_rewound; }
        bool Rewound() { return g_watching && g_rewound; }
        bool InputLogShown() { return g_watching && g_inputLog && !Quiet(); }
        bool Looking() { return g_watching && g_looking; }

        // ---- The controls and the cursors (drawing only: nothing here changes the game)

        // The controls, in FTL's look, over the weapons and drones (above FTL's
        // weapon charge numbers at y 603), across the screen to its right edge, under the enemy window (cut short above
        // them: ShortHostileBox below) and over the subsystems (from y 604): the previous beacon, play or pause, the next
        // beacon, a second on, the speed, SKIP, the time line, the time and the demo's length. While one of FTL's
        // windows is open (the store, the map, an event, the ship's screens, a menu), they stay where they are, behind
        // the window and dimmed with FTL's own controls (drawn with them, RenderWithHud), and come to the front while the
        // watching player's pointer is on them. While a look has the ship's screens or the store open, which reach down
        // to them, they slide away until it closes them.
        static const float BAR_X = 12.f, BAR_Y_OVER_WEAPONS = 572.f, H = 26.f, GAP = 6.f;
        static const float W_ICON = 30.f, W_SECOND = 40.f, W_SPEED = 46.f, BAR_END = 1268.f;
        // The sensors' buttons: small ones in the enemy window's header band (SensorsPlace), shown with the window.
        static const float W_HANDLE = 16.f;             // the arrow at the left end, which slides the rest away and back
        static const double SLIDE_MS = 180.0;
        static const float LINE_INSET = 6.f;            // the time line's track inside its frame

        enum class Icon { Previous, Play, Pause, Next };

        static Style::Box g_handle, g_previous, g_play, g_next, g_secondBackButton, g_secondButton, g_speedButton, g_skipButton, g_viewButton,
            g_sensorsButton, g_line, g_rewindButton, g_reportButton, g_clipButton;
        static float g_clipRight = 0.f;                 // (CLIP's right end as drawn, with the clip's length: hints go right of it)
        // The star map's buttons (drawn with it, at its top right: RenderMapButtons): the player's view or full
        // information, and the sector map or the beacon map.
        static Style::Box g_mapViewButton, g_mapFullButton, g_mapSwitchButton, g_sectorClose, g_previewBackButton;
        static Style::Box g_skipPlace;                  // (SKIP's place, grey or not: for its hint)
        static bool g_retracted = false;                // the controls slid away to the left (the handle stays)
        static bool g_retractedByLook = false;          // (by a look's screen: back once it closes)
        static double g_slidSince = -1e9;
        static const float g_barY = BAR_Y_OVER_WEAPONS;
        static bool g_barDrawn = false;                 // this frame's, already (behind a window)
        static bool g_targetDrawn = false;              // FTL drew the enemy window this frame (RenderSensors)
        static int g_pointerX = -1, g_pointerY = -1;   // the watching player's mouse, in game coordinates

        struct Ring
        {
            int x, y;
            bool right;
            double started;
        };
        static std::vector<Ring> g_rings;               // the recorded clicks, as they are played
        static bool g_clickMarks = true;                // (OPTIONS' "click_marks", as the demo opened)

        static void Beacon(int direction);
        static void Second(int direction);
        static void ToggleRetract();
        static void TogglePause();
        static void ChangeSpeed(int step);
        static void AskLeave();
        static void SetFullSensors(bool on);
        static void SetFullMap(bool on);
        static void StartRewind();
        static void AskReturn();
        static void KeepFragment(const std::string &player, const std::string &title, const std::string &comment);
        static void Clip();
        static bool CanClip();
        static std::string ClipProblem();
        static bool CanRewind();
        static bool CanStartRewind();
        static void EndLook();
        static void UndoLook();
        static int ClickedSector(int x, int y);
        static void AskPreview(int what);
        static void Preview(int what);
        static std::string SectorLabel(StarMap *map, int index);
        static bool HudButtonAt(const Globals::Rect &r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
        static void AskScreen(bool menu);
        static bool WatchMenuClick(int x, int y);
        static void CloseWatchMenu(bool leave);
        static void OpenWatchMenu();
        static bool WatchOptionsOpen();
        static void TakeViewerOptions();
        static void ApplyViewerOptions();
        static void LookHotkeysBack();
        static void OpenShipScreens();
        static void Skip();
        static bool CanSkip();
        enum class Skippable { None, Store, Event, Pause, Idle };   // (what SKIP skips where the demo is)
        static uint32_t SkipTarget(Skippable *what = nullptr);
        static uint32_t OpenWindows();
        static void StopAtEnd(bool sought);
        static void RenderRings();
        static void RenderNote();
        static float RenderInputLog(float bottom);
        static float NoteTop();
        static std::string ReportFolder(int64_t written);

        // The run's time at a tick of the demo (from the run's beginning).
        static uint32_t RunTime(uint32_t tick) { return tick > g_runStart ? tick - g_runStart : 0; }

        // The demo's last tick shown: where it stops, one before its end (a run left at its end goes to the main menu
        // with that tick; a game over's screen stays as the tick before showed it).
        // The demo's last tick, where it stops. A demo whose last input is on its last tick, the one that left the run
        // (Save and Quit, FTL's Main Menu, a game over screen's button), stops the tick before, the run still there to
        // take over (REWIND at a partial demo's end): a playback would be in the main menu.
        static uint32_t LastTick()
        {
            uint32_t length = Input::PlaybackLength();
            uint32_t last = length > g_runStart + 1 ? length - 1 : g_runStart;
            uint32_t input = Input::LastInputTick();
            if (input != Input::NO_ACTION && input >= last && input > g_runStart + 1) last = input - 1;
            return last;
        }

        // An idle stretch as far as the run has it (none of it before the run's beginning).
        static Stretch InRun(const Stretch &s) { return Stretch{std::max(s.from, g_runStart), std::max(s.to, g_runStart)}; }

        // A tick's place on the time line: the run's time without the idle stretches up to it.
        static uint32_t LineTime(uint32_t tick)
        {
            uint32_t idle = 0;
            for (const Stretch &stretch : g_idle)
            {
                Stretch s = InRun(stretch);
                if (s.from >= tick) break;
                idle += std::min(tick, s.to) - s.from;
            }
            return RunTime(tick) - idle;
        }

        // The time line: from the run's beginning to the demo's end, the idle stretches left out.
        static float BarX(uint32_t tick)
        {
            uint32_t span = LineTime(LastTick());
            float track = g_line.w - 2.f * LINE_INSET;
            return g_line.x + LINE_INSET + (span ? track * std::min(1.f, (float)LineTime(tick) / (float)span) : 0.f);
        }

        // (A click on an idle stretch's mark goes to its end.)
        static uint32_t BarTick(int x)
        {
            float f = (x - g_line.x - LINE_INSET) / std::max(1.f, g_line.w - 2.f * LINE_INSET);
            if (f < 0.f) f = 0.f;
            if (f > 1.f) f = 1.f;
            uint32_t tick = g_runStart + (uint32_t)(f * LineTime(LastTick()) + 0.5f);
            for (const Stretch &stretch : g_idle)
            {
                Stretch s = InRun(stretch);
                if (s.from > tick) break;
                tick += s.to - s.from;
            }
            return std::min(tick, LastTick());
        }

        // The demo's pauses (its markers) and idle stretches: those the recorder marked, and the pauses without input
        // for as long (Index::IDLE_TICKS: the same, for demos that don't mark them); in order, merged.
        static void FindStretches()
        {
            g_pauses.clear();
            g_idle.clear();
            const uint32_t length = Input::PlaybackLength();
            bool paused = false, idle = false;
            uint32_t pausedFrom = 0, idleFrom = 0;
            for (const Index::Mark &mark : g_marks)
            {
                bool over = mark.kind == Index::SESSION || mark.kind == Index::RESTART;   // (a stretch ends with its session)
                if ((mark.kind == Index::PAUSE && mark.value == 0) || over)
                {
                    if (paused) g_pauses.push_back(Stretch{pausedFrom, mark.tick});
                    paused = false;
                }
                else if (mark.kind == Index::PAUSE && !paused)
                {
                    paused = true;
                    pausedFrom = mark.tick;
                }
                if ((mark.kind == Index::IDLE && mark.value == 0) || over)
                {
                    if (idle) g_idle.push_back(Stretch{idleFrom, mark.tick});
                    idle = false;
                }
                else if (mark.kind == Index::IDLE && !idle)
                {
                    idle = true;
                    idleFrom = mark.tick > (uint32_t)mark.value ? mark.tick - (uint32_t)mark.value : 0;   // (marked once it was seen)
                }
            }
            if (paused) g_pauses.push_back(Stretch{pausedFrom, length});
            if (idle) g_idle.push_back(Stretch{idleFrom, length});
            for (const Stretch &pause : g_pauses)
            {
                for (const auto &quiet : Input::QuietStretches(pause.from, pause.to, Index::IDLE_TICKS))
                    g_idle.push_back(Stretch{quiet.first, quiet.second});
            }
            std::sort(g_idle.begin(), g_idle.end(), [](const Stretch &a, const Stretch &b) { return a.from < b.from; });
            std::vector<Stretch> merged;
            for (const Stretch &s : g_idle)
            {
                if (s.to <= s.from) continue;
                // (Only those that overlap: two that meet have an input between them, a pause's key.)
                if (!merged.empty() && s.from < merged.back().to) merged.back().to = std::max(merged.back().to, s.to);
                else merged.push_back(s);
            }
            g_idle.swap(merged);
        }

        // The demo's store visits and event boxes, for SKIP (after the log is read). An event box has a marker when it
        // opens; a box that follows another in a chain has none, so its choice before is where it begins. A new beacon,
        // session or run ends a chain.
        static void FindVisits()
        {
            g_stores.clear();
            g_events.clear();
            const uint32_t length = Input::PlaybackLength();
            bool open = false;
            uint32_t from = 0;
            for (const Index::Mark &mark : g_marks)
            {
                bool over = mark.kind == Index::SESSION || mark.kind == Index::RESTART;
                if ((mark.kind == Index::STORE && mark.value == 0) || over)
                {
                    if (open) g_stores.push_back(Stretch{from, mark.tick});
                    open = false;
                }
                else if (mark.kind == Index::STORE && !open)
                {
                    open = true;
                    from = mark.tick;
                }
            }
            if (open) g_stores.push_back(Stretch{from, length});
            size_t next = 0;
            uint32_t box = Input::NO_ACTION;   // where the box open at a choice began
            for (const Index::LogLine &line : g_runLog)
            {
                if (line.kind != Index::LOG_CHOICE) continue;
                for (; next < g_marks.size() && g_marks[next].tick <= line.tick; ++next)
                {
                    int kind = g_marks[next].kind;
                    if (kind == Index::EVENT) box = g_marks[next].tick;
                    else if (kind == Index::BEACON || kind == Index::SECTOR || kind == Index::SESSION || kind == Index::RESTART) box = Input::NO_ACTION;
                }
                if (box == Input::NO_ACTION || box >= line.tick) continue;
                g_events.push_back(Stretch{box, line.tick});
                box = line.tick;   // (the next box of the chain, if one follows)
            }
        }

        // The stretch of a list the demo is in at a tick.
        static const Stretch *StretchAt(const std::vector<Stretch> &list, uint32_t tick)
        {
            for (const Stretch &s : list)
            {
                if (s.from <= tick && tick < s.to) return &s;
            }
            return nullptr;
        }

        static std::string Clock(uint32_t tick)
        {
            unsigned seconds = tick / Tick::RATE;
            char text[32];
            if (seconds >= 3600) std::snprintf(text, sizeof(text), "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
            else std::snprintf(text, sizeof(text), "%u:%02u", seconds / 60, seconds % 60);
            return text;
        }

        static std::string SpeedText(double speed)
        {
            if (speed == 0.25) return "1/4x";
            if (speed == 0.5) return "1/2x";
            return std::to_string((int)speed) + "x";
        }

        // The sector a tick of the demo is in (0 before the first marker).
        static int SectorAt(uint32_t tick)
        {
            int sector = 0;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.tick > tick) break;
                if (mark.kind == Index::SECTOR) sector = mark.value;
            }
            return sector;
        }

        void Mouse(int x, int y)
        {
            g_pointerX = x;
            g_pointerY = y;
        }

        // A click while a seek runs stops it where it has got to (one backwards, once the demo has started over: at the
        // run's beginning); on the time line it seeks there instead.
        static void EndPrepare(bool stopped);

        static void StopSeek()
        {
            if (g_preparing)
            {
                EndPrepare(true);
                return;
            }
            if (g_seek == Seek::Running) g_seekTarget = Input::RunTick();
            else if (g_seek == Seek::Leaving) g_seekTarget = g_runStart;
            else return;
            Log("Player: the seek stops where it has got to");
        }

        bool Press(int x, int y)
        {
            if (!g_watching || g_leaving || g_verifying) return true;
            if (g_rewound)
            {
                if (!g_rewindButton.Contains(x, y)) return false;   // (the game's: the player plays)
                AskReturn();
                return true;
            }
            if ((g_seek == Seek::Running || g_seek == Seek::Leaving) && !g_line.Contains(x, y))
            {
                StopSeek();
                return true;
            }
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (g_handle.Contains(x, y)) ToggleRetract();
            else if (g_previous.Contains(x, y)) Beacon(-1);
            else if (g_play.Contains(x, y)) TogglePause();
            else if (g_next.Contains(x, y)) Beacon(1);
            else if (g_secondBackButton.Contains(x, y)) Second(-1);
            else if (g_secondButton.Contains(x, y)) Second(1);
            else if (g_speedButton.Contains(x, y)) ChangeSpeed(0);
            else if (g_skipButton.Contains(x, y)) Skip();
            else if (g_clipButton.Contains(x, y)) Clip();
            else if (g_rewindButton.Contains(x, y)) StartRewind();
            else if (g_reportButton.Contains(x, y) && g_reported > 0) Files::Explore(ReportFolder(g_reported));
            else if (g_viewButton.Contains(x, y)) SetFullSensors(false);
            else if (g_sensorsButton.Contains(x, y)) SetFullSensors(true);
            else if (g_mapViewButton.Contains(x, y)) SetFullMap(false);
            else if (g_mapFullButton.Contains(x, y)) SetFullMap(true);
            else if (g_mapSwitchButton.Contains(x, y) || (g_sectorView && g_sectorClose.Contains(x, y)))
            {
                g_sectorView = !g_sectorView;
                Log("Player: the %s map, tick %u", g_sectorView ? "sector" : "beacon", Input::RunTick());
            }
            else if (g_previewBackButton.Contains(x, y)) AskPreview(PREVIEW_BACK);
            else if (g_line.Contains(x, y)) SeekTo(BarTick(x));
            else if (ClickedSector(x, y) >= 0) AskPreview(ClickedSector(x, y));
            else if (WatchOptionsOpen()) return false;   // (the web player's OPTIONS: the game's, LookClick)
            else if (g_watchMenu) WatchMenuClick(x, y);   // (nothing else of the game's while it is open)
            else if (!gui || gui->menuBox.bOpen || gui->choiceBox.bOpen || gui->gameOverScreen.bOpen) return false;
            else if (HudButtonAt(gui->optionsButton.hitbox, x, y)) AskScreen(true);
            // (SHIP: FTL's own way while it can be used and the demo is paused, a look's; Rewind's otherwise, as when
            // the demo's player couldn't use it.)
            else if (HudButtonAt(gui->upgradeButton.hitbox, x, y) && !gui->shipScreens.bOpen && (!gui->upgradeButton.bActive || !g_paused)) AskScreen(false);
            else return false;   // (not the controls': the game's, while the demo is paused, Look)
            return true;
        }

        void RecordedClick(int x, int y, bool right)
        {
            if (!g_watching || g_seek != Seek::None || !g_clickMarks) return;
            if (g_rings.size() >= 16) g_rings.erase(g_rings.begin());   // (the oldest goes: at 16x clicks come thick)
            g_rings.push_back(Ring{x, y, right, RealMs()});
        }

        static void Rect(float x, float y, float w, float h, const GL_Color &color) { CSurface::GL_DrawRect(x, y, w, h, color); }

        static void Button(Style::Box &box, float x, float w, const std::string &label, bool enabled = true)
        {
            box = Style::Box{x, g_barY, w, H};
            Style::Look look = !enabled ? Style::Look::Off : box.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover : Style::Look::Idle;
            Style::Button(x, g_barY, w, H, label, 12, look);
            if (!enabled) box.w = 0.f;
        }

        // One of the two sensors' buttons: pressed while it is the one shown.
        // The flagship's window shown (FTL's boss_visual): its system boxes sit lower than another ship's, along the
        // controls' row. The controls keep their whole width and go behind the window, unless the watching player's
        // pointer is on them (Render: drawn cut off where the window begins).
        static bool BossWindow()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return gui && gui->combatControl.currentTarget && gui->combatControl.boss_visual && !SeekScreen();
        }

        static const float SENSORS_H = 16.f;
        // (The star map's buttons: inside its frame's top right, the beacon map's and the sector map's, from its place.)
        static const float BEACONS_RIGHT = 740.f, BEACONS_TOP = 14.f, SECTORS_RIGHT = 580.f, SECTORS_TOP = 175.f;
        static const int SENSORS_FONT = 10;
        static const char *const VIEW_LABEL = "PLAYER'S VIEW", *const SENSORS_LABEL = "FULL SENSORS";
        static const char *const MAP_FULL_LABEL = "FULL INFO", *const SECTOR_MAP_LABEL = "SECTOR MAP", *const BEACON_MAP_LABEL = "BEACON MAP";
        static bool g_mapDrawn = false;                 // FTL drew the star map this frame (RenderMapButtons)

        static float SensorsWidth(const char *label) { return (float)freetype::easy_measureWidth(SENSORS_FONT, label) + 14.f; }

        // Where the sensors' buttons go (the first one's left and top), in the enemy window's header band: right of
        // TARGET and the enemy's hull, at the band's right end; the flagship's right after its TARGET. None while no
        // enemy window is shown.
        static bool SensorsPlace(float &x, float &y)
        {
            // (Only with the window FTL drew: it has a target a moment before its combat view opens and draws it.)
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !gui->combatControl.currentTarget || !g_targetDrawn || SeekScreen()) return false;
            const CombatControl &combat = gui->combatControl;
            float left = (float)(combat.position.x + combat.boxPosition.x), top = (float)(combat.position.y + combat.boxPosition.y);
            // (The header band: 20 px, from 9 px below the window's top, the flagship's 4; the buttons 2 px into it.)
            if (combat.boss_visual)
            {
                x = left + 130.f;
                y = top + 6.f;
                return true;
            }
            GL_Texture *picture = G_->GetResources()->GetImageId("combatUI/box_hostiles2.png");
            float right = left + (picture ? (float)picture->width_ : 410.f) - 36.f;   // (clear of the frame)
            x = right - SensorsWidth(VIEW_LABEL) - 4.f - SensorsWidth(SENSORS_LABEL);
            y = top + 11.f;
            return true;
        }

        // A small button in the header band (white, so it isn't overlooked): dark letters on white in a dark outline
        // for the one shown, on light grey for the other, white under the pointer.
        static void SensorButton(Style::Box &box, float x, float y, const char *label, bool on)
        {
            const GL_Color white(1.f, 1.f, 1.f, 1.f), grey(196 / 255.f, 196 / 255.f, 196 / 255.f, 1.f),
                ink(40 / 255.f, 30 / 255.f, 30 / 255.f, 1.f), outline(70 / 255.f, 45 / 255.f, 45 / 255.f, 1.f);
            float w = SensorsWidth(label), h = SENSORS_H;
            box = Style::Box{x, y, w, h};
            bool hover = box.Contains(g_pointerX, g_pointerY);
            Style::CutRect(x, y, w, h, 3.f, outline);
            Style::CutRect(x + 1.f, y + 1.f, w - 2.f, h - 2.f, 2.f, on || hover ? white : grey);
            CSurface::GL_SetColor(ink);
            freetype::easy_printCenter(SENSORS_FONT, x + w / 2.f, y + std::floor((h - Style::LineHeight(SENSORS_FONT)) / 2.f) + 1.f, label);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // REWIND, a button of its own under FTL's scrap box, as wide as that box and as high as the fuel, missiles and
        // drone parts boxes beside it, level with them: FTL draws them from ShipStatus' place (0,0 in FTL; measured in a
        // screenshot: the scrap box's frame x 383-504, those boxes y 50-75). Among FTL's buttons at the top, right of
        // the options button, the flagship's window hid it. A button like the bar's: its body FTL's light one while it
        // can be used, FTL's yellow under the pointer, grey while it can't (a seek, out of step); gold while the player
        // plays on.
        static const char *const REWIND_LABEL = "REWIND";
        static const float REWIND_X = 383.f, REWIND_Y = 50.f, REWIND_W = 122.f;

        static bool PlaceRewindButton()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            g_rewindButton.w = 0.f;
            if (!gui || G_->GetCApp()->menu.bOpen || SeekScreen()) return false;
            const Point &at = gui->shipStatus.location;
            g_rewindButton = Style::Box{(float)at.x + REWIND_X, (float)at.y + REWIND_Y, REWIND_W, H};
            return true;
        }

        static bool g_rewindDrawn = false;              // this frame (with FTL's top buttons: RenderWithHud)

        // Drawn with FTL's own buttons at the top (RenderWithHud), as they are: dimmed with them while one of FTL's
        // windows is open.
        static void RenderRewindButton()
        {
            if (!PlaceRewindButton()) return;
            if (Web::ViewOnly())
            {
                g_rewindButton.w = 0.f;   // (the web player's: watching only)
                return;
            }
            g_rewindDrawn = true;
            bool usable = g_rewound || CanStartRewind();
            bool hover = usable && g_rewindButton.Contains(g_pointerX, g_pointerY);
            const Style::Box &b = g_rewindButton;
            if (!g_rewound)
            {
                Style::Button(b.x, b.y, b.w, b.h, REWIND_LABEL, 12, !usable ? Style::Look::Off : hover ? Style::Look::Hover : Style::Look::Idle);
                return;
            }
            // (Playing on: the bar's button with a gold body.)
            const GL_Color white(1.f, 1.f, 1.f, 1.f), gold(1.f, 196 / 255.f, 70 / 255.f, 1.f), lightGold(1.f, 222 / 255.f, 130 / 255.f, 1.f);
            Style::Button(b.x, b.y, b.w, b.h, "", 12, Style::Look::Idle);
            Style::CutRect(b.x + 5.f, b.y + 5.f, b.w - 10.f, b.h - 10.f, 2.f, hover ? lightGold : gold);
            CSurface::GL_SetColor(Style::ButtonText());
            freetype::easy_printCenter(12, b.x + b.w / 2.f, b.y + std::floor((b.h - Style::LineHeight(12)) / 2.f) + 3.f, REWIND_LABEL);
            CSurface::GL_SetColor(white);
        }

        // What it does, under it, while the demo is watched and the pointer is on it (over FTL's windows too; not while
        // the player plays on).
        static void RenderRewindHint()
        {
            if (!g_rewindDrawn) g_rewindButton.w = 0.f;   // (not drawn this frame: not there to click either)
            g_rewindDrawn = false;
            if (g_rewound || g_rewindButton.w <= 0.f || !g_rewindButton.Contains(g_pointerX, g_pointerY)) return;
            bool usable = CanStartRewind();
            std::string hint = usable              ? "Play on from here yourself (Enter). It counts for nothing: REWIND again (or Esc) goes back"
                               : g_playOnOutOfStep ? "Out of step: REWIND can take over once the demo's next checkpoint has put the game right"
                                                   : "REWIND can take over once the seek is done";
            float w = (float)freetype::easy_measureWidth(10, hint) + 12.f;
            float hx = std::max(BAR_X, std::min(g_rewindButton.x + g_rewindButton.w / 2.f - w / 2.f, 1268.f - w));
            Style::Label(hx, g_rewindButton.y + g_rewindButton.h + 6.f, 18.f, hint, 10, GL_Color(1.f, 0.9f, 0.4f, 1.f));
        }

        // A button with a media player's symbol in FTL's dark button letters: a bar and a triangle to the left (the
        // previous beacon), a triangle to the right (play), two bars (pause), a triangle and a bar to the right (the
        // next beacon).
        static void IconButton(Style::Box &box, float x, Icon icon)
        {
            Button(box, x, W_ICON, "");
            GL_Color ink = Style::ButtonText();
            int cx = (int)(x + W_ICON / 2.f), cy = (int)(g_barY + H / 2.f);
            switch (icon)
            {
            case Icon::Pause:
                Rect((float)(cx - 4), (float)(cy - 5), 3.f, 11.f, ink);
                Rect((float)(cx + 2), (float)(cy - 5), 3.f, 11.f, ink);
                break;
            case Icon::Play: CSurface::GL_DrawTriangle(Point(cx - 3, cy - 6), Point(cx + 5, cy), Point(cx - 3, cy + 6), ink); break;
            case Icon::Previous:
                Rect((float)(cx - 5), (float)(cy - 5), 2.f, 11.f, ink);
                CSurface::GL_DrawTriangle(Point(cx + 5, cy - 5), Point(cx + 5, cy + 5), Point(cx - 3, cy), ink);
                break;
            case Icon::Next:
                CSurface::GL_DrawTriangle(Point(cx - 5, cy - 5), Point(cx + 3, cy), Point(cx - 5, cy + 5), ink);
                Rect((float)(cx + 4), (float)(cy - 5), 2.f, 11.f, ink);
                break;
            }
        }

        // The demo's time line in its frame: the sectors shaded in turn, the fights in red along the top, the beacons
        // (white; dives, the rebels' beacons, red) and stores (green) as ticks along the bottom, a new session (white) or
        // restart (purple) across it;
        // the part played in gold, a mark where it is, and while a seek runs the way still to go in blue.
        static void RenderLine(float x, float w, uint32_t now, uint32_t length)
        {
            g_line = Style::Box{x, g_barY, w, H};
            Style::CutRect(x, g_barY, w, H, 4.f, Style::ButtonBody(Style::Look::Idle));
            Style::CutRect(x + 3.f, g_barY + 3.f, w - 6.f, H - 6.f, 3.f, Style::FrameLine());
            const float top = g_barY + 5.f, bottom = g_barY + H - 5.f;
            std::vector<std::pair<uint32_t, int>> sectors;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind == Index::SECTOR && (sectors.empty() || sectors.back().second != mark.value)) sectors.emplace_back(mark.tick, mark.value);
            }
            for (size_t i = 1; i < sectors.size(); i += 2)
            {
                float x0 = BarX(sectors[i].first), x1 = BarX(i + 1 < sectors.size() ? sectors[i + 1].first : length);
                Rect(x0, top, x1 - x0, bottom - top, GL_Color(0.3f, 0.4f, 0.47f, 1.f));
            }
            uint32_t fightFrom = 0;
            bool fighting = false;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind != Index::FIGHT || (mark.value != 0) == fighting) continue;
                if (fighting) Rect(BarX(fightFrom), top, BarX(mark.tick) - BarX(fightFrom) + 1.f, 3.f, GL_Color(0.95f, 0.3f, 0.25f, 1.f));
                fightFrom = mark.tick;
                fighting = mark.value != 0;
            }
            if (fighting) Rect(BarX(fightFrom), top, BarX(length) - BarX(fightFrom), 3.f, GL_Color(0.95f, 0.3f, 0.25f, 1.f));
            for (const Index::Mark &mark : g_marks)
            {
                float mx = BarX(mark.tick);
                switch (mark.kind)
                {
                case Index::BEACON: Rect(mx, bottom - 4.f, 1.f, 4.f, GL_Color(1.f, 1.f, 1.f, 0.6f)); break;
                case Index::DIVE: Rect(mx - 1.f, bottom - 6.f, 3.f, 6.f, GL_Color(0.95f, 0.3f, 0.25f, 1.f)); break;
                case Index::STORE:
                    if (mark.value) Rect(mx - 1.f, bottom - 4.f, 3.f, 4.f, GL_Color(0.45f, 0.95f, 0.45f, 1.f));
                    break;
                case Index::SESSION: Rect(mx, top, 1.f, bottom - top, GL_Color(1.f, 1.f, 1.f, 0.9f)); break;
                case Index::RESTART: Rect(mx - 1.f, top, 2.f, bottom - top, GL_Color(0.85f, 0.45f, 0.95f, 1.f)); break;
                default: break;
                }
            }
            for (const auto &note : g_notes) Rect(BarX(note.first) - 1.f, top, 3.f, 6.f, GL_Color(0.55f, 0.85f, 1.f, 1.f));
            // An idle stretch, which the line leaves out: a thin grey mark across it.
            for (const Stretch &s : g_idle)
            {
                if (s.to > g_runStart) Rect(BarX(s.from) - 1.f, top, 2.f, bottom - top, GL_Color(0.62f, 0.62f, 0.62f, 0.9f));
            }
            float track = x + LINE_INSET;
            float at = BarX(now);
            Rect(track, g_barY + 10.f, at - track, H - 20.f, GL_Color(1.f, 0.84f, 0.3f, 0.95f));
            if (g_seek != Seek::None)
            {
                float played = BarX(Input::RunTick());
                if (at > played) Rect(played, g_barY + 10.f, at - played, H - 20.f, GL_Color(0.45f, 0.75f, 1.f, 0.95f));
                Rect(at - 1.f, g_barY + 5.f, 2.f, H - 10.f, GL_Color(0.45f, 0.75f, 1.f, 1.f));
            }
            if (g_clipping)
            {
                // The clip so far: a red mark where CLIP began it, a red band along the bottom from there to here.
                const GL_Color red(1.f, 0.38f, 0.32f, 1.f);
                const float begun = BarX(g_clipFrom);
                Rect(std::min(begun, at), bottom - 2.f, std::max(1.f, std::fabs(at - begun)), 2.f, red);
                Rect(begun - 1.f, top, 2.f, bottom - top, red);
            }
            Rect(at - 2.f, g_barY + 6.f, 4.f, H - 12.f, GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // What a control under the pointer does, and its key, above the controls.
        static void RenderHint()
        {
            std::string hint;
            float hx = (float)g_pointerX, hy = g_barY - 22.f;
            if (g_handle.Contains(g_pointerX, g_pointerY))
            {
                hint = std::string(g_retracted ? "Show the controls (H)" : "Hide the controls (H)") + (Web::ViewOnly() ? ". Esc: the menu, for the options" : ". Esc leaves the demo");
            }
            else if (g_previous.Contains(g_pointerX, g_pointerY)) hint = "The previous beacon (Left), the start (Home)";
            else if (g_play.Contains(g_pointerX, g_pointerY))
            {
                hint = g_paused && Input::RunTick() >= LastTick() ? (Web::ViewOnly() ? "The demo's end: seek back to watch more" : "The demo's end: seek back, or Esc to leave it")
                       : g_paused ? "Play (Space), a tick on (.). Paused, the game's screens and tooltips work: all undone as it plays on"
                                  : "Pause (Space)";
            }
            else if (g_next.Contains(g_pointerX, g_pointerY)) hint = "The next beacon (Right)";
            else if (g_secondBackButton.Contains(g_pointerX, g_pointerY)) hint = "A second back (Ctrl+Left)";
            else if (g_secondButton.Contains(g_pointerX, g_pointerY)) hint = "A second on (Ctrl+Right)";
            else if (g_speedButton.Contains(g_pointerX, g_pointerY)) hint = "The speed: faster (+, Up), slower (-, Down)";
            else if (g_clipButton.Contains(g_pointerX, g_pointerY))
            {
                std::string problem = ClipProblem();
                hint = g_clipping         ? "End the clip here (it began at " + Clock(RunTime(g_clipFrom)) + "), then keep it (C)"
                       : problem.empty() ? "Clip the demo from here: CLIP again ends the clip, kept under FRAGMENTS (C)"
                                         : problem;
                hx = 0.f;   // (right of CLIP)
            }
            else if (g_skipPlace.Contains(g_pointerX, g_pointerY))
            {
                Skippable what = Skippable::None;
                SkipTarget(&what);
                switch (what)
                {
                case Skippable::Store: hint = "Skip the store: what was bought and sold shows in the log (S)"; break;
                case Skippable::Event: hint = "Skip the event's box: the choice taken shows in the log (S)"; break;
                case Skippable::Pause: hint = "Skip the rest of the pause, to where the game runs again (S)"; break;
                case Skippable::Idle: hint = "Skip the idle stretch: no input, nothing changed in the game (S)"; break;
                default: hint = "SKIP lights up in a store, an event's box, a pause, or where nothing happened for 10 s (S)"; break;
                }
            }
            else if (g_viewButton.Contains(g_pointerX, g_pointerY) || g_sensorsButton.Contains(g_pointerX, g_pointerY))
            {
                hint = g_viewButton.Contains(g_pointerX, g_pointerY) ? "What the player's sensors showed (F)"
                                                                     : "Full sensors: the enemy ship's interior, crew and power (F)";
                hy = g_viewButton.y + SENSORS_H + 4.f;   // (under them)
            }
            else if (g_line.Contains(g_pointerX, g_pointerY))
            {
                uint32_t to = BarTick(g_pointerX);
                hx = BarX(to);
                Rect(hx, g_barY + 3.f, 1.f, H - 6.f, GL_Color(1.f, 0.9f, 0.4f, 1.f));
                int sector = SectorAt(to);
                hint = (sector > 0 ? "Sector " + std::to_string(sector) + "   " : std::string()) + Clock(RunTime(to));
                for (const Stretch &s : g_idle)
                {
                    if (s.to <= g_runStart || std::fabs(BarX(s.from) - (float)g_pointerX) > 2.f) continue;
                    hint = "Nothing happened from " + Clock(RunTime(s.from)) + " to " + Clock(RunTime(s.to)) + ": left out of the line";
                }
                for (const auto &note : g_notes)
                {
                    if (std::fabs(BarX(note.first) - (float)g_pointerX) <= 3.f) hint = "Note at " + Clock(RunTime(note.first)) + ": " + note.second;
                }
            }
            if (hint.empty()) return;
            hint = Style::Fit(10, hint, 700.f);
            float w = (float)freetype::easy_measureWidth(10, hint) + 12.f;
            // (In CLIP's row, over the controls: right of it.)
            const float leftmost = g_clipButton.w > 0.f && hy == g_barY - 22.f ? g_clipRight + 6.f : BAR_X;
            hx = std::max(leftmost, std::min(hx - w / 2.f, 1268.f - w));
            Style::Label(hx, hy, 18.f, hint, 10, GL_Color(1.f, 0.9f, 0.4f, 1.f));
        }

        // One of FTL's windows open (CommandGui's focus windows: the store, the map, an event, the ship's screens, the
        // menus, the game over screen).
        static bool WindowOpen()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui) return false;
            for (FocusWindow *window : gui->focusWindows)
            {
                if (window && window->bOpen) return true;
            }
            return false;
        }

        // The right end of the controls: the screen's right edge, as far as FTL's own controls at its right, below them
        // (the enemy window ends above them: the DrawHostileBox hook below; the flagship's window lies over them).
        static float BarEnd() { return BAR_END; }

        float BarTop() { return g_barY; }

        // The watching player's pointer on the controls (with the line of text over them), or on the sensors' buttons
        // (with theirs under them).
        static bool PointerOnBar()
        {
            float end = g_retracted || g_retractedByLook ? BAR_X + W_HANDLE : BarEnd();
            if (g_pointerX >= BAR_X - 6.f && g_pointerX <= end + 6.f && g_pointerY >= g_barY - 26.f && g_pointerY <= g_barY + H + 6.f) return true;
            for (const Style::Box *b : {&g_clipButton, &g_viewButton, &g_sensorsButton, &g_mapViewButton, &g_mapFullButton, &g_mapSwitchButton,
                                        &g_sectorClose, &g_previewBackButton})
            {
                if (b->w > 0.f && g_pointerX >= b->x - 3.f && g_pointerX <= b->x + b->w + 3.f && g_pointerY >= b->y - 3.f &&
                    g_pointerY <= b->y + b->h + 3.f)
                    return true;
            }
            return false;
        }

        // ... or on REWIND.
        static bool PointerOnControls() { return PointerOnBar() || g_rewindButton.Contains(g_pointerX, g_pointerY); }

        bool HideGameCursor() { return g_watching && g_looking && PointerOnControls(); }

        // Away: slid away by the player, or by a look that opened the ship's screens or the store (the windows reach
        // down over the controls, ACCEPT among them).
        static bool Retracted() { return g_retracted || g_retractedByLook; }

        // How far the controls have slid away: 0 out, 1 gone (eased).
        static float Slid()
        {
            double p = std::min(1.0, std::max(0.0, (RealMs() - g_slidSince) / SLIDE_MS));
            p = p * p * (3.0 - 2.0 * p);
            return (float)(Retracted() ? p : 1.0 - p);
        }

        static void StartSlide()
        {
            double since = RealMs() - g_slidSince;
            // (Turned back while still sliding: from where it has got to.)
            g_slidSince = since < SLIDE_MS ? RealMs() - (SLIDE_MS - since) : RealMs();
        }

        // One of FTL's windows as a bit, by its place in CommandGui's focus windows (0 none).
        static uint32_t WindowBit(CommandGui *gui, FocusWindow *window)
        {
            for (size_t i = 0; i < gui->focusWindows.size() && i < 32; ++i)
            {
                if (gui->focusWindows[i] == window) return 1u << i;
            }
            return 0;
        }

        // The ship's screens or the store open, and the look opened it (not the demo's: those stay as they are).
        static bool LookScreenOpen()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!g_looking || !gui) return false;
            for (FocusWindow *window : {(FocusWindow *)&gui->shipScreens, (FocusWindow *)&gui->storeScreens})
            {
                if (window->bOpen && !(g_lookWindows & WindowBit(gui, window))) return true;
            }
            return false;
        }

        static void FollowLookScreens()
        {
            bool byLook = LookScreenOpen();
            if (byLook == g_retractedByLook) return;
            bool was = Retracted();
            g_retractedByLook = byLook;
            if (Retracted() != was) StartSlide();
            Log("Player: the controls %s (a screen the look %s)", Retracted() ? "slide away" : "come back", byLook ? "opened" : "closed");
        }

        // The arrow at the controls' left end: pointing left while they are out, right while they are away.
        static void RenderHandle()
        {
            g_handle = Style::Box{BAR_X, g_barY, W_HANDLE, H};
            Style::Look look = g_handle.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover : Style::Look::Idle;
            Style::Button(BAR_X, g_barY, W_HANDLE, H, "", 12, look);
            GL_Color ink = Style::ButtonText();
            int cx = (int)(BAR_X + W_HANDLE / 2.f), cy = (int)(g_barY + H / 2.f);
            if (Retracted()) CSurface::GL_DrawTriangle(Point(cx - 2, cy - 5), Point(cx + 3, cy), Point(cx - 2, cy + 5), ink);
            else CSurface::GL_DrawTriangle(Point(cx + 2, cy - 5), Point(cx + 2, cy + 5), Point(cx - 3, cy), ink);
        }

        static void RenderBar(bool behind);

        static void ClearControls()
        {
            g_handle.w = g_previous.w = g_play.w = g_next.w = g_secondBackButton.w = g_secondButton.w = g_speedButton.w = g_skipButton.w = g_line.w = 0.f;
            g_skipPlace.w = g_reportButton.w = g_clipButton.w = 0.f;
        }

        // With FTL's own controls at the top (CommandGui draws them, dimmed while one of its windows is open, before
        // the window: FTLButton::OnRender's hook below): REWIND, and the controls while a window has them behind it
        // (not while the pointer is on them: then they are drawn in front, Render).
        void RenderWithHud()
        {
            if (!g_watching) return;
            RenderRewindButton();
            if (g_rewound || g_barDrawn || !WindowOpen() || PointerOnBar()) return;
            RenderBar(true);
        }

        // The sensors' buttons, with the enemy window as FTL drew it (CombatControl::RenderTarget's hook below):
        // dimmed with it, under FTL's windows; they slide away with the controls.
        void RenderSensors()
        {
            g_targetDrawn = true;
            g_viewButton.w = g_sensorsButton.w = 0.f;
            float sx, sy;
            if (!g_watching || g_rewound || Slid() > 0.f || !SensorsPlace(sx, sy)) return;
            SensorButton(g_viewButton, sx, sy, VIEW_LABEL, !g_fullSensors);
            SensorButton(g_sensorsButton, sx + SensorsWidth(VIEW_LABEL) + 4.f, sy, SENSORS_LABEL, g_fullSensors);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // The star map's top right inside its frame, the beacon map's or the sector map's (FTL draws both from its place).
        static void MapCorner(StarMap *map, bool sectors, float &right, float &top)
        {
            right = (float)map->position.x + (sectors ? SECTORS_RIGHT : BEACONS_RIGHT);
            top = (float)map->position.y + (sectors ? SECTORS_TOP : BEACONS_TOP);
        }

        // A sector's name as FTL gives it on the sector map: the next ones' and those visited, "Unidentified ...
        // Sector" for the rest (StarMap::GetPotentialSectorChoiceName); with full information, every one's.
        static std::string SectorName(StarMap *map, Sector *sector)
        {
            int index = (int)(std::find(map->sectors.begin(), map->sectors.end(), sector) - map->sectors.begin());
            // (FTL's types: 0 civilian, 1 hostile, 2 nebula, 4 unknown; any other keeps its name.)
            static const char *const unknown[] = {"sector_civilian", "sector_hostile", "sector_nebula", nullptr, "sector_unknown"};
            if (g_fullMap || sector->visited || map->NeighboringSector(index) || sector->type < 0 || sector->type > 4 || !unknown[sector->type])
                return sector->description.name.GetText();
            return G_->GetTextLibrary()->GetText(unknown[sector->type]);
        }

        // Where FTL draws the sector map's sectors from (StarMap::RenderSectorMap sets sectorMapOffset to it while
        // drawing; UiLogic's StarMapTick too, at a sector's exit). In the beacon map's place (the watcher's), the map
        // keeps its own offset: drawing it there puts it back (StarMap::OnRender's hook).
        static const Point SECTOR_MAP_AT(415, 300);

        // The sector at a point of the sector map (FTL's way: the nearest within reach of the point), or none.
        static Sector *SectorAt(StarMap *map, int x, int y)
        {
            Sector *nearest = nullptr;
            float best = 14.f * 14.f;
            for (Sector *sector : map->sectors)
            {
                if (!sector) continue;
                float dx = (float)(x - SECTOR_MAP_AT.x - sector->location.x);
                float dy = (float)(y - SECTOR_MAP_AT.y - sector->location.y);
                if (dx * dx + dy * dy < best)
                {
                    best = dx * dx + dy * dy;
                    nearest = sector;
                }
            }
            return nearest;
        }

        static Sector *SectorAtPointer(StarMap *map) { return SectorAt(map, g_pointerX, g_pointerY); }

        // The star map, while it is open.
        static StarMap *OpenStarMap()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return gui && gui->starMap && gui->starMap->bOpen ? gui->starMap : nullptr;
        }

        // The sector a click on the sector map shown (the watcher's, or FTL's at the demo's sector exit) is on, by its
        // index in StarMap::sectors; -1: none.
        static int ClickedSector(int x, int y)
        {
            StarMap *map = OpenStarMap();
            if (!map || !(g_sectorView || map->bChoosingNewSector)) return -1;
            Sector *sector = SectorAt(map, x, y);
            auto at = std::find(map->sectors.begin(), map->sectors.end(), sector);
            return sector && at != map->sectors.end() ? (int)(at - map->sectors.begin()) : -1;
        }

        // Full information on the beacon map: each beacon's hazard by name beside it (a sun, an ion storm, an asteroid
        // field, a pulsar, a planet's anti-ship batteries), where FTL says it only in the line under the pointer. Read
        // from that line, as FTL gives it with full information (map_sun_loc and the others, in the game's language):
        // its LocationEvent's fields aren't where the headers have them. FTL makes that line of the beacon under the
        // pointer, hoverLoc, which it takes for the one asked (and reads, none: a crash): it is each beacon in turn
        // while it's asked, then the one it was. (A nebula shows already: its clouds; and the rebel fleet's own
        // batteries, at every beacon it holds: its mark.) Under the beacon, or above it when that would cover another's
        // label. Drawn only.
        void RenderHazards(StarMap *map)
        {
            if (!g_watching || g_rewound || SeekScreen() || !map->bOpen) return;
            struct Hazard
            {
                const char *key, *name;
                GL_Color color;
            };
            static const Hazard hazards[] = {
                {"map_sun_loc", "SUN", GL_Color(1.f, 0.62f, 0.3f, 1.f)},
                {"map_ion_loc", "ION STORM", GL_Color(0.55f, 0.85f, 1.f, 1.f)},
                {"map_asteroid_loc", "ASTEROIDS", GL_Color(0.85f, 0.8f, 0.72f, 1.f)},
                {"map_pulsar_loc", "PULSAR", GL_Color(0.8f, 0.65f, 1.f, 1.f)},
                {"map_pds_loc", "ANTI-SHIP BATTERY", GL_Color(1.f, 0.5f, 0.45f, 1.f)},
            };
            static std::string texts[sizeof(hazards) / sizeof(hazards[0])];
            static std::string language;
            TextLibrary *library = G_->GetTextLibrary();
            if (!library) return;
            if (texts[0].empty() || language != library->currentLanguage)
            {
                language = library->currentLanguage;
                for (size_t i = 0; i < sizeof(hazards) / sizeof(hazards[0]); ++i) texts[i] = library->GetText(hazards[i].key);
            }
            const float ox = (float)map->position.x + map->translation.x, oy = (float)map->position.y + map->translation.y;
            std::vector<Style::Box> drawn;
            Location *const hover = map->hoverLoc;
            auto covers = [&drawn](const Style::Box &b) {
                for (const Style::Box &d : drawn)
                {
                    if (b.x < d.x + d.w && d.x < b.x + b.w && b.y < d.y + d.h && d.y < b.y + b.h) return true;
                }
                return false;
            };
            for (Location *loc : map->locations)
            {
                if (!loc || !loc->event) continue;
                map->hoverLoc = loc;
                const std::string text = map->GetLocationText(loc);   // (full information: the hook below)
                map->hoverLoc = hover;
                for (size_t i = 0; i < sizeof(hazards) / sizeof(hazards[0]); ++i)
                {
                    if (texts[i].empty() || text.find(texts[i]) == std::string::npos) continue;
                    const Hazard &h = hazards[i];
                    const float w = (float)freetype::easy_measureWidth(10, h.name) + 12.f;
                    Style::Box box(ox + loc->loc.x - w / 2.f, oy + loc->loc.y + 12.f, w, 16.f);
                    if (covers(box)) box.y = oy + loc->loc.y - 12.f - 16.f;
                    drawn.push_back(box);
                    Style::Label(box.x, box.y, box.h, h.name, 10, h.color);
                    break;
                }
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // The star map's buttons, at its top right over the map, drawn with it: PLAYER'S VIEW
        // or FULL INFO (M): every beacon's store, ship, hazard and distress signal, as on a map revealed, and every
        // sector's name; and SECTOR MAP or BEACON MAP: the whole sector map drawn in the beacon map's place (drawn
        // only: the game's map stays the beacon map), which the player only opens at a sector's exit. Under the
        // pointer, their line of text; with full information, the name of the sector under it. Not while the player
        // plays on (REWIND).
        void RenderMapButtons(StarMap *map)
        {
            g_mapDrawn = true;
            g_mapViewButton.w = g_mapFullButton.w = g_mapSwitchButton.w = g_sectorClose.w = g_previewBackButton.w = 0.f;
            if (!g_watching || g_rewound || SeekScreen() || !map->bOpen) return;
            bool sectors = map->bChoosingNewSector || g_sectorView;
            float right, top;
            MapCorner(map, sectors, right, top);
            // (At the sector's exit beacon FTL's NEXT SECTOR takes the beacon map's top right: they go above the map's
            // frame then, at the screen's right, and their line of text above them.)
            const bool atExit = !sectors && map->currentLoc && map->currentLoc->beacon;
            if (atExit)
            {
                right = 1270.f;
                top -= 33.f;
            }
            float x = right;
            if (!map->bChoosingNewSector)
            {
                const char *label = g_sectorView ? BEACON_MAP_LABEL : SECTOR_MAP_LABEL;
                x -= SensorsWidth(label);
                SensorButton(g_mapSwitchButton, x, top, label, false);
                x -= 10.f;
            }
            x -= SensorsWidth(MAP_FULL_LABEL);
            SensorButton(g_mapFullButton, x, top, MAP_FULL_LABEL, g_fullMap);
            x -= 4.f + SensorsWidth(VIEW_LABEL);
            SensorButton(g_mapViewButton, x, top, VIEW_LABEL, !g_fullMap);
            // (A sector's preview: the way back to the demo's sector, left of them.)
            const bool previewing = g_preview >= 0 && g_previewHome >= 0 && g_previewHome < (int)map->sectors.size() && map->sectors[g_previewHome];
            std::string back;
            if (previewing)
            {
                back = "BACK TO SECTOR " + std::to_string(map->sectors[g_previewHome]->level + 1);
                x -= 10.f + SensorsWidth(back.c_str());
                SensorButton(g_previewBackButton, x, top, back.c_str(), true);
            }
            if (g_sectorView)
            {
                // (FTL's CLOSE under the sector map drawn here goes back to the beacon map.)
                const Globals::Rect &r = map->closeSectorButton.hitbox;
                g_sectorClose = Style::Box{(float)r.x, (float)r.y, (float)r.w, (float)r.h};
            }
            std::string hint;
            if (g_mapViewButton.Contains(g_pointerX, g_pointerY)) hint = "What the player knew of the beacons and sectors (M)";
            else if (g_mapFullButton.Contains(g_pointerX, g_pointerY)) hint = "Every beacon's store, ship, hazard and distress signal; every sector's name (M)";
            else if (g_mapSwitchButton.Contains(g_pointerX, g_pointerY))
                hint = g_sectorView ? "Back to the beacon map" : "The sector map, all of it (a click on a sector shows its beacons)";
            else if (g_previewBackButton.Contains(g_pointerX, g_pointerY)) hint = "The demo's own sector again, as it was";
            else if (sectors && SectorAtPointer(map)) hint = "A click shows its beacons";
            else if (previewing && !sectors)
                hint = "A preview: " + SectorLabel(map, g_preview) + " as the run would find it, entered from here";
            const GL_Color white(1.f, 1.f, 1.f, 1.f);
            if (!hint.empty())
            {
                float w = (float)freetype::easy_measureWidth(10, hint) + 12.f;
                Style::Label(right - w, atExit ? top - 22.f : top + SENSORS_H + 4.f, 18.f, hint, 10, white);
            }
            if (sectors && !(g_looking && map->bChoosingNewSector))
            {
                // (The sector under the watching player's pointer, by its name: but where a look has FTL's own sector
                // map open, FTL's line under the pointer says it, GetPotentialSectorChoiceName below.)
                Sector *sector = SectorAtPointer(map);
                if (sector)
                {
                    Style::Label((float)(SECTOR_MAP_AT.x + sector->location.x) + 14.f,
                                 (float)(SECTOR_MAP_AT.y + sector->location.y) - 24.f, 18.f, SectorName(map, sector), 10, white);
                }
            }
            CSurface::GL_SetColor(white);
        }

        // Out of step (OutOfStep), while it lasts: a red notice over the note's place (the log panel goes above it),
        // with REPORT, which shows the report's folder (WriteReport). Returns its top.
        static float RenderOutOfStep(float bottom)
        {
            g_reportButton.w = 0.f;
            if (!g_playOnOutOfStep || g_seek != Seek::None || SeekScreen()) return bottom;
            const GL_Color red(1.f, 0.3f, 0.25f, 1.f), white(1.f, 1.f, 1.f, 1.f);
            const float x = 12.f, width = 440.f, buttonW = 78.f;
            const bool report = g_reported > 0 && !Web::ViewOnly();   // (the web player's: no folder to show)
            std::string text = "From " + Clock(RunTime(g_outOfStepAt)) + " the game may differ from the run that was played, "
                               "until the demo's next checkpoint (two minutes at most).";
            if (!Web::ViewOnly()) text += " REWIND waits until then.";
            if (report) text += " A report is ready to send in: REPORT shows its folder.";
            const float textW = width - 24.f - (report ? buttonW + 8.f : 0.f);
            const float h = std::max(H + 12.f, freetype::easy_measurePrintLines(10, 0.f, 0.f, (int)textW, text).y + 30.f);
            const float y = bottom - h - 6.f;
            CSurface::GL_DrawRect(x, y, width, h, GL_Color(0.f, 0.f, 0.f, 0.8f));
            CSurface::GL_DrawRect(x, y, 3.f, h, red);
            CSurface::GL_SetColor(red);
            freetype::easy_print(12, x + 12.f, y + 6.f, "OUT OF STEP");
            CSurface::GL_SetColor(GL_Color(1.f, 0.85f, 0.82f, 1.f));
            freetype::easy_printAutoNewlines(10, x + 12.f, y + 24.f, (int)textW, text);
            if (report)
            {
                g_reportButton = Style::Box{x + width - buttonW - 8.f, y + std::floor((h - H) / 2.f), buttonW, H};
                const Style::Box &b = g_reportButton;
                Style::Button(b.x, b.y, b.w, b.h, "REPORT", 12, b.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover : Style::Look::Idle);
            }
            CSurface::GL_SetColor(white);
            return y;
        }

        // Before the game's cursor: the controls (unless a window has them behind it), the note, the log panel, the
        // rings of the recorded clicks; while a run is recorded, a note just written.
        void Render()
        {
            if (!g_watching)
            {
                ClearControls();
                g_viewButton.w = g_sensorsButton.w = g_rewindButton.w = 0.f;
                g_mapViewButton.w = g_mapFullButton.w = g_mapSwitchButton.w = g_sectorClose.w = g_previewBackButton.w = 0.f;
                g_barDrawn = g_targetDrawn = g_rewindDrawn = g_mapDrawn = false;
                if (Input::GetMode() == Input::Mode::Record) RenderNote();
                return;
            }
            if (g_verifying)
            {
                // (Verifying: the check's box alone, none of the player's controls.)
                ClearControls();
                g_viewButton.w = g_sensorsButton.w = g_rewindButton.w = 0.f;
                g_mapViewButton.w = g_mapFullButton.w = g_mapSwitchButton.w = g_sectorClose.w = g_previewBackButton.w = 0.f;
                g_barDrawn = g_targetDrawn = g_rewindDrawn = g_mapDrawn = false;
                return;
            }
            FollowLookScreens();
            if (!g_targetDrawn) g_viewButton.w = g_sensorsButton.w = 0.f;   // (no enemy window this frame)
            g_targetDrawn = false;
            if (!g_mapDrawn) g_mapViewButton.w = g_mapFullButton.w = g_mapSwitchButton.w = g_sectorClose.w = g_previewBackButton.w = 0.f;   // (no map)
            g_mapDrawn = false;
            CommandGui *mapGui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (g_sectorView && !(mapGui && mapGui->starMap && mapGui->starMap->bOpen)) g_sectorView = false;   // (the map closed)
            if (g_rewound)
            {
                // (While the player plays on, the game as it is played: nothing of the player's but REWIND, and the log
                // panel with what REWIND says.)
                ClearControls();
                g_barDrawn = false;
                RenderRewindHint();
                RenderInputLog(NoteTop());
                return;
            }
            if (!g_barDrawn && BossWindow() && !PointerOnBar())
            {
                // (Behind the flagship's window: drawn as far as its left edge, over FTL's own controls as always.)
                const CombatControl &combat = G_->GetWorld()->commandGui->combatControl;
                CSurface::GL_PushScissor(0, 0, std::max(0, combat.position.x + combat.boxPosition.x), 720);
                RenderBar(true);
                CSurface::GL_PopScissor();
            }
            else if (!g_barDrawn) RenderBar(false);
            g_barDrawn = false;   // (the next frame's)
            RenderRewindHint();
            RenderNote();
            RenderInputLog(RenderOutOfStep(NoteTop()));
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            RenderRings();
        }

        // CLIP, over the controls' left end, a button like theirs (grey while it can't be used: a seek, the run not under
        // way); while a clip runs, its body red (lighter under the pointer) and the clip's length so far beside it.
        static const char *const CLIP_LABEL = "CLIP";
        static const float W_CLIP = 70.f;

        static void RenderClipButton(float x)
        {
            const float y = g_barY - H - 6.f;
            g_clipButton = Style::Box{x, y, W_CLIP, H};   // (grey too: its hint says why)
            g_clipRight = x + W_CLIP;
            const bool usable = CanClip();
            const bool hover = usable && g_clipButton.Contains(g_pointerX, g_pointerY);
            if (!g_clipping)
            {
                Style::Button(x, y, W_CLIP, H, CLIP_LABEL, 12, !usable ? Style::Look::Off : hover ? Style::Look::Hover : Style::Look::Idle);
                return;
            }
            const GL_Color red(0.93f, 0.3f, 0.26f, 1.f), lightRed(1.f, 0.52f, 0.46f, 1.f);
            Style::Button(x, y, W_CLIP, H, "", 12, Style::Look::Idle);
            Style::CutRect(x + 5.f, y + 5.f, W_CLIP - 10.f, H - 10.f, 2.f, hover ? lightRed : red);
            CSurface::GL_SetColor(Style::ButtonText());
            freetype::easy_printCenter(12, x + W_CLIP / 2.f, y + std::floor((H - Style::LineHeight(12)) / 2.f) + 3.f, CLIP_LABEL);
            const uint32_t now = g_seek != Seek::None ? g_seekTarget : Input::RunTick();
            const uint32_t length = now > g_clipFrom ? now - g_clipFrom : g_clipFrom - now;
            g_clipRight += 6.f + Style::Label(g_clipRight + 6.f, y + 4.f, H - 8.f, Clock(length), 12, lightRed);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        static void RenderBar(bool behind)
        {
            g_barDrawn = true;
            ClearControls();
            uint32_t now = g_seek != Seek::None ? g_seekTarget : Input::RunTick();
            uint32_t length = Input::PlaybackLength();
            // (Laid out where they stand when out; while sliding, drawn that much further left; away, not drawn.)
            const float left = BAR_X + W_HANDLE + GAP;
            float slid = Slid();
            if (slid >= 1.f)
            {
                RenderHandle();
                if (!behind) RenderHint();
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
                return;
            }
            float x = left - slid * (BarEnd() + 4.f);
            float lineEnd = BarEnd() + (x - left);   // (the right end, slid as far)
            if (!Web::ViewOnly()) RenderClipButton(x);   // (the web player's: watching only)
            IconButton(g_previous, x, Icon::Previous);
            x += W_ICON + GAP;
            IconButton(g_play, x, g_paused && g_seek == Seek::None ? Icon::Play : Icon::Pause);
            x += W_ICON + GAP;
            IconButton(g_next, x, Icon::Next);
            x += W_ICON + GAP;
            Button(g_secondBackButton, x, W_SECOND, "-1S", g_seek == Seek::None && now > g_runStart);
            x += W_SECOND + GAP;
            Button(g_secondButton, x, W_SECOND, "+1S", g_seek == Seek::None && now < LastTick());
            x += W_SECOND + GAP;
            Button(g_speedButton, x, W_SPEED, SpeedText(SPEEDS[g_speed]));
            x += W_SPEED + GAP;
            // SKIP: grey but in a store, an event box, a pause or an idle stretch of the demo, which it skips.
            Skippable what = Skippable::None;
            bool canSkip = CanSkip() && SkipTarget(&what) != Input::NO_ACTION;
            static const char *const LABELS[] = {"SKIP", "SKIP STORE", "SKIP EVENT", "SKIP PAUSE", "SKIP IDLE"};
            // (As wide as its longest label and a margin: FTL's font 12 draws wider than it measures.)
            float skipW = 0.f;
            for (const char *label : LABELS) skipW = std::max(skipW, (float)freetype::easy_measureWidth(12, label));
            skipW += 30.f;
            g_skipPlace = Style::Box{x, g_barY, skipW, H};
            Button(g_skipButton, x, skipW, LABELS[canSkip ? (int)what : 0], canSkip);
            x += skipW + GAP;
            // The run's time and its length right of the line, as wide as the length makes them (the line stays put).
            std::string time = Clock(RunTime(now)) + " / " + Clock(RunTime(length));
            float timeW = (float)freetype::easy_measureWidth(12, Clock(RunTime(length)) + " / " + Clock(RunTime(length))) + 16.f;
            float lineW = std::max(120.f, lineEnd - x - GAP - timeW);
            RenderLine(x, lineW, now, LastTick());
            CSurface::GL_DrawRect(x + lineW + GAP, g_barY + 2.f, timeW, H - 4.f, GL_Color(0.f, 0.f, 0.f, 0.65f));
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            freetype::easy_print(12, x + lineW + GAP + 6.f, g_barY + 8.f, time);
            if (!behind) RenderHint();
            RenderHandle();   // (over what slides past it)
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // Where the note shown now begins (the input log goes above it), or where one would.
        static float NoteTop()
        {
            float x, y, width;
            double age = RealMs() - g_noteSince;
            if (age >= g_noteFor || g_noteShown.empty())
            {
                Notes::Area(0.f, x, y, width);
                return y;
            }
            Notes::Area(0.f, x, y, width);
            float h = freetype::easy_measurePrintLines(12, 0.f, 0.f, (int)width - 70, g_noteShown).y + 16.f;
            Notes::Area(h, x, y, width);
            return y - 6.f;
        }

        static void AddLogged(const std::string &text, const GL_Color &color, uint32_t tick = Input::NO_ACTION)
        {
            if (tick == Input::NO_ACTION) tick = Input::RunTick();
            g_logged.push_back(Logged{Clock(RunTime(tick)) + "  " + text, RealMs(), color});
            if (g_logged.size() > 40) g_logged.erase(g_logged.begin());
            ++g_loggedCount;
        }

        void NoteInput(const std::string &text)
        {
            if (!InputLogShown()) return;
            AddLogged(text, GL_Color(1.f, 0.95f, 0.8f, 1.f));
        }

        // An item's name as the game shows it (its blueprint's title, in the game's language), found without changing
        // anything (the blueprints' maps searched, not FTL's getters, which make what they don't find).
        static std::string Title(const std::string &name)
        {
            BlueprintManager *b = G_->GetBlueprints();
            if (!b) return name;
            auto weapon = b->weaponBlueprints.find(name);
            if (weapon != b->weaponBlueprints.end()) return weapon->second.desc.title.GetText();
            auto drone = b->droneBlueprints.find(name);
            if (drone != b->droneBlueprints.end()) return drone->second.desc.title.GetText();
            auto augment = b->augmentBlueprints.find(name);
            if (augment != b->augmentBlueprints.end()) return augment->second.desc.title.GetText();
            auto item = b->itemBlueprints.find(name);
            if (item != b->itemBlueprints.end()) return item->second.desc.title.GetText();
            auto system = b->systemBlueprints.find(name);
            if (system != b->systemBlueprints.end()) return system->second.desc.title.GetText();
            if (name.compare(0, 5, "crew ") == 0)
            {
                std::string rest = name.substr(5);
                size_t space = rest.find(' ');
                std::string species = rest.substr(0, space), member = space == std::string::npos ? std::string() : rest.substr(space + 1);
                auto crew = b->crewBlueprints.find(species);
                std::string kind = crew != b->crewBlueprints.end() ? crew->second.desc.title.GetText() : species;
                return member.empty() ? kind : member + " (" + kind + ")";
            }
            if (name.compare(0, 7, "system ") == 0) return Title(name.substr(7));
            // ("<type> <blueprint>", as the log has its items since 0.55.)
            for (const char *type : {"weapon ", "drone ", "augment ", "item "})
            {
                size_t n = std::strlen(type);
                if (name.compare(0, n, type) == 0 && name.find(' ', n) == std::string::npos) return Title(name.substr(n));
            }
            return name;
        }

        // What a log line's thing is, before its name: "Weapon: ", "Crew: ", ... ("" for supplies, and for an item of a
        // demo from before the log said).
        static std::string TypeLabel(const std::string &text)
        {
            static const char *const TYPES[][2] = {{"weapon ", "Weapon: "}, {"drone ", "Drone: "}, {"augment ", "Augment: "},
                                                   {"item ", "Item: "}, {"crew ", "Crew: "}, {"system ", "System: "}};
            if (text.compare(0, 12, "drone parts ") == 0) return "";
            for (const auto &type : TYPES)
            {
                if (text.compare(0, std::strlen(type[0]), type[0]) == 0) return type[1];
            }
            return "";
        }

        // A line of the run's log, as the panel shows it.
        static void NoteRunLog(const Index::LogLine &line)
        {
            if (!g_runLogShown) return;
            const GL_Color gold(1.f, 0.84f, 0.3f, 1.f), blue(0.55f, 0.85f, 1.f, 1.f), green(0.5f, 0.95f, 0.5f, 1.f),
                red(1.f, 0.5f, 0.45f, 1.f), cyan(0.45f, 0.9f, 1.f, 1.f);
            std::string scrap = std::to_string(line.value < 0 ? -line.value : line.value);
            const std::string what = line.kind == Index::LOG_CHOICE || line.kind == Index::LOG_NOTE ? std::string()
                                                                                                    : TypeLabel(line.text) + Title(line.text);
            switch (line.kind)
            {
            case Index::LOG_CHOICE:
            {
                // (Its text: the event box's, then on a line of its own the choice taken. FTL's lone "Continue..." isn't
                // worth a line.)
                size_t end = line.text.rfind('\n');
                std::string chosen = end == std::string::npos ? line.text : line.text.substr(end + 1);
                if (chosen.empty() || chosen == "Continue...") break;
                AddLogged("Choice: " + chosen, blue, line.tick);
                break;
            }
            case Index::LOG_BOUGHT: AddLogged("Bought " + what + (line.value ? ", " + scrap + " scrap" : ""), gold, line.tick); break;
            case Index::LOG_SOLD: AddLogged("Sold " + what + (line.value ? ", " + scrap + " scrap" : ""), gold, line.tick); break;
            case Index::LOG_GAINED: AddLogged("Got " + what, green, line.tick); break;
            case Index::LOG_LOST: AddLogged("Lost " + what, red, line.tick); break;
            case Index::LOG_DIED: AddLogged("Died " + what, red, line.tick); break;
            case Index::LOG_DISMISSED: AddLogged("Dismissed " + what, red, line.tick); break;
            case Index::LOG_CLONED: AddLogged("Cloned " + what, green, line.tick); break;
            case Index::LOG_UPGRADED: AddLogged(Title(line.text) + " upgraded to " + std::to_string(line.value), cyan, line.tick); break;
            case Index::LOG_NOTE: AddLogged("Note: " + line.text.substr(0, line.text.find('\n')), blue); break;
            default: break;
            }
        }

        // The panel's lines from a tick on (after a seek: none of what came before it).
        static void RunLogFrom(uint32_t tick)
        {
            g_runLogNext = 0;
            while (g_runLogNext < g_runLog.size() && g_runLog[g_runLogNext].tick < tick) ++g_runLogNext;
            g_logged.clear();
        }

        // The input log's lines, the newest at the bottom (`bottom`), on a dark backdrop as wide as the longest.
        static float RenderInputLog(float bottom)
        {
            if (g_logged.empty() || SeekScreen()) return bottom;
            const int font = 10;
            const float x = 12.f, lineHeight = 14.f, maxWidth = 420.f;
            double now = RealMs();
            std::vector<const Logged *> shown;
            for (auto it = g_logged.rbegin(); it != g_logged.rend() && shown.size() < LOGGED_SHOWN; ++it)
            {
                if (now - it->at > LOGGED_MS) break;
                shown.push_back(&*it);
            }
            if (shown.empty()) return bottom;
            float width = 0.f;
            for (const Logged *line : shown) width = std::max(width, (float)freetype::easy_measureWidth(font, Style::Fit(font, line->text, maxWidth)));
            width = std::min(width, maxWidth) + 12.f;
            float top = bottom - (float)shown.size() * lineHeight - 6.f;
            float newest = (float)std::min(1.0, std::max(0.0, (LOGGED_MS - (now - shown.front()->at)) / 2000.0));
            CSurface::GL_DrawRect(x, top, width, bottom - top, GL_Color(0.f, 0.f, 0.f, 0.6f * newest));
            float y = top + 3.f;
            for (auto it = shown.rbegin(); it != shown.rend(); ++it)
            {
                float alpha = (float)std::min(1.0, std::max(0.0, (LOGGED_MS - (now - (*it)->at)) / 2000.0));
                std::string text = Style::Fit(font, (*it)->text, maxWidth);
                GL_Color color = (*it)->color;
                color.a = alpha;
                CSurface::GL_SetColor(color);
                freetype::easy_print(font, x + 6.f, y, text);
                y += lineHeight;
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            return top;
        }

        // The run's timer (an option, off by default; for speedruns): hh:mm:ss.mmm of the run's
        // time, from the briefing's Continue (timer_start) to the flagship breaking apart (timer_stop), in ticks; the
        // same while the run is played (recorded) and while its demo is watched. At the top, over the jump button: the
        // top right is the enemy window's.
        void RenderTimer()
        {
            if (Setting("run_timer") != "on" || Input::GetMode() == Input::Mode::Off || SeekScreen() || (g_watching && g_rewound)) return;
            // (Recorded: the recording's META as it stands; watched: the demo's TIMER markers, as META isn't read.)
            bool started = false, stopped = false;
            uint32_t from = 0, to = 0, now = Input::RunTick();
            if (Input::GetMode() == Input::Mode::Record)
            {
                std::string start = Input::GetMeta("timer_start"), stop = Input::GetMeta("timer_stop");
                started = !start.empty();
                stopped = !stop.empty();
                from = (uint32_t)std::strtoul(start.c_str(), nullptr, 10);
                to = (uint32_t)std::strtoul(stop.c_str(), nullptr, 10);
            }
            else
            {
                for (const Index::Mark &mark : g_marks)
                {
                    if (mark.kind != Index::TIMER) continue;
                    if (mark.value == 1 && !started) started = true, from = mark.tick;
                    if (mark.value == 0 && mark.tick <= now) stopped = true, to = mark.tick;
                }
            }
            if (!started || now < from) return;
            if (stopped) now = std::min(now, to);
            uint64_t ms = now > from ? (uint64_t)(now - from) * 1000 / Tick::RATE : 0;
            char text[32];
            std::snprintf(text, sizeof(text), "%02u:%02u:%02u.%03u", (unsigned)(ms / 3600000), (unsigned)(ms / 60000 % 60),
                          (unsigned)(ms / 1000 % 60), (unsigned)(ms % 1000));
            float w = (float)freetype::easy_measureWidth(12, text) + 12.f;
            Style::Label(640.f - w / 2.f, 1.f, 17.f, text, 12, stopped ? GL_Color(1.f, 0.84f, 0.3f, 1.f) : GL_Color(1.f, 1.f, 1.f, 1.f));
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // A note just written while the run is recorded: where it shows when the demo is watched, a little longer.
        void ShowNote(const std::string &text)
        {
            g_noteShown = text;
            g_noteSince = RealMs();
            g_noteFor = NOTE_WRITTEN_MS;
        }

        // A note whose moment came: for a few seconds over the controls, on FTL's dark backing, fading at the end.
        static void RenderNote()
        {
            double age = RealMs() - g_noteSince;
            if (age >= g_noteFor || g_noteShown.empty()) return;
            float alpha = (float)std::min(1.0, (g_noteFor - age) / 800.0);
            float x, y, width;
            Notes::Area(0.f, x, y, width);
            float h = freetype::easy_measurePrintLines(12, 0.f, 0.f, (int)width - 70, g_noteShown).y + 16.f;
            Notes::Area(h, x, y, width);   // (where it was typed)
            CSurface::GL_DrawRect(x, y, width, h, GL_Color(0.f, 0.f, 0.f, 0.75f * alpha));
            CSurface::GL_DrawRect(x, y, 3.f, h, GL_Color(0.55f, 0.85f, 1.f, alpha));
            CSurface::GL_SetColor(GL_Color(0.55f, 0.85f, 1.f, alpha));
            freetype::easy_print(10, x + 12.f, y + 11.f, "NOTE");
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, alpha));
            freetype::easy_printAutoNewlines(12, x + 56.f, y + 10.f, (int)width - 70, g_noteShown);   // (as it was typed)
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // A ring around (x, y), its outer edge at radius, width wide inwards. FTL's shapes take whole pixels: the ring
        // is drawn in eighths of one (a matrix scaled down), so it stays round while it grows.
        static void DrawRing(int x, int y, float radius, float width, const GL_Color &color)
        {
            if (radius <= 0.f || width <= 0.f || color.a <= 0.f) return;
            const int SEGMENTS = 40;
            const float FINE = 8.f;
            const float outer = radius * FINE, inner = std::max(0.f, radius - width) * FINE;
            CSurface::GL_PushMatrix();
            CSurface::GL_Translate((float)x, (float)y, 0.f);
            CSurface::GL_Scale(1.f / FINE, 1.f / FINE, 1.f);
            Point lastIn, lastOut;
            for (int i = 0; i <= SEGMENTS; ++i)
            {
                double angle = 6.283185307179586 * i / SEGMENTS;
                float c = (float)cos(angle), s = (float)sin(angle);
                Point in((int)std::floor(inner * c + 0.5f), (int)std::floor(inner * s + 0.5f));
                Point out((int)std::floor(outer * c + 0.5f), (int)std::floor(outer * s + 0.5f));
                if (i > 0)
                {
                    CSurface::GL_DrawTriangle(lastIn, lastOut, out, color);
                    CSurface::GL_DrawTriangle(lastIn, out, in, color);
                }
                lastIn = in;
                lastOut = out;
            }
            CSurface::GL_PopMatrix();
        }

        // The recorded clicks (OPTIONS' "click_marks"), each where it landed, in real time whatever the speed: a dot
        // that is pressed in and shrinks away, a ring that springs out from it and fades (a dark rim under it, for light
        // backgrounds), and a fainter second ring after it. Blue for the left button, orange for the right.
        static void RenderRings()
        {
            const double LIFE_MS = 700.0, ECHO = 0.2;
            double nowMs = RealMs();
            std::vector<Ring> live;
            for (const Ring &ring : g_rings)
            {
                double t = (nowMs - ring.started) / LIFE_MS;
                if (t >= 1.0) continue;
                if (t < 0.0) t = 0.0;
                live.push_back(ring);
                const float r = ring.right ? 1.f : 0.35f, g = ring.right ? 0.62f : 0.85f, b = ring.right ? 0.2f : 1.f;
                const double out = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);   // (quick, then slowing)
                const float fade = (float)((1.0 - t) * (1.0 - t));
                if (t < 0.3)
                {
                    float press = (float)(1.0 - t / 0.3);
                    CSurface::GL_DrawCircle(ring.x, ring.y, 2.f + 3.5f * press, GL_Color(0.f, 0.f, 0.f, 0.45f * press));
                    CSurface::GL_DrawCircle(ring.x, ring.y, 1.f + 3.f * press, GL_Color(r, g, b, 0.95f * press));
                }
                float radius = (float)(5.0 + 21.0 * out), width = (float)(3.5 - 2.0 * t);
                DrawRing(ring.x, ring.y, radius + 1.f, width + 2.f, GL_Color(0.f, 0.f, 0.f, 0.35f * fade));
                DrawRing(ring.x, ring.y, radius, width, GL_Color(r, g, b, 0.95f * fade));
                if (t > ECHO)
                {
                    double e = (t - ECHO) / (1.0 - ECHO);
                    double eOut = 1.0 - (1.0 - e) * (1.0 - e) * (1.0 - e);
                    DrawRing(ring.x, ring.y, (float)(4.0 + 13.0 * eOut), 1.6f, GL_Color(r, g, b, (float)(0.6 * (1.0 - e) * (1.0 - e))));
                }
            }
            g_rings.swap(live);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // Where the run begins on the time line (the first sector's marker; 0: not known): the hangar is before it.
        static uint32_t RunBegins()
        {
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind == Index::SECTOR) return mark.tick;
            }
            return 0;
        }

        // While a seek runs, in place of the game (SeekScreen; the hooks below draw it instead of the main menu, the
        // hangar or the run): a box in the middle of the screen with where the seek goes, how far it has got, and how
        // to stop it. The controls stay over it, their line with the way still to go in blue.
        void RenderSeekScreen()
        {
            const bool toRun = g_seek == Seek::ToRun, preparing = g_preparing || g_prepareBack;
            const uint32_t now = Input::RunTick();
            std::string where;
            float done = 0.f;
            if (g_verifying) where = Verify::ProgressText(done);
            else if (toRun)
            {
                where = "Loading the run's start.";
                uint32_t begins = RunBegins();
                if (begins) done = std::min(1.f, (float)now / (float)begins);
            }
            else if (preparing)
            {
                where = "Running the demo through once: every seek is quick after it.";
                const uint32_t last = LastTick();
                done = g_prepareBack || last <= g_runStart ? 1.f : std::min(1.f, (float)(now > g_runStart ? now - g_runStart : 0) / (float)(last - g_runStart));
            }
            else
            {
                int sector = SectorAt(g_seekTarget);
                where = "To " + Clock(RunTime(g_seekTarget)) + (sector > 0 ? ", sector " + std::to_string(sector) : std::string()) + ".";
                if (g_seek == Seek::Running && g_seekTarget > g_seekFrom && now >= g_seekFrom)
                    done = std::min(1.f, (float)(now - g_seekFrom) / (float)(g_seekTarget - g_seekFrom));
            }
            const std::string title = g_verifying ? "VERIFYING" : toRun ? "STARTING THE DEMO" : preparing ? "PREPARING THE TIME LINE" : "SEEKING";
            const std::string how = g_verifying ? "Escape stops the check."
                                  : toRun     ? "The demo begins at the run's first beacon."
                                  : preparing ? "Escape, a click or Space stops it there: watching begins."
                                              : "A click or Space stops it where it has got to.";
            // (As wide as its lines and its title need.)
            const float content = std::max((float)freetype::easy_measureWidth(12, where), (float)freetype::easy_measureWidth(10, how));
            const float w = Style::DialogWidth(470.f, title, content), h = 150.f, x = std::floor((1280.f - w) / 2.f), y = 230.f;
            Style::Dialog(x, y, w, h, title, false);
            CSurface::GL_SetColor(GL_Color(0.92f, 0.94f, 0.95f, 1.f));
            freetype::easy_print(12, x + 30.f, y + 40.f, where);
            // How far it has got: FTL's light border, the dark track, the way gone in the time line's blue.
            const float bx = x + 30.f, by = y + 70.f, bw = w - 60.f, bh = 16.f;
            Rect(bx, by, bw, bh, Style::ButtonBody(Style::Look::Idle));
            Rect(bx + 2.f, by + 2.f, bw - 4.f, bh - 4.f, GL_Color(0.f, 0.f, 0.f, 1.f));
            if (done > 0.f) Rect(bx + 3.f, by + 3.f, (bw - 6.f) * done, bh - 6.f, GL_Color(0.45f, 0.75f, 1.f, 1.f));
            CSurface::GL_SetColor(GL_Color(0.7f, 0.73f, 0.77f, 1.f));
            freetype::easy_print(10, x + 30.f, y + 104.f, how);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        float StartingRun()
        {
            if (g_seek != Seek::ToRun) return -1.f;
            const uint32_t begins = RunBegins();
            return begins ? std::min(1.f, (float)Input::RunTick() / (float)begins) : 0.f;
        }

        // The game's sounds and music silent while a seek runs: FTL's own volumes (BASS's global sample and stream
        // volumes, which SoundControl sets from the options: in 1.6.9 and 1.6.14 its ints at 0x28 and
        // 0x24, in 1.6.22 ISoundControl's) set to none, and back to FTL's as the seek ends; on Linux, its mixer's base
        // volume. (One-shot sounds aren't even started then: PlaySoundMix below.)
        static void UpdateSound()
        {
            bool mute = SeekScreen() || Recorder::Reloading() || Input::Reloading();
            if (mute == g_muted) return;
            g_muted = mute;
#ifdef _WIN32
            typedef int(__stdcall * SetConfig)(unsigned int, unsigned int);
            static SetConfig setConfig = nullptr;
            if (!setConfig)
            {
                HMODULE bass = GetModuleHandleA("bass.dll");
                if (bass) setConfig = (SetConfig)GetProcAddress(bass, "BASS_SetConfig");
            }
            const uint8_t *sound = (const uint8_t *)G_->GetSoundControl();
#ifndef FTL_1_6_22
            const bool started = sound && sound[0];
            int sampleVolume = started ? *(const int *)(sound + 0x28) : 0, streamVolume = started ? *(const int *)(sound + 0x24) : 0;
#else
            const bool started = sound && sound[4];   // (after its vtable)
            int sampleVolume = SoundControl::GetInternalSoundVolume(), streamVolume = SoundControl::GetInternalMusicVolume();
#endif
            if (!setConfig || !started) return;   // (no sound at all: nothing to silence)
            const unsigned int SAMPLE_VOLUME = 4, STREAM_VOLUME = 5;   // (BASS_CONFIG_GVOL_SAMPLE, _STREAM)
            setConfig(SAMPLE_VOLUME, mute ? 0u : (unsigned int)sampleVolume);
            setConfig(STREAM_VOLUME, mute ? 0u : (unsigned int)streamVolume);
#elif defined(FTL_1_6_13)
            // (Linux: FTL.amd64 mixes its sound itself, with SIL's mixer. Its base volume, which SoundControl::OnInit
            // sets to 0.7 and nothing changes later, set to none, and back to OnInit's. It lies outside what a restore
            // puts back. FTL.amd64 is the one build Start lets run, not relocated: its addresses are fixed.)
            typedef void (*SetGlobalVolume)(float);
            const uintptr_t SET_GLOBAL_VOLUME = 0x667210, INIT_VOLUME = 0x770eb0;   // (sound_set_global_volume, OnInit's 0.7)
            static const uint8_t START[] = {0x80, 0x3d, 0xf9, 0xe2, 0x3e, 0x00, 0x00};   // (cmpb $0, device_opened)
            if (std::memcmp((const void *)SET_GLOBAL_VOLUME, START, sizeof START) != 0) return;
            ((SetGlobalVolume)SET_GLOBAL_VOLUME)(mute ? 0.f : *(const float *)INIT_VOLUME);
#endif
        }

        // The game's sound loops paused (a pause, a seek): as FTL's pause does.
        static void PauseSoundLoops()
        {
            if (SoundControl *sound = G_->GetSoundControl()) sound->PauseLoops(true);
        }

        void FollowSound() { UpdateSound(); }

        // After the game's cursor: the watching player's own pointer.
        void RenderPointer()
        {
            // (Looking around, FTL's own cursor is the watching player's, off the controls and REWIND.)
            if (!g_watching || g_pointerX < 0 || g_rewound || (g_looking && !PointerOnControls())) return;
            CSurface::GL_DrawCircle(g_pointerX, g_pointerY, 5.f, GL_Color(0.f, 0.f, 0.f, 0.8f));
            CSurface::GL_DrawCircle(g_pointerX, g_pointerY, 3.f, GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // The player's profile back from its file, which no playback writes (ScoreKeeper::Save does nothing then):
        // what the replayed run changed in memory (scores, statistics, achievements, unlocks) goes. As
        // ScoreKeeper::OnInit loads it, without setting its screen up again: emptied (not for good: nothing is
        // written), then "ae_prof.sav" read (FTL's own profile file, in its active profile's folder: Profiles).
        // The profile in memory, in a few words: to tell one apart from another in the log.
        std::string ProfileSummary()
        {
            ScoreKeeper *keeper = G_->GetScoreKeeper();
            int unlocked = 0;
            for (const auto &ship : keeper->unlocked)
            {
                for (bool layout : ship) unlocked += layout ? 1 : 0;
            }
            return std::to_string(keeper->gamesPlayed) + " games, " + std::to_string(keeper->victories) + " victories, " +
                   std::to_string(unlocked) + " layouts unlocked, " + std::to_string(keeper->topScores.size()) + " top scores";
        }

        // The layouts unlocked, ship by ship (FTL's twelve slots: ten ships, two unused).
        std::string Layouts()
        {
            static const char *const SHIPS[] = {"Kestrel", "Stealth", "Mantis", "Engi", "Federation", "Slug", "Rock",
                                                "Zoltan", "Crystal", "Lanius", "slot 11", "slot 12"};
            ScoreKeeper *keeper = G_->GetScoreKeeper();
            std::string out;
            for (size_t i = 0; i < keeper->unlocked.size() && i < 12; ++i)
            {
                std::string layouts;
                for (size_t j = 0; j < keeper->unlocked[i].size() && j < 3; ++j)
                {
                    if (keeper->unlocked[i][j]) layouts += std::string(layouts.empty() ? "" : " ") + "ABC"[j];
                }
                if (!layouts.empty()) out += (out.empty() ? "" : ", ") + std::string(SHIPS[i]) + " " + layouts;
            }
            return out.empty() ? "none" : out;
        }

        bool LoadProfile(const std::string &path)
        {
            ScoreKeeper *keeper = G_->GetScoreKeeper();
            keeper->WipeProfile(false);
            if (!FileHelper::fileExists(path)) return false;
            int file = FileHelper::readBinaryFile(path);
            if (file < 0) return false;
            int format = FileHelper::readInteger(file);   // (FTL's own: 9 now)
            if (format >= 4) keeper->LoadVersionFour(file, format);
            else Log("Player: the profile file is of version %d; not loaded", format);
            FileHelper::closeBinaryFile(file);
            return format >= 4;
        }

        void RestoreProfile()
        {
            const std::string folder = FileHelper::getUserFolder();
            if (LoadProfile(folder + "ae_prof.sav")) Log("Player: the player's profile is back from its file (%s)", ProfileSummary().c_str());
            else Log("Player: no profile file to restore from; the profile stays empty, as a new one");
        }

        static void ApplyRate() { Tick::SetRate(g_paused ? 0.0 : SPEEDS[g_speed]); }

        // Whether a demo opened now gets the prepared pass: rewind.cfg's "prepare_demos on|off", else the profile's
        // option, on unless switched off (in the web player off unless switched on).
        static bool QuickSeeks()
        {
            std::string config = Config("prepare_demos");
            if (config == "on" || config == "off") return config == "on";
            std::string option = Setting("prepare_demos");
            if (Web::ViewOnly()) return option == "on";   // (the web player's: off unless the viewer's options say on)
            return option != "off";
        }

        bool Open(const std::string &path)
        {
            CApp *app = G_->GetCApp();
            if (g_watching || !Tick::Fixed() || Input::GetMode() != Input::Mode::Off || !app->menu.bOpen ||
                app->menu.shipBuilder.bOpen)
            {
                Log("Player: a demo can be watched from the main menu only, with nothing recording or playing");
                return false;
            }
            if (!Input::StartPlayback(path)) return false;
            Input::MouseAsRecorded(-1);   // (not where the watching player clicked WATCH: the recorded game's mouse)
            g_watching = true;
            g_leaving = false;
            g_paused = false;
            g_speed = NORMAL_SPEED;
            g_seek = Seek::None;
            g_marks = Index::ReadMarks(path);
            FindStretches();
            g_runStart = 0;
            g_afterRun = Input::NO_ACTION;
            g_seekTarget = g_seekFrom = 0;   // (not the last demo's)
            g_retriedAt = Input::NO_ACTION;
            g_preview = g_previewHome = -1;
            g_previewWanted = NO_PREVIEW;
            g_watchMenu = g_watchMenuWanted = g_shipScreensWanted = g_watchOptions = g_lookHotkeys = false;
            g_viewer = ViewerOptions{};   // (not the last demo's: settings.ini's again, as the game has them)
            g_looking = g_lookUndo = g_lookWanted = g_leaveWanted = g_askingLeave = g_retractedByLook = false;
            g_jumpTo = -1;
            g_rewound = g_rewindWanted = g_returnWanted = g_asking = false;
            g_clipping = g_clipAsking = false;
            g_clipFrom = 0;
            g_prepare = QuickSeeks();
            g_preparing = g_prepared = g_prepareBack = false;
            g_preparedTo = 0;
            g_prepareEvery = 0;
            g_demoPath = path;
            // (The options, the profile's: PLAYER'S VIEW or FULL SENSORS to begin with, the input log.)
            g_fullSensors = Setting("full_sensors") == "on";
            g_fullMap = Setting("full_map") == "on";
            g_sectorView = false;
            g_inputLog = Setting("input_log") == "on";
            g_runLogShown = Setting("run_log") != "off";
            g_clickMarks = Setting("click_marks") != "off";
            g_rings.clear();
            g_logged.clear();
            g_runLog = Index::ReadLog(path);
            g_runLogNext = 0;
            FindVisits();
            g_skipFrom = g_skipTo = Input::NO_ACTION;
            g_playOnOutOfStep = g_backPending = false;
            g_reported = 0;
            g_verifying = g_verifyOver = false;
            g_badCheckpoint = g_routeLoad = g_routePending = 0;
            g_checkpointsDoubtful = false;
            Memory::DropKeyframes();
            g_notes = Index::ReadNotes(path);
            g_noteNext = 0;
            g_noteSince = -1e9;
            ApplyRate();
            Input::BeforeTick();   // the demo's first events belong before the next tick, wherever this was called
            Log("Player: watching %s (%u markers, %u notes, %u lines for the log panel)", path.c_str(), (unsigned)g_marks.size(),
                (unsigned)g_notes.size(), (unsigned)g_runLog.size());
            // Through the hangar to the run, unseen (a demo that begins with a save has none: its load ends it).
            g_seek = Seek::ToRun;
            g_seekStarted = RealMs();
            g_seekFrom = 0;
            Tick::SetFast(true);
            Tick::SetHeadless(true);
            UpdateSound();
            return true;
        }

        bool OpenToVerify(const std::string &path)
        {
            if (!Open(path)) return false;
            g_verifying = true;
            g_prepare = false;   // (no prepared pass, no keyframes: one run through, in line)
            Log("Player: verifying %s: played through from its start, in line, unseen", path.c_str());
            return true;
        }

        void StopVerifying()
        {
            if (!g_verifying || g_verifyOver) return;
            g_verifyOver = true;
            g_paused = false;
            Leave();
        }

        static void NotesFrom(uint32_t tick)
        {
            g_noteNext = 0;
            while (g_noteNext < g_notes.size() && g_notes[g_noteNext].first < tick) ++g_noteNext;
        }

        // Where a seek can go from. The demo's checkpoints (its loads, the run saved and loaded again in place) hold
        // the run's save, but FTL carries some of a run across a load that its save doesn't hold (what the mouse was
        // over, the map's and the asteroids' leftovers from beacons before): a seek that goes to a checkpoint from
        // elsewhere loads it with what its own starting point left, which can play on differently from the recording.
        // Where that happens (OutOfStep), the seek goes again: from the checkpoint before, through the doubtful one in
        // line, as the recording went; if that goes out of step too, from the demo's start, and no checkpoint is used
        // for the rest of this watch.
        void SeekTo(uint32_t target)
        {
            if (!g_watching || g_leaving) return;
            if (g_seek == Seek::ToRun)
            {
                g_afterRun = target;   // (once the run has begun)
                return;
            }
            if (g_preparing || g_prepareBack)
            {
                // (A seek asked for during the prepared pass takes over from it: it goes from what the pass kept.)
                if (g_preparing) Log("Player: the time line prepared as far as tick %u: a seek takes over", Input::RunTick());
                g_preparing = g_prepareBack = false;
                g_prepared = true;
                g_preparedTo = Input::RunTick();
            }
            if (target > LastTick()) target = LastTick();
            if (target < g_runStart) target = g_runStart;
            g_seekTarget = target;
            if (g_seek == Seek::None)
            {
                g_seekStarted = RealMs();
                g_seekFrom = Input::RunTick();
            }
            // (While looking around, any seek starts at the look's keyframe: what the look changed goes.)
            bool backwards = target < Input::RunTick() || g_seek == Seek::Leaving || g_looking || g_lookUndo || g_forceBack;
            // (What the viewer set in the options, for a seek through a checkpoint, which no restore puts back.)
            if (g_watchOptions) TakeViewerOptions();
            LookHotkeysBack();
            ApplyViewerOptions();
            g_looking = g_lookUndo = g_forceBack = false;
            // (Nor a look's preview or menu: a keyframe's restore takes them back, a seek through a checkpoint doesn't.)
            g_preview = g_previewHome = -1;
            g_previewWanted = NO_PREVIEW;
            g_watchMenu = g_watchMenuWanted = g_shipScreensWanted = g_watchOptions = false;
            Tick::SetFast(true);
            Tick::SetHeadless(true);
            // Back (or far on): from a keyframe in memory (behind the position, or ahead of it: a seek went back from
            // there), or from one of the demo's checkpoints (its loads: a save, through the main menu, ~0.3 s), whichever
            // leaves fewer ticks to run.
            uint32_t key = g_seek == Seek::Leaving ? Memory::NO_KEYFRAME : Memory::KeyframeAtOrBefore(target);
            if (key != Memory::NO_KEYFRAME && key < g_runStart) key = Memory::NO_KEYFRAME;
            long checkpoint = -1;
            uint32_t checkpointTick = 0;
            for (const auto &c : Input::Checkpoints())
            {
                // (Not one that went out of step, nor one after it; none but the start once two did.)
                bool usable = c.first == 0 || (!g_checkpointsDoubtful && (g_badCheckpoint == 0 || c.first < g_badCheckpoint));
                if (usable && c.first <= target && (checkpoint < 0 || c.first >= checkpointTick))
                {
                    checkpoint = (long)c.second;
                    checkpointTick = c.first;
                }
            }
            const uint64_t NONE = ~0ull;
            uint64_t viaKey = key != Memory::NO_KEYFRAME ? target - key + KEYFRAME_COST + Memory::UndoBytes(key) / UNDO_BYTES_PER_TICK : NONE;
            uint64_t viaCheckpoint = checkpoint >= 0 ? target - checkpointTick + CHECKPOINT_COST : NONE;
            // (After the prepared pass, not from a checkpoint while a keyframe will do, as far as the pass got: the playback
            // would start over from a save, and the keyframes go with it. Past a stopped pass's end, as usual.)
            if (g_prepared && viaKey != NONE && target <= (uint64_t)g_preparedTo + g_prepareEvery) viaCheckpoint = NONE;
            uint64_t onFromHere = !backwards ? target - Input::RunTick() : NONE;
            if (onFromHere != NONE && onFromHere <= viaKey && onFromHere <= viaCheckpoint)
            {
                g_seek = Seek::Running;
                g_backPending = false;   // (a seek's restore not done yet: not needed now)
                Log("Player: seeking tick %u, on from %u", target, Input::RunTick());
                return;
            }
            if (viaKey != NONE && viaKey <= viaCheckpoint)
            {
                g_seek = Seek::Running;
                g_backPending = true;
                if (key > Input::RunTick()) Log("Player: seeking tick %u, ahead from the keyframe at %u", target, key);
                else Log("Player: seeking tick %u, back from the keyframe at %u", target, key);
                return;
            }
            g_jumpTo = checkpoint;   // (-1: none, the demo from its start)
            g_routePending = checkpoint >= 0 ? checkpointTick : 0;
            g_backPending = false;
            if (g_seek != Seek::Leaving)
            {
                g_seek = Seek::Leaving;
                Input::SkipRest();
            }
            if (checkpoint >= 0) Log("Player: seeking tick %u, from the checkpoint at %u", target, checkpointTick);
            else Log("Player: seeking tick %u, from the start", target);
        }

        // Where a step on or back starts: where the last seek goes, while one runs; else the play's tick. Not the
        // prepared pass's target (the demo's end): the player is at the run's start meanwhile, where the pass goes back
        // to, or at the seek asked for before it; before the run begins, at that seek's tick (none: its start).
        static uint32_t StepFrom()
        {
            if (g_seek == Seek::ToRun) return g_afterRun != Input::NO_ACTION ? g_afterRun : 0;
            if (g_preparing || g_prepareBack) return g_afterRun != Input::NO_ACTION ? g_afterRun : g_runStart;
            return g_seek != Seek::None ? g_seekTarget : Input::RunTick();
        }

        // A second on or back (where the last seek goes, while one runs).
        static void Second(int direction)
        {
            uint32_t now = StepFrom();
            if (direction > 0) SeekTo(std::min(LastTick(), now + Tick::RATE));
            else SeekTo(now > g_runStart + Tick::RATE ? now - Tick::RATE : g_runStart);
        }

        // The previous or the next beacon on the time line (where the last seek goes, while one runs).
        static void Beacon(int direction)
        {
            uint32_t now = StepFrom();
            uint32_t to = direction > 0 ? LastTick() : g_runStart;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind != Index::BEACON) continue;
                if (direction > 0 && mark.tick > now && mark.tick < to) to = mark.tick;
                // (back from just after a beacon's arrival: the one before)
                if (direction < 0 && mark.tick + Tick::RATE < now && mark.tick > to) to = mark.tick;
            }
            SeekTo(to);
        }

        // The newest demo in the profile's demos folder (F9 in the main menu).
        bool OpenNewest()
        {
            std::string folder = Profiles::DemosFolder();
            std::string newest;
            uint64_t newestTime = 0;
            for (const Files::Entry &e : Files::List(folder, "*.dem"))
            {
                // (Windows' wildcard matches the short 8.3 names too: "*.dem" finds a ".demo" as well.)
                if (e.folder || e.name.size() < 4 || e.name.compare(e.name.size() - 4, 4, ".dem") != 0) continue;
                if (e.written > newestTime)
                {
                    newestTime = e.written;
                    newest = folder + e.name;
                }
            }
            if (newest.empty())
            {
                Log("Player: no demo in %s", folder.c_str());
                return false;
            }
            return Open(newest);
        }

        // F9 in the main menu: the newest demo.
        bool MenuKey(int key)
        {
            CApp *app = G_->GetCApp();
            if (key != 290 || g_watching || Input::GetMode() != Input::Mode::Off || !app->menu.bOpen || app->menu.shipBuilder.bOpen)
            {
                return false;
            }
            OpenNewest();
            return true;
        }

        void Leave()
        {
            if (!g_watching || g_leaving) return;
            if (g_looking || g_lookUndo)
            {
                // (A look undone first, between ticks: its screens, its hovers, the ship's screens it opened went into
                // the game, which the run's way to the main menu would carry on into the next demo watched (the ship's
                // and the store's screens "saved" with it). PausedFrame leaves once it is.)
                EndLook();
                g_leaveWanted = true;
                return;
            }
            g_leaving = true;
            g_leaveWanted = false;
            Tick::SetRate(1.0);   // (a paused demo too: the way out takes ticks)
            if (g_seek != Seek::None)
            {
                g_seek = Seek::None;
                Tick::SetFast(false);
                Tick::SetHeadless(false);
            }
            Input::SkipRest();   // the rest of the demo's input stays out of the game
            UpdateSound();
            Log("Player: leaving the demo at tick %u", Input::RunTick());
        }

        // Escape: leaving the demo, once the player says so. Escape again keeps watching, Enter leaves.
        static void AskLeave()
        {
            if (!g_watching || g_leaving || g_askingLeave || g_rewound) return;
            if (g_looking || g_lookUndo)
            {
                // (The look undone first, between ticks: its restore takes Rewind's windows back to before it, a question
                // opened meanwhile with them. PausedFrame asks once it is.)
                EndLook();
                g_askLeaveWanted = true;
                return;
            }
            g_askLeaveWanted = false;
            g_askingLeave = true;
            // (A clip under way isn't kept: said, so CLIP can keep it first.)
            const std::string clip = g_clipping ? " The clip begun at " + Clock(RunTime(g_clipFrom)) + " isn't kept: CLIP keeps it." : std::string();
            Windows::ShowNotice("STOP WATCHING", "Leave the demo, back to the main menu?" + clip, {"STOP WATCHING", "KEEP WATCHING"},
                                [](int button) {
                                    g_askingLeave = false;
                                    if (button == 0) Leave();
                                });
        }

        static void ToggleRetract()
        {
            bool was = Retracted();
            g_retracted = !g_retracted;
            if (Retracted() != was) StartSlide();
            Log("Player: the controls %s", g_retracted ? "slide away" : "come back");
        }

        static void TogglePause()
        {
            if (g_seek == Seek::Running || g_seek == Seek::Leaving)
            {
                // (Space while a seek runs: it stops there, paused.)
                StopSeek();
                g_paused = true;
                return;
            }
            if (g_paused && Input::RunTick() >= LastTick())
            {
                Log("Player: not played on: the demo's end");
                return;
            }
            if (g_paused) EndLook();   // (the look undone before the demo plays on)
            g_paused = !g_paused;
            g_lookWanted = g_paused;   // (a look's keyframe ready by the time the pointer gets to the game)
            ApplyRate();
            // (No tick runs while paused, so SoundControl::OnLoop doesn't pause the game's sound loops: as FTL's pause
            // does. The next tick sets them as the game has them.)
            if (g_paused) PauseSoundLoops();
            Log("Player: %s at %gx, tick %u", g_paused ? "paused" : "playing", SPEEDS[g_speed], Input::RunTick());
        }

        // One speed faster (1) or slower (-1); the speed button (0): faster, from the fastest back to the slowest.
        static void ChangeSpeed(int step)
        {
            if (step == 0) g_speed = (g_speed + 1) % SPEED_COUNT;
            else g_speed = std::max(0, std::min(SPEED_COUNT - 1, g_speed + step));
            ApplyRate();
            Log("Player: %s at %gx, tick %u", g_paused ? "paused" : "playing", SPEEDS[g_speed], Input::RunTick());
        }

        // REWIND can take over now (playing or paused: StartRewind pauses first), and at this tick (paused).
        static bool CanStartRewind()
        {
            return g_watching && !g_leaving && !g_rewound && g_seek == Seek::None && !g_playOnOutOfStep && Memory::Keyframes() &&
                   Input::RunTick() >= g_runStart && !Web::ViewOnly();
        }

        static bool CanRewind() { return CanStartRewind() && g_paused; }

        static void StartRewind()
        {
            if (!CanStartRewind()) return;
            if (g_looking) EndLook();   // (the look undone first: the play goes on from the demo's state)
            if (!g_paused)
            {
                g_paused = true;        // (the take-over is between ticks: the next frame without one, PausedFrame)
                ApplyRate();
            }
            g_rewindWanted = true;
        }

        // Between ticks: a keyframe of the branch, then the game the player's.
        static void BeginRewind()
        {
            if (!CanRewind()) return;
            uint32_t tick = Input::RunTick();
            // (The keyframes ahead stay: no keyframe is taken while the player plays, and RETURN puts the demo back as
            // it was at this one, so a seek on after RETURN is quick again. Only when there is no room for this one
            // among them do they go.)
            Memory::TakeKeyframe(tick, true);
            if (Memory::Position() != tick)
            {
                Memory::DropAhead();
                Memory::TakeKeyframe(tick, true);
            }
            if (Memory::Position() != tick || !Input::TakeOver())
            {
                Log("Player: REWIND at tick %u can't be: %s", tick, Memory::Position() != tick ? "no keyframe" : "nothing to go from (no load before it)");
                return;
            }
            g_rewound = true;
            g_rewindTick = tick;
            g_looking = false;
            g_paused = false;
            g_speed = NORMAL_SPEED;
            ApplyRate();
            // (Said where the notes and the log panel's lines show.)
            AddLogged("REWIND: you play from here (it counts for nothing)", GL_Color(1.f, 0.84f, 0.3f, 1.f));
            AddLogged("REWIND again or Esc: back to the demo", GL_Color(1.f, 0.84f, 0.3f, 1.f));
            Log("Player: REWIND at tick %u: the player plays on (it counts for nothing)", tick);
        }

        // RETURN's question (REWIND again, or Escape; the game held meanwhile): keep the play as a fragment (its name
        // and a comment asked for first; BACK asks this again), just go back to the demo, or play on (Escape too).
        // Asked by itself once the play is over (a game over screen): then without PLAY ON.
        static void AskReturn()
        {
            if (!g_rewound || g_asking) return;
            g_asking = true;
            g_paused = true;
            ApplyRate();
            uint32_t played = Input::RunTick() - g_rewindTick;
            // (The play over, the ship lost or the flagship beaten: nothing to play on with, so no PLAY ON; Escape asks
            // again.)
            CommandGui *gui = G_->GetCApp()->gui;
            const bool over = gui && gui->gameOverScreen.bOpen;
            std::vector<std::string> choices = {"SAVE FRAGMENT", "RETURN"};
            if (!over) choices.push_back("PLAY ON");
            Windows::ShowNotice("REWIND",
                                std::string(over ? "Your play is over. " : "") + "Back to the demo at " + Clock(RunTime(g_rewindTick)) +
                                    ", where you took over? Your " + Clock(played) + " of play counts for nothing. SAVE FRAGMENT "
                                    "keeps it as a demo of its own (in DEMOS, under FRAGMENTS); RETURN just goes back.",
                                choices, [played](int button) {
                                    if (button == 0)
                                    {
                                        // (The play since REWIND is the watcher's: their name.)
                                        Browser::OpenFragment("Your play from " + Clock(RunTime(g_rewindTick)) + " in the demo, " +
                                                                  Clock(played) + " of it.", PlayerName(),
                                                              [](bool keep, const std::string &player, const std::string &title, const std::string &comment) {
                                                                  g_asking = false;
                                                                  if (!keep)
                                                                  {
                                                                      AskReturn();
                                                                      return;
                                                                  }
                                                                  KeepFragment(player, title, comment);
                                                                  g_returnWanted = true;   // (between ticks: PausedFrame)
                                                              });
                                        return;
                                    }
                                    g_asking = false;
                                    if (button == 1)
                                    {
                                        g_returnWanted = true;
                                        return;
                                    }
                                    g_paused = false;
                                    ApplyRate();
                                });
        }

        // Why CLIP can't be used now ("" when it can): a seek runs, or the run isn't under way in the demo (before it
        // begins, between its sessions, a checkpoint's load).
        static std::string ClipProblem()
        {
            if (g_seek != Seek::None) return "CLIP can be used once the seek is done";
            if (Input::RunTick() < g_runStart || G_->GetCApp()->menu.bOpen || Input::Reloading()) return "CLIP can be used while the run plays";
            return std::string();
        }

        static bool CanClip() { return g_watching && !g_leaving && !g_verifying && !g_rewound && !g_clipAsking && !Web::ViewOnly() && ClipProblem().empty(); }

        static void KeepClip(uint32_t from, uint32_t to, const std::string &player, const std::string &title, const std::string &comment);
        static std::string DemoPlayer();

        static GL_Color ClipText() { return GL_Color(1.f, 0.55f, 0.5f, 1.f); }   // (what CLIP says in the log panel)

        // CLIP (or C): the first click begins a clip where the demo is; the second ends it there, pauses the demo and
        // asks for the clip's name and a comment.
        static void Clip()
        {
            if (!CanClip()) return;
            const uint32_t now = Input::RunTick();
            if (!g_clipping)
            {
                g_clipping = true;
                g_clipFrom = now;
                AddLogged("CLIP: the clip begins here. CLIP again ends it", ClipText());
                Log("Player: CLIP: a clip begins at tick %u", now);
                return;
            }
            const uint32_t from = std::min(g_clipFrom, now), to = std::max(g_clipFrom, now);
            if (to == from)
            {
                AddLogged("CLIP: nothing in the clip yet: play on (or seek), then CLIP again", ClipText());
                return;
            }
            if (!g_paused) TogglePause();   // (held at the clip's end while it is named)
            g_clipAsking = true;
            Log("Player: CLIP: the clip ends at tick %u: ticks %u to %u of the demo", now, from, to);
            // (The clip's play is the demo's: its player's name, else the watcher's.)
            std::string player = DemoPlayer();
            Browser::OpenClip("The demo from " + Clock(RunTime(from)) + " to " + Clock(RunTime(to)) + ", " + Clock(to - from) + " of it.",
                              player.empty() ? PlayerName() : player,
                              [from, to](int choice, const std::string &player, const std::string &title, const std::string &comment) {
                                  g_clipAsking = false;
                                  if (choice == 0)
                                  {
                                      AddLogged("CLIP: the clip goes on", ClipText());
                                      return;
                                  }
                                  g_clipping = false;
                                  if (choice == 2)
                                  {
                                      AddLogged("CLIP: the clip is discarded", ClipText());
                                      Log("Player: CLIP: the clip (ticks %u to %u) discarded", from, to);
                                      return;
                                  }
                                  KeepClip(from, to, player, title, comment);
                              });
        }

        static void SetFullSensors(bool on)
        {
            if (g_fullSensors == on) return;
            g_fullSensors = on;
            Log("Player: %s, tick %u", on ? "full sensors" : "the player's view", Input::RunTick());
        }

        static void SetFullMap(bool on)
        {
            if (g_fullMap == on) return;
            g_fullMap = on;
            Log("Player: %s, tick %u", on ? "the full map" : "the player's map", Input::RunTick());
        }

        // The watching player's input that Rewind's controls didn't take: into the game while the demo is paused and
        // still (no seek), to look around (tooltips under the pointer, the ship's screens, the store's, the map), not
        // over the controls. A look begins at a keyframe of the tick; meanwhile the game's loop runs paused, FTL's
        // way (Tick's LookLoop); playing on, a step and any seek go back to the keyframe first, so the demo goes on
        // from the state it had (EndLook). Without keyframes, nothing reaches the game. `begins`: the input may begin
        // a look (a key or button pressed, the mouse moved); `atPointer`: it acts where the pointer is.
        // A look begun (its keyframe taken): in the web player, the viewer's own hotkeys in force in it, as their
        // options have them (FTL's screens open by them, its options screen shows them), the recording's kept to be
        // put back. Its undo, a restore, puts them back too.
        static void LookBegun()
        {
            if (!Web::ViewOnly() || g_lookHotkeys) return;
            Input::HotkeyKeys keys;
            if (!Input::PlayersHotkeys(keys) || !Input::GameHotkeys(g_demoHotkeys)) return;
            Input::SetGameHotkeys(keys);
            g_lookHotkeys = true;
        }

        // A look ended without a restore (a seek through a checkpoint): the recording's hotkeys back.
        static void LookHotkeysBack()
        {
            if (!g_lookHotkeys) return;
            Input::SetGameHotkeys(g_demoHotkeys);
            g_lookHotkeys = false;
        }

        bool Look(bool begins, bool atPointer)
        {
            if (!g_watching || g_leaving || !g_paused || g_seek != Seek::None || g_lookUndo) return false;
            if (atPointer && (PointerOnBar() || g_rewindButton.Contains(g_pointerX, g_pointerY))) return false;
            if (g_looking) return true;
            if (!begins || !Memory::Keyframes()) return false;
            uint32_t tick = Input::RunTick();
            if (Memory::Position() != tick)
            {
                g_lookWanted = true;   // (taken where the ticks take theirs, not inside the input's handling: PausedFrame)
                return false;
            }
            g_looking = true;
            g_lookTick = tick;
            g_lookWindows = OpenWindows();
            Log("Player: looking around at tick %u, paused (the game's own screens and tooltips; undone as it plays on)", tick);
            Input::ReleaseHeldButtons();   // (paused between the demo's press and release: no selection box to drag)
            LookBegun();
            return true;
        }

        // What of a look's input goes into the game: what opens, closes or turns the game's screens, to look at them
        // (not a crystal's lockdown, not a purchase in the store). A click on a button at the top that opens one (the
        // ship's screens, the store, the star map), on a tab, page or close button of an open one (the star map's
        // close buttons only: a beacon or sector clicked would jump, in the look); a key that opens one (FTL's controls
        // for them), Escape while one is open. What the demo had open as the look began stays open and the same (a
        // replayed store isn't the watcher's to close): its tabs and pages turn, nothing closes it. Not the rest: a
        // crew member's ability, a purchase or sale, a system's power, a weapon, the ship's crew, an event's choice,
        // the pause menu (its Main Menu, Restart). The release of what was held back is held back too. The mouse's
        // moves and the wheel (tooltips, scrolling) always go in.
        static bool g_lookButtonHeld = false;
        static std::vector<int> g_lookKeysHeld;

        // FTL's windows open now, a bit each (WindowBit).
        static uint32_t OpenWindows()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            uint32_t open = 0;
            for (size_t i = 0; gui && i < gui->focusWindows.size() && i < 32; ++i)
            {
                if (gui->focusWindows[i] && gui->focusWindows[i]->bOpen) open |= 1u << i;
            }
            return open;
        }

        // A window the demo had open (as the look began; before one, all of them are).
        static bool DemosWindow(CommandGui *gui, FocusWindow *window)
        {
            return window && window->bOpen && ((g_looking ? g_lookWindows : OpenWindows()) & WindowBit(gui, window));
        }

        static bool LookClick(int x, int y)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui) return false;
            auto in = [&](const Globals::Rect &r) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; };
            // (The web player's OPTIONS: their controls page whole, of the options themselves the volumes, the
            // hotkeys' choice and the close button.)
            if (WatchOptionsOpen())
            {
                OptionsScreen &options = gui->optionsBox;
                if (options.bCustomizeControls) return true;
                bool choice = options.choiceControls >= 0 && options.choiceControls < (int)options.choiceBoxes.size() &&
                              in(options.choiceBoxes[options.choiceControls]);
                return choice || in(options.closeButton.hitbox) || in(options.soundVolume.box) || in(options.soundVolume.marker) ||
                       in(options.musicVolume.box) || in(options.musicVolume.marker);
            }
            if (gui->choiceBox.bOpen || gui->menuBox.bOpen || gui->gameOverScreen.bOpen || gui->optionsBox.bOpen) return false;
            // (A sector's preview: its map, to look at and close, nothing else: its beacons aren't the demo's.)
            if (g_preview >= 0) return gui->starMap && gui->starMap->bOpen && (gui->starMap->closeButton.bHover || gui->starMap->closeSectorButton.bHover);
            for (TabbedWindow *tabs : {&gui->shipScreens, &gui->storeScreens})
            {
                if (!tabs->bOpen) continue;
                for (struct Button *button : tabs->buttons)
                {
                    if (button && in(button->hitbox)) return true;
                }
                if (in(tabs->doneButton.hitbox)) return !DemosWindow(gui, tabs);
                if (tabs == &gui->storeScreens && tabs->currentTab < tabs->windows.size() &&
                    tabs->windows[tabs->currentTab] != &gui->equipScreen)
                {
                    Store *store = (Store *)tabs->windows[tabs->currentTab];
                    if (in(store->page1.hitbox) || in(store->page2.hitbox)) return true;
                }
                return false;
            }
            // (The star map is to look at: its close buttons, not a beacon, a sector, JUMP, WAIT or the distress beacon.)
            StarMap *map = gui->starMap;
            if (map && map->bOpen) return !DemosWindow(gui, map) && (map->closeButton.bHover || map->closeSectorButton.bHover);
            return in(gui->upgradeButton.hitbox) || in(gui->storeButton.hitbox) || in(gui->ftlButton.hitbox);
        }

        static bool LookKey(int key)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui) return false;
            // (The web player's OPTIONS: Escape closes them; on their controls page every key, a hotkey's new one.)
            if (WatchOptionsOpen()) return key == 27 || gui->optionsBox.bCustomizeControls;
            if (g_preview >= 0) return key == 27;   // (a sector's preview: Escape closes its map, and the preview with it)
            // (With one of the demo's screens open, its keys would close it, or turn it into another.)
            for (FocusWindow *window : {(FocusWindow *)&gui->shipScreens, (FocusWindow *)&gui->storeScreens, (FocusWindow *)gui->starMap})
            {
                if (DemosWindow(gui, window)) return false;
            }
            if (key == 27) return gui->shipScreens.bOpen || gui->storeScreens.bOpen || (gui->starMap && gui->starMap->bOpen);
            for (const char *control : {"jump", "ship_info", "ship_inv", "ship_crew", "store", "info"})
            {
                // (The web player's look: the viewer's own hotkeys, LookBegun.)
                int hotkey = Web::ViewOnly() ? Input::PlayersHotkey(control) : (int)Settings::GetHotkey(control);
                if (hotkey && key == hotkey) return true;
            }
            return false;
        }

        bool LookAllows(bool key, bool down, bool left, int a, int b)
        {
            if (key)
            {
                auto held = std::find(g_lookKeysHeld.begin(), g_lookKeysHeld.end(), a);
                if (!down)
                {
                    if (held == g_lookKeysHeld.end()) return true;
                    g_lookKeysHeld.erase(held);
                    return false;
                }
                if (LookKey(a)) return true;
                if (held == g_lookKeysHeld.end()) g_lookKeysHeld.push_back(a);
                if (g_looking) Log("Player: the key %d held back from the look (not one that opens a screen)", a);
                return false;
            }
            if (!down)
            {
                bool held = g_lookButtonHeld;
                g_lookButtonHeld = false;
                return !held;
            }
            g_lookButtonHeld = !(left && LookClick(a, b));
            if (g_lookButtonHeld && g_looking) Log("Player: the click at %d,%d held back from the look (not on what opens a screen)", a, b);
            return !g_lookButtonHeld;
        }

        // A frame's end without a tick (paused, mostly): the look undone, or the keyframe a look asked for. Where the
        // ticks take and restore theirs, between ticks, outside any input's handling: a restore to it finds Rewind's
        // own state as at a tick's start.
        static void BeginRewind();
        static void ReturnToDemo();

        static void PrepareReturn();
        static void WatchOptionsTick();

        void PausedFrame()
        {
            if (g_prepareBack)
            {
                PrepareReturn();
                return;
            }
            if (g_watchOptions) WatchOptionsTick();   // (before the look's undo: what the viewer set taken first)
            if (g_lookUndo) UndoLook();
            if (g_leaveWanted && !g_lookUndo) Leave();   // (the look undone: on out of the demo)
            if (g_askLeaveWanted && !g_lookUndo) AskLeave();   // (or the question whether to)
            if (g_rewindWanted && !g_lookUndo)
            {
                g_rewindWanted = false;
                BeginRewind();
            }
            if (g_returnWanted)
            {
                g_returnWanted = false;
                ReturnToDemo();
            }
            // (A preview's map closed, by its CLOSE or Escape: the preview over.)
            if (g_preview >= 0 && g_looking && !g_lookUndo && g_previewWanted == NO_PREVIEW && !OpenStarMap()) g_previewWanted = PREVIEW_CLOSED;
            if (g_previewWanted != NO_PREVIEW && !g_lookUndo)
            {
                int wanted = g_previewWanted;
                g_previewWanted = NO_PREVIEW;
                Preview(wanted);
            }
            if (g_watchMenuWanted && !g_lookUndo)
            {
                g_watchMenuWanted = false;
                OpenWatchMenu();
            }
            if (g_shipScreensWanted && !g_lookUndo)
            {
                g_shipScreensWanted = false;
                OpenShipScreens();
            }
            if (!g_lookWanted) return;
            g_lookWanted = false;
            if (!g_watching || g_leaving || !g_paused || g_seek != Seek::None || !Memory::Keyframes()) return;
            Memory::TakeKeyframe(Input::RunTick(), true);
        }

        // The look over (playing on, a step): back to its keyframe before the next tick (UndoLook).
        static void EndLook()
        {
            if (!g_looking) return;
            g_looking = false;
            g_lookUndo = true;
        }

        // SKIP's target, in this order: where the store open in the demo closes, where the event box open is answered,
        // STILL_LEAD before the end of the pause the demo is in, or of its idle stretch, so that the moment it ends
        // shows; none if that isn't ahead.
        static uint32_t SkipTarget(Skippable *what)
        {
            uint32_t now = Input::RunTick();
            if (what) *what = Skippable::None;
            const struct
            {
                const std::vector<Stretch> *list;
                Skippable kind;
                uint32_t lead;
            } order[] = {{&g_stores, Skippable::Store, 0}, {&g_events, Skippable::Event, 0},
                         {&g_pauses, Skippable::Pause, Index::STILL_LEAD}, {&g_idle, Skippable::Idle, Index::STILL_LEAD}};
            for (const auto &o : order)
            {
                const Stretch *s = StretchAt(*o.list, now);
                if (!s) continue;
                uint32_t end = std::min(s->to, LastTick());
                uint32_t target = end > o.lead ? end - o.lead : 0;
                if (target <= now + 1) continue;
                if (what) *what = o.kind;
                return target;
            }
            return Input::NO_ACTION;
        }

        static bool CanSkip()
        {
            uint32_t target = SkipTarget();
            return g_watching && !g_leaving && g_seek == Seek::None && target != Input::NO_ACTION;
        }

        // SKIP: on past the store, the event box, the pause or the idle stretch, playing or paused (it stays so): a
        // seek ahead, and once there the log panel shows what was decided on the way (SeekLanded).
        static void Skip()
        {
            if (!CanSkip()) return;
            Skippable what = Skippable::None;
            uint32_t target = SkipTarget(&what);
            static const char *const NAMES[] = {"", "store", "event box", "pause", "idle stretch"};
            Log("Player: skipping the %s from tick %u to tick %u", NAMES[(int)what], Input::RunTick(), target);
            uint32_t from = Input::RunTick();
            SeekTo(target);
            g_skipFrom = from;
            g_skipTo = g_seekTarget;
        }

        // Out of step: the playback's state no longer matches the recording's (Input's state hashes). First the way
        // there is taken again, by itself, from a save of the demo:
        // - after a seek went to one of the demo's checkpoints, that load didn't give what the recording had (SeekTo's
        //   note): from the checkpoint before, through the doubtful one in line; a second time, from the demo's start;
        // - otherwise (played in line, or on from keyframes): once from the checkpoint before, loaded afresh, which
        //   leaves behind whatever this watch's own doings (a look, a REWIND, seeks) left in the game.
        // It goes to where the seek was going, or to where the demo was, and plays on from there.
        static bool SeekAgain()
        {
            if (g_playOnOutOfStep || g_seek == Seek::ToRun) return false;
            uint32_t at = Input::RunTick(), target = g_seek == Seek::Running ? g_seekTarget : at;
            if (g_preparing)
            {
                // The prepared pass: it stops here, and its keyframes go (the last of them may be past where the state
                // went wrong). The player is back where the pass left them, the run's start or the seek asked for
                // before it, and seeks go from the demo's saves, as without the pass.
                Log("Player: out of step at tick %u during the prepared pass: it stops, its keyframes go", at);
                g_preparing = g_prepareBack = g_prepared = false;
                g_preparedTo = 0;
                Input::ClearDesync();
                Memory::DropKeyframes();
                g_routeLoad = 0;
                g_forceBack = true;
                const uint32_t back = g_afterRun != Input::NO_ACTION ? g_afterRun : g_runStart;
                g_afterRun = Input::NO_ACTION;
                g_seek = Seek::None;   // (a seek of its own: its box's way from here)
                SeekTo(back);
                return true;
            }
            if (g_routeLoad != 0)
            {
                if (g_badCheckpoint != 0) g_checkpointsDoubtful = true;   // (a second one: the start, from now on)
                g_badCheckpoint = g_routeLoad;
                Log("Player: out of step at tick %u, %u ticks after the checkpoint at %u a seek loaded: its save doesn't hold all "
                    "the run had there; the seek goes again from %s", at, at - g_routeLoad, g_routeLoad,
                    g_checkpointsDoubtful ? "the start" : "the checkpoint before, through that one");
            }
            else
            {
                if (at == g_retriedAt || g_checkpointsDoubtful) return false;   // (again there, or from the start already)
                g_retriedAt = at;
                Log("Player: out of step at tick %u, played in line: it goes there again from the checkpoint before, loaded afresh", at);
            }
            const bool paused = g_paused;
            Input::ClearDesync();
            Memory::DropKeyframes();   // (all taken since that load)
            g_routeLoad = 0;
            g_forceBack = true;
            SeekTo(target);
            g_paused = paused;   // (as it was: playing on once it is there)
            return true;
        }

        // Where a watch's out-of-step report goes: Rewind's reports folder, a folder named by when it was written.
        static std::string ReportFolder(int64_t written)
        {
            time_t when = (time_t)written;
            char name[32] = "report";
            if (const tm *local = std::localtime(&when)) std::strftime(name, sizeof(name), "%Y-%m-%d_%H-%M-%S", local);
            return Profiles::Root() + "reports/" + name + "/";
        }

        // An out-of-step report for the developers, once a watch: report.txt (Rewind's build, the game's, the demo and
        // where it went out of step), a copy of the demo and of the log so far. The notice's REPORT shows the folder;
        // docs/usage.md says where to send it.
        static void WriteReport()
        {
            if (g_reported != 0) return;
            g_reported = (int64_t)std::time(nullptr);
            std::string folder = ReportFolder(g_reported);
            if (!Files::MakeFolder(folder))
            {
                Log("Player: no out-of-step report: %s can't be made (%lu)", folder.c_str(), Files::LastError());
                g_reported = -1;
                return;
            }
            std::string demo = g_demoPath.substr(g_demoPath.find_last_of("/\\") + 1);
            bool demoCopied = Files::CopyNew(g_demoPath, folder + demo);
            bool logCopied = Files::CopyNew("rewind_log.txt", folder + "rewind_log.txt");   // (the game folder's: Log)
            if (FILE *f = std::fopen((folder + "report.txt").c_str(), "w"))
            {
                std::fprintf(f, "FTL: Rewind went out of step while a demo was watched.\n"
                                "Please send this folder in (zipped), with a few words on what you did before: see \"Out of step\"\n"
                                "in FTL: Rewind's docs/usage.md.\n\n");
                std::fprintf(f, "rewind: %s (build %s)\n", VERSION, BUILD);
#ifdef _WIN32
                const char *const platform = "Windows";
#else
                const char *const platform = "Linux";
#endif
                std::fprintf(f, "game: FTL %s (%s)\n", REWIND_FTL_VERSION, platform);
                std::fprintf(f, "demo: %s%s\n", demo.c_str(), demoCopied ? "" : " (not copied)");
                std::fprintf(f, "out of step at: tick %u, the run's %s%s\n", g_outOfStepAt, Clock(RunTime(g_outOfStepAt)).c_str(),
                             g_seek == Seek::ToRun ? " (in the hangar, before the run)" : g_seek != Seek::None ? " (during a seek)" : "");
                std::fprintf(f, "keyframes: %s\n", Memory::Keyframes() ? "on" : "off");
                std::fprintf(f, "log: %s\n", logCopied ? "rewind_log.txt (up to here)" : "not copied");
                // (What the player is about to post, before they post it.)
                std::fprintf(f, "\nWhat this folder holds, should you want to look before you send it:\n"
                                "- this file;\n"
                                "- the demo that was watched, whole: the run, its player's name, comment and notes, and the\n"
                                "  progress (unlocked ships, achievements, scores) the run was played with. If it is someone\n"
                                "  else's demo, it is theirs;\n"
                                "- rewind_log.txt, this game's log since it started: what FTL: Rewind did, the names of your\n"
                                "  profiles and of the demos you opened, names, comments and notes you typed, and the run\n"
                                "  codes you entered (a tournament code's personal part is left out). Folders are written as\n"
                                "  <rewind>, <game> and <home>, without your user name.\n"
                                "No passwords, no Steam account, nothing from outside FTL: Rewind's folder and the game's.\n");
                std::fclose(f);
            }
            Log("Player: an out-of-step report is in %s", folder.c_str());
        }

        // Out of step and not put right by going there again (SeekAgain): the playback goes on, with a line where the
        // notes show and one in the log, and no question; a red notice says so while it lasts, REWIND waits, and a
        // report is written (WriteReport). What follows may differ from the run that was played (a shot
        // that missed, a click that lands elsewhere) until the demo's next save is loaded, in line or by a seek: every checkpoint
        // (two minutes apart) puts the game back as the recording had it (BackInStep), and the hashes are checked again.
        static void OutOfStep()
        {
            if (g_verifying)
            {
                // (Verifying: where it went out of step is the finding. No retry from a save: that would hide it.)
                g_outOfStepAt = Input::RunTick();
                g_playOnOutOfStep = true;
                if (!g_verifyOver)
                {
                    Verify::Problem(g_outOfStepAt, "out_of_step", "the game's state differs from the recording's state hash");
                    Verify::Ended(false);
                }
                return;
            }
            if (SeekAgain()) return;
            g_outOfStepAt = Input::RunTick();
            g_playOnOutOfStep = true;
            Log("Player: out of step at tick %u%s; the playback goes on (what it shows may differ from the run until the demo's next "
                "save is loaded)", g_outOfStepAt, g_seek == Seek::ToRun ? " (in the hangar, before the run)" : "");
            WriteReport();
            if (g_seek != Seek::ToRun) AddLogged("Out of step: this may differ from the run until its next checkpoint", GL_Color(1.f, 0.55f, 0.3f, 1.f));
        }

        // One of the demo's saves is loaded (a checkpoint or a Continue in line, or a seek's): the game is the
        // recording's again, whatever went out of step before.
        void BackInStep()
        {
            if (!g_watching || !g_playOnOutOfStep) return;
            g_playOnOutOfStep = false;
            Input::ClearDesync();
            Log("Player: a save of the demo is loaded at tick %u: back in step, checked again from here", Input::RunTick());
            if (g_seek == Seek::None) AddLogged("Back in step", GL_Color(1.f, 0.84f, 0.3f, 1.f));
        }

        // After each tick of the run: the log panel's lines and the notes whose moment came; at the demo's end, a stop
        // there (not the main menu).
        static void RunTicked()
        {
            uint32_t tick = Input::RunTick();
            while (g_runLogNext < g_runLog.size() && g_runLog[g_runLogNext].tick <= tick) NoteRunLog(g_runLog[g_runLogNext++]);
            while (g_noteNext < g_notes.size() && g_notes[g_noteNext].first <= tick)
            {
                g_noteShown = g_notes[g_noteNext++].second;
                g_noteSince = RealMs();
                g_noteFor = NOTE_MS;
                Log("Player: a note at tick %u: \"%s\"", tick, g_noteShown.c_str());
            }
            StopAtEnd(false);
        }

        // At the demo's last tick: stopped there, paused (played to it, or `sought` to it, maybe paused already).
        static void StopAtEnd(bool sought)
        {
            if (Input::RunTick() < LastTick() || (g_paused && !sought)) return;
            g_paused = true;
            ApplyRate();
            PauseSoundLoops();
            g_lookWanted = true;
            AddLogged(Web::ViewOnly() ? "The demo's end. Seek back to watch more" : "The demo's end. Seek back, or Esc to leave it", GL_Color(1.f, 0.84f, 0.3f, 1.f));
            Log("Player: at the demo's end, tick %u: stopped there", Input::RunTick());
        }

        // REWIND: the pause menu's ways out of the run, off while the player plays on (CommandGui::GetCommand's:
        // Restart 0, Quit 2, Main Menu 5, Hangar 6, Save and Quit 8).
        bool MenuCommandBlocked(int command) { return command == 0 || command == 2 || command == 5 || command == 6 || command == 8; }

        bool MenuBlocks(int x, int y)
        {
            CommandGui *gui = G_->GetCApp()->gui;
            if (!Rewound() || !gui || !gui->menuBox.bOpen) return false;
            const MenuScreen &menu = gui->menuBox;
            for (size_t i = 0; i < menu.buttons.size() && i < menu.commands.size(); ++i)
            {
                if (!menu.buttons[i] || !MenuCommandBlocked(menu.commands[i])) continue;
                const Globals::Rect &r = menu.buttons[i]->hitbox;
                if (x < r.x || x >= r.x + r.w || y < r.y || y >= r.y + r.h) continue;
                Log("Player: REWIND: the pause menu's \"%s\" is off while you play on (RETURN goes back)", menu.buttons[i]->label.data.c_str());
                return true;
            }
            return false;
        }

        void KeyUp(int key)
        {
            if (key == 305 || key == 306) g_ctrl = false;
        }

        void LostFocus() { g_ctrl = false; }   // (its key-up won't come)

        bool Key(int key)
        {
            if (key == 305 || key == 306) g_ctrl = true;   // (Ctrl, the right one or the left: a second on or back)
            if (g_watching && g_verifying)
            {
                // (Escape stops the check; nothing else reaches the demo.)
                if (key == 27 && !g_leaving && !g_verifyOver) Verify::Ended(true);
                return true;
            }
            if (!g_watching || g_leaving) return false;
            if (g_rewound)
            {
                // (The player plays: their keys are the game's, but Escape: RETURN's question.)
                if (key != 27) return false;
                AskReturn();
                return true;
            }
            if (WatchOptionsOpen()) return false;   // (the web player's OPTIONS take the keys: LookKey)
            if (g_ctrl && (key == 275 || key == 276))
            {
                Second(key == 275 ? 1 : -1);
                return true;
            }
            switch (key)
            {
            case 27:                                                     // Escape
                if (g_preparing)
                {
                    EndPrepare(true);   // (the prepared pass stops: back to the run's start)
                    return true;
                }
                if (g_watchMenu)
                {
                    CloseWatchMenu(false);   // (as CONTINUE WATCHING)
                    return true;
                }
                // (A screen the look opened: Escape closes it, as in FTL: LookKey.)
                if (g_looking && LookKey(27)) return false;
                // (The web player's page is the demo's, nothing to leave to: FTL's pause menu, for its options.)
                if (Web::ViewOnly()) AskScreen(true);
                else AskLeave();
                return true;
            case 13: case 271: StartRewind(); return true;                    // Enter (and the keypad's): REWIND
            case ' ': TogglePause(); return true;
            case '=': case '+': case 270: case 273: ChangeSpeed(1); return true;   // (270, 269: keypad; 273, 274: Up, Down)
            case '-': case 269: case 274: ChangeSpeed(-1); return true;
            case '.':
                if (!g_paused || Input::RunTick() >= LastTick()) return true;
                EndLook();
                Tick::Step();
                g_lookWanted = true;   // (the next look's keyframe, after the step)
                return true;
            case 276: Beacon(-1); return true;                           // Left
            case 275: Beacon(1); return true;                            // Right
            case 278: SeekTo(g_runStart); return true;                   // Home
            case 's': Skip(); return true;
            case 'h': ToggleRetract(); return true;
            case 'f': SetFullSensors(!g_fullSensors); return true;
            case 'm': SetFullMap(!g_fullMap); return true;
            case 'c': Clip(); return true;
            default: return false;
            }
        }

        // The run in the playback to the main menu, the way FTL's Main Menu command (5) takes it there: from the pause
        // menu, or from the game over screen, which CommandGui::GetCommand listens to instead while it is open. Asked
        // again every tick until the main menu is open (an open hangar is closed). True once it is.
        static bool ToMainMenu()
        {
            CApp *app = G_->GetCApp();
            if (app->menu.bOpen)
            {
                if (app->menu.shipBuilder.bOpen) app->menu.shipBuilder.Close();
                return true;
            }
            CommandGui *gui = app->world ? app->world->commandGui : nullptr;
            if (gui)
            {
                gui->menuBox.command = 5;
                gui->gameOverScreen.command = 5;
            }
            return false;
        }

        // The prepared pass's spacing at `tick`: the same over the whole demo, filling PREPARE_FILL of the keyframes'
        // budget by its end (the rest for looks and the like). A keyframe spanning n ticks holds about
        // PREPARE_FULL * n / (n + PREPARE_HALF) (measured on a recorded run of 25,000 ticks: 3.6 MB at 240 ticks, 6.2
        // at 600, 8.4 at 1,200, 10.1 at 2,400, 10.8 at 4,800: what changes in a while is mostly what changes at all),
        // so a demo of `length` ticks takes length * full / (n + half). The pass's own keyframes so far tell `full` for
        // this demo, once there are a few. rewind.cfg "prepare_every <ticks>": that spacing instead (measuring).
        static const double PREPARE_FILL = 0.85, PREPARE_FULL = 12.6 * 1048576.0, PREPARE_HALF = 600.0;
        static uint32_t PrepareSpacing(uint32_t tick)
        {
            static long fixed = -1;
            if (fixed < 0) fixed = std::max(0L, std::atol(Config("prepare_every").c_str()));
            if (fixed > 0) return (uint32_t)fixed;
            size_t bytes = 0, budget = 0;
            Memory::KeyframeUse(bytes, budget);
            const uint32_t last = LastTick(), length = last > g_runStart ? last - g_runStart : 0;
            if (!length || !budget) return KEYFRAME_TICKS;
            double full = PREPARE_FULL;
            const uint32_t done = tick > g_runStart ? tick - g_runStart : 0;
            if (g_prepareEvery && bytes && done >= 4 * g_prepareEvery) full = bytes * (g_prepareEvery + PREPARE_HALF) / done;
            const double n = length * full / (budget * PREPARE_FILL) - PREPARE_HALF;
            return (uint32_t)std::min<double>(std::max<double>(n, KEYFRAME_TICKS), std::max(length, KEYFRAME_TICKS));
        }

        static void BeginPrepare()
        {
            g_preparing = true;
            g_seek = Seek::Running;
            g_seekTarget = LastTick();
            g_seekFrom = Input::RunTick();
            g_seekStarted = RealMs();
            g_backPending = false;
            g_prepareNext = Input::RunTick();
            g_prepareEvery = 0;
            Tick::SetFast(true);
            Tick::SetHeadless(true);
            Log("Player: preparing the time line: the demo run through to tick %u (OPTIONS)", g_seekTarget);
        }

        // The pass over, at the demo's end or `stopped` where it has got to: back to the run's start, in a frame without
        // a tick (PrepareReturn), the seek's box still up meanwhile.
        static void EndPrepare(bool stopped)
        {
            if (!g_preparing) return;
            g_preparing = false;
            g_prepared = true;
            g_preparedTo = Input::RunTick();
            g_prepareBack = true;
            Tick::SetFast(false);
            Tick::SetRate(0.0);
            const double took = RealMs() - g_seekStarted;
            const uint32_t ran = Input::RunTick() > g_seekFrom ? Input::RunTick() - g_seekFrom : 0;
            Log("Player: the time line prepared %s tick %u (%u ticks in %.0f ms, %.0f a second; the last spacing %u ticks; %s)",
                stopped ? "as far as" : "to its end,", Input::RunTick(), ran, took, took > 0.0 ? ran * 1000.0 / took : 0.0,
                g_prepareEvery, Memory::KeyframeSummary().c_str());
        }

        // A seek: backwards first to the main menu, the demo started over; then on to the target, where drawing and
        // the speed come back.
        static void SeekAfterTick()
        {
            if (g_seek == Seek::ToRun)
            {
                // (A fragment's watch begins where its player took over: the demo's input before that, unseen too.)
                if ((G_->GetCApp()->menu.bOpen || Input::RunTick() < Input::PlaybackStartsAt()) && !Input::PlaybackEnded()) return;
                g_runStart = Input::RunTick();
                g_seek = Seek::None;
                Tick::SetFast(false);
                Tick::SetHeadless(false);
                ApplyRate();
                Log("Player: the run begins at tick %u, state %016llx (its start took %.0f ms, unseen)", g_runStart,
                    (unsigned long long)Hash::Now(), RealMs() - g_seekStarted);
                NotesFrom(g_runStart);
                RunLogFrom(g_runStart);
                if (g_verifying)
                {
                    // (On to the demo's end, in line: a seek with no target but the end, never from a save.)
                    g_seek = Seek::Running;
                    g_seekTarget = Input::NO_ACTION - 1;
                    g_seekFrom = Input::RunTick();
                    g_backPending = false;
                    Tick::SetFast(true);
                    Tick::SetHeadless(true);
                    if (Input::PlaybackEnded()) Verify::Ended(false);
                    return;
                }
                if (g_prepare && Memory::Keyframes() && LastTick() > g_runStart + KEYFRAME_TICKS)
                {
                    BeginPrepare();   // (a seek asked for already goes once it is back: g_afterRun)
                    return;
                }
                if (g_afterRun != Input::NO_ACTION) SeekTo(g_afterRun);
                g_afterRun = Input::NO_ACTION;
                return;
            }
            if (g_seek == Seek::Leaving)
            {
                // (Before the run is left: the mouse where the recording's was at the load the seek goes on from.)
                if (!G_->GetCApp()->menu.bOpen)
                {
                    Input::MouseAsRecorded(g_jumpTo);
                    // The ship's screens closed, FTL's own way: left open (the upgrades, some of them pending), they
                    // stay open through the load, which only closes the window around them (CarryOver::Restore), and
                    // the demo's first click after it lands in them. The recording never had them open at a load: a
                    // checkpoint waits for a moment without a window (Recorder), a run begins without one.
                    CommandGui *gui = G_->GetCApp()->gui;
                    if (gui && gui->shipScreens.bOpen) gui->shipScreens.Close();
                }
                if (!ToMainMenu()) return;
                // (The playback starts over from a save: the keyframes go. They are taken in order, and those further on
                // would keep new ones from being taken before them, REWIND's among them.)
                Memory::DropKeyframes();
                if (g_jumpTo >= 0) Input::RestartPlaybackAt((size_t)g_jumpTo);
                else Input::RestartPlayback();
                g_jumpTo = -1;
                g_routeLoad = g_routePending;   // (the checkpoint the state comes from now, 0: the start)
                Input::BeforeTick();
                g_seek = Seek::Running;
                g_seekFrom = Input::RunTick();
            }
            if (g_backPending || g_prepareBack) return;   // (back to a keyframe first; after the prepared pass, at the start)
            if (Input::RunTick() < g_seekTarget && !Input::PlaybackEnded()) return;
            if (g_verifying)
            {
                if (!g_verifyOver) Verify::Ended(false);
                return;
            }
            if (g_preparing)
            {
                EndPrepare(false);
                return;
            }
            g_seek = Seek::None;
            g_lookWanted = g_paused;   // (arrived paused: a look's keyframe ready)
            NotesFrom(Input::RunTick());
            // (After SKIP, the log panel's lines from where it began, shown now: what was bought and sold in the store,
            // the choice taken in the event's box. After any other seek, none of what came before.)
            bool skipped = g_skipTo != Input::NO_ACTION && g_seekTarget == g_skipTo && g_skipFrom <= Input::RunTick();
            RunLogFrom(skipped ? g_skipFrom : Input::RunTick());
            if (skipped)
            {
                std::string shown;
                while (g_runLogNext < g_runLog.size() && g_runLog[g_runLogNext].tick <= Input::RunTick())
                {
                    const Index::LogLine &line = g_runLog[g_runLogNext++];
                    unsigned before = g_loggedCount;
                    NoteRunLog(line);
                    if (g_loggedCount != before) shown += (shown.empty() ? "" : "; ") + g_logged.back().text;
                }
                Log("Player: skipped to tick %u; the log panel: %s", Input::RunTick(), shown.empty() ? "nothing new" : shown.c_str());
            }
            g_skipFrom = g_skipTo = Input::NO_ACTION;
            Tick::SetFast(false);
            Tick::SetHeadless(false);
            ApplyRate();
            double took = RealMs() - g_seekStarted;
            uint32_t ran = Input::RunTick() > g_seekFrom ? Input::RunTick() - g_seekFrom : 0;
            Log("Player: at tick %u, state %016llx (the seek took %.0f ms; %u ticks run, %.0f a second; %s)", Input::RunTick(),
                (unsigned long long)Hash::Now(), took, ran, took > 0.0 ? ran * 1000.0 / took : 0.0, Memory::Report().c_str());
            StopAtEnd(true);   // (sought to the demo's end: it stops there)
        }

        // What a keyframe's restore leaves as it is: the player's own state (its controls, the seek under way), not
        // the game's. A restore puts the game's memory and global variables back as they were, Rewind's among them;
        // these are only numbers, so they can be put back over them.
        struct Keep
        {
            bool watching, leaving, paused, playOnOutOfStep, retracted, muted, fullSensors, fullMap, sectorView, looking;
            bool rewindWanted;   // (REWIND pressed during a look: it would be lost with the look's undoing)
            bool leaveWanted, askingLeave, askLeaveWanted, ctrl, checkpointsDoubtful;
            int speed, pointerX, pointerY;
            Seek seek;
            uint32_t seekTarget, seekFrom, runStart, afterRun, outOfStepAt, lookTick, badCheckpoint, routeLoad, routePending;
            uint32_t skipFrom, skipTo;
            long jumpTo;
            double seekStarted, slidSince, noteSince, noteFor;
            bool prepare, preparing, prepared, prepareBack;
            uint32_t prepareNext, prepareEvery, preparedTo;
            int64_t reported;
            bool clipping;       // (a clip under way: a seek back, a look undone or RETURN don't end it)
            uint32_t clipFrom;
            bool clipAsking;     // (KEEP THE CLIP open: PutBack)
            ViewerOptions viewer;   // (put over the game's settings again: ApplyViewerOptions)
        };

        static Keep Kept()
        {
            if (g_watchOptions) TakeViewerOptions();   // (the web player's OPTIONS open in the look: what they set)
            return Keep{g_watching, g_leaving, g_paused, g_playOnOutOfStep, g_retracted, g_muted, g_fullSensors,
                        g_fullMap, g_sectorView, g_looking, g_rewindWanted, g_leaveWanted, g_askingLeave, g_askLeaveWanted, g_ctrl, g_checkpointsDoubtful, g_speed, g_pointerX,
                        g_pointerY, g_seek, g_seekTarget, g_seekFrom, g_runStart, g_afterRun, g_outOfStepAt, g_lookTick,
                        g_badCheckpoint, g_routeLoad, g_routePending, g_skipFrom, g_skipTo, g_jumpTo, g_seekStarted, g_slidSince, g_noteSince, g_noteFor,
                        g_prepare, g_preparing, g_prepared, g_prepareBack, g_prepareNext, g_prepareEvery, g_preparedTo, g_reported,
                        g_clipping, g_clipFrom, g_clipAsking, g_viewer};
        }

        static void ApplyViewerOptions();

        static void PutBack(const Keep &k)
        {
            g_watching = k.watching;
            g_leaving = k.leaving;
            g_paused = k.paused;
            g_leaveWanted = k.leaveWanted;
            // (Rewind's windows come back as the keyframe had them, the STOP WATCHING question too if it was open
            // then: the question as it was before the restore instead, asked again if it was open.)
            Windows::CloseNotice("STOP WATCHING");
            g_askingLeave = false;
            g_askLeaveWanted = k.askingLeave || k.askLeaveWanted;
            g_ctrl = k.ctrl;
            g_checkpointsDoubtful = k.checkpointsDoubtful;
            g_badCheckpoint = k.badCheckpoint;
            g_routeLoad = k.routeLoad;
            g_routePending = k.routePending;
            g_skipFrom = k.skipFrom;
            g_skipTo = k.skipTo;
            g_noteFor = k.noteFor;
            g_playOnOutOfStep = k.playOnOutOfStep;
            g_retracted = k.retracted;
            g_muted = k.muted;
            g_fullSensors = k.fullSensors;
            g_fullMap = k.fullMap;
            g_sectorView = k.sectorView;
            g_looking = k.looking;
            g_rewindWanted = k.rewindWanted;
            g_lookTick = k.lookTick;
            g_jumpTo = k.jumpTo;
            g_speed = k.speed;
            g_pointerX = k.pointerX;
            g_pointerY = k.pointerY;
            g_seek = k.seek;
            g_seekTarget = k.seekTarget;
            g_seekFrom = k.seekFrom;
            g_runStart = k.runStart;
            g_afterRun = k.afterRun;
            g_outOfStepAt = k.outOfStepAt;
            g_seekStarted = k.seekStarted;
            g_slidSince = k.slidSince;
            g_noteSince = k.noteSince;
            g_prepare = k.prepare;
            g_preparing = k.preparing;
            g_prepared = k.prepared;
            g_prepareBack = k.prepareBack;
            g_prepareNext = k.prepareNext;
            g_prepareEvery = k.prepareEvery;
            g_preparedTo = k.preparedTo;
            g_reported = k.reported;
            g_clipping = k.clipping;
            g_clipFrom = k.clipFrom;
            // (KEEP THE CLIP comes back with Rewind's windows as the keyframe had them: the look the paused demo took
            // while it was asked holds it open. Asked no more before the restore (KEEP, DISCARD or BACK answered it):
            // closed again, else the clip would be asked for, and kept, twice. Asked still but gone with the restore:
            // the clip goes on, for CLIP to end again.)
            g_clipAsking = k.clipAsking;
            if (!g_clipAsking && Windows::CloseNamed("keep clip"))   // (Browser's Fragment::Name for a clip)
                Log("Player: CLIP: the clip's question, answered before the restore, closed again");
            else if (g_clipAsking && !Windows::HasOpen("keep clip"))
            {
                g_clipAsking = false;
                Log("Player: CLIP: the clip's question gone with the restore: the clip goes on");
            }
            g_backPending = false;
            g_viewer = k.viewer;
            ApplyViewerOptions();
        }

        static void PrepareReturn()
        {
            g_prepareBack = false;
            Keep player = Kept();
            Tick::Keep tick = Tick::Kept();
            Sound::Keep sound = Sound::Kept();   // (BASS plays on: Sound::PutBack)
            double started = RealMs();
            bool back = Memory::GoTo(g_runStart);
            Sound::PutBack(sound);
            PutBack(player);
            Tick::PutBack(tick);
            if (!back || Input::RunTick() != g_runStart)
            {
                Log("Player: no keyframe at the run's start after the prepared pass; the demo starts over");
                SeekTo(g_runStart);
                return;
            }
            g_seek = Seek::None;
            if (Tick::Fast()) Tick::SetFast(false);   // (not again: a frame after it runs a tick, even paused)
            Tick::SetHeadless(false);
            ApplyRate();
            NotesFrom(g_runStart);
            RunLogFrom(g_runStart);
            Log("Player: back at the run's start, tick %u, state %016llx (%.0f ms; %s)", Input::RunTick(), (unsigned long long)Hash::Now(),
                RealMs() - started, Memory::Report().c_str());
            if (g_afterRun != Input::NO_ACTION) SeekTo(g_afterRun);
            g_afterRun = Input::NO_ACTION;
        }

        // The look undone: the game back at its keyframe, the player's controls as they are now. If the keyframe has
        // gone after all (keyframes stopped), the demo starts over to there, as a seek back without keyframes does.
        // The game back at the look's keyframe, Rewind's own state as it is now; false: the keyframe has gone.
        static bool LookKeyframe()
        {
            Keep player = Kept();
            Tick::Keep tick = Tick::Kept();
            Sound::Keep sound = Sound::Kept();   // (BASS plays on: Sound::PutBack)
            bool back = Memory::GoTo(g_lookTick);
            Sound::PutBack(sound);
            PutBack(player);
            Tick::PutBack(tick);
            return back;
        }

        static void UndoLook()
        {
            g_lookUndo = false;
            bool back = LookKeyframe();
            if (back && Input::RunTick() == g_lookTick)
            {
                Log("Player: the look around at tick %u undone", g_lookTick);
                return;
            }
            g_seekTarget = g_lookTick;
            g_seekFrom = Input::RunTick();
            g_seekStarted = RealMs();
            Tick::SetFast(true);
            Tick::SetHeadless(true);
            if (back)
            {
                g_seek = Seek::Running;
                Log("Player: the look around at tick %u undone from the keyframe at %u", g_lookTick, Input::RunTick());
                return;
            }
            Log("Player: the look around at tick %u has no keyframe to go back to; the demo starts over to there", g_lookTick);
            g_seek = Seek::Leaving;
            Input::SkipRest();
        }

        // A look begun here (the frame's end: PausedFrame) for what Rewind opens in it: a sector's preview, the pause
        // menu, the ship's screens. Its keyframe taken now if the tick has none; false: no look (keyframes off).
        static bool BeginLookHere(const char *what)
        {
            if (g_looking) return true;
            const uint32_t tick = Input::RunTick();
            if (Memory::Keyframes() && Memory::Position() != tick) Memory::TakeKeyframe(tick, true);
            if (!Memory::Keyframes() || Memory::Position() != tick)
            {
                Log("Player: not looking around for %s: no keyframe at tick %u", what, tick);
                return false;
            }
            g_lookWanted = false;   // (this one serves the look: none taken once the look has changed the game)
            g_looking = true;
            g_lookTick = tick;
            g_lookWindows = OpenWindows();
            Input::ReleaseHeldButtons();
            Log("Player: looking around at tick %u, paused (%s)", tick, what);
            LookBegun();
            return true;
        }

        // The pause menu (its button, true) or the ship's screens (SHIP), asked for: the demo paused first; the frame's
        // end opens them in a look (OpenWatchMenu, OpenShipScreens).
        static void AskScreen(bool menu)
        {
            if (g_rewound || g_verifying || g_leaving) return;
            // (Not while the ship jumps: FTL draws none of its windows then, they would be open unseen.)
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (gui && gui->shipComplete && gui->shipComplete->shipManager && gui->shipComplete->shipManager->bJumping)
            {
                Log("Player: not %s while the ship jumps, tick %u", menu ? "the pause menu" : "the ship's screens", Input::RunTick());
                return;
            }
            if (menu) g_watchMenuResume = !g_paused;
            if (!g_paused) TogglePause();
            (menu ? g_watchMenuWanted : g_shipScreensWanted) = true;
        }

        // FTL's box for the pause menu, for its first two buttons alone: FTL draws it from optionsUI/escape_main.png (162 x
        // 295, a slot for each of its seven buttons), stretched to the menu's width by a column in its middle
        // (MenuScreen::OnRender: x 0-81, 81-82 stretched, 82-162; CSurface::AddTexVertices takes x, y, w, h, u1, u2, v1,
        // v2). Here its rows down to the second slot's end (0-97) and its bottom edge after the last slot (282-295), in
        // the same columns. Another picture (a mod's): FTL's box left as it is.
        static void TwoButtonMenuBox(MenuScreen &menu)
        {
            GL_Texture *picture = menu.mainImage;
            if (!picture || picture->width_ != 162 || picture->height_ != 295)
            {
                Log("Player: the pause menu's picture isn't FTL's (%dx%d): its box left whole", picture ? picture->width_ : 0, picture ? picture->height_ : 0);
                return;
            }
            const float W = 162.f, H_ = 295.f, x = (float)menu.position.x, middle = std::max(0.f, (float)menu.menuWidth - 161.f);
            const float rows[2][2] = {{0.f, 97.f}, {282.f, 295.f}};
            std::vector<GL_TexVertex> vertices;
            float y = (float)menu.position.y;
            for (const auto &row : rows)
            {
                float h = row[1] - row[0], v1 = row[0] / H_, v2 = row[1] / H_;
                CSurface::AddTexVertices(&vertices, x, y, 81.f, h, 0.f, 81.f / W, v1, v2);
                CSurface::AddTexVertices(&vertices, x + 81.f, y, middle, h, 81.f / W, 82.f / W, v1, v2);
                CSurface::AddTexVertices(&vertices, x + 81.f + middle, y, 80.f, h, 82.f / W, 1.f, v1, v2);
                y += h;
            }
            if (menu.menuPrimitive) CSurface::GL_DestroyPrimitive(menu.menuPrimitive);
            menu.menuPrimitive = CSurface::GL_CreateMultiImagePrimitive(picture, &vertices, GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // FTL's pause menu, opened as its button opens it (CommandGui::LButtonDown: MenuScreen::Open), its buttons then
        // CONTINUE WATCHING and MAIN MENU only (in FTL's first two slots, where Open put them), its box cut to them
        // (TwoButtonMenuBox). The others stay as Open made them, undone with the look. In the web player the second
        // is OPTIONS: MAIN MENU's button, in its slot, with the label and the command (3) of FTL's Options.
        static void OpenWatchMenu()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !g_watching || g_leaving || g_rewound || !g_paused || g_seek != Seek::None || gui->menuBox.bOpen) return;
            if (!BeginLookHere("the pause menu")) return;
            MenuScreen &menu = gui->menuBox;
            // (The demo's windows closed first, in the look: FTL draws only the first open one of its windows (the
            // star map before the menu), so the menu would be open unseen. They are the demo's again with the look's
            // undo.)
            for (FocusWindow *window : gui->focusWindows)
            {
                if (window && window->bOpen && window != &menu && window != &gui->optionsBox) window->bOpen = false;
            }
            menu.Open();
            const bool web = Web::ViewOnly();
            TextButton *resume = nullptr, *mainMenu = nullptr, *options = nullptr;   // (CommandGui::GetCommand's 4, 5, 3)
            for (size_t i = 0; i < menu.buttons.size() && i < menu.commands.size(); ++i)
            {
                if (!menu.buttons[i]) continue;
                if (menu.commands[i] == 4) resume = menu.buttons[i];
                else if (menu.commands[i] == 5) mainMenu = menu.buttons[i];
                else if (menu.commands[i] == 3) options = menu.buttons[i];
            }
            // (Open keeps the menu's lists of buttons: opened again in the same look, after the web player's OPTIONS
            // closed, they are the two this made, the second already OPTIONS.)
            TextButton *second = mainMenu ? mainMenu : web ? options : nullptr;
            if (!resume || !second || (web && !options))
            {
                // (The web player's: no way out of the demo, so not FTL's menu as it is.)
                Log("Player: the pause menu has no %s (%u buttons): %s", web ? "Continue, Main Menu or Options" : "Main Menu or Continue",
                    (unsigned)menu.buttons.size(), web ? "closed" : "left as it is");
                if (web) CloseWatchMenu(false);
                else g_watchMenu = true;
                return;
            }
            // (In the case FTL's own labels have: its Continue's.)
            std::string text = resume->label.GetText();
            bool upper = std::none_of(text.begin(), text.end(), [](char c) { return c >= 'a' && c <= 'z'; });
            menu.buttons = std::vector<TextButton *>{resume, second};
            menu.commands = std::vector<int>{4, web ? 3 : 5};
            resume->label.data = upper ? "CONTINUE WATCHING" : "Continue Watching";
            resume->label.isLiteral = true;
            if (web && second != options) second->label = options->label;
            menu.OnLanguageChange();
            TwoButtonMenuBox(menu);
            if (web)
            {
                // (Nor the ship's achievements, which aren't the viewer's: MenuScreen::OnRender draws their box, its
                // label and each of them whatever there is, from what Open and OnLanguageChange made, undone with the
                // look.)
                menu.shipAchievements.clear();
                menu.selectedAch = -1;
                if (menu.achBoxPrimitive) CSurface::GL_DestroyPrimitive(menu.achBoxPrimitive);
                menu.achBoxPrimitive = nullptr;
                menu.achLabel.clear();
            }
            g_watchMenu = true;
            Log("Player: the pause menu opened while watching, tick %u (Continue Watching, %s)", Input::RunTick(), web ? "Options" : "Main Menu");
        }

        // A click while that menu is open: on MAIN MENU or CONTINUE WATCHING (CloseWatchMenu), on OPTIONS
        // (OpenWatchOptions); anywhere else, nothing.
        static void OpenWatchOptions();
        static bool WatchMenuClick(int x, int y)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !gui->menuBox.bOpen) return false;
            const MenuScreen &menu = gui->menuBox;
            for (size_t i = 0; i < menu.buttons.size() && i < menu.commands.size(); ++i)
            {
                if (!menu.buttons[i] || !HudButtonAt(menu.buttons[i]->hitbox, x, y)) continue;
                if (menu.commands[i] == 5) CloseWatchMenu(true);
                else if (menu.commands[i] == 4) CloseWatchMenu(false);
                else if (menu.commands[i] == 3) OpenWatchOptions();
                return true;
            }
            return false;
        }

        // ---- The web player's OPTIONS
        // FTL's options screen, opened as FTL's pause menu opens it (OptionsScreen::Open, not the main menu's: no
        // profile to wipe), in the menu's look. The game takes the viewer's input there (LookClick, LookKey): the
        // sound's and the music's volume, the hotkeys (their page whole), the close button; the other options are
        // shown off (WatchOptionsTick): the window's (fullscreen, vsync, the frame limit) are the page's, the language
        // and the dialog keys the recording's, and the rest would only last as long as the look. What the viewer set
        // stays for the watch (TakeViewerOptions, ApplyViewerOptions); settings.ini gets none of it (SaveSettings is
        // off while a demo plays).
        static bool WatchOptionsOpen()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return g_watchOptions && gui && gui->optionsBox.bOpen;
        }

        static void WatchOptionsTick();

        static void OpenWatchOptions()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !g_watchMenu || !g_looking || gui->optionsBox.bOpen) return;
            // (As FTL opens them for the pause menu's Options: MenuScreen::GetCommand closes the menu as it takes the
            // command, CommandGui::GetCommand then opens them. Closed, the menu opens again: WatchOptionsTick.)
            gui->menuBox.Close();
            g_watchMenu = false;
            gui->optionsBox.Open(false);
            gui->optionsBox.OnInit();
            if (!gui->optionsBox.bOpen) return;
            g_watchOptions = true;
            WatchOptionsTick();
            Log("Player: the options opened while watching, tick %u (the volumes and the viewer's own hotkeys)", Input::RunTick());
        }

        // Each frame while they are open (paused: PausedFrame), and as they open: the options that are off greyed out
        // (FTL's choice type 1, as an event's choice that can't be taken: no click reaches them, LookClick), what the
        // viewer set taken (for a restore that comes before the next frame's), and once FTL's close button or Escape
        // has closed them, back to the menu, which is still open.
        static void WatchOptionsTick()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !(g_looking || g_lookUndo)) return;   // (the look as it is until its undo)
            OptionsScreen &options = gui->optionsBox;
            TakeViewerOptions();
            if (!options.bOpen)
            {
                g_watchOptions = false;
                Log("Player: the options closed while watching, tick %u (sound %d, music %d)", Input::RunTick(), g_viewer.sound, g_viewer.music);
                if (g_looking) OpenWatchMenu();   // (the menu again, in the same look)
                return;
            }
            for (int i = 0; i < (int)options.choices.size(); ++i)
            {
                if (i != options.choiceControls) options.choices[i].type = 1;
            }
        }

        // What the viewer has set in the open options: the volumes as FTL's settings and its sound control have them,
        // the hotkeys as the look has them in force (the viewer's own: LookBegun).
        static void TakeViewerOptions()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            SettingValues *settings = G_->GetSettings();
            SoundControl *sound = G_->GetSoundControl();
            if (!gui || !settings || !(g_looking || g_lookUndo)) return;
            g_viewer.set = true;
            g_viewer.sound = settings->sound;
            g_viewer.music = settings->music;
            g_viewer.soundVolume = sound ? sound->GetSoundVolume() : 0.f;
            g_viewer.musicVolume = sound ? sound->GetMusicVolume() : 0.f;
            g_viewer.hotkeys = g_lookHotkeys && Input::GameHotkeys(g_viewer.keys);
        }

        // After a restore (PutBack): what the viewer set, over the keyframe's settings again. BASS's volumes are as the
        // viewer set them (a restore doesn't reach BASS), FTL's sound control's record of them is set again with
        // them; the hotkeys go into the viewer's own (FTL's in force are the recording's, outside a look).
        static void ApplyViewerOptions()
        {
            if (!g_viewer.set) return;
            SettingValues *settings = G_->GetSettings();
            SoundControl *sound = G_->GetSoundControl();
            if (!settings) return;
            settings->sound = g_viewer.sound;
            settings->music = g_viewer.music;
            if (sound && sound->GetSoundVolume() != g_viewer.soundVolume) sound->SetSoundVolume(g_viewer.soundVolume);
            if (sound && sound->GetMusicVolume() != g_viewer.musicVolume) sound->SetMusicVolume(g_viewer.musicVolume);
            if (g_viewer.hotkeys) Input::SetPlayersHotkeys(g_viewer.keys);
        }

        // The menu closed with the look: MAIN MENU leaves the demo (as STOP WATCHING does, once the look is undone:
        // PausedFrame); CONTINUE WATCHING (and Escape) plays on if the demo played as the menu opened.
        static void CloseWatchMenu(bool leave)
        {
            g_watchMenu = false;
            Log("Player: the pause menu's %s, tick %u", leave ? "Main Menu: out of the demo" : "Continue Watching", Input::RunTick());
            if (leave)
            {
                EndLook();
                // (A clip under way: asked first, as Escape asks, once the look is undone.)
                if (g_clipping) g_askLeaveWanted = true;
                else g_leaveWanted = true;
                return;
            }
            if (g_watchMenuResume && g_paused) TogglePause();   // (it undoes the look first)
            else EndLook();
        }

        // SHIP while FTL has it off (or the demo plays): the ship's screens opened as SHIP opens them
        // (CommandGui::LButtonDown: shipScreens' TabbedWindow::Open), in a look: to look at, nothing bought (LookClick).
        static void OpenShipScreens()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !g_watching || g_leaving || g_rewound || !g_paused || g_seek != Seek::None || gui->shipScreens.bOpen) return;
            if (!BeginLookHere("the ship's screens")) return;
            gui->shipScreens.Open();
            Log("Player: the ship's screens opened while watching, tick %u%s", Input::RunTick(),
                gui->upgradeButton.bActive ? "" : " (the demo's SHIP was off)");
        }

        // A sector's preview: its beacon map as the run would find it (a sector it never entered, too), asked for by a
        // click on it on the sector map, and BACK TO SECTOR n. The demo pauses; the frame's end makes it (Preview).
        static void AskPreview(int what)
        {
            if (g_rewound || g_verifying || g_leaving) return;
            if (!g_paused) TogglePause();
            g_previewWanted = what;
        }

        // The sector's number and name, as the sector map has it.
        static std::string SectorLabel(StarMap *map, int index)
        {
            if (!map || index < 0 || index >= (int)map->sectors.size() || !map->sectors[index]) return std::string();
            return "sector " + std::to_string(map->sectors[index]->level + 1) + " (" + map->sectors[index]->description.name.GetText() + ")";
        }

        // In a look (one begun for it, if there is none), from the look's keyframe, the demo's state: the sector's
        // beacon map made as FTL makes it on arrival (Seeds::PreviewSector) and the star map open on it. The demo's
        // own sector: its beacon map, no preview. Back: the keyframe again and the demo's beacon map, open; the
        // preview's map closed: the keyframe again. The look's input can't jump, buy or choose (LookClick), and
        // playing on or a seek undoes the look and the preview with it.
        static void Preview(int what)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            StarMap *map = gui ? gui->starMap : nullptr;
            if (!g_watching || g_leaving || g_rewound || !g_paused || g_seek != Seek::None || !map) return;
            if (what < 0 && g_preview < 0) return;
            if (!Memory::Keyframes())
            {
                Log("Player: no preview of a sector: keyframes are off");
                return;
            }
            const uint32_t tick = Input::RunTick();
            if (!g_looking)
            {
                if (!BeginLookHere("a sector's preview")) return;
            }
            else if (g_preview >= 0)
            {
                // (On the stack: the restore takes back the heap a string's letters are in.)
                char left[128];
                snprintf(left, sizeof(left), "%s", SectorLabel(map, g_preview).c_str());
                uint32_t windows = g_lookWindows;
                if (!LookKeyframe() || Input::RunTick() != g_lookTick)
                {
                    EndLook();   // (UndoLook finds its way back)
                    return;
                }
                g_lookWindows = windows;
                Log("Player: the preview of %s left (%s)", left,
                    what == PREVIEW_BACK ? "back to the demo's sector" : what == PREVIEW_CLOSED ? "its map closed" : "another sector");
            }
            if (what == PREVIEW_CLOSED) return;
            g_sectorView = false;
            int home = (int)(std::find(map->sectors.begin(), map->sectors.end(), map->currentSector) - map->sectors.begin());
            if (what >= 0 && what != home)
            {
                if (!Seeds::PreviewSector(map, what))
                {
                    Log("Player: no preview of %s: no map was made", SectorLabel(map, what).c_str());
                    EndLook();
                    return;
                }
                g_preview = what;
                g_previewHome = home;
                Log("Player: %s previewed at tick %u, from %s", SectorLabel(map, what).c_str(), tick, SectorLabel(map, home).c_str());
            }
            if (!map->bOpen) map->Open();
        }

        // The demo watched's player: its META player (empty when it has none: a demo whose name was skipped, or one being
        // recorded still).
        static std::string DemoPlayer()
        {
            std::vector<Demo::Chunk> start;
            std::string error;
            if (!Demo::ReadStart(g_demoPath, start, error)) return std::string();
            for (const Demo::Chunk &chunk : start)
            {
                std::vector<std::pair<std::string, std::string>> pairs;
                if (chunk.tag != "META" || !Demo::ParsePairs(chunk.data, pairs)) continue;
                for (const auto &p : pairs)
                {
                    if (p.first == "player") return p.second;
                }
            }
            return std::string();
        }

        // A fragment's META from the demo watched: its ship, ship's name, difficulty, Advanced Edition and seed, and its
        // file's name; the demo's own start and seed (its META start and seed: fragment_of_start, fragment_of_seed), which
        // name it exactly where its file's name may have changed (a site matches a fragment with its demo by them); then
        // the player's name, the title (META name) and the comment given.
        static std::vector<std::pair<std::string, std::string>> FragmentMeta(const std::string &player, const std::string &title,
                                                                             const std::string &comment)
        {
            std::vector<std::pair<std::string, std::string>> meta;
            std::string ofStart, ofSeed;
            std::vector<Demo::Chunk> start;
            std::string error;
            if (Demo::ReadStart(g_demoPath, start, error))
            {
                for (const Demo::Chunk &chunk : start)
                {
                    std::vector<std::pair<std::string, std::string>> pairs;
                    if (chunk.tag != "META" || !Demo::ParsePairs(chunk.data, pairs)) continue;
                    for (const auto &p : pairs)
                    {
                        if (p.first == "ship" || p.first == "ship_name" || p.first == "difficulty" || p.first == "advanced_edition" ||
                            p.first == "run_seed" || p.first == "run_seed_picked")
                            meta.push_back(p);
                        else if (p.first == "start") ofStart = p.second;
                        else if (p.first == "seed") ofSeed = p.second;
                    }
                }
            }
            meta.emplace_back("fragment_of", g_demoPath.substr(g_demoPath.find_last_of("/\\") + 1));
            if (!ofStart.empty()) meta.emplace_back("fragment_of_start", ofStart);
            if (!ofSeed.empty()) meta.emplace_back("fragment_of_seed", ofSeed);
            if (!player.empty()) meta.emplace_back("player", player);
            if (!title.empty()) meta.emplace_back("name", title);
            if (!comment.empty()) meta.emplace_back("comment", comment);
            return meta;
        }

        // Where a fragment's journal goes (its file is named for its META when written): the profile's fragments folder.
        static std::string FragmentJournal(const char *kind)
        {
            char name[64];
            std::time_t now = std::time(nullptr);
            std::strftime(name, sizeof(name), "-%Y-%m-%d-%H%M%S.dem", std::localtime(&now));
            std::string folder = Profiles::FragmentsFolder();
            Files::MakeFolder(folder);
            return folder + kind + name;
        }

        // The fragment: a demo of its own in the profile's fragments folder, named as Input::DemoFileName names it (when
        // it was kept, the ship, "fragment" and its title); its META has the player's name, title and comment given, where
        // it branched from (the demo, the run's time there) and the demo's ship and difficulty, and the sector and score
        // as the play left them, for the browser.
        static void KeepFragment(const std::string &player, const std::string &title, const std::string &comment)
        {
            std::vector<std::pair<std::string, std::string>> meta = FragmentMeta(player, title, comment);
            meta.emplace_back("fragment_time", std::to_string(RunTime(g_rewindTick)));
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (gui && gui->starMap) meta.emplace_back("sector", std::to_string(gui->starMap->worldLevel + 1));
            meta.emplace_back("score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            Input::WriteFragment(FragmentJournal("fragment"), meta);
        }

        // The clip kept: a fragment (META clip 1) of the demo's ticks `from` to `to`, its watch beginning at `from`
        // (fragment_time: the run's time there), with the sector and score at its end: the game's, where the demo is
        // paused at the clip's end (in step); the sector only, from the time line, where it isn't.
        static void KeepClip(uint32_t from, uint32_t to, const std::string &player, const std::string &title, const std::string &comment)
        {
            std::vector<std::pair<std::string, std::string>> meta = FragmentMeta(player, title, comment);
            meta.emplace_back("fragment_time", std::to_string(RunTime(from)));
            meta.emplace_back("clip", "1");
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (Input::RunTick() == to && !g_playOnOutOfStep && gui && gui->starMap)
            {
                meta.emplace_back("sector", std::to_string(gui->starMap->worldLevel + 1));
                meta.emplace_back("score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            }
            else if (SectorAt(to) > 0) meta.emplace_back("sector", std::to_string(SectorAt(to)));
            bool written = Input::WriteClip(FragmentJournal("clip"), meta, from, to, g_notes);
            AddLogged(written ? "CLIP: the clip is kept: in DEMOS, under FRAGMENTS" : "CLIP: the clip couldn't be written (the log says why)", ClipText());
        }

        // Back to the branch: its keyframe, the demo there paused (Input's own state as it was then: not taken over).
        static void ReturnToDemo()
        {
            if (!g_rewound) return;
            Keep player = Kept();
            Tick::Keep tick = Tick::Kept();
            Sound::Keep sound = Sound::Kept();   // (BASS plays on: Sound::PutBack)
            bool back = Memory::GoTo(g_rewindTick);
            Sound::PutBack(sound);
            PutBack(player);
            Tick::PutBack(tick);
            g_rewound = false;
            g_paused = true;
            ApplyRate();
            if (back)
            {
                NotesFrom(Input::RunTick());
                RunLogFrom(Input::RunTick());
                AddLogged("Back in the demo, paused where you took over", GL_Color(1.f, 0.84f, 0.3f, 1.f));
                Log("Player: RETURN: back to the demo at tick %u, state %016llx, paused", Input::RunTick(), (unsigned long long)Hash::Now());
                return;
            }
            Log("Player: RETURN: the branch's keyframe is gone; the demo is left");
            Leave();
        }

        bool BeforeTick()
        {
            if (!g_watching || g_verifying) return true;   // (verifying: no keyframe, no look)
            if (g_lookUndo)
            {
                UndoLook();
                return true;
            }
            if (g_backPending)
            {
                g_backPending = false;
                uint32_t from = Input::RunTick();
                Keep player = Kept();
                Tick::Keep tick = Tick::Kept();
                // (The loops playing now pause; after the restore, the keyframe's silent ones start again and the later ones stop.)
                Sound::Keep sound = Sound::Kept();   // (BASS plays on: Sound::PutBack)
                bool back = Memory::GoTo(g_seekTarget);
                Sound::PutBack(sound);
                PutBack(player);
                Tick::PutBack(tick);
                if (back)
                {
                    g_seekFrom = Input::RunTick();
                    Log("Player: %s at the keyframe at tick %u, on to %u", Input::RunTick() > from ? "ahead" : "back", Input::RunTick(), g_seekTarget);
                    // (At the keyframe's own tick, the seek is there: before that tick, as a seek lands. It doesn't run.)
                    return Input::RunTick() < g_seekTarget;
                }
                // (No keyframe after all: as without them, the demo starts over.)
                Log("Player: no keyframe to go back to; the demo starts over");
                g_seek = Seek::Leaving;
                Input::SkipRest();
                return true;
            }
            uint32_t tick = Input::RunTick();
            if (g_prepareBack) return true;   // (the prepared pass over: a tick may still run before it is back at the start)
            if (g_preparing)
            {
                // (The prepared pass: at its own spacing, to the end. None in a frozen idle stretch.)
                if (tick >= g_runStart && (tick == g_runStart || tick >= g_prepareNext) && !Input::Frozen())
                {
                    Memory::TakeKeyframe(tick);
                    const bool first = !g_prepareEvery;
                    g_prepareEvery = PrepareSpacing(tick);
                    g_prepareNext = tick + g_prepareEvery;
                    if (first) Log("Player: the prepared pass takes a keyframe every %u ticks to begin with", g_prepareEvery);
                    Memory::Prepare(g_prepareEvery);
                }
                return true;
            }
            // (Far from where it goes, a seek on keeps only a few on its way, eight or so: thinning would merge most of
            // them again, and each costs a copy of what changed; near it, as when playing. rewind.cfg "seek_keyframes
            // dense": one every 5 * KEYFRAME_TICKS on the way.)
            uint32_t every = KEYFRAME_TICKS;
            if (g_seek == Seek::Running && g_seekTarget > tick + 10 * KEYFRAME_TICKS)
            {
                static int dense = -1;
                if (dense < 0) dense = Config("seek_keyframes") == "dense" ? 1 : 0;
                uint32_t way = g_seekTarget > g_seekFrom ? g_seekTarget - g_seekFrom : 0;
                every = dense ? 5 * KEYFRAME_TICKS : std::max<uint32_t>(5, way / 8 / KEYFRAME_TICKS) * KEYFRAME_TICKS;
            }
            // (None in a frozen idle stretch: nothing changes there, the keyframe before it serves the whole of it. At a
            // keyframe's tick ahead, Memory checks the play is its: the position moves on to it.)
            if (g_seek != Seek::ToRun && !g_leaving && !g_rewound && tick >= g_runStart &&
                (tick == g_runStart || tick % every == 0 || tick == Memory::NextAhead()) && !Input::Frozen())
                Memory::TakeKeyframe(tick);
            return true;
        }

        void AfterTick()
        {
            if (!g_watching) return;
            struct SoundAfter
            {
                ~SoundAfter() { UpdateSound(); }   // (whichever way this returns: a seek begun or ended, the playback over)
            } soundAfter;
            if (g_rewound)
            {
                CommandGui *gui = G_->GetCApp()->gui;
                if (gui && gui->gameOverScreen.bOpen && !g_asking) AskReturn();   // (the play's end: back to the demo)
                return;
            }
            if (Input::Desynced() && !g_playOnOutOfStep) OutOfStep();
            if (g_askLeaveWanted && !g_looking && !g_lookUndo && g_seek == Seek::None) AskLeave();   // (PutBack's)
            if (g_seek != Seek::None)
            {
                SeekAfterTick();
                return;
            }
            if (!g_leaving)
            {
                // (At its end the demo stays there, stopped; the player leaves it.)
                if (!Input::PlaybackEnded()) RunTicked();
                return;
            }
            CApp *app = G_->GetCApp();
            Tick::SetRate(1.0);   // (even paused: the way out takes ticks)
            if (!ToMainMenu()) return;
            Input::StopPlayback();
            Sound::StopLoops();   // (the run's fire, breaches, ...: FTL's main menu doesn't stop them)
            app->menu.Open();   // the player's main menu: its Continue as their own save has it
            g_watching = false;
            Log("Player: the playback is over; back in the main menu; %s", Memory::KeyframeSummary().c_str());
            Memory::DropKeyframes();
            if (g_verifying)
            {
                g_verifying = g_verifyOver = false;
                Verify::AfterLeft();
            }
        }
    }
}

// Looking around a paused demo, FTL's cursor is the watching player's: drawn plain, as the demo's player had nothing
// armed (the demo's hacking or weapon aim would turn the watcher's pointer into theirs). Only while it is drawn; the
// demo's state stays as it is.
struct PlainCursor
{
    MouseControl *mouse = nullptr;
    int aiming = 0, teleporting = 0, mindControlling = 0, hacking = 0;
    bool selling = false;

    explicit PlainCursor(MouseControl *m)
    {
        if (!Rewind::Player::Looking()) return;
        mouse = m;
        aiming = m->aiming_required;
        teleporting = m->iTeleporting;
        mindControlling = m->iMindControlling;
        hacking = m->iHacking;
        selling = m->bSellingStuff;
        m->aiming_required = m->iTeleporting = m->iMindControlling = m->iHacking = 0;
        m->bSellingStuff = false;
    }

    ~PlainCursor()
    {
        if (!mouse) return;
        mouse->aiming_required = aiming;
        mouse->iTeleporting = teleporting;
        mouse->iMindControlling = mindControlling;
        mouse->iHacking = hacking;
        mouse->bSellingStuff = selling;
    }
};

HOOK_METHOD_PRIORITY(MouseControl, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MouseControl::OnRender -> Begin (RewindPlayer.cpp)\n")
    Rewind::Player::Render();
    Rewind::Windows::Render();
    // (While one of Rewind's windows is open, FTL's cursor doesn't see the mouse move: the window draws FTL's pointer.)
    if (Rewind::Windows::IsOpen()) Rewind::Windows::RenderPointer(validPointer);
    else
    {

        Rewind::Player::RenderTimer();
        Rewind::Cycle::Render();
        // (FTL's cursor, the recorded mouse: not over a seek's box; looking around, not while the pointer is on Rewind's
        // controls, where the watching player's dot is theirs.)
        if (!Rewind::Player::SeekScreen() && !Rewind::Player::HideGameCursor())
        {
            PlainCursor plain(this);
            super();
        }
    }
    Rewind::Player::RenderPointer();
}

// While a demo is watched, its sounds go quiet where its game runs unseen (a seek, a cut where it stands still):
// one-shot sounds aren't started at all (no channel, as with FTL's sound off: nothing in the game depends on one, no
// random number is drawn for a sound, and none of them is left to sound once the game shows again), the loops paused,
// as FTL's own pause pauses them (SoundControl::OnLoop's argument is for that alone). In a seek, all of FTL's sound and
// its music are silent besides (Player's UpdateSound); in a cut the music plays on.
HOOK_METHOD_PRIORITY(SoundControl, PlaySoundMix, -9000, (const std::string &soundName, float volume, bool loop) -> int)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::PlaySoundMix -> Begin (RewindPlayer.cpp)\n")
    if (!loop && Rewind::Player::Quiet()) return 0;
    return super(soundName, volume, loop);
}

// While the run is saved and loaded again in place (its demo's start, a checkpoint; recorded or played), the music
// plays on: the main menu's own and the load's new playlist would start it over every two minutes.
HOOK_METHOD_PRIORITY(SoundControl, StartPlaylist, -9000, (std::vector<std::string> &playlist) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::StartPlaylist -> Begin (RewindPlayer.cpp)\n")
    bool kept = Rewind::Recorder::Reloading() || Rewind::Input::Reloading();
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play && !Rewind::Player::Quiet())
    {
        Rewind::Log("Player: the music: a playlist of %u, first %s%s", (unsigned)playlist.size(),
                    playlist.empty() ? "none" : playlist[0].c_str(), kept ? " (kept from starting: a load in place)" : "");
    }
    if (kept) return;
    super(playlist);
}

HOOK_METHOD_PRIORITY(SoundControl, StopPlaylist, -9000, (int fadeOut) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::StopPlaylist -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Recorder::Reloading() || Rewind::Input::Reloading()) return;
    super(fadeOut);
}

HOOK_METHOD_PRIORITY(SoundControl, OnLoop, -9000, (bool gamePaused) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::OnLoop -> Begin (RewindPlayer.cpp)\n")
    super(gamePaused || Rewind::Player::Quiet());
}

// While a seek runs, its box in place of the game (Player::SeekScreen): of the run (CommandGui::RenderStatic draws the
// world, the ships, FTL's controls and windows), of the main menu and the hangar (MainMenu::OnRender; outside the
// browser's hook, whose items don't show either). The game runs on unseen; Tick draws a frame ten times a second
// meanwhile.
// Full sensors, for the rooms: what the sensors don't see FTL blacks out in the tick (ShipManager::CheckVision sets
// each room's bBlackedOut), so while drawing no room of either ship is, and each is as it was after.
struct FullSensorsRooms
{
    std::vector<std::pair<Room *, bool>> rooms;

    FullSensorsRooms()
    {
        if (!Rewind::Player::FullSensors()) return;
        for (int id = 0; id < 2; ++id)
        {
            ShipManager *ship = G_->GetShipManager(id);
            if (!ship) continue;
            for (Room *room : ship->ship.vRoomList)
            {
                rooms.emplace_back(room, room->bBlackedOut);
                room->bBlackedOut = false;
            }
        }
    }

    ~FullSensorsRooms()
    {
        for (const auto &room : rooms) room.first->bBlackedOut = room.second;
    }
};

HOOK_METHOD_PRIORITY(CommandGui, RenderStatic, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CommandGui::RenderStatic -> Begin (RewindPlayer.cpp)\n")
    if (!Rewind::Player::SeekScreen())
    {
        FullSensorsRooms rooms;
        super();
        return;
    }
    Rewind::Player::RenderSeekScreen();
}

HOOK_METHOD_PRIORITY(CombatControl, RenderTarget, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CombatControl::RenderTarget -> Begin (RewindPlayer.cpp)\n")
    super();
    Rewind::Player::RenderSensors();   // (the sensors' buttons in its header, drawn with it: dimmed with it under a window)
}

HOOK_METHOD_PRIORITY(MainMenu, OnRender, -9100, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MainMenu::OnRender -> Begin (RewindPlayer.cpp)\n")
    if (!Rewind::Player::SeekScreen())
    {
        super();
        return;
    }
    Rewind::Player::RenderSeekScreen();
}

// REWIND, and the demo player's controls while one of FTL's windows has them behind it, with FTL's own controls at the
// top: CommandGui::RenderStatic draws its jump button among them, before any window, and dims all of them while one
// is open (a colour tint): Rewind's are dimmed with them.
HOOK_METHOD_PRIORITY(FTLButton, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> FTLButton::OnRender -> Begin (RewindPlayer.cpp)\n")
    super();
    Rewind::Player::RenderWithHud();
}

// While the player plays on from a demo (REWIND), the pause menu's ways out of the run are off: the play counts for
// nothing, and RETURN goes back to the demo (Save and Quit or Main Menu from there would break the playback). Drawn
// grey here; Input keeps their clicks from the game (Player::MenuBlocks).
HOOK_METHOD_PRIORITY(MenuScreen, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MenuScreen::OnRender -> Begin (RewindPlayer.cpp)\n")
    std::vector<std::pair<GenericButton *, bool>> off;
    for (size_t i = 0; Rewind::Player::Rewound() && i < buttons.size() && i < commands.size(); ++i)
    {
        if (!buttons[i] || !Rewind::Player::MenuCommandBlocked(commands[i])) continue;
        off.emplace_back(buttons[i], buttons[i]->bActive);
        buttons[i]->bActive = false;
    }
    super();
    for (const auto &button : off) button.first->bActive = button.second;
}

// Full sensors (the player's controls): while drawing, the player's ship's sensors provide whatever it asks them for
// (the enemy's interior and crew, its weapons' charge, the systems' power). The game's logic asks outside drawing, and
// gets its own answers.
HOOK_METHOD_PRIORITY(ShipManager, DoSensorsProvide, -9000, (int vision) -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipManager::DoSensorsProvide -> Begin (RewindPlayer.cpp)\n")
    if (iShipId == 0 && Rewind::Player::FullSensors() && Rewind::Tick::InRender()) return true;
    return super(vision);
}

// While a demo is watched, its controls run across the screen under the enemy window, which ends just above them.
// FTL draws the window from one picture (combatUI/box_hostiles2.png) at combatControl.position + boxPosition, and its
// mask (box_hostiles_mask.png) into the stencil, inside which the enemy ship is drawn after.
// While DrawHostileBox runs, each of the two is drawn in two parts instead (ResourceControl::RenderImage below): the
// picture down to just above the controls, then its bottom edge (HOSTILE_EDGE rows: the frame's line and its glow)
// right under that; what lies between is left out, of the stencil too, so the ship inside ends there as well. Drawn
// in parts with GL_BlitImagePartial, the same with OpenGL and Direct3D. Not the flagship's window, whose system boxes
// sit along the controls' row: the controls go behind that window (Player::Render). Drawing only: nothing of the game's changes.
static const int HOSTILE_EDGE = 60;   // the picture's last rows: its cut corners (from 59 rows above its end) and
                                      // its frame's bottom line (18 rows above its end)

struct HostileCut
{
    GL_Texture *picture = nullptr, *mask = nullptr;
    int keep = 0;                      // the rows drawn as they are, from the top
};
static HostileCut g_hostileCut;

HOOK_METHOD_PRIORITY(CombatControl, DrawHostileBox, -9000, (GL_Color color, int stencilBit) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CombatControl::DrawHostileBox -> Begin (RewindPlayer.cpp)\n")
    GL_Texture *picture = Rewind::Player::Watching() && !Rewind::Player::Rewound() && !boss_visual
                              ? G_->GetResources()->GetImageId("combatUI/box_hostiles2.png") : nullptr;
    int top = position.y + boxPosition.y;
    // The edge's frame line 7 px above the controls (their top: BarTop), its glow under them.
    int edgeAt = (int)Rewind::Player::BarTop() - 7 - (HOSTILE_EDGE - 18);
    if (!picture || picture->height_ <= HOSTILE_EDGE || top + picture->height_ - HOSTILE_EDGE <= edgeAt || edgeAt <= top)
    {
        super(color, stencilBit);
        return;
    }
    g_hostileCut.picture = picture;
    g_hostileCut.mask = G_->GetResources()->GetImageId("combatUI/box_hostiles_mask.png");
    g_hostileCut.keep = edgeAt - top;
    super(color, stencilBit);
    g_hostileCut = HostileCut();
}

HOOK_METHOD_PRIORITY(ResourceControl, RenderImage, -9000, (GL_Texture *tex, int x, int y, int rotation, GL_Color color, float opacity, bool mirror) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ResourceControl::RenderImage -> Begin (RewindPlayer.cpp)\n")
    if (!tex || rotation != 0 || (tex != g_hostileCut.picture && tex != g_hostileCut.mask) || tex->height_ <= g_hostileCut.keep + HOSTILE_EDGE)
    {
        super(tex, x, y, rotation, color, opacity, mirror);
        return;
    }
    float w = (float)tex->width_, h = (float)tex->height_, keep = (float)g_hostileCut.keep, edge = (float)HOSTILE_EDGE;
    CSurface::GL_BlitImagePartial(tex, (float)x, (float)y, w, keep, 0.f, 1.f, 0.f, keep / h, opacity, color, mirror);
    CSurface::GL_BlitImagePartial(tex, (float)x, (float)y + keep, w, edge, 0.f, 1.f, (h - edge) / h, 1.f, opacity, color, mirror);
}

// The star map as the watching player chose it (the map's buttons, Player::RenderMapButtons), drawn only: everything
// is as it was after. Full information: as if the map were revealed (FTL's way to show the ships and dangers at
// beacons not visited) and every beacon known (their stores, distress signals, quests); the sector map drawn in the
// beacon map's place (its sectors' boxes and their offset, which drawing it sets, as they were). Then the map's
// buttons, over it.
HOOK_METHOD_PRIORITY(StarMap, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::OnRender -> Begin (RewindPlayer.cpp)\n")
    bool full = Rewind::Player::FullMap(), sectors = Rewind::Player::SectorView() && !bChoosingNewSector;
    bool revealed = bMapRevealed;
    std::vector<char> known;
    std::vector<Globals::Rect> boxes;
    Point offset = sectorMapOffset;
    if (full)
    {
        bMapRevealed = true;
        for (Location *loc : locations)
        {
            known.push_back(loc && loc->known);
            if (loc) loc->known = true;
        }
    }
    if (sectors)
    {
        boxes = sectorHitBoxes;
        bChoosingNewSector = true;
    }
    super();
    if (full)
    {
        bMapRevealed = revealed;
        for (size_t i = 0; i < locations.size() && i < known.size(); ++i)
        {
            if (locations[i]) locations[i]->known = known[i] != 0;
        }
    }
    if (sectors)
    {
        bChoosingNewSector = false;
        sectorHitBoxes = boxes;
        sectorMapOffset = offset;
    }
    if (full && !sectors && !bChoosingNewSector) Rewind::Player::RenderHazards(this);
    Rewind::Player::RenderMapButtons(this);
}

// Full information: a beacon's line under the pointer says all FTL knows of it (its danger, as on a map revealed).
// Only the text: the map's state is as it was after.
HOOK_METHOD_PRIORITY(StarMap, GetLocationText, -9000, (const Location *loc) -> std::string)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::GetLocationText -> Begin (RewindPlayer.cpp)\n")
    if (!loc || !Rewind::Player::FullMap()) return super(loc);
    Location *at = const_cast<Location *>(loc);
    bool revealed = bMapRevealed, known = at->known;
    bMapRevealed = true;
    at->known = true;
    std::string text = super(loc);
    bMapRevealed = revealed;
    at->known = known;
    return text;
}

// Full information: the sector under the pointer by its name, where FTL says "Unidentified ... Sector" of all but the
// next ones.
HOOK_METHOD_PRIORITY(StarMap, GetPotentialSectorChoiceName, -9000, () -> std::string)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::GetPotentialSectorChoiceName -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::FullMap() && potentialSectorChoice >= 0 && potentialSectorChoice < (int)sectors.size() &&
        sectors[potentialSectorChoice])
        return sectors[potentialSectorChoice]->description.name.GetText();
    return super();
}
