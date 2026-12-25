#include "RewindSeeds.h"
#include "Rewind.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <zlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

// Seeded runs, from FTL: Hyperspace (src/game/Gameplay/World/Seeds.cpp and the seed boxes of
// src/game/UserInterface/CustomShipSelect.cpp, commit 1b05a07a), GPL-3.0-or-later. A run has a seed: typed
// into the hangar's seed box, or drawn for it. Every sector's map comes from the run's seed and the sectors taken
// before it, and every store from its beacon, so two runs on one seed meet the same sectors and stores (cycle codes and
// rankings compare such runs).
//
// Changed for FTL: Rewind:
// - Only what vanilla FTL's own content uses: no Lua, no custom events or quests (their seeds are gone).
// - The run's seeds are saved after the end of FTL's own save data (a trailer), not inside StarMap's part, so a
//   continue.sav stays one vanilla FTL reads as its own; one without it (vanilla's) continues with a fresh seed.
// - The hangar's seed box is drawn by Rewind (vanilla's images have no place for it): a field under the START box.
// - The seed for a run without a typed one comes from Rewind's random numbers (RewindRandom.cpp seeds seededRng).
// - The seed box is edited as a text field is: a key held down repeats (FTL's platform layer sends a held key once),
//   Ctrl+V pastes the clipboard's digits, Ctrl+C copies the seed, Ctrl+X cuts it, and after Ctrl+A the next digit or
//   Backspace replaces all of it.

TextInput *SeedInputBox::seedInput = nullptr;
Pointf SeedInputBox::drawLocation;
float SeedInputBox::width = 158.f;
float SeedInputBox::height = 21.f;
bool SeedInputBox::firstClick = true;
bool SeedInputBox::seedsEnabled = true;
std::string SeedInputBox::prompt;
bool SeedInputBox::seedsAllowUnlocks = false;
bool SeedInputBox::seedsAllowAchievements = false;

SeededRng worldRng(0);
SeededRng secretRng(0);

namespace
{
    unsigned int g_bossFleetSeed = 0;
    bool g_loadingMap = false;
    bool g_startingNewGame = false;
    bool g_starMapSaved = false;

    // The seed box's editing: the key held down in it (repeated from real time while the hangar runs), Ctrl as the
    // keys left it, and whether all of the seed is selected (Ctrl+A).
    const double REPEAT_AFTER_MS = 400.0, REPEAT_EVERY_MS = 33.0;
    int g_heldKey = 0;
    double g_heldNext = 0.0;
    bool g_ctrl = false;
    bool g_all = false;

    bool SeedActive() { return SeedInputBox::seedInput && SeedInputBox::seedInput->bActive; }

    // The box's text set, the caret at its end (FTL's SetText leaves the caret where it was: past the end of a
    // shorter text, where the next character typed would be written outside it).
    void SetSeedText(const std::string &text)
    {
        TextInput *box = SeedInputBox::seedInput;
        box->SetText(text);
        box->pos = box->lastPos = (int)text.size();
    }

    // A digit typed: at most 4294967295. With all of the seed selected, in its place.
    void SeedDigit(int ch)
    {
        TextInput *box = SeedInputBox::seedInput;
        if (ch >= '0' && ch <= '9')
        {
            if (g_all) SetSeedText("");
            g_all = false;
            box->OnTextInput(ch);
        }
        std::string text = box->GetText();
        if (!text.empty() && strtoull(text.c_str(), nullptr, 10) > 4294967295ULL) SetSeedText("4294967295");
    }

    // FTL's editing events (Backspace, Delete, the arrows, Enter...). With all of the seed selected, Backspace and
    // Delete empty the box; anything else lets the selection go.
    void SeedEvent(CEvent::TextEvent te)
    {
        TextInput *box = SeedInputBox::seedInput;
        bool all = g_all;
        g_all = false;
        if (all && (te == CEvent::TEXT_BACKSPACE || te == CEvent::TEXT_DELETE || te == CEvent::TEXT_CLEAR))
        {
            SetSeedText("");
            return;
        }
        box->OnTextEvent(te);
        if (!box->bActive && box->GetText().empty())
        {
            box->prompt = SeedInputBox::prompt;
            SeedInputBox::firstClick = true;
        }
    }

