#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

// The check of a save before FTL loads it. A demo holds its run's saves (INIT: the run's start, each checkpoint, each
// continued session), and FTL's own loader reads them as it reads the player's: trusting every count, text length,
// name and number in the file. A demo is anyone's, so its saves are read here first, by a reader of FTL 1.6's save
// format (file format 11) that takes nothing on trust: every count within what a ship or a sector can have, every
// text within the file, every ship, drone, weapon and augment one the game's data has, every room and square one of
// a ship in the save, the rooms and doors counted from the ship's layout as FTL counts them, and the file read to its
// exact end (or to the seeds Rewind adds after it, RewindSeeds.cpp). A save that fails is not written for FTL: its
// demo doesn't play.
//
// The format's order is FTL's loader's (WorldManager::LoadGame and what it calls); the limits are wider than any real
// save's (tools/test-savecheck.ps1 reads thousands of them) and far narrower than what would trouble the loader.
namespace Rewind
{
    namespace Save
    {
        namespace
        {
            struct Layout
            {
                std::vector<int> squares;    // each room's
                int doors = 0;
                bool known = false;
            };

            struct Ship
            {
                const Layout *layout = nullptr;
                int capacity[16] = {0};      // each system's (its first room's)
                std::vector<int> artillery;  // each artillery's capacity
                int weapons = 0;
                std::vector<std::string> drones;   // their types
            };

            struct Place
            {
                int room, square;
            };

            struct Reader
            {
                const std::string &b;
                size_t at = 0;
                std::string problem;
                std::vector<Place> places;         // rooms and squares named, checked against the ships at the end
                std::vector<const Layout *> ships;

                explicit Reader(const std::string &bytes) : b(bytes) {}
                bool Ok() const { return problem.empty(); }
                void Fail(const std::string &what)
                {
                    if (problem.empty()) problem = what + " (at byte " + std::to_string(at) + ")";
                }
                int Int(int low, int high, const char *what)
                {
                    if (!Ok()) return low > 0 ? low : 0;
                    if (b.size() - at < 4)
                    {
                        Fail("it is cut off");
                        return low > 0 ? low : 0;
                    }
                    const uint8_t *p = (const uint8_t *)b.data() + at;
                    int v = (int)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24);
                    if (v < low || v > high)
                    {
                        Fail(std::string(what) + " is " + std::to_string(v));
                        return low > 0 ? low : 0;
                    }
                    at += 4;
                    return v;
                }
                int Any() { return Int(INT32_MIN, INT32_MAX, "a number"); }
                void Ints(int n)
                {
                    for (int i = 0; i < n && Ok(); ++i) Any();
                }
                bool Flag() { return Int(0, 1, "a flag") != 0; }
                int Count(int most, const char *what) { return Int(0, most, what); }
                std::string Text(int most = 256)
                {
                    int n = Int(0, most, "a text's length");
                    if (!Ok()) return std::string();
                    if (b.size() - at < (size_t)n)
                    {
                        Fail("a text is cut off");
                        return std::string();
                    }
                    std::string s = b.substr(at, (size_t)n);
                    at += (size_t)n;
                    return s;
                }
                void Anim()
                {
                    Flag();
                    Flag();
                    Ints(5);
                }
            };

            // A ship's layout, as FTL reads data/<name>.txt: its rooms' squares and the number of its doors.
            const Layout &LayoutOf(const std::string &name)
            {
                static std::map<std::string, Layout> known;
                auto found = known.find(name);
                if (found != known.end()) return found->second;
                Layout &layout = known[name];
                bool plain = !name.empty() && name.size() <= 64;
                for (char c : name) plain = plain && (std::isalnum((unsigned char)c) || c == '_');
                if (!plain) return layout;
                size_t size = 0;
                char *text = G_->GetResources()->LoadFromResourceFile("data/" + name + ".txt", size, nullptr);
                if (!text || size == 0 || size > (1u << 20)) return layout;
                std::vector<std::string> lines;
                std::string line;
                for (size_t i = 0; i <= size; ++i)
                {
                    char c = i < size ? text[i] : '\n';
                    if (c == '\r') continue;
                    if (c != '\n')
                    {
                        line += c;
                        continue;
                    }
                    while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();
                    lines.push_back(line);
                    line.clear();
                }
                bool ok = true;
                for (size_t i = 0; i < lines.size(); ++i)
                {
                    if (lines[i] == "ROOM" && i + 5 < lines.size())
                    {
                        int w = std::atoi(lines[i + 4].c_str()), h = std::atoi(lines[i + 5].c_str());
                        ok = ok && w > 0 && h > 0 && w * h <= 64;
                        layout.squares.push_back(w * h);
                        i += 5;
                    }
                    else if (lines[i] == "DOOR" && i + 5 < lines.size())
                    {
                        ++layout.doors;
                        i += 5;
                    }
                }
                layout.known = ok && !layout.squares.empty() && layout.squares.size() <= 128 && layout.doors <= 512;
                return layout;
            }

