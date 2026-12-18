#include "Global.h"
#include "Rewind.h"

#include <cstdint>
#include <cstring>
#include <string>

// What FTL's save leaves out, across Rewind's own loads.
//
// A checkpoint is the run saved and loaded again in the middle of play, and a load loses or changes a few things an
// uninterrupted game would have kept. Plain FTL does so at Save and Quit, then Continue, and there (the player's own
// Continue) it stays as it is. At a load of Rewind's own:
//
// - The power a system was last given (ShipSystem::lastUserPower), which FTL gives back after ion damage, a repair or a
//   limit's end (CheckForRepower). Not in the save: a load leaves the ship's starting power there. A system broken at a
//   checkpoint stayed below its power once repaired, and one switched off could switch itself on.
// - The shields' power where it is odd (one ion hit takes one bar). The load raises it bar by bar until it is the
//   save's (ShipManager::ImportShip), but shields take two at a time: from 0 to 2, past 1, to their full power, with
//   the reactor's bars the weapons needed. Now it stops before, and the odd bar is given once the ship is read (before
//   that the shields aren't locked by the ion damage yet, and FTL takes an odd bar from shields that aren't).
// - The asteroid field: for how many ships it is, and how often they come, set from the shields as the field began. A
//   load sets it up for two ships and no shields: without an enemy every second asteroid flew into an empty space,
//   and to a ship with good shields far fewer came.
// - The achievements' counts (AchievementTracker's flags): the load sets up the beacon's nebula, storm, sun, pulsar or
//   asteroids again, and FTL counts that as another such beacon (30 nebulas: an achievement of the Slug cruiser's).
//
// (A crew member dying at that moment would come back with 1 health: the recorder waits for the death,
// RewindRecorder.cpp.)
//
// The first three are written into every save, a block before the quests' one (RewindQuests.cpp): a seek loads one of
// the demo's saves, with nothing of the game before it. Which loads are Rewind's own, and that the demo's saves have the
// block, its LOADs say (Input::KeepsUnsaved). A demo of before plays as it was recorded.
namespace Rewind
{
    namespace Unsaved
    {
        static const char MARK[4] = {'R', 'W', 'U', 'S'};
        static const uint32_t VERSION = 1;
        static const int MAX = 32;             // systems of a ship
        static const std::size_t ENTRY = 12;   // a system: its type, its power, the power last given
        static const int FIELD = 14;           // the asteroids: ships, shields, three rates and three lengths (least, most)

        // The save being loaded (within one call of FTL's: no tick passes).
        struct Power
        {
            int32_t type, power, user;
        };
        static Power g_power[MAX];
        static int g_powerCount = 0;
        static int32_t g_field[FIELD];
        static bool g_fieldThere = false;
        static bool g_keep = false;            // the load under way is Rewind's own, its save has the block
        static bool g_quiet = false;           // ...and what it sets up isn't counted (the flags)
        static bool g_reading = false;         // (but the save's own flags are read)
        static ShipManager *g_importing = nullptr;   // the player's ship, while it is read (the world has it only after that)

        static void Put32(std::string &out, uint32_t v)
        {
            for (int i = 0; i < 4; ++i) out += (char)(uint8_t)(v >> (8 * i));
        }

        static uint32_t Get32(const uint8_t *p)
        {
            return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
        }

        static ShipManager *PlayerShip()
        {
            WorldManager *world = G_->GetWorld();
            return world && world->playerShip ? world->playerShip->shipManager : nullptr;
        }

        // The field's numbers, in the block's order.
        static int *FieldNumber(AsteroidGenerator &a, int i)
        {
            if (i == 0) return &a.numberOfShips;
            if (i == 1) return &a.initShields;
            RandomAmount &r = i < 8 ? a.spawnRate[(i - 2) / 2] : a.stateLength[(i - 8) / 2];
            return i % 2 ? &r.max : &r.min;
        }

        std::string Block()
        {
            ShipManager *ship = PlayerShip();
            if (!ship) return std::string();
            std::string entries;
            uint32_t count = 0;
            for (ShipSystem *s : ship->vSystemList)
            {
                if (!s || count >= (uint32_t)MAX) continue;
                Put32(entries, (uint32_t)s->iSystemType);
                Put32(entries, (uint32_t)s->powerState.first);
                Put32(entries, (uint32_t)s->lastUserPower);
                ++count;
            }
            AsteroidGenerator &a = G_->GetWorld()->space.asteroidGenerator;
            std::string out;
            Put32(out, VERSION);
            Put32(out, count);
            out += entries;
            Put32(out, a.bRunning ? 1u : 0u);
            for (int i = 0; a.bRunning && i < FIELD; ++i) Put32(out, (uint32_t)*FieldNumber(a, i));
            Put32(out, (uint32_t)out.size());
            out.append(MARK, 4);
            return out;
        }

