#pragma once

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

struct ChoiceBox;
struct CommandGui;
struct GL_Color;
struct GL_Texture;
struct MainMenu;

// FTL: Rewind: exact recordings of runs, played back by running the game again on the same inputs.
// Its base: a fixed 60 Hz tick, ownership of every random number generator, input recording and playback at the
// level of CApp's input handlers, and per-tick state hashes.
namespace Rewind
{
    constexpr const char *VERSION = "0.73";  // in demos' HEAD
    extern const char *const BUILD;               // this repository's commit, "-modified" with changes (the build's)
    void RenderVersion();                         // at the top right of the loading screen (RewindCore.cpp)
    // Rewind's own texts for FTL's screens, by FTL's text name (English in every language), or null.
    const char *OwnText(const std::string &name);

    void Log(const char *format, ...);
    double RealMs();                                 // steady clock, milliseconds since the module started
    std::string Config(const std::string &key);      // rewind.cfg in the game folder: "key value" lines
    // The active profile's own settings of Rewind's (in profiles.ini, RewindProfiles.cpp): the player's name last
    // entered, for one.
    std::string Setting(const std::string &key);
    void SetSetting(const std::string &key, const std::string &value);
    std::string PlayerName();   // the name entered last for a demo: the active profile's, else another profile's
    // A setting that says something of the computer, not of the profile (where FTL Hindsight is): the active profile's,
    // else another profile's.
    std::string AnySetting(const std::string &key);
    bool MainThread();
    void *GameWindow();                              // the game's window (an HWND), or null
    // Points one import of `module` (an HMODULE: GetModuleHandleA(nullptr) for FTLGame.exe; on Linux a link_map, as
    // GameModule and RewindModule give them) at `replacement`. False if it isn't imported, or `module` is null. (`dll`
    // is Windows' only: an ELF import doesn't name its library.)
    bool PatchImport(void *module, const char *dll, const char *name, void *replacement);
    void *GameModule();                              // FTLGame.exe / FTL.amd64, for PatchImport
    void *RewindModule();                            // dbghelp.dll / FTLRewind.so (Linux: its link_map)
#ifndef _WIN32
    // FTL.amd64's own code (at its link address) at `at`: whether its `n` bytes are `expected`; and `bytes` written over
    // them (the pages made writable for it, then executable again). False if they aren't those, or couldn't be written.
    bool GameCodeIs(uintptr_t at, const void *expected, size_t n);
    bool WriteGameCode(uintptr_t at, const void *expected, const void *bytes, size_t n);
#endif
    // As the DLL loads (DllMain), before FTL's own main: FTL's one-game-at-a-time lock made this game folder's, and no
    // XInput for FTL (no game controllers: the game's input is what Rewind records).
    void OwnInstanceLock();
    void NoControllers();
    // FTL's save files (*.sav) shared with programs that read them, as a run tracker does: FTL's reads let them in, and
    // an open or a save's move they block is tried again for up to 5 s (Windows; issue #22: a checkpoint's load failed
    // and FTL crashed).
    void SharedSaves();
#ifdef _WIN32
    // CreateFileW as SharedSaves gives it to FTL: another patch of FTLGame.exe's CreateFileW import (RewindData's custom
    // game file) calls this in turn, so FTL's saves stay shared. (Windows' types: DWORDs, a HANDLE back.)
    void *__stdcall OpenGameFile(const wchar_t *path, unsigned long access, unsigned long share, void *security,
                                 unsigned long creation, unsigned long flags, void *templateFile);
#endif
    // A development copy with its own Rewind folder: FTL's %APPDATA% (settings.ini of the builds after 1.6.9) in that
    // folder's appdata\ (the development build on Windows; nothing elsewhere).
    void DevAppData();

    // The fixed tick (RewindTick.cpp): the world always advances by 1/60 s per tick, whatever the frame rate.
    namespace Tick
    {
        constexpr int RATE = 60;
        constexpr float SPEED_FACTOR = 16.f / RATE;  // FTL's step unit: 16 per second of game time

        bool Fixed();                    // on, unless rewind.cfg says "tick vanilla"
        uint32_t Count();                // ticks run since the game started
        void Pass(uint32_t ticks);       // that many ticks gone by at once (Input's PlaceLost: the game's loop stood still)
        void ClockFromHere();            // real time counts from now: what passed of this frame isn't anyone's (a run begins)
        void Settle();                   // the real time since the last frame, if the game didn't run in it: Input's NoteLost
        bool InTick();                   // inside one tick's CApp::OnLoop
        bool InRender();
        void SetRate(double rate);       // game time per real time: a demo's speed while watching (0: paused)
        void Step();                     // one tick more in the next frame (paused: a single step)
        void SetFast(bool on);           // as many ticks per frame as fit into the frame's budget
        bool Fast();
        void SetHeadless(bool on);       // no drawing while fast
        bool Unseen();                   // fast and headless: nobody sees these ticks
        // Text sizes remembered while the ticks run fast and unseen (RewindTick.cpp's hook of FTL's measuring).
        bool RememberSizes();
        void ForgetTextSizes();          // the language changed: the sizes remembered were its font's
        bool SizeKnown(int font, float x, float y, int length, const std::string &text, Pointf &size, void *&place);
        void SizeMeasured(void *place, const Pointf &size);
        void EnforceFpu();               // the floating point state every tick and every input handler runs with

        // What a keyframe's restore (Memory::GoTo) must leave as it is: how frames run ticks. The tick count goes
        // with the game, back or ahead.
        struct Keep
        {
            bool fast, headless, renderIsolation, inRender, hoverSinceDraw;
            int frameCap, drawEvery, steps, frameSteps;
            double lastFrameMs, accumulated, rate, lastRenderEndMs, lastDrawMs, lastLookMs;
            unsigned int skippedRenders;
        };
        Keep Kept();
        void PutBack(const Keep &keep);
    }

    // FTL's slowest steps done quicker, with the same result, while a watched demo's ticks run unseen (RewindFaster.cpp).
    namespace Faster
    {
        void BeforeTick();
        void AfterTick();
    }

    // Every random number generator the game's logic uses (RewindRandom.cpp).
    namespace Random
    {
        struct State
        {
            uint64_t r32;                // FTL's random32: a 64-bit LCG
            uint32_t crt;                // the C runtime's rand(), used by FTL and the stores' seeds
        };
        State Get();
        void Set(const State &state);
        void SeedAll(uint32_t seed);     // both, and the engine for new runs' seeds (RewindSeeds.cpp)
        uint32_t FreshSeed();            // a seed nothing in the game decides (the clock, the process)
        uint64_t Entropy();              // the clock and the process, drawing no seed (for marks, not seeds)
        void InstallImports();           // rand/srand of FTLGame.exe and dbghelp.dll go to ours
        uint64_t Draws();                // numbers drawn in total
    }

    // What FTL carries from one run into the next (RewindCarryOver.cpp): kept as start-up leaves it, put back at seeds.
    namespace CarryOver
    {
        void Capture();                  // before the first tick, as start-up leaves them
        void Restore();                  // at every seed: the run begins as in a fresh process
        void BeforeLoad();               // at every Continue too: the achievement tracker's flags
        void FreshWorld();               // before a load: FTL's world (map, space, screens, Flagship) made anew
        uint32_t WorldsMade();
        bool TakingWorldDown();          // in FreshWorld's WorldManager::OnCleanup (not the game closing)
        void FreshCounters(bool load);   // FTL's own counters (things' ids, the beams' side) as a new FTL has them
        void Counters(int &beamSide, int &spaceId);      // ... as they stand
        void SetCounters(int beamSide, int spaceId);
        void ResetEvents();              // the event generator alone
        void BeforeMap();                // a sector's map is made from what start-up left (StarMap::GenerateMap)...
        void AfterMap();                 // ...and the run's names, background and planet are put back
    }

    // The map ceiling (RewindCeiling.cpp): all the scrap a sector's map holds, every beacon's together. Reads only.
    namespace Ceiling
    {
        int Of(StarMap *map);            // of a map just made (a beacon's event is gone once it was visited)
        void NoteMap(StarMap *map, bool again);      // a sector's map was made (`again`: by a load)
        void OfSector(int level, int &ceiling);      // a sector's number for the time line, once its map is made (-1 until then)
    }

    // A quest's event across Rewind's own loads (RewindQuests.cpp, issue #31): made anew only at the player's own
    // Continue, as plain FTL makes it anew; a checkpoint's load keeps it (the dice it was made with).
    namespace Quests
    {
        std::string Block(StarMap *map);             // the quests' block a save gets (before the seeds' trailer)
        // "" when a save's quests' block passes (`body`: without its size and mark; `beacons`: the sector's, -1 not known)
        std::string CheckBlock(const std::string &body, int beacons);
        // A save about to be loaded: its block (`trailer`: it has the seeds' trailer, the block before it), and
        // whether the load is one of Rewind's own (Input::OwnLoad).
        void BeforeLoad(const std::string &file, bool trailer, bool keep);
        std::string List();                         // tests: the quests as they stand, a line
    }

    // What FTL's save leaves out, across Rewind's own loads (RewindUnsaved.cpp): the power last given to the systems,
    // the asteroid field, the achievements' counts.
    namespace Unsaved
    {
        std::string Block();                         // the block a save gets (before the quests' one)
        std::string CheckBlock(const std::string &body);     // "" when it passes (`body`: without its size and mark)
        void BeforeLoad(const std::string &file, bool trailer, bool keep);   // as Quests::BeforeLoad
        void AfterLoad();
        bool SomeoneDying();                         // a crew member with no health left who isn't dead yet: no checkpoint now
    }

    // Recording and playback of the input (RewindInput.cpp).
    // The game's data, modded or not (RewindData.cpp): the game's own ftl.dat or a custom game file (a package in
    // Rewind's folder, chosen for this start); complete (every file of FTL's own data), and the fingerprint of what
    // a run depends on. Chosen and checked once, at the start.
    namespace Data
    {
        void Start();
        std::string OwnFile();           // the game's own ftl.dat, beside the executable (never written)
        std::string File();              // the package the game plays: that, or a custom game file's path
        std::string InUse();             // the custom game file in use, by its name ("": the game's own ftl.dat)
        std::string InUseChecksum();     // its SHA-256 (64 hex digits; "": the game's own ftl.dat, or not worked out)
        std::string Fallback();          // why the game file chosen for this start isn't the one in use ("": it is)
        std::string Folder();            // the custom game files' folder (with '/')
        bool IsName(const std::string &name);   // a custom game file's name: a plain "<name>.dat"
        std::string Default();           // the file a start plays, by its name ("": the game's own ftl.dat)
        bool SetDefault(const std::string &name);
        bool StartOnceWith(const std::string &name);   // the next start alone plays it; then the default again
        // The active profile's own game file (profiles.ini: "gamefile <name>"; "*" or none: the game's own ftl.dat).
        // Where the default file has other rules, a start plays the profile's.
        std::string Linked();            // by its name ("": the game's own ftl.dat)
        void RunSaved();                 // the player's run was saved: under which rules, noted where they aren't the profile's
        std::string RunOf(const std::string &save);   // the game file a saved run needs ("": it continues with the rules in play)
        // A demo of other rules: a game file here that has them ("*": the game's own ftl.dat; "": none), the one
        // the demo names first; and the game started again with it for once to watch the demo (false: not written).
        std::string FileFor(const std::string &kind, const std::string &name);
        bool WatchWith(const std::string &file, const std::string &demo);
        void MenuShown();                // the main menu is drawn: back to the game file of before such a demo
        const char *Redirect(const char *path);   // Linux: a path FTL opens; the file in use for its "ftl.dat"
        // A game file as the GAME FILES tab lists it.
        struct FileInfo
        {
            std::string name, path;      // "ftl.dat": the game's own
            bool own = false, inUse = false, isDefault = false;
            bool read = false, hyperspace = false, vanilla = false;   // a package; with Hyperspace's data; FTL's own rules
            int files = 0, missing = 0;
            std::string fingerprint;     // its rules' (64 hex digits; what demos compare)
            std::string checksum;        // the file's SHA-256 (64 hex digits); "" until Checksum worked it out
            std::string kind;            // in words: "FTL's own (1.6.22)", "vanilla rules, other looks", "modded rules", ...
            std::string unfit;           // why a start can't play it ("": it can)
            uint64_t size = 0, written = 0;
        };
        std::vector<FileInfo> List();    // the game's own ftl.dat, then the custom game files by name
        bool Checksum(FileInfo &file);   // its checksum worked out (a second for FTL's 280 MB) and kept
        // HEAD's `data`: "vanilla" (what a run depends on is FTL's own), "content-<16 hex digits>" (modded: demos play
        // where it is the same), "unreadable".
        const char *Kind();
        bool Complete();
        std::string Problem();           // what is wrong with it, in a sentence ("" when nothing)
        void MenuOpened();               // the main menu opens: an incomplete ftl.dat said once, in a notice
        bool InRules(const std::string &name);   // a package's file that the rules' fingerprint counts
    }

#ifdef REWIND_MODS
    // Mods (RewindMods.cpp): the .ftl and .zip files of <Rewind's folder>/mods, switched on and put in order in the
    // PROFILES window's MODS tab, and made into a custom game file: the game's own ftl.dat with them applied as
    // ftlman applies them (ModEngine.cpp). Not in the web player.
    namespace Mods
    {
        std::string Folder();            // (with '/')
        struct Info
        {
            std::string file, path;      // the file's name, and where it is
            bool on = false;
            std::string title, author, version;   // its mod-appendix/metadata.xml's ("": none)
            std::string kind;            // in words: "changes rules", "looks and sound", "needs FTL: Hyperspace", ...
            std::string unfit;           // why it can't be applied here ("": it can)
            int files = 0;               // of the game file, written or changed
            uint64_t size = 0, written = 0;
        };
        std::vector<Info> List();        // in their order (mods.ini); files new in the folder last, off
        // Each mod's file is read once while it stays as it is: what it is, and, for one that is on, its checksum. How many
        // of the folder's (`of`) aren't read yet, and the next one's name and size; ReadNext reads that one. List and
        // SetName read what is left.
        size_t Unread(size_t &of, std::string &next, uint64_t &size);
        void ReadNext();
        bool Save(const std::vector<Info> &mods);   // their order, and which are on
        // The game's own ftl.dat with the mods that are on, in their order, written as the custom game file `name`
        // (a game file of that name is replaced; never the one in use). False: nothing changed, `error` says why.
        bool Build(const std::string &name, std::string &error, std::vector<std::string> &warnings);
        // APPLY. A set of mods in their order has one game file, named by the game: "mods-<8 hex>.dat", the digits
        // from the engine's number, the game's own ftl.dat's checksum and each mod's, in order ("": no mods, the
        // game's own ftl.dat). Apply finds it (made here before of the same, as its note says) or makes it (`made`).
        std::string SetName(const std::vector<Info> &set);
        bool Apply(const std::vector<Info> &set, std::string &name, bool &made, std::string &error, std::vector<std::string> &warnings);
        // A demo's mods (its META game_mods, "<file> <8 hex>; ...") as they are in the mods folder, in its order;
        // false when one isn't there, has other contents, or the line doesn't name them all.
        bool Named(const std::string &gameMods, std::vector<Info> &set);
        // The mods a custom game file was made of here, in a line ("": not made here, or changed since); `brief`:
        // for a demo (META game_mods), at most 200 characters.
        std::string Of(const std::string &name, const std::string &checksum, bool brief = false);
    }
#endif