            bool Race(const std::string &name)
            {
                static const char *const RACES[] = {"human", "engi", "mantis", "rock", "crystal", "energy", "slug", "anaerobic",
                                                    "ghost", "battle", "repair", "boarder", "boarder_ion"};
                for (const char *race : RACES)
                {
                    if (name == race) return true;
                }
                return false;
            }

            void Crew(Reader &r)
            {
                r.Text();
                const std::string race = r.Text(64);
                if (r.Ok() && !Race(race)) r.Fail("a crew member's race isn't one the game has");
                r.Flag();
                r.Any();
                r.Ints(2);
                Place place;
                place.room = r.Int(-1, 255, "a crew member's room");
                place.square = r.Int(-1, 255, "a crew member's square");
                r.places.push_back(place);
                r.Flag();
                r.Ints(2);
                // (Each picks one of the race's colours: FTL takes the number as it comes, and crashed on a large one.)
                for (int n = r.Count(64, "a crew member's tints"); n > 0 && r.Ok(); --n) r.Int(0, 15, "a crew member's tint");
                r.Flag();
                place.square = r.Int(-1, 255, "a crew member's square");
                place.room = r.Int(-1, 255, "a crew member's room");
                r.places.push_back(place);
                r.Ints(6);
                r.Flag();
                r.Ints(5);
                r.Ints(6);
                for (int i = 0; i < 12; ++i) r.Flag();
                r.Flag();
                r.Anim();
                r.Flag();
                if (race == "crystal") r.Ints(3);
            }

            int System(Reader &r)
            {
                int capacity = r.Int(0, 8, "a system's capacity");
                if (capacity > 0)
                {
                    r.Int(0, 8, "a system's power");
                    r.Int(0, 8, "a system's damage");
                    r.Int(-1, 100, "a system's ion damage");
                    r.Ints(3);
                    r.Int(0, 8, "a system's battery power");
                    r.Int(0, 8, "a system's hack level");
                    r.Flag();
                    r.Ints(3);
                }
                return capacity;
            }

            void Damage(Reader &r)
            {
                r.Ints(7);
                r.Flag();
                r.Int(-1, 1, "a shot's owner");
                r.Any();
                r.Flag();
                r.Flag();
                r.Ints(2);
            }

            void Projectile(Reader &r)
            {
                int kind = r.Int(0, 6, "a projectile's kind");
                if (kind == 0 || !r.Ok()) return;
                r.Ints(8);
                r.Int(-1, 1, "a projectile's owner");
                r.Any();
                Damage(r);
                r.Any();
                r.Int(-1, 1, "a projectile's space");
                r.Int(-1, 1, "a projectile's space");
                r.Int(-1, 1, "a projectile's target");
                r.Flag();
                r.Text();
                r.Text();
                r.Anim();
                r.Anim();
                r.Ints(2);
                r.Flag();
                r.Flag();
                r.Text();
                r.Text();
                r.Text();
                r.Any();
                r.Flag();
                r.Flag();
                r.Any();
                r.Flag();
                if (kind == 1) r.Ints(2);
                else if (kind == 4)
                {
                    r.Ints(4);
                    r.Flag();
                }
                else if (kind == 5)
                {
                    r.Ints(20);
                    for (int i = 0; i < 5; ++i) r.Flag();
                }
                else if (kind == 6)
                {
                    r.Ints(5);
                    r.Anim();
                }
            }

