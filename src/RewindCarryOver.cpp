#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

// What FTL carries from one run into the next, in one process. Some choices avoid what came before: a new crew
// member's name avoids every name given out (BlueprintManager::currentNames), a beacon's background and planet avoid
// the ones on screen (SpaceManager::SwitchBackground and SwitchPlanet draw again until they differ), an event's text
// avoids the texts of its list already shown and a unique event isn't made twice (EventGenerator's used lists). After
// an earlier run, those draw other numbers, or pick from lists in another order, than in a fresh process, and a
// recording's playback parts from it. So these fields are kept as start-up leaves
// them, and every seed and every Continue puts them back: every run and session begins as in a fresh process.
//
// (FTL empties the event generator's used lists itself only when it makes a sector's map, StarMap::GenerateMap, and
// then puts the used entries back at the end of their lists: their order still differs from a fresh process's.)
//
// The screens' windows and pause flags too: a run left from a store (the Main Menu command, or a playback's way past
// a game closed there) keeps the store's window open through Continue, where a fresh process has none open, and
// WorldManager::LoadGame runs the screens for a moment. And what the combat and crew controls aim at or have
// selected: a weapon armed when the run was left stays armed through Continue, though LoadGame deletes the weapon, and
// the screens' first step after the load (CrewControl::MouseMove, CombatControl::CanTargetSelf) read it: a crash once
// the memory was handed out again. And the autofire toggle: on from a run before, its key turned it off where the
// recording's turned it on (a seek back to a demo's start).
//
// And the achievement tracker's flags (AchievementTracker::gameFlags: what the run has done for achievements, read by
// WorldManager::OnLoop, CreateLocation, StarMap::AdvanceWorldLevel and saved with the run): only a new game empties
// them (WorldManager::CreateNewGame), and a load adds the save's to those there. A playback after another run, or a
// seek back from later in the same one, went on with that run's flags. They are put back at every Continue only:
// a new run's FTL empties itself.
namespace Rewind
{
    namespace CarryOver
    {
        struct Fields
        {
            bool captured = false;
            std::vector<std::string> crewNames;
            GL_Texture *background = nullptr;
            ImageDesc planet{};
            std::unordered_map<std::string, EventTemplate *> events, usedEvents;
            std::unordered_map<std::string, std::vector<EventText>> textLists, usedTextLists;
            std::unordered_map<std::string, ResourceEvent> resourcesCollected;
            std::unordered_map<std::string, int> eventTypesCreated;
            int shipsCreated = 0;
            bool shiplessEvent = false;
            int forceRandomIndex = -1;
            std::vector<bool> windowsOpen;   // CommandGui::focusWindows
            bool paused = false, autoPaused = false, menuPause = false, eventPause = false, touchPause = false;
            // What the combat and crew controls aim at and have selected: objects of the ship of before (a weapon,
            // crew, a door), which a load deletes. A fresh process has none of them.
            ProjectileFactory *armedWeapon = nullptr;
            int armedSlot = -1;
            bool autoFiring = false;                 // the autofire toggle (its key flips it)
            Pointf autoFireFocus{0.f, 0.f};
            Targetable *weaponTarget = nullptr;
            CompleteShip *combatTarget = nullptr;
            std::vector<CompleteShip *> enemyShips;
            SpaceDrone *currentDrone = nullptr;
            int selectedRoom = -1, selectedSelfRoom = -1, teleportArmed = 0;
            std::pair<int, int> teleportCommand{0, 0};
            std::vector<Pointf> aimingPoints;
            bool mouseDown = false, movingBeam = false;
            std::vector<CrewMember *> selectedCrew, potentialSelectedCrew;
            Door *selectedDoor = nullptr;
            Repairable *selectedRepair = nullptr;
            Point selectedGrid{0, 0};
            int crewSelectedRoom = -1;
            bool selectedPlayerShip = false;
            unsigned int selectedCrewBox = 0;
            std::map<std::string, int> gameFlags;   // AchievementTracker's
        };
        static Fields g_start;

