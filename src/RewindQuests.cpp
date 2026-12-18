#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// A quest's event across Rewind's own loads (issue #31).
//
// FTL keeps a quest in its save as a name and a beacon only. Every load makes the quest's event anew
// (StarMap::LoadGame: EventGenerator::GetBaseEvent for each quest whose beacon isn't visited yet, or is the one the
// ship is on), with whatever the dice give then. In plain FTL that happens at Save and Quit, then Continue: a quest's
// outcome may change there (a reward, and after the Continue a store). Rewind loads far more often: every checkpoint
// is the run saved and loaded again, and so is a new run's start. So in Rewind a quest's outcome could change in the
// middle of play, with no Continue of the player's.
//
// Now a quest's event stays as it was made through Rewind's own loads, and is made anew only where plain FTL makes
// it anew: at the player's own Continue. Rewind keeps, for each quest, the dice its event was made with (when it
// was added, StarMap::AddQuest, or made anew by a Continue), and a load of Rewind's own makes the event again from
// those same dice: the same event. Its dice are put back after it, as if no number was drawn.
//
// A store goes the same way. FTL keeps the store of a beacon at the beacon's event, also one a later event opened
// there (SQUAT_STORE_RESCUE: the attacker destroyed, the outpost shows its goods), and saves it with the beacon. But a
// load reads it into the beacon's event first and then puts the quest's new event in that one's place: the store is
// gone (or, where the quest's event has a store itself, another one with other goods is made). Plain FTL loses it so at
// the player's Continue; a load of Rewind's own gives it to the new event.
//
// The dice go with the run: in Rewind's variables (in the snapshots: a seek by keyframe finds them as they were) and
// in every save, a block before the seeds' trailer (RewindSeeds.cpp): a seek that loads one of the demo's saves, and
// a playback's own checkpoints, find them there. Which loads are Rewind's own: the recording says it, in each LOAD
// (Input::OwnLoad). A demo of before has no such LOAD: its quests are made anew at every load, as it recorded them.
namespace Rewind
{
    namespace Quests
    {
        static const int MAX = 64;           // quests in one sector (FTL's own save check allows as many)
        static const int NAME = 64;          // an event's name, with its end
        static const int OUTCOME = 64;
        static const char MARK[4] = {'R', 'W', 'Q', 'S'};
        static const uint32_t VERSION = 1;
        static const size_t HEADER = 12;     // version, count, the ship's beacon
        static const size_t ENTRY = 84;      // beacon, known, the dice (8 + 4), the name

        // A quest's event: its beacon, its name, the dice it was made with (known: from a roll Rewind saw), what it
        // came to (for the log). Plain data only: these live in Rewind's variables, which the snapshots hold.
        struct Kept
        {
            int32_t beacon;
            bool known;
            uint64_t r32;
            uint32_t crt;
            char name[NAME];
            char outcome[OUTCOME];
        };
        static Kept g_kept[MAX];
        static int g_keptCount = 0;

        // ---- Within one call of FTL's (no tick passes): StarMap::AddQuest, StarMap::LoadGame
        enum class Phase
        {
            None,
            Adding,
            Loading
        };
        static Phase g_phase = Phase::None;
        static Phase g_addOuter = Phase::None;   // (the phase an AddQuest came in: a load's map may add one)
        static bool g_making = false;        // a load's StarMap::GenerateMap (its beacons' events: no quests')
        static int g_depth = 0;              // GetBaseEvent within GetBaseEvent: only the outer call is a quest's
        // AddQuest: its event's roll (its first GetBaseEvent, of the quest's name).
        static char g_addName[NAME];
        static bool g_addTaken = false;
        static Random::State g_addState{};
        static LocationEvent *g_addEvent = nullptr;
        // A load: the quests its save says will be made anew, in the order StarMap::LoadGame makes them, and
        // whether this load keeps them (one of Rewind's own).
        static Kept g_expect[MAX];
        static int g_expectCount = 0, g_expectNext = 0;
        static bool g_keep = false;
        static bool g_haveBlock = false;
        static StarMap *g_loadMap = nullptr; // the map being loaded
        static Kept g_before[MAX];           // the quests before the load (for the log)
        static int g_beforeCount = 0;
        // Every event the load made, newest last (a quest's is found by its pointer at the beacon afterwards).
        struct Made
        {
            LocationEvent *event;
            Random::State state;
            bool kept;
        };
        static const int MADE = 128;
        static Made g_made[MADE];
        static int g_madeCount = 0;