            void Pod(Reader &r, const std::string &type)
            {
                r.Any();
                r.Int(-1, 1, "a drone's space");
                r.Int(-1, 1, "a drone's space");
                r.Ints(12);
                r.Ints(6);
                r.Any();
                r.Ints(7);
                r.Anim();
                if (type == "BOARDER")
                {
                    r.Ints(7);
                    Place place;
                    place.room = r.Int(-1, 255, "a boarding drone's room");
                    place.square = r.Int(-1, 255, "a boarding drone's square");
                    r.places.push_back(place);
                }
                else if (type == "HACKING")
                {
                    r.Ints(4);
                    r.Anim();
                    r.Anim();
                }
                else if (type == "COMBAT" || type == "BEAM" || type == "SHIP_REPAIR") r.Ints(5);
                else if (type == "SHIELD") r.Any();
                else if (type != "DEFENSE") r.Fail("a drone of a kind that flies none");
            }

            void WeaponModule(Reader &r)
            {
                r.Ints(6);
                for (int n = r.Count(16, "a weapon's targets"); n > 0 && r.Ok(); --n) r.Ints(2);
                for (int n = r.Count(16, "a weapon's targets"); n > 0 && r.Ok(); --n) r.Ints(2);
                r.Flag();
                r.Flag();
                r.Int(-1, 1, "a weapon's target");
                r.Anim();
                r.Any();
                r.Flag();
                r.Flag();
                r.Any();
                r.Anim();
                r.Any();
                for (int n = r.Count(64, "a weapon's shots"); n > 0 && r.Ok(); --n) Projectile(r);
            }

            // A drone's type by its blueprint ("" if the game has none of that name).
            std::string DroneType(const std::string &name)
            {
                BlueprintManager *blueprints = G_->GetBlueprints();
                auto found = blueprints->droneBlueprints.find(name);
                return found == blueprints->droneBlueprints.end() ? std::string() : found->second.typeName;
            }

