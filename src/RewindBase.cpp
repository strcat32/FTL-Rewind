#include "Global.h"
#include "Rewind.h"

#include <cstddef>
#include <cstdio>

// FTL: Rewind's base: the module's entry point, the game's application object for G_, and the fixes Rewind makes to
// FTL 1.6.9 on purpose (a hang or a crash; runs in one process kept apart). Each fix is, or has a part of, one from
// FTL: Hyperspace (commit 1b05a07a), GPL-3.0-or-later; the file it comes from is named with it.

unsigned int Global::currentSeed = 0;
bool Global::isCustomSeed = false;
std::mt19937 Global::seededRng;

ShipManager *Global::GetShipManager(int shipId)
{
    // (Hyperspace's Global::GetShipManager.)
    if (GetCApp()->menu.shipBuilder.bOpen) return shipId == 1 ? nullptr : GetCApp()->menu.shipBuilder.currentShip;
    CompleteShip *playerShip = GetWorld()->playerShip;
    if (!playerShip) return nullptr;
    if (shipId == 1) return playerShip->enemyShip ? playerShip->enemyShip->shipManager : nullptr;
    return playerShip->shipManager;
}

#ifdef _WIN32
// This copy's start, for the FTL build it is for (src/Start.cpp's DllMain calls the one for the game that runs).
void RewindAttach(bool withTheGame)
{
    Rewind::Memory::LoadedWithTheGame(withTheGame);
    // The hook runtime: it finds FTL's functions by their signatures and puts every hook in place. A signature it
    // can't find stops the game with a message box.
    // (A game that verifies a demo leaves the game folder's zhl.log to the player's game.)
    if (!Rewind::Verify::CommandLine())
    {
        std::remove("zhl.log.bak");
        std::rename("zhl.log", "zhl.log.bak");
        ZHL::SetLogPath("zhl.log");
    }
    ZHL::Init();
    Rewind::OwnInstanceLock();
    Rewind::NoControllers();
    Rewind::SharedSaves();
    Rewind::DevAppData();
    Rewind::Verify::InstallWindow();
}
#endif

// Outermost (the lowest priority runs first), so every other hook has it.
HOOK_METHOD_PRIORITY(CApp, OnInit, -10000, () -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CApp::OnInit -> Begin (RewindBase.cpp)\n")
    G_->SetCApp(this);
    // FTL keeps its CApp on sil_main's stack, outside the snapshots. MainMenu::Open builds the options screens again,
    // freeing their strings and lists: after a restore to before a visit to the menu (a Continue in the demo) those
    // were the arena's of a later time, free there or another's (on Linux a crash leaving the demo; on Windows the
    // frees had landed silently). The menu and the language chooser (one stretch) and the last language
    // go into the snapshots, the window's state (sizes, focus, the frame buffer) not.
    // (With the pointers to the world and the screens before them: they are made anew before every load,
    // CarryOver::FreshWorld, and a restore must bring back the ones its memory holds.)
    Rewind::Memory::AddGameRange(&gui, offsetof(CApp, screen_x) - offsetof(CApp, gui), "CApp's world and screens, main menu and language chooser");
    Rewind::Memory::AddGameRange(&lastLanguage, sizeof(lastLanguage), "CApp's last language");
    return super();
}

// Loading a saved run: no game time passes while it loads (Hyperspace's Global.cpp), so a checkpoint loads the same
// run every time.
HOOK_METHOD(WorldManager, LoadGame, (const std::string &file) -> void)
{
    LOG_HOOK("HOOK_METHOD -> WorldManager::LoadGame -> Begin (RewindBase.cpp)\n")
    CFPS *fps = G_->GetCFPS();
    float speed = fps->SpeedFactor;
    fps->SpeedFactor = 0.f;
    super(file);
    fps->SpeedFactor = speed;
}

// A new run starts outside a secret sector and with the rebels' fleet at its normal pace: FTL keeps both from the run
// before in the same session (an event's fleet delay, say). (Hyperspace's CustomEvents.cpp.)
HOOK_METHOD(StarMap, NewGame, (bool tutorial) -> Location *)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::NewGame -> Begin (RewindBase.cpp)\n")
    bSecretSector = false;
    pursuitDelay = 0;
    return super(tutorial);
}

// A loaded run's map starts as it does in a game just started: what the save doesn't hold is not kept from the run
// before in the same session. FTL kept it: the sector choice (the map then looks for a sector under the mouse, not a
// beacon), the map's "wait" for fuel still running (the map can't close then, and takes no beacon under the mouse),
// "out of fuel", the beacon under the mouse and the one picked, a jump about to start, the map open. For Rewind a load
// is a checkpoint, which every seek and every playback loads from wherever it was: what it kept made the same
// checkpoint play differently (a seek from where the demo's player was choosing a sector: the demo's next beacon click
// did nothing). The boss's path turned back (reversedPath) is Hyperspace's fix (StarMap.cpp): a load that turns it
// back again turned it the wrong way.
HOOK_METHOD(StarMap, LoadGame, (int fh) -> Location *)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::LoadGame -> Begin (RewindBase.cpp)\n")
    if (waiting.running || outOfFuel || bOpen || readyToTravel || bChoosingNewSector || reversedPath)
        Rewind::Log("Map: the run before left it%s%s%s%s%s%s; the loaded run starts without", waiting.running ? " waiting" : "",
                    outOfFuel ? " out of fuel" : "", bOpen ? " open" : "", readyToTravel ? " jumping" : "",
                    bChoosingNewSector ? " choosing a sector" : "", reversedPath ? " with the boss's path turned back" : "");
    waiting.Stop(false);
    outOfFuel = false;
    bOpen = false;
    hoverLoc = nullptr;
    potentialLoc = nullptr;
    temp_path.clear();
    readyToTravel = false;
    bChoosingNewSector = false;
    potentialSectorChoice = -1;
    finalSectorChoice = -1;
    reversedPath = false;
    return super(fh);
}

// An artillery shot being aimed or fired as the ship jumps is gone after the jump (it could crash the game, or fire at
// the next ship). (Hyperspace's ArtillerySystem.cpp.)
HOOK_METHOD(ArtillerySystem, Jump, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> ArtillerySystem::Jump -> Begin (RewindBase.cpp)\n")
    super();
    projectileFactory->ClearAiming();
    projectileFactory->ClearProjectiles();
}

// The controls screen's buttons are made again each time it is set up (each time the main menu opens), not added to
// the ones from before: FTL keeps adding them, and the lists grow. (Hyperspace's CustomHotkeys.cpp.) For Rewind it is
// a crash: the main menu lives in FTL's application object, on the stack and outside snapshots, while the lists'
// contents are in the arena. A list that grew in a demo's playback (its run went to the main menu) has moved, and a
// keyframe from before leaves it pointing at memory the arena took back.
HOOK_METHOD(ControlsScreen, OnInit, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> ControlsScreen::OnInit -> Begin (RewindBase.cpp)\n")
    for (auto &page : buttons) page.clear();
    super();
}
