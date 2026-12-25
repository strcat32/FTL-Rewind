#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

// Every run is recorded. A demo begins at the run's first beacon, once the player has taken the first
// message's choice (the mission briefing, where the run's time begins), from a save: the run is
// saved and loaded again in place there, as FTL's Main Menu command and Continue do it, and the demo begins with that
// load, its save and seed in the demo. A playback loads the same save, as a Continue does: the hangar isn't in a demo,
// nor the profile it would need. (Those two ticks aren't drawn, and are silent: the player sees nothing of it.)
// Everything after is input, but for the checkpoints: at most every minute (rewind.cfg "checkpoint_minutes"),
// at a moment FTL saves the run itself (a beacon reached, an event's end), once the game is calm, the run is saved
// and loaded again in place the same way, unseen and silent, and the demo holds that save too (LEAVE 1, then LOAD): a
// seek goes from the last one before its target instead of from the run's start. Demos go to the profile's "demos"
// folder. A demo is written as it goes (its journal, "<demo>.part"), so a crash loses little: at the next start such
// a journal becomes the run's partial demo, which Continue goes on with as after the main menu (an unfinished demo if
// the run's save isn't the one it noted last). (A demo that begins with the hangar carries the profile, and plays so.)
//
// A run ends with victory or defeat, or is given up (a new hangar opens over it); its demo is finished then (a given-up
// run's demo is kept with a name and a comment, or deleted: the player is asked). Won or lost, it is over from the tick
// the game over screen opens: a game closed or killed there leaves the finished demo all the same (Input::NoteRunOver). A run left with its save (the Main
// Menu, Save and Quit, the game closed) goes on later with Continue: its demo is written as a partial one, to watch or
// give away, and waits until the save it waits for is loaded; then it takes the next session. A hangar left without a
// run leaves no demo; a save Continue loads with no journal waiting for it begins a demo of its own.
namespace Rewind
{
    namespace Recorder
    {
        static bool g_active = false;
        static bool g_runBegun = false;
        static std::string g_outcome;           // victory or defeat, seen on the game over screen
        static bool g_recovered = false;
        static void RecoverOnce();

        // A new run's way to its demo: begun from the hangar (Run), its first message answered (Briefed), left for the
        // main menu (Leaving: FTL's Main Menu command saves it), loaded again (Loading: Continue), recorded.
        enum class Start { None, Hangar, Run, Briefed, Leaving, Loading };
        static Start g_start = Start::None;
        static bool g_startLoad = false;   // the run's start, loaded again: the load under way (a load of Rewind's own)
        static uint32_t g_startTick = 0;
        static bool g_choiceTaken = false;      // the event box's choice, this tick (ChoiceBox::GetChoice's hook)
        static const uint32_t START_WAIT = 600; // a run without a first message: loaded again after this long anyway
        static const uint32_t STEP_WAIT = 30;   // a step that doesn't come: the start is given up (no demo of the run)

        // A checkpoint's way: due (FTL saved the run, a minute after the last), waiting for a calm moment, left for
        // the main menu (Leaving), loaded again (Loading); the recording goes on throughout.
        enum class Checkpoint { None, Due, Leaving, Loading };
        static Checkpoint g_checkpoint = Checkpoint::None;
        static uint32_t g_checkpointTick = 0;   // (Tick::Count() as its step began)
        static uint32_t g_lastCheckpoint = 0;   // the demo's tick of the last one (or its start)
        static double g_checkpointMs = 0.0;
        static bool g_inLoad = false;           // in WorldManager::LoadGame, the start's or a checkpoint's
        static const uint32_t CALM_WAIT = 600;  // a checkpoint due waits this long for a calm moment, then the next save
        static std::string g_mapChanged;        // what the last load changed of its sector's map ("" if nothing)

        // Not when rewind.cfg says "record off", nor the profile's option.
        bool Enabled()
        {
            return Tick::Fixed() && Config("record") != "off" && Setting("record") != "off";
        }

        bool Reloading()
        {
            return g_start == Start::Leaving || g_start == Start::Loading || g_checkpoint == Checkpoint::Leaving ||
                   g_checkpoint == Checkpoint::Loading || g_inLoad;
        }