            Ship ReadShip(Reader &r, bool player)
            {
                Ship ship;
                BlueprintManager *blueprints = G_->GetBlueprints();
                const std::string name = r.Text(64);
                r.Text();
                r.Text(64);
                if (!r.Ok()) return ship;
                auto blueprint = blueprints->shipBlueprints.find(name);
                if (blueprint == blueprints->shipBlueprints.end() || (player && name.compare(0, 12, "PLAYER_SHIP_") != 0))
                {
                    r.Fail("a ship the game has none of");
                    return ship;
                }
                const Layout &layout = LayoutOf(blueprint->second.layoutFile);
                if (!layout.known)
                {
                    r.Fail("a ship without a layout");
                    return ship;
                }
                ship.layout = &layout;
                r.ships.push_back(&layout);
                for (int n = r.Count(16, "the starting crew"); n > 0 && r.Ok(); --n)
                {
                    if (!Race(r.Text(64))) r.Fail("a crew member's race isn't one the game has");
                    r.Text();
                }
                r.Flag();
                r.Any();
                r.Flag();
                r.Any();
                r.Int(0, 1000, "the hull");
                r.Int(0, 100000, "the fuel");
                r.Int(0, 100000, "the drone parts");
                r.Int(0, 100000, "the missiles");
                r.Int(-100000, 10000000, "the scrap");
                for (int n = r.Count(64, "the crew"); n > 0 && r.Ok(); --n) Crew(r);
                r.Int(0, 64, "the reactor's power");   // (FTL hung on a negative one)
                // The systems in FTL's order, each once, the artillery as often as the ship's blueprint has rooms for it.
                size_t artillery = 1;
                auto info = blueprint->second.systemInfo.find(11);
                if (info != blueprint->second.systemInfo.end())
                    artillery = std::max<size_t>(1, std::max(info->second.location.size(), info->second.weapon.size()));
                if (artillery > 8)
                {
                    r.Fail("a ship with too much artillery");
                    return ship;
                }
                for (int id = 0; id < 16 && r.Ok(); ++id)
                {
                    ship.capacity[id] = System(r);
                    if (id != 11) continue;
                    ship.artillery.push_back(ship.capacity[id]);
                    for (size_t k = 1; k < artillery && r.Ok(); ++k) ship.artillery.push_back(System(r));
                }
                if (ship.capacity[13] > 0) r.Ints(3);   // the clone bay
                if (ship.capacity[12] > 0)             // the battery
                {
                    r.Flag();
                    r.Ints(2);
                }
                r.Ints(4);                             // the shields
                r.Flag();
                r.Any();
                r.Flag();
                r.Any();
                r.Flag();
                r.Any();
                r.Ints(2);
                if (ship.capacity[10] > 0) r.Ints(4);   // the cloak
                for (size_t room = 0; room < layout.squares.size() && r.Ok(); ++room)
                {
                    r.Int(0, 100, "a room's oxygen");
                    r.Ints(3 * layout.squares[room]);
                    r.Int(-2, layout.squares[room], "a station's square");
                    r.Int(0, 4, "a station's direction");
                }
                for (int n = r.Count(256, "the breaches"); n > 0 && r.Ok(); --n)
                {
                    r.Int(0, 100, "a breach's place");
                    r.Int(0, 100, "a breach's place");
                    r.Any();
                }
                for (int door = 0; door < layout.doors && r.Ok(); ++door)
                {
                    r.Ints(3);
                    r.Flag();
                    r.Flag();
                    r.Ints(2);
                }
                r.Any();
                for (int n = r.Count(64, "the lockdown crystals"); n > 0 && r.Ok(); --n)
                {
                    r.Ints(5);
                    r.Flag();
                    r.Flag();
                    r.Any();
                    r.Flag();
                    r.Int(-1, (int)layout.squares.size() - 1, "a crystal's room");
                    r.Ints(2);
                }
                ship.weapons = r.Count(16, "the weapons");
                for (int n = ship.weapons; n > 0 && r.Ok(); --n)
                {
                    if (blueprints->weaponBlueprints.find(r.Text(64)) == blueprints->weaponBlueprints.end() && r.Ok())
                        r.Fail("a weapon the game has none of");
                    r.Flag();
                }
                for (int n = r.Count(16, "the drones"); n > 0 && r.Ok(); --n)
                {
                    const std::string type = DroneType(r.Text(64));
                    if (r.Ok() && type.empty()) r.Fail("a drone the game has none of");
                    ship.drones.push_back(type);
                    r.Flag();
                    r.Flag();
                    r.Ints(2);
                    Place place;
                    place.room = r.Int(-1, 255, "a drone's room");
                    place.square = r.Int(-1, 255, "a drone's square");
                    r.places.push_back(place);
                    r.Any();
                }
                for (int n = r.Count(16, "the augments"); n > 0 && r.Ok(); --n)
                {
                    if (blueprints->augmentBlueprints.find(r.Text(64)) == blueprints->augmentBlueprints.end() && r.Ok())
                        r.Fail("an augment the game has none of");
                }
                return ship;
            }

            void Extended(Reader &r, const Ship &ship)
            {
                for (const std::string &type : ship.drones)
                {
                    if (!r.Ok()) return;
                    r.Flag();
                    r.Flag();
                    if (type != "REPAIR" && type != "BATTLE") Pod(r, type);
                }
                if (ship.capacity[15] > 0)   // hacking
                {
                    r.Int(-1, 15, "the hacked system");
                    r.Any();
                    r.Flag();
                    r.Any();
                    r.Ints(2);
                    r.Flag();
                    Pod(r, "HACKING");
                }
                if (ship.capacity[14] > 0) r.Ints(2);   // mind control
                if (ship.capacity[3] > 0)
                {
                    if (r.Int(0, 16, "the weapons' states") != ship.weapons && r.Ok()) r.Fail("the weapons' states aren't the weapons'");
                    for (int i = 0; i < ship.weapons && r.Ok(); ++i) WeaponModule(r);
                }
                for (int capacity : ship.artillery)
                {
                    if (capacity > 0 && r.Ok()) WeaponModule(r);
                }
                for (int n = r.Count(64, "the drones in space"); n > 0 && r.Ok(); --n)
                {
                    const std::string type = DroneType(r.Text(64));
                    if (r.Ok() && type.empty()) r.Fail("a drone the game has none of");
                    if (r.Ok()) Pod(r, type);
                    r.Ints(3);
                }
            }