        // The block's checks (a playback's saves are a demo's bytes): what is wrong with it, "" if nothing. `body` is
        // the block without its size and mark.
        static std::string Check(const uint8_t *body, std::size_t size)
        {
            if (size < 12) return "the block of what the save leaves out is too short";
            if (Get32(body) != VERSION) return "the block of what the save leaves out is of another version";
            const uint32_t count = Get32(body + 4);
            if (count > (uint32_t)MAX || size < 12 + count * ENTRY) return "the block of what the save leaves out doesn't hold what it says";
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint8_t *e = body + 8 + i * ENTRY;
                if (Get32(e) > 31) return "a system that isn't one, in the block of what the save leaves out";
                for (int n = 1; n < 3; ++n)
                {
                    const int32_t power = (int32_t)Get32(e + 4 * n);
                    if (power < -64 || power > 64) return "a system's power no ship has, in the block of what the save leaves out";
                }
            }
            const uint8_t *field = body + 8 + count * ENTRY;
            const uint32_t there = Get32(field);
            if (there > 1 || size != 12 + count * ENTRY + there * FIELD * 4)
                return "the block of what the save leaves out doesn't hold what it says";
            for (int i = 0; there && i < FIELD; ++i)
            {
                // (A rate is the time to the next asteroid, in milliseconds: in FTL at least half a second, but for the
                // first state's, which is 0. FTL draws a number from the least to the most.)
                const int32_t v = (int32_t)Get32(field + 4 + 4 * i);
                const int32_t least = i >= 4 && i < 8 ? 100 : 0, most = i == 0 ? 2 : i == 1 ? 64 : i < 8 ? 1000000 : 100000;
                if (v < least || v > most) return "an asteroid field no beacon has, in the block of what the save leaves out";
                if (i >= 2 && i % 2 && v < (int32_t)Get32(field + 4 * i))
                    return "an asteroid field no beacon has, in the block of what the save leaves out";
            }
            return std::string();
        }

        std::string CheckBlock(const std::string &body) { return Check((const uint8_t *)body.data(), body.size()); }

        // The block of a save file: before the quests' block, which is before the seeds' trailer (40 bytes).
        static bool ReadBlock(const std::string &file)
        {
            std::string bytes;
            if (!Demo::ReadFile(file, bytes) || bytes.size() < 40 + 8) return false;
            const uint8_t *p = (const uint8_t *)bytes.data();
            std::size_t end = bytes.size() - 40;
            if (std::memcmp(p + end - 4, "RWQS", 4) == 0)
            {
                const uint32_t quests = Get32(p + end - 8);
                if (quests > end - 8) return false;
                end -= 8 + quests;
            }
            if (end < 8 || std::memcmp(p + end - 4, MARK, 4) != 0) return false;
            const uint32_t size = Get32(p + end - 8);
            if (size > end - 8) return false;
            const uint8_t *body = p + end - 8 - size;
            if (!Check(body, size).empty()) return false;
            g_powerCount = (int)Get32(body + 4);
            for (int i = 0; i < g_powerCount; ++i)
            {
                const uint8_t *e = body + 8 + (std::size_t)i * ENTRY;
                g_power[i] = Power{(int32_t)Get32(e), (int32_t)Get32(e + 4), (int32_t)Get32(e + 8)};
            }
            const uint8_t *field = body + 8 + (std::size_t)g_powerCount * ENTRY;
            g_fieldThere = Get32(field) == 1;
            for (int i = 0; g_fieldThere && i < FIELD; ++i) g_field[i] = (int32_t)Get32(field + 4 + 4 * i);
            return true;
        }

        // The entry of a system of the ship's: the same one of its type (a ship may have two artilleries). The order of a
        // ship's systems may change at a load.
        static const Power *For(ShipManager *ship, const ShipSystem *system)
        {
            int nth = 0;
            for (ShipSystem *s : ship->vSystemList)
            {
                if (s == system) break;
                if (s && s->iSystemType == system->iSystemType) ++nth;
            }
            for (int i = 0; i < g_powerCount; ++i)
            {
                if (g_power[i].type == system->iSystemType && nth-- == 0) return &g_power[i];
            }
            return nullptr;
        }

        // Tests: as 0.71 did, the control.
        static bool Off()
        {
            return false;
        }

        // (FTL's save has no health below 1: a load brought them back.)
        bool SomeoneDying()
        {
            ShipManager *ship = G_->GetShipManager(0);
            if (!ship || Off()) return false;
            for (CrewMember *crew : ship->vCrewList)
            {
                if (crew && !crew->bDead && !crew->IsDrone() && crew->health.first <= 0.f) return true;
            }
            return false;
        }

