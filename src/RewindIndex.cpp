#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

// What a demo's time line and log show, worked out from the game's state after every tick of a recording (and of a
// playback, which keeps it to itself: the same work, so the game's memory is used the same way in both).
// - Markers (INDX): sectors, beacons, dives (rebel-controlled beacons), fights, stores, event boxes, pauses, sessions,
//   the outcome, the speedrun timer.
// - The annotation log (LOGS): event choices, what was bought and sold, gained and lost (weapons, drones, augments,
//   cargo, crew), and upgrades.
// - The run's summary in META (summary=1), for the demo server, which then needn't read the rest of a demo: the
//   counts, sector times, upgrades and items worked out from the markers and the log as the server works them out
//   from INDX and LOGS; each sector's name, scrap, what the scrap went on and the hull, the flagship's phase and how a
//   lost run ended, seen as the run goes; FTL's own counters and the ship as the run's last tick left it.
// Only reading: nothing here changes the game.
namespace Rewind
{
    namespace Index
    {
        // The run's timer starts when the player takes Continue in the run's first box (the mission briefing, at the
        // first beacon): the time in the hangar doesn't count. It stops when the flagship starts breaking apart.
        // (DIED, DISMISSED, CLONED: the crew's, since 0.55. Before, a crew member gone was LOST whatever took it, and
        // one back from the clone bay, or from boarding the enemy's ship, GAINED.)
        enum Log { CHOICE, BOUGHT, SOLD, GAINED, LOST, UPGRADED, NOTE, DIED, DISMISSED, CLONED, SPEED, LOG_COUNT };

        struct Entry
        {
            uint32_t tick;
            int kind;
            int value;
            std::string text;
        };

        // What the last tick showed. `valid`: a run was going on (the main menu closed) and this is its baseline.
        struct Seen
        {
            bool valid = false;
            int sector = 0;
            const Location *beacon = nullptr;
            bool fight = false, store = false, event = false, bossDying = false, over = false;
            int pause = 0;                       // 1 the player's, 2 the game's own (bAutoPaused)
            int eventChoices = 0;
            std::vector<std::string> items;      // weapons, drones, augments and cargo, "<type> <blueprint>", sorted
            std::vector<std::string> crew;       // "<species> <name>", sorted: the player's crew alive, on either ship
            std::vector<std::string> away;       // ... those of them on the enemy's ship (boarding)
            std::vector<std::string> dead;       // ... and those dead, still in a ship's list (dying, or waiting for the clone bay)
            std::map<int, int> systems;          // system id: its power capacity
            int reactor = 0, scrap = 0, fuel = 0, missiles = 0, droneParts = 0, hull = 0;
            bool shipScreens = false;            // the ship's screens open (the upgrades among them)
            int reactorTemp = 0;                 // the upgrade screen's reactor levels clicked, not accepted yet
        };

        static std::vector<Entry> g_markers, g_log;
        static size_t g_markersTaken = 0, g_logTaken = 0;
        static Seen g_seen;
        static bool g_timerStarted = false;
        static bool g_timerStopped = false;
        static int g_settle = 0;                     // ticks to leave alone after a load
        // Idle (TrackIdle): since which tick nothing has happened (the player's last input, the last change seen in the
        // game's state), that state as last seen, and whether the stretch is marked; the demo's time so far without
        // its idle stretches (META demo_ticks).
        static uint32_t g_quietSince = 0;
        static uint64_t g_settled = 0;
        static bool g_idle = false;
        static uint32_t g_demoTicks = 0;
        static const uint32_t SETTLED_EVERY = 30;    // ticks between looks at the game's state
        static std::vector<std::pair<int, std::string>> g_choices;   // taken during the tick (ChoiceBox::GetChoice)
        static std::vector<std::string> g_cloning;   // crew who died with a clone bay aboard: back, they are CLONED
        static std::vector<std::string> g_missing;   // boarders gone from the enemy's list alive, its ship still there
        static int g_pauses = 0, g_autoPauses = 0;

        // What the ship holds, in its slots' order.
        struct Held
        {
            std::vector<std::string> weapons, drones, augments, cargo;
        };

        // The run as its last tick showed it, for the summary: by the time the summary is written the run has been
        // left, and the main menu's opening has freed the ship's weapons.
        struct Last
        {
            bool valid = false;
            // FTL's counters (ScoreKeeper::stats, its score 20 a ship, 10 a beacon, 1 a scrap): ships defeated, beacons
            // explored, scrap collected, crew hired
            int stats[4] = {};
            int hull = 0, hullMax = 0, scrap = 0, fuel = 0, missiles = 0, droneParts = 0, reactor = 0;
            std::vector<std::pair<int, int>> systems;   // id, level, in the ship's order
            Held held;
            std::vector<std::string> species;   // the crew's
        };
        static Last g_last;
        // Seen as the run goes, for the summary (and kept in META across sessions): each sector's blueprint name, its
        // numbers (the scrap collected in it, what scrap went on, the hull when it was left, the hull lost and the hull
        // repaired in it), the flagship's highest phase fought, the enemy ships beaten by their hull or their crew, and
        // how a lost run ended.
        enum SectorList
        {
            SCRAP, SPENT_UPGRADES, SPENT_REACTOR, SPENT_SYSTEMS, SPENT_EQUIPMENT, SPENT_CREW, SPENT_SUPPLIES, SPENT_REPAIR,
            SPENT_EVENTS, SALES, HULL, DAMAGE, REPAIRED, SECTOR_LISTS
        };
        static const char *const SECTOR_KEYS[SECTOR_LISTS] = {
            "sector_scrap", "sector_spent_upgrades", "sector_spent_reactor", "sector_spent_systems",
            "sector_spent_equipment", "sector_spent_crew", "sector_spent_supplies", "sector_spent_repair",
            "sector_spent_events", "sector_sold", "sector_hull", "sector_damage", "sector_repaired"};
        static std::vector<std::string> g_sectorTypes;
        static std::vector<int> g_sector[SECTOR_LISTS];   // -1: not seen (missing from a continued run's META)
        static int g_sectorSeen = 0;            // the sector the lists are at
        // The upgrade screen takes the scrap as levels are clicked, and gives it back for those undone: what it took
        // while the ship's screens were open, the reactor's apart (each level's, for an undo), until they close.
        static int g_upgradesTaken = 0, g_reactorTaken = 0;
        static std::vector<int> g_reactorLevels;
        static int g_scrapSeen = -1;            // FTL's scrap collected, the last tick (-1: not seen since a reset)
        static int g_flagship = 0;
        static std::string g_death, g_killer;
        // Enemy ships beaten (the flagship aside): their hull destroyed, or their crew killed (whichever came first);
        // and whether the enemy there now is beaten already (counted once).
        static int g_killsHull = 0, g_killsCrew = 0;
        static bool g_enemyBeaten = false;

        static bool Recording() { return Input::GetMode() == Input::Mode::Record; }

        // On, unless rewind.cfg says "index off" (to rule it out when something goes wrong).
        static bool Enabled()
        {
            static int enabled = -1;
            if (enabled < 0) enabled = Config("index") == "off" ? 0 : 1;
            return enabled == 1;
        }