    namespace Index
    {
        struct Mark;
        struct LogLine;
    }

    namespace Input
    {
        enum class Mode { Off, Record, Play };
        Mode GetMode();
        bool WorldFromPlayback();        // the world in memory is a watched demo's (until the next recording)
        void NoteFocusPause(bool paused, bool autoPause);   // a pause from the window's focus, while recording
        bool CheckingFocus();            // ... in FTL's look at the window's focus, while recording
        // Real time in which the game ran no tick while a run is recorded (its full screen left with Alt+Tab, the
        // computer asleep, the window dragged, a frame of more than MAX_CATCH_UP ticks), in ticks: the run's time is
        // real time, so it goes into the demo as a frozen stretch (PlaceLost, at a frame's start), or, where no tick
        // can be put in any more (SettleLost: the timer stops, the session ends), as time away.
        void NoteLost(uint32_t ticks, bool test = false);
        void PlaceLost();
        void SettleLost();
        // A watched demo of before 0.72, whose timer ran on after a run was lost (Index).
        bool LossStopsTimer();
        uint32_t RunTick();              // ticks since the recording (playback) began
        std::string Utc();               // now, by the computer's clock, as META's times are written
        // `name`: the demo is named for its META when it is written (DemoFileName, in the folder of `path`): the
        // recorder's demos; otherwise written to `path` as it is.
        bool StartRecording(const std::string &path, bool name = false);
        void StopRecording();            // writes the file
        void DiscardRecording();         // no file
        void SetMeta(const std::string &key, const std::string &value);   // a demo's META entry (result, ship, ...)
        std::string GetMeta(const std::string &key);
        std::vector<std::pair<std::string, std::string>> Head();   // HEAD as this build writes it
        // The game's rules a demo was played by (HEAD "rules"; for a demo without it, its "game"'s): demos of the
        // same rules play alike in every build that has them. FTL 1.6.9, 1.6.14 and 1.6.22 play alike ("FTL 1.6"):
        // a demo of one plays in the others as it was recorded.
        std::string Rules(const std::vector<std::pair<std::string, std::string>> &head);
        // A demo of those rules plays here: the same, or (a demo of before 0.69, HEAD data "modded") any modded data.
        bool SameRules(const std::vector<std::pair<std::string, std::string>> &theirs, const std::vector<std::pair<std::string, std::string>> &ours);
        // Whether a demo of that version of Rewind (HEAD "rewind") plays in this one: any from 0.6, the first public
        // release, up to this one. A later change to how the game plays goes by the demo's version, so older demos
        // keep playing; a newer one's may need what this version doesn't have.
        bool PlaysVersion(const std::string &rewind);
        std::string VersionProblem(const std::string &rewind);   // why it doesn't, in a sentence ("" when it does)
        void NoteHangar();             // the hangar opens (the recorder's: it opens by itself)
        // A demo's run saved and left (the main menu, or the game closing): a partial demo, which waits for Continue
        // to load the save (META continue_save, its CRC-32C) and the recording to go on in it. `closing`: the game
        // closes.
        bool SuspendRecording(const std::string &saveCrc, bool closing);
        bool ResumeRecording(const std::string &demo);   // a partial demo SuspendRecording left
        // A crash leaves the journal ("<demo>.part") and, beside it, its note of the run's last save ("<demo>.part.save":
        // how far the journal was written, the tick, the save's CRC-32C, META as it stood). At the next start such a
        // journal becomes the partial demo that waits for Continue, as if the run had been left there (LEAVE 2: the
        // game crashed): the demo written, "" when it can't be (no note, or the run's save isn't that one anymore).
        std::string RecoverJournal(const std::string &journal);
        void NoteGameSave(bool closing);                 // FTL saved the run (`closing`: as the game closes)
        // The recorded run is over (the game over screen opens): into the journal and its note at once, so that a game
        // that dies from here on leaves the run's finished demo, with its result, and no save goes on in it. "": FTL's
        // Restart begins a new run in the same demo.
        void NoteRunOver(const std::string &result);
        void NoteMeta();                 // that note again, with META as it stands now (the name and comment entered)
        std::string WaitingFor(const std::string &demo); // the CRC of the save that partial demo waits for
        bool OwnWaiting(const std::string &demo);        // ... and it is the one this profile wrote (its own list says)
        // A new demo for a run another version's demo held (ResumeRecording refused it): "continues" names that demo,
        // and its cycle code goes on.
        void CarryOn(const std::string &demo);
        bool FinishWaiting(const std::string &demo, const std::string &result);   // its run was given up
        std::string RecordingPath();     // the demo being recorded ("" when none)
        std::string WrittenDemo();       // the demo the last recording was written to ("" when it wasn't)
        // A finished demo's META with these entries set (a given-up run's player and comment, asked for after): the
        // demo's path then (renamed for its META: DemoFileName), "" when it couldn't be written.
        std::string SetDemoMeta(const std::string &demo, const std::vector<std::pair<std::string, std::string>> &entries);
        // A demo's file name, from its META, given when it is written (the end of a run, Save and Quit, a given-up
        // run kept, a fragment kept): the run's start by the player's clock, the ship's type and the player's
        // ("unnamed" until one is given), e.g. "2026-11-10_21-04-33_Kestrel-A_Ace.dem"; a fragment's has
        // "fragment" and its own name in place of the player's. Letters, digits, '.' and '-' only (a space: '-').
        std::string DemoFileName(const std::vector<std::pair<std::string, std::string>> &meta);
        void BeforeLoad(const std::string &file);        // Continue: seeds, and records LOAD with the save
        void AfterLoad();                // ...and the save is loaded
        void RecordCheckpointLeave();    // the recorder's checkpoint: LEAVE 1 (the playback goes to the main menu too)
        bool Reloading();                // a playback goes through a checkpoint's save and load (not drawn, silent)
        // The demo's checkpoints: its loads (the run's start, its checkpoints, each Continue), as (tick, event).
        std::vector<std::pair<uint32_t, size_t>> Checkpoints();
        void RestartPlaybackAt(size_t event);   // the playback from that load on (the game in the main menu)
        bool WorldCarried();             // the load about to come: a demo of before 0.71's, in line (FTL's world stays)
        bool OwnLoad();                  // the load about to come is Rewind's own (a checkpoint): quests and the save stay
        bool QuestBlock();               // saves get the quests' block (not a playback of a demo that has none)
        bool UnsavedBlock();             // ...and the block of what FTL's save leaves out, likewise
        bool KeepsUnsaved();             // the load about to come is Rewind's own and keeps that too
        bool CargoOverTwice();           // a demo of before 0.71 plays: its log has an over-capacity item twice
        bool LogBefore(double version);  // a demo whose log was made by the rules of before that version plays, here
        bool JumpsTwice();               // a demo plays whose META counts a jump to the next sector twice (no jumps_rule)
        void MouseAsRecorded(long event);       // the game's mouse where the recording's was at that load (-1: the first)
        void ReleaseHeldButtons();              // the buttons the demo holds down let go, for a look (its undo: held again)
        // FTL's hotkeys as keys alone, list by list in FTL's order: the watching player's own, which a playback keeps
        // apart while the recording's are in force (its keys mean what they meant to its player), and the game's, in
        // force now. Set in place, with no allocation (across a restore: the web player's options while watching,
        // RewindPlayer.cpp). The player's own by FTL's name, as Settings::GetHotkey gives the game's (no playback: the
        // game's).
        struct HotkeyKeys
        {
            static const int LISTS = 4, MAX = 64;
            int count[LISTS];
            int key[LISTS][MAX];
        };
        bool PlayersHotkeys(HotkeyKeys &keys);   // false: none kept (no playback), or more than HotkeyKeys holds
        void SetPlayersHotkeys(const HotkeyKeys &keys);
        bool GameHotkeys(HotkeyKeys &keys);
        void SetGameHotkeys(const HotkeyKeys &keys);
        int PlayersHotkey(const std::string &name);
        const char *PlayersControl(int key);     // the watching player's own FTL control with this key, if any
        // The watching player's own options a playback keeps apart, where they set them anew while it runs: in
        // REWIND's play (FTL's options there are theirs: the keys, the event choice selection, the volumes; across
        // RETURN's restore, which would take them back), and in FTL's options while watching (the volumes, the keys, OwnLook).
        struct Own
        {
            bool changed;
            int dialogKeys, sound, music;
            HotkeyKeys keys;
            int textSize;                // (FTL's event text size)
        };
        Own KeptOwn();
        void PutBackOwn(const Own &own);
        void SetPlayersVolumes(int sound, int music);
        void OwnSet();                   // (another of theirs set while a demo is watched: saved as the playback ends)
        // FTL's options that are the watching player's own besides, how the game looks and runs and nothing of what a run does:
        // as its settings have them now; and set while a demo is watched, theirs after it too.
        struct OwnLook
        {
            bool vsync, frameLimit, lowend, colorblind, showPaths, achPopups, altPause;
        };
        OwnLook GameLook();
        void ShowPlayersLook();          // the settings as the player's own are, whatever the demo's clicks made of them (in a look)
        void SetPlayersLook(const OwnLook &look);
        // The window's mode (FTL's three values of full screen or a window) as FTL last applied it: kept over a restore, which
        // takes back FTL's record of it and not the window.
        struct WindowMode
        {
            int fullscreen = 0, current = 0, last = 0;
            bool known = false;
            bool own = false;            // (switched in FTL's options while watching: saved as theirs)
        };
        WindowMode KeptWindowMode();
        void PutBackWindowMode(const WindowMode &mode);
        // The viewer's input while the demo runs ahead of their pause (Player::Ahead), kept until the game is back there,
        // then given to it as if it came then: in game coordinates, the mouse's moves one after another as one.
        struct HeldBack
        {
            static const int MAX = 64;
            struct
            {
                int kind, args[7];
            } list[MAX];
            int count;
        };
        HeldBack TakeHeldBack();         // (and none is kept any more)
        void GiveBack(const HeldBack &held);
        // REWIND: the playback taken over at its tick (between ticks): the demo's input no longer played, the watching
        // player's played and kept (the fragment), the playback's sandbox as it was. False if it can't be.
        bool TakeOver();
        bool TakenOver();
        uint32_t BranchTick();
        // A fragment watched begins where its player took over REWIND (META fragment_branch; its input from the
        // checkpoint before that runs unseen): that tick, else 0.
        uint32_t PlaybackStartsAt();
        // A demo note (F11) written in REWIND's play: the fragment's, at that tick of the playback.
        void NoteTaken(uint32_t tick, const std::string &text);
        void NoteTakenSpeed();           // REWIND's play used the speed keys: the fragment's META speedhack
        // The fragment so far as a demo of its own: the demo's last load before the branch (its save), the demo's input
        // from there to the branch, then the player's; ticks from that load. `meta`: over what it knows itself.
        // `offset`: added to its fragment_from (the playback a fragment of a demo itself: that demo's tick where it
        // begins, so the new one names that demo's ticks). `marks`, `log`: the demo's time line markers and annotation
        // log (at its ticks): the fragment gets those of its stretch, and after the branch the play's own (Index), so
        // that it is watched as a demo is, its pauses, event boxes and decisions known.
        bool WriteFragment(const std::string &path, const std::vector<std::pair<std::string, std::string>> &meta, uint32_t offset,
                           const std::vector<Index::Mark> &marks, const std::vector<Index::LogLine> &log);
        // CLIP: the demo's own ticks `from` to `to` as a fragment, nothing of the watching player's: the demo's last load
        // at or before `from` (its save), its input from there to `to` with each save it loads on the way, the state
        // hashes; of `notes` (the demo's, at its ticks) those from `from` to `to`, and of its `marks` and `log` those of
        // its stretch. Watched, it begins at `from` (META fragment_branch).
        bool WriteClip(const std::string &path, const std::vector<std::pair<std::string, std::string>> &meta, uint32_t from,
                       uint32_t to, const std::vector<std::pair<uint32_t, std::string>> &notes, uint32_t offset,
                       const std::vector<Index::Mark> &marks, const std::vector<Index::LogLine> &log);
        std::string PlaybackSaveFile();  // a playback's continue file (the player's own stays untouched)
        bool StartPlayback(const std::string &path);
        bool PlaybackEnded();
        void SkipRest();                 // the rest of a playback's input stays out (leaving it; a frozen idle stretch ends)
        void RestartPlayback();          // from the first event again, the game at the main menu (a seek back)
        void StopPlayback();             // the player's options back
        uint32_t PlaybackLength();
        // A playback's actions of the player (keys, clicks, the wheel, text; not moves or releases): the first one at
        // or after a tick, the last one at or before it. NO_ACTION when there is none.
        constexpr uint32_t NO_ACTION = 0xFFFFFFFFu;
        uint32_t NextAction(uint32_t tick);
        uint32_t LastAction(uint32_t tick);       // the recording's last tick
        uint32_t Handled();              // input events that have reached the game
        void BeforeTick();               // playback: the events recorded before this tick
        void AfterTick();                // a demo's state hashes: taken, or checked
        uint32_t NextHash();                 // the tick of the next state hash to compare (NO_ACTION: none left)
        bool Desynced();                 // a playback's state differed from the recording's
        void ClearDesync();              // (the player goes again from further back)
        // A playback's state hashes: the demo's, and how many of them were compared so far.
        void SyncCounts(size_t &checked, size_t &total);
        // The profile's unlocked ships, which a run must not play by (RewindInput.cpp, "The profile's unlocked ships"):
        // FTL's line for an unlock is taken off the event's text before its box is made.
        void UnlockAsked(int ship, int layout);       // ScoreKeeper::UnlockShip is called: FTL adds the line after it
        void BeforeChoiceBox(LocationEvent *event);   // WorldManager::CreateChoiceBox is about to make the box
        // A demo of before 0.69 has the line where its player didn't have the ship: what a playback takes for it and
        // has learned. It stays across a keyframe's restore (KeptUnlocks before Memory::GoTo, PutBackUnlocks after):
        // no pointers.
        struct Unlocks
        {
            static const int SITES = 8;
            uint32_t locked = 0;         // ships (bits) taken as locked when the run began
            uint32_t tried = 0;          // ships that were tried so (kept in `locked`, or taken out again)
            uint32_t unlockedAt[12];     // the tick the playback's run unlocked each ship (NO_ACTION: it hasn't)
            int trial = -1;              // the ship on trial ...
            uint32_t trialTick = 0;      // ... since the playback differed from the recording at this tick
            int siteCount = 0;
            struct
            {
                uint32_t tick;
                int ship;
            } sites[SITES];              // where the run may have unlocked a ship: the newest last
            // FTL's low-end mode ("The low-end mode", below): what a playback takes for a demo of before 0.70.
            bool lowEnd = false;         // the demo taken as recorded with that mode on
            bool lowEndTried = false;    // (tried once: kept, or taken back)
            bool lowEndTrial = false;    // on trial ...
            uint32_t lowEndTick = 0;     // ... since the playback differed from the recording at this tick
            uint32_t lowEndSite = 0;     // the last tick that mode would have played otherwise, plus one (0: none yet)
            // FTL's beam side at a load whose counters the demo doesn't say (a fragment or clip cut from a demo of
            // before 0.70: "FTL's counters at a cut's start", RewindInput.cpp).
            int sideLoad = -1;           // the load (its save's number) whose side is guessed
            int side = 0;                // the guess (0: as a new FTL has it)
            int sideTried = 0;           // how many of the other three were tried there
            bool sideDone = false;       // (all four were played: the best of them stays)
            int sideBest = 0;            // the side the playback got furthest with ...
            uint32_t sideBestTick = 0;   // ... to this tick, where it differed
            // FTL's event text size at a session's start, where the demo doesn't say it (one of before 0.71: "The
            // event text size", RewindInput.cpp). The guesses by number: 0 is the size the session began with, then
            // FTL's other sizes.
            static const int TEXTS = 8;
            int textLoad = -1;           // the session (its first load's save) whose size is guessed
            int text = 0;                // the guess
            int textTried = 0;           // how many of the others were tried there
            int textOwn = 12;            // (the size that session began with: the others are the ones tried)
            bool textDone = false;       // (all of them were played: the best of them stays)
            int textBest = 0;            // the size the playback got furthest with ...
            uint32_t textBestTick = 0;   // ... to this tick, where it differed
            int textCount = 0;
            struct
            {
                int load;
                int text;
            } texts[TEXTS];              // the sessions guessed before that one, and what stayed for each: the newest last
            // The event choices of such a demo as its log has them ("The event choices", RewindInput.cpp).
            bool byLog = false;          // they are taken so
            bool logTried = false;       // (tried once: kept, or taken back)
            bool logTrial = false;       // on trial ...
            uint32_t logTick = 0;        // ... since the playback differed from the recording at this tick
            uint32_t logSite = 0;        // the last tick the playback took a choice otherwise than the log says, plus one (0: none yet)
        };
        Unlocks KeptUnlocks();
        void PutBackUnlocks(const Unlocks &unlocks);
        // After a keyframe's restore: the table of ships as the playback has it at that tick (a keyframe taken before
        // OtherUnlocks learned of other ships holds the table as it was).
        void ShipsAgain();
        void NoteUnlock(int ship, int layout);   // ScoreKeeper::UnlockShip is about to unlock it
        // A playback differed from its demo at `tick` (a state hash, a marker, a log entry): true when it now takes
        // the demo's player to have had other ships unlocked, and the stretch is worth playing again from a save.
        bool OtherUnlocks(uint32_t tick);
        std::string TrialShip();   // the ship OtherUnlocks takes as locked now, on trial ("" none)
        // The low-end mode (FTL's "dynamic backgrounds" off, settings.ini's lowend): a run must play the same with it
        // on or off, so its logic never sees the option and drawing changes nothing of it (RewindRenderLogic.cpp). Before
        // 0.70 it did change a run, and a demo doesn't say how it was recorded: where a playback differs close after
        // a place that mode plays otherwise (a hazard's beacon), OtherUnlocks takes the demo as recorded with it on.
        bool LowEnd();             // the playback plays as FTL's low-end mode did
        std::string LastFragment();   // the fragment or clip last written, its file ("": none yet)
        bool LowEndChanged();      // OtherUnlocks's last answer took it so, or took that back: there again from a save
        bool SideChanged();        // OtherUnlocks's last answer took FTL's beam side at a load otherwise: likewise
        void NoteLowEndSite();     // the tick under way is such a place
        // The event text size (FTL's hotkeys for it; FTL keeps it from run to run until it is closed, and no save
        // has it) decides where an event's choices sit. A recording says it with its options (OPT) and a playback
        // has it so; the watching player's own is back when the playback stops. A demo of before 0.71 doesn't say
        // it: where its playback takes a choice otherwise than its log has it and then differs, the other sizes
        // are tried from the session's start (OtherUnlocks).
        bool TextSizeChanged();    // OtherUnlocks's last answer took another event text size: there again from a save
        std::string TrialTextSize();   // what it takes now, in words ("" FTL's own)
        // The event choices. A recording says each choice its player took (CH), and a playback takes that choice
        // in that tick, whatever its clicks and keys land on there: where the choices sit (fonts, texts, the text
        // size) is then no part of how the run plays. A demo of before 0.71 has them in its log only: its clicks
        // decide, and where that differs from the log and the playback then goes out of step, the log's are
        // taken (OtherUnlocks).
        void BeforeChoice(ChoiceBox *box);            // ChoiceBox::GetChoice is about to ask the event box
        void NoteChoice(ChoiceBox *box, int choice);  // ... and the box gave this choice: a recording says so
        bool ByLog();              // the playback takes the choices as the demo's log has them
        bool ByLogChanged();       // OtherUnlocks's last answer took them so, or took that back: there again from a save
        // A playback's choices that its own input would have taken otherwise (another one, none, or one where the
        // demo has none): how many so far, and the first one's tick.
        void ChoicesOverruled(unsigned &count, uint32_t &first);
        // A playback's demo as its input has it: the sessions (its loads but the checkpoints') and the first
        // load's seed (the seed of Rewind's generators, META "seed").
        int PlaybackSessions();
        uint32_t PlaybackSeed();
        // The stretches of a playback's demo from `from` to `to` without the player's input for `length` ticks or more.
        std::vector<std::pair<uint32_t, uint32_t>> QuietStretches(uint32_t from, uint32_t to, uint32_t length);
        uint32_t LastInputTick();        // the tick of a playback's last input of the player's (NO_ACTION: none)
        bool Frozen();                   // an idle stretch frozen (FREEZE): the game's loop stands still until the next input
        uint32_t NextEventTick();        // a playback's next event's tick (NO_ACTION: none)
        double VirtualTime();            // what the game's clock (time_now) says on the main thread

