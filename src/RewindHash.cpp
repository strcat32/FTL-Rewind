#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstring>
#include <string>

// A hash of the game's state after a tick: two runs of the same recording must give the same hash at every tick.
// It is made of parts, so a difference shows where it started:
// - random: the generators (any difference in the logic soon changes how many numbers are drawn);
// - ship, enemy: hull, resources, systems (power, damage, ion, hacking), shields, oxygen, fires, doors;
// - crew: everyone on board either ship, where they are and how they are;
// - weapons, drones: charge, power, targets; the drones out in space;
// - shots: the projectiles in flight;
// - map: the beacon, the sector, the rebel fleet;
// - gui: the pause flags, and which windows are open.
namespace Rewind
{
    namespace Hash
    {

        struct Fnv
        {
            uint64_t value = 1469598103934665603ULL;
            FILE *dump = nullptr;           // set: every field is also written out, "<part> <where> <field> = <value>"
            const char *part = "";
            const char *what = nullptr;     // which crew member, system, door... (its text only for a dump)
            int index = 0;

            void Bytes(const void *data, size_t size)
            {
                const uint8_t *p = (const uint8_t *)data;
                for (size_t i = 0; i < size; ++i)
                {
                    value ^= p[i];
                    value *= 1099511628211ULL;
                }
            }

            void At(const char *place, int number)
            {
                what = place;
                index = number;
            }
            void Nowhere() { what = nullptr; }

            void Line(const char *name, const std::string &text)
            {
                const std::string where = what ? std::string(what) + " " + std::to_string(index) : std::string("-");
                fprintf(dump, "%s %s %s = %s\n", part, where.c_str(), name, text.c_str());
            }
            static std::string Text(int v) { return std::to_string(v); }
            static std::string Text(unsigned v) { return std::to_string(v); }
            static std::string Text(bool v) { return v ? "true" : "false"; }
            static std::string Text(uint64_t v) { return std::to_string(v); }
            static std::string Text(float v)
            {
                char text[48];
                uint32_t bits;
                std::memcpy(&bits, &v, sizeof bits);
                std::snprintf(text, sizeof text, "%.9g (%08x)", v, bits);
                return text;
            }
            static std::string Text(const Point &v) { return Text(v.x) + "," + Text(v.y); }
            static std::string Text(const Pointf &v) { return Text(v.x) + ", " + Text(v.y); }

            template <class T> void Add(const char *name, const T &v)
            {
                Bytes(&v, sizeof(v));
                if (dump) Line(name, Text(v));
            }

            void Add(const char *name, const std::string &v)
            {
                Bytes(v.data(), v.size());
                if (dump) Line(name, "\"" + v.substr(0, 80) + "\"");
            }
        };

// A field, named by its expression.
#define FIELD(f, x) (f).Add(#x, x)