        static void AddMark(int kind, int value)
        {
            g_markers.push_back(Entry{Input::RunTick(), kind, value, std::string()});
        }

        static void Note(int kind, int value, const std::string &text)
        {
            g_log.push_back(Entry{Input::RunTick(), kind, value, text});
        }

        // scrap added to one of the sector's numbers (SECTOR_LISTS: to none)
        static void AddToSector(int list, int scrap)
        {
            if (list < 0 || list >= SECTOR_LISTS || scrap <= 0 || g_sector[list].empty()) return;
            g_sector[list].back() = std::max(0, g_sector[list].back()) + scrap;
        }

        static void ClearSectors()
        {
            g_sectorTypes.clear();
            for (std::vector<int> &numbers : g_sector) numbers.clear();
            g_sectorSeen = 0;
            g_upgradesTaken = g_reactorTaken = 0;
            g_reactorLevels.clear();
        }

        static std::vector<std::string> Split(const std::string &list)
        {
            std::vector<std::string> out;
            for (size_t at = 0; !list.empty() && at <= list.size();)
            {
                size_t comma = std::min(list.find(',', at), list.size());
                out.push_back(list.substr(at, comma - at));
                at = comma + 1;
            }
            return out;
        }

        // The run's counts kept in META (and so across sessions, through SUSP).
        static void Counts()
        {
            if (!Recording()) return;
            Input::SetMeta("pauses", std::to_string(g_pauses));
            Input::SetMeta("auto_pauses", std::to_string(g_autoPauses));
            Input::SetMeta("paused", g_pauses > 0 ? "1" : "0");
        }

        void Reset()
        {
            g_cloning.clear();
            g_missing.clear();
            g_markers.clear();
            g_log.clear();
            g_markersTaken = g_logTaken = 0;
            g_seen = Seen();
            g_settle = 0;
            std::string started = Input::GetMeta("timer_start");
            g_timerStarted = !started.empty();
            g_timerStopped = !Input::GetMeta("timer_stop").empty();
            g_demoTicks = (uint32_t)std::strtoul(Input::GetMeta("demo_ticks").c_str(), nullptr, 10);
            g_idle = false;
            g_quietSince = Input::RunTick();
            g_settled = 0;
            g_pauses = std::atoi(Input::GetMeta("pauses").c_str());
            g_autoPauses = std::atoi(Input::GetMeta("auto_pauses").c_str());
            Counts();
            // (A recording that goes on: the summary's lists as the last session left them; Prior gives its sector.)
            g_last = Last();
            ClearSectors();
            g_scrapSeen = -1;
            g_flagship = 0;
            g_killsHull = g_killsCrew = 0;
            g_enemyBeaten = false;
            g_death.clear();
            g_killer.clear();
            if (!Recording()) return;
            // (A list META lacks, or has in part: the sectors before not seen, the one the run is in from here.)
            g_sectorTypes = Split(Input::GetMeta("sector_types"));
            for (int list = 0; list < SECTOR_LISTS; ++list)
            {
                std::vector<int> &numbers = g_sector[list];
                for (const std::string &n : Split(Input::GetMeta(SECTOR_KEYS[list]))) numbers.push_back(n.empty() ? -1 : std::atoi(n.c_str()));
                if (numbers.size() < g_sectorTypes.size()) numbers.insert(numbers.begin(), g_sectorTypes.size() - numbers.size(), -1);
                if (!numbers.empty() && numbers.back() < 0) numbers.back() = 0;
            }
            g_flagship = std::atoi(Input::GetMeta("flagship_phase").c_str());
            g_killsHull = std::atoi(Input::GetMeta("kills_hull").c_str());
            g_killsCrew = std::atoi(Input::GetMeta("kills_crew").c_str());
        }

        // A demo that begins where the run's time begins (the recorder's start, the first message answered): its
        // timer from its first tick. (Its playback's too, as the recording's: META timer_start 0.)
        void StartTimer()
        {
            if (g_timerStarted || Input::GetMode() == Input::Mode::Off) return;
            g_timerStarted = true;
            AddMark(TIMER, 1);
            if (Recording()) Input::SetMeta("timer_start", std::to_string(Input::RunTick()));
        }

        // FTL's Restart (WorldManager::Restart): a new run with the same ship, in the same demo. Its speedrun timer
        // starts again with its own briefing.
        void NoteRestart()
        {
            if (Input::GetMode() == Input::Mode::Off || !Enabled()) return;
            int restarts = std::atoi(Input::GetMeta("restarts").c_str()) + 1;
            AddMark(RESTART, restarts);
            g_seen.valid = false;
            g_timerStarted = false;
            g_timerStopped = false;
            g_last = Last();
            ClearSectors();
            g_flagship = 0;
            g_killsHull = g_killsCrew = 0;
            g_enemyBeaten = false;
            g_death.clear();
            g_killer.clear();
            if (Recording())
            {
                Input::SetMeta("restarts", std::to_string(restarts));
                Input::SetMeta("timer_start", "");
                Input::SetMeta("timer_stop", "");
            }
        }

        uint32_t DemoTicks() { return g_demoTicks; }
        bool Idle() { return g_idle; }
        uint32_t IdleFor() { return g_idle && Input::RunTick() > g_quietSince ? Input::RunTick() - g_quietSince : 0; }

        // FTL's pause menu (Escape) open, or the options opened from it: what the player does there isn't the run's
        // play, and its time is idle time (a demo never shows the menu: Player's DemosMenu).
        static bool InMenu()
        {
            CApp *app = G_->GetCApp();
            CommandGui *gui = app ? app->gui : nullptr;
            return gui && (gui->menuBox.bOpen || gui->optionsBox.bOpen);
        }

        void NoteInput()
        {
            if (Recording() && !InMenu()) g_quietSince = Input::RunTick();   // (before the tick it belongs to)
        }

        // Idle stretches (IDLE_TICKS): no input of the player's, and the game's state (without its
        // generators) the same at every look, every SETTLED_EVERY ticks. Marked once seen, with its length so far
        // (IDLE, from the tick it began), and where it ends (IDLE 0: the input, or the look that saw the change); a
        // session's end ends it too. The run's ticks out of idle stretches are the demo's time (META demo_ticks).
        static void TrackIdle()
        {
            if (!Recording()) return;
            CApp *app = G_->GetCApp();
            bool running = !app->menu.bOpen && app->world && app->world->bStartedGame && app->gui;
            uint32_t tick = Input::RunTick();
            if (!running)
            {
                if (g_idle) AddMark(IDLE, 0);
                g_idle = false;
                g_quietSince = tick + 1;
                g_settled = 0;
                return;
            }
            if (tick % SETTLED_EVERY == 0 && !Input::Frozen())   // (frozen, the game's loop doesn't run: nothing changes)
            {
                uint64_t settled = Hash::Settled();
                if (settled != g_settled && g_quietSince < tick) g_quietSince = tick;
                g_settled = settled;
            }
            bool quiet = tick >= g_quietSince && tick - g_quietSince >= IDLE_TICKS;
            if (g_idle && !quiet)
            {
                AddMark(IDLE, 0);
                g_idle = false;
            }
            else if (!g_idle && quiet)
            {
                uint32_t idleFor = tick - g_quietSince;
                AddMark(IDLE, (int)idleFor);
                g_idle = true;
                g_demoTicks -= std::min(g_demoTicks, idleFor);   // (those were counted already)
            }
            if (!g_idle) ++g_demoTicks;
        }