    // What a held key does again: a digit (the keypad's too), or an editing event (-1: nothing).
    int HeldDigit(int key) { return key >= '0' && key <= '9' ? key : key >= 256 && key <= 265 ? '0' + key - 256 : 0; }
    int HeldEvent(int key)
    {
        return key == 8 ? CEvent::TEXT_BACKSPACE : key == 127 ? CEvent::TEXT_DELETE : key == 276 ? CEvent::TEXT_LEFT
               : key == 275 ? CEvent::TEXT_RIGHT : -1;
    }

    void SeedRepeat()
    {
        if (!g_heldKey) return;
        if (!SeedActive())
        {
            g_heldKey = 0;
            return;
        }
        double now = Rewind::RealMs();
        for (int i = 0; i < 8 && now >= g_heldNext; ++i)
        {
            if (int digit = HeldDigit(g_heldKey)) SeedDigit(digit);
            else SeedEvent((CEvent::TextEvent)HeldEvent(g_heldKey));
            g_heldNext += REPEAT_EVERY_MS;
            if (!SeedActive()) break;
        }
        if (now >= g_heldNext) g_heldNext = now + REPEAT_EVERY_MS;
    }

    // FTL's text in its current language (Rewind's own: English).
    std::string Text(const std::string &name)
    {
        TextLibrary *library = G_->GetTextLibrary();
        return library->GetText(name, library->currentLanguage);
    }

    // The trailer after FTL's own save data: the run's seeds (and how often their engines were drawn from), then its
    // length and a mark, so it is found from the end of the file.
    const char TRAILER_MARK[4] = {'R', 'W', 'S', 'D'};
    const uint32_t TRAILER_VERSION = 1;
    struct Trailer
    {
        uint32_t version, currentSeed, isCustomSeed, worldSeed, worldCount, secretSeed, secretCount, bossFleetSeed;
    };

    void AppendTrailer(const std::string &path)
    {
        Trailer t;
        t.version = TRAILER_VERSION;
        t.currentSeed = Global::currentSeed;
        t.isCustomSeed = Global::isCustomSeed ? 1 : 0;
        t.worldSeed = worldRng.seed;
        t.worldCount = (uint32_t)worldRng.counter;
        t.secretSeed = secretRng.seed;
        t.secretCount = (uint32_t)secretRng.counter;
        t.bossFleetSeed = g_bossFleetSeed;
        FILE *f = fopen(path.c_str(), "ab");
        if (!f)
        {
            Rewind::Log("Seeds: could NOT add the run's seeds to %s", path.c_str());
            return;
        }
        const uint32_t length = (uint32_t)sizeof(t);
        // (Before it, what FTL's save leaves out (RewindUnsaved.cpp) and the quests' dice (RewindQuests.cpp): each a block
        // with its size and mark, which a reader of the seeds, from the end, passes by.)
        if (Rewind::Input::UnsavedBlock())
        {
            const std::string unsaved = Rewind::Unsaved::Block();
            if (!unsaved.empty()) fwrite(unsaved.data(), 1, unsaved.size(), f);
        }
        if (Rewind::Input::QuestBlock())
        {
            WorldManager *world = G_->GetWorld();
            const std::string quests = Rewind::Quests::Block(world && world->commandGui ? world->commandGui->starMap : nullptr);
            if (!quests.empty()) fwrite(quests.data(), 1, quests.size(), f);
        }
        fwrite(&t, sizeof(t), 1, f);
        fwrite(&length, sizeof(length), 1, f);
        fwrite(TRAILER_MARK, sizeof(TRAILER_MARK), 1, f);
        fclose(f);
    }