        void Capture()
        {
            WorldManager *world = G_->GetWorld();
            BlueprintManager *blueprints = G_->GetBlueprints();
            EventGenerator *events = G_->GetEventGenerator();
            if (!world || !blueprints || !events)
            {
                Log("CarryOver: nothing to keep at start-up (no world)");
                return;
            }
            g_start.crewNames = blueprints->currentNames;
            g_start.background = world->space.currentBack;
            g_start.planet = world->space.currentPlanet;
            g_start.events = events->events;
            g_start.usedEvents = events->usedEvents;
            g_start.textLists = events->textLists;
            g_start.usedTextLists = events->usedTextLists;
            g_start.resourcesCollected = events->resourcesCollected;
            g_start.eventTypesCreated = events->eventTypesCreated;
            g_start.shipsCreated = events->shipsCreated;
            g_start.shiplessEvent = events->shiplessEvent;
            g_start.forceRandomIndex = events->forceRandomIndex;
            CommandGui *gui = G_->GetCApp()->gui;
            if (gui)
            {
                g_start.windowsOpen.clear();
                for (FocusWindow *window : gui->focusWindows) g_start.windowsOpen.push_back(window && window->bOpen);
                // (Not paused, whatever start-up left: a game started behind another window was paused by the blur
                // (CApp::OnInputBlur), and every run's start, loaded again for its demo, came back paused.)
                g_start.paused = false;
                g_start.autoPaused = false;
                g_start.menuPause = gui->menu_pause;
                g_start.eventPause = gui->event_pause;
                g_start.touchPause = gui->touch_pause;
                const CombatControl &combat = gui->combatControl;
                g_start.armedWeapon = combat.weapControl.armedWeapon;
                g_start.armedSlot = combat.weapControl.armedSlot;
                g_start.autoFiring = combat.weapControl.autoFiring;
                g_start.autoFireFocus = combat.weapControl.autoFireFocus;
                g_start.weaponTarget = combat.weapControl.currentTarget;
                g_start.combatTarget = combat.currentTarget;
                g_start.enemyShips = combat.enemyShips;
                g_start.currentDrone = combat.currentDrone;
                g_start.selectedRoom = combat.selectedRoom;
                g_start.selectedSelfRoom = combat.selectedSelfRoom;
                g_start.teleportArmed = combat.iTeleportArmed;
                g_start.teleportCommand = combat.teleportCommand;
                g_start.aimingPoints = combat.aimingPoints;
                g_start.mouseDown = combat.mouseDown;
                g_start.movingBeam = combat.movingBeam;
                const CrewControl &crew = gui->crewControl;
                g_start.selectedCrew = crew.selectedCrew;
                g_start.potentialSelectedCrew = crew.potentialSelectedCrew;
                g_start.selectedDoor = crew.selectedDoor;
                g_start.selectedRepair = crew.selectedRepair;
                g_start.selectedGrid = crew.selectedGrid;
                g_start.crewSelectedRoom = crew.selectedRoom;
                g_start.selectedPlayerShip = crew.selectedPlayerShip;
                g_start.selectedCrewBox = crew.selectedCrewBox;
            }
            if (AchievementTracker *tracker = G_->GetAchievementTracker()) g_start.gameFlags = tracker->gameFlags;
            g_start.captured = true;
        }

        void ResetEvents()
        {
            EventGenerator *events = G_->GetEventGenerator();
            if (!g_start.captured || !events) return;
            events->events = g_start.events;
            events->usedEvents = g_start.usedEvents;
            events->textLists = g_start.textLists;
            events->usedTextLists = g_start.usedTextLists;
            events->resourcesCollected = g_start.resourcesCollected;
            events->eventTypesCreated = g_start.eventTypesCreated;
            events->shipsCreated = g_start.shipsCreated;
            events->shiplessEvent = g_start.shiplessEvent;
            events->forceRandomIndex = g_start.forceRandomIndex;
        }