        // CommandGui::OnLoop asks the event box for the player's choice every tick (ChoiceBox::GetChoice's hook).
        void NoteChoice(ChoiceBox *box, int choice)
        {
            CommandGui *gui = G_->GetCApp()->gui;
            if (Input::GetMode() == Input::Mode::Off || !Enabled() || !gui || box != &gui->choiceBox) return;
            std::string text = box->mainText.substr(0, 160);
            if (choice < (int)box->choices.size()) text += "\n" + box->choices[choice].text;
            g_choices.emplace_back(choice + 1, text);
        }

        void NoteSession(int session, bool mark)
        {
            if (mark) AddMark(SESSION, session);
            g_seen.valid = false;   // the loaded state is the next baseline...
            g_settle = 1;           // ...once a whole tick has run on it (WorldManager::LoadGame leaves links to update)
            // A session after Save and Quit: the recording went on in its demo resumed (Reset, then Prior), which
            // forgets what was pending (a crew member in the clone bay, boarders gone, the enemy beaten, the scrap
            // seen, a game over's cause). A playback forgets the same there, so its log is the recording's.
            if (mark && Input::GetMode() == Input::Mode::Play)
            {
                g_cloning.clear();
                g_missing.clear();
                g_enemyBeaten = false;
                g_scrapSeen = -1;
                g_death.clear();
                g_killer.clear();
            }
        }

        static Held Holds(ShipManager *ship, CommandGui *gui)
        {
            Held held;
            if (ship->weaponSystem)
            {
                for (ProjectileFactory *weapon : ship->weaponSystem->weapons)
                {
                    if (weapon && weapon->blueprint) held.weapons.push_back(weapon->blueprint->name);
                }
            }
            if (ship->droneSystem)
            {
                for (Drone *drone : ship->droneSystem->drones)
                {
                    if (drone && drone->blueprint) held.drones.push_back(drone->blueprint->name);
                }
            }
            // (The augments from the player's ShipInfo: calling ShipObject::GetAugmentationList here was followed by
            // crashes. Hidden augments stay hidden. ShipInfo keeps them by name, not by slot.)
            for (const auto &augment : G_->GetShipInfo()->augList)
            {
                if (augment.first.compare(0, 7, "HIDDEN ") == 0) continue;
                for (int i = 0; i < augment.second; ++i) held.augments.push_back(augment.first);
            }
            held.cargo = gui->equipScreen.GetCargoHold();
            // An item waiting over capacity (a fourth augment, a weapon or drone with the hold full: FTL's screen asks
            // what to give up) is in FTL's list twice: its two over-capacity boxes are among the screen's boxes after
            // the cargo's (Equipment::OnInit), which the list walks to the end, and are added once more after that.
            // So the log said "gained" twice, and "lost" twice where the player left it behind. Once, since 0.71; a
            // demo of before is played as it was recorded (its log is compared).
            if (!Input::CargoOverTwice())
            {
                Equipment &screen = gui->equipScreen;
                for (EquipmentBox *over : {screen.overcapacityBox, static_cast<EquipmentBox *>(screen.overAugBox)})
                {
                    if (!over || std::find(screen.vEquipmentBoxes.begin(), screen.vEquipmentBoxes.end(), over) == screen.vEquipmentBoxes.end()) continue;
                    const EquipmentBoxItem &item = over->item;
                    const std::string name = item.pWeapon && item.pWeapon->blueprint ? item.pWeapon->blueprint->name
                                           : item.pDrone && item.pDrone->blueprint   ? item.pDrone->blueprint->name
                                           : item.augment                            ? item.augment->name : std::string();
                    if (name.empty() || std::count(held.cargo.begin(), held.cargo.end(), name) < 2) continue;
                    held.cargo.erase(std::find(held.cargo.begin(), held.cargo.end(), name));
                }
            }
            return held;
        }

        // What a blueprint in the cargo hold is (the hold has names only): a weapon's, a drone's, an augment's.
        static const char *TypeOf(const std::string &blueprint)
        {
            BlueprintManager *blueprints = G_->GetBlueprints();
            if (blueprints->weaponBlueprints.find(blueprint) != blueprints->weaponBlueprints.end()) return "weapon";
            if (blueprints->droneBlueprints.find(blueprint) != blueprints->droneBlueprints.end()) return "drone";
            if (blueprints->augmentBlueprints.find(blueprint) != blueprints->augmentBlueprints.end()) return "augment";
            return "item";
        }

        // weapons, drones, augments and cargo, each "<type> <blueprint>" (the log says what a thing is), sorted
        static std::vector<std::string> Items(const Held &held)
        {
            std::vector<std::string> items;
            for (const std::string &name : held.weapons) items.push_back("weapon " + name);
            for (const std::string &name : held.drones) items.push_back("drone " + name);
            for (const std::string &name : held.augments) items.push_back("augment " + name);
            for (const std::string &name : held.cargo) items.push_back(std::string(TypeOf(name)) + " " + name);
            std::sort(items.begin(), items.end());
            return items;
        }

        // An item's blueprint, from its log text ("weapon LASER_BURST_3"; a demo's from before 0.55: the blueprint alone).
        static std::string Blueprint(const std::string &item)
        {
            for (const char *type : {"weapon ", "drone ", "augment ", "item "})
            {
                size_t n = std::strlen(type);
                if (item.compare(0, n, type) == 0 && item.find(' ', n) == std::string::npos) return item.substr(n);
            }
            return item;
        }

        // The player's crew, each "<species> <name>", sorted: alive (on their ship, and on the enemy's, boarding: a
        // teleport there and back is no loss and no gain), those of them away, and the dead still listed (dying; with a
        // clone bay, until the clone is made). `species`: the living, in the ships' order.
        static void Crew(ShipManager *ship, ShipManager *enemy, Seen &now, std::vector<std::string> &species)
        {
            for (ShipManager *aboard : {ship, enemy})
            {
                if (!aboard) continue;
                for (CrewMember *member : aboard->vCrewList)
                {
                    if (!member || member->iShipId != 0 || member->IsDrone()) continue;
                    std::string name = member->species + " " + member->GetName();
                    if (member->bDead)
                    {
                        now.dead.push_back(name);
                        continue;
                    }
                    now.crew.push_back(name);
                    if (aboard != ship) now.away.push_back(name);
                    species.push_back(member->species);
                }
            }
            // (Each once: a boarder may be in both ships' lists.)
            for (std::vector<std::string> *names : {&now.crew, &now.away, &now.dead})
            {
                std::sort(names->begin(), names->end());
                names->erase(std::unique(names->begin(), names->end()), names->end());
            }
        }