        void Seed(uint32_t seed);        // a new run's seed
        void Key(int key);               // a key pressed for the player, down and up: an input like theirs, recorded like it
    }

    // The demo file (RewindDemo.cpp; docs/demo-format.md): a header, chunks with a CRC-32C each, a SHA-256 at the end.
    namespace Demo
    {
        struct Chunk
        {
            std::string tag;             // four characters: HEAD, META, INIT, INPT, SYNC, ...
            std::string data;            // the payload, uncompressed
        };
        // The most a demo may hold: a file, a chunk's unpacked payload, all its chunks unpacked, how many chunks; its
        // HEAD and META (unpacked, together), the pairs of one chunk, a save. A real demo of hours is a few MB, its
        // META a few KB, a save under 20 KB. A crafted one declaring more is refused before anything is allocated:
        // running out of memory ends the game.
        const size_t MAX_FILE = 16u << 20, MAX_CHUNK = 4u << 20, MAX_UNPACKED = 32u << 20, MAX_CHUNKS = 200000;
        const size_t MAX_SUMMARY = 256u << 10, MAX_PAIRS = 4096, MAX_SAVE = 1u << 20;
        uint32_t Crc32c(const void *data, size_t size, uint32_t crc);
        // SHA-256 (RewindDemo.cpp): a demo's END, the game's data (RewindData.cpp). Digest: 32 bytes, once.
        class Sha256
        {
            uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
            uint8_t block[64];
            size_t used = 0;
            uint64_t bits = 0;
            void Compress();

        public:
            void Add(const void *data, size_t size);
            std::string Digest();
        };
        void PutU32(std::string &out, uint32_t v);
        void PutVarint(std::string &out, uint64_t v);
        bool GetVarint(const std::string &in, size_t &at, uint64_t &v);
        void PutSigned(std::string &out, int64_t v);   // zigzag
        bool GetSigned(const std::string &in, size_t &at, int64_t &v);
        std::string Pairs(const std::vector<std::pair<std::string, std::string>> &pairs);   // HEAD, META, INIT
        bool ParsePairs(const std::string &data, std::vector<std::pair<std::string, std::string>> &pairs);
        bool IsDemo(const std::string &path);
        bool ReadFile(const std::string &path, std::string &bytes);
        // zlib with a dictionary: a save after another is mostly the same bytes (8 KB a save, 250 bytes this way).
        std::string DeflateWith(const std::string &data, const std::string &dictionary);
        bool InflateWith(const std::string &packed, const std::string &dictionary, size_t size, std::string &out);
        // complete: "END " came, and its SHA-256 matched. `upTo`: the file's first bytes only (a journal as far as a
        // note of it says it was written).
        bool Read(const std::string &path, std::vector<Chunk> &chunks, bool &complete, std::string &error,
                  size_t upTo = (size_t)-1);
        // The chunks a file begins with, as far as they are HEAD and META (a finished demo's first two): what a browser
        // shows, read without the rest. False when it isn't a demo of this format.
        bool ReadStart(const std::string &path, std::vector<Chunk> &chunks, std::string &error);
        // A recording's journal: chunks appended, and flushed, as it grows.
        struct Journal
        {
            FILE *file = nullptr;
            uint64_t size = 0;                      // the bytes written to it
            bool Open(const std::string &path);
            bool Reopen(const std::string &path);   // a journal written before, to append to
            void Append(const Chunk &chunk, bool compress);
            void Close();
        };
        // The demo, written from its journal with `meta` (the journal's own chunks, SUSP, are left out).
        // `extra`: chunks after the journal's (the end of a run saved for Continue, for one). `upTo`: the journal's
        // first bytes only (Read).
        bool Finish(const std::string &journal, const std::string &path, const Chunk &meta, std::string &error,
                    const std::vector<Chunk> &extra = {}, size_t upTo = (size_t)-1);
    }

    // The check of a save before FTL loads it (RewindSave.cpp): FTL's loader trusts its file, a demo's saves are anyone's.
    namespace Save
    {
        // Why a save isn't one FTL 1.6 wrote, whole and within what a run can hold ("": it is). Needs the game's data
        // loaded (the main menu is up).
        std::string Problem(const std::string &save);
    }