    bool ReadTrailer(const std::string &path, Trailer &t)
    {
        FILE *f = fopen(path.c_str(), "rb");
        if (!f) return false;
        bool ok = false;
        char mark[4];
        uint32_t length = 0;
        const long tail = (long)(sizeof(length) + sizeof(mark));
        if (fseek(f, -tail, SEEK_END) == 0 && fread(&length, sizeof(length), 1, f) == 1 &&
            fread(mark, sizeof(mark), 1, f) == 1 && memcmp(mark, TRAILER_MARK, sizeof(mark)) == 0 &&
            length == sizeof(t) && fseek(f, -(tail + (long)sizeof(t)), SEEK_END) == 0 && fread(&t, sizeof(t), 1, f) == 1 &&
            t.version == TRAILER_VERSION)
        {
            ok = true;
        }
        fclose(f);
        return ok;
    }
}

unsigned int SeededRandom32() { return Global::seededRng(); }

namespace Rewind
{
    namespace Seeds
    {
        bool IsRewinds(const std::string &save)
        {
            Trailer t;
            return ReadTrailer(save, t);
        }

        // A key while the hangar's seed box has the keyboard (Input::Allow's, outside demos): true when the box took
        // it (the clipboard's keys and Ctrl+A). A key that edits is held from now on: it repeats until its release.
        bool Key(int key, bool down)
        {
            if (key == 305 || key == 306) g_ctrl = down;
            if (!SeedActive())
            {
                g_heldKey = 0;
                return false;
            }
            if (!down)
            {
                if (key == g_heldKey) g_heldKey = 0;
                return false;
            }
            if (key >= 300 && key <= 313) return false;   // (Shift, Ctrl, Alt: they hold nothing up)
            bool ctrl = g_ctrl;
#ifdef _WIN32
            ctrl = ctrl || (GetKeyState(VK_CONTROL) & 0x8000);
            if (GetKeyState(VK_MENU) & 0x8000) ctrl = false;   // (AltGr is Ctrl and Alt: no clipboard key)
#endif
            g_heldKey = 0;
            TextInput *box = SeedInputBox::seedInput;
            if (ctrl && (key == 'v' || key == 'c' || key == 'x' || key == 'a'))
            {
                if (key == 'a') g_all = !box->GetText().empty();
                if (key == 'c' || key == 'x') Windows::SetClipboardText(box->GetText());
                if (key == 'x')
                {
                    SetSeedText("");
                    g_all = false;
                }
                if (key == 'v')
                {
                    std::string pasted = Windows::ClipboardText();
                    for (char c : pasted)
                    {
                        if (c >= '0' && c <= '9') SeedDigit(c);
                    }
                    Log("Seeds: pasted into the seed box: \"%s\" now", box->GetText().c_str());
                    g_heldKey = key;   // (a held Ctrl+V pastes again, as in any field)
                    g_heldNext = RealMs() + REPEAT_AFTER_MS;
                    return true;
                }
                return true;
            }
            if (HeldDigit(key) || HeldEvent(key) >= 0)
            {
                g_heldKey = key;
                g_heldNext = RealMs() + REPEAT_AFTER_MS;
            }
            return false;
        }

        void LostFocus()
        {
            g_heldKey = 0;
            g_ctrl = false;
        }