        bool CheckpointLoad() { return g_checkpoint == Checkpoint::Loading; }
        bool OwnReload() { return g_checkpoint == Checkpoint::Loading || g_start == Start::Loading || g_startLoad; }
        bool CheckpointPending() { return g_checkpoint != Checkpoint::None; }

        // How often (in the demo's ticks): a minute (two up to 0.721; rewind.cfg "checkpoint_minutes": another; 0: none).
        static uint32_t CheckpointTicks()
        {
            std::string value = Config("checkpoint_minutes");
            double minutes = value.empty() ? 1.0 : std::atof(value.c_str());
            return minutes <= 0.0 ? 0 : (uint32_t)(minutes * 60.0 * Tick::RATE);
        }

        // FTL saved the run (a beacon reached, an event's end, a store left): a checkpoint is due if the last was a
        // minute ago.
        void NoteGameSave()
        {
            // (The run goes on from this save after a crash: the journal says so.)
            if (g_active && g_runBegun) Input::NoteGameSave(!G_->GetCApp()->Running);
            // (Not the save of a game closing: Save and Quit, the window closed.)
            if (!g_active || !g_runBegun || g_checkpoint != Checkpoint::None || Input::GetMode() != Input::Mode::Record ||
                !G_->GetCApp()->Running)
                return;
            uint32_t every = CheckpointTicks();
            if (!every || Input::RunTick() < g_lastCheckpoint + every) return;
            g_checkpoint = Checkpoint::Due;
            g_checkpointTick = Tick::Count();
        }

        void NoteChoice(ChoiceBox *box)
        {
            CommandGui *gui = G_->GetCApp()->gui;
            if (gui && box == &gui->choiceBox) g_choiceTaken = true;
        }

        static std::string Folder() { return Profiles::DemosFolder(); }

        // The demo's name while it is recorded (its journal's, and a demo a crash left keeps it): when it began. It
        // is named for its ship and player when it is written (Input::DemoFileName).
        static std::string NewDemo()
        {
            char name[64];
            std::time_t now = std::time(nullptr);
            std::strftime(name, sizeof(name), "%Y-%m-%d_%H-%M-%S.dem", std::localtime(&now));
            Files::MakeFolder(Folder());
            return Folder() + name;
        }

        // A save's CRC-32C ("" if there is none): how a waiting journal knows its save.
        static std::string SaveCrc(const std::string &file)
        {
            std::string bytes;
            if (!Demo::ReadFile(file, bytes) || bytes.empty()) return "";
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", Demo::Crc32c(bytes.data(), bytes.size(), 0));
            return text;
        }

        // What the browser shows, as the run stands now. The score is FTL's own (ScoreKeeper::CalculateScore, which
        // only reads: the ships beaten, beacons explored and scrap collected, by the difficulty). And the run's
        // summary, for the demo server.
        static std::vector<std::pair<std::string, std::string>> g_described;   // (the last, while no run is on screen)