        static void CopyName(char *to, const std::string &from, int size)
        {
            std::size_t n = std::min<std::size_t>(from.size(), (std::size_t)size - 1);
            std::memcpy(to, from.data(), n);
            to[n] = 0;
        }

        // A name against one kept, which has its first NAME - 1 bytes.
        static bool Same(const std::string &name, const char *kept) { return name.compare(0, (std::size_t)NAME - 1, kept) == 0; }

        // What an event came to, in a few words: its text's name, a store, a ship.
        static void Outcome(const LocationEvent *e, char *out)
        {
            std::string text = e ? e->text.data : std::string("none");
            if (e && e->store) text += ", store";
            if (e && e->ship.present) text += ", ship " + e->ship.name;
            CopyName(out, text, OUTCOME);
        }

        static int IndexOf(StarMap *map, const Location *loc)
        {
            for (std::size_t i = 0; i < map->locations.size(); ++i)
            {
                if (map->locations[i] == loc) return (int)i;
            }
            return -1;
        }

        static const Kept *Find(const Kept *list, int count, int beacon)
        {
            for (int i = 0; i < count; ++i)
            {
                if (list[i].beacon == beacon) return &list[i];
            }
            return nullptr;
        }

        // ---- The block in a save (before the seeds' trailer): its bytes, little-endian.
        static void Put32(std::string &out, uint32_t v)
        {
            for (int i = 0; i < 4; ++i) out += (char)(uint8_t)(v >> (8 * i));
        }

        static uint32_t Get32(const uint8_t *p)
        {
            return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
        }

        // The quests StarMap::LoadGame will make anew from this save, in its order (StarMap::addedQuests: those
        // whose beacon isn't visited, or is the ship's), each with its dice where they are known.
        std::string Block(StarMap *map)
        {
            if (!map) return std::string();
            const int here = IndexOf(map, map->currentLoc);
            std::string entries;
            uint32_t count = 0;
            for (const auto &quest : map->addedQuests)
            {
                const int beacon = quest.second;
                if (beacon < 0 || beacon >= (int)map->locations.size() || !map->locations[beacon]) continue;
                if (map->locations[beacon]->visited && beacon != here) continue;
                if (count >= (uint32_t)MAX) break;
                const Kept *k = Find(g_kept, g_keptCount, beacon);
                const bool known = k && k->known && Same(quest.first, k->name);
                Put32(entries, (uint32_t)beacon);
                Put32(entries, known ? 1u : 0u);
                Put32(entries, known ? (uint32_t)k->r32 : 0u);
                Put32(entries, known ? (uint32_t)(k->r32 >> 32) : 0u);
                Put32(entries, known ? k->crt : 0u);
                char name[NAME] = {0};
                CopyName(name, quest.first, NAME);
                entries.append(name, NAME);
                ++count;
            }
            std::string out;
            Put32(out, VERSION);
            Put32(out, count);
            Put32(out, (uint32_t)here);
            out += entries;
            Put32(out, (uint32_t)out.size());
            out.append(MARK, 4);
            return out;
        }

        // The block's checks (a playback's saves are a demo's bytes): what is wrong with it, "" if nothing. `body`
        // is the block without its size and mark.
        static std::string Check(const uint8_t *body, std::size_t size, int beacons)
        {
            if (size < HEADER) return "the quests' block is too short";
            const uint32_t version = Get32(body), count = Get32(body + 4);
            const int32_t here = (int32_t)Get32(body + 8);
            if (version != VERSION) return "the quests' block is of another version";
            if (count > (uint32_t)MAX || size != HEADER + count * ENTRY) return "the quests' block doesn't hold what it says";
            if (here < -1 || (beacons >= 0 && here >= beacons)) return "the quests' block names a beacon the sector doesn't have";
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint8_t *e = body + HEADER + i * ENTRY;
                const int32_t beacon = (int32_t)Get32(e);
                if (beacon < 0 || (beacons >= 0 && beacon >= beacons)) return "the quests' block names a beacon the sector doesn't have";
                if (Get32(e + 4) > 1) return "the quests' block has a flag that is neither 0 nor 1";
                const char *name = (const char *)(e + 20);
                // (Any bytes, as the save's own list of quests has them: a mod's event names may have spaces and more.)
                const void *end = std::memchr(name, 0, NAME);
                if (!end || end == name) return "a quest's name in the quests' block has no end";
            }
            return std::string();
        }