        static void AddShip(Fnv &f, ShipManager *ship)
        {
            f.Nowhere();
            if (!ship)
            {
                f.Add("no ship", -1);
                return;
            }
            FIELD(f, ship->ship.hullIntegrity.first);
            FIELD(f, ship->currentScrap);
            FIELD(f, ship->fuel_count);
            FIELD(f, ship->bDestroyed);
            FIELD(f, ship->bJumping);
            FIELD(f, ship->ship.bCloaked);
            FIELD(f, ship->tempMissileCount);
            FIELD(f, ship->tempDroneCount);
            if (ship->weaponSystem) FIELD(f, ship->weaponSystem->missile_count);
            if (ship->droneSystem) FIELD(f, ship->droneSystem->drone_count);
            int i = 0;
            for (ShipSystem *system : ship->vSystemList)
            {
                if (!system) continue;
                f.At("system", i++);
                FIELD(f, system->iSystemType);
                FIELD(f, system->powerState.first);
                FIELD(f, system->healthState.first);
                FIELD(f, system->fDamageOverTime);
                FIELD(f, system->fRepairOverTime);
                FIELD(f, system->iLockCount);
                FIELD(f, system->iHackEffect);
            }
            f.Nowhere();
            if (ship->shieldSystem)
            {
                FIELD(f, ship->shieldSystem->shields.charger);
                FIELD(f, ship->shieldSystem->shields.power.first);
                FIELD(f, ship->shieldSystem->shields.power.super.first);
            }
            if (ship->oxygenSystem)
            {
                i = 0;
                for (float level : ship->oxygenSystem->oxygenLevels)
                {
                    f.At("room", i++);
                    FIELD(f, level);
                }
            }
            f.Nowhere();
            FIELD(f, ship->fireSpreader.count);
            i = 0;
            for (int fires : ship->fireSpreader.roomCount)
            {
                f.At("room", i++);
                FIELD(f, fires);
            }
            i = 0;
            for (OuterHull *wall : ship->ship.vOuterWalls)
            {
                f.At("wall", i++);
                if (wall) FIELD(f, wall->fDamage);
            }
            i = 0;
            for (Door *door : ship->ship.vDoorList)
            {
                f.At("door", i++);
                if (!door) continue;
                FIELD(f, door->bOpen);
                FIELD(f, door->health);
            }
            i = 0;
            for (Door *door : ship->ship.vOuterAirlocks)
            {
                f.At("airlock", i++);
                if (door) FIELD(f, door->bOpen);
            }
            f.Nowhere();
        }

        static void AddCrew(Fnv &f, ShipManager *ship)
        {
            if (!ship) return;
            int i = 0;
            for (CrewMember *crew : ship->vCrewList)
            {
                f.At(ship->iShipId == 0 ? "player crew" : "enemy crew", i++);
                if (!crew) continue;
                FIELD(f, crew->x);
                FIELD(f, crew->y);
                FIELD(f, crew->health.first);
                FIELD(f, crew->iRoomId);
                FIELD(f, crew->bDead);
                FIELD(f, crew->currentShipId);
                FIELD(f, crew->intruder);
                FIELD(f, crew->bMindControlled);
                FIELD(f, crew->fStunTime);
                FIELD(f, crew->task.taskId);
                FIELD(f, crew->task.room);
            }
            f.Nowhere();
        }

        static void AddWeapons(Fnv &f, ShipManager *ship)
        {
            if (!ship || !ship->weaponSystem) return;
            int i = 0;
            for (ProjectileFactory *weapon : ship->weaponSystem->weapons)
            {
                f.At(ship->iShipId == 0 ? "player weapon" : "enemy weapon", i++);
                if (!weapon) continue;
                FIELD(f, weapon->cooldown.first);
                FIELD(f, weapon->powered);
                FIELD(f, weapon->autoFiring);
                FIELD(f, weapon->chargeLevel);
                FIELD(f, (int)weapon->targets.size());
                for (const Pointf &target : weapon->targets) FIELD(f, target);
            }
            f.Nowhere();
        }

        static void AddDrones(Fnv &f, ShipManager *ship)
        {
            if (!ship || !ship->droneSystem) return;
            int i = 0;
            for (Drone *drone : ship->droneSystem->drones)
            {
                f.At(ship->iShipId == 0 ? "player drone" : "enemy drone", i++);
                if (!drone) continue;
                FIELD(f, drone->type);
                FIELD(f, drone->powered);
                FIELD(f, drone->deployed);
                FIELD(f, drone->bDead);
            }
            f.Nowhere();
        }

        // The parts' names head the hashes file.
        enum { RANDOM, SHIP, ENEMY, CREW, WEAPONS, DRONES, SHOTS, MAP, GUI, PARTS };
        static const char *const PART_NAMES[PARTS] = {"random", "ship", "enemy", "crew", "weapons", "drones", "shots", "map", "gui"};