        // An enemy ship's crew all dead (CompleteShip::DeadCrew, as FTL ends a fight by it): none of its own crew alive,
        // on its ship or boarding the player's; an automated ship has none to kill.
        static bool CrewDead(ShipManager *enemy, ShipManager *ship)
        {
            if (enemy->bAutomated) return false;
            for (ShipManager *on : {enemy, ship})
            {
                for (CrewMember *member : on->vCrewList)
                {
                    if (member && member->iShipId == 1 && !member->IsDrone() && !member->bDead && member->health.first > 0.f) return false;
                }
            }
            return true;
        }

        // A lost run (the game over screen opens): its ship destroyed, or its crew dead, as the screen says it (FTL's
        // texts gameover_blowup, gameover_crew; gameover_fedbase, the flagship at the base, is neither); a game over of
        // a mod's own, from the ship. Lost to a ship if one was fighting it in the tick before.
        static void NoteLoss(const GameOver &screen, ShipManager *ship, ShipManager *enemy, bool fighting)
        {
            TextLibrary *texts = G_->GetTextLibrary();
            auto says = [&](const char *id) { return screen.gameoverText == texts->GetText(id, texts->currentLanguage); };
            bool crew = false;   // (one alive: the last can still be in the list, dying)
            for (CrewMember *member : ship->vCrewList)
            {
                crew = crew || (member && member->iShipId == 0 && !member->IsDrone() && !member->bDead && member->health.first > 0.f);
            }
            g_death = says("gameover_blowup") ? "hull" : says("gameover_crew") ? "crew" : says("gameover_fedbase") ? ""
                    : ship->ship.hullIntegrity.first <= 0 ? "hull" : !crew ? "crew" : "";
            g_killer = !g_death.empty() && fighting && enemy ? enemy->myBlueprint.blueprintName : "";
        }

        // a minus b, both sorted
        static std::vector<std::string> Minus(const std::vector<std::string> &a, const std::vector<std::string> &b)
        {
            std::vector<std::string> out;
            std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(out));
            return out;
        }