        Location *PreviewSector(StarMap *map, int index)
        {
            if (!map || index < 0 || index >= (int)map->sectors.size() || !map->sectors[index]) return nullptr;
            Sector *target = map->sectors[index];
            const int level = target->level;
            // The world's seed engine as the sector choices from here to the sector's column leave it (one draw for
            // each, AdvanceWorldLevel's; a secret sector on the way to a sector already behind isn't counted), less
            // the one AdvanceWorldLevel draws below.
            const int draws = std::max(0, worldRng.counter + (level - map->worldLevel));
            worldRng.reset(worldRng.seed);
            for (int i = 0; i + 1 < draws; ++i) worldRng();
            // (FTL's own steps: StarMap::OnLoop at a sector's choice, then WorldManager::CheckForNewLocation's map. The
            // beacons there were are set aside, not deleted: the game's other parts may still point at them.)
            std::vector<Location *> before;
            before.swap(map->locations);
            map->bSecretSector = false;
            map->SelectNewSector(index);
            if (level > 0)
            {
                map->worldLevel = level - 1;
                map->AdvanceWorldLevel();
            }
            else
            {
                map->worldLevel = 0;
                g_startingNewGame = true;   // (the first sector's map is the run's seed's: StarMap::GenerateMap below)
            }
            Location *start = map->GenerateMap(false, false);
            g_startingNewGame = false;
            if (start) map->currentLoc = start;
            map->bChoosingNewSector = false;
            map->readyToTravel = false;
            map->potentialLoc = nullptr;
            map->hoverLoc = nullptr;
            map->potentialSectorChoice = -1;
            map->finalSectorChoice = -1;
            Log("Seeds: sector %d previewed (%s): seed %d, world level %d, %u beacons", level + 1,
                target->description.name.GetText().c_str(), map->currentSectorSeed, map->worldLevel, (unsigned)map->locations.size());
            return start;
        }
    }
}

// A store's stock from its beacon's place and the sector's seed.
HOOK_METHOD_PRIORITY(Store, OnInit, -900, (ShipManager *shopper, Equipment *equip, int worldLevel) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> Store::OnInit -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsEnabled) return super(shopper, equip, worldLevel);
    Location *storeLoc = G_->GetWorld()->starMap.currentLoc;
    int a = storeLoc->loc.x;
    int b = storeLoc->loc.y;
    int storeSeed = ((a + b) * (a + b + 1)) / 2 + b;
    srand(storeSeed ^ G_->GetWorld()->starMap.currentSectorSeed);
    super(shopper, equip, worldLevel);
}

// The hangar's seed box.
HOOK_METHOD(ShipBuilder, constructor, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::constructor -> Begin (RewindSeeds.cpp)\n")
    super();
    SeedInputBox::seedInput = new TextInput(10, TextInput::AllowedCharType::ALLOW_ANY, "");
    SeedInputBox::drawLocation = Pointf(1079.f, 94.f);
    SeedInputBox::seedInput->bActive = false;
}

HOOK_METHOD(ShipBuilder, Open, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::Open -> Begin (RewindSeeds.cpp)\n")
    super();
    SeedInputBox::firstClick = true;
    g_all = false;
    g_heldKey = 0;
    SeedInputBox::prompt = Text("rewind_seed_prompt");
    SetSeedText("");
    SeedInputBox::seedInput->prompt = SeedInputBox::prompt;
}

// Digits only, at most 4294967295.
HOOK_METHOD(CApp, OnTextInput, (int charCode) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CApp::OnTextInput -> Begin (RewindSeeds.cpp)\n")
    if (SeedInputBox::seedInput && SeedInputBox::seedInput->bActive)
    {
        SeedDigit(charCode);
        return;
    }
    super(charCode);
}

HOOK_METHOD(CApp, OnTextEvent, (CEvent::TextEvent te) -> void)
{
    LOG_HOOK("HOOK_METHOD -> CApp::OnTextEvent -> Begin (RewindSeeds.cpp)\n")
    if (SeedInputBox::seedInput && SeedInputBox::seedInput->bActive)
    {
        SeedEvent(te);
        return;
    }
    super(te);
}

HOOK_METHOD(ShipBuilder, OnKeyDown, (SDLKey key) -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::OnKeyDown -> Begin (RewindSeeds.cpp)\n")
    if (SeedInputBox::seedInput && SeedInputBox::seedInput->GetActive()) return;
    super(key);
}

HOOK_METHOD(ShipBuilder, OnLoop, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::OnLoop -> Begin (RewindSeeds.cpp)\n")
    super();
    if (SeedInputBox::seedInput && !bRenaming) SeedInputBox::seedInput->OnLoop();
    SeedRepeat();
    G_->GetMouseControl()->bHideMouse = bRenaming || SeedInputBox::seedInput->GetActive();
    Rewind::Cycle::HangarTick();
}