            void Beacon(Reader &r)
            {
                BlueprintManager *blueprints = G_->GetBlueprints();
                if (r.Int(0, 1000000, "a beacon's visits") > 0)
                {
                    r.Text();
                    r.Text();
                    r.Ints(3);
                }
                r.Flag();
                if (r.Flag())
                {
                    r.Text();
                    r.Text();
                    r.Any();
                }
                r.Int(0, 3, "a beacon's fleets");
                r.Flag();
                if (!r.Flag()) return;
                for (int n = r.Count(8, "a store's shelves"); n > 0 && r.Ok(); --n)
                {
                    int kind = r.Int(0, 4, "a shelf's kind");
                    for (int i = 0; i < 3 && r.Ok(); ++i)
                    {
                        if (r.Int(-1, 1, "an item's state") < 0) continue;
                        const std::string item = r.Text(64);
                        if (!r.Ok()) return;
                        bool known = kind == 0   ? blueprints->weaponBlueprints.find(item) != blueprints->weaponBlueprints.end()
                                     : kind == 1 ? blueprints->droneBlueprints.find(item) != blueprints->droneBlueprints.end()
                                     : kind == 2 ? blueprints->augmentBlueprints.find(item) != blueprints->augmentBlueprints.end()
                                     : kind == 3 ? Race(item)
                                                 : true;
                        if (!known) r.Fail("a store's item the game has none of");
                        r.Any();
                    }
                }
                r.Ints(3);
            }