        // A sector's map is made (the hook at the end): from the event generator, the names given out and the screen's
        // background and planet as start-up left them; then the run's names, background and planet are put back.
        static struct
        {
            std::vector<std::string> names;
            GL_Texture *background = nullptr;
            ImageDesc planet{};
        } g_aside;

        void BeforeMap()
        {
            WorldManager *world = G_->GetWorld();
            BlueprintManager *blueprints = G_->GetBlueprints();
            if (!g_start.captured || !world || !blueprints) return;
            ResetEvents();
            g_aside.names = blueprints->currentNames;
            g_aside.background = world->space.currentBack;
            g_aside.planet = world->space.currentPlanet;
            blueprints->currentNames = g_start.crewNames;
            world->space.currentBack = g_start.background;
            world->space.currentPlanet = g_start.planet;
        }

        void AfterMap()
        {
            WorldManager *world = G_->GetWorld();
            BlueprintManager *blueprints = G_->GetBlueprints();
            if (!g_start.captured || !world || !blueprints) return;
            // (The names the map's events gave out join the run's.)
            std::vector<std::string> names = g_aside.names;
            for (const std::string &name : blueprints->currentNames)
            {
                if (std::find(g_start.crewNames.begin(), g_start.crewNames.end(), name) == g_start.crewNames.end() &&
                    std::find(names.begin(), names.end(), name) == names.end())
                    names.push_back(name);
            }
            blueprints->currentNames = names;
            if (world->space.currentBack == g_start.background) world->space.currentBack = g_aside.background;
            if (world->space.currentPlanet.tex == g_start.planet.tex) world->space.currentPlanet = g_aside.planet;
        }

        void Restore()
        {
            WorldManager *world = G_->GetWorld();
            BlueprintManager *blueprints = G_->GetBlueprints();
            if (!g_start.captured || !world || !blueprints || !G_->GetEventGenerator()) return;
            blueprints->currentNames = g_start.crewNames;
            world->space.currentBack = g_start.background;
            world->space.currentPlanet = g_start.planet;
            ResetEvents();
            CommandGui *gui = G_->GetCApp()->gui;
            if (gui)
            {
                for (size_t i = 0; i < gui->focusWindows.size() && i < g_start.windowsOpen.size(); ++i)
                {
                    if (gui->focusWindows[i]) gui->focusWindows[i]->bOpen = g_start.windowsOpen[i];
                }
                gui->bPaused = g_start.paused;
                gui->bAutoPaused = g_start.autoPaused;
                gui->menu_pause = g_start.menuPause;
                gui->event_pause = g_start.eventPause;
                gui->touch_pause = g_start.touchPause;
                CombatControl &combat = gui->combatControl;
                combat.weapControl.armedWeapon = g_start.armedWeapon;
                combat.weapControl.armedSlot = g_start.armedSlot;
                combat.weapControl.autoFiring = g_start.autoFiring;
                combat.weapControl.autoFireFocus = g_start.autoFireFocus;
                combat.weapControl.currentTarget = g_start.weaponTarget;
                combat.currentTarget = g_start.combatTarget;
                combat.enemyShips = g_start.enemyShips;
                combat.currentDrone = g_start.currentDrone;
                combat.selectedRoom = g_start.selectedRoom;
                combat.selectedSelfRoom = g_start.selectedSelfRoom;
                combat.iTeleportArmed = g_start.teleportArmed;
                combat.teleportCommand = g_start.teleportCommand;
                combat.aimingPoints = g_start.aimingPoints;
                combat.mouseDown = g_start.mouseDown;
                combat.movingBeam = g_start.movingBeam;
                CrewControl &crew = gui->crewControl;
                crew.selectedCrew = g_start.selectedCrew;
                crew.potentialSelectedCrew = g_start.potentialSelectedCrew;
                crew.selectedDoor = g_start.selectedDoor;
                crew.selectedRepair = g_start.selectedRepair;
                crew.selectedGrid = g_start.selectedGrid;
                crew.selectedRoom = g_start.crewSelectedRoom;
                crew.selectedPlayerShip = g_start.selectedPlayerShip;
                crew.selectedCrewBox = g_start.selectedCrewBox;
            }
        }