    // A demo's time line markers (INDX) and annotation log (LOGS), from the game's state (RewindIndex.cpp).
    namespace Index
    {
        // (DIVE: the beacon just reached is rebel-controlled; it follows that beacon's BEACON.)
        enum MarkKind { SECTOR, BEACON, FIGHT, STORE, EVENT, PAUSE, SESSION, OUTCOME, TIMER, RESTART, IDLE, DIVE, AWAY, MARK_KINDS };
        struct Mark
        {
            uint32_t tick;               // the ticks run when it was seen
            int kind;
            int value;
        };
        std::vector<Mark> ReadMarks(const std::string &demo);   // a demo's INDX markers
        void Reset();                    // a recording or playback begins (META's counts carry on)
        void NoteChoice(ChoiceBox *box, int choice);   // the player's choice in an event box
        void NoteSession(int session, bool mark = true);   // Continue (a checkpoint's load: no mark)
        void NoteRestart();              // FTL's Restart: a new run in the same demo
        void StartTimer();               // a demo that begins where its run's time begins
        // The run's time: real time from its start (TIMER 1) to its stop (TIMER 0: the flagship breaks apart, or the
        // run is lost). It is the demo's ticks and the time away (AWAY, META timer_away): real time of the run that
        // the demo has no ticks for, from a session's end to the next one's Continue.
        bool TimerRuns();                // recording: started, not stopped
        void NoteAway(uint32_t ticks);   // recording: that much time away, now
        void NoteStill(uint32_t ticks);  // recording: a frozen stretch that long was just put in (Input's PlaceLost)
        struct RunTimer
        {
            bool started = false, stopped = false;
            uint32_t from = 0, stop = 0;     // the ticks of its start and stop
            uint64_t ticks = 0;              // the run's time
        };
        RunTimer TimerAt(const std::vector<Mark> &marks, uint32_t tick);   // as a demo's markers have it at that tick
        bool TimerRanOn(const std::vector<Demo::Chunk> &chunks);   // a run was lost in it and the timer didn't stop
        // Idle: ten seconds and more of a run without the player's input (the mouse's moves too) and
        // without a change in the game (the state hash without its generators: nothing moves, charges, burns, fights).
        // The recorder marks such a stretch (IDLE: its length so far, once it is seen; 0 where it ends) and leaves
        // the state hashes out while it lasts; the time line shows it grey, and SKIP skips it.
        constexpr uint32_t IDLE_TICKS = 600;
        constexpr uint32_t STILL_LEAD = 30;   // SKIP lands this many ticks before a pause's or an idle stretch's end
        void NoteInput();                // the recorder: one of the player's inputs, of any kind
        bool Idle();                     // the recorder: the run is in an idle stretch it has marked
        uint32_t IdleFor();              // ... and for how many ticks so far (0: not idle)
        // A demo note (the recorder's): a LOGS entry now, its value the tick its box opened; its text in META "notes".
        void AddNote(uint32_t opened, const std::string &text);
        // (A speed line's value, since 0.71: a speed switched on or off, a held key pushed or let go. 0: 0.70's "used". Its
        // text, since 0.72: "<the key's speed> <its number, 0: speed up, speed down> <the game's speed from there on>".)
        enum SpeedLine { SPEED_USED, SPEED_ON, SPEED_OFF, SPEED_PUSH, SPEED_RELEASE };
        void AddSpeed(int what, const std::string &text);   // the speed keys used (Speed): a log line, and META speedhack while recording
        std::vector<std::pair<uint32_t, std::string>> ReadNotes(const std::string &demo);   // (the ticks they opened)
        // The annotation log (LOGS): what the run did, for the player's log panel. Kinds as LOGS has them.
        // (LOG_SPEED, since 0.70: the speed keys were used from here on. The player's, as a note is: a replay has none.)
        // (Since 0.72: LOG_RENAMED, a crew member's new name; LOG_LEFT, an item left behind for want of room; LOG_OFFERED, what
        // a store had for sale; LOG_FOUGHT, a fight that ended. Since 0.73: LOG_SHOTS, a fight's shots and damage by weapon;
        // LOG_MOMENT, one of its close calls: Fights; LOG_GAVE, after a LOG_CHOICE, the box's event: Choices::Gave.)
        enum LogKind { LOG_CHOICE, LOG_BOUGHT, LOG_SOLD, LOG_GAINED, LOG_LOST, LOG_UPGRADED, LOG_NOTE, LOG_DIED, LOG_DISMISSED, LOG_CLONED, LOG_SPEED,
                       LOG_RENAMED, LOG_LEFT, LOG_OFFERED, LOG_FOUGHT, LOG_SHOTS, LOG_MOMENT, LOG_GAVE };
        struct LogLine
        {
            uint32_t tick;               // (a note's: when its box opened)
            int kind;
            int value;                   // a choice's number, scrap paid (less than 0) or got, a new level
            std::string text;            // a choice's text, an item's blueprint, "crew <species> <name>", a system
        };
        std::vector<LogLine> ReadLog(const std::string &demo);
        std::vector<LogLine> Shown(const std::vector<LogLine> &log);   // ... as it is shown: a demo's of before 0.72 with its renames
        // Whether a fight of a demo's log or META is the one before it once more: 0.72 and 0.721 logged a fight left by a jump to
        // the next sector again, for the two seconds until the ship arrived. (The site: leftTwice, src/runsum.ts.)
        struct Fight
        {
            std::string ship, how;
            int hull, ticks;
        };
        Fight FightOf(const LogLine &line);   // a LOG_FOUGHT line's
        bool LeftTwice(const Fight &was, const Fight &now);
        void AfterTick();                // recording or playing: what changed
        // What a playback worked out again: its markers and log so far (the demo's INDX and LOGS, but for its idle
        // stretches and notes, which only a recording sees), and the pauses it counted (the player's, the game's).
        void Replayed(std::vector<Mark> &marks, std::vector<LogLine> &log);
        void PauseCounts(int &pauses, int &autoPauses);
        std::string TakeMarkers();       // the INDX payload of the markers since the last take ("" if none)
        std::string TakeLog();           // the LOGS payload likewise
        // The INDX and LOGS payloads of markers and log lines given, in the order of their ticks: a fragment's ("" if none).
        std::string EncodeMarks(const std::vector<Mark> &marks);
        std::string EncodeLog(const std::vector<LogLine> &lines);
        // A recording that goes on in a partial demo (Continue): the demo's markers and log so far, for the summary.
        void Prior(const std::vector<Demo::Chunk> &chunks);
        // The run's summary for META (summary=1, docs/demo-format.md): its counts, sectors, upgrades, items and the
        // ship as the run's last tick left it. The last run's, after FTL's Restart.
        std::vector<std::pair<std::string, std::string>> Summary();
    }

    // FTL's sound across a keyframe's restore (RewindSound.cpp): BASS plays on while the game's records of what it
    // plays go back. Kept() before Memory::GoTo, PutBack() after it.
    namespace Sound
    {
        struct Keep
        {
            static const int CHANNELS = 64, TRACKS = 24, NAME = 64;
            bool known;                  // FTL's sound control, started with BASS
            int channels;                // the loops' channels before the restore
            uint32_t channel[CHANNELS];
            bool music;                  // the music below (its names fit)
            int currentMusic, tracks;
            bool combatMusic;
            float musicDelay;
            uint32_t lastSync;
            char fadingMusic[NAME], track[TRACKS][NAME];
        };
        Keep Kept();                     // the loops paused, as FTL's pause does
        void PutBack(const Keep &keep);  // the keyframe's silent loops started again by the next tick, the later ones
                                         // stopped, the music as it plays
        // The watch over (the main menu): the run's loops (a fire, a breach, ...) stopped. FTL updates them only while
        // a run is played, so one left sounding at the way out sounded on in the main menu.
        void StopLoops();
        // While the demo runs ahead of a pause, unseen (Player::Ahead), the music plays on and the game there is kept from
        // it (Player's hooks). BASS changes one thing by itself meanwhile, at a track's end: the track, and what tells of
        // its end. They stay over the way back.
        struct Track
        {
            bool known;
            int current;
            uint32_t sync;
        };
        Track TrackNow();
        void PutTrack(const Track &track);
        // FTL's main menu ends a fight's music as it opens (SoundControl::StopCombat, nothing where the fight flag is off): the
        // flag is off while this lives, if `held`, and as it was after.
        struct FightHeld
        {
            explicit FightHeld(bool held);
            ~FightHeld();
            bool *flag;
            bool was;
        };
    }

    // The web player's build (RewindWeb.cpp): a demo opened from the page it is watched on.
    namespace Web
    {
        bool ViewOnly();                 // the page's demo is all there is: no CLIP, no way out of the demo (REWIND is there)
        void FragmentKept(const std::string &file);   // a REWIND fragment was written: the page saves it for the viewer
        std::time_t Now();               // the viewer's clock, as the page told it (a fragment's date); elsewhere the computer's
        // A setting the viewer changed (the watching OPTIONS): told to the page, which keeps it with the viewer's
        // account or in the browser and starts the next demo with it (profiles.ini). Elsewhere nothing.
        void SettingChanged(const std::string &key, const std::string &value);
        // What a keyframe's restore leaves as it is: what the page was told last (else it isn't told what changed since),
        // and whether the link's PLAY FROM HERE is still to be asked (else RETURN, back at its moment, asks again).
        struct Keep
        {
            uint32_t second, tick, step;
            bool busy, play;
        };
        Keep Kept();
        void PutBack(const Keep &keep);
#ifdef REWIND_WEB
        bool ShowsPointer();             // the page can show the watching player's pointer itself (RewindCursor.cpp)
        void TellPointer(bool on);       // ... and does from now on, or no longer
#endif
    }

    // The watching player's own pointer as the system's cursor (RewindCursor.cpp): the system moves it, however long the
    // game takes for a frame.
    namespace Cursor
    {
        // Each drawn frame: whether the watching player's dot shows. True: the system's cursor is the dot, none to draw.
        bool Follow(bool dot);
        // What a keyframe's restore leaves as it is: what the system was told last.
        struct Keep
        {
            bool shown;
            int radius;
            uintptr_t window, dot, none;
        };
        Keep Kept();
        void PutBack(const Keep &keep);
    }

    namespace Style { struct Box; }   // (a place on the screen: below)

    // Watching a demo (RewindPlayer.cpp): a playback the player starts, steers and leaves.
    namespace Player
    {
        bool Open(const std::string &path);   // from the main menu
        void OtherRules();                    // the next Open: watched under other rules than the demo's (WATCH ANYWAY)
        // An item's name as the game shows it, from its blueprint ("weapon LASER_BURST_1", "system shields", "crew engi").
        std::string ItemTitle(const std::string &name);
        bool OpenNewest();               // the newest demo in the profile's demos folder
        bool MenuKey(int key);           // the main menu's key for it (F9): true when it took the key
        bool Key(int key);               // the playback's keys while watching: true when it took the key
        void KeyUp(int key);             // (Ctrl, Left or Right let go)
        void LostFocus();                // the game's window lost the keyboard: Ctrl, Left and Right aren't held any more
        void HeldKeys();                 // each frame, before its ticks: Left or Right held down, its step again
        void Leave();
        void ShowNote(const std::string &text);   // a note just written while recording: shown where a watcher sees it
        void SeekTo(uint32_t tick);      // re-simulated: on from here, or from the demo's start
        uint32_t LineTick();             // the demo's tick now, or a seek's target (a link to a moment); NO_ACTION: no demo
        uint32_t LineNow();              // the time line's time there, in ticks
        uint32_t LineOutOfStep();        // out of step and playing on: the time line's time it began at; NO_ACTION: in step
        // A link that lets its reader play on from a moment (the web player's "-rewind"): Hold, before the demo goes
        // there: it stands there as it arrives. Then, each frame until it says true: the question, PLAY or WATCH. PLAY
        // is REWIND's click, and the play begins with FTL's own pause.
        void HoldForPlay();
        bool AskPlay();
        void SeekToLine(uint32_t time);  // a seek to a time of the time line
        void BackInStep();               // one of the demo's saves is loaded: out of step no longer (Input's)
        void Mouse(int x, int y);        // the watching player's mouse (game coordinates)
        bool Press(int x, int y);        // ... and its click: on the controls (the time line: a seek); false: not theirs
        bool Release();                  // ... let go: true if it held one of the two windows
        bool LookAllows(bool key, bool down, bool left, int a, int b);   // a look's key or button: one to look with
        bool Look(bool begins, bool atPointer);   // paused: the watching player's input goes into the game, to look
                                         // around (true: it does)
        bool Looking();
        uint32_t SeekingTo();            // a seek's target while it runs ticks on (NO_ACTION: none)
        void PausedFrame();              // a frame without a tick: a look undone, or the keyframe one asked for
        bool FullSensors();              // drawn as if the player's sensors showed everything
        bool TravelBars();               // OPTIONS' auxiliary info shown now: the enemy's shots in flight (RewindAux.cpp)
        bool RoomOxygen();               // ... each room's oxygen
        bool OtherChoices();             // the window with what an event's choices bring is shown (RewindChoices.cpp)
        bool HitWindow();               // ... the one with both sides' hit probabilities (RewindFights.cpp)
        int ChoiceTaken(const ChoiceBox &box);   // the choice the run takes in this open box, from 1 (0: the demo doesn't say)
        const Index::LogLine *AnswerBefore(uint32_t tick);   // the last choice the run made at or before a tick (nullptr: none)
        std::string PlaceOf(uint32_t tick);   // "Sector 6 - Beacon 3"; "" where the demo doesn't say
        // An option of OPTIONS (its key) as the demo being watched has it now; false if it takes effect only as a demo
        // begins. SetWatchOption: changed for this watch at once.
        bool WatchOption(const std::string &key, bool &on);
        void SetWatchOption(const std::string &key, bool on);
        bool SpeedsUnsaid();             // the demo says that the speed keys were used, but not how fast (before 0.72)
        // The top right's: the speed the run was played at (recorded_speed), and the watcher's own; 0: not shown.
        void SpeedsShown(double &run, double &own);
        bool TakesSpeedKeys();           // a demo is watched: the speed keys are its viewer's (Speed)
        void SpeedChosen();              // ... one was switched: a fast forward under way ends
        void StepSpeed(int step);        // ... Speed up (1), Speed down (-1)
        void FollowSpeedKeys();          // ... each frame: the demo's speed as they have it
        bool PausedForViewer();          // the viewer paused the demo: its sign is at the top right
        // An option of several choices (OPTIONS' drop-down lists: ff_speed, ff_lead), as the demo has it now; set at once.
        bool WatchChoice(const std::string &key, std::string &value);
        void SetWatchChoice(const std::string &key, const std::string &value);
        bool FullMap();                 // the star map drawn as if every beacon and sector were known
        bool SectorView();               // the beacon map drawn as the sector map
        void RenderMapButtons(StarMap *map);   // the star map's buttons, with it
        void RenderHazards(StarMap *map);      // full information: each beacon's hazard by name, beside it
        // A sector's preview shown: the demo's own sector map swapped in to be drawn (the ship where the demo is), and
        // out again by the same call after.
        void SwapPreviewHome(StarMap *map);
        // Full information on the beacon map: FTL's first line between beacons this frame (StarMap::DrawConnection)
        // is preceded by every other line, paler. PaleLinks: due or not (as the map is drawn); PaleLinksDue: true once.
        void PaleLinks(bool due);
        bool PaleLinksDue();
        void HudShake(float x, float y);  // FTL's shake of its controls this frame (CommandGui::UpdateShake)
        bool InputLogShown();            // the input log is on (an option) and the game is shown
        bool Rewound();                  // REWIND: the player plays on from the demo
        bool RewindHeld();               // ... and RETURN's question holds the game, or its answer is under way (no tick)
        void NoteInput(const std::string &text);   // a line of it: the demo's key, click or wheel as it plays
        float BarTop();                  // the controls' top edge (the enemy window ends above it)
        // The hit probabilities' window or the outcomes': where it stands (its own place in x, y, or the one the viewer
        // dragged it to, whole on the screen), and the X on its frame.
        enum Pane { OUTCOMES, HITS, LAST_EVENT };   // (LAST_EVENT: the outcomes too, while no event's box is open; a place of its own)
        void PlaceWindow(Pane window, float &x, float &y, float w, float h);
        bool PointerIn(const Style::Box &box);   // the viewer's pointer
        bool WindowMoved(Pane window);   // the viewer dragged it somewhere
        void WindowClose(bool hits, float x, float y, float w);
        void RecordedClick(int x, int y, bool right);   // a click the demo plays: a ring where it is
        bool BeforeTick();               // a keyframe due, or one to go back to (Memory); false: no tick now
        void Render();                   // the controls and the rings, before the game's cursor
        void RenderWithHud();            // REWIND, and the controls while a window has them behind it: with FTL's own
                                         // controls at the top (dimmed with them)
        void RenderSensors();            // the sensors' buttons, with the enemy window FTL drew (dimmed with it)
        bool HideGameCursor();           // paused, the pointer on Rewind's controls: FTL's cursor isn't theirs
        bool ViewerCursor(int &x, int &y);   // paused by the viewer: FTL's cursor drawn at their pointer (x, y)
        bool Quiet();                    // its sounds quiet: the game runs unseen (a seek)
        // The demo runs ahead of the viewer's pause, unseen: nothing is drawn, the viewer's input ends it and waits.
        bool Ahead();
        void AheadFrame();               // each frame, before its ticks: it is over, the game back at the pause
        void StillFrame();               // a frame without a tick, after PausedFrame: it begins once the viewer is still
        void Stirred();                  // the viewer did something (Input's HoldBack)
        bool Moved(int x, int y);        // ... the mouse, to elsewhere than it was
        void KeepQuiet();                // after FTL set a volume: silent again while it is quiet
        bool DemosVolume();              // FTL's options set the volume for the demo's player, not the watching one
        bool SeekScreen();               // a seek runs: its box is drawn in place of the game
        bool SkipUnseen();               // one of OPTIONS' skips runs, quick so far: no frame is drawn meanwhile
        void NoteDrawn();                // (dev) a frame is drawn: counted while a seek runs, for the log
        float StartingRun();             // a demo just opened, its run's start loading ("STARTING THE DEMO"): how far
                                         // (0 to 1); -1 when not
        bool MenuCommandBlocked(int command);   // REWIND: one of the pause menu's ways out of the run (off)
        bool MenuBlocks(int x, int y);   // REWIND: a click on one of them, kept from the game
        void FollowSound();              // the game's sound silent while a seek runs or a run's start is loaded again
        void RenderSeekScreen();
        void RenderJumpWindow(CommandGui *gui);   // the viewer's window while the ship jumps (FTL draws none then)
        void RenderLogUnder();           // the log panel, with FTL's controls (under its windows)
        void LookHover();                // after a look's loop while the ship jumps: its window's hover (FTL's skipped)
        bool HideDemosMenu(CommandGui *gui, bool hide);   // the demo's own pause menu closed while drawing (true), then
                                                          // open again (false); true: it was open
        void RenderPointer();            // the watching player's pointer, after it
        float RenderTimer();             // the run's timer (an option): while a run is recorded or watched; its bottom
                                         // (0: not drawn)
        bool TimerSwitch(bool down, int x, int y);   // Input::Allow's: a click on the pause menu's HIDE/SHOW TIMER
        bool Seeking();
        bool Watching();
        bool OwnOptionsOpen();           // FTL's options, opened by the viewer while watching (not the demo's)
        bool OwnMenuOpen();              // ... or the menu they are opened from
        bool GameWindowOpen();           // one of FTL's windows is open: an event's box, the ship's screens, a store, the map
        bool RewindButtonShown();        // REWIND under FTL's scrap box this frame (the hull warning goes under it)
        void RestoreProfile();          // the player's profile back from its file, as a playback ends
        bool LoadProfile(const std::string &path);   // a profile file into memory (nothing written)
        std::string ProfileSummary();    // the profile in memory, in a few words (for the log)
        std::string Layouts();           // its layouts unlocked, ship by ship (for the log)
        void AfterTick();                // the demo's end, or leaving it: back to the main menu
        // Verifying (Verify's): the demo played through from its start, in line, as fast as a seek goes, unseen; no
        // keyframe, no checkpoint jumped to, no retry where it goes out of step. From the main menu.
        bool OpenToVerify(const std::string &path);
        bool Verifying();
        void StopVerifying();            // the check over (or stopped): the playback is left, back to the main menu
        void VerifyAgain();              // the check's run once more from the demo's start
        // A report folder (reports/<date-time>/) for a demo the browser's VERIFY didn't verify: its path, or none.
        std::string WriteVerifyReport(const std::string &demoPath, const std::string &jsonPath, const std::string &summary);
    }