            void All(Reader &r)
            {
                BlueprintManager *blueprints = G_->GetBlueprints();
                r.Int(11, 11, "the file's format");
                r.Flag();
                r.Flag();
                r.Int(0, 2, "the difficulty");
                r.Ints(4);
                r.Text();
                r.Text(64);
                r.Int(1, 16, "the sector");
                r.Any();
                for (int n = r.Count(1024, "the run's variables"); n > 0 && r.Ok(); --n)
                {
                    r.Text(128);
                    r.Any();
                }
                Ship player = ReadShip(r, true);
                for (int n = r.Count(64, "the cargo"); n > 0 && r.Ok(); --n)
                {
                    const std::string item = r.Text(64);
                    // (A weapon, a drone, or the augment over the ship's three that waits for the player's choice
                    // of which to give up: Equipment::AddToCargo takes all three.)
                    if (r.Ok() && blueprints->weaponBlueprints.find(item) == blueprints->weaponBlueprints.end() &&
                        blueprints->droneBlueprints.find(item) == blueprints->droneBlueprints.end() &&
                        blueprints->augmentBlueprints.find(item) == blueprints->augmentBlueprints.end())
                    {
                        // (Named in the log, as far as it is plain text: a demo's bytes.)
                        std::string name;
                        for (size_t i = 0; i < item.size() && i < 32; ++i) name += item[i] >= 32 && item[i] < 127 && item[i] != '"' ? item[i] : '?';
                        r.Fail("cargo the game has none of (\"" + name + "\")");
                    }
                }
                r.Ints(5);
                int here = r.Any();
                r.Flag();
                r.Any();
                r.Text();
                r.Flag();
                r.Flag();
                r.Any();
                r.Flag();
                r.Flag();
                r.Any();
                for (int n = r.Count(256, "the sectors"); n > 0 && r.Ok(); --n) r.Flag();
                r.Int(0, 16, "the sector's number");
                r.Flag();
                int beacons = r.Count(64, "the beacons");
                if (r.Ok() && (here < 0 || here >= beacons)) r.Fail("the ship's beacon is none of the sector's");
                for (int i = 0; i < beacons && r.Ok(); ++i) Beacon(r);
                for (int n = r.Count(64, "the quests"); n > 0 && r.Ok(); --n)
                {
                    r.Text(128);
                    r.Int(0, beacons - 1, "a quest's beacon");
                }
                for (int n = r.Count(64, "the quests"); n > 0 && r.Ok(); --n) r.Text(128);
                r.Any();
                r.Any();   // the encounter
                for (int i = 0; i < 6; ++i) r.Text(128);
                r.Any();
                r.Text(8192);
                r.Any();
                for (int n = r.Count(64, "the event's choices"); n > 0 && r.Ok(); --n) r.Any();
                Ship other;
                bool met = r.Flag();
                if (met)
                {
                    r.Flag();
                    other = ReadShip(r, false);
                    r.Flag();
                    r.Flag();
                    r.Flag();
                    r.Ints(3);
                    r.Flag();
                    r.Ints(3);
                }
                r.Flag();   // the environment
                r.Flag();
                r.Flag();
                r.Int(0, 2, "the hazard's ships");
                if (r.Flag()) r.Ints(5);
                r.Ints(3);
                for (int n = r.Count(512, "the projectiles"); n > 0 && r.Ok(); --n) Projectile(r);
                if (r.Ok()) Extended(r, player);
                if (met && r.Ok()) Extended(r, other);
                r.Any();
                if (met) r.Any();
                r.Flag();
                r.Ints(4);   // the flagship
                for (int n = r.Count(256, "the flagship's rooms"); n > 0 && r.Ok(); --n) r.Any();
                if (!r.Ok()) return;
                // Every room and square named is one of a ship in the save (a boarder's is the other ship's).
                for (const Place &place : r.places)
                {
                    bool found = false;
                    for (const Layout *layout : r.ships)
                    {
                        found = found || (place.room < (int)layout->squares.size() && (place.room < 0 || place.square < layout->squares[place.room]));
                    }
                    if (!found)
                    {
                        r.Fail("a room or square that no ship in the save has");
                        return;
                    }
                }
                // The file ends here, or with the seeds Rewind adds (RewindSeeds.cpp: eight numbers, their size, RWSD),
                // and before them maybe the quests' dice (RewindQuests.cpp: a block, its size, RWQS) and before those
                // what FTL's save leaves out (RewindUnsaved.cpp: the same, RWUS).
                size_t rest = r.b.size() - r.at;
                if (rest == 0) return;
                if (rest < 40 || std::memcmp(r.b.data() + r.b.size() - 4, "RWSD", 4) != 0)
                {
                    r.Fail("there is more after the save");
                    return;
                }
                if (rest > 40)
                {
                    size_t left = rest - 40;   // the blocks, each with its size and its mark: from the last one on
                    const uint8_t *p = (const uint8_t *)r.b.data() + r.at;
                    for (const char *mark : {"RWQS", "RWUS"})
                    {
                        const bool quests = mark[2] == 'Q';
                        if (!quests && left == 0) break;   // (the quests' alone)
                        if (left < 8 || std::memcmp(p + left - 4, mark, 4) != 0)
                        {
                            r.Fail("there is more after the save");
                            return;
                        }
                        const uint32_t size = (uint32_t)p[left - 8] | (uint32_t)p[left - 7] << 8 | (uint32_t)p[left - 6] << 16 | (uint32_t)p[left - 5] << 24;
                        if (size > left - 8)
                        {
                            r.Fail("a block after the save isn't the size it says");
                            return;
                        }
                        left -= 8 + size;
                        const std::string body((const char *)p + left, size);
                        const std::string problem = quests ? Quests::CheckBlock(body, beacons) : Unsaved::CheckBlock(body);
                        if (!problem.empty())
                        {
                            r.Fail(problem);
                            return;
                        }
                    }
                    if (left != 0)
                    {
                        r.Fail("there is more after the save");
                        return;
                    }
                    r.at += rest - 40;
                }
                r.Int(1, 1, "the seeds' version");
                r.Any();
                r.Flag();
                r.Any();
                r.Int(0, 100000, "the seeds' count");
                r.Any();
                r.Int(0, 100000, "the seeds' count");
                r.Any();
                r.Int(32, 32, "the seeds' size");
            }
        }

        std::string Problem(const std::string &save)
        {
            if (save.size() < 512 || save.size() > Demo::MAX_SAVE) return "it isn't a save's size";
            if (!G_->GetBlueprints() || !G_->GetResources()) return "the game's data isn't loaded";
            Reader r(save);
            All(r);
            return r.problem;
        }
    }
}
