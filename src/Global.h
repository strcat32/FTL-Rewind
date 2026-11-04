#pragma once

// FTL's definitions (base/: the hook runtime and FTL's structures and functions, generated from the function lists),
// and the way Rewind reaches the game's global objects: G_->GetWorld() and the like.
// The getters follow FTL: Hyperspace's Global class (src/Global.h), GPL-3.0-or-later.

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "zhl.h"
#include "FTLGame.h"

#include <cstdint>
#include <random>
#include <string>

class Global
{
public:
    static Global *GetInstance()
    {
        static Global instance;
        return &instance;
    }

    // The game's application object, from its CApp::OnInit (RewindBase.cpp).
    CApp *GetCApp() { return cApp; }
    void SetCApp(CApp *app) { cApp = app; }

    WorldManager *GetWorld() { return GetCApp()->world; }
    // A ship by its id (0: the player's, 1: the enemy's), or null; in the hangar, the ship being picked.
    ShipManager *GetShipManager(int shipId);
    ShipInfo *GetShipInfo(bool enemy = false)
    {
        return enemy ? *Global_ShipObject_ShipInfoList
                     : (ShipInfo *)((unsigned char *)*Global_ShipObject_ShipInfoList + sizeof(ShipInfo));
    }

    ResourceControl *GetResources() { return Global_ResourceControl_GlobalResources; }
    CFPS *GetCFPS() { return Global_CFPS_FPSControl; }
    BlueprintManager *GetBlueprints() { return Global_BlueprintManager_Blueprints; }
#ifndef FTL_1_6_22
    SoundControl *GetSoundControl() { return Global_SoundControl_Sounds; }
#else
    // (In 1.6.22, the sound backend FTL made at start-up; 1.6.9's and 1.6.14's SoundControl is one global. Rewind's SoundControl is its BASS backend, FTL's
    // default: with another, picked on FTL's command line, there's none.)
    SoundControl *GetSoundControl()
    {
        SoundControl *sound = *Global_SoundControl_Ref;
        return sound && *(void **)sound == Global_SoundControl_BASSVtable ? sound : nullptr;
    }
#endif
    MouseControl *GetMouseControl() { return Global_MouseControl_Mouse; }
    TextLibrary *GetTextLibrary() { return Global_Globals_Library; }
    CrewMemberFactory *GetCrewFactory() { return Global_CrewMemberFactory_Factory; }
    TutorialManager *GetTutorialManager() { return Global_TutorialManager_Tutorial; }
    EventGenerator *GetEventGenerator() { return Global_EventGenerator_Generator; }
    EventsParser *GetEventsParser() { return Global_EventsParser_Parser; }
    EventSystem *GetEventSystem() { return Global_EventSystem_EventManager; }
    AnimationControl *GetAnimationControl() { return Global_AnimationControl_Animations; }
    AchievementTracker *GetAchievementTracker() { return Global_AchievementTracker_Tracker; }
    ScoreKeeper *GetScoreKeeper() { return Global_ScoreKeeper_Keeper; }
    SettingValues *GetSettings() { return Global_Settings_Settings; }

    // The run's seed (RewindSeeds.cpp): the one typed into the hangar's seed box (custom), or one drawn for the run
    // from seededRng, which Rewind's random numbers seed (RewindRandom.cpp).
    static unsigned int currentSeed;
    static bool isCustomSeed;
    static std::mt19937 seededRng;
    // A run started with a typed seed (it unlocks nothing and earns no achievements).
    static bool IsSeededRun() { return isCustomSeed && GetInstance()->GetWorld()->bStartedGame; }

private:
    CApp *cApp = nullptr;
};

#define G_ (Global::GetInstance())