        void BeforeLoad()
        {
            AchievementTracker *tracker = G_->GetAchievementTracker();
            if (!g_start.captured || !tracker) return;
            tracker->gameFlags = g_start.gameFlags;
        }

        // ---- FTL's world made anew before every load
        // FTL makes its world once, at start-up (CApp::OnInit: the WorldManager with its map and space, the screens'
        // CommandGui, the Flagship's BossShip), and keeps it for every run. A load fills in what the save holds and
        // leaves the rest as the run before left it: the Flagship's power surges counted and where its crew stood,
        // what its AI had worked out, an asteroid field's state, the map's Flagship marker, the last ship's event,
        // timers, what was open or selected. A fresh game has none of that. So a run loaded after another one in
        // the same game went on with the other's leftovers: a demo checked a second time in one game went out of
        // step in the Flagship fight, where the first check had passed. (The fields above this, kept one by one,
        // were found the same way: a run at a time.)
        // Now the world is made anew before every load, the way FTL does it itself: taken down as the game's exit
        // takes it down (CApp::OnCleanup) and made as its start makes it (CApp::OnInit). Every run begins with a
        // load (a new run's start is saved and loaded again for its demo) and every checkpoint is one, a
        // recording's and a playback's alike: no run meets another's world, nor its own from later (a seek back).
        // What FTL keeps outside the world stays with the fields above (Restore, BeforeLoad, FreshCounters).
        // (A demo of before 0.71 was recorded without: its checkpoints' loads went on in the world as the run had
        // left it, and so do its playback's loads in line, Input::WorldCarried. Its first load, the load after its
        // game was closed, and a load out of line (a seek's, a retry's) are made in a new world.)
        static uint32_t g_worldsMade = 0;
        static double g_worldsMs = 0.0;

        uint32_t WorldsMade() { return g_worldsMade; }

        // (Linux's FTL takes the world down as it closes, where the recorder closes its demo: this is not that.)
        static bool g_takingDown = false;
        bool TakingWorldDown() { return g_takingDown; }

        void FreshWorld()
        {
            CApp *app = G_->GetCApp();
            if (!app || !app->world || !app->gui) return;
            WorldManager *was = app->world;
            CommandGui *wasGui = app->gui;
            // (A world no run has been in is as start-up made it.)
            if (!was->bStartedGame && !was->playerShip) return;
            if (Input::WorldCarried()) return;
            const double started = RealMs();
            const uint64_t draws = Random::Draws();
            // (As large as FTL made them: its own blocks' sizes, where the arena knows them.)
            const size_t worldBytes = std::max(Memory::BlockBytes(was), sizeof(WorldManager) + 256);
            const size_t guiBytes = std::max(Memory::BlockBytes(wasGui), sizeof(CommandGui));
            const size_t inUse = Memory::InUseBytes();
            // What the player set that only the screens hold, and that a load never changed: the event text size
            // (FTL's hotkeys for it; a demo says it, OPT). It goes on in the new screens: a recording player keeps
            // their size from jump to jump, and a playback the size it has set.
            const int textSize = wasGui->choiceBox.fontSize;
            // (What a draw kept of the screens' fields points into them.)
            UiLogic::Forget();
            // Down, as CApp::OnCleanup does it (its "delete" is the destructor and the block freed).
            g_takingDown = true;
            was->OnCleanup();
            g_takingDown = false;
            wasGui->OnCleanup();
            // (The destructor's name in the game's headers: Linux's has two, the first the whole object's.)
#ifdef _WIN32
            was->destructor();
            std::free(was);
            wasGui->destructor();
            std::free(wasGui);
#else
            was->destructor1();
            std::free(was);
            wasGui->destructor1();
            std::free(wasGui);
#endif
            app->world = nullptr;
            app->gui = nullptr;
            const double down = RealMs();
            const double from = RealMs();
            // Up, as CApp::OnInit does it: the world, its OnInit (which makes the screens and the Flagship), the
            // screens' texts in the game's language.
            WorldManager *world = (WorldManager *)std::calloc(1, worldBytes);
            if (!world)
            {
                Log("World: no memory for a new one; the game ends here");
                std::fflush(nullptr);
                std::abort();
            }
            world->constructor();
            app->world = world;
            world->OnInit();
            app->gui = world->CreateCommandGui();
            if (app->gui) app->gui->OnLanguageChange();
            if (app->gui) app->gui->choiceBox.fontSize = textSize;
            const double ms = RealMs() - from + down - started;
            g_worldsMs += ms;
            ++g_worldsMade;
            // (Each one in a development build's log; a player's log has the first few and then every hundredth.)
            if (g_worldsMade <= 3 || g_worldsMade % 100 == 0)
                Log("World: made anew before the load (%.1f ms, %.1f of them taking the old one down, %llu random numbers drawn in it, %+lld bytes of memory in use; %u so "
                    "far, %.0f ms)",
                    ms, down - started, (unsigned long long)(Random::Draws() - draws), (long long)Memory::InUseBytes() - (long long)inUse, g_worldsMade,
                    g_worldsMs);
        }