HOOK_METHOD(ShipBuilder, MouseMove, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::MouseMove -> Begin (RewindSeeds.cpp)\n")
    if (SeedInputBox::seedInput->GetActive()) return;
    super(x, y);
}

HOOK_METHOD(ShipBuilder, MouseClick, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::MouseClick -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsEnabled) return super(x, y);
    g_all = false;
    g_heldKey = 0;
    if (SeedInputBox::seedInput && !bRenaming)
    {
        const Pointf &at = SeedInputBox::drawLocation;
        if (x > at.x && x < at.x + SeedInputBox::width && y > at.y && y < at.y + SeedInputBox::height)
        {
            if (SeedInputBox::firstClick)
            {
                SeedInputBox::seedInput->prompt = "";
                SeedInputBox::firstClick = false;
            }
            SeedInputBox::seedInput->Start();
        }
        else
        {
            SeedInputBox::seedInput->Stop();
        }
    }
    if (SeedInputBox::seedInput->GetActive()) return;
    if (SeedInputBox::seedInput->GetText().empty())
    {
        SeedInputBox::seedInput->prompt = SeedInputBox::prompt;
        SeedInputBox::firstClick = true;
    }
    super(x, y);
}

// Drawn over the hangar: a field under the START box, its prompt or the seed typed in, and under it, with a seed,
// that the run unlocks nothing.
HOOK_METHOD(ShipBuilder, OnRender, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> ShipBuilder::OnRender -> Begin (RewindSeeds.cpp)\n")
    super();
    if (!SeedInputBox::seedInput || !SeedInputBox::seedsEnabled) return;
    const Pointf &at = SeedInputBox::drawLocation;
    Rewind::Style::Field(at.x, at.y, SeedInputBox::width, SeedInputBox::height, SeedInputBox::seedInput->GetActive());
    std::string typed = SeedInputBox::seedInput->GetText();
    if (g_all && !typed.empty() && SeedInputBox::seedInput->GetActive())
    {
        // (All of it selected, Ctrl+A.)
        CSurface::GL_DrawRect(at.x + 4.f, at.y + 3.f, SeedInputBox::width - 8.f, SeedInputBox::height - 6.f, GL_Color(0.25f, 0.55f, 0.9f, 0.55f));
        CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
    }
    SeedInputBox::seedInput->OnRender(typed.empty() ? 12 : 0,
                                      Point((int)(at.x + SeedInputBox::width / 2.f), (int)at.y + (typed.empty() ? 3 : 5)));
    if (!typed.empty() && !SeedInputBox::seedsAllowUnlocks)
    {
        CSurface::GL_SetColor(GL_Color(1.f, 0.5f, 0.4f, 1.f));
        freetype::easy_printCenter(12, at.x + SeedInputBox::width / 2.f, at.y + SeedInputBox::height + 4.f,
                                   Text("rewind_unlocks_disabled"));
    }
}

// A typed seed's run unlocks no ships and earns no achievements.
HOOK_METHOD(AchievementTracker, SetAchievement, (const std::string &ach, bool noPopup, bool sendToServer) -> void)
{
    LOG_HOOK("HOOK_METHOD -> AchievementTracker::SetAchievement -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsAllowAchievements && Global::IsSeededRun()) return;
    // (A watched demo earns none, and shows none: which ones the watching player has is no part of the demo.)
    if (Rewind::Input::GetMode() == Rewind::Input::Mode::Play && !Rewind::Input::TakenOver()) return;
    super(ach, noPopup, sendToServer);
}

HOOK_METHOD(ScoreKeeper, UnlockShip, (int shipId, int shipType, bool save, bool hidePopup) -> void)
{
    LOG_HOOK("HOOK_METHOD -> ScoreKeeper::UnlockShip -> Begin (RewindSeeds.cpp)\n")
    Rewind::Input::UnlockAsked(shipId, shipType);   // (FTL adds its line to the event's text after this, unlocked or not)
    if (!SeedInputBox::seedsAllowUnlocks && Global::IsSeededRun()) return;
    Rewind::Input::NoteUnlock(shipId, shipType);   // (a playback learns where its run unlocks a ship)
    super(shipId, shipType, save, hidePopup);
}

// Saving and loading a run: the seeds in the trailer.
HOOK_METHOD(StarMap, SaveGame, (int file) -> void)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::SaveGame -> Begin (RewindSeeds.cpp)\n")
    g_starMapSaved = true;
    super(file);
}