        static void Parts(uint64_t (&parts)[PARTS], FILE *dump = nullptr)
        {
            Fnv f[PARTS];
            for (int i = 0; i < PARTS; ++i)
            {
                f[i].dump = dump;
                f[i].part = PART_NAMES[i];
            }
            Random::State random = Random::Get();
            FIELD(f[RANDOM], random.r32);
            FIELD(f[RANDOM], random.crt);
            WorldManager *world = G_->GetWorld();
            if (world && world->bStartedGame && world->playerShip)
            {
                ShipManager *player = world->playerShip->shipManager;
                CompleteShip *enemyShip = world->playerShip->enemyShip;
                ShipManager *enemy = enemyShip ? enemyShip->shipManager : nullptr;
                AddShip(f[SHIP], player);
                AddShip(f[ENEMY], enemy);
                AddCrew(f[CREW], player);
                AddCrew(f[CREW], enemy);
                AddWeapons(f[WEAPONS], player);
                AddWeapons(f[WEAPONS], enemy);
                AddDrones(f[DRONES], player);
                AddDrones(f[DRONES], enemy);
                int i = 0;
                for (SpaceDrone *drone : world->space.drones)
                {
                    f[DRONES].At("space drone", i++);
                    if (!drone) continue;
                    FIELD(f[DRONES], drone->currentSpace);
                    FIELD(f[DRONES], drone->currentLocation);
                    FIELD(f[DRONES], drone->aimingAngle);
                    FIELD(f[DRONES], drone->bDead);
                }
                FIELD(f[SHOTS], (int)world->space.projectiles.size());
                i = 0;
                for (Projectile *shot : world->space.projectiles)
                {
                    f[SHOTS].At("shot", i++);
                    if (!shot) continue;
                    FIELD(f[SHOTS], shot->position);
                    FIELD(f[SHOTS], shot->target);
                    FIELD(f[SHOTS], shot->currentSpace);
                    FIELD(f[SHOTS], shot->dead);
                }
                CommandGui *gui = world->commandGui;
                if (gui)
                {
                    StarMap *map = gui->starMap;
                    if (map)
                    {
                        int here = -1;
                        for (size_t j = 0; j < map->locations.size(); ++j)
                        {
                            if (map->locations[j] == map->currentLoc) here = (int)j;
                        }
                        FIELD(f[MAP], here);
                        FIELD(f[MAP], (int)map->locations.size());
                        FIELD(f[MAP], map->worldLevel);
                        FIELD(f[MAP], map->dangerZone);
                        FIELD(f[MAP], map->bossLevel);
                        FIELD(f[MAP], map->outOfFuel);
                        FIELD(f[MAP], map->waiting.running);
                    }
                    FIELD(f[GUI], gui->bPaused);
                    FIELD(f[GUI], gui->event_pause);
                    FIELD(f[GUI], gui->menu_pause);
                    FIELD(f[GUI], gui->choiceBox.bOpen);
                    FIELD(f[GUI], (int)gui->choiceBox.choices.size());
                    if (gui->choiceBox.bOpen) FIELD(f[GUI], gui->choiceBox.mainText);   // an event's text is picked from lists
                    i = 0;
                    for (FocusWindow *window : gui->focusWindows)
                    {
                        f[GUI].At("window", i++);
                        FIELD(f[GUI], window && window->bOpen);
                    }
                }
            }
            for (int i = 0; i < PARTS; ++i) parts[i] = f[i].value;
        }

#undef FIELD

        static uint64_t Combine(const uint64_t (&parts)[PARTS])
        {
            Fnv f;
            for (uint64_t part : parts) f.Bytes(&part, sizeof part);
            return f.value;
        }

        uint64_t Now()
        {
            uint64_t parts[PARTS];
            Parts(parts);
            return Combine(parts);
        }

        // The state without its generators, which some of the game draws from every tick while nothing shows it.
        uint64_t Settled()
        {
            uint64_t parts[PARTS];
            Parts(parts);
            parts[RANDOM] = 0;
            return Combine(parts);
        }

    }
}