        // Two counters of FTL's own that no save holds, and that only a new FTL starts again:
        // - the side of the screen the next beam comes in from (BeamWeapon's constructor takes the four in turn, a
        //   static of its own). Where a beam starts decides when it reaches the ship, and with that which of the
        //   run's numbers its hits draw.
        // - the ids of the things in space (Globals::GetNextSpaceId: shots, drones, asteroids). A save holds ids
        //   given out before it (a weapon's last shot), and the ones given out after a Continue are compared with them.
        // A run after another in one game, a session after the game was closed (a playback is one game all through), or
        // a seek that loads a save found them standing otherwise than the recording's game had them. So they start
        // again: the beams' side with every seed and every Continue, the ids with every Continue (a new run holds
        // none from before, and the hangar's ship may have taken some), a recording's and its playback's alike.
        // (A recording of before 0.70 went on counting through a checkpoint's and the Main Menu's Continue: its
        // playback starts them again only where the recording's game was started again, Input's BeforeLoad.)
        void FreshCounters(bool load)
        {
            if (BeamWeapon_nextSide) *BeamWeapon_nextSide = 0;
            if (load && Globals_GetNextSpaceId_id) *Globals_GetNextSpaceId_id = 0;
        }

        void Counters(int &beamSide, int &spaceId)
        {
            beamSide = BeamWeapon_nextSide ? *BeamWeapon_nextSide : 0;
            spaceId = Globals_GetNextSpaceId_id ? *Globals_GetNextSpaceId_id : 0;
        }

        void SetCounters(int beamSide, int spaceId)
        {
            if (BeamWeapon_nextSide) *BeamWeapon_nextSide = beamSide;
            if (Globals_GetNextSpaceId_id) *Globals_GetNextSpaceId_id = spaceId;
        }
    }
}

// The world made anew before a load: right before FTL's own loop acts on the main menu's Continue (its choice 9, the
// only way into WorldManager::LoadGame), after everything of Rewind's that comes before it in the tick (a playback's
// Continue is one).
HOOK_METHOD_PRIORITY(CApp, OnLoop, 9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnLoop -> Begin (RewindCarryOver.cpp)\n")
    if (Rewind::Tick::Fixed() && menu.bOpen && menu.finalChoice == 9) Rewind::CarryOver::FreshWorld();
    super();
}