    // Verifying a demo (RewindVerify.cpp): that it is a real, unedited run. Its input is played in this game, from its
    // start, and each state hash, the end of the run against META, the markers and the log, and each save it loads
    // after the first against the game's own save there are checked; a report (JSON) says how it went. From the
    // demo browser (VERIFY), or from the command line: FTLGame.exe -verify <demo> [<report>] (docs/usage.md), a game
    // without a window that exits with 0 (verified), 1 (not) or 2 (it couldn't be checked).
    namespace Verify
    {
        bool CommandLine();              // this game was started to verify a demo
        std::string Option(const std::string &flag);   // the command line's value after `flag` ("-gamefile"), or ""
        std::string Folder();            // ... and its Rewind folder of its own, for this game only ("" otherwise)
        std::string LogFile();           // ... and its log (rewind_log.txt otherwise)
        void InstallWindow();            // ... and its window made hidden (as the DLL loads, before FTL makes it)
        std::string ReportPath(const std::string &demo);   // the browser's: <demo>.verify.json
        // The browser's VERIFY: the check from the main menu, its progress in place of the game, Escape stops it; the
        // result in a notice, the report beside the demo.
        bool Start(const std::string &demo, bool anyway = false);   // anyway: under other rules than the demo's too
        bool Active();
        void AfterTick();                // every tick: the command line's check begins once the main menu is open
        void GameClosed();               // the game closes: a check not over ends as not verified
        // What the playback found: a problem at a tick ("out_of_step", "save", ...: the report's kinds).
        void Problem(uint32_t tick, const std::string &kind, const std::string &detail);
        // Input's, at each load of a playback being checked, before it writes the demo's save there: the game's own
        // save (what the run saved as it was left; "" none) and the demo's.
        bool CheckSave(int index, const std::string &own, bool saved, const std::string &demos);
        void FirstSaveLoaded();          // Input's, after the playback's first save is loaded (a run's start?)
        void Ended(bool cancelled);      // Player's: the playback is at its end (or stopped)
        void OutOfStep(uint32_t tick);   // Player's: the replay's state differs from the recording's; it goes on
        void InStepAgain(uint32_t tick); // Player's: one of the demo's saves put it back in step
        // The seek box's lines while it runs.
        std::string ProgressText(float &done);
        std::string Title();             // its title: VERIFYING (or the export's)
        std::string StopHint();          // what Escape does
        void AfterLeft();                // Player's: the playback left, the main menu back (the result's notice)
    }

#ifdef REWIND_HINDSIGHT
    // A demo's run into FTL Hindsight's database (RewindHindsight.cpp; not the web player's build). The demo is played
    // through as VERIFY plays it; once a second of the run (Hindsight's poll) FTL saves the run between two ticks and
    // a keyframe takes the game back to before the save; the save goes through ports of Hindsight's own parser and
    // tracker into a database of the export's own. Only a verified demo's run is then copied into Hindsight's
    // database, in one short transaction, after a backup.
    namespace Export
    {
        void Ask(const std::string &demo);   // the browser's HINDSIGHT: where Hindsight is, what it has, then VERIFY
        // The export set up for the check about to begin (Verify::Start, or the command line's -hindsight <folder>):
        // `hindsight` is Hindsight's folder, its data folder or its database (its backups go beside it). False, with
        // why, when it can't be.
        bool Prepare(const std::string &demo, const std::string &hindsight, std::string &problem);
        bool Active();                   // a check exports (from Prepare until its notice)
        void BeforeTick();               // Player's, verifying: a poll due now (between two ticks)
        bool SaveFile(std::string &path);   // FileHelper::getSaveFile's while a poll saves: the export's file
        void Again();                    // Verify's: the run from the demo's start again
        void Write(bool forced = false); // Verify's, the demo verified (or not, forced): its run into Hindsight's database
        void Hold();                     // not verified, in the browser: kept until the player has said (AfterLeft)
        bool Written();
        void Discard();                  // not verified, stopped: nothing written
        std::string Progress();          // a part of the check's progress line
        std::string ReportJson();        // the report's "hindsight" value
        // Verify's AfterLeft: the export's notice in place of the check's (true when it showed one).
        bool AfterLeft(int code, const std::string &summary, const std::string &reportFolder);
    }
#endif

    // What the fights were like (RewindFights.cpp): their shots against the odds, the damage by weapon, the close calls.
    namespace Fights
    {
        struct Weapon
        {
            int target = 0;              // the ship it came at: 0 the player's, 1 the enemy's
            int side = 0;                // who shot: 0 the player, 1 the enemy, 2 nobody (ASTEROID, BATTERY), 3 no shot ("-": fires, crew, ...)
            std::string name;            // the weapon's or drone's blueprint; SHARDS a crystal ship's, SURGE the flagship's
            int shots = 0;               // that came at the ship; of them:
            int missed = 0, shield = 0, hit = 0;
            int rolled = 0;              // ... those the evasion had its say on (not a beam: it can't miss; not flak gone wide)
            int evaded = 0;              // of these: missed
            int chance = 0;              // ... their chances to hit, added up, in percent: 100 less the evasion of that moment
            int spread = 0;              // ... of each, the chance to hit x (100 - it)
            int hull = 0, systems = 0;   // the damage done
        };
        struct Line
        {
            int kind, value;             // LOG_SHOTS: 1 a fight's, 0 what came outside one; LOG_MOMENT: which
            std::string text;
        };
        enum Moment { HULL = 1, CREW, MEMBER, SYSTEMS, JUMP };
        void Reset();
        void Tick(ShipManager *own, ShipManager *enemy, const CompleteShip *enemyShip, bool fight, bool beaten);   // Index's, once a tick
        void Begins(ShipManager *own, ShipManager *enemy);
        std::vector<Line> Ends(ShipManager *own, ShipManager *enemy, bool lost);   // the log's lines of the fight that ends
        std::vector<Line> Rest();        // ... of what came since
        const std::vector<Weapon> &Current();                  // since the last line
        std::vector<Weapon> Read(const std::string &text);     // a LOG_SHOTS line's
        void Add(Weapon &to, const Weapon &w);                 // sums
        void Add(std::vector<Weapon> &to, const Weapon &w);    // ... by weapon
        std::string Title(const Weapon &w);                    // its name, as the game shows it
        double Expected(const Weapon &w);                      // how many of its rolled shots hit on average (a shield's stop is a hit)
        // How many of a side's shots should have hit, how many did, and the difference, in percent of the shots: as they are
        // shown (the difference is the one between the two numbers shown).
        struct Rates
        {
            std::string expected, real, difference;
        };
        Rates RatesOf(int shots, int evaded, int chance, int digits);   // (`digits`: after the point, 0 or 1)
        // How lucky the one who shot was: of 100 tries with the same shots, how many hit less often (just as often: half).
        // 50 is average, and what a rate close to the expected one gives; -1: nothing was left to chance.
        int Luck(int shots, int evaded, int chance, int spread);
        // Whether the real rate is less than 1% from the expected one: nobody's luck, however sure the shots were.
        bool AsExpected(int shots, int evaded, int chance);
        int Luck(const Weapon &w);
        const char *LuckWord(int luck);                        // "very unlucky" up to 5, "unlucky" to 25, "average", "lucky" from 75, "very lucky" from 95
        // While a demo is watched: both sides' hits in the fight at hand, or in the last one (the L key). A demo of 0.73
        // on has every fight's numbers in its log; of an older one those of the fights it played through here are known
        // (kept over the restores of the seeks: Player's Keep).
        struct Count
        {
            int shots, missed, shield, hit, chance, spread;   // (of the rolled shots)
        };
        struct Fought
        {
            uint32_t from, until;        // the fight's ticks
            bool known;
            Count of[2];                 // the player's shots, the enemy's
            char enemy[48];              // the enemy ship's blueprint ("": not known)
        };
        struct Seen
        {
            static const int MOST = 200;
            int fights;
            bool told;                   // from the demo's log: all of them
            Fought fought[MOST];
        };
        void Open(const std::string &demo);   // a demo is watched from now on
        const Seen &Kept();
        void PutBack(const Seen &seen);
        void Render();
        float LeftTop();             // its top while it stands on the left, where the log is (the flagship's fight); else 0
        std::string EnemyTitle(const std::string &blueprint);   // an enemy ship's name, from its blueprint's
        std::string Words(int moment, const std::string &text);   // a LOG_MOMENT line, as it is shown
        uint32_t Ago(const std::string &text);                 // ... and how many ticks before the line it was
    }

    // Auxiliary info while a demo is watched (RewindAux.cpp): drawn from FTL's own drawing.
    // What each choice of an event's box brings, while a demo is watched (RewindChoices.cpp).
    namespace Choices
    {
        // An event answered as a demo played through it here: what the window said of it. Letters only: the last ones are
        // kept over the restores of the seeks (Player's Keep).
        struct Told
        {
            uint32_t tick;               // when (0: none)
            char text[200], rows[1800];
        };
        struct Seen
        {
            static const int MOST = 10;
            int next;
            uint32_t looked;             // the answer looked up last (LookedUp)
            static const int SINGLE = 40;
            int nextSingle;
            uint32_t single[SINGLE];     // answers in a box with one way on: no choice, whatever its words
            Told told[MOST];
        };
        void Open();                     // a demo is watched from now on
        const Seen &Kept();
        void PutBack(const Seen &seen);
        void Answered(const ChoiceBox &box, int choice);   // the demo's player picks a choice (from 0)
        bool Room();                     // none of FTL's screens is in the window's way (an event's box may be open)
        bool Offers();                   // an event's box with choices is open, nothing over it
        void Render();                   // the outcomes: of the open box, else of the last event
        uint32_t Asked(int x, int y);    // on the window's button that looks an event up: its answer's tick; else NO_ACTION
        void LookedUp(uint32_t tick);    // ... it is, now (0: it wasn't, after all)
        uint32_t Unknown(uint32_t now);  // the last event at a tick, neither played through here nor looked up: its answer's tick; else NO_ACTION
        float LeftTop();                 // the window's top while it stands on the left, where the log is; else 0
        // The event whose box is answered, for the log (LOG_GAVE): its name in the game's data, a line break, and in numbers
        // what it brought or took ("scrap=23 fuel=2 hull=-5"), with the chosen event's where that has no box of its own.
        // "": the box isn't an event's.
        std::string Gave(const ChoiceBox &box, int choice);
    }