        void AfterTick()
        {
            if (Input::GetMode() == Input::Mode::Off) return;
            TrackIdle();
            if (!Enabled() || Input::Frozen()) return;   // (a frozen idle stretch: the game's loop didn't run, nothing changed)
            CApp *app = G_->GetCApp();
            // (The tick of Save and Quit: what it did after FTL saved the run, a jump the save ended, isn't the run as
            // played. Its playback goes to the main menu in that tick instead, which isn't seen either.)
            if (!app->Running) return;
            WorldManager *world = app->world;
            CommandGui *gui = app->gui;
            if (g_settle > 0 || app->menu.bOpen || !world || !world->bStartedGame || !gui || !world->playerShip ||
                !world->playerShip->shipManager || !gui->starMap)
            {
                if (g_settle > 0) --g_settle;
                g_seen.valid = false;
                g_choices.clear();
                return;
            }
            ShipManager *ship = world->playerShip->shipManager;
            StarMap *map = gui->starMap;
            Seen now;
            now.valid = true;
            now.sector = map->worldLevel + 1;
            now.beacon = map->currentLoc;
            // A fight, as CombatControl::IsInCombat sees one (a hostile ship), but from the player's ship's own link to
            // the enemy: the combat screen's target is only brought up to date by the screens' next step.
            CompleteShip *enemyShip = world->playerShip->enemyShip;
            ShipManager *enemy = enemyShip ? enemyShip->shipManager : nullptr;
            now.fight = enemy && !enemy->bDestroyed && enemy->_targetable.hostile;
            now.store = gui->storeScreens.bOpen;
            now.event = gui->choiceBox.bOpen;
            now.pause = !gui->bPaused ? 0 : gui->bAutoPaused ? 2 : 1;
            now.bossDying = world->bossShip && world->bossShip->bDeathBegan;
            now.over = gui->gameOverScreen.bOpen;
            now.eventChoices = now.event ? (int)gui->choiceBox.choices.size() : 0;
            Held held = Holds(ship, gui);
            now.items = Items(held);
            std::vector<std::string> species;
            Crew(ship, enemy, now, species);
            std::vector<std::pair<int, int>> systems;   // (in the ship's order, for the summary)
            for (ShipSystem *system : ship->vSystemList)
            {
                if (!system) continue;
                now.systems[system->iSystemType] = system->powerState.second;
                systems.emplace_back(system->iSystemType, system->powerState.second);
            }
            PowerManager *power = PowerManager::GetPowerManager(0);
            now.reactor = power ? power->currentPower.second : 0;
            now.scrap = ship->currentScrap;
            now.fuel = ship->fuel_count;
            now.missiles = ship->weaponSystem ? ship->weaponSystem->missile_count : ship->tempMissileCount;
            now.droneParts = ship->droneSystem ? ship->droneSystem->drone_count : ship->tempDroneCount;
            now.hull = ship->ship.hullIntegrity.first;
            now.shipScreens = gui->shipScreens.bOpen;
            now.reactorTemp = gui->upgradeScreen.reactorButton.tempUpgrade;

            // The run as it stands, and what the summary sees as it goes.
            ScoreKeeper *keeper = G_->GetScoreKeeper();
            g_last.valid = true;
            for (int i = 0; i < 4; ++i) g_last.stats[i] = keeper->stats[i].current;
            g_last.hull = now.hull;
            g_last.hullMax = ship->ship.hullIntegrity.second;
            g_last.scrap = now.scrap;
            g_last.fuel = now.fuel;
            g_last.missiles = now.missiles;
            g_last.droneParts = now.droneParts;
            g_last.reactor = now.reactor;
            g_last.systems.swap(systems);
            g_last.held = std::move(held);
            g_last.species.swap(species);
            if (now.sector != g_sectorSeen)
            {
                g_sectorSeen = now.sector;
                g_sectorTypes.push_back(map->currentSector ? map->currentSector->description.type : std::string());
                for (std::vector<int> &numbers : g_sector) numbers.push_back(0);
            }
            int collected = g_last.stats[2];
            if (g_scrapSeen >= 0) AddToSector(SCRAP, collected - g_scrapSeen);
            g_scrapSeen = collected;
            if (!g_sector[HULL].empty()) g_sector[HULL].back() = now.hull;   // (until the sector is left)
            if (now.fight && world->bossShip && enemyShip == (CompleteShip *)world->bossShip)
            {
                g_flagship = std::max(g_flagship, world->bossShip->currentStage);
            }

            const Seen &was = g_seen;
            if (!was.valid)
            {
                // A run (or a session of one) begins here: where it is, no differences.
                AddMark(SECTOR, now.sector);
                AddMark(BEACON, now.beacon ? (int)(std::find(map->locations.begin(), map->locations.end(), now.beacon) - map->locations.begin()) : -1);
                g_seen = now;
                return;
            }
            if (now.sector != was.sector) AddMark(SECTOR, now.sector);
            if (now.beacon != was.beacon && now.beacon)
            {
                AddMark(BEACON, (int)(std::find(map->locations.begin(), map->locations.end(), now.beacon) - map->locations.begin()));
                // A dive: the beacon is the rebels' as the ship arrives (StarMap::GetNewLocation moved the fleet on
                // first, so a beacon taken in this jump is one too). Caught by the fleet while waiting isn't a dive,
                // nor is following the flagship in the last sector: a jump to the beacon it holds (its place on its
                // way to the base, as StarMap::LocationHasBoss finds it), the rebels' though that beacon is.
                bool flagship = map->bossLevel && map->bossLoc >= 0 && map->bossLoc < (int)map->boss_path.size() &&
                                map->boss_path[map->bossLoc] == now.beacon;
                if (now.beacon->dangerZone && !flagship) AddMark(DIVE, 1);
            }
            if (now.fight != was.fight) AddMark(FIGHT, now.fight ? 1 : 0);
            // The hull lost and repaired, each sector's.
            if (now.hull < was.hull) AddToSector(DAMAGE, was.hull - now.hull);
            if (now.hull > was.hull) AddToSector(REPAIRED, now.hull - was.hull);
            // An enemy beaten: its hull destroyed or its crew dead, whichever comes first, once (the next ship, alive,
            // can be another).
            if (now.beacon != was.beacon) g_enemyBeaten = false;
            if (enemy && !(world->bossShip && enemyShip == (CompleteShip *)world->bossShip))
            {
                bool hull = enemy->bDestroyed || enemy->ship.hullIntegrity.first <= 0, crew = !hull && CrewDead(enemy, ship);
                if (!hull && !crew) g_enemyBeaten = false;
                else if (!g_enemyBeaten && (was.fight || now.fight))
                {
                    g_enemyBeaten = true;
                    ++(hull ? g_killsHull : g_killsCrew);
                }
            }
            if (now.store != was.store) AddMark(STORE, now.store ? 1 : 0);
            if (now.event && !was.event) AddMark(EVENT, now.eventChoices);
            if (now.pause != was.pause)
            {
                AddMark(PAUSE, now.pause);
                if (now.pause == 1) ++g_pauses;
                if (now.pause == 2) ++g_autoPauses;
                Counts();
            }
            if (now.over && !was.over)
            {
                AddMark(OUTCOME, gui->gameOverScreen.bVictory ? 1 : 0);
                if (!gui->gameOverScreen.bVictory) NoteLoss(gui->gameOverScreen, ship, enemy, was.fight);
            }

            // The event choices taken in this tick: the choice's number from 1, the box's text and the choice's.
            for (const auto &choice : g_choices)
            {
                Note(CHOICE, choice.first, choice.second);
                if (!g_timerStarted)
                {
                    g_timerStarted = true;
                    AddMark(TIMER, 1);
                    if (Recording()) Input::SetMeta("timer_start", std::to_string(Input::RunTick()));
                }
            }
            g_choices.clear();
            if (now.bossDying && !was.bossDying)
            {
                g_timerStopped = true;
                AddMark(TIMER, 0);
                if (Recording()) Input::SetMeta("timer_stop", std::to_string(Input::RunTick()));
            }

            // What came and went: in a store bought or sold (with the scrap it cost or brought), elsewhere gained or lost.
            int scrap = now.scrap - was.scrap;
            for (const std::string &item : Minus(now.items, was.items)) Note(now.store ? BOUGHT : GAINED, now.store ? -scrap : 0, item);
            for (const std::string &item : Minus(was.items, now.items)) Note(now.store ? SOLD : LOST, now.store ? scrap : 0, item);
            // The crew: hired in a store or gained (an event's); back from the clone bay (CLONED: one who died with a
            // clone bay aboard). Gone: dead (DIED: dead in a ship's list, or gone with the enemy's ship while boarding
            // it), sent away in the crew screen (DISMISSED), or otherwise (LOST: an event's). A boarder who drops out
            // of the enemy's list alive, its ship still there (FTL takes them out when that ship's own crew is dead,
            // until they are beamed back), is only missing: back, nothing is said; not back by the next beacon, dead.
            auto died = [&](const std::string &member) {
                if (ship->cloneSystem) g_cloning.push_back(member);
                Note(DIED, 0, "crew " + member);
            };
            if (now.beacon != was.beacon)
            {
                for (const std::string &member : g_missing) died(member);
                g_missing.clear();
            }
            for (const std::string &member : Minus(now.crew, was.crew))
            {
                auto missing = std::find(g_missing.begin(), g_missing.end(), member);
                auto cloning = std::find(g_cloning.begin(), g_cloning.end(), member);
                if (missing != g_missing.end()) g_missing.erase(missing);
                else if (cloning != g_cloning.end())
                {
                    g_cloning.erase(cloning);
                    Note(CLONED, 0, "crew " + member);
                }
                else Note(now.store ? BOUGHT : GAINED, now.store ? -scrap : 0, "crew " + member);
            }
            for (const std::string &member : Minus(was.crew, now.crew))
            {
                bool away = std::binary_search(was.away.begin(), was.away.end(), member);
                if (std::binary_search(now.dead.begin(), now.dead.end(), member)) died(member);
                else if (away && enemy && !enemy->bDestroyed) g_missing.push_back(member);
                else if (away) died(member);   // (with the enemy's ship)
                else Note(was.shipScreens || now.shipScreens ? DISMISSED : LOST, 0, "crew " + member);
            }
            // (Missing, then dead in a list after all.)
            for (auto missing = g_missing.begin(); missing != g_missing.end();)
            {
                if (!std::binary_search(now.dead.begin(), now.dead.end(), *missing))
                {
                    ++missing;
                    continue;
                }
                died(*missing);
                missing = g_missing.erase(missing);
            }
            for (const auto &system : now.systems)
            {
                auto before = was.systems.find(system.first);
                std::string name = ShipSystem::SystemIdToName(system.first);
                if (before == was.systems.end()) Note(now.store ? BOUGHT : GAINED, now.store ? -scrap : 0, "system " + name);
                else if (system.second > before->second) Note(UPGRADED, system.second, name);
            }
            if (now.reactor > was.reactor) Note(UPGRADED, now.reactor, "reactor");
            if (now.store && scrap < 0)
            {
                auto supplies = [&](int more, const char *what) {
                    if (more > 0) Note(BOUGHT, -scrap, std::string(what) + " " + std::to_string(more));
                };
                supplies(now.fuel - was.fuel, "fuel");
                supplies(now.missiles - was.missiles, "missiles");
                supplies(now.droneParts - was.droneParts, "drone parts");
                supplies(now.hull - was.hull, "hull");
            }

            // What the scrap went on, in this sector. The upgrade screen's, once the ship's screens close: the scrap
            // taken for the levels clicked (and kept: Undo gives it back), the reactor's levels apart. The store's, by
            // what the tick bought. An event's, the scrap gone while its box was open.
            int paid = was.scrap - now.scrap;
            if (now.shipScreens || was.shipScreens)
            {
                int reactor = 0;
                if (now.reactorTemp > was.reactorTemp)
                {
                    reactor = paid;
                    for (int level = was.reactorTemp; level < now.reactorTemp; ++level) g_reactorLevels.push_back(paid / (now.reactorTemp - was.reactorTemp));
                }
                else if (now.reactorTemp < was.reactorTemp)
                {
                    bool accepted = now.reactor > was.reactor;   // (else undone, the scrap given back)
                    for (int level = now.reactorTemp; level < was.reactorTemp && !g_reactorLevels.empty(); ++level)
                    {
                        if (!accepted) reactor -= g_reactorLevels.back();
                        g_reactorLevels.pop_back();
                    }
                }
                g_reactorTaken += reactor;
                g_upgradesTaken += paid - reactor;
                if (!now.shipScreens)
                {
                    AddToSector(SPENT_UPGRADES, g_upgradesTaken);
                    AddToSector(SPENT_REACTOR, g_reactorTaken);
                    g_upgradesTaken = g_reactorTaken = 0;
                    g_reactorLevels.clear();
                }
            }
            else if (now.store && paid > 0)
            {
                bool system = false, crew = !Minus(now.crew, was.crew).empty(), items = !Minus(now.items, was.items).empty();
                for (const auto &s : now.systems) system = system || !was.systems.count(s.first);
                AddToSector(system ? SPENT_SYSTEMS : crew ? SPENT_CREW : items ? SPENT_EQUIPMENT : now.hull > was.hull ? SPENT_REPAIR
                            : now.fuel > was.fuel || now.missiles > was.missiles || now.droneParts > was.droneParts ? SPENT_SUPPLIES
                            : SECTOR_LISTS, paid);
            }
            else if (now.store && paid < 0) AddToSector(SALES, -paid);
            else if ((now.event || was.event) && paid > 0) AddToSector(SPENT_EVENTS, paid);
            g_seen = now;
        }