// The stores a run has shown are the screens' to delete (CommandGui::storeTrash: every store is made by
// CommandGui::CreateNewStore), and FTL deletes them where a run is left: its Main Menu and Hangar commands and its
// exit (CommandGui::OnCleanup). The store's tab of the store screens goes on pointing at the last one. Whatever walks
// the tabs after that calls into freed memory, and CommandGui::OnLanguageChange does (its last line, the store
// screens' SetPosition): plain FTL after the language is changed in the main menu's options, and here a demo left by
// a player whose language isn't the demo's, where the player's comes back (a game with no language set plays FTL's
// English texts, and a demo says "en": the game stopped as such a player left any demo that had been in a store since
// its last load). So the tab is emptied with the stores, as FTL empties it itself where the screens start over
// (CommandGui::Restart) and where the ship leaves a store's beacon: TabbedWindow::SetNewWindow with no window, which
// SetPosition and the rest skip.
HOOK_METHOD(CommandGui, OnCleanup, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> CommandGui::OnCleanup -> Begin (RewindCarryOver.cpp)\n")
    const bool store = !storeScreens.windows.empty() && storeScreens.windows[0] != nullptr;
    super();
    if (!store) return;
    storeScreens.SetNewWindow(nullptr, 0);
    Rewind::Log("World: the store screens let go of their store, which FTL's clean-up deleted");
}

// (A load that found the world of a run before, where it should have been made anew: the log says so.)
HOOK_METHOD_PRIORITY(WorldManager, LoadGame, -9500, (const std::string &fileName) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::LoadGame -> Begin (RewindCarryOver.cpp)\n")
    if (Rewind::Tick::Fixed() && (bStartedGame || playerShip) && !Rewind::Input::WorldCarried() && Rewind::Config("fresh_world") != "off")
        Rewind::Log("World: NOT made anew before this load: it goes on in the world of the run before");
    super(fileName);
}

// What a sector's map is made from, fingerprinted (rewind.cfg "map_trace on"): the event
// generator's texts in their order, used or not, its events used and its flags, the crew names given out, the
// background and planet on screen. A map made again must have been made from the same.
static uint32_t MapInputs()
{
    auto mix = [](uint32_t h, const std::string &text) {
        for (char c : text) h = (h ^ (uint8_t)c) * 16777619u;
        return (h ^ 0xffu) * 16777619u;
    };
    EventGenerator *events = G_->GetEventGenerator();
    WorldManager *world = G_->GetWorld();
    uint32_t h = 2166136261u;
    for (auto *lists : {&events->textLists, &events->usedTextLists})
    {
        std::vector<std::string> names;
        for (const auto &list : *lists) names.push_back(list.first);
        std::sort(names.begin(), names.end());
        for (const std::string &name : names)
        {
            h = mix(h, name);
            for (const EventText &text : lists->at(name)) h = mix(h, text.text.data + "|" + text.planet + "|" + text.back);
        }
    }
    std::vector<std::string> used;
    for (const auto &event : events->usedEvents) used.push_back(event.first);
    std::sort(used.begin(), used.end());
    for (const std::string &name : used) h = mix(h, name);
    h = mix(h, std::to_string(events->shiplessEvent) + "," + std::to_string(events->forceRandomIndex) + "," + std::to_string(events->shipsCreated));
    for (const std::string &name : G_->GetBlueprints()->currentNames) h = mix(h, name);
    char screen[64];
    std::snprintf(screen, sizeof(screen), "%p,%p", (void *)world->space.currentBack, (void *)world->space.currentPlanet.tex);
    return mix(h, screen);
}