HOOK_METHOD(WorldManager, SaveGame, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> WorldManager::SaveGame -> Begin (RewindSeeds.cpp)\n")
    g_starMapSaved = false;
    super();
    // (FTL closed the file; with no run to save, it wrote none.)
    if (g_starMapSaved) AppendTrailer(FileHelper::getSaveFile());
    // (The player's own save, not a playback's: the rules it was saved under.)
    if (g_starMapSaved && Rewind::Input::GetMode() != Rewind::Input::Mode::Play) Rewind::Data::RunSaved();
    g_starMapSaved = false;
}

HOOK_METHOD_PRIORITY(WorldManager, LoadGame, -100, (const std::string &fileName) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WorldManager::LoadGame -> Begin (RewindSeeds.cpp)\n")
    Trailer t;
    const bool trailer = ReadTrailer(fileName, t);
    // (The quests' dice, before the trailer: a load of Rewind's own makes the quests' events again from them.)
    Rewind::Quests::BeforeLoad(fileName, trailer, Rewind::Input::OwnLoad());
    Rewind::Unsaved::BeforeLoad(fileName, trailer, Rewind::Input::KeepsUnsaved());
    if (trailer)
    {
        Global::currentSeed = t.currentSeed;
        Global::isCustomSeed = t.isCustomSeed != 0;
        worldRng.Restore(t.worldSeed, (int)t.worldCount);
        secretRng.Restore(t.secretSeed, (int)t.secretCount);
        g_bossFleetSeed = t.bossFleetSeed;
    }
    else
    {
        // Vanilla FTL's save: the sectors still to come get a seed of their own.
        unsigned int seed = SeededRandom32();
        Global::currentSeed = seed;
        Global::isCustomSeed = false;
        worldRng.reset(seed);
        secretRng.reset(seed);
        g_bossFleetSeed = (seed ^ 0x46157fab) & 0x7fffffff;
        Rewind::Log("Seeds: %s has none of Rewind's seeds (vanilla FTL's save): the run goes on with seed %u",
                    fileName.c_str(), seed);
    }
    super(fileName);
    Rewind::Unsaved::AfterLoad();
}

HOOK_METHOD(StarMap, LoadGame, (int fh) -> Location *)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::LoadGame -> Begin (RewindSeeds.cpp)\n")
    g_loadingMap = true;
    Location *ret = super(fh);
    g_loadingMap = false;
    return ret;
}

// A new run: its seed, typed into the hangar's box or drawn.
HOOK_METHOD_PRIORITY(StarMap, NewGame, -500, (bool tutorial) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::NewGame -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsEnabled) return super(tutorial);
    std::string typed = SeedInputBox::seedInput ? SeedInputBox::seedInput->GetText() : std::string();
    bool customSeed = !(typed.empty() || tutorial);
    unsigned int seed = customSeed ? (unsigned int)strtoul(typed.c_str(), nullptr, 10) : SeededRandom32();
    worldRng.reset(seed);
    secretRng.reset(seed);
    Global::currentSeed = seed;
    Global::isCustomSeed = customSeed;
    g_bossFleetSeed = 0;
    g_startingNewGame = true;
    Location *ret = super(tutorial);
    g_startingNewGame = false;
    return ret;
}

HOOK_METHOD(StarMap, AdvanceWorldLevel, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::AdvanceWorldLevel -> Begin (RewindSeeds.cpp)\n")
    super();
    worldRng();
    if (SeedInputBox::seedsEnabled && bSecretSector) srandom32(currentSectorSeed & 0x7fffffff);
}