        // INDX: the first marker's tick (varint), then per marker the ticks since the one before (varint), the kind
        // (a byte) and the value (zigzag). LOGS: the same, with the text after the value (varint length, UTF-8).
        static std::string Encode(const std::vector<Entry> &entries, size_t &taken, bool text)
        {
            std::string out;
            if (taken >= entries.size()) return out;
            uint32_t tick = entries[taken].tick;
            Demo::PutVarint(out, tick);
            for (; taken < entries.size(); ++taken)
            {
                const Entry &e = entries[taken];
                Demo::PutVarint(out, e.tick - tick);
                tick = e.tick;
                out += (char)e.kind;
                Demo::PutSigned(out, e.value);
                if (text)
                {
                    Demo::PutVarint(out, e.text.size());
                    out += e.text;
                }
            }
            return out;
        }

        std::string TakeMarkers() { return Encode(g_markers, g_markersTaken, false); }

        std::string EncodeMarks(const std::vector<Mark> &marks)
        {
            std::vector<Entry> entries;
            for (const Mark &m : marks) entries.push_back(Entry{m.tick, m.kind, m.value, std::string()});
            size_t taken = 0;
            return Encode(entries, taken, false);
        }

        std::string EncodeLog(const std::vector<LogLine> &lines)
        {
            std::vector<Entry> entries;
            for (const LogLine &l : lines) entries.push_back(Entry{l.tick, l.kind, l.value, l.text});
            size_t taken = 0;
            return Encode(entries, taken, true);
        }

        void Replayed(std::vector<Mark> &marks, std::vector<LogLine> &log)
        {
            marks.clear();
            log.clear();
            for (const Entry &e : g_markers) marks.push_back(Mark{e.tick, e.kind, e.value});
            for (const Entry &e : g_log) log.push_back(LogLine{e.tick, e.kind, e.value, e.text});
        }

        void PauseCounts(int &pauses, int &autoPauses)
        {
            pauses = g_pauses;
            autoPauses = g_autoPauses;
        }

        // The most of a demo's markers, log lines and notes that are read, and of one text: a crafted demo's millions
        // took the memory, and a time line of them minutes a frame.
        static const size_t MAX_MARKS = 200000, MAX_LINES = 50000, MAX_NOTES = 2000;
        static const uint64_t MAX_TEXT = 4096;