        void BeforeLoad(const std::string &file, bool trailer, bool keep)
        {
            g_powerCount = 0;
            g_fieldThere = g_reading = false;
            g_importing = nullptr;
            if (Off()) keep = false;
            g_keep = g_quiet = keep && trailer && ReadBlock(file);
        }

        void AfterLoad()
        {
            ShipManager *ship = PlayerShip();
            if (g_keep && ship)
            {
                int given = 0, differs = 0;
                for (ShipSystem *s : ship->vSystemList)
                {
                    const Power *p = s ? For(ship, s) : nullptr;
                    if (!p) continue;
                    if (s->lastUserPower != p->user) ++given;
                    s->lastUserPower = p->user;
                    if (s->powerState.first == p->power) continue;
                    ++differs;
                    Log("Unsaved: system %d has %d power after the load, and had %d", s->iSystemType, s->powerState.first, p->power);
                }
                AsteroidGenerator &a = G_->GetWorld()->space.asteroidGenerator;
                const bool field = g_fieldThere && a.bRunning;
                for (int i = 0; field && i < FIELD; ++i) *FieldNumber(a, i) = g_field[i];
                Log("Unsaved: a load of Rewind's own: the power last given to %d systems as it was%s%s", given,
                    field ? ", the asteroid field too" : "", differs ? "; the power of some DIFFERS" : "");
            }
            g_keep = g_quiet = g_reading = false;
            g_importing = nullptr;
            g_powerCount = 0;
        }

        // ---- The hooks' side (below).
        void BeforeImport(ShipManager *ship) { g_importing = g_keep ? ship : nullptr; }

        // The ship is read: the power each system still lacks (the shields' odd bar). The weapons' and the drones' is
        // what those that are on take.
        void AfterImport()
        {
            ShipManager *ship = g_importing;
            g_importing = nullptr;
            if (!ship) return;
            PowerManager *reactor = PowerManager::GetPowerManager(0);
            for (ShipSystem *s : ship->vSystemList)
            {
                const Power *p = s && s->bNeedsPower && s->iSystemType != 3 && s->iSystemType != 4 ? For(ship, s) : nullptr;
                const int lacks = p ? p->power - s->powerState.first : 0;
                if (lacks <= 0 || p->power > s->powerState.second || reactor->currentPower.first + lacks > reactor->currentPower.second) continue;
                s->powerState.first += lacks;
                reactor->currentPower.first += lacks;
            }
        }
        bool Reading(bool on)
        {
            const bool before = g_reading;
            g_reading = on;
            return before;
        }
        bool Quiet() { return g_quiet && !g_reading; }

        // While the ship is read, a system of it.
        bool Importing(ShipSystem *s) { return g_importing && s->_shipObj.iShipId == 0; }

        // Whether raising its power from `before` went past the save's.
        bool TooFar(ShipSystem *s, int before)
        {
            const Power *p = For(g_importing, s);
            return p && before < p->power && s->powerState.first > p->power;
        }
    }
}

HOOK_METHOD_PRIORITY(ShipManager, ImportShip, -9000, (int file) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipManager::ImportShip -> Begin (RewindUnsaved.cpp)\n")
    if (iShipId == 0) Rewind::Unsaved::BeforeImport(this);
    super(file);
    if (iShipId == 0) Rewind::Unsaved::AfterImport();
}

HOOK_METHOD_PRIORITY(ShipSystem, IncreasePower, -9000, (int amount, bool force) -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipSystem::IncreasePower -> Begin (RewindUnsaved.cpp)\n")
    if (!Rewind::Unsaved::Importing(this)) return super(amount, force);
    const int power = powerState.first, battery = iBatteryPower, user = lastUserPower;
    const PowerManager reactor = *PowerManager::GetPowerManager(0);
    const bool raised = super(amount, force);
    if (!raised || !Rewind::Unsaved::TooFar(this, power)) return raised;
    powerState.first = power;
    iBatteryPower = battery;
    lastUserPower = user;
    *PowerManager::GetPowerManager(0) = reactor;
    return false;
}

// The achievements' flags as the save has them: the load's own doings aren't counted.
HOOK_METHOD_PRIORITY(ScoreKeeper, LoadGame, -9000, (int file) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ScoreKeeper::LoadGame -> Begin (RewindUnsaved.cpp)\n")
    const bool before = Rewind::Unsaved::Reading(true);
    super(file);
    Rewind::Unsaved::Reading(before);
}

HOOK_METHOD_PRIORITY(AchievementTracker, SetFlag, -9000, (const std::string &flagName) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> AchievementTracker::SetFlag -> Begin (RewindUnsaved.cpp)\n")
    if (Rewind::Unsaved::Quiet()) return;
    super(flagName);
}