// A sector's map is made from its seed, and made again from that seed by every load (StarMap::LoadGame: each of the
// recorder's checkpoints, Continue): the save holds the beacons' stores and ships, while the rest of their events come
// from what the making reads as it stands at that moment: the event generator (its texts' order, what it has used),
// the crew names given out (a new name avoids them) and the background and planet on screen (a beacon's avoid them).
// All of that grows with the run, and the numbers drawn follow it: a map made again would come out with other events
// at most beacons, a store the player had seen gone, an event already played offered again. So every map is made from
// those as start-up left them, the first time and every time it is made again, and a load gives back the map the
// player saw. (rewind.cfg "map_reset off" is the control: the recorder
// then logs the beacons a load changed.)
HOOK_METHOD_PRIORITY(StarMap, GenerateMap, -9000, (bool tutorial, bool seed) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::GenerateMap -> Begin (RewindCarryOver.cpp)\n")
    bool reset = Rewind::Config("map_reset") != "off";
    if (reset) Rewind::CarryOver::BeforeMap();
    bool trace = Rewind::Config("map_trace") == "on";
    uint32_t inputs = trace ? MapInputs() : 0;
    uint64_t draws = Rewind::Random::Draws();
    Location *current = super(tutorial, seed);
    if (trace)
    {
        Rewind::Log("CarryOver: sector %d's map made %s from inputs %08x with %llu numbers drawn", worldLevel + 1,
                    seed ? "again" : "new", inputs, (unsigned long long)(Rewind::Random::Draws() - draws));
    }
    if (reset) Rewind::CarryOver::AfterMap();
    Rewind::Ceiling::NoteMap(this, seed);
    return current;
}

#ifndef _WIN32
// FTL.amd64 (1.6.13) has StarMap::GenerateMap inlined into StarMap::LoadGame: a load makes its map again without
// passing through the hook above, from what the run left (a checkpoint's map came back with other events). There
// the making runs from its StarMap::DeleteMap (GenerateMap's first call, before it clears the event generator) up to
// the first number LoadGame reads from the save after it (FileHelper::readInteger: GenerateMap's last part, the quests
// put off to the next sector, reads none). The same reset goes around that part. (Its numbers drawn are counted from
// the last number LoadGame reads before it, where GenerateMap's inlined part begins with the seed and a draw before
// its DeleteMap: the same count as the hook above.)
namespace
{
    enum class LoadMap { None, Pending, Making };
    LoadMap g_loadMap = LoadMap::None;
    StarMap *g_loadStarMap = nullptr;
    bool g_loadReset = false, g_loadTrace = false;
    uint32_t g_loadInputs = 0;
    uint64_t g_loadDraws = 0;

    void EndLoadMap()
    {
        bool made = g_loadMap == LoadMap::Making;
        g_loadMap = LoadMap::None;
        if (!made) return;
        if (g_loadTrace)
        {
            Rewind::Log("CarryOver: sector %d's map made again from inputs %08x with %llu numbers drawn (in StarMap::LoadGame)",
                        g_loadStarMap->worldLevel + 1, g_loadInputs, (unsigned long long)(Rewind::Random::Draws() - g_loadDraws));
        }
        if (g_loadReset) Rewind::CarryOver::AfterMap();
        Rewind::Ceiling::NoteMap(g_loadStarMap, true);
    }
}

HOOK_METHOD_PRIORITY(StarMap, LoadGame, -9000, (int fh) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::LoadGame -> Begin (RewindCarryOver.cpp)\n")
    g_loadMap = LoadMap::Pending;
    g_loadStarMap = this;
    Location *current = super(fh);
    EndLoadMap();
    return current;
}

HOOK_METHOD_PRIORITY(StarMap, DeleteMap, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::DeleteMap -> Begin (RewindCarryOver.cpp)\n")
    if (g_loadMap == LoadMap::Pending && this == g_loadStarMap)
    {
        g_loadMap = LoadMap::Making;
        g_loadReset = Rewind::Config("map_reset") != "off";
        if (g_loadReset) Rewind::CarryOver::BeforeMap();
        g_loadTrace = Rewind::Config("map_trace") == "on";
        g_loadInputs = g_loadTrace ? MapInputs() : 0;
    }
    super();
}

HOOK_STATIC_PRIORITY(FileHelper, readInteger, -9000, (int file) -> int)
{
    LOG_HOOK("HOOK_STATIC_PRIORITY -> FileHelper::readInteger -> Begin (RewindCarryOver.cpp)\n")
    if (g_loadMap == LoadMap::Making) EndLoadMap();
    int value = super(file);
    if (g_loadMap == LoadMap::Pending) g_loadDraws = Rewind::Random::Draws();
    return value;
}
#endif