        std::vector<Mark> ReadMarks(const std::string &demo)
        {
            std::vector<Mark> marks;
            std::vector<Demo::Chunk> chunks;
            bool complete;
            std::string error;
            if (!Demo::Read(demo, chunks, complete, error)) return marks;
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag != "INDX") continue;
                size_t at = 0;
                uint64_t v;
                if (!Demo::GetVarint(chunk.data, at, v)) continue;
                uint32_t tick = (uint32_t)v;
                while (at < chunk.data.size())
                {
                    uint64_t delta;
                    int64_t value;
                    if (!Demo::GetVarint(chunk.data, at, delta) || at >= chunk.data.size()) break;
                    tick += (uint32_t)delta;
                    int kind = (uint8_t)chunk.data[at++];
                    if (!Demo::GetSigned(chunk.data, at, value)) break;
                    if (marks.size() >= MAX_MARKS) return marks;   // (a real demo of hours has a few thousand)
                    marks.push_back(Mark{tick, kind, (int)value});
                }
            }
            return marks;
        }
        std::string TakeLog() { return Encode(g_log, g_logTaken, true); }

        // (Entered now, so the log's ticks keep their order; the moment it belongs to is its value.)
        void AddNote(uint32_t opened, const std::string &text)
        {
            if (!Recording()) return;
            Note(NOTE, (int)opened, text);
            std::string line = text, notes = Input::GetMeta("notes");
            for (char &c : line)
            {
                if (c == '\n' || c == '\r') c = ' ';
            }
            Input::SetMeta("notes", notes.empty() ? line : notes + "\n" + line);
            // (Each note's moment, a line each as the texts: a page that shows the notes links to them. 0.70 on.)
            std::string ticks = Input::GetMeta("note_ticks");
            Input::SetMeta("note_ticks", notes.empty() ? std::to_string(opened) : ticks + "\n" + std::to_string(opened));
        }

        // The speed keys used (Speed): a line in the log where a speed is switched on or off and where a held key is
        // pushed or let go (its value: SPEED_ON to SPEED_RELEASE; 0.70's one line a stretch, "used", had 0), and the
        // summary says that they were used. Not the factor: the demo is its ticks, at any speed. REWIND's play: the
        // fragment's line (the playback's log goes on through it), its summary's by Input.
        void AddSpeed(int what)
        {
            if (Recording())
            {
                Note(SPEED, what, "");
                Input::SetMeta("speedhack", "1");
            }
            else if (Input::TakenOver())
            {
                Note(SPEED, what, "");
                Input::NoteTakenSpeed();
            }
        }

        std::vector<LogLine> ReadLog(const std::string &demo)
        {
            std::vector<LogLine> lines;
            std::vector<Demo::Chunk> chunks;
            bool complete;
            std::string error;
            if (!Demo::Read(demo, chunks, complete, error)) return lines;
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag != "LOGS") continue;
                size_t at = 0;
                uint64_t tick;
                if (!Demo::GetVarint(chunk.data, at, tick)) continue;
                while (at < chunk.data.size())
                {
                    uint64_t delta, length;
                    int64_t value;
                    if (!Demo::GetVarint(chunk.data, at, delta) || at >= chunk.data.size()) break;
                    tick += delta;
                    int kind = (uint8_t)chunk.data[at++];
                    if (!Demo::GetSigned(chunk.data, at, value) || !Demo::GetVarint(chunk.data, at, length) || length > chunk.data.size() - at) break;
                    std::string text = chunk.data.substr(at, (size_t)std::min<uint64_t>(length, MAX_TEXT));
                    at += (size_t)length;
                    if (kind >= LOG_COUNT) continue;
                    if (lines.size() >= MAX_LINES) break;
                    lines.push_back(LogLine{kind == NOTE ? (uint32_t)value : (uint32_t)tick, kind, (int)value, text});
                }
            }
            std::stable_sort(lines.begin(), lines.end(), [](const LogLine &a, const LogLine &b) { return a.tick < b.tick; });
            return lines;
        }

        std::vector<std::pair<uint32_t, std::string>> ReadNotes(const std::string &demo)
        {
            std::vector<std::pair<uint32_t, std::string>> notes;
            std::vector<Demo::Chunk> chunks;
            bool complete;
            std::string error;
            if (!Demo::Read(demo, chunks, complete, error)) return notes;
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag != "LOGS") continue;
                size_t at = 0;
                uint64_t v;
                if (!Demo::GetVarint(chunk.data, at, v)) continue;
                while (at < chunk.data.size())
                {
                    uint64_t delta, length;
                    int64_t value;
                    if (!Demo::GetVarint(chunk.data, at, delta) || at >= chunk.data.size()) break;
                    int kind = (uint8_t)chunk.data[at++];
                    if (!Demo::GetSigned(chunk.data, at, value) || !Demo::GetVarint(chunk.data, at, length) || length > chunk.data.size() - at) break;
                    if (kind == NOTE && notes.size() < MAX_NOTES) notes.emplace_back((uint32_t)value, chunk.data.substr(at, (size_t)std::min<uint64_t>(length, MAX_TEXT)));
                    at += (size_t)length;
                }
            }
            std::sort(notes.begin(), notes.end(), [](const std::pair<uint32_t, std::string> &a, const std::pair<uint32_t, std::string> &b) { return a.first < b.first; });
            return notes;
        }

        // ---- The run's summary

        // An INDX or LOGS chunk's entries, as Encode wrote them.
        static void Decode(const std::string &data, bool text, std::vector<Entry> &out)
        {
            size_t at = 0;
            uint64_t first;
            if (!Demo::GetVarint(data, at, first)) return;
            uint32_t tick = (uint32_t)first;
            while (at < data.size())
            {
                uint64_t delta, length = 0;
                int64_t value;
                if (!Demo::GetVarint(data, at, delta) || at >= data.size()) return;
                tick += (uint32_t)delta;
                int kind = (uint8_t)data[at++];
                if (!Demo::GetSigned(data, at, value)) return;
                if (text && (!Demo::GetVarint(data, at, length) || length > data.size() - at)) return;
                if (out.size() >= MAX_MARKS) return;
                out.push_back(Entry{tick, kind, (int)value, text ? data.substr(at, (size_t)std::min<uint64_t>(length, MAX_TEXT)) : std::string()});
                at += (size_t)length;
            }
        }

        void Prior(const std::vector<Demo::Chunk> &chunks)
        {
            g_markers.clear();
            g_log.clear();
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "INDX") Decode(chunk.data, false, g_markers);
                else if (chunk.tag == "LOGS") Decode(chunk.data, true, g_log);
            }
            g_markersTaken = g_markers.size();   // (in the demo already)
            g_logTaken = g_log.size();
            // (The sector the run was left in: the session's first markers name it again, and it isn't a new one.)
            for (const Entry &m : g_markers)
            {
                if (m.kind == RESTART) g_sectorSeen = 0;
                else if (m.kind == SECTOR) g_sectorSeen = m.value;
            }
        }

        static std::string Join(const std::vector<std::string> &list, char by = ',')
        {
            std::string out;
            for (size_t i = 0; i < list.size(); ++i)
            {
                if (i) out += by;
                out += list[i];
            }
            return out;
        }

        // Supplies as the log names them: "fuel 2", "missiles 3", "drone parts 1", "hull 5".
        static bool Supplies(const std::string &name)
        {
            for (const char *kind : {"fuel ", "missiles ", "drone parts ", "hull "})
            {
                size_t n = std::char_traits<char>::length(kind);
                if (name.size() > n && name.compare(0, n, kind) == 0 &&
                    name.find_first_not_of("0123456789", n) == std::string::npos)
                    return true;
            }
            return false;
        }

        // The counts, sector times, upgrades and items as the demo server works them out from a demo's INDX and LOGS
        // (its summary.ts), but for the stores: a store visit is the store opened at a beacon where it hadn't been yet.
        std::vector<std::pair<std::string, std::string>> Summary()
        {
            std::vector<std::pair<std::string, std::string>> out;
            auto put = [&](const char *key, const std::string &value) { out.emplace_back(key, value); };
            auto number = [&](const char *key, long long value) { put(key, std::to_string(value)); };

            // FTL's Restart begins a new run in the same demo: the last run's.
            uint32_t from = 0;
            for (const Entry &m : g_markers)
            {
                if (m.kind == RESTART) from = m.tick;
            }
            std::vector<const Entry *> marks;
            for (const Entry &m : g_markers)
            {
                if (m.tick >= from) marks.push_back(&m);
            }
            uint32_t timer = marks.empty() ? 0 : marks.front()->tick;   // (where the run's time begins)
            for (const Entry *m : marks)
            {
                if (m->kind != TIMER || m->value != 1) continue;
                timer = m->tick;
                break;
            }
            // A run's and a session's first markers name its sector and beacon again: changes count, not those.
            int jumps = 0, fights = 0, stores = 0, events = 0, sector = 0, beacon = -2, fight = 0, store = 0;
            std::vector<std::string> sectorTicks;
            std::vector<int> sectorJumps, sectorFights, sectorDives;
            std::vector<std::pair<uint32_t, int>> sectorAt;   // tick, sector: the items'
            std::set<std::pair<int, int>> storesAt;           // sector, beacon
            // Dives: how each ended (a fight there over before the ship left: won; left during it: fled; the run lost
            // there: lost), and the longest run of dives one after another.
            int dives = 0, divesWon = 0, divesFled = 0, divesLost = 0, streak = 0, longest = 0;
            bool atDive = false, diveFight = false;
            auto leave = [&]() {   // (the beacon is left: a jump, a new sector)
                if (atDive && fight) ++divesFled;
                else if (atDive && diveFight) ++divesWon;
                if (!atDive) streak = 0;
                atDive = diveFight = false;
            };
            for (const Entry *m : marks)
            {
                if (m->kind == SECTOR && m->value != sector)
                {
                    leave();
                    streak = 0;
                    sector = m->value;
                    sectorTicks.push_back(std::to_string(m->tick > timer ? m->tick - timer : 0));
                    sectorAt.emplace_back(m->tick, sector);
                    sectorJumps.push_back(0);
                    sectorFights.push_back(0);
                    sectorDives.push_back(0);
                    beacon = -2;
                }
                else if (m->kind == BEACON && m->value != beacon)
                {
                    if (beacon != -2 || sectorTicks.size() > 1)   // (not the run's first beacon)
                    {
                        ++jumps;
                        if (!sectorJumps.empty()) ++sectorJumps.back();
                    }
                    if (beacon != -2) leave();
                    beacon = m->value;
                }
                else if (m->kind == DIVE)
                {
                    ++dives;
                    if (!sectorDives.empty()) ++sectorDives.back();
                    longest = std::max(longest, ++streak);
                    atDive = true;
                    diveFight = fight != 0;   // (a fight already on as the ship arrived)
                }
                else if (m->kind == FIGHT)
                {
                    if (m->value == 1 && !fight)
                    {
                        ++fights;
                        if (!sectorFights.empty()) ++sectorFights.back();
                        diveFight = diveFight || atDive;
                    }
                    fight = m->value;
                }
                else if (m->kind == OUTCOME && m->value == 0 && atDive)
                {
                    ++divesLost;
                    atDive = diveFight = false;
                }
                else if (m->kind == STORE)
                {
                    if (m->value == 1 && !store && storesAt.insert({sector, beacon}).second) ++stores;
                    store = m->value;
                }
                else if (m->kind == EVENT) ++events;
            }
            auto sectorOf = [&](uint32_t tick) {
                int n = 1;
                for (const auto &s : sectorAt)
                {
                    if (s.first <= tick) n = s.second;
                }
                return n;
            };

            static const char *const KINDS[LOG_COUNT] = {"", "bought", "sold", "gained", "lost", "", "", "died", "dismissed", "cloned", ""};
            int choices = 0, crewGained = 0, crewLost = 0;
            std::map<std::string, int> upgrades;
            std::map<uint32_t, int> spentAt, soldAt;   // (things bought in one tick share its scrap: counted once)
            std::vector<std::string> items;
            std::set<std::string> equipment;
            for (const Entry &e : g_log)
            {
                if (e.tick < from) continue;
                if (e.kind == CHOICE) ++choices;
                else if (e.kind == UPGRADED) upgrades[e.text] = std::max(upgrades[e.text], e.value);
                else if ((e.kind >= BOUGHT && e.kind <= LOST) || (e.kind >= DIED && e.kind <= CLONED))
                {
                    std::string name = e.text;
                    std::replace(name.begin(), name.end(), '\n', ' ');
                    items.push_back(std::to_string(sectorOf(e.tick)) + " " + KINDS[e.kind] + " " + std::to_string(e.value) + " " + name);
                    bool crew = name.compare(0, 5, "crew ") == 0;
                    // (Lost for good: a death the clone bay undid is none.)
                    if (crew && (e.kind == BOUGHT || e.kind == GAINED)) ++crewGained;
                    if (crew && (e.kind == LOST || e.kind == DIED || e.kind == DISMISSED)) ++crewLost;
                    if (crew && e.kind == CLONED) --crewLost;
                    if (e.kind == BOUGHT) spentAt[e.tick] = std::max(spentAt[e.tick], e.value);
                    if (e.kind == SOLD) soldAt[e.tick] = std::max(soldAt[e.tick], e.value);
                    if (!crew && name.compare(0, 7, "system ") != 0 && !Supplies(name)) equipment.insert(Blueprint(name));
                }
            }
            int spent = 0, sold = 0;
            for (const auto &s : spentAt) spent += std::max(0, s.second);
            for (const auto &s : soldAt) sold += std::max(0, s.second);

            // Each sector's name and numbers, as the sector times list them (a continued run whose META lacks them:
            // the sectors before left empty).
            std::vector<std::string> types = g_sectorTypes, numbers[SECTOR_LISTS];
            for (int list = 0; list < SECTOR_LISTS; ++list)
            {
                for (int n : g_sector[list]) numbers[list].push_back(n < 0 ? std::string() : std::to_string(n));
            }
            auto align = [&](std::vector<std::string> &list) {
                if (list.size() > sectorTicks.size()) list.erase(list.begin(), list.end() - sectorTicks.size());
                list.insert(list.begin(), sectorTicks.size() - list.size(), std::string());
            };
            align(types);
            for (std::vector<std::string> &list : numbers) align(list);
            auto counts = [](const std::vector<int> &list) {
                std::vector<std::string> out;
                for (int n : list) out.push_back(std::to_string(n));
                return out;
            };

            const Last &l = g_last;   // (none: a session left before its first tick; META keeps the last session's)
            put("summary", "1");
            if (l.valid)
            {
                number("beacons_explored", l.stats[1]);
                number("ships_defeated", l.stats[0]);
                number("scrap_collected", l.stats[2]);
                number("crew_hired", l.stats[3]);
            }
            number("jumps", jumps);
            number("fights", fights);
            number("dives", dives);
            number("dives_won", divesWon);
            number("dives_fled", divesFled);
            number("dives_lost", divesLost);
            number("dive_streak", longest);
            number("stores", stores);
            number("events", events);
            number("choices", choices);
            number("scrap_spent", spent);
            number("scrap_sold", sold);
            number("crew_gained", crewGained);
            number("crew_lost", crewLost);
            put("sector_ticks", Join(sectorTicks));
            put("sector_types", Join(types));
            for (int list = SCRAP; list <= SALES; ++list) put(SECTOR_KEYS[list], Join(numbers[list]));
            put("sector_jumps", Join(counts(sectorJumps)));
            put("sector_fights", Join(counts(sectorFights)));
            put("sector_dives", Join(counts(sectorDives)));
            put(SECTOR_KEYS[HULL], Join(numbers[HULL]));
            put(SECTOR_KEYS[DAMAGE], Join(numbers[DAMAGE]));
            put(SECTOR_KEYS[REPAIRED], Join(numbers[REPAIRED]));
            number("kills_hull", g_killsHull);
            number("kills_crew", g_killsCrew);
            if (l.valid)
            {
                number("hull", l.hull);
                number("hull_max", l.hullMax);
                number("scrap", l.scrap);
                number("fuel", l.fuel);
                number("missiles", l.missiles);
                number("drone_parts", l.droneParts);
                number("reactor", l.reactor);
                std::vector<std::string> systems;
                for (const auto &s : l.systems) systems.push_back(ShipSystem::SystemIdToName(s.first) + "=" + std::to_string(s.second));
                put("systems", Join(systems));
                put("weapons", Join(l.held.weapons));
                put("drones", Join(l.held.drones));
                put("augments", Join(l.held.augments));
                put("cargo", Join(l.held.cargo));
                put("crew", Join(l.species));
                for (const auto *list : {&l.held.weapons, &l.held.drones, &l.held.augments, &l.held.cargo})
                {
                    equipment.insert(list->begin(), list->end());
                }
                put("equipment", Join(std::vector<std::string>(equipment.begin(), equipment.end())));
            }
            put("items", Join(items, '\n'));
            std::vector<std::string> levels;
            for (const auto &u : upgrades) levels.push_back(u.first + "=" + std::to_string(u.second));
            put("upgrades", Join(levels));
            put("death", g_death);
            put("killer", g_killer);
            number("flagship_phase", g_flagship);
            return out;
        }
    }
}

HOOK_METHOD_PRIORITY(ChoiceBox, GetChoice, -9000, () -> int)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ChoiceBox::GetChoice -> Begin (RewindIndex.cpp)\n")
    Rewind::Input::BeforeChoice(this);   // (a playback: the demo's choice of this tick is the one taken)
    int choice = super();
    if (choice >= 0)
    {
        Rewind::Input::NoteChoice(this, choice);
        Rewind::Index::NoteChoice(this, choice);
        Rewind::Recorder::NoteChoice(this);
    }
    return choice;
}