    namespace Aux
    {
    }

    // The profile's demos for the browser (RewindLibrary.cpp): a summary each, kept in a cache file.
    namespace Library
    {
        // Why a demo of that HEAD can't be watched here ("" when it can): its game's rules (the game's data's
        // among them) or its version of Rewind. The demo list says it; the web player before it opens one.
        std::string HeadProblem(const std::vector<std::pair<std::string, std::string>> &head);
        // That problem is the game data's rules alone (data/'s files, a mod's: this game's file, the demo's or
        // both): the demo plays here all the same, out of step where the rules differ.
        bool OtherData(const std::vector<std::pair<std::string, std::string>> &head);
        struct Summary
        {
            std::string file;            // its name in the demos folder
            std::string path;
            uint64_t size = 0;
            uint64_t written = 0;        // its last write (Windows' FILETIME)
            bool waiting = false;        // a journal "<demo>.saved" (a run saved for Continue, with no partial demo)
            std::vector<std::pair<std::string, std::string>> head, meta;
            std::string error;           // why it couldn't be read ("" when it could)
            std::string problem;         // why it can't be watched here ("" when it can)
            bool otherData = false;      // the problem: other game data's rules (a game file that has them plays it)
            std::string Head(const std::string &key) const;
            std::string Meta(const std::string &key) const;
            // The run's jumps, and each sector's: META's, a jump to the next sector counted once in an older demo's too
            // ("" and none: its META doesn't say).
            std::string Jumps() const;
            std::vector<std::string> SectorJumps() const;
        };
        std::vector<Summary> List();     // the demos folder's, from the cache where it is current
        std::vector<Summary> List(const std::string &folder);   // a folder's (its own cache)
        std::vector<std::string> Subfolders(const std::string &folder);   // its folders' names, sorted
        // Where a demo's report (an HTML page) goes, whether it has one or not: Rewind's folder, stats/<its name>.html.
        // (Not "reports": those are the folders a VERIFY that didn't verify writes.)
        std::string ReportFolder();
        std::string ReportPath(const std::string &demo);
        // A player ship's type from its blueprint (META's ship): "Kestrel A", "Lanius B"; another blueprint as it is.
        std::string ShipType(const std::string &blueprint);
    }

    // A run's report (RewindReport.cpp; not the web player's build): a demo's run as one HTML file, drawn as the demo
    // site draws a run's page, to open in a web browser or to pass on. The demo browser's REPORT.
    namespace Report
    {
        // What goes into it: the profile's choices.
        struct Options
        {
            bool own = false;        // the player's own other runs beside the run's: counted of their demos for the report (below)
            bool demo = true;        // the demo itself, for the page's button that saves it again
            bool log = true;         // the whole log
            bool names = true;       // the player's and the ship's name, the comment, the notes, the run code
            bool technical = false;  // version, game file, sizes and checksums
            bool legacy = false;     // the run's tables as the demo site had them before 0.72: none of the above count
            std::string ownProfile;  // whose demos the own runs are counted of: a profile's id ("": every profile's)
            int ownDays = 0;         // ... and since when: played in the last so many days (0: whenever; one of OWN_DAYS)
        };
        Options Saved();
        void Save(const Options &options);
        // What a run is compared with. FTL's own numbers are in every report: the sector yardsticks and the mean
        // rewards come with its template, and the report's reader switches them on, box by box. The player's own
        // other runs are in it where they chose so: the means of their demos' runs, counted when the report is made.
        // Never other players' runs.
        constexpr int FEWEST = 3;        // fewer runs, or sectors of a kind, say nothing: a report doesn't use them
        constexpr int OWN_DAYS[] = {0, 30, 90, 365};   // the periods offered
        struct Own
        {
            int demos = 0, modded = 0;   // the demos looked at, and those of them left out for their modded rules
            int runs = 0, wins = 0;      // the runs counted: won or lost on the run's difficulty, the run itself not among them
            int like = 0;                // ... of them, those that ended as the run did
            std::string name, about;     // what the report calls them, and what it says of them
            std::string csv;             // their means as a text of tables, as the report holds it ("": no runs)
            std::string said;            // a line for REPORT's window: how many, from where, or why none
        };
        // The player's other runs for a report of that demo with these choices (ownProfile, ownDays, names).
        Own OwnRuns(const Library::Summary &demo, const Options &options);
        // Such a text's tables as its lines have them, for the windows that show them: each one's head (in small
        // letters) and its rows' cells, as text.
        struct Sheet
        {
            std::vector<std::string> head;
            std::vector<std::vector<std::string>> rows;
        };
        std::vector<Sheet> NumbersTables(const std::string &csv);
        // The mean reward for a sector: what a medium scrap reward pays on average in a sector of that number (1 to 8)
        // on that difficulty (0 Easy, 1 Normal, 2 Hard). A sector's scrap divided by it is its scrap in rewards. 0: no
        // such sector.
        double MeanReward(int difficulty, int sector);
        // The files of numbers the game wrote into Rewind's folder "means" up to 0.72, which nothing reads now: those
        // nobody changed go to the bin (once a session, when REPORT's window opens).
        void RemoveOldNumbers();
        std::string Problem(const Library::Summary &demo);   // why a demo has no report ("": it can have one)
        // Where a demo's report goes with these choices: Library::ReportPath, or without the names a file named by
        // the run's start and its ship, in the same folder.
        std::string Path(const Library::Summary &demo, const Options &options);
        // The report written; `path`: where. False: `error` says why.
        bool Write(const Library::Summary &demo, const Options &options, std::string &path, std::string &error);
    }

    // Every run recorded (RewindRecorder.cpp): a demo per run, in the profile's demos folder.
    namespace Recorder
    {
        bool Enabled();                  // runs are recorded (unless recording is off)
        bool Reloading();                // a new run's start, or a checkpoint, saved and loaded again (not drawn, silent)
        bool CheckpointLoad();           // the load now is a checkpoint's
        bool OwnReload();                // ... or a new run's start's: the run saved and loaded again by Rewind
        bool CheckpointPending();        // a checkpoint due or under way
        void NoteGameSave();             // FTL saved the run (WorldManager::SaveGame): a checkpoint may be due
        // What the browser shows of the run as it stands now (ship, sector, score, the summary): META entries.
        std::vector<std::pair<std::string, std::string>> Description();
        void AfterLoad();
        // A load makes the sector's map again: it must come back as the player saw it (logged if not).
        void BeforeMapLoad(StarMap *map, std::vector<std::string> &lines, int &seed);
        void AfterMapLoad(StarMap *map, const std::vector<std::string> &before, int seed);
        void NoteChoice(ChoiceBox *box); // an event box's choice taken (the run's first message)
        void BeforeHangar();             // a new run is on its way (the hangar opens)
        void BeforeLoad(const std::string &file);   // Continue: the run's demo goes on
        void AfterTick();                // has the run begun, or been left?
        void AfterRestart();             // FTL's Restart: the run before is over
        void Close();                    // the game closes
    }

    // The hangar's seed box as a text field (RewindSeeds.cpp): its keys, outside demos.
    namespace Seeds
    {
        bool Key(int key, bool down);    // Input::Allow's: true when the box took the key (Ctrl+V, C, X, A)
        void LostFocus();                // the game's window lost the keyboard: no key is held any more
        // A sector of the sector map (its index in StarMap::sectors) entered as from here, its beacon map made as FTL
        // makes it: the game changed for good (inside a look only, which its keyframe undoes). Returns its first
        // beacon, or none.
        Location *PreviewSector(StarMap *map, int index);
        bool IsRewinds(const std::string &save);   // a saved run with Rewind's seeds after it (not vanilla FTL's)
    }

    // Cycle codes (RewindCycle.cpp): a run the demo server gave out (its ship, difficulty, Advanced Edition, seed and
    // whether pausing is allowed), set up in the hangar from its code; the run's demo keeps the code (META cycle_code).
    namespace Cycle
    {
        struct Code
        {
            int version = 1;             // 1: a cycle run's; 2: a tournament run's (with the server's token)
            uint32_t token = 0;
            bool noPause = false;
            int difficulty = 0;          // 0 easy, 1 normal, 2 hard
            bool advanced = false;       // Advanced Edition
            int ship = 0;                // 0-27, in the code's order (Kestrel A first)
            uint32_t seed = 0;
        };
        // A code as typed (any case, dashes and spaces left out, O for 0, I and L for 1): false and why when it isn't
        // one; `text` is the code as the server writes it (XXXX-XXXX-XXXXX, or XXXXX-XXXXX-XXXXX-XXXXX).
        bool Decode(const std::string &typed, Code &code, std::string &text, std::string &problem);
        std::string ShipBlueprint(int ship);   // a code's ship (0-27): its blueprint ("" for none)
        std::string Describe(const Code &code);   // "Kestrel B, Hard, AE, seed 123456789, no pause"
        // A demo's run once more, as a new one of the player's own (the demo browser's "Play again..."): why it can't be
        // ("" if it can); and the window that asks, then starts it (`leave` closes what stands over the main menu).
        std::string CantPlayAgain(const Library::Summary &demo);
        void PlayAgain(const Library::Summary &demo, std::function<void()> leave);
        void HangarOpens();              // a new hangar: no code in it yet
        void HangarTick();               // PLAY AGAIN's run starts, once nothing of Rewind's is open over the hangar
        // ...and open: never on a ship the profile hasn't unlocked (one a cycle run was played with, left in it)
        void HangarOpened();
        void RenderHangar();             // the hangar's RUN CODE button, and what it set
        // True when the button took it, or START did: it asks first when the hangar isn't as the code set up says.
        bool HangarClick(int x, int y);
        void RunBegins();                // the hangar's Start: the code holds if the run is set up as it says
        void DemoBegins();               // the run's demo begins: META cycle_code (and pausing_off)
        void Restarted();                // FTL's Restart: the new run stays the code's if it is set up as the code says
        // A no-pause run whose player switched pausing off: the pause key does nothing, nor the window's focus.
        bool PausingOff();
        bool PauseKey(int key);          // Input::Allow's: the pause key, taken while pausing is off
        void Render(float top);          // in a cycle run, while FTL's menu (Escape) is open: its code and rules (from
                                         // `top` down: under the run's timer)
    }

    // Math that gives the same results on every CPU: musl's in place of FTL's x87 routines (RewindMath.cpp).
    namespace Math
    {
        void Install();
    }

    // The game's memory in an arena of our own, snapshotted and restored (RewindMemory.cpp).
    namespace Memory
    {
        bool Active();                   // the arena works (unless "arena off" in rewind.cfg)
        void LogStart();
#ifdef _WIN32
        void LoadedWithTheGame(bool with);   // as FTLGame.exe's import, before FTL's start-up code (src/Start.cpp)
#endif
        // Game memory outside the arena and the map's global variables (FTL.amd64's CApp, on sil_main's stack): in the
        // snapshots too, if none is taken yet.
        void AddGameRange(void *begin, size_t bytes, const char *what);
        // The game has closed (CApp::OnExecute returns): frees into the arena stop. On Windows the C runtimes' lists
        // of what runs at exit (function-local statics' destructors, FTL's and ours) are outside the snapshots: after
        // a restore they would destroy objects the restore took back to before they were made, zeroed, and free blocks
        // twice. So once a restore has run, the process ends here, its files flushed. (Linux: ListExit.)
        void Exit(int code);
        size_t BlockBytes(const void *p);   // an arena block's size (0: not one)
        size_t InUseBytes();             // the arena's blocks in use, in all

        // Keyframes while a demo is watched (instant seek): taken and restored between ticks. The position is the
        // keyframe the game's memory is at (or went on from); those after it are ahead (a seek went back from them).
        constexpr uint32_t NO_KEYFRAME = 0xFFFFFFFFu;
        bool Keyframes();                // on: the arena works, and rewind.cfg doesn't say "keyframes off"
        // A keyframe at the tick, after the position; with keyframes ahead, none before the next one unless `here`
        // (a look's, REWIND's), and at its tick the position moves on to it if the play is in its state.
        void TakeKeyframe(uint32_t tick, bool here = false);
        uint32_t KeyframeAtOrBefore(uint32_t tick);   // (behind the position or ahead)
        uint32_t Position();             // the position's tick (NO_KEYFRAME: none)
        uint32_t NextAhead();            // the tick of the next keyframe ahead (NO_KEYFRAME: none)
        size_t UndoBytes(uint32_t key);  // what going to that keyframe applies, back or ahead: records, in bytes
        bool GoTo(uint32_t tick);        // the game's memory as at the newest keyframe at or before it (the position)
        void DropAhead(const char *why = "no room for REWIND's keyframe among them");   // the keyframes ahead go
        // The game exactly as it is between two ticks, set aside while it runs on ahead unseen (Player: a pause's), and
        // back to it: 2 as it was, 1 only as at the position's keyframe then, 0 no way back.
        bool SetAside();
        int BackFromAside();
        void DropAside();                // (the game never left it)
        void Prepare(uint32_t spacing);  // the demo run through as it opens: thinning keeps that spacing if it can
        void KeyframeUse(size_t &bytes, size_t &budget);   // what the keyframes hold now, and may
        void DropKeyframes();            // (and keyframes on again, if memory had run out)
        void KeepOnlyPosition();         // the position's keyframe alone kept, without its records (none to go back to)
        std::string KeyframeSummary();   // (with the memory as it stands)
        bool KeepGraphics(const void *shape);   // a keyframe holds this shape: its graphics stay (one more counted)
        void ShapeMade(const void *shape);      // FTL made a shape (GL_Primitive): noted while keyframes are kept
        void ShapeGone(const void *shape);      // ... and freed it
        std::string Report();            // the memory as it stands, in a line
        bool KeepImage();                // a keyframe may bring back an image FTL unloads: it stays (counted)
#ifdef REWIND_LAZY_IMAGES
        // FTL's image table outside the arena and the snapshots (RewindWeb.cpp): while an OutsideArena lives, what the
        // game's thread allocates goes to the C runtime's heap (zeroed); LeaveOut takes a part of FTL's global
        // variables out of the snapshots (before the first is taken).
        struct OutsideArena
        {
            OutsideArena() { Begin(); }
            ~OutsideArena() { End(); }
            static void Begin();
            static void End();
        };
        void LeaveOut(void *begin, size_t bytes, const char *what);
        uint64_t OutsideAllocations();
#endif
    }