        std::string CheckBlock(const std::string &bytes, int beacons)
        {
            return Check((const uint8_t *)bytes.data(), bytes.size(), beacons);
        }

        // The block of a save file, read before its load (WorldManager::LoadGame): `tail` bytes from its end are the
        // seeds' trailer.
        static bool ReadBlock(const std::string &file, std::size_t tail)
        {
            g_expectCount = 0;
            std::string bytes;
            if (!Demo::ReadFile(file, bytes) || bytes.size() < tail + 8) return false;
            const std::size_t at = bytes.size() - tail - 8;
            const uint8_t *p = (const uint8_t *)bytes.data();
            if (std::memcmp(p + at + 4, MARK, 4) != 0) return false;
            const uint32_t size = Get32(p + at);
            if (size > at || size > HEADER + MAX * ENTRY) return false;
            const uint8_t *body = p + at - size;
            if (!Check(body, size, -1).empty()) return false;
            const uint32_t count = Get32(body + 4);
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint8_t *e = body + HEADER + i * ENTRY;
                Kept &k = g_expect[g_expectCount++];
                k.beacon = (int32_t)Get32(e);
                k.known = Get32(e + 4) == 1;
                k.r32 = (uint64_t)Get32(e + 8) | (uint64_t)Get32(e + 12) << 32;
                k.crt = Get32(e + 16);
                std::memcpy(k.name, e + 20, NAME);
                k.name[NAME - 1] = 0;
                k.outcome[0] = 0;
            }
            return true;
        }

        void BeforeLoad(const std::string &file, bool trailer, bool keep)
        {
            // (The seeds' trailer: eight numbers, its size and its mark, 40 bytes.)
            g_haveBlock = trailer && ReadBlock(file, 40);
            if (!g_haveBlock) g_expectCount = 0;
            g_expectNext = 0;
            g_keep = keep;
            std::memcpy(g_before, g_kept, sizeof(Kept) * (std::size_t)g_keptCount);
            g_beforeCount = g_keptCount;
            int known = 0;
            for (int i = 0; i < g_expectCount; ++i) known += g_expect[i].known ? 1 : 0;
            if (g_expectCount || g_keep)
                Log("Quests: a load %s; its save has %s (%d quests to make again, the dice of %d known)",
                    g_keep ? "of Rewind's own: the quests keep their events" : "of the player's: the quests are made anew, as plain FTL makes them",
                    g_haveBlock ? "the quests' dice" : "no quests' dice", g_expectCount, known);
        }

        // ---- EventGenerator::GetBaseEvent, around FTL's own
        struct Call
        {
            bool outer = false;
            bool add = false;
            bool load = false;
            bool kept = false;
            LocationEvent *storeFrom = nullptr;   // the beacon's event of before, with its store
            Random::State state{};
            Random::State saved{};
        };

        static Call BeforeEvent(const std::string &name)
        {
            Call c;
            c.outer = g_depth++ == 0;
            if (!c.outer || g_phase == Phase::None || (g_phase == Phase::Loading && g_making)) return c;
            if (g_phase == Phase::Adding)
            {
                if (!g_addTaken && Same(name, g_addName))
                {
                    c.add = true;
                    c.state = Random::Get();
                }
                return c;
            }
            c.load = true;
            c.state = Random::Get();
            if (g_expectNext < g_expectCount && Same(name, g_expect[g_expectNext].name))
            {
                const Kept &k = g_expect[g_expectNext++];
                if (g_keep && g_loadMap && k.beacon >= 0 && k.beacon < (int)g_loadMap->locations.size())
                {
                    // (The beacons and their stores are read before the quests.)
                    Location *loc = g_loadMap->locations[k.beacon];
                    if (loc && loc->event && loc->event->pStore) c.storeFrom = loc->event;
                }
                if (g_keep && k.known)
                {
                    c.saved = c.state;
                    c.state = Random::State{k.r32, k.crt};
                    Random::Set(c.state);
                    c.kept = true;
                }
            }
            return c;
        }

        static void AfterEvent(const Call &c, LocationEvent *event)
        {
            --g_depth;
            if (c.add)
            {
                g_addTaken = true;
                g_addState = c.state;
                g_addEvent = event;
            }
            if (c.load)
            {
                // (A kept one draws no number: the dice go on as they were before it.)
                if (c.kept) Random::Set(c.saved);
                if (c.storeFrom && event && event != c.storeFrom && !event->pStore)
                {
                    event->pStore = c.storeFrom->pStore;
                    c.storeFrom->pStore = nullptr;
                    Log("Quests: the beacon's store stays, with the quest's event made again");
                }
                g_made[g_madeCount % MADE] = Made{event, c.state, c.kept};
                ++g_madeCount;
            }
        }

        static const Made *MadeFor(const LocationEvent *event)
        {
            const int n = std::min(g_madeCount, MADE);
            for (int i = 1; i <= n; ++i)
            {
                const Made &m = g_made[(g_madeCount - i) % MADE];
                if (m.event == event) return &m;
            }
            return nullptr;
        }

        // ---- StarMap::LoadGame: the quests' events as the load made them (or kept them).
        static void AfterLoad(StarMap *map)
        {
            Kept fresh[MAX];
            int count = 0, kept = 0, made = 0, changed = 0;
            for (std::size_t i = 0; i < map->locations.size() && count < MAX; ++i)
            {
                Location *loc = map->locations[i];
                if (!loc || !loc->questLoc || !loc->event) continue;
                const Made *m = MadeFor(loc->event);
                const Kept *before = Find(g_before, g_beforeCount, (int)i);
                Kept &k = fresh[count++];
                k.beacon = (int32_t)i;
                CopyName(k.name, std::string(), NAME);
                for (const auto &quest : map->addedQuests)
                {
                    if (quest.second == (int)i) CopyName(k.name, quest.first, NAME);
                }
                if (m)
                {
                    k.known = true;
                    k.r32 = m->state.r32;
                    k.crt = m->state.crt;
                }
                else if (before)
                {
                    k.known = before->known;
                    k.r32 = before->r32;
                    k.crt = before->crt;
                }
                else k.known = false;
                Outcome(loc->event, k.outcome);
                const bool differs = before && std::strcmp(before->name, k.name) == 0 && std::strcmp(before->outcome, k.outcome) != 0;
                if (m && m->kept) ++kept;
                else if (m) ++made;
                if (differs) ++changed;
                if (m)
                    Log("Quests: beacon %d's %s %s: %s%s%s", (int)i, k.name, m->kept ? "kept" : "made anew", k.outcome,
                        differs ? (m->kept ? " (CHANGED from " : " (was ") : "", differs ? (std::string(before->outcome) + ")").c_str() : "");
            }
            std::memcpy(g_kept, fresh, sizeof(Kept) * (std::size_t)count);
            g_keptCount = count;
            if (g_keep && changed) Log("Quests: a load of Rewind's own CHANGED %d quests' events", changed);
            (void)made;
            (void)kept;
        }

        // ---- StarMap::AddQuest: the quest's event, rolled now, at its beacon.
        static void AfterAdd(StarMap *map, const std::string &name, bool added)
        {
            if (!added || !g_addTaken || !g_addEvent) return;
            for (std::size_t i = 0; i < map->locations.size(); ++i)
            {
                Location *loc = map->locations[i];
                if (!loc || loc->event != g_addEvent) continue;
                Kept *k = nullptr;
                for (int j = 0; j < g_keptCount; ++j)
                {
                    if (g_kept[j].beacon == (int)i) k = &g_kept[j];
                }
                if (!k && g_keptCount < MAX) k = &g_kept[g_keptCount++];
                if (!k) return;
                k->beacon = (int32_t)i;
                k->known = true;
                k->r32 = g_addState.r32;
                k->crt = g_addState.crt;
                CopyName(k->name, name, NAME);
                Outcome(loc->event, k->outcome);
                Log("Quests: %s added at beacon %d: %s", k->name, (int)i, k->outcome);
                return;
            }
        }

        // A new sector's map: the quests of the one before are gone (a quest put off to it is added again).
        static void NewMap()
        {
            if (g_keptCount) Log("Quests: a new sector's map: the %d quests of the one before are gone", g_keptCount);
            g_keptCount = 0;
        }

        // (Tests: the quests as they stand, a line each.)
        std::string List()
        {
            std::string out;
            for (int i = 0; i < g_keptCount; ++i)
            {
                out += (out.empty() ? "" : "; ") + std::string("beacon ") + std::to_string(g_kept[i].beacon) + " " + g_kept[i].name + ": " +
                       g_kept[i].outcome + (g_kept[i].known ? "" : " (dice unknown)");
            }
            return out.empty() ? std::string("no quests") : out;
        }

        // The hooks' side (below).
        void EnterAdd(const std::string &name)
        {
            g_addOuter = g_phase;
            g_phase = Phase::Adding;
            CopyName(g_addName, name, NAME);
            g_addTaken = false;
            g_addEvent = nullptr;
        }
        void LeaveAdd(StarMap *map, const std::string &name, bool added)
        {
            g_phase = g_addOuter;
            AfterAdd(map, name, added);
        }
        void EnterLoad(StarMap *map)
        {
            g_phase = Phase::Loading;
            g_loadMap = map;
            g_madeCount = 0;
            g_expectNext = 0;
        }
        void LeaveLoad(StarMap *map)
        {
            g_phase = Phase::None;
            g_loadMap = nullptr;
            if (g_keep && g_expectNext < g_expectCount)
                Log("Quests: the load made %d of the %d quests its save names (the rest kept their dice for a later load)", g_expectNext, g_expectCount);
            AfterLoad(map);
            g_keep = false;
            g_expectCount = g_expectNext = 0;
        }
        bool Loading() { return g_phase == Phase::Loading; }
        Call Before(const std::string &name) { return BeforeEvent(name); }
        void After(const Call &c, LocationEvent *e) { AfterEvent(c, e); }
        void Sector() { NewMap(); }
        void Making(bool on) { g_making = on; }
    }
}