        std::vector<std::pair<std::string, std::string>> Description()
        {
            CApp *app = G_->GetCApp();
            WorldManager *world = G_->GetWorld();
            // (In the main menu, or in a load, the world isn't the run's to read: as it was last.)
            if (app->menu.bOpen || !world || !world->bStartedGame || g_inLoad) return g_described;
            std::vector<std::pair<std::string, std::string>> out = Index::Summary();
            SettingValues *settings = G_->GetSettings();
            out.emplace_back("score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            out.emplace_back("difficulty", std::to_string(settings->difficulty));
            out.emplace_back("advanced_edition", settings->bDlcEnabled ? "1" : "0");
            if (world->playerShip && world->playerShip->shipManager)
            {
                ShipManager *ship = world->playerShip->shipManager;
                out.emplace_back("ship", ship->myBlueprint.blueprintName);
                out.emplace_back("ship_name", ship->myBlueprint.name.GetText());   // (as the player named it in the hangar)
            }
            CommandGui *gui = world->commandGui;
            if (gui && gui->starMap) out.emplace_back("sector", std::to_string(gui->starMap->worldLevel + 1));
            g_described = out;
            return out;
        }

        static void Describe()
        {
            for (const auto &pair : Index::Summary()) Input::SetMeta(pair.first, pair.second);
            WorldManager *world = G_->GetWorld();
            SettingValues *settings = G_->GetSettings();
            Input::SetMeta("score", std::to_string(G_->GetScoreKeeper()->CalculateScore()));
            Input::SetMeta("difficulty", std::to_string(settings->difficulty));
            Input::SetMeta("advanced_edition", settings->bDlcEnabled ? "1" : "0");
            if (world && world->playerShip && world->playerShip->shipManager)
            {
                ShipManager *ship = world->playerShip->shipManager;
                Input::SetMeta("ship", ship->myBlueprint.blueprintName);
                Input::SetMeta("ship_name", ship->myBlueprint.name.GetText());   // (as the player named it in the hangar)
            }
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (gui && gui->starMap) Input::SetMeta("sector", std::to_string(gui->starMap->worldLevel + 1));
        }

        static void End(const char *why)
        {
            if (!g_active) return;
            g_active = false;
            if (!g_runBegun)
            {
                Input::DiscardRecording();
                return;
            }
            Describe();
            Input::SetMeta("result", g_outcome.empty() ? why : g_outcome);
            Input::StopRecording();
        }

        // The run is left: over (victory, defeat, or no save of it: the tutorial), or saved for Continue.
        static void Leave(bool closing)
        {
            if (!g_active || !g_runBegun)
            {
                End(closing ? "closed" : "left");
                return;
            }
            std::string save = g_outcome.empty() ? SaveCrc(FileHelper::getSaveFile()) : std::string();
            if (save.empty())
            {
                End(closing ? "closed" : "left");
                return;
            }
            Describe();
            g_active = false;
            // (Without a journal to keep, the recording is written out as it stands.)
            if (!Input::SuspendRecording(save, closing) && Input::GetMode() == Input::Mode::Record) Input::StopRecording();
        }

        void Close() { Leave(true); }

        // FTL's Restart begins a new run with the same ship, without the hangar: it stays in the same demo (one stream
        // of input), and the outcome and the seed META gives are the new run's.
        void AfterRestart()
        {
            if (!g_active) return;
            g_outcome.clear();
            Input::SetMeta("run_seed", "");
            Input::SetMeta("run_seed_picked", "");
        }

        // The partial demos that wait for this profile's Continue (their META's continue_save, and its mark as their
        // continue_owner: another's partial demo, a friend's copied in, is a demo to watch, never finished or gone on
        // with here).
        static std::vector<std::string> Waiting()
        {
            std::vector<std::string> demos;
            const std::string owner = Profiles::Owner();
            for (const Library::Summary &s : Library::List())
            {
                // (The mark, and the profile's own list: the mark alone is in every partial demo it gave away.)
                if (!s.waiting && !s.Meta("continue_save").empty() && s.Meta("continue_owner") == owner && Input::OwnWaiting(s.path)) demos.push_back(s.path);
            }
            return demos;
        }

        // A run given up: its demo is finished as given up, and a box over the hangar asks whether to keep it, as FTL
        // asks whether to lose the run (and the player's name and a comment for it).
        void BeforeHangar()
        {
            if (!Enabled() || Input::GetMode() == Input::Mode::Play) return;
            RecoverOnce();   // (a journal a crash left waits for Continue: given up now)
            std::vector<std::string> givenUp;
            bool going = g_active && g_runBegun && g_outcome.empty() && !Input::RecordingPath().empty();
            End("abandoned");   // a run that was going on is over: a new one starts
            if (going && !Input::WrittenDemo().empty()) givenUp.push_back(Input::WrittenDemo());   // (as it is named now)
            // FTL keeps one save: a run waiting for Continue was given up when the player chose New Game over it.
            for (const std::string &demo : Waiting())
            {
                if (Input::FinishWaiting(demo, "abandoned")) givenUp.push_back(demo);
            }
            for (const std::string &demo : givenUp) Browser::OpenGivenUp(demo);
            g_start = Start::Hangar;   // (the demo begins at the run's first beacon)
            g_outcome.clear();
            // The hangar and the run's start aren't in the demo, but they begin as a demo did: from a seed of their
            // own, the run-to-run state put back.
            Input::Seed(Random::FreshSeed());
        }

        void BeforeLoad(const std::string &file)
        {
            if (g_checkpoint == Checkpoint::Loading && Input::GetMode() == Input::Mode::Record)
            {
                g_inLoad = true;   // (Input records the load and its save)
                return;
            }
            if (!Enabled() || Input::GetMode() != Input::Mode::Off) return;
            RecoverOnce();   // (a journal a crash left may be the run this load goes on with)
            g_described.clear();   // (another run's, or none)
            if (g_start == Start::Loading)
            {
                // The run's start, loaded again: its demo begins here, with the run's time.
                g_start = Start::None;
                g_startLoad = true;
                if (!Input::StartRecording(NewDemo(), true)) return;
                g_active = true;
                g_runBegun = true;
                g_outcome.clear();
                Index::StartTimer();
                Cycle::DemoBegins();   // (the run of a cycle code: the demo server's)
                g_lastCheckpoint = 0;
                g_checkpoint = Checkpoint::None;
                g_inLoad = true;
                Log("Recorder: the run's demo begins at its first beacon, from its save");
                return;
            }
            g_start = Start::None;
            std::string save = SaveCrc(file);
            std::string resume;
            for (const std::string &demo : Waiting())
            {
                if (resume.empty() && !save.empty() && Input::WaitingFor(demo) == save) resume = demo;
                else Input::FinishWaiting(demo, "abandoned");   // its save is gone: this one replaced it
            }
            g_runBegun = true;
            g_outcome.clear();
            if (!resume.empty() && Input::ResumeRecording(resume))
            {
                g_active = true;
                return;
            }
            // A save no journal waits for (a run begun before Rewind, or its journal lost): a demo of the rest of it.
            if (!Input::StartRecording(NewDemo(), true)) return;
            g_active = true;
            Input::SetMeta("begins", "save");
            Index::StartTimer();   // (the run goes on at once: its time from here, and CarryOn's from before)
            if (!resume.empty()) Input::CarryOn(resume);   // (its demo, another version's: finished as "split")
        }

        // The journals a crash left: the run's demo, which goes on with Continue (as after the main menu), when the
        // run's save is the one its journal noted last (Input::RecoverJournal); else an unfinished demo.
        static void Recover()
        {
            for (const Files::Entry &e : Files::List(Folder(), "*.dem.part"))
            {
                if (e.folder || e.name.size() < 9 || e.name.compare(e.name.size() - 9, 9, ".dem.part") != 0) continue;
                std::string journal = Folder() + e.name;
                if (!Input::RecoverJournal(journal).empty()) continue;
                std::string demo = journal.substr(0, journal.size() - 5);
                // (A finished demo of that name stays: the journal of a game that died just after writing it, or of
                // another run, becomes <name>_2.dem, _3 and so on.)
                const std::string stem = demo.substr(0, demo.size() - 4);
                for (int n = 2; Files::Exists(demo); ++n) demo = stem + "_" + std::to_string(n) + ".dem";
                std::string error;
                Demo::Chunk meta{"META", Demo::Pairs({{"result", "unfinished"}})};
                if (Demo::Finish(journal, demo, meta, error))
                {
                    std::remove(journal.c_str());
                    Log("Recorder: %s recovered as an unfinished demo", demo.c_str());
                }
                else
                {
                    Log("Recorder: can't recover %s (%s)", journal.c_str(), error.c_str());
                }
            }
        }

        // (At the game's first tick, or before, when the player's first click goes to the hangar or Continue.)
        static void RecoverOnce()
        {
            if (g_recovered || !Enabled()) return;
            g_recovered = true;
            Recover();
        }

        // The way from a new run's start to its demo, a step a tick (see the top).
        static void StepStart()
        {
            CApp *app = G_->GetCApp();
            CommandGui *gui = app->gui;
            WorldManager *world = app->world;
            bool choice = g_choiceTaken;
            g_choiceTaken = false;
            if (g_start == Start::None || !Enabled() || Input::GetMode() != Input::Mode::Off)
            {
                g_start = Start::None;
                return;
            }
            uint32_t waited = Tick::Count() - g_startTick;
            switch (g_start)
            {
            case Start::Hangar:
                if (app->menu.bOpen || !world || !world->bStartedGame || !gui) return;   // (the hangar's Start)
                g_start = G_->GetTutorialManager()->bRunning ? Start::None : Start::Run;   // (the tutorial: no demo)
                g_startTick = Tick::Count();
                Cycle::RunBegins();
                return;
            case Start::Run:
                if (app->menu.bOpen)
                {
                    g_start = Start::None;   // (left before its first message was answered: no demo)
                    return;
                }
                if (!choice && (waited < START_WAIT || gui->choiceBox.bOpen)) return;
                g_start = Start::Briefed;   // (and on at once: the player has had no tick to do anything else yet)
                g_startTick = Tick::Count();
                // fall through
            case Start::Briefed:
            {
                // Once the message is gone (the next of an event's boxes, too) and no other window is open, the game
                // over screen least of all: FTL's Main Menu command, which saves the run.
                bool windowOpen = false;
                for (FocusWindow *window : gui->focusWindows) windowOpen = windowOpen || (window && window->bOpen);
                if (app->menu.bOpen || gui->gameOverScreen.bOpen)
                {
                    g_start = Start::None;
                    return;
                }
                if (windowOpen || gui->choiceBox.bOpen) return;
                gui->menuBox.command = 5;
                g_start = Start::Leaving;
                g_startTick = Tick::Count();
                Log("Recorder: the run's first message is answered: the run is saved and loaded again, for its demo");
                return;
            }
            case Start::Leaving:
                if (app->menu.bOpen && FileHelper::fileExists(FileHelper::getSaveFile()))
                {
                    if (app->menu.changelog.bOpen) app->menu.changelog.Close();   // (it would keep the menu's choice)
                    app->menu.finalChoice = 9;   // Continue, in the next tick (CApp::OnLoop)
                    g_start = Start::Loading;
                    g_startTick = Tick::Count();
                }
                else if (waited > STEP_WAIT)
                {
                    g_start = Start::None;
                    Log("Recorder: the run's start was NOT saved (%s): no demo of this run", app->menu.bOpen ? "no save" : "the main menu didn't open");
                }
                return;
            case Start::Loading:
                if (waited > STEP_WAIT)
                {
                    g_start = Start::None;
                    Log("Recorder: the run's start was NOT loaded again: no demo of this run");
                }
                return;
            default: return;
            }
        }

        // The sector's beacons, a line each: what a load, which makes the map again, must give back. (A visited
        // beacon's event is cleared, and a quest that was there isn't put back: "visited".)
        static std::vector<std::string> MapLines(StarMap *map)
        {
            std::vector<std::string> lines;
            for (Location *loc : map->locations)
            {
                LocationEvent *e = loc ? loc->event : nullptr;
                if (!e || loc->visited)
                {
                    lines.push_back("visited");
                    continue;
                }
                lines.push_back(e->eventName + (e->store ? ", store" : "") + (e->distressBeacon ? ", distress" : "") +
                                (e->ship.present ? ", ship " + e->ship.name : std::string()) + (loc->questLoc ? ", quest" : "") +
                                (loc->beacon ? ", exit" : "") + (loc->fleetChanging ? ", fleet" : ""));
            }
            return lines;
        }

        // A checkpoint's step, after each tick. Calm: no window of FTL's or Rewind's open, no message, no enemy, not
        // paused (a load would unpause it), not jumping, the main menu closed, nobody of the crew dying.
        static void StepCheckpoint()
        {
            if (g_checkpoint == Checkpoint::None) return;
            CApp *app = G_->GetCApp();
            CommandGui *gui = app->gui;
            WorldManager *world = app->world;
            uint32_t waited = Tick::Count() - g_checkpointTick;
            if (!g_active || Input::GetMode() != Input::Mode::Record || !gui || !world || !app->Running)
            {
                g_checkpoint = Checkpoint::None;
                return;
            }
            switch (g_checkpoint)
            {
            case Checkpoint::Due:
            {
                if (Input::Frozen()) return;   // (a frozen idle stretch: FTL's Main Menu command needs the game's loop)
                // (The run left for the main menu, whose save made it due: no checkpoint, the run is left now. Waiting
                // for a calm moment kept the demo from being suspended, and the demo browser from watching, a while.)
                if (app->menu.bOpen)
                {
                    g_checkpoint = Checkpoint::None;
                    return;
                }
                bool calm = !app->menu.bOpen && !gui->gameOverScreen.bOpen && !gui->choiceBox.bOpen && !gui->IsPaused() &&
                            !Windows::IsOpen() && world->playerShip && world->playerShip->shipManager &&
                            !world->playerShip->shipManager->bJumping && !gui->combatControl.currentTarget;
                for (FocusWindow *window : gui->focusWindows) calm = calm && !(window && window->bOpen);
                if (!calm || Unsaved::SomeoneDying())
                {
                    if (waited > CALM_WAIT) g_checkpoint = Checkpoint::None;   // (the next save of the run's)
                    return;
                }
                gui->menuBox.command = 5;   // FTL's Main Menu, in the next tick: it saves the run
                Input::RecordCheckpointLeave();
                g_checkpoint = Checkpoint::Leaving;
                g_checkpointTick = Tick::Count();
                g_checkpointMs = RealMs();
                return;
            }
            case Checkpoint::Leaving:
                if (app->menu.bOpen && FileHelper::fileExists(FileHelper::getSaveFile()))
                {
                    if (app->menu.changelog.bOpen) app->menu.changelog.Close();
                    app->menu.finalChoice = 9;   // Continue, in the next tick
                    g_checkpoint = Checkpoint::Loading;
                    g_checkpointTick = Tick::Count();
                }
                else if (waited > STEP_WAIT)
                {
                    g_checkpoint = Checkpoint::None;
                    Log("Recorder: the checkpoint at tick %u was NOT saved: the run is left", Input::RunTick());
                }
                return;
            case Checkpoint::Loading:
                if (waited > STEP_WAIT)
                {
                    g_checkpoint = Checkpoint::None;
                    Log("Recorder: the checkpoint at tick %u was NOT loaded", Input::RunTick());
                }
                return;
            default: return;
            }
        }

        void AfterLoad()
        {
            // (A run's time begins once its start is loaded again, for its demo: that load isn't the player's.)
            if (g_startLoad)
            {
                Tick::ClockFromHere();
                Log("Recorder: the run's start is loaded: its time begins");
            }
            g_startLoad = false;
            if (!g_inLoad) return;
            g_inLoad = false;
            if (g_checkpoint != Checkpoint::Loading) return;
            g_checkpoint = Checkpoint::None;
            g_lastCheckpoint = Input::RunTick();
            CommandGui *gui = G_->GetCApp()->gui;
            Log("Recorder: checkpoint at tick %u (the run saved and loaded again in %.0f ms), sector %d's map %s", Input::RunTick(),
                RealMs() - g_checkpointMs, gui && gui->starMap ? gui->starMap->worldLevel + 1 : 0,
                g_mapChanged.empty() ? "as it was" : "CHANGED");
        }

        // A load makes the sector's map again (StarMap::LoadGame): the map of before, if it is the same sector's (a
        // checkpoint, Continue, a seek within the sector), must come back as it was.
        void BeforeMapLoad(StarMap *map, std::vector<std::string> &lines, int &seed)
        {
            lines = MapLines(map);
            seed = map->currentSectorSeed;
        }

        void AfterMapLoad(StarMap *map, const std::vector<std::string> &before, int seed)
        {
            g_mapChanged.clear();
            std::vector<std::string> after = MapLines(map);
            // (Not a seek's load: the map it leaves may be a later one, the fleet further on.)
            if (seed != map->currentSectorSeed || before.size() != after.size() ||
                (Input::GetMode() == Input::Mode::Play && !Input::Reloading()))
                return;
            for (size_t i = 0; i < after.size(); ++i)
            {
                if (before[i] != after[i] && before[i] != "visited" && after[i] != "visited")
                    g_mapChanged += "; beacon " + std::to_string(i) + ": " + before[i] + " -> " + after[i];
            }
            if (!g_mapChanged.empty()) Log("Recorder: the load CHANGED sector %d's map at tick %u%s", map->worldLevel + 1, Input::RunTick(), g_mapChanged.c_str());
        }

        void AfterTick()
        {
            RecoverOnce();
            StepStart();
            StepCheckpoint();
            Player::FollowSound();
            if (!g_active) return;
            CApp *app = G_->GetCApp();
            CommandGui *gui = app->gui;
            // The run's seed as the game shows it (the pause menu, the game over screen: RewindSeeds.cpp), once the run
            // has one: typed into the hangar's seed box (handpicked), or drawn from the seeds' engine, which the demo's
            // seed seeds.
            if (app->world && app->world->bStartedGame && !app->menu.bOpen && Input::GetMeta("run_seed").empty())
            {
                Input::SetMeta("run_seed", std::to_string(Global::currentSeed));
                Input::SetMeta("run_seed_picked", Global::isCustomSeed ? "1" : "0");
            }
            if (gui && gui->gameOverScreen.bOpen && g_outcome.empty())
            {
                g_outcome = gui->gameOverScreen.bVictory ? "victory" : "defeat";
                Input::NoteRunOver(g_outcome);   // (whatever becomes of the game now, its demo has this result)
                Browser::OpenRunOver(gui->gameOverScreen.bVictory);   // the player's name and a comment, for the demo
            }
            if (app->menu.bOpen && g_checkpoint == Checkpoint::None) Leave(false);   // the main menu again (not a checkpoint's)
        }
    }
}

// Every way into the hangar comes here: the main menu's New Game, a demo's HANGAR event. The changelog
// (shown in the main menu after an update) must be closed then: while it is open, the main menu gives it the mouse
// instead of the hangar, though the hangar is what shows. A player can't open the hangar past it; anything else
// could, and a demo must begin the same way in every playback.
HOOK_METHOD_PRIORITY(ShipBuilder, Open, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipBuilder::Open -> Begin (RewindRecorder.cpp)\n")
    MainMenu &menu = G_->GetCApp()->menu;
    if (Rewind::Tick::Fixed() && menu.changelog.bOpen) menu.changelog.Close();
    Rewind::Recorder::BeforeHangar();
    Rewind::Cycle::HangarOpens();
    super();
    Rewind::Cycle::HangarOpened();
}

HOOK_METHOD_PRIORITY(WorldManager, Restart, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::Restart -> Begin (RewindRecorder.cpp)\n")
    Rewind::Input::NoteRunOver("");   // (the run before isn't the recording's to finish anymore: a new one begins in it)
    super();
    Rewind::Index::NoteRestart();
    Rewind::Cycle::Restarted();
    Rewind::Recorder::AfterRestart();
}

// FTL saves the run (every beacon it arrives at, an event's end, leaving): a checkpoint may be due. And research for
// seeking from saves (rewind.cfg "save_copies <folder>"): each save copied into that folder, numbered.
HOOK_METHOD_PRIORITY(WorldManager, SaveGame, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::SaveGame -> Begin (RewindRecorder.cpp)\n")
    super();
    Rewind::Recorder::NoteGameSave();
    static std::string folder = Rewind::Config("save_copies");
    if (folder.empty()) return;
    static int copies = 0;
    std::string bytes;
    if (!Rewind::Demo::ReadFile(FileHelper::getSaveFile(), bytes)) return;
    char name[64];
    std::snprintf(name, sizeof(name), "/save-%04d.sav", copies++);
    FILE *out = std::fopen((folder + name).c_str(), "wb");
    if (!out) return;
    std::fwrite(bytes.data(), 1, bytes.size(), out);
    std::fclose(out);
    Rewind::Log("Recorder: save %d copied (%u bytes, tick %u)", copies - 1, (unsigned)bytes.size(), Rewind::Input::RunTick());
}

// FTL deletes the save it loads (WorldManager::LoadGame's last step), and the run has none until FTL saves again. After
// the player's Continue that is so here too. A load of Rewind's own (a checkpoint, a run's start) keeps the save: plain
// FTL has no such load, and the run's last save stays there until the next one. Deleted, a run tracker that looks once
// a second (FTL Hindsight) missed beacons whose save was gone before it looked, and a game that crashed before FTL's
// next save left no run to continue. A playback keeps its own file where the recording's LOAD says the same: at a crash
// recorded there (LEAVE 2), it goes on from that save. A demo of before (no such LOAD) loses it, as its recording did.
HOOK_STATIC_PRIORITY(FileHelper, deleteFile, -9000, (const std::string &fileName) -> void)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> FileHelper::deleteFile -> Begin (RewindRecorder.cpp)\n")
    if (Rewind::Input::OwnLoad() && fileName == FileHelper::getSaveFile()) return;
    super(fileName);
}

// A load's map (above): the sector's beacons before and after.
HOOK_METHOD_PRIORITY(StarMap, LoadGame, -9000, (int fh) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::LoadGame -> Begin (RewindRecorder.cpp)\n")
    std::vector<std::string> before;
    int seed = 0;
    Rewind::Recorder::BeforeMapLoad(this, before, seed);
    Location *current = super(fh);
    Rewind::Recorder::AfterMapLoad(this, before, seed);
    return current;
}