    // Game logic FTL runs while drawing, moved into the tick (RewindRenderLogic.cpp).
    namespace RenderLogic
    {
        void AfterTick();
        // Around SpaceManager::OnLoop: it runs without the player's low-end option (what Before answers goes back).
        bool BeforeSpaceLoop();
        void AfterSpaceLoop(SpaceManager *space, bool players);
    }

    // UI state FTL sets while drawing and input reads (RewindUiLogic.cpp): worked out by the tick, kept from drawing.
    namespace UiLogic
    {
        void AfterTick();
        void BeforeDraw();
        void AfterDraw();
        void Forget();                   // the screens are made anew (CarryOver::FreshWorld): nothing kept of the old ones
        bool Enabled();                  // unless rewind.cfg says "uilogic off"
    }

    // FTL's look for what Rewind draws (RewindStyle.cpp): its button colours, letters and frames.
    namespace Style
    {
        enum class Look
        {
            Idle,     // FTL's light body
            Hover,    // FTL's yellow, under the mouse
            Off,      // FTL's grey: can't be used now
            Pressed   // held down, or on
        };
        GL_Color ButtonBody(Look look);
        // The text cut to fit a width with "...": the longest start of it, in whole UTF-8 characters, found by halving;
        // never more than 400 bytes of it (a stranger's demo's text may be megabytes). The text itself when it fits.
        // (In a window: Windows::PrintFit, which shows the whole of it under the mouse.)
        std::string Fit(int font, const std::string &text, float width);
        // The text in lines of a width, broken at spaces, or inside a word longer than a line; at most `most` lines, the
        // last of them cut with "..." when there is more (`cut`: whether it was).
        std::vector<std::string> Wrap(int font, const std::string &text, float width, size_t most, bool *cut = nullptr);
        float LinePitch(int font);       // from one line of a text of several to the next, as FTL prints them
        void PrintLines(int font, float x, float y, const std::vector<std::string> &lines);
        GL_Color ButtonText();           // FTL's dark button letters
        GL_Color FrameLine();            // the dark line in FTL's button frames
        // A rectangle with its corners cut at 45 degrees, in steps of a pixel (FTL's buttons and windows).
        void CutRect(float x, float y, float w, float h, float cut, const GL_Color &color);
        // A button in FTL's look (its glow, light border, dark line and body), x, y, w, h its outer edge; the label
        // (if any) in FTL's dark button letters.
        void Button(float x, float y, float w, float h, const std::string &label, int font, Look look);
        const float CLOSE_SIZE = 24.f;
        void CloseButton(float x, float y, Look look);   // the X of a window, CLOSE_SIZE square
        // A text on FTL's dark backing, as its other numbers have it, h high: returns its width.
        float Label(float x, float y, float h, const std::string &text, int font, const GL_Color &color);
        float LineHeight(int font);      // one line of a font, as FTL measures it
        GL_Color Mix(const GL_Color &a, const GL_Color &b, float t);
        // A blend of two colours from left to right, in vertical strips; with `cut`, its corners are cut.
        void Blend(float x, float y, float w, float h, const GL_Color &left, const GL_Color &right, float cut = 0.f);
        // FTL's window outline (the cut corners, the light border, the glow) around x, y, w, h (the border's outer edge),
        // and a title tab on its top left as FTL's options screens have.
        void WindowOutline(int x, int y, int w, int h);
        void TitleTab(float frameX, float frameY, const std::string &title);
        // A window: the screen behind it dimmed, FTL's dark inside, its outline and title tab.
        void Dialog(float x, float y, float w, float h, const std::string &title, bool dim = true);
        // A dialog's width: at least `least`, and wide enough for its widest line (`content`, with 30 px on each
        // side) and for its title's tab to end inside the frame.
        float DialogWidth(float least, const std::string &title, float content = 0.f);
        // A section's title as FTL labels its boxes (WEAPONS, DRONES): dark letters on a light band with a slanted
        // end; returns the band's height.
        float SectionLabel(float x, float y, const std::string &title);
        const float CHECK_SIZE = 22.f;
        // A check box (CHECK_SIZE square): FTL's light border, the light square inside when on, yellow under the mouse.
        void CheckBox(float x, float y, bool on, bool hover, bool usable = true);
        // A text field: the light border (yellow while it has the keyboard) around a dark field; with its text in font
        // 12 and, while it has the keyboard, a blinking caret before the character `caret`.
        void Field(float x, float y, float w, float h, bool focus);
        void TextField(float x, float y, float w, float h, const std::string &text, int caret, bool focus);

        // A place on the screen that takes clicks.
        struct Box
        {
            float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
            Box() {}
            Box(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}
            bool Contains(int px, int py) const { return w > 0.f && px >= x && px < x + w && py >= y && py < y + h; }
        };

        // FTL's STORE button frame (statusUI/top_store_base.png, 102 x 55): a glow of 7 px, a light border of 3 px and a
        // dark line of 2 px around the field where FTL draws the button's body (78 x 31 at 12, 12). TopFrame draws it
        // three-sliced to the width w (its middle stretched), x, y its image's corner; false when the image isn't there.
        const float TOP_FRAME_HEIGHT = 55.f;
        const float TOP_FIELD_INSET = 12.f;
        const float TOP_FIELD_HEIGHT = 31.f;
        const float TOP_FRAME_GLOW = 7.f;
        bool TopFrame(float x, float y, float w, const GL_Color &tint);

        // A window's tabs (a row of title tabs, the first where TitleTab puts its own, with the window's corner): the
        // open one as TitleTab draws it, the others dimmer (a little lighter under the mouse). Returns its box; `next`
        // is where the next one goes.
        Box Tab(float x, float frameY, const std::string &title, bool first, bool open, bool hover, float &next);
    }

    // Rewind's windows over the game (RewindWindows.cpp): the top one takes all input while it is open, before FTL and
    // the recorder, so nothing clicked or typed in it reaches the game or a demo; they are drawn over the game.
    namespace Windows
    {
        // A button in FTL's look (yellow under the mouse, grey when it can't be used).
        struct Button
        {
            std::string name, label;     // name: where it was drawn goes by it (Place)
            Style::Box box;
            bool enabled = true;
            bool marked = false;         // drawn yellow as under the mouse: the choice Enter takes (a notice's)
            int font = 12;
            void Render(float x, float y, float w, float h);
            bool Hit(int x, int y) const;
        };

        struct CheckBox
        {
            std::string name, label;
            Style::Box box;
            bool on = false, enabled = true;   // (off: greyed, a click does nothing)
            void Render(float x, float y);
            bool Toggle(int x, int y);   // a click on it or its label turns it on or off
        };

        // A drop-down list: the choice made shown in a field with an arrow; a click opens the list of all under it (or
        // above it, where the screen ends), drawn over the window by RenderList after its other controls; a click on one
        // makes it the choice, anywhere else closes the list. Its items are placed as <name>:<value> while it is open.
        struct Choice
        {
            std::string name;
            std::vector<std::pair<std::string, std::string>> items;   // value, label
            int picked = 0;
            bool open = false;
            bool enabled = true;   // (off: drawn in FTL's grey, clicks go past it)
            std::vector<std::string> off;   // items' values that can't be picked now: greyed in the list
            Style::Box box;
            void Render(float x, float y, float w);
            void RenderList();
            // A click: true if the list took it (opened, closed, or an item picked: `changed` then).
            bool Click(int x, int y, bool &changed);
            std::string Value() const;
            void Set(const std::string &value);   // the item of that value picked (the first if none has it)
        };

        // A field to type in, of one line or of several (wrapped; Enter makes a new line).
        struct TextEdit
        {
            std::string name;
            std::u32string text;
            size_t caret = 0;
            size_t max = 64;             // characters
            bool multiline = false;
            bool newlines = true;        // several lines: Enter makes a new one (otherwise it is the window's)
            bool framed = true;          // FTL's field around it (otherwise the text alone, on what is under it)
            bool counted = true;         // several lines: how many letters there are, shown as they near `max`
            Style::Box box;
            void Set(const std::string &utf8);
            std::string Get() const;     // UTF-8
            void Insert(uint32_t ch);    // at the caret, in place of what is selected
            void Paste(const std::u32string &pasted);   // at the caret, by the field's rules (Ctrl+V, Shift+Insert)
            // Backspace, Delete, the arrows, Home, End, Enter (several lines): true if taken. Shift selects; Ctrl moves
            // and deletes by words, and Ctrl+A selects all.
            bool Key(int key, bool shift = false, bool ctrl = false);
            void Render(float x, float y, float w, float h, bool focus);
            // What is selected: from `mark` to the caret (nothing when they are the same).
            size_t mark = 0;
            bool Selected() const { return mark != caret; }
            std::u32string Selection() const;
            void SelectAll();
            bool Erase();                // what is selected goes: true if there was something
            void Press(int x, int y, bool shift, bool twice);   // a click in it: the caret there (twice: the word)
            void Drag(int x, int y);     // the mouse moved with the button held: selects up to there
            size_t At(int x, int y) const;   // the character at a place of the field as last drawn
            size_t Word(size_t from, bool forward) const;   // the word's edge before or after
            // (Drawing's: the first character or line shown, the lines of a multi-line field and the width they fit.)
            size_t first = 0;
            std::vector<std::pair<size_t, size_t>> lines;
            float wrapped = -1.f;
            void Wrap(float width);
            size_t CaretLine() const;
        };

        // A list that scrolls (the wheel, its scroll bar, the keys), a row of it picked; its rows drawn by the window.
        struct List
        {
            std::string name;            // its rows are placed as "<name>:<row>"
            Style::Box box, bar;
            int count = 0, first = 0, picked = -1;
            float rowHeight = 24.f;
            int Visible() const;
            void Show(int row);          // scrolled so the row is in sight
            void Render(float x, float y, float w, float h, const std::function<void(int, float, float, float, float)> &row);
            int Click(int x, int y);     // the row clicked, now picked (-1: none; the scroll bar pages)
            void Wheel(int steps);
            bool Key(int key);           // Up, Down, Page Up, Page Down, Home, End move the pick
        };

        struct Window
        {
            virtual ~Window() {}
            virtual std::string Name() const = 0;   // for the log
            virtual void Render() = 0;
            virtual void Click(int x, int y) { (void)x; (void)y; }
            virtual void RightClick(int x, int y) { (void)x; (void)y; }
            virtual void Drag(int x, int y) { (void)x; (void)y; }    // the mouse moved while it holds something (Hold)
            virtual void Drop() {}                                   // ... and the button was let go
            virtual void Wheel(int steps) { (void)steps; }
            virtual void Key(int key) { if (key == 27) Close(); }   // keys its field didn't take
            virtual TextEdit *Focus() { return nullptr; }            // the field that has the keyboard
            void Close();
            // The window's frame (Style::Dialog) with the X in its top right corner, for every window that asks nothing:
            // a click on it does what Escape does. Its place is "close".
            void Frame(float x, float y, float w, float h, const std::string &title, bool dim = true);
            bool Center(const std::string &name, int &x, int &y) const;   // a control's middle as last drawn
            std::vector<std::pair<std::string, Style::Box>> placed;
            Style::Box closeBox;         // the X as last drawn (none: a window that asks something)
            bool closed = false;
        };

        void Open(Window *window);       // the layer owns it from now on
        Window *Top();
        bool IsOpen();
        bool HasOpen(const std::string &name);      // a window of this name (Window::Name) open
        bool CloseNamed(const std::string &name);   // the windows of this name closed, unanswered; whether any were
        int MouseX();
        int MouseY();
        // The left button held on something of a window's (a column's edge dragged): the window's Drag and Drop, until
        // the button is let go.
        void Hold(const Window *window);
        bool Held(const Window *window);
        bool Hover(const Style::Box &box);
        void Place(const std::string &name, const Style::Box &box);   // a control drawn, and where (Window::Center)
        // A line of text in the colour set, cut with "..." where it is wider than its room: the whole of it is shown at
        // the mouse while it is over it (`whole`, where the line is only the start of a longer text: "..." then, too).
        // Returns whether it was cut. PrintWrapped: in lines of that width instead, at most `most` of them; returns
        // their height. Tip: a text to show at the mouse while it is over a place.
        bool PrintFit(int font, float x, float y, const std::string &text, float width, const std::string &whole = std::string());
        float PrintWrapped(int font, float x, float y, const std::string &text, float width, size_t most);
        void Tip(const Style::Box &box, const std::string &text);
        // A menu at the mouse (a right click's): `done` gets the name of the item clicked; a click beside it or Escape
        // closes it. An item that can't be used is grey, `why` shown while the mouse is over it.
        struct MenuItem
        {
            std::string name, label;
            bool enabled;
            std::string why;
            MenuItem(const std::string &name_, const std::string &label_, bool enabled_ = true, const std::string &why_ = std::string())
                : name(name_), label(label_), enabled(enabled_), why(why_) {}
        };
        void ShowMenu(int x, int y, const std::vector<MenuItem> &items, std::function<void(const std::string &)> done);
        void Render();                   // over the game, before its cursor
        void RenderPointer(GL_Texture *pointer);   // FTL's pointer where the mouse is, while a window is open
        // Input::Allow's: true when Rewind's windows took the input.
        bool MouseMove(int x, int y);
        bool MouseButton(int x, int y, bool right, bool down);
        bool Key(int key, bool down);
        bool Wheel(int steps);
        bool Text(int ch);
        void LostFocus();                // the game's window lost the keyboard: no key is held any more
        std::string ClipboardText();     // the system's clipboard as UTF-8 (Windows; "" elsewhere)
        void SetClipboardText(const std::string &utf8);
        bool OtherInput();               // the middle button, FTL's text events
        // A notice: a title, a text, buttons; `done` gets the button's number (-1: closed with Escape).
        void ShowNotice(const std::string &title, const std::string &text, const std::vector<std::string> &buttons,
                        std::function<void(int)> done = nullptr);
        bool CloseNotice(const std::string &title);   // the notices open with this title closed, unanswered
        // A prompt for a line of text (a name): `done` gets it on OK (Enter); nothing on CANCEL (Escape).
        // paste: a PASTE button too, which puts the clipboard's text in place of the field's (the run code's prompt).
        void ShowPrompt(const std::string &title, const std::string &text, const std::string &value, size_t max,
                        std::function<void(const std::string &)> done, bool paste = false);
        // A run to start (a run code's): `lead` ("Tournament run:"), `bold` (difficulty, ship, seed) in bold, a `note`
        // (may be empty), a checkbox if `check` names one; START RUN or CANCEL. `done` gets the choice and the checkbox.
        void ShowRun(const std::string &title, const std::string &lead, const std::string &bold, const std::string &note,
                     const std::string &check, std::function<void(bool start, bool checked)> done);
    }