HOOK_METHOD_PRIORITY(EventGenerator, GetBaseEvent, -9000, (const std::string &name, int worldLevel, bool ignoreUnique, int seed) -> LocationEvent *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> EventGenerator::GetBaseEvent -> Begin (RewindQuests.cpp)\n")
    if (!Rewind::Tick::Fixed()) return super(name, worldLevel, ignoreUnique, seed);
    Rewind::Quests::Call call = Rewind::Quests::Before(name);
    LocationEvent *event = super(name, worldLevel, ignoreUnique, seed);
    Rewind::Quests::After(call, event);
    return event;
}

HOOK_METHOD_PRIORITY(StarMap, AddQuest, -9000, (const std::string &questEvent, bool force) -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::AddQuest -> Begin (RewindQuests.cpp)\n")
    if (!Rewind::Tick::Fixed()) return super(questEvent, force);
    const std::string name = questEvent;   // (the caller's string may be the event's own, gone after)
    Rewind::Quests::EnterAdd(name);
    bool added = super(questEvent, force);
    Rewind::Quests::LeaveAdd(this, name, added);
    return added;
}

HOOK_METHOD_PRIORITY(StarMap, LoadGame, -8000, (int fh) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::LoadGame -> Begin (RewindQuests.cpp)\n")
    if (!Rewind::Tick::Fixed()) return super(fh);
    Rewind::Quests::EnterLoad(this);
    Location *current = super(fh);
    Rewind::Quests::LeaveLoad(this);
    return current;
}

// A new sector's map: the quests of the one before are gone. (One made again by a load (Windows: Linux's FTL has it
// inlined in StarMap::LoadGame) makes its beacons' events: none of them is a quest's.)
HOOK_METHOD_PRIORITY(StarMap, GenerateMap, 2000, (bool tutorial, bool seed) -> Location *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> StarMap::GenerateMap -> Begin (RewindQuests.cpp)\n")
    if (!Rewind::Tick::Fixed()) return super(tutorial, seed);
    if (!Rewind::Quests::Loading())
    {
        Rewind::Quests::Sector();
        return super(tutorial, seed);
    }
    Rewind::Quests::Making(true);
    Location *current = super(tutorial, seed);
    Rewind::Quests::Making(false);
    return current;
}
