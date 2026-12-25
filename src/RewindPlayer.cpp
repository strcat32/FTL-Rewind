#include "Global.h"
#include "Rewind.h"

#include <cctype>
#include <cstring>
#include <algorithm>
#include <map>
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
//   . and ,      one tick on, one tick back, while paused
//   Right, Left  a step on, a step back (OPTIONS' step: a second by default; 1 or 10 frames, 2 or 5 s); held down,
//                on and on until let go
//   Ctrl+Left, Ctrl+Right  the previous or the next beacon; Home: the start
//   Escape       leave the demo (asked first)
//   S            skip the store or the event box open in the demo, its pause, or its idle stretch
//   F            the player's view or full sensors
//   M            the star map's full information
//   O            the rooms' oxygen numbers
//   T            the run's timer (OPTIONS' run_timer for this demo)
//   H           the controls slid away or back (the handle stays); B: the player bar hidden whole, or back
//   Enter        REWIND: play on from here yourself (Escape, or the REWIND button again: back to the demo)
//   C            CLIP: a clip of the demo begins here; again, it ends here and is kept (named) as a fragment
// and the controls above the weapons, in FTL's look, across the screen (the enemy window ends above them while a demo
// is watched): the previous beacon, play or pause, the next beacon, a step back and on, the speed, SKIP, and the time line,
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
        // The speed the run was played at (OPTIONS' recorded_speed): its changes by tick, from the log's speed lines, which
        // say it since 0.72 (Index::AddSpeed). With the option on, one speed counts, the one chosen last: the run's own
        // ("=", its button beside the speed button; so a demo begins), the speed button's (g_speed, 1x too), or that of a
        // speed key switched on (TOGGLE: Speed's). A speed key held (HOLD) goes before them all while it is down.
        static bool g_recordedSpeed = false;
        static bool g_asRun = true;                 // ("=": the run's own, not the speed button's)
        static std::vector<std::pair<uint32_t, double>> g_speeds;
        static bool g_speedsUnsaid = false;         // (the speed keys were used, at speeds its log doesn't say)
        static double g_rateSet = 1.0;              // the speed last set (ApplyRate)
        static std::vector<Index::Mark> g_marks;    // the demo's time line

        enum class Seek { None, Leaving, Running, ToRun };   // (ToRun: through the hangar, to the run's beginning)
        static Seek g_seek = Seek::None;
        static uint32_t g_seekTarget = 0;
        static uint32_t g_seekFrom = 0;                 // where the seek's way began (its box's progress)
        static double g_seekStarted = 0.0;
        enum { SILENT_EFFECTS = 1, SILENT_MUSIC = 2 };
        static int g_muted = 0;                         // what of the game is silenced, for a seek or a load in place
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
        // The demo's own sector map while a preview is shown: Seeds::PreviewSector moves the ship to the sector
        // previewed (the map's sector and world level, the sectors visited and reachable from it), kept here as they
        // were before it and swapped in while the sector map is drawn (SwapPreviewHome), so the ship stays where the
        // demo is. (Numbers only: the restore that ends the preview takes them back with the rest.)
        static const int HOME_SECTORS = 64;
        static int g_homeSectorCount = 0, g_homeWorldLevel = 0;
        static Sector *g_homeSector = nullptr;
        static bool g_homeVisited[HOME_SECTORS], g_homeReachable[HOME_SECTORS];
        // FTL's shake of its controls this frame (CommandGui::RenderStatic draws them moved by it): the outlines over
        // SHIP and the FTL drive's button move with them.
        static float g_shakeX = 0.f, g_shakeY = 0.f;
        static bool g_paleLinksDue = false;             // (full information: every beacon's lines, before FTL's first)
        // FTL's pause menu while watching (a look's: the run's difficulty and seed to see), with CONTINUE WATCHING,
        // OPTIONS (Rewind's for watching), FTL OPTIONS (FTL's own; SOUND AND KEYS in the web player) and MAIN MENU (out of the
        // demo; not in the web player: its page is the demo's, nothing to leave to) only: asked for by its button or Escape (at the
        // frame's end), open, and whether the demo played as it was asked for (CONTINUE WATCHING plays on then). The
        // ship's screens asked for by SHIP.
        static bool g_watchMenuWanted = false, g_watchMenu = false, g_watchMenuResume = false;
        static bool g_shipScreensWanted = false;
        static bool g_mapWanted = false;                // (the star map asked for by JUMP, paused: the frame's end opens it)
        // FTL OPTIONS, opened in that look: FTL's options screen, for whatever is the viewer's own there (OwnChoice, the
        // volumes); its other options off (WatchOptionsTick).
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
            bool volumes;                     // (the viewer set them)
            bool hotkeys;
            Input::HotkeyKeys keys;
            Input::OwnLook look;              // the others that are the viewer's own (the client's: OwnChoice)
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
        // Skipping the pauses (OPTIONS' "skip_pauses", off unless switched on, as the demo opened): the game stands still
        // while paused, so the demo played on past each pause it comes to is the run as if every order had been given
        // without one. A pause the demo comes to while playing is skipped (AutoSkip), without the seek's box unless it
        // takes a while (QuietSkip); one the viewer went into themselves (a seek, -1S, a seek stopped) is shown.
        static bool g_skipPauses = false;
        // And the rest OPTIONS can skip on their own (off unless switched on): the idle stretches (no key, click or move
        // for QUIET_TICKS: g_quiet, from then to the next input, and no hit on a ship for as long: g_hits), the event
        // boxes (g_events) and the store (g_stores) and the ship's screens (no markers: played on until the demo closes
        // them, g_skipShut).
        static bool g_skipIdle = false, g_skipEvents = false, g_skipScreens = false, g_skipJumps = false;
        static const uint32_t QUIET_TICKS = 5 * 60;
        static std::vector<Stretch> g_quiet;
        // A player without input isn't a game standing still: the weapons fire on their own (autofire, the enemy's),
        // asteroids and hazards strike. A hit on either ship (its hull, a system, a shield layer, a crew member's
        // health) ends an idle stretch: it is idle again QUIET_TICKS after the last one, and the skip lands HIT_LEAD
        // before the next one, the shots on their way. The hits as the play goes through the demo, tick after tick from
        // the run's start (the prepared pass: all of it), as stretches (hits less than HIT_GAP apart in one): up to
        // `to`, where the ticks stop following one another (a seek's load further on: known from `from` there, anew).
        // Kept across restores (Keep). Beyond `to` an idle stretch is played through by a seek in line, which stops at
        // a hit: known then, the skip goes back to land as where the hits are known (SeekAfterTick).
        static const uint32_t HIT_LEAD = 2 * 60, HIT_GAP = QUIET_TICKS + HIT_LEAD;
        static const uint32_t MIN_IDLE_SKIP = 5 * 60;   // (the least an idle stretch's skip leaves out: AutoSkip)
        // (And the least a skip to just before a decision leaves out: one made that soon plays from where the demo is,
        // a little more than its lead, rather than after a cut of a few frames.)
        static const uint32_t MIN_AHEAD_SKIP = 30;
        struct Hits
        {
            static const int MAX = 2048;
            Stretch list[MAX];
            int count;
            uint32_t to;
            uint32_t from;
        };
        static Hits g_hits = {};
        // What the last tick left of the ships (a global: a restore puts it back with the game it was taken from).
        struct Harm
        {
            uint32_t tick;
            const void *ship[2];
            int hull[2], systems[2], shields[2];
            float crew[2];
        };
        static Harm g_harm = {};
        static bool g_hitNow = false;                   // (a hit in the tick just run)
        static uint32_t g_lastHit = Input::NO_ACTION;   // (the last one the play went through)
        static bool g_skipToHit = false;                // (the idle skip under way, beyond the hits known: stops at one)
        static bool g_skipShut = false;                 // (the skip under way ends where the demo's ship's screens close)
        static bool g_skipMenu = false;                 // (... where the demo's own pause menu closes: idle time)
        static bool g_skipChained = false;              // (AutoSkip called as a skip of its own lands: SeekAfterTick)
        static bool g_skipOpen = false;                 // (a pause's skip: ... or where the demo opens its ship's screens, shown)
        static bool g_skipJump = false;                 // (... where the demo's ship has jumped: its animation over)
        static int g_jumpOver = 0;                      // (ticks since that animation ended: a jump plays it twice, away and in)
        static const int JUMP_OVER = 4;                 // (... ticks it stays over, past the one between the two)
        static bool g_menuKept = false;                 // (the viewer's seek landed in the demo's pause menu, or stopped there)
        static bool g_skipInLine = false;               // (the seek AutoSkip asks for next goes in line, to stop there)
        static bool g_screensKept = false;              // (the ship's screens open where the viewer paused or sought: shown)
        static bool g_jumpKept = false;                 // (the ship jumping where the viewer paused: shown)
        static const char *g_autoSkipWhat = "pause";    // (what the skip under way skips, for its box)
        static bool g_autoSkipAhead = false;            // (... on to just before a decision of the player's: fast forward)
        // The demo's decisions, for the fast forward and every skip of OPTIONS: the ticks of its log's choices, purchases,
        // sales, upgrades, crew and items gained or lost, dismissals, and of its jumps (the click on the map's beacon:
        // FindVisits), in order. No skip passes one unseen: it lands the lead before it, so that it shows.
        static std::vector<uint32_t> g_decisions;
        static const uint32_t DECISION_LEAD = 60;
        // How the fast forward goes (OPTIONS' drop-down lists, as the demo opened or changed while watching): ff_speed
        // "skip" (g_ffWhole: a seek straight to the decision, nothing of the player's play before it shown: ff_lead
        // greyed in OPTIONS), "1" (the default, "at 1x speed": a seek to ff_lead before it, which then plays at the
        // viewer's speed: g_ffSpeed 0) or the demo played at that speed (2, 4, 8, 16 times), the game in sight, to
        // ff_lead before it; ff_lead, how much of the player's own play before each decision is shown at the viewer's
        // speed (0.5 to 10 seconds, at most: a decision sooner shows from where the stretch began; DECISION_LEAD unless
        // set), or "all" (g_ffAll, "Everything": at a speed, the whole stretch at it, decisions and all, nothing
        // skipped; OPTIONS doesn't offer it with 1x, which would be no fast forward at all).
        static double g_ffSpeed = 0.0;
        static bool g_ffWhole = false;
        static uint32_t g_ffLead = DECISION_LEAD;
        static bool g_ffAll = false;
        // A fast forward at a speed under way: until that tick (NO_ACTION: none), or until the demo's ship's screens
        // close (g_ffScreens), or until its ship's jump is over (g_ffJump: g_jumpOver ticks without its animation).
        // What it goes through: g_autoSkipWhat, g_autoSkipAhead (to just before a decision).
        static uint32_t g_ffUntil = Input::NO_ACTION;
        static bool g_ffScreens = false;
        static bool g_ffJump = false;

        // ff_speed's and ff_lead's values (their settings' text: anything else is the default).
        static double FastForwardSpeed(const std::string &value)
        {
            for (double speed : {2.0, 4.0, 8.0, 16.0})
            {
                if (value == std::to_string((int)speed)) return speed;
            }
            return 0.0;
        }

        static uint32_t FastForwardLead(const std::string &value)
        {
            g_ffAll = value == "all";
            if (value == "0.5") return 30;
            for (uint32_t seconds : {1u, 2u, 3u, 5u, 10u})
            {
                if (value == std::to_string(seconds)) return seconds * 60;
            }
            return DECISION_LEAD;
        }

        static std::string LeadText(uint32_t ticks)
        {
            return g_ffAll ? std::string("all") : ticks == 30 ? std::string("0.5") : std::to_string(ticks / 60);
        }

        // "Everything" in force: the stretches AutoSkip comes to played whole at the fast forward's speed.
        static bool FastForwardAll() { return g_ffAll && g_ffSpeed > 0.0 && !g_ffWhole; }

        // The play shown before each decision the fast forward goes to: where ff_speed skips at once, only the moment
        // before it (the click's ring on its way: WHOLE_LEAD).
        static const uint32_t WHOLE_LEAD = 6;
        static uint32_t DecisionLead() { return g_ffWhole ? WHOLE_LEAD : g_ffLead; }
        // The demo's windows set aside while the viewer's ship's screens or star map are open over them (an event's
        // box, the store: SetAside), in the look; back when the viewer's are closed. (Numbers only: a restore puts them
        // back with the rest, the look's undo empties them.)
        static FocusWindow *g_setAside[8];
        static int g_setAsideCount = 0;
        static bool g_autoSkip = false;                 // (the seek under way is such a skip)
        // (Where the viewer paused or a seek of theirs landed: a stretch around it is shown, not skipped.)
        static uint32_t g_pauseKept = Input::NO_ACTION;
        // The player bar hidden whole (OPTIONS' hide_bar, B while watching): no controls, no handle, the keys alone.
        static bool g_barHidden = false;
        static bool g_pauseFrame = true;                // the frame around the paused demo (OPTIONS' pause_frame)
        static const double QUIET_SKIP_MS = 1000.0;

        // REWIND (it counts for nothing): paused, the watching player takes the game over where
        // it is and plays on (Input::TakeOver: the demo's input stops, theirs is kept, the playback's sandbox stays);
        // RETURN asks whether to keep that play as a fragment (a demo of its own, from the demo's last checkpoint), then
        // goes back to the keyframe taken at the branch: the demo there, paused, as it was.
        static bool g_rewound = false;
        static bool g_rewindWanted = false;             // (between ticks: PausedFrame, once a look is undone)
        static bool g_playPaused = false;               // ... and its play begins with FTL's pause (AskPlay)
        static bool g_toPlay = false;                   // a link to play on from a moment: on the way there (HoldForPlay)
        static bool g_askingPlay = false;               // ... and there: PLAY FROM HERE open, not answered yet (AskPlay)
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
        // ... and on a long seek's way (FTL never saves in a fight, so a seek into a long one runs all of it): the next
        // seek to anywhere on that way starts close to its target. (Eight on the way up to 0.721: a copy took 50 ms when
        // that was chosen, it takes 3 now.)
        static const uint32_t SEEK_KEYFRAME_TICKS = 600;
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
        // The prepared pass (OPTIONS' "prepare_demos", off unless switched on; rewind.cfg "prepare_demos on|off" goes
        // before it, QuickSeeks): as the run begins, the demo is run through to its end, fast and unseen, a keyframe every
        // so often (PrepareSpacing), then back to the run's start through them, where watching begins: every seek after
        // it goes from a keyframe. Escape, a click or Space stops it where it has got to, back to the start with what it
        // kept; a seek asked for takes over from it.
        static bool g_prepare = false;                  // the option, as the demo opened
        static bool g_preparing = false;                // the pass under way (a seek to the demo's end)
        static bool g_prepared = false;                 // it ran, or ran some way: seeks keep to the keyframes
        static bool g_prepareBack = false;              // its end: back to the run's start, in a frame without a tick
        static bool g_prepareAgain = false;             // the pass begins anew once the seek under way is at the run's start (AgainFromSave)
        static uint32_t g_prepareNext = 0;              // the tick of its next keyframe
        static uint32_t g_prepareEvery = 0;             // (the spacing it took last)
        static uint32_t g_preparedTo = 0;               // how far it got (a stopped pass: not to the end)
        // (The furthest tick the pass has run to: its bar doesn't go back where it goes over a stretch again, SeekAgain.)
        static uint32_t g_prepareFurthest = 0;
        static uint32_t g_prepareResume = Input::NO_ACTION;   // (the pass on from its keyframe there, between ticks: AgainFromSave)
        // Ahead of a pause: once the viewer has paused and done nothing for AHEAD_STILL ms, the demo runs on from there,
        // unseen, a keyframe every SEEK_KEYFRAME_TICKS: a seek to anywhere it went starts close to its target. (FTL never
        // saves in a fight: into the middle of a long one, a seek has nothing else to start from.) The game is set aside
        // for it, the viewer's look and windows with it (Memory::SetAside), and comes back exactly as it was as soon as
        // they do anything: their input waits for that (Input's HoldBack). The window keeps its picture meanwhile, and the
        // music plays on (the sound hooks below). It runs for AHEAD_MS at most, no further than AHEAD_TICKS from the
        // pause, and goes on from the newest keyframe when the viewer is still again. rewind.cfg "prepare_ahead off": never.
        struct AheadPass
        {
            bool on;             // it runs
            bool over;           // ... and is over: the game comes back before the next frame's ticks (AheadFrame)
            bool off;            // no more in this watch (the demo goes out of step ahead)
            bool drop;           // (so its keyframes are of no use)
            bool did;            // done for this pause, until the viewer does something
            uint32_t from;       // the pause's tick
            uint32_t stillTick;  // the tick paused at, and since when the viewer has done nothing there
            double still;
            double started;
            uint32_t seekTo;     // a seek asked for meanwhile (NO_ACTION: none)
            uint64_t state;      // the game's state at the pause, which it must be in again
            const char *why;     // why it is over, for the log
        };
        static AheadPass g_ahead = {};
        static const double AHEAD_STILL = 1000.0, AHEAD_MS = 60000.0;
        static const uint32_t AHEAD_TICKS = 40 * 60 * Tick::RATE, AHEAD_LEAST = 2 * SEEK_KEYFRAME_TICKS;   // (less left to run: none)

        static void StopAhead(const char *why)
        {
            if (!g_ahead.on || g_ahead.over) return;
            g_ahead.over = true;
            g_ahead.why = why;
            Tick::SetFast(false);
            Tick::SetRate(0.0);
        }

        // Verifying (Verify): the demo run through from the start to its end in line, unseen, as one seek; nothing of
        // the watching player's reaches it but Escape, which stops it.
        static bool g_verifying = false;
        static bool g_verifyOver = false;               // (its result is in: the playback is being left)

        static uint32_t g_outOfStepAt = 0;              // where Input's state hashes saw the playback go out of step
        static bool g_playOnOutOfStep = false;          // out of step, not put right by going there again: it plays on
        // A demo watched under other rules than its own (the browser's WATCH ANYWAY, after its warning): it goes out
        // of step wherever the rules differ, and the viewer knows. So no notice, no report, and no going there again
        // (a seek that went again from the checkpoint before, then from the start, for every checkpoint it loaded:
        // nothing can put such a playback right). Each of the demo's saves puts it back as the run was, as always.
        static bool g_otherRules = false, g_otherRulesNext = false, g_otherRulesSaid = false;
        // OPTIONS' out_of_step_notice: the red notice while out of step (off: the log's line alone says so).
        static bool g_stepNotice = true;
        // The seek under way is one that goes again (SeekAgain, AgainFromSave): its screen says why it began anew.
        static bool g_wentAgain = false;

        void OtherRules() { g_otherRulesNext = true; }
        static uint32_t g_outOfStepClosed = Input::NO_ACTION;   // the out-of-step stretch (where it began) whose notice the
                                                        // viewer closed: not shown again while that stretch lasts
        static int64_t g_reported = 0;                  // this watch's out-of-step report: when it was written (its folder's
                                                        // name); 0 none, -1 it couldn't be written

        // The demo's notes (the ticks their boxes opened): each shown for a while when its moment comes.
        static std::vector<std::pair<uint32_t, std::string>> g_notes;
        static size_t g_noteNext = 0;                   // the next one to come
        static std::string g_noteShown;
        static double g_noteSince = -1e9;
        static double g_noteFor = 0.0;                  // how long it shows (NoteTime)
        static const double NOTE_MS = 6000.0, NOTE_WRITTEN_MS = 9000.0;   // at least: a demo's; one just written
        // (A long note longer, as long as it takes to read it: 60 ms a letter.)
        static double NoteTime(const std::string &text, double least) { return std::max(least, 1500.0 + 60.0 * (double)text.size()); }

        // The log panel: what the run did, as it plays (the demo's annotation log: event choices, the store, equipment
        // and crew gained and lost, upgrades, the notes), and, an option, its keys, clicks and wheel: a console at the
        // bottom left, the last lines, each for a while, fading at the end.
        struct Logged
        {
            std::string text;
            double at;
            GL_Color color;
            uint32_t tick;
        };
        static unsigned g_loggedCount = 0;              // (lines added so far)
        static bool g_inputLog = false, g_runLogShown = true;
        static bool g_logDrawn = false;                 // (this frame, under FTL's windows: RenderLogUnder)
        static std::vector<Logged> g_logged;
        static std::vector<Index::LogLine> g_runLog;    // the demo's, as it is (a fragment or a clip goes on from it)
        static std::vector<Index::LogLine> g_shownLog;  // ... as it is shown (Index::Shown)
        static size_t g_runLogNext = 0;                 // the next one to come (g_shownLog's)
        static std::vector<size_t> g_answers;           // which of its lines answer an event's box with a choice in it (FindVisits)
        // An event looked up for the outcomes' window (LookUp): where to go back to (NO_ACTION: none under way), and the first
        // seek's target.
        static uint32_t g_lookUp = Input::NO_ACTION, g_lookUpTo = Input::NO_ACTION;
        static const double LOGGED_MS = 10000.0;     // a line stays this long (the last 2 s fading)
        static const size_t LOGGED_SHOWN = 6, LOGGED_ROWS = 12;   // lines at most, and rows (a long line takes several)

        bool Watching() { return g_watching; }
        bool Ahead() { return g_ahead.on; }
        bool Seeking() { return g_seek != Seek::None && !g_ahead.on; }
        bool Quiet() { return g_watching && (g_seek != Seek::None || g_verifying); }
        // (FTL sets the volumes from its options screen's sliders, in the game's loop. The demo's game doing so is
        // the demo's player moving them; the watching player's own are REWIND's play and the web player's SOUND AND
        // KEYS, FTL's options screen opened in a look.)
        bool DemosVolume() { return Input::GetMode() == Input::Mode::Play && !Input::TakenOver() && Tick::InTick() && !g_watchOptions; }
        // (One of OPTIONS' skips while it is quick: no box, and no frame of what it passes: the window keeps the one
        // it had, Tick's Render.)
        static bool QuietSkip() { return g_autoSkip && g_seek == Seek::Running && RealMs() - g_seekStarted < QUIET_SKIP_MS; }
        bool SkipUnseen() { return g_watching && QuietSkip(); }
        static unsigned g_skipDrew = 0;                 // (dev: the frames drawn since a seek began; none in a quick skip)
        void NoteDrawn() { if (g_seek != Seek::None) g_skipDrew++; }
        bool SeekScreen() { return g_watching && (g_seek != Seek::None || g_verifying) && !QuietSkip() && !g_ahead.on; }
        bool Verifying() { return g_watching && g_verifying; }
        uint32_t SeekingTo() { return g_watching && g_seek == Seek::Running && !g_backPending ? g_seekTarget : Input::NO_ACTION; }

        bool FullSensors() { return g_watching && g_fullSensors && !g_rewound; }
        bool FullMap() { return g_watching && g_fullMap && !g_rewound; }
        bool SectorView() { return g_watching && g_sectorView && !g_rewound; }
        bool Rewound() { return g_watching && g_rewound; }
        bool RewindHeld() { return g_watching && g_rewound && (g_paused || g_returnWanted); }
        // (Also through an OPTIONS skip: the pause's Space and what the player did in what it skips, kept as it lands.)
        bool InputLogShown() { return g_watching && g_inputLog && (!Quiet() || (g_autoSkip && !g_verifying)); }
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

        static Style::Box g_handle, g_previous, g_play, g_next, g_secondBackButton, g_secondButton, g_speedButton, g_runSpeedButton, g_skipButton, g_viewButton,
            g_sensorsButton, g_line, g_rewindButton, g_reportButton, g_outOfStepClose, g_clipButton, g_outcomesButton, g_hitsButton,
            g_outcomesClose, g_hitsClose;
        static Style::Box g_stations[2];                // FTL's two buttons under the crew list, where it had them last: ours stand under them
        static Style::Box g_side;                       // the row of "?" and "%" under those; CLIP is under it, as wide
        static bool g_sideDrawn[2] = {false, false};    // this frame's "?" and "%", already (behind a window)
        // The two windows "?" and "%" open (0 the outcomes, 1 the hit probabilities): where the viewer dragged them, by the
        // corner nearest to one of the screen's, so that a window that grows stays put there (in the settings); and the
        // drag under way. Not dragged: each has its own place. The outcomes have two (Pane): one beside an event's box and
        // one for the last event's, which would lie on the next event's text if it was put where the boxes open.
        struct WindowPlaces
        {
            bool moved[3];
            int x[3], y[3];
            bool right[3], low[3];   // which corner: at the window's right, at its bottom
            int held;                // the place held, from 1 (0: none), and where in the window
            int inX, inY;
            bool drags;              // (moved a little since: no click)
        };
        static WindowPlaces g_windowPlaces = {};
        static Style::Box g_windowAt[2];                // each as it was drawn last (w 0: not shown)
        static Pane g_outcomesAs = OUTCOMES;          // ... and the outcomes' place then
        static Pane PaneOf(int i) { return i ? HITS : g_outcomesAs; }
        static double g_windowPressed[2] = {-1e9, -1e9};
        static const char *const PLACE_KEYS[3] = {"other_choices_at", "hit_window_at", "last_event_at"};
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
        // OPTIONS' auxiliary info: the enemy's shots in flight, a bar by each weapon's charge (travel_bars), each room's
        // oxygen (room_oxygen).
        static bool g_travelBars = true, g_roomOxygen = true;
        bool TravelBars() { return g_watching && g_travelBars && !g_rewound && !g_verifying; }
        // (With the player's view too, since 0.71: wherever a ship's rooms are drawn, whatever its sensors show.)
        bool RoomOxygen() { return g_watching && g_roomOxygen && !g_rewound && !g_verifying; }
        // What an event's choices bring (RewindChoices.cpp): beside every event's box (OPTIONS' other_choices); opened by hand
        // it stays, with the last event while there is no box.
        static bool g_otherChoices = true, g_outcomesOpen = false;
        static bool OutcomesShown() { return g_outcomesOpen || (g_otherChoices && Choices::Offers()); }
        bool OtherChoices() { return g_watching && !g_rewound && !g_verifying && OutcomesShown() && !SeekScreen(); }
        // OPTIONS' hit_window: both sides' hit probabilities and hits, live (RewindFights.cpp).
        static bool g_hitWindow = false;
        bool HitWindow() { return g_watching && g_hitWindow && !g_rewound && !g_verifying && !SeekScreen(); }
        static bool g_runTimer = false;                 // OPTIONS' run_timer while this demo is watched (T switches)
        // OPTIONS' "step": how far -1S and +1S, Left and Right go, in ticks (1 or 10 frames; 1, 2 or 5 seconds).
        static uint32_t g_stepTicks = Tick::RATE;
        // Left or Right held down (276, 275; 0: neither): its step as it went down, then again and again until it is
        // let go (HeldKeys, each frame).
        static int g_heldKey = 0;
        static double g_heldSince = 0.0, g_heldLast = 0.0;

        static void Beacon(int direction);
        static void Second(int direction);
        static uint32_t StepTicks(const std::string &value);
        static std::string StepLabel(uint32_t ticks);
        static std::string StepWords(uint32_t ticks);
        static void ToggleRetract();
        static void TogglePause();
        static void ChangeSpeed(int step);
        static void PlayAsRun();
        static void AskLeave();
        static void SetFullSensors(bool on);
        static void SetFullMap(bool on);
        static void StartRewind();
        static void AskReturn();
        static void KeepFragment(const std::string &player, const std::string &title, const std::string &comment);
        static std::string DemoPlayer();
        static void Clip();
        static bool CanClip();
        static std::string ClipProblem();
        static bool CanRewind();
        static bool CanStartRewind();
        static void EndLook();
        static bool DemosShipScreens();
        static bool DemosJump();
        static void UndoLook();
        static int ClickedSector(int x, int y);
        static void AskPreview(int what);
        static void Preview(int what);
        static std::string SectorLabel(StarMap *map, int index);
        static bool NextSectorAt(int x, int y);
        static bool HudButtonAt(const Globals::Rect &r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
        static void AskScreen(bool menu);
        static void AskMap();
        static bool WatchMenuClick(int x, int y);
        static void CloseWatchMenu(bool leave);
        static void OpenWatchMenu();
        static bool WatchOptionsOpen();
        static void TakeViewerOptions();
        static void ApplyViewerOptions();
        static void LookHotkeysBack();
        static void OpenShipScreens();
        static void BringBackSetAside();
        static bool ShipJumping();
        static bool SetAsideable(CommandGui *gui, FocusWindow *window);
        static bool AsideOpen(CommandGui *gui);
        static bool DemosMenu(CommandGui *gui, bool *menu = nullptr, bool *options = nullptr);
        static void Skip();
        static bool CanSkip();
        enum class Skippable { None, Store, Event, Pause, Idle };   // (what SKIP skips where the demo is)
        static uint32_t SkipTarget(Skippable *what = nullptr);
        static uint32_t OpenWindows();
        static void StopAtEnd(bool sought);
        static bool AsRecorded();
        static bool RunsSpeed();
        static bool ButtonCounts();
        static bool KeyHeld();
        static double ButtonSpeed();
        // A watching control's key, for a hint: " (S)", nothing without a key; or its name alone.
        static std::string Hk(int action) { return Controls::Key(action) ? " (" + Controls::KeyName(Controls::Key(action)) + ")" : std::string(); }
        static std::string HkName(int action) { return Controls::Key(action) ? Controls::KeyName(Controls::Key(action)) : std::string("no key"); }
        static void RenderRings();
        static void RenderNote();
        static float RenderInputLog(float bottom);
        static float SideLow();
        static float LeftOf(float bottom, float room);
        static void SwitchOutcomes(bool on);
        static void SwitchHits(bool on);
        static bool GrabWindow(int x, int y);
        static void LookUp(uint32_t answer);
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

        // Where the line's time begins: the demo's first tick (a cut's: where its watch begins). The run is there a
        // tick later, once its save is loaded; a test's recording has the hangar before it.
        static uint32_t LineStart()
        {
            const uint32_t start = Input::PlaybackStartsAt();
            return g_runStart > start + 2 ? g_runStart : start;
        }

        // A tick's time on the time line, the demo's time: every tick of it, the idle ones too, so its clock never
        // stands still. At its end the demo's whole length, as the browser and the site have it (META ticks).
        static uint32_t LineTime(uint32_t tick)
        {
            const uint32_t start = LineStart(), length = Input::PlaybackLength();
            if (tick >= LastTick() && length > start) return length - start;
            return tick > start ? tick - start : 0;
        }

        // The time line: from the run's beginning to the demo's end.
        static float BarX(uint32_t tick)
        {
            uint32_t span = LineTime(LastTick());
            float track = g_line.w - 2.f * LINE_INSET;
            return g_line.x + LINE_INSET + (span ? track * std::min(1.f, (float)LineTime(tick) / (float)span) : 0.f);
        }

        static uint32_t BarTick(int x)
        {
            float f = (x - g_line.x - LINE_INSET) / std::max(1.f, g_line.w - 2.f * LINE_INSET);
            if (f < 0.f) f = 0.f;
            if (f > 1.f) f = 1.f;
            return std::max(g_runStart, std::min(LineStart() + (uint32_t)(f * LineTime(LastTick()) + 0.5f), LastTick()));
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
            // (OPTIONS' idle stretches: QUIET_TICKS after an input of the player's, to the next.)
            g_quiet.clear();
            for (const auto &quiet : Input::QuietStretches(0, length, QUIET_TICKS))
                g_quiet.push_back(Stretch{quiet.first + QUIET_TICKS, quiet.second});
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

        // The answers that were a choice. A box's marker says how many choices it has, so the words of one with a single way
        // on ("Continue...", in the run's language) are known from those; a box that follows another has no marker: it is
        // told by the words.
        static void FindAnswers()
        {
            g_answers.clear();
            const auto words = [](const Index::LogLine &line) {
                const size_t end = line.text.rfind('\n');
                return end == std::string::npos ? std::string() : line.text.substr(end + 1);
            };
            std::vector<std::string> only;
            size_t mark = 0;
            for (const Index::LogLine &line : g_shownLog)
            {
                if (line.kind != Index::LOG_CHOICE) continue;
                int choices = 0;   // (of the last box that opened since the answer before)
                for (; mark < g_marks.size() && g_marks[mark].tick < line.tick; ++mark)
                {
                    if (g_marks[mark].kind == Index::EVENT) choices = g_marks[mark].value;
                }
                const std::string said = words(line);
                if (choices == 1 && std::find(only.begin(), only.end(), said) == only.end()) only.push_back(said);
            }
            for (size_t i = 0; i < g_shownLog.size(); ++i)
            {
                const Index::LogLine &line = g_shownLog[i];
                if (line.kind == Index::LOG_CHOICE && (line.value > 1 || std::find(only.begin(), only.end(), words(line)) == only.end())) g_answers.push_back(i);
            }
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
            g_decisions.clear();
            for (const Index::LogLine &line : g_shownLog)
            {
                const int k = line.kind;
                if (k == Index::LOG_CHOICE || k == Index::LOG_BOUGHT || k == Index::LOG_SOLD || k == Index::LOG_UPGRADED || k == Index::LOG_GAINED ||
                    k == Index::LOG_LOST || k == Index::LOG_DISMISSED || k == Index::LOG_LEFT)
                    g_decisions.push_back(line.tick);
            }
            // (And each jump: the beacon picked on the star map, or the next sector's. Its marker comes with the
            // click. A session's first markers name the beacon again: no jump.)
            int beacon = -1, sector = -1, sectorThen = -1;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind == Index::RESTART) beacon = sector = sectorThen = -1;
                else if (mark.kind == Index::SECTOR) sector = mark.value;
                else if (mark.kind == Index::BEACON)
                {
                    if (beacon >= 0 && mark.value >= 0 && (mark.value != beacon || sector != sectorThen)) g_decisions.push_back(mark.tick);
                    beacon = mark.value;
                    sectorThen = sector;
                }
            }
            std::sort(g_decisions.begin(), g_decisions.end());
            FindAnswers();
            size_t next = 0;
            uint32_t box = Input::NO_ACTION;   // where the box open at a choice began
            for (const Index::LogLine &line : g_shownLog)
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

        // What the ships have now that a hit takes away: hull, systems' health (as damage), shield layers up, the
        // crew's health; each ship by its address (the enemy: the one there now).
        static Harm HarmNow(uint32_t tick)
        {
            Harm h = {};
            h.tick = tick;
            WorldManager *world = G_->GetWorld();
            if (!world || !world->bStartedGame || !world->playerShip) return h;
            CompleteShip *ships[2] = {world->playerShip, world->playerShip->enemyShip};
            for (int i = 0; i < 2; ++i)
            {
                ShipManager *ship = ships[i] ? ships[i]->shipManager : nullptr;
                if (!ship) continue;
                h.ship[i] = ship;
                h.hull[i] = ship->ship.hullIntegrity.first;
                for (ShipSystem *system : ship->vSystemList)
                {
                    if (system) h.systems[i] += system->healthState.second - system->healthState.first;
                }
                if (ship->shieldSystem) h.shields[i] = ship->shieldSystem->shields.power.first;
                for (CrewMember *crew : ship->vCrewList)
                {
                    if (crew) h.crew[i] += crew->health.first;
                }
            }
            return h;
        }

        // After each tick of the playback: whether either ship took a hit in it (g_hitNow), and the hits noted while
        // the ticks follow on from the run's start (g_hits).
        static void NoteHits()
        {
            if (g_seek == Seek::ToRun) return;
            const uint32_t tick = Input::RunTick();
            const Harm now = HarmNow(tick);
            g_hitNow = false;
            if (g_harm.tick + 1 == tick)
            {
                for (int i = 0; i < 2; ++i)
                {
                    if (!now.ship[i] || now.ship[i] != g_harm.ship[i]) continue;   // (a ship that just came: no hit)
                    if (now.hull[i] < g_harm.hull[i] || now.systems[i] > g_harm.systems[i] || now.shields[i] < g_harm.shields[i] ||
                        now.crew[i] < g_harm.crew[i] - 0.001f)
                    {
                        g_hitNow = true;
                    }
                }
            }
            g_harm = now;
            if (g_hitNow) g_lastHit = tick;
            if (tick != g_hits.to + 1)
            {
                // (Ticks gone through before: nothing new. Ticks elsewhere, after a seek's load: the hits are known
                // from here instead, those of the play the viewer is in.)
                if (g_hits.from <= tick && tick <= g_hits.to) return;
                if (g_ahead.on) return;   // (ahead of a pause, with a gap to the hits known: those are the viewer's)
                g_hits.count = 0;
                g_hits.from = g_hits.to = tick;
                return;
            }
            g_hits.to = tick;
            if (!g_hitNow) return;
            if (g_hits.count > 0 && tick <= g_hits.list[g_hits.count - 1].to + HIT_GAP) g_hits.list[g_hits.count - 1].to = tick;
            else
            {
                if (g_hits.count == Hits::MAX)
                {
                    // (No room: the older half goes, the hits known from the first one kept.)
                    const int kept = Hits::MAX / 2;
                    std::memmove(g_hits.list, g_hits.list + (Hits::MAX - kept), kept * sizeof(Stretch));
                    g_hits.count = kept;
                    g_hits.from = g_hits.list[0].from;
                }
                g_hits.list[g_hits.count++] = Stretch{tick, tick};
            }
        }

        // The ship's arrivals at beacons: FTL plays the jump's animation twice, the ship flying away, then (a tick or
        // so later, the new beacon loaded) flying in; the tick the second begins is an arrival. Noted as the play goes
        // through them (every tick: the prepared pass, seeks, play), in order, kept across restores (Keep): a beacon's
        // seek lands there (Beacon), the ship coming in, not leaving.
        struct Arrivals
        {
            static const int MAX = 1024;
            struct Jump
            {
                uint32_t away, in;   // (the ticks the two animations begin)
            } list[MAX];
            int count;
        };
        static Arrivals g_arrivals = {};
        static const uint32_t ARRIVAL_GAP = 10;   // (ticks at most between away and in)
        // (The last tick's jump, a global: a restore puts it back with the game it was taken from.)
        struct JumpSeen
        {
            uint32_t tick, awayFrom, awayOver;   // (where the animation last began, and last ran out)
            bool running;
        };
        static JumpSeen g_jumpSeen = {Input::NO_ACTION, Input::NO_ACTION, Input::NO_ACTION, false};

        static void NoteArrival()
        {
            if (g_seek == Seek::ToRun) return;
            const uint32_t tick = Input::RunTick();
            ShipManager *ship = G_->GetShipManager(0);
            const bool running = ship && ship->jumpAnimation.running;
            const bool following = g_jumpSeen.tick != Input::NO_ACTION && g_jumpSeen.tick + 1 == tick;
            if (!following) g_jumpSeen.awayFrom = g_jumpSeen.awayOver = Input::NO_ACTION;
            else if (g_jumpSeen.running && !running) g_jumpSeen.awayOver = tick;
            else if (!g_jumpSeen.running && running)
            {
                if (g_jumpSeen.awayOver == Input::NO_ACTION || tick - g_jumpSeen.awayOver > ARRIVAL_GAP)
                {
                    g_jumpSeen.awayFrom = tick;   // (away)
                    g_jumpSeen.awayOver = Input::NO_ACTION;
                }
                else
                {
                    // (In again: an arrival, if it isn't noted yet.)
                    int at = 0;
                    while (at < g_arrivals.count && g_arrivals.list[at].in < tick) ++at;
                    if ((at == g_arrivals.count || g_arrivals.list[at].in != tick) && g_arrivals.count < Arrivals::MAX &&
                        g_jumpSeen.awayFrom != Input::NO_ACTION)
                    {
                        for (int i = g_arrivals.count; i > at; --i) g_arrivals.list[i] = g_arrivals.list[i - 1];
                        g_arrivals.list[at] = Arrivals::Jump{g_jumpSeen.awayFrom, tick};
                        ++g_arrivals.count;
                        Log("Player: the ship arrives at tick %u (its jump's animation in again, %u ticks after it ran out; away from "
                            "tick %u)", tick, tick - g_jumpSeen.awayOver, g_jumpSeen.awayFrom);
                    }
                    g_jumpSeen.awayFrom = g_jumpSeen.awayOver = Input::NO_ACTION;
                }
            }
            g_jumpSeen.tick = tick;
            g_jumpSeen.running = running;
        }

        // The hits known only up to `tick` (the play after it goes again, maybe otherwise: out of step).
        static void HitsBackTo(uint32_t tick)
        {
            if (g_hits.to <= tick) return;
            while (g_hits.count > 0 && g_hits.list[g_hits.count - 1].from > tick) --g_hits.count;
            if (g_hits.count > 0 && g_hits.list[g_hits.count - 1].to > tick) g_hits.list[g_hits.count - 1].to = tick;
            g_hits.to = tick;
        }

        // OPTIONS' idle stretch the demo is in at `now` (none: false): no input for QUIET_TICKS (g_quiet) and no hit for
        // as long, to the next input (`lead`: STILL_LEAD before it) or to the next hit (HIT_LEAD before it); `known`:
        // the hits are known as far as it goes.
        static bool IdleAt(uint32_t now, Stretch &idle, uint32_t &lead, bool &known)
        {
            const Stretch *quiet = StretchAt(g_quiet, now);
            if (!quiet) return false;
            idle = *quiet;
            lead = Index::STILL_LEAD;
            // (The last hit the play itself went through, where the hits aren't known: after a seek's load further on.)
            if (g_lastHit <= now && now < g_lastHit + QUIET_TICKS) return false;
            int next = 0;
            while (next < g_hits.count && g_hits.list[next].from <= now) ++next;
            if (next > 0)
            {
                const Stretch &last = g_hits.list[next - 1];
                if (now < last.to + QUIET_TICKS) return false;   // (hits under way, or less than QUIET_TICKS ago)
                idle.from = std::max(idle.from, last.to + QUIET_TICKS);
            }
            if (next < g_hits.count && g_hits.list[next].from < idle.to)
            {
                idle.to = g_hits.list[next].from;
                lead = HIT_LEAD;
            }
            known = g_hits.from <= now && g_hits.to + 1 >= idle.to;
            return true;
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
            return Speed::Text(speed) + "x";   // (the run's own may be 2.5x: OPTIONS' recorded_speed)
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

        // Where the run is, over the controls' clock: the sector, and which beacon of it the ship is at, counted as it
        // jumps (the sector's first is 1; one it goes back to counts again, as it has a mark of its own on the time line).
        struct Place
        {
            uint32_t tick;      // from here on
            int sector, beacon;
            bool first;         // (in the sector the demo begins in: g_beaconsBefore)
        };
        static std::vector<Place> g_places;
        static int g_beaconsBefore = 0;   // the beacons of that sector from before the demo's first (one that begins with a save)

        // From the demo's markers, as it opens.
        static void FindPlaces()
        {
            g_places.clear();
            g_beaconsBefore = 0;
            int sector = 0, beacon = -1;
            bool first = true;
            uint32_t entered = Input::NO_ACTION;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind == Index::RESTART) sector = 0;
                else if (mark.kind == Index::SECTOR && mark.value != sector)
                {
                    // (A new sector's marker comes with one for a beacon that is none of its own: the next is its first.)
                    entered = sector > 0 ? mark.tick : Input::NO_ACTION;
                    first = g_places.empty();
                    sector = mark.value;
                    beacon = -1;
                    g_places.push_back(Place{mark.tick, sector, 1, first});
                }
                else if (mark.kind == Index::BEACON && sector > 0 && mark.value != beacon && mark.tick != entered)
                {
                    // (A session's first markers name its sector and beacon again: no jump.)
                    if (beacon >= 0) g_places.push_back(Place{mark.tick, sector, g_places.back().beacon + 1, first});
                    beacon = mark.value;
                }
            }
        }

        static const Place *PlaceAt(uint32_t tick)
        {
            const auto after = std::upper_bound(g_places.begin(), g_places.end(), tick, [](uint32_t t, const Place &p) { return t < p.tick; });
            return after == g_places.begin() ? nullptr : &*(after - 1);
        }

        // The run begins: a demo that begins with a save may begin at a later beacon of its sector. The game's own star
        // map says how often the ship came to each beacon of it.
        static void PlacesFrom(uint32_t tick)
        {
            g_beaconsBefore = 0;
            WorldManager *world = G_->GetWorld();
            StarMap *map = world && world->commandGui ? world->commandGui->starMap : nullptr;
            if (!map || g_places.empty()) return;
            const Place *place = PlaceAt(std::max(tick, g_places.front().tick));
            if (!place->first) return;
            int visits = 0;
            for (const Location *l : map->locations) visits += l ? std::max(0, l->visited) : 0;
            g_beaconsBefore = std::max(0, visits - place->beacon);
            if (g_beaconsBefore) Log("Player: the demo begins at beacon %d of sector %d (%d by its markers)", visits, place->sector, place->beacon);
        }

        // "" before the first marker, and for a demo without markers.
        static std::string PlaceText(uint32_t tick)
        {
            const Place *place = PlaceAt(tick);
            if (!place) return "";
            return "Sector " + std::to_string(place->sector) + " - Beacon " + std::to_string(place->beacon + (place->first ? g_beaconsBefore : 0));
        }

        void Mouse(int x, int y)
        {
            g_pointerX = x;
            g_pointerY = y;
            WindowPlaces &p = g_windowPlaces;
            if (!p.held) return;
            const int i = p.held - 1;
            const Style::Box &at = g_windowAt[i == HITS ? 1 : 0];
            if (!p.drags && std::abs(x - p.inX - (int)at.x) + std::abs(y - p.inY - (int)at.y) < 4) return;
            p.drags = p.moved[i] = true;
            p.right[i] = p.low[i] = false;
            p.x[i] = x - p.inX;
            p.y[i] = y - p.inY;
        }

        // The title over a window's frame: FTL's tab (the outcomes), or a label on the frame's line; how high it stands out.
        static float TitleHeight(int i) { return i ? 12.f : 42.f; }
        static Style::Box WindowTitle(int i)
        {
            const Style::Box &b = g_windowAt[i];
            return b.w <= 0.f ? Style::Box() : i ? Style::Box(b.x, b.y - 12.f, b.w - 24.f, 26.f) : Style::Box(b.x - 7.f, b.y - 42.f, 170.f, 56.f);
        }
        static bool OnWindow(int i, int x, int y) { return g_windowAt[i].Contains(x, y) || WindowTitle(i).Contains(x, y); }

        // (What is drawn under the two windows doesn't light up through them: no pointer for it while that is on one.)
        struct UnderWindows
        {
            const int x = g_pointerX, y = g_pointerY;
            UnderWindows() { if (OnWindow(0, x, y) || OnWindow(1, x, y)) g_pointerX = g_pointerY = -1; }
            ~UnderWindows() { g_pointerX = x; g_pointerY = y; }
        };

        // On the screen with all of its frame and its title.
        static void OnScreen(int i, float &x, float &y, float w, float h)
        {
            x = std::floor(std::max(8.f, std::min(x, 1272.f - w)));
            y = std::floor(std::max(TitleHeight(i) + 4.f, std::min(y, 712.f - h)));
        }

        bool PointerIn(const Style::Box &box) { return box.Contains(g_pointerX, g_pointerY); }

        bool WindowMoved(Pane window) { return g_windowPlaces.moved[window]; }

        void PlaceWindow(Pane window, float &x, float &y, float w, float h)
        {
            const WindowPlaces &p = g_windowPlaces;
            const int i = window == HITS ? 1 : 0;
            if (!i) g_outcomesAs = window;
            if (p.moved[window])
            {
                x = (float)p.x[window] - (p.right[window] ? w : 0.f);
                y = (float)p.y[window] - (p.low[window] ? h : 0.f);
            }
            OnScreen(i, x, y, w, h);
            g_windowAt[i] = Style::Box(x, y, w, h);
        }

        // The left button pressed on one of the two windows: held, to be dragged; pressed twice, back to its own place.
        static bool GrabWindow(int x, int y)
        {
            for (int i = 1; i >= 0; --i)   // (the hit probabilities lie over the outcomes)
            {
                const Style::Box &b = g_windowAt[i];
                if (!OnWindow(i, x, y)) continue;
                const bool twice = RealMs() - g_windowPressed[i] < 400.0;
                g_windowPressed[i] = RealMs();
                const Pane window = PaneOf(i);
                if (twice && g_windowPlaces.moved[window])
                {
                    g_windowPlaces.moved[window] = false;
                    SetSetting(PLACE_KEYS[window], "own");
                    Log("Player: the %s back at their own place", i ? "hit probabilities" : "outcomes");
                    return true;
                }
                g_windowPlaces.held = window + 1;
                g_windowPlaces.inX = x - (int)b.x;
                g_windowPlaces.inY = y - (int)b.y;
                g_windowPlaces.drags = false;
                return true;
            }
            return false;
        }

        bool Release()
        {
            WindowPlaces &p = g_windowPlaces;
            if (!p.held) return false;
            const int i = p.held - 1;
            p.held = 0;
            if (!p.drags) return true;
            p.drags = false;
            const int at = i == HITS ? 1 : 0;
            g_windowPressed[at] = -1e9;
            const Style::Box &b = g_windowAt[at];
            float x = (float)p.x[i], y = (float)p.y[i];
            OnScreen(at, x, y, b.w, b.h);
            p.right[i] = x + b.w / 2.f > 640.f;
            p.low[i] = y + b.h / 2.f > 360.f;
            p.x[i] = (int)(x + (p.right[i] ? b.w : 0.f));
            p.y[i] = (int)(y + (p.low[i] ? b.h : 0.f));
            SetSetting(PLACE_KEYS[i], std::to_string(p.x[i]) + (p.right[i] ? " right " : " left ") + std::to_string(p.y[i]) + (p.low[i] ? " bottom" : " top"));
            Log("Player: the %s dragged to %d, %d", i == HITS ? "hit probabilities" : i == OUTCOMES ? "outcomes" : "last event's outcomes", (int)x, (int)y);
            return true;
        }

        // Their places as the settings have them ("866 right 539 bottom"; anything else: their own).
        static void ReadPlaces()
        {
            g_windowPlaces = WindowPlaces();
            for (int i = 0; i < 3; ++i)
            {
                int x = 0, y = 0;
                char side[8] = "", end[8] = "";
                if (std::sscanf(Setting(PLACE_KEYS[i]).c_str(), "%d %7s %d %7s", &x, side, &y, end) != 4) continue;
                g_windowPlaces.moved[i] = true;
                g_windowPlaces.x[i] = std::max(0, std::min(1280, x));
                g_windowPlaces.y[i] = std::max(0, std::min(720, y));
                g_windowPlaces.right[i] = std::strcmp(side, "right") == 0;
                g_windowPlaces.low[i] = std::strcmp(end, "bottom") == 0;
            }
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
            // (An OPTIONS skip stopped: the viewer's seek now, what it stopped in shown, not skipped again.)
            g_autoSkip = g_skipShut = g_skipMenu = g_skipOpen = g_skipJump = g_skipToHit = false;
            Log("Player: the seek stops where it has got to");
        }

        bool Press(int x, int y)
        {
            if (!g_watching || g_leaving || g_verifying) return true;
            if (g_toPlay) return true;   // (a link's way to its moment: a stray click wouldn't be let play from another one)
            if (g_rewound)
            {
                // (The web player's: FTL's menu button would lead out of the page's demo; it asks as REWIND does.)
                CommandGui *played = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
                const bool menu = Web::ViewOnly() && played && !played->menuBox.bOpen && HudButtonAt(played->optionsButton.hitbox, x, y);
                if (!menu && !g_rewindButton.Contains(x, y)) return false;   // (the game's: the player plays)
                AskReturn();
                return true;
            }
            if ((g_seek == Seek::Running || g_seek == Seek::Leaving) && !g_line.Contains(x, y))
            {
                StopSeek();
                return true;
            }
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            // (The two windows first: they lie over everything, and nothing under them is clicked.)
            const bool onHits = OnWindow(1, x, y);
            if (g_hitsClose.Contains(x, y)) SwitchHits(false);
            else if (!onHits && g_outcomesClose.Contains(x, y)) SwitchOutcomes(false);
            else if (!onHits && Choices::Asked(x, y) != Input::NO_ACTION) LookUp(Choices::Asked(x, y));
            else if (GrabWindow(x, y)) {}
            else if (g_handle.Contains(x, y)) ToggleRetract();
            else if (g_previous.Contains(x, y)) Beacon(-1);
            else if (g_play.Contains(x, y)) TogglePause();
            else if (g_next.Contains(x, y)) Beacon(1);
            else if (g_secondBackButton.Contains(x, y)) Second(-1);
            else if (g_secondButton.Contains(x, y)) Second(1);
            else if (g_speedButton.Contains(x, y)) ChangeSpeed(0);
            else if (g_runSpeedButton.Contains(x, y)) PlayAsRun();
            else if (g_skipButton.Contains(x, y)) Skip();
            else if (g_clipButton.Contains(x, y)) Clip();
            else if (g_outcomesButton.Contains(x, y)) SwitchOutcomes(!OutcomesShown());
            else if (g_hitsButton.Contains(x, y)) SwitchHits(!g_hitWindow);
            else if (g_rewindButton.Contains(x, y)) StartRewind();
            else if (g_reportButton.Contains(x, y) && g_reported > 0) Files::Explore(ReportFolder(g_reported));
            else if (g_outOfStepClose.Contains(x, y))
            {
                g_outOfStepClosed = g_outOfStepAt;
                g_outOfStepClose.w = 0.f;
                Log("Player: the out-of-step notice is closed (out of step since tick %u)", g_outOfStepAt);
            }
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
            else if (NextSectorAt(x, y))
            {
                g_sectorView = true;
                Log("Player: NEXT SECTOR: the sector map, tick %u", Input::RunTick());
            }
            else if (g_line.Contains(x, y)) SeekTo(BarTick(x));
            else if (ClickedSector(x, y) >= 0) AskPreview(ClickedSector(x, y));
            else if (WatchOptionsOpen()) return false;   // (FTL's options: the game's, LookClick)
            else if (g_watchMenu) WatchMenuClick(x, y);   // (nothing else of the game's while it is open)
            // (The demo's own menu, unseen, isn't in the way: DemosMenu.)
            else if (!gui || (gui->menuBox.bOpen && !DemosMenu(gui)) || gui->gameOverScreen.bOpen) return false;
            else if (HudButtonAt(gui->optionsButton.hitbox, x, y)) AskScreen(true);
            // (SHIP: FTL's own way while it can be used and the demo is paused, a look's; Rewind's otherwise, as when
            // the demo's player couldn't use it, or a window of the demo's is in the way: an event's box, the store,
            // its menu; while the ship jumps, FTL takes no click on it.)
            else if (HudButtonAt(gui->upgradeButton.hitbox, x, y) && !gui->shipScreens.bOpen &&
                     (!gui->upgradeButton.bActive || !g_paused || AsideOpen(gui) || ShipJumping() || DemosMenu(gui)))
                AskScreen(false);
            // (JUMP: the star map, Rewind's way always, the FTL drive charged or not: to look at, no jump.)
            else if (gui->starMap && !gui->starMap->bOpen && HudButtonAt(gui->ftlButton.hitbox, x, y)) AskMap();
            else return false;   // (not the controls': the game's, while the demo is paused, Look)
            return true;
        }

        void RecordedClick(int x, int y, bool right)
        {
            if (!g_watching || g_seek != Seek::None || !g_clickMarks) return;
            if (DemosMenu(G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr)) return;   // (in its menu, unseen)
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

        // The speed button and "=" while the run's own speed can count (AsRecorded): the one that does is lit, in its speed's
        // colour at the top right (Speed::Render).
        static void SpeedButton(Style::Box &box, float x, float w, const std::string &label, bool lit, const GL_Color &color)
        {
            Button(box, x, w, label);
            if (!lit) return;
            const GL_Color white(1.f, 1.f, 1.f, 1.f);
            Style::CutRect(x + 5.f, g_barY + 5.f, w - 10.f, H - 10.f, 2.f, box.Contains(g_pointerX, g_pointerY) ? Style::Mix(color, white, 0.4f) : color);
            CSurface::GL_SetColor(Style::ButtonText());
            freetype::easy_printCenter(12, x + w / 2.f, g_barY + std::floor((H - Style::LineHeight(12)) / 2.f) + 3.f, label);
            CSurface::GL_SetColor(white);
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

        // REWIND drawn under FTL's scrap box this frame: FTL's warning of a critical hull goes under it (WarningMessage's
        // hook).
        bool RewindButtonShown() { return g_watching && g_rewindButton.w > 0.f; }

        // Drawn with FTL's own buttons at the top (RenderWithHud), as they are: dimmed with them while one of FTL's
        // windows is open.
        static void RenderRewindButton()
        {
            if (!PlaceRewindButton()) return;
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
            std::string hint = usable              ? "Play on from here yourself" + Hk(Controls::WATCH_REWIND) + ". It counts for nothing: REWIND again (or Esc) goes back"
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
            float track = x + LINE_INSET;
            float at = BarX(now);
            Rect(track, g_barY + 10.f, at - track, H - 20.f, GL_Color(1.f, 0.84f, 0.3f, 0.95f));
            // An idle stretch, where nothing happens: grey, over the part played too.
            for (const Stretch &s : g_idle)
            {
                if (s.to <= g_runStart) continue;
                const float from = BarX(s.from);
                Rect(from, g_barY + 10.f, std::max(2.f, BarX(s.to) - from), H - 20.f, GL_Color(0.62f, 0.62f, 0.62f, 0.9f));
            }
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
                // (REWIND's play isn't the demo's: the clip waits where it took over.)
                const float begun = BarX(g_clipFrom), end = g_rewound ? BarX(g_rewindTick) : at;
                Rect(std::min(begun, end), bottom - 2.f, std::max(1.f, std::fabs(end - begun)), 2.f, red);
                Rect(begun - 1.f, top, 2.f, bottom - top, red);
            }
            Rect(at - 2.f, g_barY + 6.f, 4.f, H - 12.f, GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // What a control under the pointer does, and its key, above the controls.
        static void HintText(const std::string &hint, float hx, float hy, bool around);
        static bool WindowOpen();

        // ... of the buttons at the crew list, right of them.
        static void RenderSideHint()
        {
            const Style::Box *at = nullptr;
            const bool under = OnWindow(0, g_pointerX, g_pointerY) || OnWindow(1, g_pointerX, g_pointerY);   // (a button a window lies over)
            for (const Style::Box *b : {&g_outcomesButton, &g_hitsButton, &g_clipButton})
            {
                if (!under && b->Contains(g_pointerX, g_pointerY)) at = b;
            }
            if (!at)
            {
                // (On a window's title: that it can be dragged.)
                for (int i = 1; i >= 0; --i)
                {
                    const Style::Box &b = g_windowAt[i];
                    if (g_windowPlaces.held || !WindowTitle(i).Contains(g_pointerX, g_pointerY)) continue;
                    const float over = b.y - TitleHeight(i) - 22.f;
                    HintText(g_windowPlaces.moved[PaneOf(i)] ? "Drag to move; double-click: back to its place" : "Drag to move", b.x + 4.f, over > 6.f ? over : b.y + b.h + 8.f, false);
                    return;
                }
                return;
            }
            std::string hint;
            if (at == &g_outcomesButton)
                hint = std::string(OutcomesShown() ? "Hide" : "Show") + (Choices::Offers() ? " what each choice of this event brings" : " what the last event's choices bring") +
                       Hk(Controls::WATCH_CHOICES);
            else if (at == &g_hitsButton)
                hint = std::string(g_hitWindow ? "Hide" : "Show") + " both sides' hit probabilities, hits and luck, live" + Hk(Controls::WATCH_HITS);
            else
            {
                const std::string problem = ClipProblem();
                hint = g_clipping && g_rewound ? "The clip begun at " + Clock(LineTime(g_clipFrom)) + " waits while you play: it goes on after RETURN"
                       : g_clipping            ? "End the clip here (it began at " + Clock(LineTime(g_clipFrom)) + "), then keep it" + Hk(Controls::WATCH_CLIP)
                       : problem.empty()       ? "Clip the demo from here: CLIP again ends the clip, kept under CLIPS" + Hk(Controls::WATCH_CLIP)
                                               : problem;
            }
            // (Not over what the two windows say, which begin right there: over the title of the one it would lie on.)
            const float hx = g_side.x + g_side.w + 10.f, w = (float)freetype::easy_measureWidth(10, hint) + 12.f;
            float hy = at->y + std::floor((at->h - 18.f) / 2.f);
            for (int k = 0; k < 4; ++k)
            {
                const int i = k % 2;
                const Style::Box &b = g_windowAt[i];
                if (b.w <= 0.f || hx + w < b.x - 8.f || hx > b.x + b.w + 8.f || hy + 18.f < b.y - TitleHeight(i) || hy > b.y + b.h + 8.f) continue;
                const float over = b.y - TitleHeight(i) - 22.f;
                hy = over > 6.f ? over : b.y + b.h + 10.f;
            }
            HintText(hint, hx, hy, false);
        }

        static void RenderHint()
        {
            std::string hint;
            float hx = (float)g_pointerX, hy = g_barY - 22.f;
            if (g_handle.Contains(g_pointerX, g_pointerY))
            {
                hint = g_retractedByLook ? std::string("The controls come back as this window closes")
                                         : std::string(g_retracted ? "Show the controls" : "Hide the controls") + Hk(Controls::WATCH_RETRACT) +
                                               (Web::ViewOnly() ? ". Esc: the menu, for the options" : ". Esc: the menu");
            }
            else if (g_previous.Contains(g_pointerX, g_pointerY)) hint = "The previous beacon (Ctrl+" + HkName(Controls::WATCH_BACK) + "), the start" + Hk(Controls::WATCH_START);
            else if (g_play.Contains(g_pointerX, g_pointerY))
            {
                hint = g_paused && Input::RunTick() >= LastTick() ? (Web::ViewOnly() ? "The demo's end: seek back to watch more" : "The demo's end: seek back, or Esc for the menu")
                       : g_paused ? "Play" + Hk(Controls::WATCH_PAUSE) + ", a tick on" + Hk(Controls::WATCH_FRAME) + ", back" + Hk(Controls::WATCH_FRAME_BACK) +
                                        ". Paused, the game's screens and tooltips work: all undone as it plays on"
                                  : "Pause" + Hk(Controls::WATCH_PAUSE);
            }
            else if (g_next.Contains(g_pointerX, g_pointerY)) hint = "The next beacon (Ctrl+" + HkName(Controls::WATCH_ON) + ")";
            else if (g_secondBackButton.Contains(g_pointerX, g_pointerY)) hint = StepWords(g_stepTicks) + " back (" + HkName(Controls::WATCH_BACK) + ", held: on and on; OPTIONS: how far)";
            else if (g_secondButton.Contains(g_pointerX, g_pointerY)) hint = StepWords(g_stepTicks) + " on (" + HkName(Controls::WATCH_ON) + ", held: on and on; OPTIONS: how far)";
            else if (g_speedButton.Contains(g_pointerX, g_pointerY)) hint = std::string(AsRecorded() ? "Your own speed instead of the run's" : "The speed") + ": faster (" + (Controls::Key(Controls::WATCH_FASTER) == '=' ? std::string("+") : HkName(Controls::WATCH_FASTER)) + "), slower (" + HkName(Controls::WATCH_SLOWER) + ")";
            else if (g_runSpeedButton.Contains(g_pointerX, g_pointerY)) hint = RunsSpeed() ? "The demo plays as fast as the run was played (OPTIONS: recorded speed)" : "Play as fast as the run was played again, not at your own speed";
            else if (g_skipPlace.Contains(g_pointerX, g_pointerY))
            {
                Skippable what = Skippable::None;
                SkipTarget(&what);
                switch (what)
                {
                case Skippable::Store: hint = "Skip the store: what was bought and sold shows in the log" + Hk(Controls::WATCH_SKIP); break;
                case Skippable::Event: hint = "Skip the event's box: the choice taken shows in the log" + Hk(Controls::WATCH_SKIP); break;
                case Skippable::Pause: hint = "Skip the rest of the pause, to where the game runs again" + Hk(Controls::WATCH_SKIP); break;
                case Skippable::Idle: hint = "Skip the idle stretch: no input, nothing changed in the game" + Hk(Controls::WATCH_SKIP); break;
                default: hint = "SKIP lights up in a store, an event's box, a pause, or where nothing happened for 10 s" + Hk(Controls::WATCH_SKIP); break;
                }
            }
            else if (g_viewButton.Contains(g_pointerX, g_pointerY) || g_sensorsButton.Contains(g_pointerX, g_pointerY))
            {
                hint = std::string(g_viewButton.Contains(g_pointerX, g_pointerY) ? "What the player's sensors showed"
                                                                                 : "Full sensors: the enemy ship's interior, crew and power") +
                       Hk(Controls::WATCH_SENSORS);
                hy = g_viewButton.y + SENSORS_H + 4.f;   // (under them)
            }
            else if (g_line.Contains(g_pointerX, g_pointerY))
            {
                uint32_t to = BarTick(g_pointerX);
                hx = BarX(to);
                Rect(hx, g_barY + 3.f, 1.f, H - 6.f, GL_Color(1.f, 0.9f, 0.4f, 1.f));
                int sector = SectorAt(to);
                hint = (sector > 0 ? "Sector " + std::to_string(sector) + "   " : std::string()) + Clock(LineTime(to));
                for (const Stretch &s : g_idle)
                {
                    if (s.to <= g_runStart || (float)g_pointerX < BarX(s.from) - 1.f || (float)g_pointerX > std::max(BarX(s.to), BarX(s.from) + 2.f)) continue;
                    hint += "   Nothing happens here for " + Clock(InRun(s).to - InRun(s).from);
                    break;
                }
                for (const Index::Mark &mark : g_marks)
                {
                    if (mark.kind != Index::AWAY || mark.value < Tick::RATE || std::fabs(BarX(mark.tick) - (float)g_pointerX) > 3.f) continue;
                    hint = mark.tick <= g_runStart ? "The run was " + Clock((uint32_t)mark.value) + " old where this demo begins: the run's time has that too"
                                                   : "The run was left here for " + Clock((uint32_t)mark.value) + ": in the run's time, not in the demo's";
                }
                for (const auto &note : g_notes)
                {
                    if (std::fabs(BarX(note.first) - (float)g_pointerX) <= 3.f) hint = "Note at " + Clock(LineTime(note.first)) + ": " + note.second;
                }
            }
            if (!hint.empty()) HintText(hint, hx, hy, true);
        }

        // A hint's text, around hx or from there on.
        static void HintText(const std::string &hint, float hx, float hy, bool around)
        {
            // (A long note's: several lines. Beside one of FTL's windows, which begin at x 340: short ones, not over it.)
            const std::vector<std::string> lines = Style::Wrap(10, hint, !around && WindowOpen() ? 220.f : 700.f, 12);
            float w = 0.f;
            for (const std::string &line : lines) w = std::max(w, (float)freetype::easy_measureWidth(10, line) + 12.f);
            hx = std::max(BAR_X, std::min(around ? hx - w / 2.f : hx, 1268.f - w));
            const GL_Color yellow(1.f, 0.9f, 0.4f, 1.f);
            if (lines.size() == 1)
            {
                Style::Label(hx, hy, 18.f, lines[0], 10, yellow);
                return;
            }
            const float h = 18.f + Style::LinePitch(10) * (float)(lines.size() - 1);
            if (hy < g_barY) hy -= h - 18.f;   // (over the controls: upwards)
            CSurface::GL_DrawRect(hx, hy, w, h, GL_Color(0.f, 0.f, 0.f, 0.85f));
            CSurface::GL_SetColor(yellow);
            Style::PrintLines(10, hx + 6.f, hy + std::floor((18.f - Style::LineHeight(10)) / 2.f) + 1.f, lines);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // One of FTL's windows open (CommandGui's focus windows: the store, the map, an event, the ship's screens, the
        // menus, the game over screen).
        // A window open that the viewer's ship's screens or star map would set aside (an event's box, the store: not
        // the ship's screens, the star map, the menu, the options or the game over screen).
        static bool SetAsideable(CommandGui *gui, FocusWindow *window)
        {
            return window != (FocusWindow *)&gui->shipScreens && window != (FocusWindow *)gui->starMap && window != (FocusWindow *)&gui->menuBox &&
                   window != (FocusWindow *)&gui->optionsBox && window != (FocusWindow *)&gui->gameOverScreen;
        }

        // The demo's own pause menu (Escape) or the options its player opened from it: open in the game, never shown
        // (a demo holds nothing of its player's menu: its time is idle time, Index's TrackIdle). Not the viewer's
        // (OpenWatchMenu, the web player's OPTIONS), nor while the player plays on from REWIND.
        static bool DemosMenu(CommandGui *gui, bool *menu, bool *options)
        {
            const bool m = g_watching && !g_rewound && gui && gui->menuBox.bOpen && !g_watchMenu;
            const bool o = g_watching && !g_rewound && gui && gui->optionsBox.bOpen && !g_watchOptions;
            if (menu) *menu = m;
            if (options) *options = o;
            return m || o;
        }

        bool HideDemosMenu(CommandGui *gui, bool hide)
        {
            // (While drawing: closed, and the game not paused by it, so FTL draws neither the menu nor PAUSED for it;
            // open again after.)
            static bool menu = false, options = false, menuPause = false;
            if (hide)
            {
                if (!DemosMenu(gui, &menu, &options)) return false;
                menuPause = gui->menu_pause;
                if (menu) gui->menuBox.bOpen = false;
                if (options) gui->optionsBox.bOpen = false;
                gui->menu_pause = false;
                return true;
            }
            if (menu) gui->menuBox.bOpen = true;
            if (options) gui->optionsBox.bOpen = true;
            gui->menu_pause = menuPause;
            menu = options = false;
            return true;
        }

        // A look begun: the demo's menu closed in it (its undo opens it again), so that the viewer's clicks reach what
        // they click (FTL gives them to an open window first) and their own menu can open.
        static void CloseDemosMenu()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            bool menu = false, options = false;
            if (!DemosMenu(gui, &menu, &options)) return;
            if (menu) gui->menuBox.bOpen = false;
            if (options) gui->optionsBox.bOpen = false;
            gui->menu_pause = false;
            Log("Player: the demo's pause menu closed in the look at tick %u", Input::RunTick());
        }

        static bool AsideOpen(CommandGui *gui)
        {
            for (FocusWindow *window : gui->focusWindows)
            {
                if (window && window->bOpen && SetAsideable(gui, window)) return true;
            }
            return false;
        }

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
        static bool PointerOn(std::initializer_list<const Style::Box *> boxes)
        {
            for (const Style::Box *b : boxes)
            {
                if (b->w > 0.f && g_pointerX >= b->x - 3.f && g_pointerX <= b->x + b->w + 3.f && g_pointerY >= b->y - 3.f &&
                    g_pointerY <= b->y + b->h + 3.f)
                    return true;
            }
            return false;
        }

        static bool PointerOnBar()
        {
            float end = g_retracted || g_retractedByLook ? BAR_X + W_HANDLE : BarEnd();
            if (!g_barHidden && g_pointerX >= BAR_X - 6.f && g_pointerX <= end + 6.f && g_pointerY >= g_barY - 26.f && g_pointerY <= g_barY + H + 6.f)
                return true;
            return PointerOn({&g_viewButton, &g_sensorsButton, &g_mapViewButton, &g_mapFullButton, &g_mapSwitchButton, &g_sectorClose, &g_previewBackButton});
        }

        // ... or on REWIND.
        static bool PointerOnControls()
        {
            return PointerOnBar() || g_windowPlaces.held || OnWindow(0, g_pointerX, g_pointerY) || OnWindow(1, g_pointerX, g_pointerY) ||
                   PointerOn({&g_clipButton, &g_outcomesButton, &g_hitsButton, &g_outcomesClose, &g_hitsClose}) ||
                   g_rewindButton.Contains(g_pointerX, g_pointerY);
        }

        // Paused by the viewer (no seek), one cursor: FTL's, at the viewer's pointer (a look's or not yet), plain; over
        // Rewind's controls the viewer's dot instead. Playing, two: FTL's is the recorded mouse, the dot the viewer's.
        bool ViewerCursor(int &x, int &y)
        {
            if (!g_watching || !g_paused || g_seek != Seek::None || g_rewound || g_verifying || g_pointerX < 0) return false;
            x = g_pointerX;
            y = g_pointerY;
            return true;
        }

        bool HideGameCursor()
        {
            int x, y;
            // (Nor the demo's pointer in its own menu, unseen: DemosMenu.)
            if (!g_looking && DemosMenu(G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr)) return true;
            return (g_looking || ViewerCursor(x, y)) && PointerOnControls();
        }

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

        // The ship's screens, the store or the star map (the beacon map, the sector map, a sector's preview) open, and
        // the look opened it (not the demo's: those stay as they are; but the sector map or a preview the viewer shows
        // in the demo's own map is theirs).
        static bool LookScreenOpen()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!g_looking || !gui) return false;
            for (FocusWindow *window : {(FocusWindow *)&gui->shipScreens, (FocusWindow *)&gui->storeScreens, (FocusWindow *)gui->starMap})
            {
                if (window && window->bOpen && !(g_lookWindows & WindowBit(gui, window))) return true;
            }
            return gui->starMap && gui->starMap->bOpen && (g_sectorView || g_preview >= 0);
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
            // (Away while the ship's screens, the store or the map are open over them: greyed, they come back as it closes.)
            Style::Look look = g_retractedByLook                          ? Style::Look::Off
                               : g_handle.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover
                                                                          : Style::Look::Idle;
            Style::Button(BAR_X, g_barY, W_HANDLE, H, "", 12, look);
            GL_Color ink = Style::ButtonText();
            int cx = (int)(BAR_X + W_HANDLE / 2.f), cy = (int)(g_barY + H / 2.f);
            if (Retracted()) CSurface::GL_DrawTriangle(Point(cx - 2, cy - 5), Point(cx + 3, cy), Point(cx - 2, cy + 5), ink);
            else CSurface::GL_DrawTriangle(Point(cx + 2, cy - 5), Point(cx + 2, cy + 5), Point(cx - 3, cy), ink);
        }

        static void RenderBar(bool behind);
        static void RenderWindowButtons(bool behind);
        static void RenderViewerWindows(CommandGui *gui);
        static void RenderPausedMarks();
        static void OpenViewerMap();
        static bool DemosWindow(CommandGui *gui, FocusWindow *window);

        // The bar isn't there: hidden (B, OPTIONS' hide_bar: the keys alone), or not yet, while the demo starts and its time
        // line is prepared (that is waited through, or stopped).
        static bool BarOff()
        {
            return g_barHidden || g_seek == Seek::ToRun || g_preparing || g_prepareBack || g_prepareAgain || g_prepareResume != Input::NO_ACTION;
        }

        static void ClearControls(bool all = true)
        {
            if (all) g_outcomesButton.w = g_hitsButton.w = g_side.w = 0.f;   // (else drawn apart from the bar: RenderWindowButtons)
            g_handle.w = g_previous.w = g_play.w = g_next.w = g_secondBackButton.w = g_secondButton.w = g_speedButton.w = g_runSpeedButton.w = g_skipButton.w = g_line.w = 0.f;
            g_skipPlace.w = g_reportButton.w = g_outOfStepClose.w = g_clipButton.w = 0.f;
        }

        // With FTL's own controls at the top (CommandGui draws them, dimmed while one of its windows is open, before
        // the window: FTLButton::OnRender's hook below): REWIND, and the controls while a window has them behind it
        // (not while the pointer is on them, CLIP among them: then they are drawn in front, Render). "?" and "%" stay
        // behind it with FTL's own at the crew list.
        void RenderWithHud()
        {
            if (!g_watching) return;
            const UnderWindows under;
            RenderRewindButton();
            if (g_rewound || !WindowOpen()) return;
            RenderWindowButtons(true);
            if (!g_barDrawn && !PointerOnBar() && !PointerOn({&g_clipButton})) RenderBar(true);
        }

        // The sensors' buttons, with the enemy window as FTL drew it (CombatControl::RenderTarget's hook below):
        // dimmed with it, under FTL's windows; they slide away with the controls.
        // Full sensors: the enemy's missiles and drone parts (the flagship's too), in FTL's own boxes for the player's
        // (statusUI/top_missiles_on.png, top_drones_on.png: their icon, the count in the box's right part, as
        // ShipStatus::RenderResources prints it, font 0 in its colour), side by side under FTL's "Class:" and
        // "Relationship:" at the window's top right, where nothing of the ship is drawn (those lines measured from
        // screenshots: 37 and 53 px below the window's top, their right edge 32 px inside its picture's, the
        // flagship's 479 px from its left). The pictures' drawn parts: missiles x 8-69 of 80, drones 5-66 of 75,
        // both y 4-36 of 40; the count's middle 52 and 49 px from their left, its top 14 px from theirs. The missiles
        // only if a weapon of the ship's takes them (missiles, bombs), the drone parts only if it has drones; the one
        // shown alone at the right.
        static void RenderEnemySupplies()
        {
            if (!g_watching || g_rewound || g_verifying || !g_fullSensors || SeekScreen()) return;
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !gui->combatControl.currentTarget || !gui->combatControl.currentTarget->shipManager) return;
            const CombatControl &combat = gui->combatControl;
            ShipManager *enemy = combat.currentTarget->shipManager;
            static const int WEAPON_SYSTEM = 3, DRONE_SYSTEM = 4;   // (FTL's systems' ids)
            bool showMissiles = false;
            if (enemy->systemKey[WEAPON_SYSTEM] != -1 && enemy->weaponSystem)
            {
                for (const ProjectileFactory *weapon : enemy->weaponSystem->weapons)
                {
                    if (weapon && weapon->blueprint && weapon->blueprint->missiles > 0) showMissiles = true;
                }
            }
            const bool showDrones = enemy->systemKey[DRONE_SYSTEM] != -1 && enemy->droneSystem;
            if (!showMissiles && !showDrones) return;
            const float left = (float)(combat.position.x + combat.boxPosition.x), top = (float)(combat.position.y + combat.boxPosition.y);
            float right = left + 479.f;
            if (!combat.boss_visual)
            {
                GL_Texture *picture = G_->GetResources()->GetImageId("combatUI/box_hostiles2.png");
                right = left + (picture ? (float)picture->width_ : 410.f) - 32.f;
            }
            GL_Texture *missiles = G_->GetResources()->GetImageId("statusUI/top_missiles_on.png");
            GL_Texture *drones = G_->GetResources()->GetImageId("statusUI/top_drones_on.png");
            const std::string m = std::to_string(enemy->GetMissileCount()), d = std::to_string(enemy->GetDroneCount());
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            if (!missiles || !drones)
            {
                // (A game without them.)
                const std::string text = std::string(showMissiles ? "Missiles: " + m : "") + (showMissiles && showDrones ? "    " : "") +
                                         (showDrones ? "Drone parts: " + d : "");
                freetype::easy_printRightAlign(10, right, top + 69.f, text);
                return;
            }
            const float y = top + 62.f;                    // (their drawn part from 66, under the two lines)
            // (4 px between their drawn parts, the right one's drawn part ending at `right`: the drones' 66 of 75, the
            // missiles' 69 of 80.)
            const float dx = right - 67.f, mx = showDrones ? dx - 68.f : right - 70.f;
            const GL_Color white(1.f, 1.f, 1.f, 1.f);
            // (Whole, with the partial blit: the same call in every build.)
            if (showMissiles) CSurface::GL_BlitImagePartial(missiles, mx, y, 80.f, 40.f, 0.f, 1.f, 0.f, 1.f, 1.f, white, false);
            if (showDrones) CSurface::GL_BlitImagePartial(drones, dx, y, 75.f, 40.f, 0.f, 1.f, 0.f, 1.f, 1.f, white, false);
            CSurface::GL_SetColor(GL_Color(0.953f, 1.f, 0.902f, 1.f));
            if (showMissiles) freetype::easy_printCenter(0, mx + 52.f, y + 14.f, m);
            if (showDrones) freetype::easy_printCenter(0, dx + 49.f, y + 14.f, d);
            CSurface::GL_SetColor(white);
        }

        void RenderSensors()
        {
            g_targetDrawn = true;
            RenderEnemySupplies();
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

        // A sector's kind in a word or two, for the sector map's labels: FTL's short name for it ("Pirate Controlled",
        // "Uncharted Nebula", "Engi Homeworlds"; its name where it has none) without the words the map's sectors are
        // too close for: "Pirate", "Nebula", "Engi Home". (FTL's English words: in another language its short name.)
        static std::string SectorKind(Sector *sector)
        {
            std::string name = sector->description.shortName.GetText();
            if (name.empty()) name = sector->description.name.GetText();
            std::istringstream words(name);
            std::string word, out;
            while (words >> word)
            {
                if (word == "Sector" || word == "Controlled" || word == "Uncharted" || word == "The") continue;
                if (word == "Homeworlds") word = "Home";
                out += (out.empty() ? "" : " ") + word;
            }
            return out.empty() ? name : out;
        }

        void SwapPreviewHome(StarMap *map)
        {
            if (!g_watching || g_preview < 0 || !g_homeSector || g_homeSectorCount > (int)map->sectors.size()) return;
            std::swap(map->currentSector, g_homeSector);
            std::swap(map->worldLevel, g_homeWorldLevel);
            for (int i = 0; i < g_homeSectorCount; ++i)
            {
                Sector *sector = map->sectors[i];
                if (!sector) continue;
                std::swap(sector->visited, g_homeVisited[i]);
                std::swap(sector->reachable, g_homeReachable[i]);
            }
        }

        void PaleLinks(bool due) { g_paleLinksDue = due && g_watching && !g_rewound; }

        bool PaleLinksDue()
        {
            const bool due = g_paleLinksDue;
            g_paleLinksDue = false;
            return due;
        }

        void HudShake(float x, float y)
        {
            g_shakeX = x;
            g_shakeY = y;
        }

        // Full information on the sector map: every sector's kind by it (SectorKind), in the colour of FTL's dot for
        // its type; no pointer needed, nor FTL's names of the next sectors (StarMap::RenderSectorName's hook): each
        // is named already. Under its dot; where that would run into a label placed before (left to right), above
        // it, else a row further down, else a row further up. Drawn only.
        static void RenderSectorNames(StarMap *map)
        {
            static const GL_Color civilian(0.55f, 0.95f, 0.55f, 1.f), hostile(1.f, 0.5f, 0.45f, 1.f), nebula(0.8f, 0.65f, 1.f, 1.f),
                other(1.f, 1.f, 1.f, 1.f);
            static const float ROW = 12.f, ROWS[] = {7.f, -19.f, 20.f, -32.f};   // (from the dot's centre)
            std::vector<Sector *> order;
            for (Sector *sector : map->sectors)
            {
                if (sector) order.push_back(sector);
            }
            std::stable_sort(order.begin(), order.end(), [](const Sector *a, const Sector *b) { return a->location.x < b->location.x; });
            std::vector<Style::Box> placed;
            for (Sector *sector : order)
            {
                std::string text = SectorKind(sector);
                const GL_Color &color = sector->type == 0 ? civilian : sector->type == 1 ? hostile : sector->type == 2 ? nebula : other;
                const float cx = (float)(SECTOR_MAP_AT.x + sector->location.x), cy = (float)(SECTOR_MAP_AT.y + sector->location.y);
                const float w = (float)freetype::easy_measureWidth(8, text) + 6.f;
                Style::Box label(cx - w / 2.f, cy + ROWS[0], w, ROW);
                for (float row : ROWS)
                {
                    const Style::Box at(cx - w / 2.f, cy + row, w, ROW);
                    bool free = true;
                    for (const Style::Box &other : placed)
                    {
                        if (at.x < other.x + other.w + 2.f && other.x < at.x + at.w + 2.f && at.y < other.y + other.h + 1.f && other.y < at.y + at.h + 1.f)
                            free = false;
                    }
                    if (!free) continue;
                    label = at;
                    break;
                }
                placed.push_back(label);
                CSurface::GL_DrawRect(label.x, label.y, label.w, label.h, GL_Color(0.f, 0.f, 0.f, 0.7f));
                CSurface::GL_SetColor(color);
                freetype::easy_printCenter(8, cx, label.y, text);
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // FTL's NEXT SECTOR on the beacon map at the sector's exit, under (x, y): for the viewer, the sector map drawn in
        // the beacon map's place, as SECTOR MAP (FTL's own would choose the next sector, in the demo's game).
        static bool NextSectorAt(int x, int y)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            StarMap *map = gui ? gui->starMap : nullptr;
            if (!g_watching || g_rewound || !map || !map->bOpen || map->bChoosingNewSector || g_sectorView || !map->currentLoc ||
                !map->currentLoc->beacon)
                return false;
            const Globals::Rect &r = map->endButton.hitbox;   // (from the map's place)
            const int left = map->position.x + r.x, top = map->position.y + r.y;
            return x >= left && x < left + r.w && y >= top && y < top + r.h;
        }

        // The star map's buttons, at its top right over the map, drawn with it: PLAYER'S VIEW
        // or FULL INFO (M): every beacon's store, ship, hazard and distress signal, as on a map revealed, and every
        // sector's name; and SECTOR MAP or BEACON MAP: the whole sector map drawn in the beacon map's place (drawn
        // only: the game's map stays the beacon map), which the player only opens at a sector's exit. Under the
        // pointer, their line of text; on the sector map, the name of the sector under it (with full information every
        // sector's kind instead, RenderSectorNames: no name under the pointer). Not while the player plays on (REWIND).
        void RenderMapButtons(StarMap *map)
        {
            g_mapDrawn = true;
            g_mapViewButton.w = g_mapFullButton.w = g_mapSwitchButton.w = g_sectorClose.w = g_previewBackButton.w = 0.f;
            if (!g_watching || g_rewound || SeekScreen() || !map->bOpen) return;
            bool sectors = map->bChoosingNewSector || g_sectorView;
            float right, top;
            MapCorner(map, sectors, right, top);
            // (At the sector's exit beacon FTL's NEXT SECTOR takes the beacon map's top right: they go left of it,
            // between it and the map's title, and NEXT SECTOR is SECTOR MAP's: NextSectorAt.)
            const bool atExit = !sectors && map->currentLoc && map->currentLoc->beacon;
            if (atExit)
            {
                const Globals::Rect &end = map->endButton.hitbox;   // (from the map's place)
                right = (float)(map->position.x + end.x) - 10.f;
                top = (float)(map->position.y + end.y) + std::floor(((float)end.h - SENSORS_H) / 2.f);
            }
            float x = right;
            if (!map->bChoosingNewSector && !atExit)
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
            if (g_mapViewButton.Contains(g_pointerX, g_pointerY)) hint = "What the player knew of the beacons and sectors" + Hk(Controls::WATCH_MAP);
            else if (g_mapFullButton.Contains(g_pointerX, g_pointerY)) hint = "Every beacon's store, ship, hazard and distress signal; every sector's name" + Hk(Controls::WATCH_MAP);
            else if (g_mapSwitchButton.Contains(g_pointerX, g_pointerY))
                hint = g_sectorView ? "Back to the beacon map" : "The sector map, all of it (a click on a sector shows its beacons)";
            else if (g_previewBackButton.Contains(g_pointerX, g_pointerY)) hint = "The demo's own sector again, as it was";
            else if (NextSectorAt(g_pointerX, g_pointerY)) hint = "The sector map, all of it (a click on a sector shows its beacons)";
            const GL_Color white(1.f, 1.f, 1.f, 1.f);
            if (!hint.empty())
            {
                float w = (float)freetype::easy_measureWidth(10, hint) + 12.f;
                Style::Label(right - w, top + SENSORS_H + 4.f, 18.f, hint, 10, white);
            }
            if (sectors && g_fullMap) RenderSectorNames(map);
            else if (sectors && !(g_looking && map->bChoosingNewSector))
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
        // with REPORT, which shows the report's folder (WriteReport), and an X, which puts the notice away for
        // this stretch (the log's line and REWIND's hint still say so). Returns its top.
        static float RenderOutOfStep(float bottom, bool draw = true)
        {
            if (draw) g_reportButton.w = g_outOfStepClose.w = 0.f;
            if (!g_playOnOutOfStep || g_outOfStepClosed == g_outOfStepAt || g_seek != Seek::None || SeekScreen()) return bottom;
            if (!g_stepNotice) return bottom;   // (OPTIONS alone decides, under other rules too)
            const GL_Color red(1.f, 0.3f, 0.25f, 1.f), white(1.f, 1.f, 1.f, 1.f);
            const float width = 440.f, buttonW = 78.f;
            const bool report = g_reported > 0 && !Web::ViewOnly();   // (the web player's: no folder to show)
            // (Until the demo's next save: a checkpoint is taken where the run is calm after one of FTL's own saves,
            // which may be minutes on, so the notice says when.)
            uint32_t until = Input::NO_ACTION;
            for (const auto &c : Input::Checkpoints())
            {
                if (c.first <= Input::RunTick()) continue;
                until = c.first;
                break;
            }
            std::string text = "From " + Clock(LineTime(g_outOfStepAt)) + " the game may differ from the run that was played, " +
                               (until != Input::NO_ACTION ? "until the demo's next checkpoint, at " + Clock(LineTime(until)) + "."
                                                          : std::string("to the demo's end."));
            text += " REWIND waits until then.";
            if (report) text += " A report is ready to send in: REPORT shows its folder.";
            const float closeW = Style::CLOSE_SIZE, textW = width - 24.f - (report ? buttonW : closeW) - 8.f;
            const float buttonsH = closeW + (report ? 6.f + H : 0.f);   // (the X, REPORT under it)
            const float h = std::max(buttonsH + 12.f, freetype::easy_measurePrintLines(10, 0.f, 0.f, (int)textW, text).y + 30.f);
            const float x = LeftOf(bottom, h + 6.f), y = bottom - h - 6.f;
            if (!draw) return y;   // (where it will be)
            CSurface::GL_DrawRect(x, y, width, h, GL_Color(0.f, 0.f, 0.f, 0.8f));
            CSurface::GL_DrawRect(x, y, 3.f, h, red);
            CSurface::GL_SetColor(red);
            freetype::easy_print(12, x + 12.f, y + 6.f, "OUT OF STEP");
            CSurface::GL_SetColor(GL_Color(1.f, 0.85f, 0.82f, 1.f));
            freetype::easy_printAutoNewlines(10, x + 12.f, y + 24.f, (int)textW, text);
            if (report)
            {
                g_reportButton = Style::Box{x + width - buttonW - 8.f, y + 6.f + closeW + 6.f, buttonW, H};
                const Style::Box &b = g_reportButton;
                Style::Button(b.x, b.y, b.w, b.h, "REPORT", 12, b.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover : Style::Look::Idle);
            }
            g_outOfStepClose = Style::Box{x + width - closeW - 8.f, y + 6.f, closeW, closeW};
            Style::CloseButton(g_outOfStepClose.x, g_outOfStepClose.y, g_outOfStepClose.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover : Style::Look::Idle);
            CSurface::GL_SetColor(white);
            return y;
        }

        // Before the game's cursor: the controls (unless a window has them behind it), the note, the log panel, the
        // rings of the recorded clicks; while a run is recorded, a note just written.
        static void RenderControls()
        {
            g_outcomesClose.w = g_hitsClose.w = g_windowAt[0].w = g_windowAt[1].w = 0.f;   // (each with its window)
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
                // (While the player plays on, the game as it is played: nothing of the player's but REWIND, no log
                // panel.)
                ClearControls();
                g_barDrawn = g_logDrawn = false;
                RenderRewindHint();
                return;
            }
            RenderPausedMarks();   // (under the controls: the bar in front of a window is in front of its outline too)
            if (!g_barDrawn && BossWindow() && !PointerOnBar())
            {
                // (Behind the flagship's window: drawn as far as its left edge, over FTL's own controls as always.)
                const CombatControl &combat = G_->GetWorld()->commandGui->combatControl;
                CSurface::GL_PushScissor(0, 0, std::max(0, combat.position.x + combat.boxPosition.x), 720);
                RenderBar(true);
                CSurface::GL_PopScissor();
            }
            else if (!g_barDrawn) RenderBar(false);
            RenderWindowButtons(false);
            g_barDrawn = g_sideDrawn[0] = g_sideDrawn[1] = false;   // (the next frame's)
            RenderRewindHint();
            RenderNote();
            float logBottom = RenderOutOfStep(NoteTop());
            for (float top : {Fights::LeftTop(), Choices::LeftTop()})
            {
                if (top > 0.f) logBottom = std::min(logBottom, top - 6.f);
            }
            if (!g_logDrawn) RenderInputLog(logBottom);   // (under FTL's windows if it could be: RenderLogUnder)
            g_logDrawn = false;
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            RenderRings();
            g_shakeX = g_shakeY = 0.f;   // (the next frame's, as FTL draws its controls)
        }

        void Render()
        {
            {
                const UnderWindows under;   // (by where they were drawn a frame ago)
                RenderControls();
            }
            // (The outcomes and the hit probabilities in front of everything: FTL's windows, the controls, the marks of the
            // demo's clicks. Not over the viewer's own menu, and gone while a seek runs.)
            Choices::Render();
            Fights::Render();
            RenderSideHint();
        }

        // FTL's own outlines (1.6.9's pictures, measured from screenshots): each shape's edge pixels, outermost, in
        // order round it, from the place it's drawn at.
        struct Corner { short x, y; };
        // SHIP (from its hitbox) and JUMP (the FTL drive's button, from its hitbox: the frame round it, not "FTL Drive"
        // over it).
        static const Corner SHIP_OUTLINE[] = {{6, 4}, {55, 4}, {60, 9}, {60, 39}, {55, 44}, {6, 44}, {1, 39}, {1, 9}};
        static const Corner JUMP_OUTLINE[] = {{1, -6}, {72, -6}, {78, 0}, {78, 28}, {72, 34}, {1, 34}, {-5, 28}, {-5, 0}};
        // The star map (from StarMap::position): the beacon map (its title, the sector's bar and CANCEL under it), and
        // the sector map drawn in it (smaller, CLOSE under it).
        static const Corner BEACON_MAP_OUTLINE[] = {{12, 0}, {739, 0}, {751, 12}, {751, 521}, {729, 543}, {729, 572}, {722, 579},
                                                    {594, 579}, {588, 573}, {588, 542}, {579, 533}, {485, 533}, {457, 561}, {5, 561},
                                                    {0, 556}, {0, 12}};
        static const Corner SECTOR_MAP_OUTLINE[] = {{37, 135}, {579, 135}, {591, 147}, {591, 449}, {569, 471}, {569, 502}, {563, 508},
                                                    {460, 508}, {453, 501}, {453, 472}, {442, 461}, {37, 461}, {25, 449}, {25, 147}};
        // The ship's screens (from FocusWindow::position): the tabs' tops (SYSTEMS, CREW, CARGO: left and right end), and
        // the frame from its top right corner round to its left side, per tab shown (UNDO under the systems only; the
        // small notches where its panels meet).
        static const int TAB_TOPS[3][2] = {{32, 85}, {125, 165}, {205, 261}};
        static const Corner FRAME_SYSTEMS[] = {{583, 41}, {593, 51}, {593, 282}, {587, 288}, {587, 290}, {593, 296}, {593, 455}, {575, 474},
                                               {575, 503}, {568, 510}, {434, 510}, {428, 504}, {428, 473}, {418, 463}, {293, 463}, {286, 457},
                                               {280, 463}, {146, 463}, {136, 473}, {136, 504}, {130, 510}, {33, 510}, {26, 503}, {26, 474},
                                               {7, 455}, {7, 296}, {13, 290}, {13, 288}, {7, 282}};
        static const Corner FRAME_CREW[] = {{583, 41}, {593, 51}, {593, 455}, {575, 474}, {575, 503}, {568, 510}, {434, 510}, {428, 504},
                                            {428, 473}, {418, 463}, {15, 463}, {7, 455}};
        static const Corner FRAME_CARGO[] = {{583, 41}, {593, 51}, {593, 146}, {588, 151}, {588, 155}, {593, 160}, {593, 256}, {587, 262},
                                             {587, 264}, {593, 270}, {593, 455}, {575, 474}, {575, 503}, {568, 510}, {434, 510}, {428, 504},
                                             {428, 473}, {418, 463}, {304, 463}, {297, 457}, {291, 463}, {15, 463}, {7, 455}, {7, 270},
                                             {13, 264}, {13, 262}, {7, 256}, {7, 160}, {13, 154}, {13, 152}, {7, 146}};

        struct Vec { float x, y; };

        static void AddCorners(std::vector<Vec> &shape, const Corner *corners, size_t n, float x, float y)
        {
            for (size_t i = 0; i < n; ++i) shape.push_back(Vec{x + corners[i].x + 0.5f, y + corners[i].y + 0.5f});   // (the pixels' centres)
        }

        template <size_t N> static std::vector<Vec> Shape(const Corner (&corners)[N], float x, float y)
        {
            std::vector<Vec> shape;
            AddCorners(shape, corners, N, x, y);
            return shape;
        }

        static void GlimmerShape(const std::vector<Vec> &shape, float out = 1.5f, float in = 3.5f);
        // A window's (the ship's screens, the star map): outside its edge, its own border and corners left whole
        // (the band from 2.5 to 6 px past the edge's pixels, its dark rims to 0.5 and 8).
        static const float WINDOW_OUT = 6.f, WINDOW_IN = -2.5f;

        // The ship's screens' outline: one line round the whole window, whichever tab is shown. Over the three tabs' tops
        // (each tab's sides at 45°: two tabs side by side meet in a notch between them; the first one's left side down
        // to the frame's left edge, the last one's right side down to the frame's top), then the frame per tab shown.
        static void GlimmerShipScreens(const TabbedWindow &screens)
        {
            const float x = (float)((const FocusWindow &)screens).position.x, y = (float)((const FocusWindow &)screens).position.y;
            const unsigned shown = std::min(screens.currentTab, 2u);
            std::vector<Vec> frame;
            const Corner leftSide[] = {{7, (short)(TAB_TOPS[0][0] - 7)}};
            AddCorners(frame, leftSide, 1, x, y);
            for (unsigned tab = 0; tab < 3; ++tab)
            {
                const short l = (short)TAB_TOPS[tab][0], r = (short)TAB_TOPS[tab][1];
                const Corner top[] = {{l, 0}, {r, 0}};
                AddCorners(frame, top, 2, x, y);
                if (tab == 2) break;
                const short half = (short)((TAB_TOPS[tab + 1][0] - r) / 2);   // (this one's right side meets the next one's left)
                const Corner notch[] = {{(short)(r + half), half}};
                AddCorners(frame, notch, 1, x, y);
            }
            const Corner rightSide[] = {{(short)(TAB_TOPS[2][1] + 41), 41}};
            AddCorners(frame, rightSide, 1, x, y);
            if (shown == 0) AddCorners(frame, FRAME_SYSTEMS, sizeof(FRAME_SYSTEMS) / sizeof(Corner), x, y);
            else if (shown == 1) AddCorners(frame, FRAME_CREW, sizeof(FRAME_CREW) / sizeof(Corner), x, y);
            else AddCorners(frame, FRAME_CARGO, sizeof(FRAME_CARGO) / sizeof(Corner), x, y);
            GlimmerShape(frame, WINDOW_OUT, WINDOW_IN);
        }

        // The windows the viewer opened (a look's; FTL's own drawn already): outlined in the shimmer, apart from the
        // demo's own. The ship's screens (their place, FocusWindow::position, and the tab shown), the star map (its own
        // place, StarMap::position: the beacon map, or the sector map drawn in it); the sector map or a sector's
        // preview the viewer shows in the demo's own map, too.
        static void RenderViewerWindows(CommandGui *gui)
        {
            const FocusWindow *screens = (FocusWindow *)&gui->shipScreens;
            if (screens->bOpen && !DemosWindow(gui, (FocusWindow *)screens)) GlimmerShipScreens(gui->shipScreens);
            StarMap *map = gui->starMap;
            if (map && map->bOpen && (!DemosWindow(gui, (FocusWindow *)map) || g_sectorView || g_preview >= 0))
            {
                const float x = (float)map->position.x, y = (float)map->position.y;
                GlimmerShape(map->bChoosingNewSector || g_sectorView ? Shape(SECTOR_MAP_OUTLINE, x, y) : Shape(BEACON_MAP_OUTLINE, x, y),
                             WINDOW_OUT, WINDOW_IN);
            }
        }

        // The demo paused by the viewer (not a seek, REWIND's play, the main menu): what it shows is the viewer's to
        // look at, which the frame and the pause sign say, apart from a pause of the demo's own player (FTL's PAUSED).
        bool PausedForViewer()
        {
            return g_watching && g_paused && !g_rewound && !g_leaving && !g_verifying && g_seek == Seek::None && !SeekScreen() &&
                   !G_->GetCApp()->menu.bOpen && Input::RunTick() >= g_runStart;
        }

        // Light blue fading to white and back, slowly (`phase`: apart from another piece's).
        static GL_Color Glimmer(float phase = 0.f, float alpha = 1.f)
        {
            const float t = (float)(0.5 + 0.5 * std::sin(RealMs() / 950.0 + phase));
            return GL_Color(0.4f + 0.6f * t, 0.72f + 0.28f * t, 1.f, alpha * (0.8f + 0.2f * t));
        }

        // A closed shape's points moved `d` outward (inward if negative), mitred at its corners (`shape` round it
        // either way).
        static std::vector<Vec> Offset(const std::vector<Vec> &shape, float d)
        {
            const size_t n = shape.size();
            float area = 0.f;
            for (size_t i = 0; i < n; ++i) area += shape[i].x * shape[(i + 1) % n].y - shape[(i + 1) % n].x * shape[i].y;
            const float side = area >= 0.f ? 1.f : -1.f;   // (clockwise on the screen, y down: (dy, -dx) points out)
            std::vector<Vec> normals(n), moved(n);
            for (size_t i = 0; i < n; ++i)
            {
                const Vec &a = shape[i], &b = shape[(i + 1) % n];
                const float dx = b.x - a.x, dy = b.y - a.y, length = std::max(1e-3f, std::sqrt(dx * dx + dy * dy));
                normals[i] = Vec{side * dy / length, -side * dx / length};
            }
            for (size_t i = 0; i < n; ++i)
            {
                const Vec &n0 = normals[(i + n - 1) % n], &n1 = normals[i];
                const float k = std::max(0.25f, 1.f + n0.x * n1.x + n0.y * n1.y);   // (the mitre, kept short at sharp corners)
                moved[i] = Vec{shape[i].x + d * (n0.x + n1.x) / k, shape[i].y + d * (n0.y + n1.y) / k};
            }
            return moved;
        }

        static Point Pixel(const Vec &v) { return Point((int)std::lround(v.x), (int)std::lround(v.y)); }

        static void Quad(const Vec &a, const Vec &b, const Vec &c, const Vec &d, const GL_Color &color)
        {
            CSurface::GL_DrawTriangle(Pixel(a), Pixel(b), Pixel(c), color);
            CSurface::GL_DrawTriangle(Pixel(a), Pixel(c), Pixel(d), color);
        }

        // A closed shape's outline in the viewer's shimmer, over FTL's own: a band from `out` past the centres of the
        // edge's pixels to `in` inside them (FTL's line, thicker), dark-rimmed on both sides, its colour fading between
        // light blue and white (Glimmer).
        static void GlimmerShape(const std::vector<Vec> &shape, float out, float in)
        {
            const size_t n = shape.size();
            if (n < 3) return;
            const float rim = 2.f;
            const std::vector<Vec> darkOut = Offset(shape, out + rim), darkIn = Offset(shape, -(in + rim)), bandOut = Offset(shape, out),
                                   bandIn = Offset(shape, -in);
            const GL_Color dark(0.f, 0.f, 0.f, 0.8f), band = Glimmer(0.f, 0.95f);
            for (size_t i = 0; i < n; ++i) Quad(darkOut[i], darkOut[(i + 1) % n], darkIn[(i + 1) % n], darkIn[i], dark);
            for (size_t i = 0; i < n; ++i) Quad(bandOut[i], bandOut[(i + 1) % n], bandIn[(i + 1) % n], bandIn[i], band);
        }

        // Paused by the viewer: the frame round the game (OPTIONS' pause_frame), the pause sign at the top right, and
        // what they can open (SHIP, JUMP) outlined while nothing of FTL's covers them; the screens they opened
        // themselves (a look's: the ship's screens, the star map) outlined too, the demo's own not. Each over FTL's
        // own outline, in its shape.
        static void RenderPausedMarks()
        {
            if (!PausedForViewer()) return;
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (g_pauseFrame)
            {
                // (The screen's edge: the band from it inward.)
                const Corner screen[] = {{0, 0}, {1279, 0}, {1279, 719}, {0, 719}};
                GlimmerShape(Shape(screen, 0.f, 0.f), 0.5f, 3.5f);
            }
            // (The sign: two bars, dark-edged, in the shimmer.)
            const float sx = 1280.f - 34.f, sy = 10.f;
            for (int bar = 0; bar < 2; ++bar)
            {
                Rect(sx + bar * 10.f - 1.f, sy - 1.f, 7.f, 20.f, GL_Color(0.f, 0.f, 0.f, 0.8f));
                Rect(sx + bar * 10.f, sy, 5.f, 18.f, Glimmer(1.5f));
            }
            if (!gui) return;
            // (Not under FTL's menu or game over screen; not while the demo has its own ship's screens or star map open:
            // the viewer's can't open then. While the ship jumps too: Rewind draws the viewer's, RenderJumpWindow.)
            const bool covered = ((gui->menuBox.bOpen || gui->optionsBox.bOpen) && !DemosMenu(gui)) || gui->gameOverScreen.bOpen || g_watchMenu ||
                                 DemosWindow(gui, (FocusWindow *)&gui->shipScreens) || (gui->starMap && DemosWindow(gui, (FocusWindow *)gui->starMap));
            if (!covered)
            {
                // (Moved as FTL shakes its controls this frame: a hit on the ship, a seek's landing.)
                const Globals::Rect &ship = gui->upgradeButton.hitbox, &jump = gui->ftlButton.hitbox;
                GlimmerShape(Shape(SHIP_OUTLINE, (float)ship.x + g_shakeX, (float)ship.y + g_shakeY));
                GlimmerShape(Shape(JUMP_OUTLINE, (float)jump.x + g_shakeX, (float)jump.y + g_shakeY));
            }
            RenderViewerWindows(gui);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // Under FTL's two buttons at the crew list (save and return to stations), as large as they are, in Rewind's own
        // button style, a shade cooler than those of the controls: one for each window that a viewer opens and closes, "?"
        // what an event's choices bring, "%" the hit probabilities; and CLIP below them, as wide as both: grey while it
        // can't be used (a seek, the run not under way), its body red while a clip runs, with its length so far. They stay
        // when the controls slide away.
        static void SideButton(const Style::Box &b, Style::Look look, const GL_Color &tint, float much)
        {
            Style::Button(b.x, b.y, b.w, b.h, "", 12, look);
            if (look == Style::Look::Hover || look == Style::Look::Off) return;   // (as every button's)
            Style::CutRect(b.x + 5.f, b.y + 5.f, b.w - 10.f, b.h - 10.f, 2.f, Style::Mix(Style::ButtonBody(Style::Look::Idle), tint, much));
        }

        // "?" and "%" while their window is on: pressed in, the body as dark as the lines of FTL's frames, darker still at its
        // top and left, where the rim's shadow falls; under the mouse the rim is FTL's yellow. The colour of the symbol on it.
        static GL_Color SideButtonOn(const Style::Box &b, bool hover)
        {
            const GL_Color dark = Style::FrameLine(), black(0.f, 0.f, 0.f, 1.f), yellow = Style::ButtonBody(Style::Look::Hover);
            Style::CutRect(b.x, b.y, b.w, b.h, 4.f, hover ? yellow : Style::ButtonBody(Style::Look::Idle));
            Style::CutRect(b.x + 3.f, b.y + 3.f, b.w - 6.f, b.h - 6.f, 3.f, Style::Mix(dark, black, 0.55f));
            Style::CutRect(b.x + 6.f, b.y + 6.f, b.w - 9.f, b.h - 9.f, 2.f, dark);
            return hover ? yellow : GL_Color(0.55f, 1.f, 0.51f, 1.f);
        }

        // Where they stand: g_side the row of "?" and "%", under FTL's two.
        static bool PlaceSide()
        {
            // (While a seek runs, the crew list of the ticks it goes through isn't what the screen shows.)
            const CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (gui && !gui->crewControl.crewBoxes.empty() && g_seek == Seek::None && !SeekScreen())
            {
                // (What can be clicked of them is 5 px smaller all around than what is seen.)
                const Globals::Rect *const theirs[2] = {&gui->crewControl.saveStations.hitbox, &gui->crewControl.returnStations.hitbox};
                for (int i = 0; i < 2; ++i) g_stations[i] = Style::Box(theirs[i]->x - 5.f, theirs[i]->y - 5.f, theirs[i]->w + 10.f, theirs[i]->h + 10.f);
            }
            const Style::Box &save = g_stations[0], &back = g_stations[1];
            g_side.w = 0.f;
            if (save.w <= 0.f || back.w <= 0.f || BarOff() || SeekScreen()) return false;   // (no crew list yet; or a seek's screen)
            const float gap = std::max(2.f, back.x - save.x - save.w), h = save.h;
            g_side = Style::Box(save.x, std::min(save.y + h + gap, g_barY - 26.f - 2.f * h - gap), back.x + back.w - save.x, h);
            return true;
        }

        // "?" and "%", one or both: behind one of FTL's windows, dimmed with its own buttons there, and of no use then; but not
        // beside an event's box, which leaves them free: there they come forward under the mouse. (`behind`: the part that is
        // drawn before the window.)
        static void RenderWindowButtons(bool behind)
        {
            if (!PlaceSide())
            {
                g_outcomesButton.w = g_hitsButton.w = 0.f;
                return;
            }
            // (The symbols, a digit a pixel: how much of it they cover, in 15ths, so that their edges are soft.)
            static const int ICON = 16;
            static const char *const QUESTION[ICON] = {
                ".....39CD93.....", "....7FFFFFF7....", "...5FFFFFFFF5...", "...DFFA22AFFD...",
                "..1FFE....EFF2..", "...DF9....CFF2..", "...13....3FFF1..", "........3DFFA...",
                ".......7FFFE2...", "......5FFFE3....", "......7FFB1.....", "......1BB1......",
                ".......66.......", "......8FF8......", "......AFFA......", "......3CC3......"};
            static const char *const PERCENT[ICON] = {
                "................", "..7DD91....6D4..", ".9FFFFC...4FF7..", "2FF64EF6.1DFC...",
                "5FC..9F8.BFE2...", "2FF64EF67FF5....", ".9FFFFC4FF8.....", "..7DD93EFB......",
                "......BFE39DD7..", ".....8FF4CFFFFA.", "....5FF85FE46FF2", "...2EFB.7F9..CF5",
                "...CFD1.5FE46FF2", "..7FF4...CFFFFA.", "..4D6....19DD7..", "................"};
            const CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            const bool window = WindowOpen(), event = window && gui->choiceBox.bOpen && Choices::Room();
            const float w = g_stations[0].w, h = g_side.h, y = g_side.y;
            const struct
            {
                Style::Box &box;
                float x;
                const char *const *icon;
                bool on, usable;
            } buttons[2] = {{g_outcomesButton, g_side.x, QUESTION, OutcomesShown(), !window || event},
                            {g_hitsButton, g_side.x + g_side.w - w, PERCENT, g_hitWindow, !window || event}};
            for (int i = 0; i < 2; ++i)
            {
                const auto &b = buttons[i];
                const Style::Box at(b.x, y, w, h);
                b.box = at;
                if (!b.usable) b.box.w = 0.f;   // (not clicked, no hint)
                const bool hover = b.box.Contains(g_pointerX, g_pointerY) && !g_windowPlaces.held;
                if (g_sideDrawn[i] || (behind && hover)) continue;
                g_sideDrawn[i] = true;
                GL_Color ink = Style::FrameLine();
                if (b.on) ink = SideButtonOn(at, hover);
                else SideButton(at, hover ? Style::Look::Hover : Style::Look::Idle, GL_Color(0.45f, 0.74f, 1.f, 1.f), 0.18f);
                // (Pressed in: a pixel lower.)
                const float ix = b.x + std::floor((w - (float)ICON) / 2.f), iy = y + std::floor((h - (float)ICON) / 2.f) + (b.on ? 1.f : 0.f);
                for (int line = 0; line < ICON; ++line)
                {
                    for (int c = 0, run = 1; c < ICON; c += run)
                    {
                        const char at = b.icon[line][c];
                        for (run = 1; c + run < ICON && b.icon[line][c + run] == at;) ++run;
                        if (at == '.') continue;
                        GL_Color color = ink;
                        color.a = (float)(at <= '9' ? at - '0' : at - 'A' + 10) / 15.f;
                        CSurface::GL_DrawRect(ix + (float)c, iy + (float)line, (float)run, 1.f, color);
                    }
                }
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // CLIP, with the bar: behind a window or in front of it as that is.
        static void RenderClipButton()
        {
            const GL_Color cool(0.45f, 0.74f, 1.f, 1.f), red(0.93f, 0.3f, 0.26f, 1.f), lightRed(1.f, 0.52f, 0.46f, 1.f);
            if (PlaceSide() && !Web::ViewOnly())   // (the web player's: watching only)
            {
                const float gap = std::max(2.f, g_side.w - 2.f * g_stations[0].w);
                g_clipButton = Style::Box(g_side.x, g_side.y + g_side.h + gap, g_side.w, g_side.h);   // (grey too: its hint says why)
                const Style::Box &b = g_clipButton;
                const bool usable = CanClip(), hover = usable && b.Contains(g_pointerX, g_pointerY);
                if (g_clipping) SideButton(b, Style::Look::Idle, hover ? lightRed : red, 1.f);
                else SideButton(b, !usable ? Style::Look::Off : hover ? Style::Look::Hover : Style::Look::Idle, cool, 0.18f);
                GL_Color text = Style::ButtonText();
                if (!usable && !g_clipping) text.a = 0.55f;
                CSurface::GL_SetColor(text);
                freetype::easy_printCenter(12, b.x + b.w / 2.f, b.y + std::floor((b.h - Style::LineHeight(12)) / 2.f) + 3.f, "CLIP");
                if (g_clipping)
                {
                    const uint32_t now = g_rewound ? g_rewindTick : g_seek != Seek::None ? g_seekTarget : Input::RunTick();
                    const std::string length = Clock(now > g_clipFrom ? now - g_clipFrom : g_clipFrom - now);
                    const float w = (float)freetype::easy_measureWidth(12, length) + 12.f;
                    Style::Label(std::floor(b.x + (b.w - w) / 2.f), b.y + b.h + 4.f, 18.f, length, 12, lightRed);
                }
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // The X of one of the two windows, on its frame at the top right.
        void WindowClose(bool hits, float x, float y, float w)
        {
            Style::Box &box = hits ? g_hitsClose : g_outcomesClose;
            box = Style::Box(x + w - 12.f - Style::CLOSE_SIZE, y - Style::CLOSE_SIZE / 2.f, Style::CLOSE_SIZE, Style::CLOSE_SIZE);
            Style::CloseButton(box.x, box.y, box.Contains(g_pointerX, g_pointerY) ? Style::Look::Hover : Style::Look::Idle);
        }

        // Where the log and the notices stand on the left, those `room` high: under the buttons at the crew list, or right
        // of them where so many crew leave no room for that.
        static float SideLow()
        {
            if (g_side.w <= 0.f) return 0.f;
            return g_clipButton.w > 0.f ? g_clipButton.y + g_clipButton.h + (g_clipping ? 22.f : 0.f) : g_side.y + g_side.h;
        }
        static float LeftOf(float bottom, float room)
        {
            const float low = SideLow();
            return low > 0.f && bottom - room < low + 6.f ? g_side.x + g_side.w + 10.f : BAR_X;
        }

        static void RenderBar(bool behind)
        {
            g_barDrawn = true;
            ClearControls(false);
            if (BarOff()) return;
            uint32_t now = g_seek != Seek::None ? g_seekTarget : Input::RunTick();
            uint32_t length = Input::PlaybackLength();
            RenderClipButton();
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
            IconButton(g_previous, x, Icon::Previous);
            x += W_ICON + GAP;
            IconButton(g_play, x, g_paused && g_seek == Seek::None ? Icon::Play : Icon::Pause);
            x += W_ICON + GAP;
            IconButton(g_next, x, Icon::Next);
            x += W_ICON + GAP;
            // (OPTIONS' "step": -1S, +1S by default. As wide as their label and a margin, W_SECOND at least: FTL's font
            // 12 draws wider than it measures.)
            const std::string step = StepLabel(g_stepTicks);
            const float wSecond = std::max(W_SECOND, (float)freetype::easy_measureWidth(12, "+" + step) + 20.f);
            Button(g_secondBackButton, x, wSecond, "-" + step, g_seek == Seek::None && now > g_runStart);
            x += wSecond + GAP;
            Button(g_secondButton, x, wSecond, "+" + step, g_seek == Seek::None && now < LastTick());
            x += wSecond + GAP;
            SpeedButton(g_speedButton, x, W_SPEED, SpeedText(ButtonSpeed()), AsRecorded() && ButtonCounts() && !KeyHeld(), Speed::OwnColor());
            x += W_SPEED + GAP;
            if (AsRecorded())
            {
                SpeedButton(g_runSpeedButton, x, W_ICON, "=", RunsSpeed() && !KeyHeld(), Speed::RunColor());
                x += W_ICON + GAP;
            }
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
            // The demo's time and its length right of the line, as wide as the length makes them (the line stays put); over
            // them the sector and the beacon, in the row between the enemy window and FTL's subsystems.
            std::string time = Clock(LineTime(now)) + " / " + Clock(LineTime(length));
            float timeW = (float)freetype::easy_measureWidth(12, Clock(LineTime(length)) + " / " + Clock(LineTime(length))) + 16.f;
            const std::string place = PlaceText(now);
            if (!g_places.empty())
            {
                timeW = std::max(timeW, (float)std::max(freetype::easy_measureWidth(10, "Sector 8 - Beacon 88"), freetype::easy_measureWidth(10, place)) + 16.f);
            }
            float lineW = std::max(120.f, lineEnd - x - GAP - timeW);
            RenderLine(x, lineW, now, LastTick());
            const float timeX = x + lineW + GAP;
            const bool two = !place.empty();
            CSurface::GL_DrawRect(timeX, g_barY + (two ? -4.f : 2.f), timeW, two ? H + 6.f : H - 4.f, GL_Color(0.f, 0.f, 0.f, 0.65f));
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            if (two) freetype::easy_print(10, timeX + 6.f, g_barY - 2.f, place);
            freetype::easy_print(12, timeX + 6.f, g_barY + (two ? 14.f : 8.f), time);
            if (!behind) RenderHint();
            RenderHandle();   // (over what slides past it)
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // The note shown now, on as many lines as it needs in a box that wide, and the box's height for that many.
        static std::vector<std::string> NoteLines(float width) { return Style::Wrap(12, g_noteShown, width - 70.f, 24); }
        static float NoteHeight(size_t lines) { return Style::LineHeight(12) + Style::LinePitch(12) * (float)(std::max<size_t>(1, lines) - 1) + 16.f; }

        // Where the note shown now begins (the input log goes above it), or where one would.
        static float NoteTop()
        {
            float x, y, width;
            double age = RealMs() - g_noteSince;
            Notes::Area(0.f, x, y, width);
            if (age >= g_noteFor || g_noteShown.empty()) return y;
            Notes::Area(NoteHeight(NoteLines(width).size()), x, y, width);
            return y - 6.f;
        }

        // The log panel's clock: real time, but standing still while the viewer has the demo paused (its lines stay
        // as long as it is).
        static double LogNow()
        {
            static double last = -1.0, clock = 0.0;
            const double now = RealMs();
            if (last >= 0.0 && !(g_watching && g_paused && !g_rewound)) clock += now - last;
            last = now;
            return clock;
        }

        static void AddLogged(const std::string &text, const GL_Color &color, uint32_t tick = Input::NO_ACTION)
        {
            if (tick == Input::NO_ACTION) tick = Input::RunTick();
            g_logged.push_back(Logged{Clock(LineTime(tick)) + "  " + text, LogNow(), color, tick});
            if (g_logged.size() > 40) g_logged.erase(g_logged.begin());
            ++g_loggedCount;
        }

        void NoteInput(const std::string &text)
        {
            if (!InputLogShown()) return;
            if (DemosMenu(G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr)) return;   // (in its menu, unseen)
            AddLogged(text, GL_Color(1.f, 0.95f, 0.8f, 1.f));
        }

        // An item's name as the game shows it (its blueprint's title, in the game's language), found without changing
        // anything (the blueprints' maps searched, not FTL's getters, which make what they don't find).
        static std::string Title(const std::string &name)
        {
            BlueprintManager *b = G_->GetBlueprints();
            if (!b) return name;
            // A system by its own table: "drones" is an item's name too (drone parts).
            if (name.compare(0, 7, "system ") == 0)
            {
                auto system = b->systemBlueprints.find(name.substr(7));
                return system != b->systemBlueprints.end() ? system->second.desc.title.GetText() : name.substr(7);
            }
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
            // ("<type> <blueprint>", as the log has its items since 0.55.)
            for (const char *type : {"weapon ", "drone ", "augment ", "item "})
            {
                size_t n = std::strlen(type);
                if (name.compare(0, n, type) == 0 && name.find(' ', n) == std::string::npos) return Title(name.substr(n));
            }
            return name;
        }

        std::string ItemTitle(const std::string &name) { return Title(name); }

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

        // A speed line ("<the key's speed> <its number> <the game's speed>", key 0: speed up and down; a demo of before
        // 0.72 says only what happened).
        static std::string SpeedLine(const Index::LogLine &line)
        {
            const size_t first = line.text.find(' '), second = first == std::string::npos ? first : line.text.find(' ', first + 1);
            if (second == std::string::npos)
                return line.value == Index::SPEED_ON ? "Speed toggled on" : line.value == Index::SPEED_OFF ? "Speed toggled off"
                       : line.value == Index::SPEED_PUSH ? "Speed key pushed" : line.value == Index::SPEED_RELEASE ? "Speed key released"
                                                                                                                : "Speed keys used";
            const std::string speed = line.text.substr(0, first) + "x", key = line.text.substr(first + 1, second - first - 1);
            const bool hold = line.value == Index::SPEED_PUSH || line.value == Index::SPEED_RELEASE;
            const std::string name = key == "0" ? "Speed up, down" : "Speed key " + key + (hold ? " (hold)" : " (toggle)");
            return name + ": " + (line.value == Index::SPEED_PUSH ? speed + " pressed" : line.value == Index::SPEED_RELEASE ? speed + " released"
                                  : line.value == Index::SPEED_ON ? speed + " on" : speed + " off");
        }

        // How a fight ended, from its log line ("<the enemy's blueprint>", then "<how> <ticks>").
        static std::string FightLine(const Index::LogLine &line)
        {
            const std::string how = Index::FightOf(line).how;
            const char *const said = how == "destroyed" ? "the enemy destroyed" : how == "crew" ? "the enemy's crew killed" : how == "fled" ? "left by a jump"
                                     : how == "escaped" ? "the enemy got away" : how == "lost" ? "lost" : "ended in peace";
            return "Fight: " + std::string(said) + (line.value > 0 ? ", " + std::to_string(line.value) + " hull lost" : ", no hull lost");
        }

        // A line of the run's log, as the panel shows it.
        static void NoteRunLog(const Index::LogLine &line)
        {
            if (!g_runLogShown) return;
            if (line.kind == Index::LOG_FOUGHT)
            {
                // (An older demo's second line for one fight.)
                static Index::Fight last = {};
                const Index::Fight fight = Index::FightOf(line);
                const bool twice = Index::LeftTwice(last, fight);
                last = twice ? Index::Fight() : fight;
                if (twice) return;
            }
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
            case Index::LOG_BOUGHT:
                // ("hull 5": the store's repairs.)
                AddLogged((line.text.compare(0, 5, "hull ") == 0 ? "Repaired " + line.text.substr(5) + " hull" : "Bought " + what) +
                              (line.value ? ", " + scrap + " scrap" : ""),
                          gold, line.tick);
                break;
            case Index::LOG_SOLD: AddLogged("Sold " + what + (line.value ? ", " + scrap + " scrap" : ""), gold, line.tick); break;
            case Index::LOG_GAINED: AddLogged("Got " + what, green, line.tick); break;
            case Index::LOG_LOST: AddLogged("Lost " + what, red, line.tick); break;
            case Index::LOG_DIED: AddLogged("Died " + what, red, line.tick); break;
            case Index::LOG_DISMISSED: AddLogged("Dismissed " + what, red, line.tick); break;
            case Index::LOG_CLONED: AddLogged("Cloned " + what, green, line.tick); break;
            case Index::LOG_UPGRADED: AddLogged(Title(line.text) + " upgraded to " + std::to_string(line.value), cyan, line.tick); break;
            case Index::LOG_NOTE: AddLogged("Note: " + line.text, blue); break;
            case Index::LOG_SPEED: AddLogged(SpeedLine(line), gold, line.tick); break;
            case Index::LOG_RENAMED:
            {
                const size_t end = std::min(line.text.find('\n'), line.text.size());
                AddLogged(Title(line.text.substr(0, end)) + " is now called " + (end < line.text.size() ? line.text.substr(end + 1) : std::string()),
                          cyan, line.tick);
                break;
            }
            case Index::LOG_LEFT: AddLogged("Left behind, no room: " + what, red, line.tick); break;
            case Index::LOG_FOUGHT: AddLogged(FightLine(line), line.value > 0 ? red : green, line.tick); break;
            case Index::LOG_MOMENT: AddLogged(Fights::Words(line.value, line.text), gold, line.tick - std::min(line.tick, Fights::Ago(line.text))); break;
            default: break;   // (what a store had for sale: the store is there to see; a fight's shots: DETAILS)
            }
        }

        // The panel's lines from a tick on (after a seek: none of what came before it, unless `keep`).
        static void RunLogFrom(uint32_t tick, bool keep = false)
        {
            g_runLogNext = 0;
            while (g_runLogNext < g_shownLog.size() && g_shownLog[g_runLogNext].tick < tick) ++g_runLogNext;
            if (!keep) g_logged.clear();
        }

        // The input log's lines, the newest at the bottom (`bottom`), on a dark backdrop as wide as the longest; one that
        // is wider than the panel goes on below, under its text (a note, a choice).
        static float RenderInputLog(float bottom)
        {
            if (g_logged.empty() || SeekScreen()) return bottom;
            const int font = 10;
            const float rowHeight = 14.f, maxWidth = 420.f, x = LeftOf(bottom, 6.f * rowHeight + 6.f);
            const size_t most = x > BAR_X || SideLow() <= 0.f ? LOGGED_ROWS : std::min(LOGGED_ROWS, (size_t)((bottom - SideLow() - 12.f) / rowHeight));
            double now = LogNow();
            struct Line
            {
                const Logged *logged;
                std::string clock;                // its time, then its text's rows beside it
                float clockW;
                std::vector<std::string> rows;
            };
            std::vector<Line> shown;
            size_t rows = 0;
            float width = 0.f;
            for (auto it = g_logged.rbegin(); it != g_logged.rend() && shown.size() < LOGGED_SHOWN; ++it)
            {
                if (now - it->at > LOGGED_MS) break;
                Line line;
                line.logged = &*it;
                const size_t text = std::min(it->text.size(), it->text.find("  ") == std::string::npos ? 0 : it->text.find("  ") + 2);
                line.clock = it->text.substr(0, text);
                line.clockW = (float)freetype::easy_measureWidth(font, line.clock);
                line.rows = Style::Wrap(font, it->text.substr(text), maxWidth - line.clockW, most);
                if (!shown.empty() && rows + line.rows.size() > most) break;
                rows += line.rows.size();
                for (const std::string &row : line.rows) width = std::max(width, line.clockW + (float)freetype::easy_measureWidth(font, row));
                shown.push_back(line);
            }
            if (shown.empty()) return bottom;
            width = std::min(width, maxWidth) + 12.f;
            float top = bottom - (float)rows * rowHeight - 6.f;
            float newest = (float)std::min(1.0, std::max(0.0, (LOGGED_MS - (now - shown.front().logged->at)) / 2000.0));
            CSurface::GL_DrawRect(x, top, width, bottom - top, GL_Color(0.f, 0.f, 0.f, 0.6f * newest));
            float y = top + 3.f;
            for (auto it = shown.rbegin(); it != shown.rend(); ++it)
            {
                float alpha = (float)std::min(1.0, std::max(0.0, (LOGGED_MS - (now - it->logged->at)) / 2000.0));
                GL_Color color = it->logged->color;
                color.a = alpha;
                CSurface::GL_SetColor(color);
                freetype::easy_print(font, x + 6.f, y, it->clock);
                for (const std::string &row : it->rows)
                {
                    freetype::easy_print(font, x + 6.f + it->clockW, y, row);
                    y += rowHeight;
                }
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            return top;
        }

        // The log panel under FTL's windows: drawn with FTL's controls, after the weapons' front layer (the last of
        // CommandGui::RenderStatic's controls still dimmed while a window is open), dimmed with them. Above where the note and the out-of-step notice
        // will be drawn (over the windows, Render). Not drawn there this frame (no controls drawn): Render draws it.
        void RenderLogUnder()
        {
            if (!g_watching || g_verifying || g_rewound) return;   // (REWIND's play: no log panel)
            g_logDrawn = true;
            RenderInputLog(RenderOutOfStep(NoteTop(), false));
        }

        // The pause menu's switch for the run's timer while a run is played (recorded), under FTL's menu box: HIDE TIMER
        // while it shows, SHOW TIMER once hidden here (none for a player who never turned the timer on). Its click is
        // the player's own, not the run's: taken before the recorder (TimerSwitch). w 0: not drawn this frame.
        static Style::Box g_timerSwitch;
        static bool g_timerSwitchPressed = false, g_timerSwitched = false;

        static void RenderTimerSwitch()
        {
            g_timerSwitch.w = 0.f;
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (Input::GetMode() != Input::Mode::Record || g_watching || !gui || !gui->menuBox.bOpen || gui->menuBox.confirmDialog.bOpen ||
                gui->menuBox.buttons.empty() || !gui->menuBox.buttons.back())
                return;
            const bool on = Setting("run_timer") == "on";
            if (!on && !g_timerSwitched) return;
            // (As wide as the menu's buttons, under its box: its last button's bottom, then the box's edge.)
            const Globals::Rect &last = gui->menuBox.buttons.back()->hitbox;
            g_timerSwitch = Style::Box{(float)last.x, (float)(last.y + last.h) + 16.f, (float)last.w, 24.f};
            Point mouse = G_->GetMouseControl()->position;
            Style::Button(g_timerSwitch.x, g_timerSwitch.y, g_timerSwitch.w, g_timerSwitch.h, on ? "HIDE TIMER" : "SHOW TIMER", 12,
                          g_timerSwitchPressed ? Style::Look::Pressed : g_timerSwitch.Contains(mouse.x, mouse.y) ? Style::Look::Hover : Style::Look::Idle);
        }

        bool TimerSwitch(bool down, int x, int y)
        {
            if (!down)
            {
                bool pressed = g_timerSwitchPressed;   // (its button let go: not the game's either)
                g_timerSwitchPressed = false;
                return pressed;
            }
            if (!g_timerSwitch.Contains(x, y)) return false;
            g_timerSwitchPressed = true;
            g_timerSwitched = true;
            const bool on = Setting("run_timer") != "on";
            SetSetting("run_timer", on ? "on" : "off");
            Log("Player: the run's timer %s from the pause menu at tick %u", on ? "shown" : "hidden", Input::RunTick());
            return true;
        }

        // The run's timer (an option, off by default; for speedruns): hh:mm:ss.mmm of the run's
        // time, from the briefing's Continue (timer_start) to the flagship breaking apart or the run's loss (timer_stop),
        // real time (Index::RunTimer); the
        // same while the run is played (recorded) and while its demo is watched (T shows or hides it then, and the
        // watching OPTIONS). At the top, between the frame of a
        // paused demo (to y 6) and the jump button's "FTL Drive" (from y 20): the top right is the enemy window's. Its
        // digits each in a cell as wide as the widest, so that they stand still as they count.
        float RenderTimer()
        {
            RenderTimerSwitch();
            // (Watched: as the demo has it, OPTIONS' run_timer as it opened, T and the watching OPTIONS switch it.)
            const bool shown = g_watching ? g_runTimer : Setting("run_timer") == "on";
            if (!shown || Input::GetMode() == Input::Mode::Off || SeekScreen() || (g_watching && g_rewound)) return 0.f;
            // (Recorded: the recording's META as it stands; watched: the demo's TIMER markers, as META isn't read.)
            Index::RunTimer timer;
            const uint32_t now = Input::RunTick();
            if (Input::GetMode() == Input::Mode::Record)
            {
                std::string start = Input::GetMeta("timer_start"), stop = Input::GetMeta("timer_stop");
                timer.started = !start.empty();
                timer.stopped = !stop.empty();
                timer.from = (uint32_t)std::strtoul(start.c_str(), nullptr, 10);
                timer.stop = (uint32_t)std::strtoul(stop.c_str(), nullptr, 10);
                const uint32_t to = timer.stopped ? timer.stop : now;
                timer.ticks = (to > timer.from ? to - timer.from : 0) + std::strtoull(Input::GetMeta("timer_away").c_str(), nullptr, 10);
            }
            else timer = Index::TimerAt(g_marks, now);
            if (!timer.started) return 0.f;
            uint64_t ms = timer.ticks * 1000 / Tick::RATE;
            char text[32];
            std::snprintf(text, sizeof(text), "%02u:%02u:%02u.%03u", (unsigned)(ms / 3600000), (unsigned)(ms / 60000 % 60),
                          (unsigned)(ms / 1000 % 60), (unsigned)(ms % 1000));
            const int font = 10;
            const float top = 6.f, h = 14.f;
            static float digit = 0.f;   // (the widest digit's width)
            if (digit <= 0.f)
            {
                for (char c = '0'; c <= '9'; ++c) digit = std::max(digit, (float)freetype::easy_measureWidth(font, std::string(1, c)));
            }
            // (Each digit in a cell of its own, a pixel wider than the widest, the separators with room either side:
            // the clock doesn't shift as it counts, nor crowd.)
            auto width = [&](char c)
            { return c >= '0' && c <= '9' ? digit + 1.f : (float)freetype::easy_measureWidth(font, std::string(1, c)) + 3.f; };
            float w = 0.f;
            for (const char *c = text; *c; ++c) w += width(*c);
            const float x = std::floor(640.f - (w + 10.f) / 2.f);
            CSurface::GL_DrawRect(x, top, w + 10.f, h, GL_Color(0.f, 0.f, 0.f, 0.65f));
            CSurface::GL_SetColor(timer.stopped ? GL_Color(1.f, 0.84f, 0.3f, 1.f) : GL_Color(1.f, 1.f, 1.f, 1.f));
            const float y = top + std::floor((h - Style::LineHeight(font)) / 2.f) + 1.f;
            float at = x + 5.f;
            for (const char *c = text; *c; ++c)
            {
                const float cell = width(*c);
                freetype::easy_printCenter(font, std::floor(at + cell / 2.f), y, std::string(1, *c));
                at += cell;
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            return top + h;
        }

        // A note just written while the run is recorded: where it shows when the demo is watched, a little longer.
        void ShowNote(const std::string &text)
        {
            g_noteShown = text;
            g_noteSince = RealMs();
            g_noteFor = NoteTime(text, NOTE_WRITTEN_MS);
        }

        // A note whose moment came: for a few seconds over the controls, on FTL's dark backing, fading at the end.
        static void RenderNote()
        {
            double age = RealMs() - g_noteSince;
            if (age >= g_noteFor || g_noteShown.empty()) return;
            float alpha = (float)std::min(1.0, (g_noteFor - age) / 800.0);
            float x, y, width;
            Notes::Area(0.f, x, y, width);
            const std::vector<std::string> lines = NoteLines(width);
            const float h = NoteHeight(lines.size());
            Notes::Area(h, x, y, width);   // (where it was typed)
            CSurface::GL_DrawRect(x, y, width, h, GL_Color(0.f, 0.f, 0.f, 0.75f * alpha));
            CSurface::GL_DrawRect(x, y, 3.f, h, GL_Color(0.55f, 0.85f, 1.f, alpha));
            CSurface::GL_SetColor(GL_Color(0.55f, 0.85f, 1.f, alpha));
            freetype::easy_print(10, x + 12.f, y + 11.f, "NOTE");
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, alpha));
            Style::PrintLines(12, x + 56.f, y + 10.f, lines);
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
                const uint32_t last = LastTick(), reached = std::max(now, g_prepareFurthest);   // (not back where it goes again)
                done = g_prepareBack || last <= g_runStart ? 1.f : std::min(1.f, (float)(reached > g_runStart ? reached - g_runStart : 0) / (float)(last - g_runStart));
            }
            else
            {
                int sector = SectorAt(g_seekTarget);
                where = "To " + Clock(LineTime(g_seekTarget)) + (sector > 0 ? ", sector " + std::to_string(sector) : std::string()) + ".";
                if (g_seek == Seek::Running && g_seekTarget > g_seekFrom && now >= g_seekFrom)
                    done = std::min(1.f, (float)(now - g_seekFrom) / (float)(g_seekTarget - g_seekFrom));
            }
            std::string skipping = g_autoSkipWhat;
            for (char &c : skipping) c = (char)std::toupper((unsigned char)c);
            if (g_autoSkip && !g_verifying && !toRun && !preparing)
                where = g_autoSkipAhead ? "On to just before the player's next decision, at " + Clock(LineTime(g_seekTarget)) + " (OPTIONS)."
                        : g_skipShut    ? std::string("On until the demo closes its ship's screens or map (OPTIONS).")
                        : g_skipMenu    ? std::string("On until the demo closes its pause menu: idle time (OPTIONS).")
                        : g_skipJump    ? std::string("On until the ship has jumped (OPTIONS).")
                                        : "Past the " + std::string(g_autoSkipWhat) + " to " + Clock(LineTime(g_seekTarget)) + " (OPTIONS).";
            const std::string title = g_verifying ? Verify::Title() : toRun ? "STARTING THE DEMO" : preparing ? "PREPARING THE TIME LINE"
                                    : g_autoSkip ? (g_autoSkipAhead ? "FAST FORWARD: THE " : "SKIPPING THE ") + skipping : "SEEKING";
            const std::string how = g_verifying ? Verify::StopHint()
                                  : toRun     ? "The demo begins at the run's first beacon."
                                  : preparing ? "Escape, a click or Space stops it there: watching begins."
                                  // (A seek that goes again, SeekAgain: its bar began anew, from further back.)
                                  : g_wentAgain ? "The game differed from the run on the way: again from further back, to be exact."
                                  : g_toPlay  ? "You can play on from there."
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
            // (Ahead of a pause: the music goes on as under any pause, the hooks below keep the game from it.)
            // (One of OPTIONS' skips: what sounds, sounds on, as in a cut. Several can come in a second, each silence a
            // stutter. The run saved and loaded in place: its music plays on, StartPlaylist below.)
            const bool skip = g_autoSkip && g_seek == Seek::Running && !g_verifying;
            const int mute = g_ahead.on || skip ? 0 : Quiet() ? SILENT_EFFECTS | SILENT_MUSIC
                                                  : Recorder::Reloading() || Input::Reloading() ? SILENT_EFFECTS : 0;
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
            setConfig(SAMPLE_VOLUME, mute & SILENT_EFFECTS ? 0u : (unsigned int)sampleVolume);
            setConfig(STREAM_VOLUME, mute & SILENT_MUSIC ? 0u : (unsigned int)streamVolume);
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
        // FTL's volume setters write BASS's global volumes themselves (a demo's player moving a slider, as 0.69 let
        // it, the settings loaded, the watcher's own put back): while the game is silenced (a seek, a verify, a
        // Hindsight export), the silence is set again after one.
        void KeepQuiet()
        {
            if (!g_muted) return;
            g_muted = 0;
            UpdateSound();
        }

        // After the game's cursor: the watching player's own pointer.
        void RenderPointer()
        {
            // (Paused or looking around, FTL's own cursor is the watching player's, off the controls and REWIND: ViewerCursor.
            // With one of Rewind's windows open, FTL's pointer is drawn where the mouse is: Windows::RenderPointer.)
            int vx, vy;
            const bool dot = g_watching && g_pointerX >= 0 && !g_rewound && !Windows::IsOpen() &&
                             (!(g_looking || ViewerCursor(vx, vy)) || PointerOnControls());
            if (Cursor::Follow(dot) || !dot) return;   // (the system's cursor, where it can be the dot: nothing to draw)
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

        // The demo's speed playing: the viewer's, or a fast forward's while it runs (the faster of the two).
        // The speeds the run was played at, as the demo opens (g_marks and g_runLog read).
        static void FindSpeeds()
        {
            g_speeds.clear();
            g_speedsUnsaid = false;
            for (const Index::LogLine &line : g_runLog)
            {
                if (line.kind != Index::LOG_SPEED) continue;
                const size_t last = line.text.rfind(' ');
                const double speed = last == std::string::npos ? 0.0 : Speed::Parse(line.text.substr(last + 1));
                if (speed >= 1.0 && speed <= Speed::MOST) g_speeds.emplace_back(line.tick, speed);
                else g_speedsUnsaid = true;
            }
            if (g_speeds.empty()) return;
            // (Each session begins at 1x: a speed that was on as the one before ended has no line of its end.)
            for (const Index::Mark &m : g_marks)
            {
                if (m.kind == Index::SESSION) g_speeds.emplace_back(m.tick, 1.0);
            }
            std::stable_sort(g_speeds.begin(), g_speeds.end(),
                             [](const std::pair<uint32_t, double> &a, const std::pair<uint32_t, double> &b) { return a.first < b.first; });
        }

        bool SpeedsUnsaid() { return g_watching && g_speedsUnsaid && g_speeds.empty(); }

        // The speed the run was played at at a tick.
        static double RecordedSpeed(uint32_t tick)
        {
            auto next = std::upper_bound(g_speeds.begin(), g_speeds.end(), tick,
                                         [](uint32_t t, const std::pair<uint32_t, double> &s) { return t < s.first; });
            return next == g_speeds.begin() ? 1.0 : (next - 1)->second;
        }

        // The watch goes by the run's own speed (its option on, its speeds known; not REWIND's play, not VERIFY).
        // (A run played without the speed keys too: at 1x throughout.)
        static bool AsRecorded() { return g_recordedSpeed && !(g_speedsUnsaid && g_speeds.empty()) && !g_rewound && !g_verifying; }

        // The speed keys (RewindControls.cpp's, as while playing) are the watcher's: held, or switched on; 0: none.
        bool TakesSpeedKeys() { return g_watching && !g_leaving && !g_rewound && !g_verifying; }
        static double HeldKeySpeed() { return TakesSpeedKeys() ? Speed::HeldSpeed() : 0.0; }
        static double SwitchedKeySpeed() { return TakesSpeedKeys() ? Speed::SwitchedSpeed() : 0.0; }
        static bool KeyHeld() { return HeldKeySpeed() > 0.0; }

        // Chosen last: the run's own speed ("="), or the speed button's (neither: a speed key switched on).
        static bool RunsSpeed() { return AsRecorded() && g_asRun && SwitchedKeySpeed() == 0.0; }
        static bool ButtonCounts() { return !(AsRecorded() && g_asRun) && SwitchedKeySpeed() == 0.0; }

        // The speed without a fast forward or a held key.
        static double BaseRate()
        {
            const double switched = SwitchedKeySpeed();
            return switched > 0.0 ? switched : RunsSpeed() ? RecordedSpeed(Input::RunTick()) : SPEEDS[g_speed];
        }

        static double PlayRate()
        {
            const double held = HeldKeySpeed();
            if (held > 0.0) return held;
            return g_ffUntil != Input::NO_ACTION ? std::max(g_ffSpeed, BaseRate()) : BaseRate();
        }

        // For the top right (Speed::Render), 0: not shown. `own`: the watcher's speed, while it counts instead of the run's or
        // is a speed key's (else the speed button alone has it). `run`: the speed the run was played at there, with
        // recorded_speed on: beside the watcher's always, by itself while it isn't 1x, as while playing. Neither while a
        // faster fast forward runs (the speed button has that).
        void SpeedsShown(double &run, double &own)
        {
            run = own = 0.0;
            if (!TakesSpeedKeys() || SeekScreen()) return;
            const double held = HeldKeySpeed(), switched = SwitchedKeySpeed();
            if (!(held > 0.0) && PlayRate() > BaseRate()) return;
            own = held > 0.0 ? held : switched > 0.0 ? switched : AsRecorded() && ButtonCounts() ? SPEEDS[g_speed] : 0.0;
            const double played = AsRecorded() ? RecordedSpeed(Input::RunTick()) : 0.0;
            if (played > 1.0 || own > 0.0) run = played;
        }

        // What the speed button says: its own speed, or a fast forward's while it runs.
        static double ButtonSpeed() { return g_ffUntil != Input::NO_ACTION ? std::max(g_ffSpeed, BaseRate()) : SPEEDS[g_speed]; }

        static void ApplyRate()
        {
            g_rateSet = PlayRate();
            Tick::SetRate(g_paused ? 0.0 : g_rateSet);
        }

        // After a tick: the run's speed changed there.
        static void FollowSpeed()
        {
            if (!AsRecorded() || g_paused || g_rateSet == PlayRate()) return;
            ApplyRate();
            Log("Player: at the recorded speed, %gx from tick %u", g_rateSet, Input::RunTick());
        }

        // Each frame, before its ticks: a speed key held, let go or switched, or its speed changed (Speed::Frame).
        void FollowSpeedKeys()
        {
            if (g_paused || g_leaving || g_seek != Seek::None || g_preparing || g_prepareBack || g_prepareAgain || g_rateSet == PlayRate()) return;
            ApplyRate();
            Log("Player: with the speed keys, %gx from tick %u", g_rateSet, Input::RunTick());
        }

        // A fast forward at a speed over (its tick come, or stopped: a pause, a seek, the viewer's own speed).
        static void StopFastForward(const char *why)
        {
            if (g_ffUntil == Input::NO_ACTION) return;
            g_ffUntil = Input::NO_ACTION;
            g_ffScreens = g_ffJump = false;
            ApplyRate();
            Log("Player: the fast forward over at tick %u (%s)", Input::RunTick(), why);
        }

        // Whether a demo opened now gets the prepared pass: rewind.cfg's "prepare_demos on|off", else the profile's
        // option, off unless switched on.
        static bool QuickSeeks()
        {
            std::string config = Config("prepare_demos");
            if (config == "on" || config == "off") return config == "on";
            return Setting("prepare_demos") == "on";
        }

        bool Open(const std::string &path)
        {
            CApp *app = G_->GetCApp();
            const bool otherRules = g_otherRulesNext;   // (this watch's alone)
            g_otherRulesNext = false;
            if (g_watching || !Tick::Fixed() || Input::GetMode() != Input::Mode::Off || !app->menu.bOpen ||
                app->menu.shipBuilder.bOpen)
            {
                Log("Player: a demo can be watched from the main menu only, with nothing recording or playing");
                return false;
            }
            if (!Input::StartPlayback(path)) return false;
            g_otherRules = otherRules;
            g_otherRulesSaid = g_wentAgain = false;
            g_stepNotice = Setting("out_of_step_notice") != "off";
            Input::MouseAsRecorded(-1);   // (not where the watching player clicked WATCH: the recorded game's mouse)
            g_watching = true;
            g_leaving = false;
            g_paused = false;
            g_speed = NORMAL_SPEED;
            g_asRun = true;
            g_seek = Seek::None;
            g_marks = Index::ReadMarks(path);
            FindPlaces();
            FindStretches();
            g_runStart = 0;
            g_afterRun = Input::NO_ACTION;
            g_seekTarget = g_seekFrom = 0;   // (not the last demo's)
            g_retriedAt = Input::NO_ACTION;
            g_preview = g_previewHome = -1;
            g_previewWanted = NO_PREVIEW;
            g_watchMenu = g_watchMenuWanted = g_shipScreensWanted = g_mapWanted = g_watchOptions = g_lookHotkeys = false;
            g_viewer = ViewerOptions{};   // (not the last demo's: settings.ini's again, as the game has them)
            g_looking = g_lookUndo = g_lookWanted = g_leaveWanted = g_askingLeave = g_retractedByLook = false;
            g_jumpTo = -1;
            g_rewound = g_rewindWanted = g_returnWanted = g_asking = g_playPaused = g_toPlay = g_askingPlay = false;
            g_clipping = g_clipAsking = false;
            g_clipFrom = 0;
            g_prepare = QuickSeeks();
            g_preparing = g_prepared = g_prepareBack = g_prepareAgain = false;
            g_preparedTo = g_prepareFurthest = 0;
            g_prepareResume = Input::NO_ACTION;
            g_prepareEvery = 0;
            g_ahead = AheadPass{};
            g_demoPath = path;
            // (The options, the profile's: PLAYER'S VIEW or FULL SENSORS to begin with, the input log.)
            g_fullSensors = Setting("full_sensors") == "on";
            g_fullMap = Setting("full_map") == "on";
            g_sectorView = false;
            g_inputLog = Setting("input_log") == "on";
            g_runLogShown = Setting("run_log") != "off";
            g_clickMarks = Setting("click_marks") != "off";
            g_travelBars = Setting("travel_bars") != "off";
            g_roomOxygen = Setting("room_oxygen") != "off";
            g_otherChoices = Setting("other_choices") != "off";
            g_hitWindow = Setting("hit_window") == "on";
            g_outcomesOpen = false;
            g_lookUp = g_lookUpTo = Input::NO_ACTION;
            ReadPlaces();
            Fights::Open(path);
            Choices::Open();
            g_runTimer = Setting("run_timer") == "on";
            g_stepTicks = StepTicks(Setting("step"));
            g_heldKey = 0;
            // (rewind.cfg "skip_pauses on|off" goes before the option.)
            const std::string skipConfig = Config("skip_pauses");
            g_skipPauses = skipConfig == "on" || (skipConfig != "off" && Setting("skip_pauses") == "on");
            g_skipIdle = Setting("skip_idle") == "on";
            g_skipEvents = Setting("skip_events") == "on";
            g_skipScreens = Setting("skip_screens") == "on";
            g_skipJumps = Setting("skip_jumps") == "on";
            g_skipShut = g_screensKept = g_skipMenu = g_skipOpen = g_menuKept = g_skipJump = g_jumpKept = false;
            g_ffSpeed = FastForwardSpeed(Setting("ff_speed"));
            g_ffWhole = Setting("ff_speed") == "skip";
            g_ffLead = FastForwardLead(Setting("ff_lead"));   // (g_ffAll with it)
            g_ffUntil = Input::NO_ACTION;
            g_ffScreens = g_ffJump = false;
            g_arrivals.count = 0;
            g_jumpSeen = JumpSeen{Input::NO_ACTION, Input::NO_ACTION, Input::NO_ACTION, false};
            g_hits = Hits{};
            g_harm = Harm{};
            g_lastHit = Input::NO_ACTION;
            g_hitNow = g_skipToHit = false;
            g_barHidden = Setting("hide_bar") == "on";
            g_pauseFrame = Setting("pause_frame") != "off";
            g_autoSkip = false;
            g_pauseKept = Input::NO_ACTION;
            g_rings.clear();
            g_logged.clear();
            g_runLog = Index::ReadLog(path);
            g_shownLog = Index::Shown(g_runLog);
            g_runLogNext = 0;
            FindVisits();
            FindSpeeds();
            g_recordedSpeed = Setting("recorded_speed") == "on";
            g_skipFrom = g_skipTo = Input::NO_ACTION;
            g_playOnOutOfStep = g_backPending = false;
            g_outOfStepClosed = Input::NO_ACTION;
            g_reported = 0;
            g_verifying = g_verifyOver = false;
            g_badCheckpoint = g_routeLoad = g_routePending = 0;
            g_checkpointsDoubtful = false;
            Memory::DropKeyframes();
            g_notes = Index::ReadNotes(path);
            for (const auto &note : g_notes) Log("Player: a note of the player's at tick %u", note.first);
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

        // The verify's run once more from the demo's start, in line (Verify's Again: Input takes the demo's player to
        // have had other ships unlocked): to the main menu as a seek back goes, then the demo from its first event.
        void VerifyAgain()
        {
            if (!g_verifying || g_verifyOver) return;
            g_playOnOutOfStep = false;
            Input::ClearDesync();
            Memory::DropKeyframes();
            g_jumpTo = -1;
            g_routePending = g_routeLoad = 0;
            g_backPending = false;
            g_seekTarget = Input::NO_ACTION - 1;
            g_seek = Seek::Leaving;
            Input::SkipRest();
            Tick::SetFast(true);
            Tick::SetHeadless(true);
        }

        void StopVerifying()
        {
            if (!g_verifying || g_verifyOver) return;
            g_verifyOver = true;
            g_paused = false;
            Leave();
        }

        // (`arrived`: a seek came to this tick. A note whose moment was a little before, still showing there when the
        // demo plays through, shows now too: for the rest of its time, three seconds at least.)
        static void NotesFrom(uint32_t tick, bool arrived = false)
        {
            g_noteNext = 0;
            while (g_noteNext < g_notes.size() && g_notes[g_noteNext].first < tick) ++g_noteNext;
            if (!arrived) return;
            while (g_noteNext < g_notes.size() && g_notes[g_noteNext].first <= tick) ++g_noteNext;
            if (g_noteNext == 0) return;
            const double shownFor = NoteTime(g_notes[g_noteNext - 1].second, NOTE_MS);
            const double since = (tick - g_notes[g_noteNext - 1].first) * 1000.0 / Tick::RATE;
            if (since >= shownFor) return;
            g_noteShown = g_notes[g_noteNext - 1].second;
            g_noteSince = RealMs() - std::min(since, shownFor - 3000.0);
            g_noteFor = shownFor;
            Log("Player: the seek came to tick %u, where the note of tick %u still shows: \"%s\"", tick, g_notes[g_noteNext - 1].first,
                g_noteShown.c_str());
        }

        // The demo's tick now, or the one a seek goes to: what a link to a moment of the demo holds (the web page's);
        // and the time line's time there, as the controls show it. NO_ACTION when no demo is watched.
        uint32_t LineTick()
        {
            if (!g_watching || g_leaving) return Input::NO_ACTION;
            if (g_ahead.on) return g_ahead.from;   // (the viewer is at their pause)
            return std::min(g_seek != Seek::None ? g_seekTarget : Input::RunTick(), LastTick());
        }
        uint32_t LineNow()
        {
            const uint32_t tick = LineTick();
            return tick == Input::NO_ACTION ? tick : LineTime(tick);
        }
        uint32_t LineOutOfStep()
        {
            if (!g_watching || g_leaving || g_verifying || !g_playOnOutOfStep) return Input::NO_ACTION;
            return LineTime(g_outOfStepAt);
        }

        // A seek to a time of the time line.
        void SeekToLine(uint32_t time)
        {
            const uint32_t start = LineStart(), last = LastTick();
            SeekTo(std::max(g_runStart, time < last - std::min(start, last) ? start + time : last));
        }

        // Where a seek can go from. The demo's checkpoints (its loads, the run saved and loaded again in place) hold
        // the run's save, but FTL carries some of a run across a load that its save doesn't hold (what the mouse was
        // over, the map's and the asteroids' leftovers from beacons before): a seek that goes to a checkpoint from
        // elsewhere loads it with what its own starting point left, which can play on differently from the recording.
        // Where that happens (OutOfStep), the seek goes again: from the checkpoint before, through the doubtful one in
        // line, as the recording went; if that goes out of step too, from the demo's start, and no checkpoint is used
        // for the rest of this watch.
        // An event of before looked up for the outcomes' window: a seek to where it was answered (played through, its box is
        // read: Choices::Answered), then back to where the viewer was. Any other seek meanwhile takes over.
        static void LookUp(uint32_t answer)
        {
            const uint32_t now = LineTick();
            if (g_seek != Seek::None || now == Input::NO_ACTION) return;
            Log("Player: the event answered at tick %u is looked up, then back to tick %u", answer, now);
            Choices::LookedUp(answer);
            g_lookUp = now;
            g_lookUpTo = std::max(g_runStart, std::min(answer + 3, LastTick()));
            SeekTo(g_lookUpTo);
        }

        void SeekTo(uint32_t target)
        {
            if (!g_watching || g_leaving) return;
            if (target != g_lookUpTo) g_lookUp = g_lookUpTo = Input::NO_ACTION;
            if (g_ahead.on)
            {
                g_ahead.seekTo = target;   // (once the game is back at the pause)
                StopAhead("a seek");
                return;
            }
            if (!g_forceBack) g_prepareAgain = false;   // (a seek of the viewer's: no prepared pass after it)
            if (!g_forceBack) g_wentAgain = false;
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
            StopFastForward("a seek");
            g_autoSkip = g_skipShut = g_skipMenu = g_skipOpen = g_skipJump = false;   // (AutoSkip sets them again after: any other seek takes over from such a skip)
            // (An idle stretch's skip beyond the hits known: in line, to stop at a hit; a skip of the demo's screens or
            // its menu, to stop where they close. Any other seek: not.)
            const bool inLine = g_skipInLine;
            const bool toHit = (g_skipToHit || inLine) && g_seek == Seek::None && target > Input::RunTick();
            g_skipToHit = g_skipInLine = false;
            g_seekTarget = target;
            if (g_seek == Seek::None)
            {
                if (!g_skipChained)
                {
                    g_seekStarted = RealMs();   // (a skip right after another: timed as one)
                    g_skipDrew = 0;
                }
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
            g_watchMenu = g_watchMenuWanted = g_shipScreensWanted = g_mapWanted = g_watchOptions = false;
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
            // (Nor with a keyframe close before the target, whatever a checkpoint would save: in a long fight, the next
            // seek would run all of it again. Out of step and playing on, a save's load puts the game right again.)
            if (viaKey != NONE && !g_playOnOutOfStep && target - key <= 2 * SEEK_KEYFRAME_TICKS) viaCheckpoint = NONE;
            uint64_t onFromHere = !backwards ? target - Input::RunTick() : NONE;
            if (onFromHere != NONE && ((onFromHere <= viaKey && onFromHere <= viaCheckpoint) || toHit))
            {
                g_seek = Seek::Running;
                g_backPending = false;   // (a seek's restore not done yet: not needed now)
                g_skipToHit = toHit && !inLine;
                Log("Player: seeking tick %u, on from %u%s", target, Input::RunTick(),
                    !toHit ? "" : inLine ? " (in line: it stops where what it skips ends)" :" (in line: it stops at a hit on a ship)");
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

        // OPTIONS' "step" in ticks (its setting's text; anything else: the default, a second), and as the player bar's
        // buttons and their hints show it.
        static uint32_t StepTicks(const std::string &value)
        {
            if (value == "1f") return 1;
            if (value == "10f") return 10;
            if (value == "2") return 2 * Tick::RATE;
            if (value == "5") return 5 * Tick::RATE;
            return Tick::RATE;
        }

        static std::string StepSetting(uint32_t ticks)
        {
            return ticks < (uint32_t)Tick::RATE ? std::to_string(ticks) + "f" : std::to_string(ticks / Tick::RATE);
        }

        static std::string StepLabel(uint32_t ticks)   // ("1S", "10F")
        {
            return ticks < (uint32_t)Tick::RATE ? std::to_string(ticks) + "F" : std::to_string(ticks / Tick::RATE) + "S";
        }

        static std::string StepWords(uint32_t ticks)   // ("A second", "10 frames")
        {
            if (ticks == 1) return "A frame";
            if (ticks == (uint32_t)Tick::RATE) return "A second";
            return ticks < (uint32_t)Tick::RATE ? std::to_string(ticks) + " frames" : std::to_string(ticks / Tick::RATE) + " seconds";
        }

        // A step on or back, as far as OPTIONS' "step" says (a second by default; from where the last seek goes, while
        // one runs).
        static void Second(int direction)
        {
            uint32_t now = StepFrom();
            if (direction > 0) SeekTo(std::min(LastTick(), now + g_stepTicks));
            else SeekTo(now > g_runStart + g_stepTicks ? now - g_stepTicks : g_runStart);
        }

        // Where a beacon on the time line is shown from: the ship arriving there (its jump's animation in again, as the
        // play noted it: NoteArrival), not leaving the beacon before; where that isn't known, the beacon's marker (the
        // jump's start).
        static const uint32_t MARK_NEAR = 30;   // (ticks at most between a beacon's marker and its jump's start)
        static uint32_t BeaconShown(uint32_t mark)
        {
            for (int i = 0; i < g_arrivals.count; ++i)
            {
                const Arrivals::Jump &j = g_arrivals.list[i];
                if (j.away + MARK_NEAR >= mark && j.away <= mark + MARK_NEAR) return j.in;
            }
            return mark;
        }

        // The previous or the next beacon on the time line (from where the last seek goes, while one runs): back, the
        // beacon before the one the demo is at (each Ctrl+Left one more); on, the next one.
        static void Beacon(int direction)
        {
            const uint32_t now = StepFrom();
            std::vector<uint32_t> shown;
            for (const Index::Mark &mark : g_marks)
            {
                if (mark.kind == Index::BEACON) shown.push_back(BeaconShown(mark.tick));
            }
            std::sort(shown.begin(), shown.end());
            uint32_t to = direction > 0 ? LastTick() : g_runStart;
            if (direction > 0)
            {
                auto next = std::upper_bound(shown.begin(), shown.end(), now);
                if (next != shown.end()) to = *next;
            }
            else
            {
                // (The beacon the demo is at: the last one shown at or before now; the one before it.)
                auto at = std::upper_bound(shown.begin(), shown.end(), now);
                if (at != shown.begin() && --at != shown.begin()) to = *(at - 1);
            }
            if (to < g_runStart) to = g_runStart;
            Log("Player: the %s beacon, tick %u (from %u)", direction > 0 ? "next" : "previous", to, now);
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
            if (g_watching || Input::GetMode() != Input::Mode::Off || !app->menu.bOpen || app->menu.shipBuilder.bOpen ||
                Controls::Find(Controls::MENU, key) != Controls::MENU_NEWEST)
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
            const std::string clip = g_clipping ? " The clip begun at " + Clock(LineTime(g_clipFrom)) + " isn't kept: CLIP keeps it." : std::string();
            Windows::ShowNotice("STOP WATCHING", "Leave the demo, back to the main menu?" + clip, {"STOP WATCHING", "KEEP WATCHING"},
                                [](int button) {
                                    g_askingLeave = false;
                                    if (button == 0) Leave();
                                });
        }

        static void ToggleBarHidden()
        {
            g_barHidden = !g_barHidden;
            AddLogged(g_barHidden ? "The player bar is hidden: B shows it again" : "The player bar is back (B hides it)", GL_Color(1.f, 0.84f, 0.3f, 1.f));
            Log("Player: the player bar %s, tick %u", g_barHidden ? "hidden" : "shown", Input::RunTick());
        }

        static void ToggleRetract()
        {
            if (g_retractedByLook) return;   // (greyed: they come back as the look's screen closes)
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
            else
            {
                // (Paused by the viewer: what the demo is in there is theirs to see, OPTIONS don't skip it, nor fast
                // forward it on.)
                g_pauseKept = Input::RunTick();
                g_screensKept = DemosShipScreens();
                g_jumpKept = DemosJump();
                StopFastForward("paused");
            }
            g_paused = !g_paused;
            g_lookWanted = g_paused;   // (a look's keyframe ready by the time the pointer gets to the game)
            ApplyRate();
            // (No tick runs while paused, so SoundControl::OnLoop doesn't pause the game's sound loops: as FTL's pause
            // does. The next tick sets them as the game has them.)
            if (g_paused) PauseSoundLoops();
            Log("Player: %s at %gx, tick %u", g_paused ? "paused" : "playing", BaseRate(), Input::RunTick());
        }

        // The viewer has chosen a speed: a fast forward under way ends, what it went through goes on at the viewer's.
        void SpeedChosen()
        {
            if (g_ffUntil == Input::NO_ACTION) return;
            g_pauseKept = Input::RunTick();
            g_screensKept = DemosShipScreens();
            StopFastForward("the viewer's speed");
        }

        // One speed faster (1) or slower (-1); the speed button (0): faster, from the fastest back to the slowest. The button's
        // speed counts from then on, whatever the run's was, until "=" or a speed key switched on (TOGGLE).
        static void ChangeSpeed(int step)
        {
            const double switched = SwitchedKeySpeed();
            // (The button while another speed counts: the one it says, 1x at first, so 1x is one click away.)
            if (step == 0) g_speed = ButtonCounts() ? (g_speed + 1) % SPEED_COUNT : g_speed;
            else if (switched > 0.0)
            {
                // (From the speed key's speed, as Speed up and Speed down go on from it while playing.)
                int to = step > 0 ? 0 : SPEED_COUNT - 1;
                while (to >= 0 && to < SPEED_COUNT && !(step > 0 ? SPEEDS[to] > switched : SPEEDS[to] < switched)) to += step;
                if (to < 0 || to >= SPEED_COUNT) return;   // (as fast as it goes)
                g_speed = to;
            }
            else g_speed = std::max(0, std::min(SPEED_COUNT - 1, g_speed + step));
            g_asRun = false;
            Speed::SwitchOff();
            SpeedChosen();
            ApplyRate();
            Log("Player: %s at %gx, tick %u", g_paused ? "paused" : "playing", BaseRate(), Input::RunTick());
        }

        void StepSpeed(int step) { ChangeSpeed(step); }

        // "=": the run's own speed counts (OPTIONS' recorded_speed). The speed button keeps its speed for its next click.
        static void PlayAsRun()
        {
            if (!AsRecorded()) return;
            g_asRun = true;
            Speed::SwitchOff();
            SpeedChosen();
            ApplyRate();
            Log("Player: %s at %gx, as recorded, tick %u", g_paused ? "paused" : "playing", BaseRate(), Input::RunTick());
        }

        static GL_Color ClipText() { return GL_Color(1.f, 0.55f, 0.5f, 1.f); }   // (what CLIP says in the log panel)

        // REWIND can take over now (playing or paused: StartRewind pauses first), and at this tick (paused).
        static bool CanStartRewind()
        {
            return g_watching && !g_leaving && !g_rewound && !g_clipAsking && g_seek == Seek::None && !g_playOnOutOfStep && Memory::Keyframes() &&
                   Input::RunTick() >= g_runStart;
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

        // The game stands still by itself: a pause of its own, or an event's box.
        static bool StandsStill()
        {
            const CommandGui *gui = G_->GetCApp()->gui;
            return gui && (gui->bPaused || gui->bAutoPaused || gui->choiceBox.bOpen || gui->gameOverScreen.bOpen);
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
            if (Web::ViewOnly())
            {
                // (The web player's: where FTL's menu button is, which asks RETURN's question there: Press.)
                CommandGui *played = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
                if (played) Log("Player: REWIND in the web player; FTL's menu button at %d,%d, %d x %d", (int)played->optionsButton.hitbox.x, (int)played->optionsButton.hitbox.y, (int)played->optionsButton.hitbox.w, (int)played->optionsButton.hitbox.h);
            }
            g_rewindTick = tick;
            g_looking = false;
            g_paused = false;
            g_speed = NORMAL_SPEED;
            g_asRun = true;
            ApplyRate();
            // (The play looks as a normal game does: no log panel, nothing of the demo's views. The log panel's lines
            // so far go, so that none shows again after RETURN.)
            g_logged.clear();
            // (A clip under way is the demo's: it waits, and goes on from here after RETURN.)
            if (g_clipping) Log("Player: REWIND with the clip from tick %u open: it waits for RETURN", g_clipFrom);
            Log("Player: REWIND at tick %u: the player plays on (it counts for nothing)", tick);
            if (g_playPaused)
            {
                // (Their pause key, pressed for them: an input like theirs, so a fragment of this play has it too.)
                g_playPaused = false;
                const int pause = (int)Settings::GetHotkey("pause");
                if (pause && !StandsStill()) Input::Key(pause);
                Log("Player: the link's play begins %s", StandsStill() ? "with the game standing still" : "without a pause");
            }
        }

        void HoldForPlay()
        {
            if (!g_watching || g_rewound) return;
            g_toPlay = true;
            g_paused = true;
            ApplyRate();
        }

        bool AskPlay()
        {
            if (!g_watching || g_leaving || g_ahead.on || g_seek != Seek::None) return false;   // (the demo isn't there yet)
            g_toPlay = false;
            if (!CanStartRewind())
            {
                Log("Player: a link to play on from tick %u: REWIND can't be used here, the demo plays on", Input::RunTick());
                g_paused = false;
                ApplyRate();
                return true;
            }
            g_paused = true;
            ApplyRate();
            const std::string player = DemoPlayer(), at = Clock(LineTime(Input::RunTick()));
            const CommandGui *gui = G_->GetCApp()->gui;
            const int pause = (int)Settings::GetHotkey("pause");
            const std::string begins = !pause || (gui && gui->choiceBox.bOpen) ? std::string() :
                                       "The game starts paused: " + Controls::KeyName(pause) + " goes on. ";
            Log("Player: a link to play on from tick %u: asked", Input::RunTick());
            g_askingPlay = true;
            Windows::ShowNotice("PLAY FROM HERE",
                                "This link lets you take over " + (player.empty() ? std::string("this run") : player + "'s run") + " at " + at +
                                    " and play on yourself.\n\n" + begins + "Your play counts for nothing, and RETURN goes back to the demo.",
                                {"PLAY", "WATCH THE DEMO"}, [](int button) {
                                    g_askingPlay = false;
                                    if (button == 0)
                                    {
                                        g_playPaused = true;
                                        StartRewind();
                                        return;
                                    }
                                    Log("Player: the link's play not taken: the demo plays on");
                                    g_paused = false;
                                    ApplyRate();
                                });
            return true;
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
                                std::string(over ? "Your play is over. " : "") + "Return to the demo at " + Clock(LineTime(g_rewindTick)) + "?",
                                choices, [played](int button) {
                                    if (button == 0)
                                    {
                                        // (The play since REWIND is the watcher's: their name.)
                                        Browser::OpenFragment("Your play from " + Clock(LineTime(g_rewindTick)) + " in the demo, " +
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
            if (g_rewound) return "CLIP is for the demo's own play: after RETURN";
            if (g_seek != Seek::None) return "CLIP can be used once the seek is done";
            if (Input::RunTick() < g_runStart || G_->GetCApp()->menu.bOpen || Input::Reloading()) return "CLIP can be used while the run plays";
            return std::string();
        }

        static bool CanClip() { return g_watching && !g_leaving && !g_verifying && !g_rewound && !g_clipAsking && !Web::ViewOnly() && ClipProblem().empty(); }

        static void KeepClip(uint32_t from, uint32_t to, const std::string &player, const std::string &title, const std::string &comment);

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
            Browser::OpenClip("The demo from " + Clock(LineTime(from)) + " to " + Clock(LineTime(to)) + ", " + Clock(to - from) + " of it.",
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

        // O: the rooms' oxygen numbers on or off (OPTIONS' room_oxygen while this demo is watched).
        static void SetRoomOxygen(bool on)
        {
            if (g_roomOxygen == on) return;
            g_roomOxygen = on;
            Log("Player: the rooms' oxygen %s, tick %u", on ? "shown" : "hidden", Input::RunTick());
        }

        // E: what an event's choices bring, shown or not (OPTIONS' other_choices while this demo is watched).
        static void SetOtherChoices(bool on)
        {
            if (g_otherChoices == on) return;
            g_otherChoices = on;
            Log("Player: what the choices bring %s, tick %u", on ? "shown" : "hidden", Input::RunTick());
        }

        // L: both sides' hit probabilities, shown or not (OPTIONS' hit_window while this demo is watched).
        static void SetHitWindow(bool on)
        {
            if (g_hitWindow == on) return;
            g_hitWindow = on;
            Log("Player: the hit probabilities %s, tick %u", on ? "shown" : "hidden", Input::RunTick());
        }

        // Their buttons and keys: the option with it, so the next demo begins as this one was left. The outcomes: beside an
        // event's box the option, beside every event's from now on or none; else they open with the last event and stay till
        // they are closed.
        static void SwitchHits(bool on)
        {
            SetHitWindow(on);
            SetSetting("hit_window", on ? "on" : "off");
        }

        static void SwitchOutcomes(bool on)
        {
            if (Choices::Offers())
            {
                SetOtherChoices(on);
                SetSetting("other_choices", on ? "on" : "off");
                if (!on) g_outcomesOpen = false;
                return;
            }
            if (g_outcomesOpen == on) return;
            g_outcomesOpen = on;
            Log("Player: the last event's outcomes %s, tick %u", on ? "shown" : "hidden", Input::RunTick());
        }

        // The run's answer in an event's box at or before a tick (nullptr: none), as the log has it: not those of a box with
        // one way on.
        const Index::LogLine *AnswerBefore(uint32_t tick)
        {
            for (size_t i = g_answers.size(); i-- > 0;)
            {
                if (g_answers[i] < g_shownLog.size() && g_shownLog[g_answers[i]].tick <= tick) return &g_shownLog[g_answers[i]];
            }
            return nullptr;
        }

        std::string PlaceOf(uint32_t tick) { return PlaceText(tick); }

        // The choice the run takes in the open event box: the log's next one, if its text is that choice's.
        int ChoiceTaken(const ChoiceBox &box)
        {
            const uint32_t now = Input::RunTick();
            for (const Index::LogLine &line : g_shownLog)
            {
                if (line.kind != Index::LOG_CHOICE || line.tick < now) continue;
                const size_t end = line.text.rfind('\n');
                const std::string taken = end == std::string::npos ? line.text : line.text.substr(end + 1);
                return line.value >= 1 && line.value <= (int)box.choices.size() && box.choices[(size_t)line.value - 1].text == taken ? line.value : 0;
            }
            return 0;
        }

        // T: the run's timer on or off (OPTIONS' run_timer while this demo is watched).
        static void SetRunTimer(bool on)
        {
            if (g_runTimer == on) return;
            g_runTimer = on;
            Log("Player: the run's timer %s, tick %u", on ? "shown" : "hidden", Input::RunTick());
        }

        // OPTIONS' that take effect at once, while a demo is watched (its menu's OPTIONS: Browser::OpenWatchOptions).
        static bool *WatchOptionFlag(const std::string &key)
        {
            static const struct
            {
                const char *key;
                bool *flag;
            } flags[] = {{"full_sensors", &g_fullSensors}, {"full_map", &g_fullMap}, {"hide_bar", &g_barHidden}, {"run_log", &g_runLogShown},
                         {"input_log", &g_inputLog}, {"click_marks", &g_clickMarks}, {"pause_frame", &g_pauseFrame}, {"skip_idle", &g_skipIdle},
                         {"skip_events", &g_skipEvents}, {"skip_screens", &g_skipScreens}, {"skip_pauses", &g_skipPauses},
                         {"skip_jumps", &g_skipJumps},
                         {"travel_bars", &g_travelBars}, {"room_oxygen", &g_roomOxygen}, {"other_choices", &g_otherChoices}, {"hit_window", &g_hitWindow}, {"run_timer", &g_runTimer},
                         {"out_of_step_notice", &g_stepNotice}, {"recorded_speed", &g_recordedSpeed}};
            for (const auto &f : flags)
            {
                if (key == f.key) return f.flag;
            }
            return nullptr;
        }

        bool WatchOption(const std::string &key, bool &on)
        {
            bool *flag = g_watching ? WatchOptionFlag(key) : nullptr;
            if (flag) on = *flag;
            return flag != nullptr;
        }

        void SetWatchOption(const std::string &key, bool on)
        {
            bool *flag = g_watching ? WatchOptionFlag(key) : nullptr;
            if (!flag || *flag == on) return;
            if (key == "full_sensors") SetFullSensors(on);
            else if (key == "full_map") SetFullMap(on);
            else *flag = on;
            if (key == "recorded_speed")
            {
                if (on)
                {
                    // (The run's own counts at once.)
                    g_speed = NORMAL_SPEED;
                    g_asRun = true;
                    Speed::SwitchOff();
                }
                ApplyRate();
            }
            Log("Player: %s %s while watching, tick %u", key.c_str(), on ? "on" : "off", Input::RunTick());
        }

        bool WatchChoice(const std::string &key, std::string &value)
        {
            if (!g_watching) return false;
            if (key == "ff_speed") value = g_ffWhole ? std::string("skip") : g_ffSpeed > 0.0 ? std::to_string((int)g_ffSpeed) : std::string("1");
            else if (key == "ff_lead") value = LeadText(g_ffLead);
            else if (key == "step") value = StepSetting(g_stepTicks);
            else return false;
            return true;
        }

        void SetWatchChoice(const std::string &key, const std::string &value)
        {
            if (!g_watching) return;
            if (key == "ff_speed")
            {
                g_ffSpeed = FastForwardSpeed(value);
                g_ffWhole = value == "skip";
                if (g_ffSpeed == 0.0) StopFastForward(g_ffWhole ? "ff_speed: skipped at once" : "ff_speed: 1x");   // (AutoSkip goes on as a seek)
                else ApplyRate();
            }
            else if (key == "ff_lead") g_ffLead = FastForwardLead(value);
            else if (key == "step") g_stepTicks = StepTicks(value);
            else return;
            Log("Player: %s %s while watching, tick %u", key.c_str(), value.c_str(), Input::RunTick());
        }

        // The watching player's input that Rewind's controls didn't take: into the game while the demo is paused and
        // still (no seek), to look around (tooltips under the pointer, the ship's screens, the store's, the map), not
        // over the controls. A look begins at a keyframe of the tick; meanwhile the game's loop runs paused, FTL's
        // way (Tick's LookLoop); playing on, a step and any seek go back to the keyframe first, so the demo goes on
        // from the state it had (EndLook). Without keyframes, nothing reaches the game. `begins`: the input may begin
        // a look (a key or button pressed, the mouse moved); `atPointer`: it acts where the pointer is.
        // A look begun (its keyframe taken): the viewer's own hotkeys in force in it, as their options have them
        // (FTL's screens open by them; the web player's options screen shows them), the recording's kept to be put
        // back. Its undo, a restore, puts them back too. A demo is watched by the watcher's keys, never by the keys
        // of who recorded it.
        static void LookBegun()
        {
            if (g_lookHotkeys) return;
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
            if (atPointer && PointerOnControls()) return false;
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
            CloseDemosMenu();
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

        // Of FTL's options, the ones the viewer can set while watching: the page of the hotkeys, and in the client whatever says
        // how their game looks and runs. The language and the way to answer an event are the recording's (a demo's clicks go by
        // both); in the web player the window's are the page's.
        static bool OwnChoice(const OptionsScreen &options, int i)
        {
            if (i < 0) return false;
            if (i == options.choiceControls) return true;
            if (Web::ViewOnly()) return false;
            return i == options.choiceFullscreen || i == options.choiceVSync || i == options.choiceFrameLimit || i == options.choiceLowend ||
                   i == options.choiceColorblind || i == options.choiceShowPaths || i == options.choiceAchievementPopups || i == options.choiceAutoPause;
        }

        static bool LookClick(int x, int y)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui) return false;
            auto in = [&](const Globals::Rect &r) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; };
            // (FTL's options: their controls page whole, of the options themselves the volumes, the viewer's own choices and
            // the close button.)
            if (WatchOptionsOpen())
            {
                OptionsScreen &options = gui->optionsBox;
                if (options.bCustomizeControls || options.restartRequiredDialog.bOpen) return true;
                bool choice = false;
                for (size_t i = 0; i < options.choiceBoxes.size() && !choice; ++i) choice = OwnChoice(options, (int)i) && in(options.choiceBoxes[i]);
                return choice || in(options.closeButton.hitbox) || in(options.soundVolume.box) || in(options.soundVolume.marker) ||
                       in(options.musicVolume.box) || in(options.musicVolume.marker);
            }
            // (The demo's own menu: closed as the look begins, Look.)
            if (gui->choiceBox.bOpen || gui->gameOverScreen.bOpen || ((gui->menuBox.bOpen || gui->optionsBox.bOpen) && !DemosMenu(gui))) return false;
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
                if (tabs == &gui->storeScreens && tabs->currentTab < tabs->windows.size() && tabs->windows[tabs->currentTab] &&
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
            // (FTL's options: Escape closes them; on their controls page every key, a hotkey's new one.)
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
                // (The viewer's own hotkeys, which the look has in force: LookBegun.)
                int hotkey = Input::PlayersHotkey(control);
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
            if (g_mapWanted && !g_lookUndo)
            {
                g_mapWanted = false;
                OpenViewerMap();
            }
            BringBackSetAside();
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

        // The demo's ship's screens or its star map (the beacon map or the sector map) open (not a look's): OPTIONS'
        // skip_screens goes on until the demo closes them.
        static bool DemosShipScreens()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return gui && !g_looking && (gui->shipScreens.bOpen || (gui->starMap && gui->starMap->bOpen));
        }

        // The demo's ship jumping away (its jump's animation, FTL's hull alone flying off): OPTIONS' skip_jumps goes on
        // to the next beacon's arrival.
        static bool DemosJump()
        {
            ShipManager *ship = G_->GetShipManager(0);
            return ship && !g_looking && ship->jumpAnimation.running;
        }

        // OPTIONS' skips: the demo, playing, has come to a stretch of a kind switched on (not one the viewer paused in
        // or sought into): on past it, as SKIP goes, with the log panel's lines of it. The store and event boxes to where
        // they close, a pause to where the game goes on, an idle stretch to just before the next input (the moment it
        // ends shows); the ship's screens, which have no markers, played on until the demo closes them (SeekAfterTick).
        static uint32_t NextDecision(uint32_t now, uint32_t end);

        // A fast forward at a speed (OPTIONS' ff_speed) begun: the demo plays at it until `until` (or until the demo's
        // ship's screens close, or until its ship's jump is over), then at the viewer's speed again.
        static void StartFastForward(uint32_t until, const char *what, bool ahead, bool screens, bool jump = false)
        {
            g_ffUntil = until;
            g_ffScreens = screens;
            g_ffJump = jump;
            g_jumpOver = 0;
            g_autoSkipWhat = what;
            g_autoSkipAhead = ahead;
            ApplyRate();
            Log("Player: fast forward at %gx through the %s from tick %u to tick %u%s (OPTIONS)", g_ffSpeed, what, Input::RunTick(),
                until, ahead ? ", just before a decision" : screens ? ", or until the demo closes them" : jump ? ", or until the ship has jumped" : "");
        }

        // One of the demo's windows open at `now` that OPTIONS show rather than skip: an event box, the store, the
        // ship's screens or the map (`screens`: those open). A pause's skip doesn't run through it.
        static bool ShownWindowAt(uint32_t now, bool screens)
        {
            return (!g_skipEvents && StretchAt(g_events, now)) || (!g_skipScreens && (screens || StretchAt(g_stores, now)));
        }

        static void AutoSkip()
        {
            const uint32_t now = Input::RunTick();
            if (g_ffUntil != Input::NO_ACTION)
            {
                // (A fast forward at a speed under way: on to its tick, or to where the demo closes its ship's screens.)
                // (The jump's: over once its animation has stayed over, past the tick between away and in.)
                const bool jumped = g_ffJump && (DemosJump() ? (g_jumpOver = 0, false) : ++g_jumpOver >= JUMP_OVER);
                if (g_paused || g_leaving || g_rewound || g_looking || g_clipAsking || g_seek != Seek::None) StopFastForward("stopped");
                else if (now >= g_ffUntil) StopFastForward(g_autoSkipAhead ? "just before a decision" : "its end");
                else if (g_ffScreens && !DemosShipScreens()) StopFastForward("the ship's screens or map closed");
                else if (jumped) StopFastForward("the ship has jumped");
                else return;
            }
            if (g_paused || g_leaving || g_rewound || g_looking || g_clipAsking || g_seek != Seek::None) return;
            const bool screens = DemosShipScreens();
            if (!screens) g_screensKept = false;
            // (The ship's jump: in line until its animation is over (SeekAfterTick), or at the fast forward's speed. Its
            // end isn't marked: the beacon's marker comes as it begins.)
            const bool jumping = DemosJump();
            if (!jumping) g_jumpKept = false;
            const uint32_t lead = DecisionLead();
            // (Nor past a decision made while the ship still flies in, the first choice of the beacon's event: to its
            // lead before it at most, and where that leaves next to nothing of the jump to cut, the jump plays.)
            const uint32_t inJump = g_skipJumps && jumping ? NextDecision(now, LastTick()) : Input::NO_ACTION;
            const uint32_t jumpTo = inJump != Input::NO_ACTION ? (inJump > lead ? inJump - lead : 0) : LastTick();
            if (g_skipJumps && jumping && !g_jumpKept && now + 1 < LastTick() && jumpTo >= now + MIN_AHEAD_SKIP)
            {
                if (g_ffSpeed > 0.0)
                {
                    StartFastForward(jumpTo, "jump", false, false, true);
                    return;
                }
                Log("Player: skipping the jump from tick %u, until the ship has jumped (OPTIONS)", now);
                g_skipInLine = true;
                SeekTo(jumpTo);
                g_autoSkip = g_seek == Seek::Running;
                g_skipJump = g_autoSkip;
                g_jumpOver = 0;
                g_autoSkipWhat = "jump";
                g_autoSkipAhead = false;
                g_skipFrom = now;
                g_skipTo = g_seekTarget;
                return;
            }
            // (Event boxes, the store and the ship's screens are fast forwarded: on to just before each of the player's
            // decisions in them, a choice, a purchase, a sale, an upgrade, a jump picked on the map, which then plays,
            // and past the rest after the last; at once (a seek) or at a speed (ff_speed). The play shown before a
            // decision is the stretch's own: one made sooner than ff_lead after it began shows from where it began,
            // nothing of the game before it again.)
            const struct
            {
                bool on;
                const std::vector<Stretch> *list;
                const char *what;
            } kinds[] = {{g_skipScreens, &g_stores, "store"}, {g_skipEvents, &g_events, "event box"}};
            for (const auto &kind : kinds)
            {
                if (!kind.on) continue;
                const Stretch *s = StretchAt(*kind.list, now);
                if (!s || (g_pauseKept != Input::NO_ACTION && s->from <= g_pauseKept && g_pauseKept < s->to)) continue;
                const uint32_t end = std::min(s->to, LastTick());
                uint32_t target = end;
                // ("Everything": the whole of it at the speed, its decisions too.)
                const uint32_t decision = !FastForwardAll() ? NextDecision(now, end) : Input::NO_ACTION;
                if (decision != Input::NO_ACTION) target = decision > lead ? decision - lead : 0;
                if (decision != Input::NO_ACTION && target < now + MIN_AHEAD_SKIP) return;   // (just before the decision: it plays)
                if (target <= now + 1) continue;
                if (g_ffSpeed > 0.0)
                {
                    StartFastForward(target, kind.what, decision != Input::NO_ACTION, false);
                    return;
                }
                Log("Player: skipping the %s from tick %u to tick %u%s (OPTIONS)", kind.what, now, target,
                    decision != Input::NO_ACTION ? ", just before a decision" : "");
                SeekTo(target);
                g_autoSkip = g_seek == Seek::Running;
                g_autoSkipWhat = kind.what;
                g_autoSkipAhead = decision != Input::NO_ACTION;
                g_skipFrom = now;
                g_skipTo = g_seekTarget;
                return;
            }
            // (A pause: the game stands still in it, so on at once to where it goes on. But never past a decision
            // made in it: that shows as any other does, and the play before it is the pause's own, the player's
            // pointer and keys, no time of the game. Nor through one of the demo's windows that OPTIONS show: an event
            // box, the store, the ship's screens or the map. The skip stops where one opens (the store's marker; the
            // ship's screens have none: in line, SeekAfterTick) and goes on where it closes.)
            const Stretch *pause = g_skipPauses ? StretchAt(g_pauses, now) : nullptr;
            if (pause && (g_pauseKept == Input::NO_ACTION || g_pauseKept < pause->from || g_pauseKept >= pause->to) &&
                !ShownWindowAt(now, screens))
            {
                const uint32_t end = std::min(pause->to, LastTick());
                // (One made close after the pause too: the pointer's way to it, in the pause, is its play before it.)
                const uint32_t decision = NextDecision(now, end + std::min(lead, LastTick() - end));
                uint32_t target = decision == Input::NO_ACTION ? end : std::min(end, decision > lead ? decision - lead : 0);
                bool ahead = decision != Input::NO_ACTION && target < end;
                if (ahead && target < now + MIN_AHEAD_SKIP) return;   // (just before the decision: it plays)
                if (!g_skipScreens)
                {
                    for (const Stretch &store : g_stores)
                    {
                        if (store.from <= now || store.from >= target) continue;
                        target = store.from;
                        ahead = false;
                        break;
                    }
                }
                if (target > now + 1)
                {
                    Log("Player: skipping the pause from tick %u to tick %u%s (OPTIONS)", now, target, ahead ? ", just before a decision" : "");
                    g_skipInLine = !g_skipScreens;
                    SeekTo(target);
                    g_autoSkip = g_seek == Seek::Running;
                    g_skipOpen = g_autoSkip && !g_skipScreens;
                    g_autoSkipWhat = "pause";
                    g_autoSkipAhead = ahead;
                    g_skipFrom = now;
                    g_skipTo = g_seekTarget;
                    return;
                }
            }
            // (The demo's own pause menu, which the viewer never sees (HideDemosMenu): idle time, skipped with the idle
            // stretches, in line until the demo closes it (SeekAfterTick).)
            const bool menu = DemosMenu(G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr);
            if (!menu) g_menuKept = false;
            if (g_skipIdle && menu && !g_menuKept && now + 1 < LastTick())
            {
                Log("Player: skipping the demo's pause menu from tick %u, until the demo closes it (OPTIONS)", now);
                g_skipInLine = true;
                SeekTo(LastTick());
                g_autoSkip = g_seek == Seek::Running;
                g_skipMenu = g_autoSkip;
                g_autoSkipWhat = "demo's pause menu";
                g_autoSkipAhead = false;
                g_skipFrom = now;
                g_skipTo = g_seekTarget;
                return;
            }
            // (An idle stretch: to just before the next input, or the next hit on a ship (IdleAt). Where the hits
            // aren't known that far, a seek in line, which stops at the first one on its way: SeekAfterTick.)
            Stretch idle = {0, 0};
            uint32_t idleLead = 0;
            bool known = true;
            if (g_skipIdle && IdleAt(now, idle, idleLead, known) &&
                !(g_pauseKept != Input::NO_ACTION && idle.from <= g_pauseKept && g_pauseKept < idle.to))
            {
                const uint32_t end = std::min(idle.to, LastTick());
                uint32_t target = end > idleLead ? end - idleLead : 0;
                // (The input that ends it may be a decision, or one comes close after: that one shows as any other
                // does, ff_lead of the play before it.)
                const uint32_t decision = NextDecision(now, end + std::min(lead, LastTick() - end));
                if (decision != Input::NO_ACTION) target = std::min(target, decision > lead ? decision - lead : 0);
                // (A cut is worth it from MIN_IDLE_SKIP on: less, a few seconds between a fight's hits, only makes the
                // game jump.)
                if (target > now + 1 && target - now >= MIN_IDLE_SKIP)
                {
                    Log("Player: skipping the idle stretch from tick %u to tick %u%s (OPTIONS)", now, target,
                        !known ? ", or to a hit on a ship on the way" : idleLead == HIT_LEAD ? ", just before a hit on a ship" : "");
                    g_skipToHit = !known;
                    SeekTo(target);
                    g_autoSkip = g_seek == Seek::Running;
                    g_autoSkipWhat = "idle stretch";
                    g_autoSkipAhead = false;
                    g_skipFrom = now;
                    g_skipTo = g_seekTarget;
                    return;
                }
            }
            if (g_skipScreens && screens && !g_screensKept && now + 1 < LastTick())
            {
                // (Until the demo closes them (SeekAfterTick), or to just before a decision in them first; "Everything":
                // all of it at the speed, until they close.)
                const uint32_t decision = FastForwardAll() ? Input::NO_ACTION : NextDecision(now, LastTick());
                const uint32_t target = decision != Input::NO_ACTION ? (decision > lead ? decision - lead : 0) : LastTick();
                if (target <= now + 1 || (decision != Input::NO_ACTION && target < now + MIN_AHEAD_SKIP)) return;
                if (g_ffSpeed > 0.0)
                {
                    StartFastForward(target, "ship's screens or map", decision != Input::NO_ACTION, true);
                    return;
                }
                Log("Player: skipping the ship's screens or map from tick %u, until the demo closes them%s (OPTIONS)", now,
                    decision != Input::NO_ACTION ? " or to just before a decision" : "");
                g_skipInLine = true;   // (a route through a keyframe or a checkpoint could pass where they close)
                SeekTo(target);
                g_autoSkip = g_seek == Seek::Running;
                g_skipShut = g_autoSkip;
                g_autoSkipWhat = "ship's screens or map";
                g_autoSkipAhead = decision != Input::NO_ACTION;
                g_skipFrom = now;
                g_skipTo = g_seekTarget;
            }
        }

        // The first of the demo's decisions after `now`, up to `end` (NO_ACTION: none).
        static uint32_t NextDecision(uint32_t now, uint32_t end)
        {
            auto at = std::upper_bound(g_decisions.begin(), g_decisions.end(), now);
            return at != g_decisions.end() && *at <= end ? *at : Input::NO_ACTION;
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
            HitsBackTo(at > 120 ? at - 120 : 0);   // (a state hash every 2 s: the play before that was the run's)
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
            g_wentAgain = true;
            g_paused = paused;   // (as it was: playing on once it is there)
            return true;
        }

        // Out of step in a demo that doesn't say which ships its player had unlocked, close after a place where FTL
        // asks the profile, and Input now takes the player to have had other ships (Input::OtherUnlocks): there again
        // from the demo's save before, which is loaded with those ships. The prepared pass goes on from its keyframe
        // before that place (UNLOCK_BACK before here: Input's window), the table of ships put as Input has it now
        // (PutBack: Input::ShipsAgain); the keyframes after it go, they hold the game as it was played with the others.
        static const uint32_t UNLOCK_BACK = 601;

        static void AgainFromSave()
        {
            const uint32_t at = Input::RunTick();
            HitsBackTo(at > 120 ? at - 120 : 0);   // (a state hash every 2 s: the play before that was the run's)
            // (FTL's low-end mode taken otherwise, Input::LowEndChanged: that reaches further back than the pass's
            // keyframe before here, to the beacon before. From the demo's save, as outside the pass.)
            // (FTL's event text size or the event choices taken otherwise, likewise: from the demo's save, which is
            // loaded with that size; the pass's keyframes hold the game with the other.)
            const bool events = Input::TextSizeChanged() || Input::ByLogChanged();
            if (g_preparing && g_prepareResume == Input::NO_ACTION && at > g_runStart && !Input::LowEndChanged() && !Input::SideChanged() && !events)
            {
                g_prepareResume = at > g_runStart + UNLOCK_BACK ? at - UNLOCK_BACK : g_runStart;
                Log("Player: out of step at tick %u during the prepared pass, with other ships unlocked: it goes on from its keyframe "
                    "at or before tick %u", at, g_prepareResume);
                Input::ClearDesync();
                return;
            }
            const bool paused = g_paused, preparing = g_preparing;
            const uint32_t target = preparing ? g_runStart : g_seek == Seek::Running ? g_seekTarget : at;
            if (preparing)
            {
                g_preparing = g_prepareBack = g_prepared = false;
                g_preparedTo = 0;
                g_seek = Seek::None;   // (a seek of its own from here)
            }
            Log("Player: out of step at tick %u%s: there again from the demo's save before, %s", at,
                preparing ? " during the prepared pass, which begins anew" : "",
                Input::SideChanged() ? "with another beam side of FTL's at its load"
                : Input::LowEndChanged() ? (Input::LowEnd() ? "as FTL's low-end mode played" : "not as FTL's low-end mode played")
                : Input::ByLogChanged() ? (Input::ByLog() ? "with the event choices as the demo's log has them" : "with the event choices as its input takes them")
                : Input::TextSizeChanged() ? "with another event text size of FTL's"
                                           : "with other ships unlocked");
            Input::ClearDesync();
            Memory::DropKeyframes();
            g_routeLoad = 0;
            g_forceBack = true;
            g_prepareAgain = preparing;
            SeekTo(target);
            g_wentAgain = true;
            g_paused = paused;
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
                                "- the demo that was watched, whole: the run, its player's name, comment and notes. If it is\n"
                                "  someone else's demo, it is theirs;\n"
                                "- rewind_log.txt, this game's log since it started: what FTL: Rewind did, the names of your\n"
                                "  profiles and of the demos you opened, names, comments and notes you typed, and the run\n"
                                "  codes you entered (a tournament code's personal part is left out). Folders are written as\n"
                                "  <rewind>, <game> and <home>, without your user name.\n");
                std::fclose(f);
            }
            Log("Player: an out-of-step report is in %s", folder.c_str());
        }

        // A report folder for a demo that VERIFY (the demo browser's) didn't verify, with the option for it on
        // (OPTIONS, "verify_report"): as an out-of-step watch writes one, with the check's own report. Its folder, or
        // none.
        std::string WriteVerifyReport(const std::string &demoPath, const std::string &jsonPath, const std::string &summary)
        {
            const std::string folder = ReportFolder((int64_t)std::time(nullptr));
            if (!Files::MakeFolder(folder))
            {
                Log("Player: no report of the check: %s can't be made (%lu)", folder.c_str(), Files::LastError());
                return std::string();
            }
            const std::string demo = demoPath.substr(demoPath.find_last_of("/\\") + 1);
            const std::string json = jsonPath.substr(jsonPath.find_last_of("/\\") + 1);
            const bool demoCopied = Files::CopyNew(demoPath, folder + demo);
            const bool jsonCopied = Files::CopyNew(jsonPath, folder + json);
            const bool logCopied = Files::CopyNew("rewind_log.txt", folder + "rewind_log.txt");   // (the game folder's: Log)
            if (FILE *f = std::fopen((folder + "report.txt").c_str(), "w"))
            {
                std::fprintf(f, "FTL: Rewind checked a demo (VERIFY in the demo browser), and it is not verified.\n\n");
                std::fprintf(f, "rewind: %s (build %s)\n", VERSION, BUILD);
#ifdef _WIN32
                const char *const platform = "Windows";
#else
                const char *const platform = "Linux";
#endif
                std::fprintf(f, "game: FTL %s (%s)\n", REWIND_FTL_VERSION, platform);
                std::fprintf(f, "demo: %s%s\n", demo.c_str(), demoCopied ? "" : " (not copied)");
                std::fprintf(f, "found: %s\n", summary.c_str());
                std::fprintf(f, "the check's report: %s\n", jsonCopied ? json.c_str() : "not copied");
                std::fprintf(f, "log: %s\n", logCopied ? "rewind_log.txt (up to here)" : "not copied");
                std::fprintf(f, "\nWhat this folder holds, should you want to look before you send it:\n"
                                "- this file;\n"
                                "- the demo that was checked, whole: the run, its player's name, comment and notes. If it is\n"
                                "  someone else's demo, it is theirs;\n"
                                "- the check's report, with everything it found and where;\n"
                                "- rewind_log.txt, this game's log since it started: what FTL: Rewind did, the names of your\n"
                                "  profiles and of the demos you opened, names, comments and notes you typed, and the run\n"
                                "  codes you entered (a tournament code's personal part is left out). Folders are written as\n"
                                "  <rewind>, <game> and <home>, without your user name.\n");
                std::fclose(f);
            }
            Log("Player: a report of the check is in %s", folder.c_str());
            return folder;
        }

        // Out of step and not put right by going there again (SeekAgain): the playback goes on, with a line where the
        // notes show and one in the log, and no question; a red notice says so while it lasts, REWIND waits, and a
        // report is written (WriteReport). What follows may differ from the run that was played (a shot
        // that missed, a click that lands elsewhere) until the demo's next save is loaded, in line or by a seek: every checkpoint
        // puts the game back as the recording had it (BackInStep), and the hashes are checked again.
        static void OutOfStep()
        {
            if (g_verifying)
            {
                // (Verifying: where it went out of step is the finding. No retry from a save: that would hide it. The
                // replay goes on for what else there is to find: the demo's next save, loaded in the game's own
                // save's place, puts it back in step, BackInStep, and the hashes are checked again.)
                g_outOfStepAt = Input::RunTick();
                g_playOnOutOfStep = true;
                if (!g_verifyOver) Verify::OutOfStep(g_outOfStepAt);
                return;
            }
            if (g_otherRules)
            {
                g_outOfStepAt = Input::RunTick();
                g_playOnOutOfStep = true;
                Log("Player: out of step at tick %u, under other rules than the demo's: the playback goes on, nothing is tried again",
                    g_outOfStepAt);
                if (!g_otherRulesSaid && g_seek != Seek::ToRun)
                    AddLogged("Other rules: this differs from the run where they do", GL_Color(1.f, 0.55f, 0.3f, 1.f));
                g_otherRulesSaid = true;
                return;
            }
            if (g_seek != Seek::ToRun && Input::OtherUnlocks(Input::RunTick()))
            {
                AgainFromSave();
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

        // The game the playback shows is over where the run went on: the ship was lost in what differs from the run,
        // and FTL's game over screen would stand over the demo's input until its next save. Nothing of the run is
        // left to show before that save: the playback goes on from it at once. That is: out of step, or in a stretch
        // without state hashes up to that save (the end of a recording whose game crashed, before 0.70: what was
        // played there is lost, and no hash says the game differs). In step with a hash still to come, the screen is
        // the recording's own until that hash says otherwise. Out of step with no later save: the playback pauses
        // there, once (its input would go to the game over screen's buttons).
        static uint32_t g_lostPausedAt = Input::NO_ACTION;

        static void SkipLostGame()
        {
            CommandGui *gui = G_->GetCApp()->gui;
            if (g_verifying || g_seek != Seek::None || g_looking || g_leaving || !gui || !gui->gameOverScreen.bOpen) return;
            const uint32_t now = Input::RunTick();
            uint32_t next = Input::NO_ACTION;
            for (const auto &c : Input::Checkpoints())
            {
                if (c.first <= now) continue;
                next = c.first;
                break;
            }
            if (next == Input::NO_ACTION)
            {
                if (!g_playOnOutOfStep || g_paused || g_lostPausedAt == g_outOfStepAt) return;
                g_lostPausedAt = g_outOfStepAt;
                g_paused = true;
                Log("Player: out of step since tick %u and the game shown is over at tick %u, with no later save in the demo: paused",
                    g_outOfStepAt, now);
                AddLogged("Out of step: the game shown was lost; the rest of the run can't be shown", GL_Color(1.f, 0.55f, 0.3f, 1.f));
                return;
            }
            if (!g_playOnOutOfStep && Input::NextHash() < next) return;
            if (g_playOnOutOfStep)
                Log("Player: out of step since tick %u and the game shown is over at tick %u: on from the demo's next save, at tick %u",
                    g_outOfStepAt, now, next);
            else
                Log("Player: the game shown is over at tick %u where the run went on, in a stretch without state hashes: on from the "
                    "demo's next save, at tick %u", now, next);
            AddLogged("The game shown was lost where the run went on; on from the run's next checkpoint", GL_Color(1.f, 0.55f, 0.3f, 1.f));
            SeekTo(next);
        }

        // One of the demo's saves is loaded (a checkpoint or a Continue in line, or a seek's): the game is the
        // recording's again, whatever went out of step before.
        void BackInStep()
        {
            if (!g_watching || !g_playOnOutOfStep) return;
            g_playOnOutOfStep = false;
            Input::ClearDesync();
            if (g_verifying) Verify::InStepAgain(Input::RunTick());
            Log("Player: a save of the demo is loaded at tick %u: back in step, checked again from here", Input::RunTick());
            if (g_seek == Seek::None && !g_otherRules) AddLogged("Back in step", GL_Color(1.f, 0.84f, 0.3f, 1.f));
        }

        // After each tick of the run: the log panel's lines and the notes whose moment came; at the demo's end, a stop
        // there (not the main menu).
        static void RunTicked()
        {
            uint32_t tick = Input::RunTick();
            while (g_runLogNext < g_shownLog.size() && g_shownLog[g_runLogNext].tick <= tick) NoteRunLog(g_shownLog[g_runLogNext++]);
            while (g_noteNext < g_notes.size() && g_notes[g_noteNext].first <= tick)
            {
                g_noteShown = g_notes[g_noteNext++].second;
                g_noteSince = RealMs();
                g_noteFor = NoteTime(g_noteShown, NOTE_MS);
                Log("Player: a note at tick %u: \"%s\"", tick, g_noteShown.c_str());
            }
            StopAtEnd(false);
            AutoSkip();
            FollowSpeed();
        }

        // At the demo's last tick: stopped there, paused (played to it, or `sought` to it, maybe paused already).
        static void StopAtEnd(bool sought)
        {
            if (Input::RunTick() < LastTick() || (g_paused && !sought)) return;
            g_paused = true;
            ApplyRate();
            PauseSoundLoops();
            g_lookWanted = true;
            AddLogged(Web::ViewOnly() ? "The demo's end. Seek back to watch more" : "The demo's end. Seek back, or Esc for the menu", GL_Color(1.f, 0.84f, 0.3f, 1.f));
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
            if (key == g_heldKey) g_heldKey = 0;
        }

        void LostFocus() { g_ctrl = false, g_heldKey = 0; }   // (their key-up won't come)

        // Left or Right held down (Key): its step again and again until it is let go, HELD_DELAY ms after it went down,
        // then every HELD_EVERY ms once the step before has landed (each one shown). Not with Ctrl (beacons), nor once
        // anything but the demo's play takes the keys. Each frame, before its ticks.
        static const double HELD_DELAY = 400.0, HELD_EVERY = 60.0;
        void HeldKeys()
        {
            if (g_heldKey == 0) return;
            if (!g_watching || g_leaving || g_rewound || g_verifying || g_ctrl || WatchOptionsOpen() || g_watchMenu || g_preparing ||
                Windows::IsOpen())
            {
                g_heldKey = 0;
                return;
            }
            const double now = RealMs();
            if (g_seek != Seek::None || now - g_heldSince < HELD_DELAY || now - g_heldLast < HELD_EVERY) return;
            const int direction = Controls::Find(Controls::WATCH, g_heldKey) == Controls::WATCH_ON ? 1 : -1;
            const uint32_t at = Input::RunTick();
            if ((direction > 0 && at >= LastTick()) || (direction < 0 && at <= g_runStart)) return;   // (the end, the start: held on, nothing)
            g_heldLast = now;
            Second(direction);
        }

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
            if (g_toPlay) return true;   // (as Press)
            if (g_rewound)
            {
                // (The player plays: their keys are the game's, but Escape: RETURN's question.)
                if (key != 27) return false;
                AskReturn();
                return true;
            }
            if (WatchOptionsOpen()) return false;   // (the web player's OPTIONS take the keys: LookKey)
            // (Rewind's keys for watching: the player's own, RewindControls.cpp. Escape is fixed.)
            const int action = key == 27 ? Controls::NONE : Controls::Find(Controls::WATCH, key);
            if (g_ctrl && (action == Controls::WATCH_ON || action == Controls::WATCH_BACK))
            {
                Beacon(action == Controls::WATCH_ON ? 1 : -1);   // (with Ctrl: a beacon on or back; alone a step, below)
                return true;
            }
            if (key == 27)
            {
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
                // (The menu, as its button opens it: while the ship jumps, at the jump's end.)
                AskScreen(true);
                return true;
            }
            switch (action)
            {
            case Controls::WATCH_REWIND: StartRewind(); return true;
            case Controls::WATCH_PAUSE: TogglePause(); return true;
            case Controls::WATCH_FASTER: ChangeSpeed(1); return true;
            case Controls::WATCH_SLOWER: ChangeSpeed(-1); return true;
            case Controls::WATCH_FRAME:
                if (!g_paused || Input::RunTick() >= LastTick()) return true;
                EndLook();
                Tick::Step();
                g_lookWanted = true;   // (the next look's keyframe, after the step)
                return true;
            case Controls::WATCH_FRAME_BACK:
                // (A seek, as a step back is; from where the last one goes, pressed again before it is there.)
                if (g_paused && StepFrom() > g_runStart) SeekTo(StepFrom() - 1);
                return true;
            case Controls::WATCH_BACK: case Controls::WATCH_ON:             // a step back or on
                // (Held down: on and on, HeldKeys. A key-down repeated by the system while held: HeldKeys' step.)
                if (g_heldKey == key) return true;
                g_heldKey = key;
                g_heldSince = g_heldLast = RealMs();
                Second(action == Controls::WATCH_ON ? 1 : -1);
                return true;
            case Controls::WATCH_START: SeekTo(g_runStart); return true;
            case Controls::WATCH_SKIP: Skip(); return true;
            case Controls::WATCH_RETRACT: ToggleRetract(); return true;
            case Controls::WATCH_BAR: ToggleBarHidden(); return true;
            case Controls::WATCH_SENSORS: SetFullSensors(!g_fullSensors); return true;
            case Controls::WATCH_MAP: SetFullMap(!g_fullMap); return true;
            case Controls::WATCH_OXYGEN: SetRoomOxygen(!g_roomOxygen); return true;
            case Controls::WATCH_CHOICES: SwitchOutcomes(!OutcomesShown()); return true;
            case Controls::WATCH_HITS: SwitchHits(!g_hitWindow); return true;
            case Controls::WATCH_TIMER: SetRunTimer(!g_runTimer); return true;
            case Controls::WATCH_CLIP: Clip(); return true;
            default: return Speed::Key(key, true);   // (the speed keys, as while playing, but for those with another use here)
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
            if (g_ahead.on)
            {
                if (Input::RunTick() >= g_seekTarget || Input::PlaybackEnded()) StopAhead("as far as it goes");
                else if (!Memory::Keyframes()) StopAhead("no more keyframes");
                else if (RealMs() - g_ahead.started >= AHEAD_MS) StopAhead("its time is up");
                return;
            }
            if (g_seek == Seek::ToRun)
            {
                // (A fragment's watch begins where its player took over: the demo's input before that, unseen too.)
                if ((G_->GetCApp()->menu.bOpen || Input::RunTick() < Input::PlaybackStartsAt()) && !Input::PlaybackEnded()) return;
                g_runStart = Input::RunTick();
                if (g_hits.to < g_runStart) g_hits.from = g_hits.to = g_runStart;   // (the hits noted from here on: NoteHits)
                g_seek = Seek::None;
                Tick::SetFast(false);
                Tick::SetHeadless(false);
                ApplyRate();
                Log("Player: the run begins at tick %u, state %016llx (its start took %.0f ms, unseen)", g_runStart,
                    (unsigned long long)Hash::Now(), RealMs() - g_seekStarted);
                PlacesFrom(g_runStart);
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
            if (g_skipShut && g_seek == Seek::Running && !DemosShipScreens())
            {
                g_seekTarget = g_skipTo = Input::RunTick();   // (OPTIONS' skip of the ship's screens: they closed here)
                g_skipShut = false;
            }
            if (g_skipMenu && g_seek == Seek::Running && !DemosMenu(G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr))
            {
                g_seekTarget = g_skipTo = Input::RunTick();   // (OPTIONS' skip of the demo's pause menu: it closed here)
                g_skipMenu = false;
            }
            if (g_skipOpen && g_seek == Seek::Running && DemosShipScreens())
            {
                // (OPTIONS' skip of a pause: the demo opens its ship's screens or map here, which are shown.)
                Log("Player: the demo's ship's screens or map open at tick %u: the pause's skip ends there", Input::RunTick());
                g_seekTarget = g_skipTo = Input::RunTick();
                g_skipOpen = false;
            }
            if (g_skipJump && g_seek == Seek::Running)
            {
                // (OPTIONS' skip of the ship's jump: over here. FTL plays its animation twice, the ship flying away and
                // then in at the new beacon, a tick apart: one skip over both, which ends when it has stayed over.)
                if (DemosJump()) g_jumpOver = 0;
                else if (++g_jumpOver >= JUMP_OVER)
                {
                    g_seekTarget = g_skipTo = Input::RunTick();
                    g_skipJump = false;
                }
            }
            uint32_t backTo = Input::NO_ACTION;
            if (g_skipToHit && g_seek == Seek::Running && g_hitNow)
            {
                // (OPTIONS' skip of an idle stretch, in line: a ship was hit here, which ends it. The hit is known now,
                // so the skip lands as where the hits are known: HIT_LEAD before it, the shots on their way; or, a
                // cut of less than MIN_IDLE_SKIP, not at all: back where it began, and the demo plays on from there.)
                const uint32_t hit = Input::RunTick(), land = hit > HIT_LEAD ? hit - HIT_LEAD : 0;
                backTo = land > g_skipFrom && land - g_skipFrom >= MIN_IDLE_SKIP ? land : g_skipFrom;
                Log("Player: a hit on a ship at tick %u ends the idle stretch's skip: %s", hit,
                    backTo == land ? "it lands just before it" : "too close to skip to, the demo plays on from where it began");
                g_seekTarget = g_skipTo = hit;
                g_skipToHit = false;
            }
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
            if (g_prepareAgain)
            {
                // (Back at the run's start after AgainFromSave: the prepared pass from there, as when the demo opened.)
                g_prepareAgain = false;
                g_seek = Seek::None;
                BeginPrepare();
                return;
            }
            g_seek = Seek::None;
            if (g_lookUp != Input::NO_ACTION)
            {
                // (There. If it was a box with one way on, the event with a choice is an earlier one: on to that. Then back to
                // where the viewer was; one seek to the eye.)
                const uint32_t back = g_lookUp, next = Choices::Unknown(back);
                uint32_t to = back;
                if (next != Input::NO_ACTION && next + 3 < g_lookUpTo && Input::RunTick() == g_lookUpTo)
                {
                    Log("Player: that one had one way on: the event before it, answered at tick %u, is looked up", next);
                    Choices::LookedUp(next);
                    to = g_lookUpTo = std::max(g_runStart, next + 3);
                }
                else
                {
                    if (Input::RunTick() != g_lookUpTo) Choices::LookedUp(0);   // (stopped on the way: the button stays)
                    g_lookUp = g_lookUpTo = Input::NO_ACTION;
                }
                if (to != Input::RunTick() && !g_leaving)
                {
                    g_skipChained = true;
                    SeekTo(to);
                    g_skipChained = false;
                    if (g_seek != Seek::None) return;
                }
            }
            if (backTo != Input::NO_ACTION && backTo < Input::RunTick() && !g_paused && !g_leaving)
            {
                const uint32_t from = g_skipFrom;
                g_skipChained = true;
                SeekTo(backTo);
                g_skipChained = false;
                if (g_seek != Seek::None)
                {
                    g_autoSkip = true;
                    g_autoSkipWhat = "idle stretch";
                    g_autoSkipAhead = false;
                    g_skipFrom = from;
                    g_skipTo = g_seekTarget;
                    return;
                }
            }
            g_lookWanted = g_paused;   // (arrived paused: a look's keyframe ready)
            // (A seek of the viewer's that lands in a pause, a store, an event box, an idle stretch or the ship's
            // screens: OPTIONS skip it as the demo plays on, unless it lands paused, the viewer
            // looking at it: then that one is shown, as where they pause.)
            const bool optionsSkip = g_autoSkip;
            if (!g_autoSkip)
            {
                const bool looking = g_paused;
                g_pauseKept = looking ? Input::RunTick() : Input::NO_ACTION;
                g_screensKept = looking && DemosShipScreens();
                g_jumpKept = looking && DemosJump();
                g_menuKept = looking && DemosMenu(G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr);
            }
            g_autoSkip = g_skipShut = g_skipMenu = g_skipOpen = g_skipJump = g_skipToHit = false;
            NotesFrom(Input::RunTick(), true);
            // (After SKIP, the log panel's lines from where it began, shown now: what was bought and sold in the store,
            // the choice taken in the event's box. After any other seek, none of what came before. After an OPTIONS skip,
            // the lines before it stay too: the input log's keys and clicks, the pause's Space, noted on the way.)
            bool skipped = g_skipTo != Input::NO_ACTION && g_seekTarget == g_skipTo && g_skipFrom <= Input::RunTick();
            RunLogFrom(skipped ? g_skipFrom : Input::RunTick(), skipped && optionsSkip);
            if (skipped)
            {
                std::string shown;
                while (g_runLogNext < g_shownLog.size() && g_shownLog[g_runLogNext].tick <= Input::RunTick())
                {
                    const Index::LogLine &line = g_shownLog[g_runLogNext++];
                    unsigned before = g_loggedCount;
                    NoteRunLog(line);
                    if (g_loggedCount != before) shown += (shown.empty() ? "" : "; ") + g_logged.back().text;
                }
                // (In the order of their ticks: the input log's lines came on the way, the log's now.)
                std::stable_sort(g_logged.begin(), g_logged.end(), [](const Logged &a, const Logged &b) { return a.tick < b.tick; });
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
            // (One of OPTIONS' skips has landed where the next thing they skip begins: on at once, no frame of the
            // moment between the two, and one skip to the eye: its box comes once they took QUIET_SKIP_MS together.)
            if (optionsSkip && !g_paused && g_seek == Seek::None && !g_leaving && !Input::PlaybackEnded())
            {
                g_skipChained = true;
                AutoSkip();
                g_skipChained = false;
            }
        }

        // What a keyframe's restore leaves as it is: the player's own state (its controls, the seek under way), not
        // the game's. A restore puts the game's memory and global variables back as they were, Rewind's among them;
        // these are only numbers, so they can be put back over them.
        struct Keep
        {
            bool watching, leaving, paused, playOnOutOfStep, retracted;
            int muted;
            bool fullSensors, fullMap, sectorView, looking;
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
            bool skipPauses, autoSkip;
            uint32_t pauseKept;
            bool prepareAgain;
            bool skipIdle, skipEvents, skipScreens, skipShut, screensKept, barHidden, pauseFrame;
            const char *autoSkipWhat;
            bool autoSkipAhead, inputLog, runLogShown, clickMarks;
            bool watchMenuResume;
            Input::Unlocks unlocks;   // (what the playback has learned of its demo's unlocked ships: Input's)
            double ffSpeed;
            uint32_t ffLead, ffUntil;
            bool ffScreens, ffWhole;
            Hits hits;           // (the hits the play has gone through: a restore goes back over them)
            bool skipToHit;
            uint32_t prepareFurthest;
            bool travelBars, roomOxygen, otherChoices, hitWindow;
            Fights::Seen seen;   // (the fights played through: their shots)
            bool outcomesOpen;
            WindowPlaces places;       // (one of the windows held: its drag goes on)
            Choices::Seen events;   // (the events answered as the demo played through them)
            uint32_t lookUp, lookUpTo;
            bool skipMenu, menuKept, skipOpen;
            bool skipJumps, jumpKept, skipJump;
            bool ffAll, ffJump;
            int jumpOver;
            Arrivals arrivals;   // (the arrivals the play has gone through)
            bool runTimer;
            uint32_t stepTicks;
            int heldKey;         // (Left or Right still held: it steps on after the restore)
            double heldSince, heldLast;
            uint32_t settingsChanges;   // (the profile's settings changed since the keyframe: read again, Profiles)
            unsigned skipDrew;
            bool stepNotice;
            bool recordedSpeed;
            int beaconsBefore;   // (known since the run's start)
            bool asRun;
            bool askingPlay;     // (PLAY FROM HERE: open or answered as it is now, not as the keyframe had it)
            Speed::Keep speedKeys;   // (held or switched on while the demo is sought)
            Web::Keep web;
            Cursor::Keep cursor;
            AheadPass ahead;
            Input::WindowMode windowMode;   // (Alt+Enter's, or FTL's options': the window stays as it is)
        };

        static Keep Kept()
        {
            if (g_watchOptions) TakeViewerOptions();   // (the web player's OPTIONS open in the look: what they set)
            return Keep{g_watching, g_leaving, g_paused, g_playOnOutOfStep, g_retracted, g_muted, g_fullSensors,
                        g_fullMap, g_sectorView, g_looking, g_rewindWanted, g_leaveWanted, g_askingLeave, g_askLeaveWanted, g_ctrl, g_checkpointsDoubtful, g_speed, g_pointerX,
                        g_pointerY, g_seek, g_seekTarget, g_seekFrom, g_runStart, g_afterRun, g_outOfStepAt, g_lookTick,
                        g_badCheckpoint, g_routeLoad, g_routePending, g_skipFrom, g_skipTo, g_jumpTo, g_seekStarted, g_slidSince, g_noteSince, g_noteFor,
                        g_prepare, g_preparing, g_prepared, g_prepareBack, g_prepareNext, g_prepareEvery, g_preparedTo, g_reported,
                        g_clipping, g_clipFrom, g_clipAsking, g_viewer, g_skipPauses, g_autoSkip, g_pauseKept, g_prepareAgain,
                        g_skipIdle, g_skipEvents, g_skipScreens, g_skipShut, g_screensKept, g_barHidden, g_pauseFrame, g_autoSkipWhat,
                        g_autoSkipAhead, g_inputLog, g_runLogShown, g_clickMarks, g_watchMenuResume, Input::KeptUnlocks(),
                        g_ffSpeed, g_ffLead, g_ffUntil, g_ffScreens, g_ffWhole, g_hits, g_skipToHit, g_prepareFurthest,
                        g_travelBars, g_roomOxygen, g_otherChoices, g_hitWindow, Fights::Kept(), g_outcomesOpen, g_windowPlaces,
                        Choices::Kept(), g_lookUp, g_lookUpTo, g_skipMenu, g_menuKept, g_skipOpen, g_skipJumps, g_jumpKept, g_skipJump,
                        g_ffAll, g_ffJump, g_jumpOver, g_arrivals, g_runTimer, g_stepTicks, g_heldKey, g_heldSince, g_heldLast,
                        Profiles::SettingsChanges(), g_skipDrew, g_stepNotice, g_recordedSpeed, g_beaconsBefore,
                        g_asRun, g_askingPlay, Speed::Kept(), Web::Kept(), Cursor::Kept(), g_ahead, Input::KeptWindowMode()};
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
            // (PLAY FROM HERE is answered once: the mouse over the paused game had the keyframe taken with it open, and
            // RETURN goes back to that one.)
            g_askingPlay = k.askingPlay;
            if (!g_askingPlay) Windows::CloseNotice("PLAY FROM HERE");
            g_askingLeave = false;
            g_askLeaveWanted = k.askingLeave || k.askLeaveWanted;
            g_ctrl = k.ctrl;
            g_checkpointsDoubtful = k.checkpointsDoubtful;
            g_badCheckpoint = k.badCheckpoint;
            g_routeLoad = k.routeLoad;
            g_routePending = k.routePending;
            g_skipFrom = k.skipFrom;
            g_skipTo = k.skipTo;
            g_skipPauses = k.skipPauses;
            g_autoSkip = k.autoSkip;
            g_pauseKept = k.pauseKept;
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
            g_recordedSpeed = k.recordedSpeed;
            g_asRun = k.asRun;
            Speed::PutBack(k.speedKeys);
            Web::PutBack(k.web);
            Cursor::PutBack(k.cursor);
            g_ahead = k.ahead;
            g_beaconsBefore = k.beaconsBefore;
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
            Input::PutBackWindowMode(k.windowMode);
            g_prepareAgain = k.prepareAgain;
            g_skipIdle = k.skipIdle;
            g_skipEvents = k.skipEvents;
            g_skipScreens = k.skipScreens;
            g_skipShut = k.skipShut;
            g_screensKept = k.screensKept;
            g_barHidden = k.barHidden;
            g_pauseFrame = k.pauseFrame;
            g_autoSkipWhat = k.autoSkipWhat;
            g_autoSkipAhead = k.autoSkipAhead;
            g_inputLog = k.inputLog;
            g_runLogShown = k.runLogShown;
            g_clickMarks = k.clickMarks;
            g_travelBars = k.travelBars;
            g_roomOxygen = k.roomOxygen;
            g_otherChoices = k.otherChoices;
            g_hitWindow = k.hitWindow;
            Fights::PutBack(k.seen);
            g_outcomesOpen = k.outcomesOpen;
            g_windowPlaces = k.places;
            Choices::PutBack(k.events);
            g_lookUp = k.lookUp;
            g_lookUpTo = k.lookUpTo;
            g_skipMenu = k.skipMenu;
            g_menuKept = k.menuKept;
            g_skipOpen = k.skipOpen;
            g_skipDrew = k.skipDrew;
            g_skipJumps = k.skipJumps;
            g_jumpKept = k.jumpKept;
            g_skipJump = k.skipJump;
            g_watchMenuResume = k.watchMenuResume;
            Input::PutBackUnlocks(k.unlocks);
            Input::ShipsAgain();   // (the table of ships as Input has it now: other ships, learned after the keyframe)
            g_ffSpeed = k.ffSpeed;
            g_ffLead = k.ffLead;
            g_ffUntil = k.ffUntil;
            g_ffScreens = k.ffScreens;
            g_ffWhole = k.ffWhole;
            g_ffAll = k.ffAll;
            g_ffJump = k.ffJump;
            g_jumpOver = k.jumpOver;
            g_arrivals = k.arrivals;
            g_hits = k.hits;
            g_skipToHit = k.skipToHit;
            g_prepareFurthest = k.prepareFurthest;
            g_runTimer = k.runTimer;
            g_stepTicks = k.stepTicks;
            g_heldKey = k.heldKey;
            g_heldSince = k.heldSince;
            g_heldLast = k.heldLast;
            g_stepNotice = k.stepNotice;
            Profiles::SettingsAfterRestore(k.settingsChanges);   // (what the watching OPTIONS changed in a look, as the file has it)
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
            CloseDemosMenu();
            g_lookWindows = OpenWindows();
            Input::ReleaseHeldButtons();
            Log("Player: looking around at tick %u, paused (%s)", tick, what);
            LookBegun();
            return true;
        }

        // ---- Ahead of a pause (AheadPass)

        // The demo may run ahead from here: paused by the viewer in the run, its keyframe taken, and nothing of theirs under
        // way (a window of Rewind's open, a question, a key held, a note shown, the controls sliding).
        static bool MayRunAhead(uint32_t tick)
        {
            static int off = -1;
            if (off < 0)
            {
                const std::string set = Config("prepare_ahead");
                off = set == "off" ? 1 : 0;
            }
            if (off || g_ahead.off || !g_watching || !g_paused || g_seek != Seek::None || !Memory::Keyframes()) return false;
            if (g_leaving || g_rewound || g_verifying || g_preparing || g_prepareBack || g_prepareAgain || g_prepareResume != Input::NO_ACTION ||
                g_backPending || g_playOnOutOfStep)
                return false;
            if (g_lookUndo || g_lookWanted || g_rewindWanted || g_returnWanted || g_leaveWanted || g_askingLeave || g_askLeaveWanted || g_asking ||
                g_clipAsking || g_watchOptions || g_watchMenu || g_watchMenuWanted || g_shipScreensWanted || g_mapWanted || g_previewWanted != NO_PREVIEW)
                return false;
            if (g_heldKey != 0 || g_ctrl || Speed::HeldSpeed() > 0.0 || Windows::IsOpen() || Browser::RunOverOpen()) return false;
            if (!g_noteShown.empty() && RealMs() - g_noteSince < g_noteFor) return false;
            if (RealMs() - g_slidSince < SLIDE_MS) return false;
            return tick >= g_runStart && Memory::Position() == tick && !G_->GetCApp()->menu.bOpen;
        }

        // What a restore takes back of the window with the game's CApp, and drawing brings up to date: the viewer's mouse goes
        // through these numbers into the game's coordinates, and nothing is drawn while the demo runs ahead.
        struct WindowNow
        {
            int screenX, screenY, modifierX, modifierY, xBar, yBar;
            float mouseX, mouseY;
        };
        static WindowNow KeptWindow()
        {
            const CApp *app = G_->GetCApp();
            return WindowNow{app->screen_x, app->screen_y, app->modifier_x, app->modifier_y, app->x_bar, app->y_bar,
                             app->mouseModifier_x, app->mouseModifier_y};
        }
        static void PutBackWindow(const WindowNow &window)
        {
            CApp *app = G_->GetCApp();
            app->screen_x = window.screenX;
            app->screen_y = window.screenY;
            app->modifier_x = window.modifierX;
            app->modifier_y = window.modifierY;
            app->x_bar = window.xBar;
            app->y_bar = window.yBar;
            app->mouseModifier_x = window.mouseX;
            app->mouseModifier_y = window.mouseY;
        }

        static void BeginAhead(uint32_t tick)
        {
            g_ahead.did = true;   // (whatever comes of it: once for this pause)
            const uint32_t end = std::min(LastTick(), tick + AHEAD_TICKS), newest = Memory::KeyframeAtOrBefore(Input::NO_ACTION - 1);
            if (newest == Memory::NO_KEYFRAME || newest + AHEAD_LEAST > end) return;
            const double started = RealMs();
            g_ahead.state = Hash::Now();
            if (!Memory::SetAside()) return;
            const WindowNow window = KeptWindow();
            const bool looking = g_looking;
            const uint32_t target = g_seekTarget;
            g_ahead.on = true;
            g_ahead.over = g_ahead.drop = false;
            g_ahead.from = tick;
            g_ahead.started = started;
            g_ahead.seekTo = Input::NO_ACTION;
            g_looking = false;
            g_seek = Seek::Running;
            g_seekTarget = end;
            Keep player = Kept();
            Tick::Keep ticks = Tick::Kept();
            if (!Memory::GoTo(end))
            {
                // (No memory for it; nothing changed.)
                Memory::DropAside();
                g_ahead.on = false;
                g_looking = looking;
                g_seek = Seek::None;
                g_seekTarget = target;
                return;
            }
            PutBack(player);
            Tick::PutBack(ticks);
            PutBackWindow(window);
            g_seekFrom = Input::RunTick();
            Tick::SetFast(true);
            Tick::SetHeadless(true);
            Log("Player: paused at tick %u: the demo runs ahead from tick %u, unseen, to %u at most (set aside in %.1f ms)", tick, g_seekFrom, end,
                RealMs() - started);
        }

        void StillFrame()
        {
            if (g_ahead.on) return;
            const uint32_t tick = Input::RunTick();
            if (!MayRunAhead(tick))
            {
                g_ahead.still = 0.0;
                return;
            }
            if (g_ahead.stillTick != tick)
            {
                g_ahead.stillTick = tick;
                g_ahead.did = false;
                g_ahead.still = 0.0;
            }
            if (g_ahead.still == 0.0) g_ahead.still = RealMs();
            else if (!g_ahead.did && RealMs() - g_ahead.still >= AHEAD_STILL) BeginAhead(tick);
        }

        void Stirred()
        {
            g_ahead.still = 0.0;
            g_ahead.did = false;
            StopAhead("the viewer");
        }

        bool Moved(int x, int y) { return x != g_pointerX || y != g_pointerY; }

        void AheadFrame()
        {
            if (!g_ahead.on || !g_ahead.over) return;
            const AheadPass was = g_ahead;
            const uint32_t from = g_seekFrom, to = Input::RunTick();
            const uint64_t state = Hash::Now();
            const Keep player = Kept();
            const Tick::Keep ticks = Tick::Kept();
            const Input::HeldBack input = Input::TakeHeldBack();
            const Sound::Track track = Sound::TrackNow();
            const double ended = RealMs();
            const int back = Memory::BackFromAside();
            if (back == 2)
            {
                // (Rewind's own state came back with the game's. What is known for good now stays, and what the page and
                // the system were told.)
                Web::PutBack(player.web);
                Cursor::PutBack(player.cursor);
                g_hits = player.hits;
                g_arrivals = player.arrivals;
            }
            else
            {
                PutBack(player);
                Tick::PutBack(ticks);
                g_seek = Seek::None;
                Tick::SetHeadless(false);
            }
            Sound::PutTrack(track);
            Tick::SetFast(false);   // (the frames' clock anew: the time gone by is no play's)
            g_ahead = was;
            g_ahead.on = g_ahead.over = g_ahead.drop = false;
            g_ahead.still = 0.0;
            if (back != 2) ApplyRate();
            if (was.drop) Memory::DropAhead("the demo goes out of step there");
            const uint64_t now = Hash::Now();
            const double took = ended - was.started;
            Log("Player: ran ahead of the pause from tick %u to %u, state %016llx (%u ticks in %.0f ms, %.0f a second; over: %s); %s tick %u, state "
                "%016llx (%.0f ms; %d of the viewer's inputs waited; %s)", from, to, (unsigned long long)state, to > from ? to - from : 0, took,
                took > 0.0 && to > from ? (to - from) * 1000.0 / took : 0.0, was.why,
                back == 2 ? (now == was.state ? "back as it was at" : "back, NOT AS IT WAS, at") : back == 1 ? "back at the keyframe at" : "NO WAY BACK from",
                Input::RunTick(), (unsigned long long)now, RealMs() - ended, input.count, Memory::KeyframeSummary().c_str());
            if (!back)
            {
                SeekTo(was.from);   // (the keyframes went, the pause's too: through the demo's save. The viewer's input is lost.)
                return;
            }
            Input::GiveBack(input);
            if (was.seekTo != Input::NO_ACTION) SeekTo(was.seekTo);
        }

        static bool ShipJumping()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return gui && gui->shipComplete && gui->shipComplete->shipManager && gui->shipComplete->shipManager->bJumping;
        }

        // While the ship jumps, FTL draws none of its windows (CommandGui::RenderStatic: it stops at the jump before its
        // first open one). Those the viewer opened in a look, paused (the star map, the ship's screens, the menu, its
        // options), drawn here after it, as FTL draws one otherwise: the first open in its order, the mouse's armed
        // state reset first. Its clicks reach it: CommandGui::LButtonDown gives them to an open window before its own
        // check of the jump.
        void RenderJumpWindow(CommandGui *gui)
        {
            if (!g_watching || !g_looking || g_rewound || !gui || !ShipJumping()) return;
            for (FocusWindow *window : gui->focusWindows)
            {
                if (!window || !window->bOpen || DemosWindow(gui, window)) continue;   // (the demo's: unseen, as FTL has it)
                G_->GetMouseControl()->ResetArmed();
                if (window == (FocusWindow *)gui->starMap) gui->starMap->OnRender();
                else if (window == (FocusWindow *)&gui->shipScreens) gui->shipScreens.OnRender();
                else if (window == (FocusWindow *)&gui->menuBox) gui->menuBox.OnRender();
                else if (window == (FocusWindow *)&gui->optionsBox) gui->optionsBox.OnRender();
                else continue;
                return;
            }
        }

        // ... and the pointer's hover on it, for its clicks: FTL's loop stops at the jump before CommandGui::MouseMove
        // (CommandGui::OnLoop returns while the ship jumps), so no button of a window knew the pointer was on it
        // (the map's CANCEL, the ship screens' tabs), and a click on one did nothing. After each of a look's loops
        // (Tick's LookLoop), as FTL's would.
        void LookHover()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!g_watching || !g_looking || g_rewound || !gui || !ShipJumping()) return;
            for (FocusWindow *window : gui->focusWindows)
            {
                if (!window || !window->bOpen || DemosWindow(gui, window)) continue;
                const Point p = G_->GetMouseControl()->position;
                gui->MouseMove(p.x, p.y);
                return;
            }
        }

        // The pause menu (its button, Escape: true) or the ship's screens (SHIP), asked for: the demo paused first; the
        // frame's end opens them in a look (OpenWatchMenu, OpenShipScreens). While the ship jumps too: FTL draws no
        // window then, Rewind draws the viewer's (RenderJumpWindow). The map shows the beacon the jump goes to from the
        // tick the player clicked JUMP: StarMap::currentLoc changes there, the time line's beacon marker with it.
        static void AskScreen(bool menu)
        {
            if (g_rewound || g_verifying || g_leaving) return;
            if (menu) g_watchMenuResume = !g_paused;
            if (!g_paused) TogglePause();
            (menu ? g_watchMenuWanted : g_shipScreensWanted) = true;
        }

        // JUMP asked for the star map: the demo paused first; the frame's end opens it in a look (OpenViewerMap).
        static void AskMap()
        {
            if (g_rewound || g_verifying || g_leaving) return;
            if (!g_paused) TogglePause();
            g_mapWanted = true;
        }

        // FTL's box for the pause menu, for its first two buttons alone: FTL draws it from optionsUI/escape_main.png (162 x
        // 295, a slot for each of its seven buttons), stretched to the menu's width by a column in its middle
        // (MenuScreen::OnRender: x 0-81, 81-82 stretched, 82-162; CSurface::AddTexVertices takes x, y, w, h, u1, u2, v1,
        // v2). Here its rows down to the second slot's end (0-97) and its bottom edge after the last slot (282-295), in
        // the same columns. Another picture (a mod's): FTL's box left as it is.
        static void TwoButtonMenuBox(MenuScreen &menu, int slots = 2)
        {
            GL_Texture *picture = menu.mainImage;
            if (!picture || picture->width_ != 162 || picture->height_ != 295)
            {
                Log("Player: the pause menu's picture isn't FTL's (%dx%d): its box left whole", picture ? picture->width_ : 0, picture ? picture->height_ : 0);
                return;
            }
            const float W = 162.f, H_ = 295.f, x = (float)menu.position.x, middle = std::max(0.f, (float)menu.menuWidth - 161.f);
            // (Its slots are 37 rows apart: a third ends at 134.)
            const float rows[2][2] = {{0.f, 97.f + 37.f * (float)std::max(0, slots - 2)}, {282.f, 295.f}};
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
        // (TwoButtonMenuBox). The others stay as Open made them, undone with the look. Between the two: OPTIONS, and SOUND
        // AND KEYS (in the game another of FTL's buttons, with a command of its own that only WatchMenuClick reads; in the
        // web player MAIN MENU's, as there is no main menu to go to).
        static const int FTL_OPTIONS = 100;
        static void OpenWatchMenu()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            // (Over the demo's own menu too, unseen: closed in the look, BeginLookHere.)
            if (!gui || !g_watching || g_leaving || g_rewound || !g_paused || g_seek != Seek::None || (gui->menuBox.bOpen && !DemosMenu(gui))) return;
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
            TextButton *keys = nullptr, *spare = nullptr;
            for (size_t i = 0; i < menu.buttons.size() && i < menu.commands.size(); ++i)
            {
                if (!menu.buttons[i]) continue;
                if (menu.commands[i] == 4) resume = menu.buttons[i];
                else if (menu.commands[i] == 5) mainMenu = menu.buttons[i];
                else if (menu.commands[i] == 3) options = menu.buttons[i];
                else if (menu.commands[i] == FTL_OPTIONS) keys = menu.buttons[i];
                else if (!spare) spare = menu.buttons[i];
            }
            // (Open keeps the menu's lists of buttons: opened again in the same look, after an OPTIONS window closed,
            // they are those this made, found again by their commands.)
            if (!keys && !web) keys = spare;
            TextButton *second = mainMenu;
            if (!resume || !second || (web && (!options || options == second)))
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
            // (A third, OPTIONS, between them: FTL's Options button in the second slot, its command 3 Rewind's options
            // for watching, Browser::OpenWatchOptions. After it FTL OPTIONS: FTL's own, OpenWatchOptions. In the web
            // player, where there is no main menu to go to, that is MAIN MENU's button, its command still 5, and says SOUND
            // AND KEYS: what can be set there.)
            const bool third = options && options != second;
            if (!third) keys = nullptr;
            menu.buttons = third ? std::vector<TextButton *>{resume, options, second} : std::vector<TextButton *>{resume, second};
            menu.commands = third ? std::vector<int>{4, 3, 5} : std::vector<int>{4, 5};
            if (keys)
            {
                menu.buttons.insert(menu.buttons.begin() + 2, keys);
                menu.commands.insert(menu.commands.begin() + 2, FTL_OPTIONS);
            }
            resume->label.data = upper ? "CONTINUE WATCHING" : "Continue Watching";
            resume->label.isLiteral = true;
            if (TextButton *own = web ? second : keys)
            {
                own->label.data = web ? (upper ? "SOUND AND KEYS" : "Sound and Keys") : upper ? "FTL OPTIONS" : "FTL Options";
                own->label.isLiteral = true;
                own->bActive = true;
            }
            // (The second slot: the button's that Open put there. MAIN MENU's in FTL's own list; OPTIONS's where the
            // menu opens again in the same look with the three this made, MAIN MENU's being in the third then.)
            const Point first = resume->position;
            const Point slot2 = third && options->position.y < second->position.y ? options->position : second->position;
            menu.OnLanguageChange();
            if (third)
            {
                // (Slots as Open laid them out, CONTINUE WATCHING's and MAIN MENU's first two (51 rows apart, a gap
                // between them in the picture): OPTIONS in the second, FTL OPTIONS and MAIN MENU in those after it.)
                const int pitch = slot2.y - first.y;
                auto place = [](TextButton *button, Point to)
                {
                    const Point was = button->position;
                    const Globals::Rect box = button->hitbox;
                    button->SetLocation(to);
                    // (Its hitbox with it, if SetLocation left it.)
                    if (button->hitbox.x == box.x && button->hitbox.y == box.y)
                    {
                        button->hitbox.x += to.x - was.x;
                        button->hitbox.y += to.y - was.y;
                    }
                };
                const Point base = resume->position;   // (as OnLanguageChange left it)
                place(options, Point(base.x, base.y + pitch));
                if (keys) place(keys, Point(base.x, base.y + pitch + 37));   // (the picture's slots after its second: 37 rows apart)
                place(second, Point(base.x, base.y + pitch + (keys ? 74 : 37)));
            }
            TwoButtonMenuBox(menu, (int)menu.buttons.size());
            // (Nor the ship's achievements: the watching profile's, not the demo's player's (a demo holds nothing of
            // their profile). MenuScreen::OnRender draws their box, its label and each of them whatever there is, from
            // what Open and OnLanguageChange made, undone with the look.)
            menu.shipAchievements.clear();
            menu.selectedAch = -1;
            if (menu.achBoxPrimitive) CSurface::GL_DestroyPrimitive(menu.achBoxPrimitive);
            menu.achBoxPrimitive = nullptr;
            menu.achLabel.clear();
            g_watchMenu = true;
            Log("Player: the pause menu opened while watching, tick %u (Continue Watching, %s)", Input::RunTick(),
                third ? (web ? "Options, Sound and Keys" : keys ? "Options, FTL Options, Main Menu" : "Options, Main Menu")
                      : web ? "Sound and Keys" : "Main Menu");
        }

        // A click while that menu is open: on MAIN MENU or CONTINUE WATCHING (CloseWatchMenu), on OPTIONS (Rewind's,
        // Browser::OpenWatchOptions), on FTL OPTIONS (FTL's, OpenWatchOptions); anywhere else, nothing.
        static void OpenWatchOptions();
        static bool WatchMenuClick(int x, int y)
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !gui->menuBox.bOpen) return false;
            const MenuScreen &menu = gui->menuBox;
            for (size_t i = 0; i < menu.buttons.size() && i < menu.commands.size(); ++i)
            {
                if (!menu.buttons[i] || !HudButtonAt(menu.buttons[i]->hitbox, x, y)) continue;
                if (menu.commands[i] == FTL_OPTIONS || (menu.commands[i] == 5 && Web::ViewOnly())) OpenWatchOptions();
                else if (menu.commands[i] == 5) CloseWatchMenu(true);
                else if (menu.commands[i] == 4) CloseWatchMenu(false);
                else if (menu.commands[i] == 3)
                {
                    Browser::OpenWatchOptions();   // (over the menu, which stays open under it)
                    Log("Player: OPTIONS opened from the pause menu while watching, tick %u", Input::RunTick());
                }
                return true;
            }
            return false;
        }

        // ---- FTL OPTIONS (the web player's SOUND AND KEYS)
        // FTL's options screen, opened as FTL's pause menu opens it (OptionsScreen::Open, not the main menu's: no
        // profile to wipe), in the menu's look. The game takes the viewer's input there (LookClick, LookKey): the
        // sound's and the music's volume, the hotkeys (their page whole, with Rewind's own pages, REWIND and SPEED,
        // beside FTL's: RewindControls.cpp), what says how their game looks and runs (OwnChoice), the close button; the
        // language and the way to answer an event are shown off (WatchOptionsTick): the recording's. In the web player the
        // others are off too: the window is the page's. What the viewer set stays for the watch (the look's undo and every
        // seek take back FTL's settings, not the window or BASS: TakeViewerOptions, ApplyViewerOptions, KeptWindowMode) and
        // is theirs after it: settings.ini gets it as the playback ends (Input::StopPlayback; SaveSettings is off while a
        // demo plays).
        static bool WatchOptionsOpen()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return g_watchOptions && gui && gui->optionsBox.bOpen;
        }

        bool OwnOptionsOpen() { return WatchOptionsOpen(); }
        bool OwnMenuOpen() { return g_watchMenu || WatchOptionsOpen(); }
        bool GameWindowOpen() { return WindowOpen(); }

        static void WatchOptionsTick();

        static void OpenWatchOptions()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !g_watchMenu || !g_looking || gui->optionsBox.bOpen) return;
            // (As FTL opens them for the pause menu's Options: MenuScreen::GetCommand closes the menu as it takes the
            // command, CommandGui::GetCommand then opens them. Closed, the menu opens again: WatchOptionsTick.)
            gui->menuBox.Close();
            g_watchMenu = false;
            if (!Web::ViewOnly()) Input::ShowPlayersLook();   // (theirs, not what the demo's player set in theirs)
            gui->optionsBox.Open(false);
            gui->optionsBox.OnInit();
            if (!gui->optionsBox.bOpen) return;
            g_watchOptions = true;
            WatchOptionsTick();
            Log("Player: the options opened while watching, tick %u (what is the viewer's own there)", Input::RunTick());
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
            // (FTL takes the sliders' volumes over in its screen's step, and no step runs while the demo is paused.)
            if (options.bOpen) options.OnLoop();
            TakeViewerOptions();
            if (!options.bOpen)
            {
                g_watchOptions = false;
                Log("Player: the options closed while watching, tick %u (sound %d, music %d)", Input::RunTick(), (int)(g_viewer.soundVolume * 100.f + 0.001f),
                    (int)(g_viewer.musicVolume * 100.f + 0.001f));
                if (g_looking) OpenWatchMenu();   // (the menu again, in the same look)
                return;
            }
            for (int i = 0; i < (int)options.choices.size(); ++i)
            {
                if (!OwnChoice(options, i)) options.choices[i].type = 1;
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
            const bool known = g_viewer.set;
            g_viewer.set = true;
            g_viewer.sound = settings->sound;
            g_viewer.music = settings->music;
            const float loud = sound ? sound->GetSoundVolume() : 0.f, music = sound ? sound->GetMusicVolume() : 0.f;
            if (known && (loud != g_viewer.soundVolume || music != g_viewer.musicVolume)) g_viewer.volumes = true;
            g_viewer.soundVolume = loud;
            g_viewer.musicVolume = music;
            if (g_viewer.volumes) Input::OwnSet();
            g_viewer.hotkeys = g_lookHotkeys && Input::GameHotkeys(g_viewer.keys);
            Input::SetPlayersVolumes(g_viewer.sound, g_viewer.music);   // (theirs after the demo too)
            if (Web::ViewOnly() || !gui->optionsBox.bOpen) return;
            const Input::OwnLook look = Input::GameLook();
            if (known && std::memcmp(&look, &g_viewer.look, sizeof look) != 0)
                Log("Player: FTL's options set while watching: vsync %d, frame limit %d, low-end mode %d, colourblind mode %d, beacon paths %d, "
                    "achievement popups %d, focus pause %d", look.vsync, look.frameLimit, look.lowend, look.colorblind, look.showPaths,
                    look.achPopups, look.altPause);
            g_viewer.look = look;
            Input::SetPlayersLook(look);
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
            Input::SetPlayersVolumes(g_viewer.sound, g_viewer.music);
            if (g_viewer.volumes) Input::OwnSet();
            if (!Web::ViewOnly()) Input::SetPlayersLook(g_viewer.look);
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

        // Room for a screen of the viewer's (`wanted`, the star map or the ship's screens): not while the demo has its
        // own ship's screens or star map open, nor its menu, options or game over screen; the viewer's own other one
        // closes first (one of theirs at a time). An event's box or the store of the demo's is set aside instead, once
        // the look has begun (SetAside), and comes back when the viewer's screen is closed.
        static bool ViewerScreenRoom(CommandGui *gui, FocusWindow *wanted, const char *what)
        {
            if (g_preview >= 0)
            {
                AddLogged(std::string("Close the sector's preview first, then ") + what, GL_Color(1.f, 0.84f, 0.3f, 1.f));
                return false;
            }
            for (FocusWindow *window : gui->focusWindows)
            {
                if (!window || !window->bOpen || window == wanted || SetAsideable(gui, window)) continue;
                const bool screens = window == (FocusWindow *)&gui->shipScreens, map = window == (FocusWindow *)gui->starMap;
                if (g_looking && (screens || map) && !DemosWindow(gui, window)) continue;   // (the viewer's own: closed first)
                const std::string whose = screens ? "its ship's screens" : map ? "its star map" : "a window";
                AddLogged(std::string("Not ") + what + ": the demo has " + whose + " open here", GL_Color(1.f, 0.84f, 0.3f, 1.f));
                Log("Player: not %s at tick %u: the demo has %s open", what, Input::RunTick(), whose.c_str());
                return false;
            }
            return true;
        }

        // In the look: the demo's event box or store out of the way of the viewer's screen (closed, as far as drawing
        // and input go: FocusWindow::bOpen), kept to come back (BringBackSetAside).
        static void SetAside(CommandGui *gui)
        {
            for (FocusWindow *window : gui->focusWindows)
            {
                if (!window || !window->bOpen || !SetAsideable(gui, window) || g_setAsideCount >= 8) continue;
                window->bOpen = false;
                g_setAside[g_setAsideCount++] = window;
                Log("Player: a window of the demo's set aside for the viewer's, tick %u", Input::RunTick());
            }
        }

        // Each paused frame: the viewer's screens closed, the demo's windows set aside are open again (the look goes on,
        // as before they were opened).
        static void BringBackSetAside()
        {
            if (g_setAsideCount == 0) return;
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !g_looking || g_lookUndo)
            {
                if (!g_looking && !g_lookUndo) g_setAsideCount = 0;
                return;
            }
            if (gui->shipScreens.bOpen || (gui->starMap && gui->starMap->bOpen)) return;
            for (int i = 0; i < g_setAsideCount; ++i) g_setAside[i]->bOpen = true;
            Log("Player: the demo's %d window(s) set aside are back, tick %u", g_setAsideCount, Input::RunTick());
            g_setAsideCount = 0;
        }

        // The viewer's other screen closed (in the look already): the star map or the ship's screens.
        static void CloseViewerScreens(CommandGui *gui, FocusWindow *keep)
        {
            if (gui->shipScreens.bOpen && keep != (FocusWindow *)&gui->shipScreens) gui->shipScreens.Close();
            if (gui->starMap && gui->starMap->bOpen && keep != (FocusWindow *)gui->starMap) gui->starMap->Close();
        }

        // JUMP while watching: the star map opened in a look, as FTL opens it, its FTL drive charged or not: its
        // beacons can't be jumped to (LookClick), and the look's end undoes it.
        static void OpenViewerMap()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            StarMap *map = gui ? gui->starMap : nullptr;
            if (!map || !g_watching || g_leaving || g_rewound || !g_paused || g_seek != Seek::None || map->bOpen) return;
            if (!ViewerScreenRoom(gui, (FocusWindow *)map, "the star map") || !BeginLookHere("the star map")) return;
            CloseViewerScreens(gui, (FocusWindow *)map);
            SetAside(gui);
            g_sectorView = false;
            map->Open();
            Log("Player: the star map opened while watching, tick %u%s", Input::RunTick(), gui->ftlButton.ready ? "" : " (the demo's FTL drive wasn't charged)");
        }

        // SHIP while FTL has it off (or the demo plays): the ship's screens opened as SHIP opens them
        // (CommandGui::LButtonDown: shipScreens' TabbedWindow::Open), in a look: to look at, nothing bought (LookClick).
        static void OpenShipScreens()
        {
            CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!gui || !g_watching || g_leaving || g_rewound || !g_paused || g_seek != Seek::None || gui->shipScreens.bOpen) return;
            if (!ViewerScreenRoom(gui, (FocusWindow *)&gui->shipScreens, "the ship's screens") || !BeginLookHere("the ship's screens")) return;
            CloseViewerScreens(gui, (FocusWindow *)&gui->shipScreens);
            SetAside(gui);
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
                // (The demo's own sector map, as it is before the preview moves the ship: SwapPreviewHome.)
                g_homeSectorCount = std::min((int)map->sectors.size(), HOME_SECTORS);
                g_homeSector = map->currentSector;
                g_homeWorldLevel = map->worldLevel;
                for (int i = 0; i < g_homeSectorCount; ++i)
                {
                    Sector *sector = map->sectors[i];
                    g_homeVisited[i] = sector && sector->visited;
                    g_homeReachable[i] = sector && sector->reachable;
                }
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
        // name it exactly where its file's name may have changed (a site matches a fragment with its demo by them); the
        // run's time where its watch begins (the demo's tick `at`: fragment_time); then the player's name, the title (META
        // name) and the comment given.
        // A fragment taken in a fragment, where that one is still its demo's own play (a clip: all of it; a REWIND
        // fragment: up to its branch), is that demo's fragment: its fragment_of, start and seed, the run's time counted
        // from that demo's, and `offset` that demo's tick where the watched one begins (for fragment_from: Input's
        // WriteFragment, WriteClip). Beyond a REWIND fragment's branch the play is that fragment's player's: of it.
        static std::vector<std::pair<std::string, std::string>> FragmentMeta(const std::string &player, const std::string &title,
                                                                             const std::string &comment, uint32_t at, uint32_t &offset)
        {
            offset = 0;
            std::vector<std::pair<std::string, std::string>> meta;
            std::string ofStart, ofSeed;
            std::map<std::string, std::string> watched;   // (the watched demo's META)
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
                        watched[p.first] = p.second;
                    }
                }
            }
            std::string of = g_demoPath.substr(g_demoPath.find_last_of("/\\") + 1);
            uint32_t time = RunTime(at);
            const bool clip = watched["clip"] == "1";
            const std::string branch = watched["fragment_branch"], from = watched["fragment_from"];
            if (watched["result"] == "fragment" && !watched["fragment_of"].empty() && !from.empty() &&
                (clip || (!branch.empty() && at <= std::strtoul(branch.c_str(), nullptr, 10))))
            {
                of = watched["fragment_of"];
                ofStart = watched["fragment_of_start"];
                ofSeed = watched["fragment_of_seed"];
                offset = (uint32_t)std::strtoul(from.c_str(), nullptr, 10);
                time += (uint32_t)std::strtoul(watched["fragment_time"].c_str(), nullptr, 10);
                Log("Player: a fragment of a %s: of its demo %s, from that demo's tick %u", clip ? "clip" : "fragment", of.c_str(), offset);
            }
            meta.emplace_back("fragment_of", of);
            if (!ofStart.empty()) meta.emplace_back("fragment_of_start", ofStart);
            if (!ofSeed.empty()) meta.emplace_back("fragment_of_seed", ofSeed);
            meta.emplace_back("fragment_time", std::to_string(time));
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
            uint32_t offset;
            std::vector<std::pair<std::string, std::string>> meta = FragmentMeta(player, title, comment, g_rewindTick, offset);
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (gui && gui->starMap) meta.emplace_back("sector", std::to_string(gui->starMap->worldLevel + 1));
            meta.emplace_back("score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            if (Input::WriteFragment(FragmentJournal("fragment"), meta, offset, g_marks, g_runLog)) Web::FragmentKept(Input::LastFragment());
        }

        // The clip kept: a fragment (META clip 1) of the demo's ticks `from` to `to`, its watch beginning at `from`
        // (fragment_time: the run's time there), with the sector and score at its end: the game's, where the demo is
        // paused at the clip's end (in step); the sector only, from the time line, where it isn't.
        static void KeepClip(uint32_t from, uint32_t to, const std::string &player, const std::string &title, const std::string &comment)
        {
            uint32_t offset;
            std::vector<std::pair<std::string, std::string>> meta = FragmentMeta(player, title, comment, from, offset);
            meta.emplace_back("clip", "1");
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (Input::RunTick() == to && !g_playOnOutOfStep && gui && gui->starMap)
            {
                meta.emplace_back("sector", std::to_string(gui->starMap->worldLevel + 1));
                meta.emplace_back("score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            }
            else if (SectorAt(to) > 0) meta.emplace_back("sector", std::to_string(SectorAt(to)));
            bool written = Input::WriteClip(FragmentJournal("clip"), meta, from, to, g_notes, offset, g_marks, g_runLog);
            AddLogged(written ? "CLIP: the clip is kept: in DEMOS, under CLIPS" : "CLIP: the clip couldn't be written (the log says why)", ClipText());
        }

        // Back to the branch: its keyframe, the demo there paused (Input's own state as it was then: not taken over).
        static void ReturnToDemo()
        {
            if (!g_rewound) return;
            Keep player = Kept();
            Tick::Keep tick = Tick::Kept();
            Sound::Keep sound = Sound::Kept();   // (BASS plays on: Sound::PutBack)
            Input::Own own = Input::KeptOwn();   // (what the player set in FTL's options while playing on: theirs)
            bool back = Memory::GoTo(g_rewindTick);
            Input::PutBackOwn(own);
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
            if (!g_watching) return true;
            if (g_verifying)
            {
                // (Verifying: no keyframe, no look; but an export's poll, which saves the run and goes back at once.)
#ifdef REWIND_HINDSIGHT
                if (!g_verifyOver && !g_leaving && g_seek != Seek::Leaving) Export::BeforeTick();
#endif
                return true;
            }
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
            if (g_prepareResume != Input::NO_ACTION)
            {
                // (The prepared pass on from a keyframe of its own, with other ships unlocked: AgainFromSave.)
                const uint32_t to = g_prepareResume, from = Input::RunTick();
                g_prepareResume = Input::NO_ACTION;
                Keep player = Kept();
                Tick::Keep tick = Tick::Kept();
                Sound::Keep sound = Sound::Kept();   // (BASS plays on: Sound::PutBack)
                const bool back = Memory::GoTo(to);
                Sound::PutBack(sound);
                PutBack(player);
                Tick::PutBack(tick);
                if (back && g_preparing && Input::RunTick() >= g_runStart)
                {
                    Memory::DropAhead();
                    HitsBackTo(Input::RunTick());
                    g_prepareNext = Input::RunTick() + std::max<uint32_t>(g_prepareEvery, 1);
                    Log("Player: the prepared pass goes on from its keyframe at tick %u (it was at %u); %s", Input::RunTick(), from,
                        Memory::KeyframeSummary().c_str());
                    return true;
                }
                // (No keyframe after all: from the run's start, through the demo's save, as a seek without them.)
                Log("Player: no keyframe of the prepared pass to go on from; it begins anew from the run's start");
                g_preparing = g_prepareBack = g_prepared = false;
                g_preparedTo = 0;
                g_seek = Seek::None;
                Memory::DropKeyframes();
                g_routeLoad = 0;
                g_forceBack = true;
                g_prepareAgain = true;
                SeekTo(g_runStart);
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
            // (A seek on, far from where it goes: every SEEK_KEYFRAME_TICKS; near it, as when playing.)
            uint32_t every = KEYFRAME_TICKS;
            if (g_seek == Seek::Running && g_seekTarget > tick + 10 * KEYFRAME_TICKS)
            {
                every = SEEK_KEYFRAME_TICKS;
            }
            // (A seek's load of one of the demo's saves dropped them all: the first as its run begins, for the stretch from there.)
            const bool loaded = g_seek == Seek::Running && Memory::Position() == Memory::NO_KEYFRAME && !Input::Reloading() &&
                                !G_->GetCApp()->menu.bOpen;
            // (None in a frozen idle stretch: nothing changes there, the keyframe before it serves the whole of it. At a
            // keyframe's tick ahead, Memory checks the play is its: the position moves on to it.)
            if (g_seek != Seek::ToRun && !g_leaving && !g_rewound && tick >= g_runStart &&
                (tick == g_runStart || loaded || tick % every == 0 || tick == Memory::NextAhead()) && !Input::Frozen())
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
                // (The web player's: FTL's pause menu, however it opened, has ways out of the page's demo: shut, and
                // RETURN's question in its place.)
                if (Web::ViewOnly() && gui && gui->menuBox.bOpen && !g_asking)
                {
                    gui->menuBox.bOpen = false;
                    Log("Player: FTL's menu opened in the web player's REWIND play: shut, RETURN asked");
                    AskReturn();
                }
                return;
            }
            if (!g_looking)
            {
                NoteHits();   // (the demo's own play only: a look's is undone)
                NoteArrival();
            }
            if (g_preparing && Input::RunTick() > g_prepareFurthest) g_prepareFurthest = Input::RunTick();
            if (Input::Desynced() && !g_playOnOutOfStep)
            {
                if (!g_ahead.on) OutOfStep();
                else
                {
                    // (Ahead of a pause: nothing the viewer has seen yet. It is dealt with when their play gets there.)
                    g_ahead.off = g_ahead.drop = true;
                    StopAhead("out of step");
                }
            }
            SkipLostGame();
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

// Paused by the viewer (looking around or not yet), FTL's cursor is the watching player's: at their pointer, drawn
// plain, as the demo's player had nothing armed (the demo's hacking or weapon aim would turn the watcher's pointer
// into theirs). Only while it is drawn; the demo's state stays as it is.
struct PlainCursor
{
    MouseControl *mouse = nullptr;
    int aiming = 0, teleporting = 0, mindControlling = 0, hacking = 0;
    bool selling = false;
    Point position, lastPosition;

    explicit PlainCursor(MouseControl *m)
    {
        int x, y;
        const bool viewers = Rewind::Player::ViewerCursor(x, y);
        if (!viewers && !Rewind::Player::Looking()) return;
        mouse = m;
        aiming = m->aiming_required;
        teleporting = m->iTeleporting;
        mindControlling = m->iMindControlling;
        hacking = m->iHacking;
        selling = m->bSellingStuff;
        position = m->position;
        lastPosition = m->lastPosition;
        m->aiming_required = m->iTeleporting = m->iMindControlling = m->iHacking = 0;
        m->bSellingStuff = false;
        if (viewers)
        {
            m->position.x = m->lastPosition.x = x;
            m->position.y = m->lastPosition.y = y;
        }
    }

    ~PlainCursor()
    {
        if (!mouse) return;
        mouse->aiming_required = aiming;
        mouse->iTeleporting = teleporting;
        mouse->iMindControlling = mindControlling;
        mouse->iHacking = hacking;
        mouse->bSellingStuff = selling;
        mouse->position = position;
        mouse->lastPosition = lastPosition;
    }
};

HOOK_METHOD_PRIORITY(MouseControl, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MouseControl::OnRender -> Begin (RewindPlayer.cpp)\n")
    Rewind::Player::Render();
    Rewind::Speed::Render();
    Rewind::Windows::Render();
    // (While one of Rewind's windows is open, FTL's cursor doesn't see the mouse move: the window draws FTL's pointer.)
    if (Rewind::Windows::IsOpen()) Rewind::Windows::RenderPointer(validPointer);
    else
    {
        Rewind::Cycle::Render(Rewind::Player::RenderTimer());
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
// its music are silent besides (Player's UpdateSound); in a cut and in one of OPTIONS' skips they sound on.
HOOK_METHOD_PRIORITY(SoundControl, PlaySoundMix, -9000, (const std::string &soundName, float volume, bool loop) -> int)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::PlaySoundMix -> Begin (RewindPlayer.cpp)\n")
    if (!loop && Rewind::Player::Quiet()) return 0;
    return super(soundName, volume, loop);
}

// A demo watched changes nothing of the watching player's game: the volume sliders its clicks move in FTL's options
// are part of its picture, the volumes stay the watcher's. (FTL's only other caller is Settings::LoadSettings.)
#ifdef FTL_1_6_22
HOOK_STATIC_PRIORITY(SoundControl, SetSoundVolume, -9000, (float val) -> void)
#else
HOOK_METHOD_PRIORITY(SoundControl, SetSoundVolume, -9000, (float val) -> void)
#endif
{
    LOG_HOOK("HOOK_PRIORITY -> SoundControl::SetSoundVolume -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::DemosVolume()) return;
    super(val);
    Rewind::Player::KeepQuiet();
}

#ifdef FTL_1_6_22
HOOK_STATIC_PRIORITY(SoundControl, SetMusicVolume, -9000, (float val) -> void)
#else
HOOK_METHOD_PRIORITY(SoundControl, SetMusicVolume, -9000, (float val) -> void)
#endif
{
    LOG_HOOK("HOOK_PRIORITY -> SoundControl::SetMusicVolume -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::DemosVolume()) return;
    super(val);
    Rewind::Player::KeepQuiet();
}

// While the run is saved and loaded again in place (its demo's start, a checkpoint; recorded or played), the music
// plays on: the main menu's own and the load's new playlist would start it over every minute.
HOOK_METHOD_PRIORITY(SoundControl, StartPlaylist, -9000, (std::vector<std::string> &playlist) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::StartPlaylist -> Begin (RewindPlayer.cpp)\n")
    bool kept = Rewind::Recorder::Reloading() || Rewind::Input::Reloading();
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play && !Rewind::Player::Quiet())
    {
        Rewind::Log("Player: the music: a playlist of %u, first %s%s", (unsigned)playlist.size(),
                    playlist.empty() ? "none" : playlist[0].c_str(), kept ? " (kept from starting: a load in place)" : "");
    }
    if (kept || Rewind::Player::Ahead()) return;
    super(playlist);
}

HOOK_METHOD_PRIORITY(SoundControl, StopPlaylist, -9000, (int fadeOut) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::StopPlaylist -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Recorder::Reloading() || Rewind::Input::Reloading() || Rewind::Player::Ahead()) return;
    super(fadeOut);
}

// While a watched demo runs ahead of a pause, unseen, the game there reaches none of the sound: the music and the paused
// loops are the pause's, and SoundControl's own records come back with the game. (A track's end is BASS's to tell, from its
// own thread: SwitchTracks goes on as under any pause, so nothing here stops it.)
HOOK_METHOD_PRIORITY(SoundControl, UpdateSoundLoop, -9000, (const std::string &loopId, float count) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::UpdateSoundLoop -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::Ahead()) return;
    super(loopId, count);
}

HOOK_METHOD_PRIORITY(SoundControl, Restart, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::Restart -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::Ahead()) return;
    super();
}

HOOK_METHOD_PRIORITY(WorldManager, CheckMusic, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::CheckMusic -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::Ahead()) return;
    super();
}

HOOK_METHOD_PRIORITY(SoundControl, OnLoop, -9000, (bool gamePaused) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SoundControl::OnLoop -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::Ahead()) return;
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
        {
            FullSensorsRooms rooms;
            // (The demo's own pause menu: never shown, nor FTL's PAUSED for it.)
            const bool hidden = Rewind::Player::HideDemosMenu(this, true);
            super();
            if (hidden) Rewind::Player::HideDemosMenu(this, false);
        }
        Rewind::Player::RenderJumpWindow(this);   // (the viewer's window while the ship jumps: FTL draws none then)
        return;
    }
    Rewind::Player::RenderSeekScreen();
}

// FTL's warning of a critical hull (ShipStatus' hullMessage, a WarningWithLines: a red line from the hull's box, its
// "WARNING!" above the line's flat end, "HULL CRITICAL" under it, all from the warning's place) lies across REWIND:
// while REWIND is shown, the whole warning lower by HULL_DROP, the line's first point (20,22 from the place, 1.6.9's
// ShipStatus::OnInit) joined to where it began by a piece of the same red line. Drawn as WarningMessage::OnRender
// would (nothing once done or not running; flashing: 0.9 in the flash's first half, else 0.4).
static const int HULL_DROP = 22;

HOOK_METHOD_PRIORITY(WarningMessage, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WarningMessage::OnRender -> Begin (RewindPlayer.cpp)\n")
    CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
    if (!gui || this != (WarningMessage *)gui->shipStatus.hullMessage || !Rewind::Player::RewindButtonShown() || tracker.done ||
        !tracker.running)
    {
        super();
        return;
    }
    const float alpha = !flash ? 1.f : flashTracker.Progress(-1.f) <= 0.5f ? 0.9f : 0.4f;
    const Point was = position;
    position.y += HULL_DROP;
    super();
    position = was;
    const float x = (float)was.x + 20.f, y = (float)was.y + 22.f;
    CSurface::GL_DrawLine(x, y, x, y + (float)HULL_DROP + 1.f, 2.f, GL_Color(227 / 255.f, 75 / 255.f, 63 / 255.f, alpha));
    CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
}

// The last of FTL's controls drawn dimmed while a window is open (CommandGui::RenderStatic: the weapons' front layer,
// then it takes the dimming off for ShipStatus, the hull and scrap kept bright): the log panel with them, so that a
// window opened over it covers it, and it is dimmed with them. (Called from RenderStatic alone, false then true.)
HOOK_METHOD_PRIORITY(CombatControl, OnRenderInterface, -9000, (bool front) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CombatControl::OnRenderInterface -> Begin (RewindPlayer.cpp)\n")
    super(front);
    if (front) Rewind::Player::RenderLogUnder();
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

// Full sensors, for the enemy crew's tooltips (GitHub issue #3): FTL gives none for a crew member in a room the
// player's sensors don't see (ShipManager::GetTooltip skips a room that CheckVision blacked out in the tick), though
// full sensors draw them. While the watching player looks around (paused: the tooltips under their pointer), the
// rooms are as full sensors draw them for this question too, and as they were after (FullSensorsRooms): the tooltip
// is FTL's own (name, health). Not while the demo plays: its own pointer's tooltips stay as its player had them.
HOOK_METHOD_PRIORITY(CombatControl, GetCrewTooltip, -9000, (int x, int y) -> std::string)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CombatControl::GetCrewTooltip -> Begin (RewindPlayer.cpp)\n")
    if (!Rewind::Player::Looking()) return super(x, y);
    FullSensorsRooms rooms;   // (nothing unless full sensors are on)
    return super(x, y);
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
        Rewind::Player::SwapPreviewHome(this);   // (a preview shown: the ship where the demo is, for the drawing)
    }
    // (Full information on the beacon map: every line between beacons, paler, before FTL's first: DrawConnection's hook.)
    Rewind::Player::PaleLinks(full && !sectors && !bChoosingNewSector);
    super();
    Rewind::Player::PaleLinks(false);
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
    Rewind::Player::RenderMapButtons(this);   // (a sector's name under the pointer: as the demo has the map)
    if (sectors) Rewind::Player::SwapPreviewHome(this);   // (the preview's again)
}

// Full information on the sector map: FTL's names of the next sectors ("1. Engi Homeworlds") left out, as every
// sector's kind is written under it already (Player::RenderMapButtons).
HOOK_METHOD_PRIORITY(StarMap, RenderSectorName, -9000, (Sector *sector, GL_Color color) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::RenderSectorName -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::FullMap()) return;
    super(sector, color);
}

// Full information on the beacon map: before FTL's first line this frame (those from the beacon the ship is at, or
// from the one under the pointer), every other line between two beacons: the whole map's ways, the ones the ship can
// take now standing out. Solid lines of Rewind's own, light blue-grey on a dark rim: FTL's dashed one is thin and
// takes no alpha, lost in a nebula's haze, and its own are dashed, green from the ship's beacon. Drawn only.
HOOK_METHOD_PRIORITY(StarMap, DrawConnection, -9000, (const Pointf &pos1, const Pointf &pos2, const GL_Color &color) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::DrawConnection -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::PaleLinksDue())
    {
        const GL_Color rim(0.f, 0.f, 0.f, 0.6f), link(0.66f, 0.76f, 0.9f, 0.9f);
        for (int pass = 0; pass < 2; ++pass)
        {
            for (Location *from : locations)
            {
                if (!from || from == currentLoc) continue;
                for (Location *to : from->connectedLocations)
                {
                    if (!to || to == currentLoc) continue;
                    // (Each line once: from the one first in the list, or from this one if the other doesn't list it.)
                    const bool both = std::find(to->connectedLocations.begin(), to->connectedLocations.end(), from) != to->connectedLocations.end();
                    if (both && std::find(locations.begin(), locations.end(), to) < std::find(locations.begin(), locations.end(), from)) continue;
                    CSurface::GL_DrawLine(from->loc.x, from->loc.y, to->loc.x, to->loc.y, pass ? 1.5f : 4.f, pass ? link : rim);
                }
            }
        }
        CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
    }
    super(pos1, pos2, color);
}

// FTL's shake of its controls (hits on the ship, a seek's landing among them): kept for Rewind's outlines over them.
HOOK_METHOD_PRIORITY(CommandGui, UpdateShake, -9000, () -> Pointf)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CommandGui::UpdateShake -> Begin (RewindPlayer.cpp)\n")
    Pointf shake = super();
    Rewind::Player::HudShake(shake.x, shake.y);
    return shake;
}

// A look (the watched demo paused): no autosave. FTL asks for one as its ship's screens leave their upgrades or a store
// closes (Upgrades::Close, Store::Close: an event WorldManager::PauseLoop polls), and a save lands a jump under way at
// once (WorldManager::SaveGame: CheckForNewLocation(true), CommandGui::ForceJumpComplete). FTL keeps those screens shut
// during a jump; a look opens them, and the crew tab would land the ship at the next beacon, its event open. The look
// is undone anyway, the save with it.
HOOK_METHOD_PRIORITY(WorldManager, PrepareAutoSave, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::PrepareAutoSave -> Begin (RewindPlayer.cpp)\n")
    if (Rewind::Player::Looking()) return;
    super();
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