    // Files and folders on Windows and on Linux (RewindFiles.cpp): Rewind's own folder, its profiles and demos. Paths
    // use '/'; a folder's ends with '/' where a name is put after it.
    namespace Files
    {
        struct Entry
        {
            std::string name;
            bool folder = false;
            uint64_t size = 0;
            uint64_t written = 0;        // Windows: a FILETIME; Linux: nanoseconds since 1970 (only compared, or When)
        };
        // What a folder holds whose name matches `pattern` (* and ?), without "." and "..": its own files and
        // folders only, never a link, a junction, a pipe or a device. (Windows matches 8.3 names too: check the
        // name's end where it counts.)
        std::vector<Entry> List(const std::string &folder, const std::string &pattern = "*");
        bool Exists(const std::string &path);
        bool IsFolder(const std::string &path);
        uint64_t Written(const std::string &path);   // as Entry::written; 0 if it isn't there
        std::string When(uint64_t written);  // "YYYY-MM-DD HH:MM", local time; "?" for 0
        bool MakeFolder(const std::string &path);    // with the folders above it; true if it is there afterwards
        bool Move(const std::string &from, const std::string &to);     // a rename; never over what is there
        bool Replace(const std::string &from, const std::string &to);  // a rename over what is there, in one step
        bool CopyNew(const std::string &from, const std::string &to);  // a copy, never over what is there
        // A whole file written (through <path>.tmp, then renamed): a link at either name is replaced, never followed.
        bool Write(const std::string &path, const std::string &bytes);
        bool RemoveTree(const std::string &folder);   // a folder (with '/') and all in it, for good; links not entered
        // A new folder "<name>-..." for temporary files, the user's alone (with '/'); empty if it can't be made.
        std::string NewTempFolder(const std::string &name);
        unsigned long LastError();       // the system's code for the last failure (GetLastError, errno)
        bool IsAbsolute(const std::string &path);
        std::string CurrentFolder();     // the game folder (the game runs in it)
        // Where games keep their folders: Windows' Documents\My Games; Linux's XDG data folder (~/.local/share),
        // where FTL keeps FasterThanLight. Empty if it can't be found.
        std::string GamesFolder();
        std::string GameExecutable();    // FTLGame.exe's, FTL.amd64's path
        bool Trash(const std::string &path);   // a file, or a folder (with '/'), to the Recycle Bin, Linux's Trash
        // Trash keeps it there: Windows has no Recycle Bin on some drives (a network drive), or one switched off or
        // smaller than it, and Linux no trash on a drive the player can't write the top folder of; there Trash deletes for good.
        bool HasTrash(const std::string &path);
        void Explore(std::string path);  // a folder shown in the system's file manager
        void ShowFile(const std::string &file);   // a file's folder, with the file marked (Linux: the folder)
        // A link to the web: "http://" or "https://", and nothing in it but what an address is written with (no
        // space, quote or backslash; a text from a file of anybody's is checked with this before it is shown as a
        // link). OpenLink: it opened in the system's web browser; false for any other text, which is never opened.
        bool WebLink(const std::string &link);
        bool OpenLink(const std::string &link);
        bool StartGameAgain();           // the game started again as it was started (a profile switch)
    }

    // Profiles (RewindProfiles.cpp): Rewind's folder, with profiles.ini, a folder per profile (the game's own files)
    // and the profiles' demos; the active profile's folder is the game's user folder (FTL's own profile: FTL's folder).
    namespace Profiles
    {
        bool Startup();                  // before FTL reads anything (it stops the game if the folder can't be used)
        // The settings are in the snapshots: a keyframe's restore puts them back as they were then, though SetSetting
        // wrote each change to profiles.ini (the watching OPTIONS change them inside a look, which its end undoes).
        // SettingsChanges: SetSetting's count, before the restore; SettingsAfterRestore: given that count, the file
        // read again if it differs from the one restored.
        uint32_t SettingsChanges();
        void SettingsAfterRestore(uint32_t changesBefore);
        std::string Root();              // Rewind's folder (with '/' at the end)
        std::string ActiveId();
        std::string ActiveName();
        std::string Folder(const std::string &id);   // a profile's folder (Rewind's files of FTL's own profile: not FTL's)
        bool PlaysFtls();                // the game plays FTL's own profile: in FTL's own folder, as vanilla FTL does
        std::string FtlsFolder();        // FTL's own folder, where that profile plays (empty: not offered in this game)
        std::vector<std::pair<std::string, std::string>> All();   // every profile: its id and name, in their order
        std::string DemosFolder();       // the active profile's demos
        std::string FragmentsFolder();   // the fragments kept from its REWIND plays (in its demos folder)
        std::string DemosFolderOf(const std::string &id);   // a profile's demos
        std::string ExternalFolder();    // demos from elsewhere, any profile's (subfolders too)
        // The active profile's mark on the runs it saves for Continue (a partial demo's META continue_owner): made
        // once, kept in its folder. Another's partial demo (a friend's, copied in) isn't one Continue goes on with.
        std::string Owner();
        std::string OwnerOf(const std::string &id);   // ... another profile's ("": it has none yet)
        void OpenManager();              // the PROFILES window (from the main menu)
        void AfterExit();                // the game has closed: a switch of profiles starts it again
        void StartAgain(const std::string &why);   // the game closes and starts again (a test's: only said)
        std::string Create(const std::string &name, const std::string &gameFile = std::string());   // a new profile: its id
        void Switch(const std::string &id);   // the active profile from now: the game starts again with it
        bool FirstStart();               // Rewind's folder was new at this start
    }

    // The player's progress from FTL's own folder, only read (RewindImport.cpp): into a new profile.
    namespace Import
    {
        void Open(std::function<void()> imported);   // the IMPORT window; `imported` after a set is copied
        // On the first start: the welcome (FTL's own profile played on, or the profile manager); without FTL's own
        // profile, the import, when there is something to import.
        void OfferOnce();
    }

    // Demo notes (RewindNotes.cpp): a key while a run is recorded opens a line; the note goes into the demo.
    namespace Notes
    {
        bool Key(int key);               // Input::Allow's: the note key, taken (it opens the line) or not
        // Where a note is typed and where it shows when watched: over the controls (a player's), `height` high.
        void Area(float height, float &x, float &y, float &width);
    }

    // Rewind's own keys (RewindControls.cpp): one table of what they do, the mode each acts in, and their keys, which
    // the player sets on the REWIND page of FTL's Options > Controls.
    namespace Controls
    {
        enum Action
        {
            WATCH_PAUSE, WATCH_REWIND, WATCH_FASTER, WATCH_SLOWER, WATCH_FRAME, WATCH_FRAME_BACK, WATCH_BACK, WATCH_ON, WATCH_START,
            WATCH_SKIP, WATCH_RETRACT, WATCH_BAR, WATCH_SENSORS, WATCH_MAP, WATCH_OXYGEN, WATCH_CHOICES, WATCH_HITS, WATCH_TIMER,
            WATCH_CLIP,
            PLAY_NOTE, SPEED_UP, SPEED_DOWN, MENU_NEWEST,
            // (The speed keys, each with a speed of its own: on the SPEED page.)
            SPEED_1, SPEED_2, SPEED_3, SPEED_4, SPEED_5, SPEED_6, SPEED_7, SPEED_8, ACTIONS, NONE = -1
        };
        enum Group
        {
            WATCH,   // while a demo is watched: FTL's own controls don't act, so a key may be FTL's too
            PLAY,    // while playing (a run, or on from a demo after REWIND): beside FTL's controls, which keep their keys
            MENU     // in the main menu
        };
        const char *Name(int action);
        const char *Label(int action);
        Group GroupOf(int action);
        int Default(int action);
        int Key(int action);                 // its key now (0: none)
        // The control a key pressed in that mode means (NONE: none; always none while FTL's controls page is open,
        // and for a PLAY key that one of FTL's controls has).
        int Find(Group group, int key);
        // A control's new key (0: none). Another control of its mode with that key loses it; a PLAY control can't take
        // a key FTL's controls have. `note`: what else happened, or why not, for the page to show.
        bool Set(int action, int key, std::string &note);
        void Reset();                        // every key as by default
        bool Blocked(int action);            // a PLAY control whose key FTL's controls have: it does nothing
        const char *FtlControl(int key);     // FTL's control with this key (its name), or null
        bool PageOpen();                     // FTL's controls page is open (the main menu's or a run's)
        std::string KeyName(int key);
        void TakeNoteKey();                  // FTL's settings read: the note's key of before 0.70 taken over
        // The REWIND page of FTL's Options > Controls. PageInput: the player's input while FTL's controls page is
        // open (Input::Allow's): true if the page took it (a and b: the mouse's place, or a: the key).
        // (PAGE_WHEEL: a 1 up, -1 down.)
        enum PageEvent { PAGE_MOVE, PAGE_LEFT, PAGE_RIGHT, PAGE_KEY, PAGE_RELEASE, PAGE_WHEEL, PAGE_OTHER };
        bool PageInput(PageEvent event, int a, int b);
        // ControlsScreen::OnRender's hook. Before FTL draws: whether the REWIND page is shown (FTL then draws its
        // screen without its own page's buttons); after: Rewind's tab and page.
        bool RenderHook(ControlsScreen *screen, bool after);
        // (Tests: where the tab ("rewind") or, on the page, a control's box is; the page's state in the log.)
        bool PageBox(const std::string &name, int &x, int &y, int &w, int &h);
        void LogPage();
    }

    // Faster play (RewindControls.cpp): the speed keys while playing a run of one's own, or on from a demo after REWIND.
    // Eight of them (Controls::SPEED_1 to SPEED_8), each with a speed of its own, 1.25x to 32x in steps of 0.25, and
    // each either held (fast while its key is down) or a switch (on, off); "speed up" and "speed down" double and
    // halve the speed that is on. Never while a demo is watched (its player has its own speeds). A demo records ticks,
    // so it plays at normal speed whatever the speed was; it only says that the keys were used.
    namespace Speed
    {
        constexpr int SLOTS = Controls::SPEED_8 - Controls::SPEED_1 + 1;
        constexpr double LEAST = 1.25, MOST = 32.0, STEP = 0.25;
        double Value(int slot);          // a speed key's speed (slot 0: SPEED_1)
        void SetValue(int slot, double value);
        bool Toggles(int slot);          // a switch (on, off); else fast while held
        void SetToggles(int slot, bool toggles);
        void Defaults();                 // every key's speed and kind as by default
        std::string Text(double value);  // "2", "2.5", "12.25"
        // Where the place of Render's lines at the top right begins, as wide as any speed's, shown or not, the demo paused or
        // not: what else stands up there ends left of it, and doesn't move as they come and go.
        float LinesFrom();
        double Parse(const std::string &text);   // ... read back (0: no number)
        bool Key(int key, bool down);    // Input::Allow's and Player::Key's: one of the speed keys, taken, or not
        double HeldSpeed();              // the held key's speed (0: none), and that of the one switched on
        double SwitchedSpeed();
        void SwitchOff();
        // What a keyframe's restore leaves as it is: the keys held and switched on while a demo is watched.
        struct Keep
        {
            bool on;
            int onSlot, where;
            double walked;
            int held[4][2], taken[8];
        };
        Keep Kept();
        void PutBack(const Keep &keep);
        void LostFocus();                // (the held key's release won't come)
        void Frame();                    // each frame, before its ticks: the rate set
        double Factor();                 // now (1: normal)
        GL_Color RunColor();             // at the top right: the speed the run is (or was) played at
        GL_Color OwnColor();             // ... and the watcher's own
        void Render();                   // the factor at the top right, while it isn't 1; a watched demo's (Player::SpeedsShown)
    }

    // Rewind's buttons in FTL's main menu (RewindBrowser.cpp): DEMOS and PROFILES, after STATS.
    namespace Menu
    {
        void Place(MainMenu &menu);      // FTL's buttons moved to make room (as the menu opens)
        void BeforeRender();             // FTL's main menu is about to be drawn
        void AfterButton(const Button *button);   // one of FTL's buttons drawn: after the menu's STATS, Rewind's items
        void Render();                   // after FTL's main menu
        bool Click(int x, int y);        // true when the panel took it
    }

    // The demo browser (RewindBrowser.cpp): the profile's demos in columns, sorted and searched; one watched.
    namespace Browser
    {
        void Open();
        // The end of a run (victory or defeat, the recorder's demo): the player's name (the last one entered comes
        // back) and a comment, into the demo's META.
        void OpenRunOver(bool victory);
        bool RunOverOpen();              // ... open: the run's demo stands still meanwhile (Tick)
        // A run given up (a new one over it): its finished demo kept, with the player's name and a comment, or deleted.
        void OpenGivenUp(const std::string &demo);
        void OpenOptions();              // Rewind's options for watching (the browser's OPTIONS)
        void OpenWatchOptions();         // ... those that take effect at once, while a demo is watched (its menu's OPTIONS)
        // RETURN's KEEP: the player's name (`player` filled in), the fragment's title and a comment; `done` gets them on
        // KEEP, or false on BACK (Escape).
        void OpenFragment(const std::string &summary, const std::string &player,
                          std::function<void(bool keep, const std::string &player, const std::string &title, const std::string &comment)> done);
        // CLIP's second click: the player's name (`player` filled in: the demo's), the clip's title and a comment; `done`
        // gets KEEP (1), DISCARD (2), or BACK (0, Escape: the clip goes on).
        void OpenClip(const std::string &summary, const std::string &player,
                      std::function<void(int choice, const std::string &player, const std::string &title, const std::string &comment)> done);
    }

    namespace Hash
    {
        uint64_t Now();                  // the game's state now
        uint64_t Settled();              // ... without its generators: what a stretch where nothing happens keeps
    }

}