// A sector's map: from the run's seed in the first sector; from the world's seed engine and the sector's place on the
// sector map after it; a secret sector from its own engine and its name.
HOOK_METHOD(StarMap, GenerateMap, (bool tutorial, bool seed) -> Location *)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::GenerateMap -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsEnabled) return super(tutorial, seed);
    if (g_startingNewGame)
    {
        currentSectorSeed = Global::currentSeed;
        g_startingNewGame = false;
    }
    else if (!seed)
    {
        if (bSecretSector)
        {
            // (CRC-32 as boost::crc_32_type has it: zlib's.)
            const std::string &name = currentSector->description.name.data;
            currentSectorSeed = secretRng() ^ (unsigned int)crc32(0L, (const Bytef *)name.data(), (uInt)name.size());
        }
        else
        {
            currentSectorSeed = worldRng.current + currentSector->location.y;
            secretRng.reset(currentSectorSeed);
        }
    }
    return super(tutorial, true);
}

HOOK_METHOD_PRIORITY(StarMap, GenerateMap, 1000, (bool tutorial, bool seed) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::GenerateMap -> Begin (RewindSeeds.cpp, the fleet's seed)\n")
    if (!g_loadingMap) g_bossFleetSeed = (currentSectorSeed ^ 0x46157fab) & 0x7fffffff;
    return super(tutorial, seed);
}

HOOK_METHOD(StarMap, GenerateSectorMap, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::GenerateSectorMap -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsEnabled) return super();
    sectorMapSeed = Global::currentSeed;
    srandom32(sectorMapSeed);
    super();
}

// The flagship's fleet moves on its own seed.
HOOK_METHOD(StarMap, UpdateBoss, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> StarMap::UpdateBoss -> Begin (RewindSeeds.cpp)\n")
    if (!SeedInputBox::seedsEnabled) return super();
    unsigned int saveSeed = random32();
    srandom32(g_bossFleetSeed);
    super();
    g_bossFleetSeed = random32();
    srandom32(saveSeed);
}

// The run's seed in the pause menu's status (under its other boxes) and on the game over screen, in vanilla's info box
// (optionsUI/info_difficulty.png, stretched).
namespace
{
    void RenderSeedBox(float x, float y)
    {
        static GL_Texture *box = nullptr;
        if (!box) box = G_->GetResources()->GetImageId("optionsUI/info_difficulty.png");
        if (box) CSurface::GL_BlitPixelImageWide(box, x, y, 162, 72, 1.f, GL_Color(1.f, 1.f, 1.f, 1.f), false);
        CSurface::GL_SetColor(GL_Color(235.f / 255.f, 245.f / 255.f, 229.f / 255.f, 1.f));   // (on the dark band)
        freetype::easy_printCenter(13, x + 81.f, y + 16.f, Text("rewind_status_seed"));
        CSurface::GL_SetColor(GL_Color(25.f / 255.f, 49.f / 255.f, 51.f / 255.f, 1.f));      // (FTL's dark letters)
        char buf[12];
        snprintf(buf, sizeof(buf), "%u", Global::currentSeed);
        freetype::easy_printCenter(62, x + 81.f, y + 40.f, buf);
    }
}

HOOK_METHOD_PRIORITY(MenuScreen, OnRender, 1000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MenuScreen::OnRender -> Begin (RewindSeeds.cpp)\n")
    super();
    if (!SeedInputBox::seedsEnabled || bShowControls || G_->GetTutorialManager()->Running() || confirmDialog.bOpen) return;
    RenderSeedBox(statusPosition.x + 66.f, statusPosition.y + 205.f);
}

HOOK_METHOD(GameOver, OnRender, () -> void)
{
    LOG_HOOK("HOOK_METHOD -> GameOver::OnRender -> Begin (RewindSeeds.cpp)\n")
    if (SeedInputBox::seedsEnabled)
    {
        if (bShowStats) CSurface::GL_SetColorTint(GL_Color(0.5f, 0.5f, 0.5f, 1.f));
        RenderSeedBox(640.f - 81.f, 524.f);
        if (bShowStats) CSurface::GL_RemoveColorTint();
    }
    super();
}
