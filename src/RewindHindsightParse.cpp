// Adapted from FTL Hindsight (codeberg.org/jicka/FTL-Hindsight, v4.0.5, (c) jicka): translated to C++ and changed for
// FTL: Rewind in December 2026. Like FTL Hindsight under the GNU Affero General Public License, version 3
// (LICENSE-AGPL-3.0, COPYRIGHT.md).
#include "RewindHindsight.h"

#include <initializer_list>

// FTL Hindsight's save parser (source/parser.py of v4.0.5: Parser.parse_ftl and what it calls) for a save's bytes: the
// dict it returns, key for key and value for value, for the tracker's port (RewindHindsightTrack.cpp). Hindsight's
// quirks are kept ("(sic)"). Where parser.py reads past the file's end (its fin.read gives fewer bytes or none, and it
// goes on with zeros), this stops with "cut off at byte N"; where it raises, this stops too. Ship layouts: the game's
// (the LayoutSource) first, Hindsight's table of the vanilla ships where the game gives none.
namespace Rewind
{
    namespace Hindsight
    {
        namespace
        {
            const int64_t kMinusOne = 4294967295;   // -1 as read_int reads it

            // Python's strict UTF-8 (read_string's decode raises otherwise): no overlong forms, no surrogates, nothing
            // past U+10FFFF.
            bool Utf8(const std::string &text)
            {
                const unsigned char *p = (const unsigned char *)text.data(), *end = p + text.size();
                while (p < end)
                {
                    const unsigned c = *p++;
                    if (c < 0x80) continue;
                    int more;
                    unsigned low = 0x80, high = 0xBF;   // the next byte's range
                    if (c >= 0xC2 && c <= 0xDF)
                        more = 1;
                    else if (c >= 0xE0 && c <= 0xEF)
                    {
                        more = 2;
                        if (c == 0xE0) low = 0xA0;
                        if (c == 0xED) high = 0x9F;
                    }
                    else if (c >= 0xF0 && c <= 0xF4)
                    {
                        more = 3;
                        if (c == 0xF0) low = 0x90;
                        if (c == 0xF4) high = 0x8F;
                    }
                    else
                        return false;
                    for (int i = 0; i < more; ++i)
                    {
                        if (p == end || *p < low || *p > high) return false;
                        ++p;
                        low = 0x80;
                        high = 0xBF;
                    }
                }
                return true;
            }

            // parse_ftl's fin, and read_int, read_bool, read_string (234-246). The first problem stops the reading:
            // every read after it gives 0 or "".
            struct Reader
            {
                const std::string &bytes;
                size_t at;
                std::string problem;

                explicit Reader(const std::string &bytes) : bytes(bytes), at(0) {}
                bool Ok() const { return problem.empty(); }
                void Fail(const std::string &why)
                {
                    if (problem.empty()) problem = why;
                }
                bool Have(size_t n)
                {
                    if (!problem.empty()) return false;
                    if (bytes.size() - at >= n) return true;
                    Fail("cut off at byte " + std::to_string(at));
                    return false;
                }
                // read_int: 4 bytes, little-endian, unsigned.
                int64_t Number()
                {
                    if (!Have(4)) return 0;
                    const unsigned char *p = (const unsigned char *)bytes.data() + at;
                    at += 4;
                    return (int64_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
                }
                // read_bool: anything but 0 is true.
                bool Flag() { return Number() != 0; }
                // read_string: a length, then that many bytes of UTF-8.
                std::string Text()
                {
                    const size_t length = (size_t)Number();
                    if (!Have(length)) return std::string();
                    std::string text = bytes.substr(at, length);
                    if (!Utf8(text))
                    {
                        Fail("the text at byte " + std::to_string(at) + " isn't UTF-8");
                        return std::string();
                    }
                    at += length;
                    return text;
                }
                // fin.read(n): its bytes as they are.
                std::string Raw(size_t n)
                {
                    if (!Have(n)) return std::string();
                    at += n;
                    return bytes.substr(at - n, n);
                }
            };

            Value Int(Reader &r) { return Value::Int(r.Number()); }
            Value Bool(Reader &r) { return Value::Bool(r.Flag()); }
            Value Str(Reader &r) { return Value::Text(r.Text()); }
            // read_int for each key, in order.
            void Ints(Value &dict, Reader &r, std::initializer_list<const char *> keys)
            {
                for (const char *key : keys) dict[key] = Int(r);
            }
            void Nones(Value &dict, std::initializer_list<const char *> keys)
            {
                for (const char *key : keys) dict[key] = Value();
            }

            // ship_info (1636-2898): Hindsight's table of the vanilla ships, by the name read_ship gives it, the ship's
            // gfx name; the first entry that fits. Its tile_count is each room's tiles_x * tiles_y added up (as in every
            // entry of the table).
            struct TableShip
            {
                const char *name, *alias;   // the gfx name, and another name the same entry takes (or nullptr)
                const char *difficulty;     // only at this difficulty (the flagship's hard layouts), or at any
                int doors, artillery;       // door_count, artillery_count
                const char *rooms;          // each room's tiles_x and tiles_y
            };
            const TableShip kTable[] = {
                {"anaerobic_bomber", nullptr, nullptr, 10, 0,
                 "12 12 12 12 12 22 22 12 12 12 12"},
                {"anaerobic_cruiser", "PLAYER_SHIP_ANAEROBIC", nullptr, 26, 0,
                 "22 21 21 12 21 22 12 22 12 22 12 22 21 12 21 21"},
                {"anaerobic_cruiser_2", "PLAYER_SHIP_ANAEROBIC_2", nullptr, 34, 0,
                 "21 21 22 21 22 21 21 22 22 12 22 22 21 22 21 21 21 21"},
                {"anaerobic_scout", nullptr, nullptr, 7, 0,
                 "21 21 21 21 22 22 21"},
                {"auto_assault", nullptr, nullptr, 2, 0,
                 "12 12 12 12 12"},
                {"auto_basic", nullptr, nullptr, 4, 0,
                 "21 21 12 21 21"},
                {"boss_1", nullptr, "hard", 19, 4,
                 "21 22 12 21 12 22 22 21 22 12 12 21 22 12 21 22 21 12 21 12 12"},
                {"boss_1", nullptr, nullptr, 15, 4,
                 "21 22 12 21 12 22 22 21 22 12 12 21 22 12 21 22 21 12 21"},
                {"boss_2", nullptr, "hard", 17, 3,
                 "21 22 12 21 12 22 22 21 22 12 12 21 22 12 21 12 12"},
                {"boss_2", nullptr, nullptr, 13, 3,
                 "21 22 12 21 12 22 22 21 22 12 12 21 22 12 21"},
                {"boss_3", nullptr, "hard", 15, 2,
                 "21 22 12 21 12 22 22 21 22 12 12 12 12"},
                {"boss_3", nullptr, nullptr, 11, 2,
                 "21 22 12 21 12 22 22 21 22 12 12"},
                {"circle_bomber", nullptr, nullptr, 13, 0,
                 "12 21 21 21 12 12 21 22 21 22 21 22"},
                {"circle_cruiser", "PLAYER_SHIP_CIRCLE", nullptr, 22, 0,
                 "22 12 22 22 12 12 12 22 12 12 12 22 12 21 21 12"},
                {"circle_cruiser_2", "PLAYER_SHIP_CIRCLE_2", nullptr, 21, 0,
                 "22 21 21 12 12 12 12 22 21 21 21 21 21 12"},
                {"circle_cruiser_3", "PLAYER_SHIP_CIRCLE_3", nullptr, 23, 0,
                 "12 12 12 12 12 12 22 22 22 12 12 21 21 21 12 21 21"},
                {"circle_scout", nullptr, nullptr, 9, 0,
                 "12 22 21 12 22 21 12 21"},
                {"crystal_bomber", nullptr, nullptr, 10, 0,
                 "22 12 21 12 22 21 12 22 21"},
                {"crystal_cruiser", "PLAYER_SHIP_CRYSTAL", nullptr, 31, 0,
                 "22 22 22 21 12 12 22 12 12 22 21 21 21 22 22 12 12 22 12"},
                {"crystal_cruiser_2", "PLAYER_SHIP_CRYSTAL_2", nullptr, 20, 0,
                 "12 22 22 22 22 21 21 22 12 22 21 21 21 22 21 12"},
                {"crystal_scout", nullptr, nullptr, 5, 0,
                 "12 12 22 21 21 12"},
                {"energy_bomber_pirate", nullptr, nullptr, 9, 0,
                 "21 12 21 22 12 12 12 21"},
                {"energy_bomber", nullptr, nullptr, 9, 0,
                 "22 21 12 22 12 12 12 22"},
                {"energy_cruiser", "PLAYER_SHIP_ENERGY", nullptr, 27, 0,
                 "21 12 21 12 21 21 21 12 22 12 12 12 21 22 22 22 22 21"},
                {"energy_cruiser_2", "PLAYER_SHIP_ENERGY_2", nullptr, 23, 0,
                 "22 21 22 12 12 22 22 22 21 21 21 21 12 12 12"},
                {"energy_cruiser_3", "PLAYER_SHIP_ENERGY_3", nullptr, 28, 0,
                 "12 22 22 21 21 21 12 22 12 21 21 22 21 21 22 21 21 21"},
                {"energy_fighter_pirate", nullptr, nullptr, 7, 0,
                 "12 21 22 12 21 21 21"},
                {"energy_fighter", nullptr, nullptr, 6, 0,
                 "12 12 22 21 21 21 12"},
                {"fed_bomber", "fed_bomber_pirate", nullptr, 9, 0,
                 "21 22 21 21 12 12 22 12 12 22"},
                {"fed_cruiser", "PLAYER_SHIP_FED", nullptr, 26, 1,
                 "12 21 21 22 12 21 21 12 12 12 22 22 12 21 21 22 22 12"},
                {"fed_cruiser_2", "PLAYER_SHIP_FED_2", nullptr, 26, 1,
                 "21 12 22 12 22 21 21 21 21 21 21 12 21 21 22 22 12 21"},
                {"fed_cruiser_3", "PLAYER_SHIP_FED_3", nullptr, 33, 1,
                 "12 22 21 12 21 12 12 12 21 22 21 22 21 21 12 22 21 21 12"},
                {"fed_scout", nullptr, nullptr, 5, 0,
                 "21 22 12 21 21 12"},
                {"fed_scout_pirate", nullptr, nullptr, 5, 0,
                 "21 22 12 21 21 12"},
                {"jelly_button_pirate", nullptr, nullptr, 6, 0,
                 "12 12 12 21 12 21"},
                {"jelly_button", nullptr, nullptr, 3, 0,
                 "21 12 12 12 12"},
                {"jelly_croissant_pirate", nullptr, nullptr, 10, 0,
                 "21 21 12 12 22 22 21 21 22"},
                {"jelly_croissant", nullptr, nullptr, 7, 0,
                 "21 22 22 22 21 21 21 21"},
                {"jelly_cruiser", "PLAYER_SHIP_JELLY", nullptr, 20, 0,
                 "12 12 21 22 12 22 22 21 12 12 12 12 12 22 22"},
                {"jelly_cruiser_2", "PLAYER_SHIP_JELLY_2", nullptr, 32, 0,
                 "21 12 22 12 21 22 21 22 12 22 21 12 22 22 21 12 21 12 22 21"},
                {"jelly_cruiser_3", "PLAYER_SHIP_JELLY_3", nullptr, 28, 0,
                 "22 21 12 21 12 21 22 22 12 22 21 12 22 21 12 21"},
                {"jelly_truffle_pirate", nullptr, nullptr, 8, 0,
                 "12 21 21 12 12 21 21 12 12"},
                {"jelly_truffle", nullptr, nullptr, 7, 0,
                 "21 22 21 21 21 21 21 21"},
                {"kestral", "PLAYER_SHIP_HARD", nullptr, 26, 0,
                 "12 22 21 21 22 22 21 22 22 21 22 21 21 21 22 21 12"},
                {"kestral_2", "PLAYER_SHIP_HARD_2", nullptr, 31, 0,
                 "22 21 22 22 21 21 21 21 21 21 22 21 22 22 21"},
                {"kestral_3", "PLAYER_SHIP_HARD_3", nullptr, 32, 0,
                 "21 21 22 21 21 22 22 12 12 22 21 12 22 21 21 21 21 21"},
                {"mantis_bomber_pirate", nullptr, nullptr, 12, 0,
                 "12 12 12 12 12 12 22 22 12 12 21 21"},
                {"mantis_bomber", nullptr, nullptr, 13, 0,
                 "22 22 12 21 21 12 22 21 22 12 22 12"},
                {"mantis_cruiser", "PLAYER_SHIP_MANTIS", nullptr, 25, 0,
                 "21 21 22 22 22 22 21 12 21 12 22 12 22 22 21 22 22 21"},
                {"mantis_cruiser_2", "PLAYER_SHIP_MANTIS_2", nullptr, 29, 0,
                 "21 21 12 22 21 21 22 22 12 22 22 22 21 21 12 21 21"},
                {"mantis_cruiser_3", "PLAYER_SHIP_MANTIS_3", nullptr, 34, 0,
                 "22 22 22 22 21 12 22 12 12 21 21 12 22 22 21 22 22 22"},
                {"mantis_fighter_pirate", nullptr, nullptr, 8, 0,
                 "12 12 12 12 12 22 22 12"},
                {"mantis_fighter", nullptr, nullptr, 10, 0,
                 "12 21 21 22 21 21 21 12 21 21"},
                {"mantis_scout_pirate", nullptr, nullptr, 6, 0,
                 "21 21 12 12 21 12 21"},
                {"mantis_scout", nullptr, nullptr, 8, 0,
                 "12 21 21 22 21 21 21 12"},
                {"rebel_long_pirate", nullptr, nullptr, 11, 0,
                 "12 12 12 21 21 21 12 21 21 21"},
                {"rebel_long", nullptr, nullptr, 8, 0,
                 "12 12 12 12 22 12 22"},
                {"rebel_long_elite", nullptr, nullptr, 8, 0,
                 "12 12 12 12 22 12 22"},
                {"rebel_squat_pirate", nullptr, nullptr, 10, 0,
                 "12 12 21 21 12 22 21 12"},
                {"rebel_squat", nullptr, nullptr, 8, 0,
                 "12 21 12 12 22 21 21 21"},
                {"rock_assault", nullptr, nullptr, 9, 0,
                 "21 21 22 21 22 22 22 22 21 21"},
                {"rock_cruiser", "PLAYER_SHIP_ROCK", nullptr, 30, 0,
                 "12 12 22 22 22 12 12 21 21 12 21 21 12 12 22 22 22 12"},
                {"rock_cruiser_2", "PLAYER_SHIP_ROCK_2", nullptr, 21, 0,
                 "22 22 22 12 12 21 21 21 21 21 12 21 22 22 22 12"},
                {"rock_cruiser_3", "PLAYER_SHIP_ROCK_3", nullptr, 31, 0,
                 "22 21 21 21 12 12 12 12 22 12 12 12 22 12 21 21 21"},
                {"rock_fight_pirate", nullptr, nullptr, 8, 0,
                 "12 12 12 22 22 12 12 12"},
                {"rock_fight", nullptr, nullptr, 10, 0,
                 "22 12 12 21 21 22 21 22 22"},
                {"rock_scout_pirate", nullptr, nullptr, 6, 0,
                 "22 12 12 21 22 21"},
                {"rock_scout", nullptr, nullptr, 6, 0,
                 "12 22 12 21 22 12 12"},
                {"stealth", "PLAYER_SHIP_STEALTH", nullptr, 21, 0,
                 "12 21 21 22 21 12 21 22 22 12 22 12 22 21 21"},
                {"stealth_2", "PLAYER_SHIP_STEALTH_2", nullptr, 20, 0,
                 "21 22 22 21 21 21 21 21 21 21 21 22 22 21 21"},
                {"stealth_3", "PLAYER_SHIP_STEALTH_3", nullptr, 23, 0,
                 "22 21 12 22 21 22 22 21 12 21 12 22 22 21"},
            };

            // A ship's layout while it's read: ship_info's (the game's or the table's).
            struct Layout
            {
                bool known = false;
                bool game = false;    // the game's (the LayoutSource's), not the table's
                LayoutInfo info;      // its artillery: the ARTILLERY systems in the save (at least 1)
                int artillery = 0;    // ship_info's artillery_count: the artillery states in the save
            };

            bool TableLayout(const std::string &name, const std::string &difficulty, Layout &layout)
            {
                for (const TableShip &ship : kTable)
                {
                    if (name != ship.name && !(ship.alias && name == ship.alias)) continue;
                    if (ship.difficulty && difficulty != ship.difficulty) continue;
                    layout.info = LayoutInfo();
                    for (const char *p = ship.rooms; *p;)
                    {
                        layout.info.rooms.push_back(std::make_pair(p[0] - '0', p[1] - '0'));
                        p += 2;
                        if (*p == ' ') ++p;
                    }
                    layout.info.doors = ship.doors;
                    layout.artillery = ship.artillery;
                    // (read_ship reads one ARTILLERY system, and more where artillery_count is above 1: 345-348.)
                    layout.info.artillery = ship.artillery > 1 ? ship.artillery : 1;
                    layout.known = true;
                    return true;
                }
                return false;
            }

            // ship_info's dict.
            Value LayoutValue(const Layout &layout)
            {
                Value value = Value::Dict();
                Value rooms = Value::List();
                int64_t tiles = 0;
                for (const auto &size : layout.info.rooms)
                {
                    Value room = Value::Dict();
                    room["tiles_x"] = Value::Int(size.first);
                    room["tiles_y"] = Value::Int(size.second);
                    rooms.Append(room);
                    tiles += (int64_t)size.first * size.second;
                }
                value["room_count"] = Value::Int((int64_t)layout.info.rooms.size());
                value["tile_count"] = Value::Int(tiles);
                value["door_count"] = Value::Int(layout.info.doors);
                value["artillery_count"] = Value::Int(layout.artillery);
                value["rooms"] = std::move(rooms);
                return value;
            }

            // read_animation (647)
            Value Animation(Reader &r)
            {
                Value anim = Value::Dict();
                anim["playing"] = Bool(r);
                anim["looping"] = Bool(r);
                Ints(anim, r, {"current_frame", "progress_ticks", "scale", "x", "y"});
                return anim;
            }

            // read_system (494)
            Value System(Reader &r)
            {
                Value system = Value::Dict();
                const int64_t capacity = r.Number();
                system["capacity"] = Value::Int(capacity);
                if (capacity > 0)
                {
                    Ints(system, r, {"power", "damaged_bars", "ionized_bars", "deionization_ticks", "repair_progress",
                                     "damage_progress", "battery_power", "hack_level"});
                    system["hacked"] = Bool(r);
                    Ints(system, r, {"tempcapacity_cap", "tempcapacity_loss", "tempcapacity_divisor"});
                }
                else
                {
                    Nones(system, {"power", "damaged_bars", "ionized_bars", "deionization_ticks", "repair_progress",
                                   "damage_progress", "battery_power", "hack_level", "hacked", "tempcapacity_cap",
                                   "tempcapacity_loss", "tempcapacity_divisor"});
                }
                return system;
            }

            // read_crew (525)
            Value Crew(Reader &r)
            {
                Value crew = Value::Dict();
                crew["name"] = Str(r);
                crew["race"] = Str(r);
                crew["boarding_drone"] = Bool(r);
                Ints(crew, r, {"health", "sprite_x", "sprite_y", "room_id", "room_square"});
                crew["player"] = Bool(r);
                Ints(crew, r, {"clone_ready", "death_order"});
                const int64_t tintCount = r.Number();
                crew["tint_count"] = Value::Int(tintCount);
                Value tints = Value::List();
                for (int64_t i = 0; i < tintCount && r.Ok(); ++i) tints.Append(Int(r));
                crew["tints"] = std::move(tints);
                crew["mind_controlled"] = Bool(r);
                Ints(crew, r, {"saved_room_square", "saved_room_id", "skill_pilot", "skill_engine", "skill_shield",
                               "skill_weapon", "skill_repair", "skill_combat"});
                crew["male"] = Bool(r);
                Ints(crew, r, {"repairs", "combat_kills", "pilot_evasions", "jumps_survived", "masteries_earned",
                               "stun_ticks", "health_boost", "clonebay_priority", "damage_boost", "unknown_lambda",
                               "universal_death_count"});
                static const char *const skills[] = {"pilot", "engine", "shield", "weapon", "repair", "combat"};
                for (const char *skill : skills)
                {
                    crew[std::string("mastery_") + skill + "_1"] = Bool(r);
                    crew[std::string("mastery_") + skill + "_2"] = Bool(r);
                }
                // Each skill's mastery: 2 where its second flag is set, else 1 where its first is, else 0 (588).
                for (const char *skill : skills)
                {
                    const std::string key = std::string("mastery_") + skill;
                    const int64_t level = crew[key + "_2"].b ? 2 : crew[key + "_1"].b ? 1 : 0;
                    crew[key] = Value::Int(level);
                }
                crew["unknown_nu"] = Int(r);
                crew["teleport_animation"] = Animation(r);
                crew["unknown_phi"] = Int(r);
                if (crew["race"].s == "crystal")
                    Ints(crew, r, {"lockdown_recharge_ticks", "lockdown_recharge_ticks_goal", "unknown_omega"});
                else
                    Nones(crew, {"lockdown_recharge_ticks", "lockdown_recharge_ticks_goal", "unknown_omega"});
                return crew;
            }

            // read_drone (660)
            Value Drone(Reader &r)
            {
                Value drone = Value::Dict();
                drone["name"] = Str(r);
                drone["armed"] = Bool(r);
                drone["player_controlled"] = Bool(r);
                Ints(drone, r, {"body_x", "body_y", "body_room_id", "body_room_square", "health"});
                return drone;
            }

            // read_crystal (673)
            Value Crystal(Reader &r)
            {
                Value lockdown = Value::Dict();
                Ints(lockdown, r, {"current_x_pos", "current_y_pos", "speed", "goal_x_pos", "goal_y_pos"});
                lockdown["arrived"] = Bool(r);
                lockdown["done"] = Bool(r);
                lockdown["lifetime"] = Int(r);
                lockdown["super_freeze"] = Bool(r);
                Ints(lockdown, r, {"locking_room", "anim_direction", "shard_progress"});
                return lockdown;
            }

            // read_door (697)
            Value Door(Reader &r)
            {
                Value door = Value::Dict();
                Ints(door, r, {"current_max_health", "health", "nominal_health"});
                door["open"] = Bool(r);
                door["walking_through"] = Bool(r);
                Ints(door, r, {"unknown_delta", "unknown_epsilon"});
                return door;
            }

            // read_shelf and read_item (820, 843)
            Value Shelf(Reader &r)
            {
                Value shelf = Value::Dict();
                static const char *const types[] = {"WEAPON", "DRONE", "AUGMENT", "CREW", "SYSTEM"};
                const int64_t type = r.Number();
                // (Any other type: no item_type key.)
                if (type < 5) shelf["item_type"] = Value::Text(types[type]);
                Value items = Value::List();
                for (int i = 0; i < 3 && r.Ok(); ++i)
                {
                    // (An item that isn't there, -1, is skipped: the list has fewer than three.)
                    const int64_t available = r.Number();
                    if (available != 0 && available != 1) continue;
                    Value item = Value::Dict();
                    item["name"] = Str(r);
                    item["available"] = Value::Bool(available > 0);
                    item["extra_data"] = Int(r);
                    items.Append(item);
                }
                shelf["items"] = std::move(items);
                return shelf;
            }

            // read_beacon and read_store (771, 806)
            Value Beacon(Reader &r)
            {
                Value beacon = Value::Dict();
                const int64_t visits = r.Number();
                beacon["visit_count"] = Value::Int(visits);
                if (visits > 0)
                {
                    beacon["bg_starscape_image_inner_path"] = Str(r);
                    beacon["bg_sprite_image_inner_path"] = Str(r);
                    Ints(beacon, r, {"bg_sprite_pos_x", "bg_sprite_pos_y", "bg_sprite_rotation"});
                }
                beacon["seen"] = Bool(r);
                const bool enemy = r.Flag();
                beacon["enemy_present"] = Value::Bool(enemy);
                if (enemy)
                {
                    beacon["ship_event_id"] = Str(r);
                    beacon["auto_blueprint_id"] = Str(r);
                    beacon["ship_event_seed"] = Int(r);
                }
                beacon["fleet_presence"] = Int(r);
                beacon["under_attack"] = Bool(r);
                const bool store = r.Flag();
                beacon["store_present"] = Value::Bool(store);
                if (store)
                {
                    Value value = Value::Dict();
                    const int64_t shelfCount = r.Number();
                    Value shelves = Value::List();
                    for (int64_t i = 0; i < shelfCount && r.Ok(); ++i) shelves.Append(Shelf(r));
                    value["shelves"] = std::move(shelves);
                    Ints(value, r, {"fuel", "missiles", "drone_parts"});
                    beacon["store"] = std::move(value);
                }
                return beacon;
            }

            // read_projectile (1395)
            Value Projectile(Reader &r)
            {
                Value p = Value::Dict();
                const int64_t type = r.Number();
                p["type_flag"] = Value::Int(type);
                // (Type 0, "invalid": the flag alone.)
                if (type == 0) return p;
                static const char *const types[] = {"LASER_OR_BURST", "ROCK_OR_EXPLOSION", "MISSILE", "BOMB", "BEAM",
                                                    "ASB"};
                if (type <= 6) p["type"] = Value::Text(types[type - 1]);
                Ints(p, r, {"current_position_x", "current_position_y", "previous_position_x", "previous_position_y",
                            "speed", "goal_position_x", "goal_position_y", "heading", "owner_id", "self_id",
                            "hull_damage", "shield_piercing", "fire_chance", "breach_chance", "ion_damage",
                            "system_damage", "personnel_damage"});
                p["hull_buster"] = Bool(r);
                Ints(p, r, {"damage_owner_id", "damage_self_id"});
                p["lockdown"] = Bool(r);
                p["crystal_shard"] = Bool(r);
                Ints(p, r, {"stun_chance", "stun_amount", "lifespan", "destination_space", "current_space", "target_id"});
                p["dead"] = Bool(r);
                p["death_anim_id"] = Str(r);
                p["flight_anim_id"] = Str(r);
                p["death_anim"] = Animation(r);
                p["flight_anim"] = Animation(r);
                Ints(p, r, {"velocity_x", "velocity_y"});
                p["missed"] = Bool(r);
                p["hit_target"] = Bool(r);
                p["hit_solid_sound"] = Str(r);
                p["hit_shield_sound"] = Str(r);
                p["miss_sound"] = Str(r);
                p["entry_angle"] = Int(r);
                p["started_dying"] = Bool(r);
                p["passed_target"] = Bool(r);
                p["p_type"] = Int(r);
                p["broadcast_target"] = Bool(r);
                Nones(p, {"laser_unknown_alpha", "laser_spin", "bomb_unknown_alpha", "bomb_fuse_ticks",
                          "bomb_unknown_gamme", "bomb_unknown_delta", "bomb_arrived", "beam_emission_end_x",
                          "beam_emission_end_y",
                          "beam_strafe_source_x", "beam_strafe_source_y", "beam_strafe_end_x", "beam_strafe_end_y",
                          "beam_unknown_beta_x", "beam_unknown_beta_y", "beam_swath_end_x", "beam_swath_end_y",
                          "beam_swath_start_x", "beam_swath_start_y", "beam_unknown_gamma", "beam_swath_length",
                          "beam_unknown_delta", "beam_unknown_epsilon_x", "beam_unknown_epsilon_y", "beam_unknown_zeta",
                          "beam_unknown_eta", "beam_emission_angle", "beam_unknown_iota", "beam_unknown_kappa",
                          "beam_from_drone_pod", "beam_unknown_mu", "beam_unknown_nu", "asb_unknown_alpha",
                          "asb_unknown_beta", "asb_unknown_gamma", "asb_unknown_delta", "asb_unknown_epsilon",
                          "asb_unknown_zeta"});
                if (type > 6)
                {
                    // (No "type" key: parser.py's test of it, 1523, raises KeyError.)
                    r.Fail("a projectile of type " + std::to_string(type));
                    return p;
                }
                if (type == 1)
                    Ints(p, r, {"laser_unknown_alpha", "laser_spin"});
                else if (type == 4)
                    Ints(p, r, {"bomb_unknown_alpha", "bomb_fuse_ticks", "bomb_unknown_gamme", "bomb_unknown_delta",
                                "bomb_arrived"});
                else if (type == 5)
                {
                    Ints(p, r, {"beam_emission_end_x", "beam_emission_end_y", "beam_strafe_source_x",
                                "beam_strafe_source_y", "beam_strafe_end_x", "beam_strafe_end_y", "beam_unknown_beta_x",
                                "beam_unknown_beta_y", "beam_swath_end_x", "beam_swath_end_y", "beam_swath_start_x",
                                "beam_swath_start_y", "beam_unknown_gamma", "beam_swath_length", "beam_unknown_delta",
                                "beam_unknown_epsilon_x", "beam_unknown_epsilon_y", "beam_unknown_zeta",
                                "beam_unknown_eta", "beam_emission_angle"});
                    for (const char *key : {"beam_unknown_iota", "beam_unknown_kappa", "beam_from_drone_pod",
                                            "beam_unknown_mu", "beam_unknown_nu"})
                        p[key] = Bool(r);
                }
                else if (type == 6)
                {
                    Ints(p, r, {"asb_unknown_alpha", "asb_unknown_beta", "asb_unknown_gamma", "asb_unknown_delta",
                                "asb_unknown_epsilon"});
                    p["asb_unknown_zeta"] = Animation(r);
                }
                return p;
            }

            // read_weapon_module (1067)
            Value WeaponModule(Reader &r)
            {
                Value weapon = Value::Dict();
                Ints(weapon, r, {"cooldown_ticks", "cooldown_ticks_goal", "sub_cooldown_ticks", "sub_cooldown_ticks_goal",
                                 "boost", "charge"});
                // The reticles: a new list for each (sic), so only the last one is kept; none, no key.
                const int64_t current = r.Number();
                weapon["current_target_count"] = Value::Int(current);
                for (int64_t i = 0; i < current && r.Ok(); ++i)
                {
                    Value reticle = Value::Dict();
                    reticle["x"] = Int(r);
                    reticle["y"] = Int(r);
                    Value list = Value::List();
                    list.Append(reticle);
                    weapon["current_target_reticle"] = std::move(list);
                }
                const int64_t previous = r.Number();
                weapon["previous_target_count"] = Value::Int(previous);
                for (int64_t i = 0; i < previous && r.Ok(); ++i)
                {
                    Value reticle = Value::Dict();
                    reticle["x"] = Int(r);
                    reticle["y"] = Int(r);
                    Value list = Value::List();
                    list.Append(reticle);
                    weapon["previous_target_reticle"] = std::move(list);
                }
                weapon["autofire"] = Bool(r);
                weapon["fire_when_ready"] = Bool(r);
                weapon["target_id"] = Int(r);
                weapon["weapon_anim"] = Animation(r);
                weapon["protract_anim_ticks"] = Int(r);
                weapon["firing"] = Bool(r);
                weapon["unknown_phi"] = Bool(r);
                weapon["anim_charge"] = Int(r);
                weapon["charge_anim"] = Animation(r);
                weapon["last_projectile_id"] = Int(r);
                const int64_t pending = r.Number();
                weapon["pending_projectile_count"] = Value::Int(pending);
                // (sic, 1108: the pending projectiles go into previous_target_reticle, the last one kept.)
                for (int64_t i = 0; i < pending && r.Ok(); ++i)
                {
                    Value list = Value::List();
                    list.Append(Projectile(r));
                    weapon["previous_target_reticle"] = std::move(list);
                }
                return weapon;
            }

            // read_drone_pod (1114): a drone's pod in space; `skip`, none (its keys None).
            Value DronePod(Reader &r, const std::string &name, bool skip)
            {
                static const char *const numbers[] = {
                    "mourning_ticks", "current_space", "destination_space", "current_position_x", "current_position_y",
                    "previous_position_x", "previous_position_y", "goal_position_x", "goal_position_y", "unknown_epsilon",
                    "unknown_zeta", "next_target_x", "next_target_y", "unknown_iota", "unknown_kappa", "buildup_ticks",
                    "stationary_ticks", "cooldown_ticks", "orbit_angle", "turret_angle", "unknown_xi", "hops_to_live",
                    "unknown_pi", "unknown_rho", "overload_ticks", "unknown_tau", "unknown_upsilon", "delta_position_x",
                    "delta_position_y"};
                Value pod = Value::Dict();
                pod["exists"] = Value::Bool(!skip);
                for (const char *key : numbers) pod[key] = skip ? Value() : Int(r);
                pod["death_anim"] = skip ? Value() : Animation(r);
                for (const char *key : {"boarder", "hacking", "combat", "shield", "defense"}) pod[key] = Value::Dict();
                Value &boarder = pod["boarder"], &hacking = pod["hacking"], &combat = pod["combat"],
                      &shield = pod["shield"];
                enum
                {
                    kBoarder,
                    kHacking,
                    kCombat,   // (and the repair drones: the same data, 1300)
                    kDefense,
                    kShield,
                    kOther
                } kind = kOther;
                if (skip)
                    kind = kDefense;   // (no data, every key None)
                else if (name == "BOARDER" || name == "BATTLE" || name == "BOARDER_ION" || name == "BOARDER_BOSS")
                    kind = kBoarder;
                else if (name == "HACKING")
                    kind = kHacking;
                else if (name == "COMBAT" || name == "BEAM" || name == "COMBAT_1" || name == "COMBAT_2" ||
                         name == "COMBAT_BEAM" || name == "COMBAT_BEAM_2" || name == "COMBAT_FIRE" ||
                         name == "SHIP_REPAIR" || name == "REPAIR")
                    kind = kCombat;
                else if (name == "DEFENSE" || name == "DEFENSE_1" || name == "DEFENSE_2" || name == "DEFENSE_2_ENEMY" ||
                         name == "ANTI_DRONE")
                    kind = kDefense;
                else if (name == "SHIELD" || name == "DRONE_SHIELD" || name == "DRONE_SHIELD_PLAYER")
                    kind = kShield;
                // (Any other drone: Hindsight logs "Unsupported drone pod", and the four stay empty.)
                if (kind == kOther) return pod;
                if (kind == kBoarder)
                    Ints(boarder, r, {"unknown_alpha", "unknown_beta", "unknown_gamma", "unknown_delta", "body_health",
                                      "body_x", "body_y", "body_room_id", "body_room_square"});
                else
                    Nones(boarder, {"unknown_alpha", "unknown_beta", "unknown_gamma", "unknown_delta", "body_health",
                                    "body_x", "body_y", "body_room_id", "body_room_square"});
                if (kind == kHacking)
                {
                    Ints(hacking, r, {"attach_position_x", "attach_position_y", "unknown_gamma", "unknown_delta"});
                    hacking["landing_anim"] = Animation(r);
                    hacking["extension_anim"] = Animation(r);
                }
                else
                {
                    Nones(hacking, {"attach_position_x", "attach_position_y", "unknown_gamma", "unknown_delta",
                                    "landing_anim", "extension_anim"});
                }
                if (kind == kCombat)
                    Ints(combat, r, {"last_waypoint_x", "last_waypoint_y", "transit_ticks", "exhaust_angle",
                                     "unknown_epsilon"});
                else
                    Nones(combat, {"last_waypoint_x", "last_waypoint_y", "transit_ticks", "exhaust_angle",
                                   "unknown_epsilon"});
                shield["unknown_alpha"] = kind == kShield ? Int(r) : Value();
                return pod;
            }

            // read_encounter (1576)
            Value Encounter(Reader &r)
            {
                Value encounter = Value::Dict();
                encounter["ship_event_seed"] = Int(r);
                for (const char *key : {"surrender_event", "escape_event", "destruction_event", "crew_kill_event",
                                        "got_away_event", "last_event"})
                    encounter[key] = Str(r);
                encounter["unknown_alpha"] = Int(r);
                const std::string prompt = r.Text();
                encounter["text_prompt"] = Value::Text(prompt);
                // (An ion storm: its event's text names a storm, 1607.)
                encounter["ion_storm"] = Value::Bool(prompt.find("STORM") != std::string::npos);
                encounter["affected_crew_seed"] = Int(r);
                const int64_t choiceCount = r.Number();
                encounter["choice_count"] = Value::Int(choiceCount);
                Value choices = Value::List();
                for (int64_t i = 0; i < choiceCount && r.Ok(); ++i) choices.Append(Int(r));
                encounter["choices"] = std::move(choices);
                return encounter;
            }

            // read_enemy_ai (870)
            Value EnemyAi(Reader &r)
            {
                Value ai = Value::Dict();
                ai["surrendered"] = Bool(r);
                ai["escaping"] = Bool(r);
                ai["destroyed"] = Bool(r);
                Ints(ai, r, {"surrender_threshold", "escape_threshold", "escape_ticks"});
                ai["stalemate_triggered"] = Bool(r);
                Ints(ai, r, {"stalemate_ticks", "boarding_attempts", "boarders_needed"});
                return ai;
            }

            // read_environment (886)
            Value Environment(Reader &r)
            {
                Value environment = Value::Dict();
                environment["ion_storm_present"] = Value::Bool(false);   // (parse_ftl sets it from the event, 192)
                environment["red_giant_present"] = Bool(r);
                environment["pulsar_present"] = Bool(r);
                environment["asb_present"] = Bool(r);
                const int64_t vulnerable = r.Number();
                environment["vuln_flag"] = Value::Int(vulnerable);
                static const char *const targets[] = {"player", "enemy", "both"};
                // (Any other flag: no target key.)
                if (vulnerable < 3) environment["target"] = Value::Text(targets[vulnerable]);
                const bool asteroids = r.Flag();
                environment["asteroids_present"] = Value::Bool(asteroids);
                Value field = Value::Dict();
                if (asteroids)
                    Ints(field, r, {"unknown_alpha", "stray_rock_ticks", "unknown_gamma", "background_drift_ticks",
                                    "current_target"});
                else
                    Nones(field, {"unknown_alpha", "stray_rock_ticks", "unknown_gamma", "background_drift_ticks",
                                  "current_target"});
                environment["asteroids"] = std::move(field);
                Ints(environment, r, {"solar_flare_ticks", "pulsar_flare_ticks", "asb_ticks"});
                return environment;
            }

            // read_ship (248)
            Value Ship(Reader &r, const std::string &difficulty, int64_t sector, const LayoutSource &layouts,
                       Layout &layout)
            {
                Value ship = Value::Dict();
                const std::string blueprint = r.Text();
                const std::string shipName = r.Text();
                const std::string gfx = r.Text();
                ship["blueprint_name"] = Value::Text(blueprint);
                ship["ship_name"] = Value::Text(shipName);
                ship["gfx_name"] = Value::Text(gfx);
                // ship_info: the game's layout for the ship, or the table's for its gfx name. The table has the
                // flagship's construction (before sector 8) at the hard difficulty's layout (260).
                layout = Layout();
                if (r.Ok() && layouts && layouts(blueprint, gfx, layout.info))
                {
                    layout.known = layout.game = true;
                    if (layout.info.artillery < 1) layout.info.artillery = 1;
                }
                else if (r.Ok())
                {
                    TableLayout(gfx, sector < 8 ? "hard" : difficulty, layout);
                }
                ship["layout"] = layout.known ? LayoutValue(layout) : Value();
                // The starting crew: read, not kept.
                const int64_t starting = r.Number();
                for (int64_t i = 0; i < starting && r.Ok(); ++i)
                {
                    r.Text();
                    r.Text();
                }
                ship["hostile"] = Bool(r);
                ship["jump_charge_ticks"] = Int(r);
                ship["jumping"] = Bool(r);
                Ints(ship, r, {"jump_animation_ticks", "hull", "fuel", "drone_parts", "missiles", "scrap"});
                const int64_t crewCount = r.Number();
                ship["crew_count"] = Value::Int(crewCount);
                Value crew = Value::List();
                for (int64_t i = 0; i < crewCount && r.Ok(); ++i) crew.Append(Crew(r));
                ship["crew"] = std::move(crew);
                ship["power"] = Int(r);

                Value systems = Value::Dict();
                for (const char *key : {"SHIELDS", "ENGINES", "OXYGEN", "WEAPONS", "DRONE_CTRL", "MEDBAY", "PILOT",
                                        "SENSORS", "DOORS", "TELEPORTER", "CLOAKING"})
                    systems[key] = System(r);
                // The artillery: one ARTILLERY system, and more on the flagship (343).
                Value artillery = Value::List();
                artillery.Append(System(r));
                if (!layout.known)
                {
                    // (ship_info returned None: parser.py's look at its artillery_count, 346, raises TypeError.)
                    r.Fail("no layout for the ship \"" + gfx + "\"");
                    return ship;
                }
                for (int i = 1; i < layout.info.artillery && r.Ok(); ++i) artillery.Append(System(r));
                if (layout.game)
                {
                    // The game's layout: an artillery's state follows (read_extended_ship_info) for each ARTILLERY
                    // system that is there, as FTL writes them; artillery_count is how many.
                    layout.artillery = 0;
                    for (const Value &system : artillery.list) layout.artillery += system["capacity"].i > 0;
                    ship["layout"]["artillery_count"] = Value::Int(layout.artillery);
                }
                systems["ARTILLERY"] = std::move(artillery);
                for (const char *key : {"BATTERY", "CLONEBAY", "MIND", "HACKING"}) systems[key] = System(r);
                const bool clonebay = systems["CLONEBAY"]["capacity"].i > 0;
                const bool battery = systems["BATTERY"]["capacity"].i > 0;
                const bool cloaking = systems["CLOAKING"]["capacity"].i > 0;
                ship["systems"] = std::move(systems);

                // read_clonebay_info, read_battery_info, read_shields_info, read_cloaking_info (709-769)
                Value info = Value::Dict();
                if (clonebay)
                    Ints(info, r, {"build_ticks", "build_ticks_goal", "doom_ticks"});
                else
                    Nones(info, {"build_ticks", "build_ticks_goal", "doom_ticks"});
                ship["clonebay_info"] = std::move(info);
                info = Value::Dict();
                if (battery)
                {
                    info["active"] = Bool(r);
                    Ints(info, r, {"used_battery", "discharge_ticks"});
                }
                else
                {
                    Nones(info, {"active", "used_battery", "discharge_ticks"});
                }
                ship["battery_info"] = std::move(info);
                info = Value::Dict();
                Ints(info, r, {"shield_layers", "energy_shield_layers", "energy_shield_max", "shield_recharge_ticks"});
                info["shield_drop_anim"] = Bool(r);
                info["shield_drop_anim_ticks"] = Int(r);
                info["shield_raised_anim"] = Bool(r);
                info["shield_raised_anim_ticks"] = Int(r);
                info["energy_shield_anim"] = Bool(r);
                info["energy_shield_anim_ticks"] = Int(r);
                Ints(info, r, {"unkonwn_lambda", "unkonwn_mu"});
                ship["shields_info"] = std::move(info);
                info = Value::Dict();
                if (cloaking)
                    Ints(info, r, {"unkonwn_alpha", "unkonwn_beta", "cloak_ticks_goal", "cloak_ticks"});
                else
                    Nones(info, {"unkonwn_alpha", "unkonwn_beta", "cloak_ticks_goal", "cloak_ticks"});
                ship["cloaking_info"] = std::move(info);

                // The rooms (372): each one's oxygen, the fire on each of its squares, its station. o2_average is their
                // oxygen's average, but begun at -1 (sic, 377): it comes out 1/rooms too low.
                ship["o2_average"] = Value::Int(-1);
                const int64_t roomCount = (int64_t)layout.info.rooms.size();
                ship["room_count"] = Value::Int(roomCount);
                int64_t o2 = -1;
                Value rooms = Value::List();
                static const char *const directions[] = {"DOWN", "RIGHT", "UP", "LEFT"};
                for (int64_t i = 0; i < roomCount && r.Ok(); ++i)
                {
                    Value room = Value::Dict();
                    int64_t level = r.Number();
                    // (Hindsight: an underflow while a room is vented, 388.)
                    if (level == kMinusOne) level = 0;
                    room["o2"] = Value::Int(level);
                    o2 += level;
                    Value tiles = Value::List();
                    for (int x = 0; x < layout.info.rooms[i].first && r.Ok(); ++x)
                    {
                        Value column = Value::List();
                        for (int y = 0; y < layout.info.rooms[i].second && r.Ok(); ++y)
                        {
                            Value tile = Value::Dict();
                            Ints(tile, r, {"fire_health", "ignition_progress", "extinguishment_progress"});
                            column.Append(tile);
                        }
                        tiles.Append(column);
                    }
                    room["tile"] = std::move(tiles);
                    const int64_t square = r.Number();
                    room["station_square"] = square == kMinusOne ? Value() : Value::Int(square);
                    const int64_t direction = r.Number();
                    room["station_direction_flag"] = Value::Int(direction);
                    // (4: none, None; anything past it: no station_direction key.)
                    if (direction < 4)
                        room["station_direction"] = Value::Text(directions[direction]);
                    else if (direction == 4)
                        room["station_direction"] = Value();
                    rooms.Append(room);
                }
                ship["rooms"] = std::move(rooms);
                if (roomCount == 0 && r.Ok())
                {
                    // (parser.py divides by the rooms: ZeroDivisionError.)
                    r.Fail("a layout without rooms for the ship \"" + gfx + "\"");
                    return ship;
                }
                // (Python's int / int: both exact as doubles, the quotient rounded once, as here.)
                ship["o2_average"] = Value::Real(roomCount ? (double)o2 / (double)roomCount : 0.0);

                const int64_t breachCount = r.Number();
                ship["breach_count"] = Value::Int(breachCount);
                Value breaches = Value::List();
                for (int64_t i = 0; i < breachCount && r.Ok(); ++i)
                {
                    Value breach = Value::Dict();
                    Ints(breach, r, {"x", "y", "health"});
                    breaches.Append(breach);
                }
                ship["breaches"] = std::move(breaches);
                ship["door_count"] = Value::Int(layout.info.doors);
                Value doors = Value::List();
                for (int i = 0; i < layout.info.doors && r.Ok(); ++i) doors.Append(Door(r));
                ship["doors"] = std::move(doors);
                ship["cloak_anim_ticks"] = Int(r);
                const int64_t lockdownCount = r.Number();
                ship["crystal_lockdown_count"] = Value::Int(lockdownCount);
                Value lockdowns = Value::List();
                for (int64_t i = 0; i < lockdownCount && r.Ok(); ++i) lockdowns.Append(Crystal(r));
                ship["crystal_lockdowns"] = std::move(lockdowns);
                const int64_t weaponCount = r.Number();
                ship["weapon_count"] = Value::Int(weaponCount);
                Value weapons = Value::List();
                for (int64_t i = 0; i < weaponCount && r.Ok(); ++i)
                {
                    Value weapon = Value::Dict();
                    weapon["blueprint"] = Str(r);
                    weapon["armed"] = Bool(r);
                    weapons.Append(weapon);
                }
                ship["weapons"] = std::move(weapons);
                const int64_t droneCount = r.Number();
                ship["drone_count"] = Value::Int(droneCount);
                Value drones = Value::List();
                for (int64_t i = 0; i < droneCount && r.Ok(); ++i) drones.Append(Drone(r));
                ship["drones"] = std::move(drones);
                const int64_t augmentCount = r.Number();
                ship["augment_count"] = Value::Int(augmentCount);
                Value augments = Value::List();
                for (int64_t i = 0; i < augmentCount && r.Ok(); ++i) augments.Append(Str(r));
                ship["augments"] = std::move(augments);
                return ship;
            }

            // read_extended_ship_info (936): what the save has of the ship after the fight's projectiles.
            void Extended(Reader &r, Value &ship, const Layout &layout)
            {
                Value &drones = ship["drones"];
                for (size_t i = 0; i < drones.list.size() && r.Ok(); ++i)
                {
                    Value &drone = drones.list[i];
                    drone["deployed"] = Bool(r);
                    drone["armed_2"] = Bool(r);
                    // (Battle and system repair drones never leave the ship: no pod.)
                    const std::string name = drone["name"].s;
                    Value pod = DronePod(r, name, name == "BATTLE" || name == "REPAIR");
                    drone["pod"] = std::move(pod);
                }

                Value &systems = ship["systems"];
                Value &hacking = systems["HACKING"];
                if (hacking["capacity"].i > 0)
                {
                    static const char *const targets[] = {"SHIELDS", "ENGINES", "OXYGEN", "WEAPONS", "DRONE_CTRL",
                                                          "MEDBAY", "PILOT", "SENSORS", "DOORS", "TELEPORTER",
                                                          "CLOAKING", "ARTILLERY", "BATTERY", "CLONEBAY", "MIND",
                                                          "HACKING"};
                    // (Its test for -1, 961, never holds: read_int is unsigned. -1 is "NONE", a number past 15 stays
                    // a number.)
                    const int64_t target = r.Number();
                    if (target < 16)
                        hacking["target_system"] = Value::Text(targets[target]);
                    else if (target == kMinusOne)
                        hacking["target_system"] = Value::Text("NONE");
                    else
                        hacking["target_system"] = Value::Int(target);
                    hacking["unknown_beta"] = Int(r);
                    hacking["drone_pod_visible"] = Bool(r);
                    Ints(hacking, r, {"unknown_delta", "disruption_ticks", "disruption_ticks_goal"});
                    hacking["disrupting"] = Bool(r);
                    hacking["hacking_drone_pod"] = DronePod(r, "HACKING", false);
                }
                else
                {
                    Nones(hacking, {"target_system", "unknown_beta", "drone_pod_visible", "unknown_delta",
                                    "disruption_ticks", "disruption_ticks_goal", "disrupting"});
                }
                Value &mind = systems["MIND"];
                if (mind["capacity"].i > 0)
                    Ints(mind, r, {"mind_control_ticks", "mind_control_ticks_goal"});
                else
                    Nones(mind, {"mind_control_ticks", "mind_control_ticks_goal"});
                Value &weapons = systems["WEAPONS"];
                if (weapons["capacity"].i > 0)
                {
                    // (Hindsight logs it where this count isn't the ship's weapon_count, and goes on.)
                    const int64_t count = r.Number();
                    weapons["weapon_count"] = Value::Int(count);
                    Value modules = Value::List();
                    for (int64_t i = 0; i < count && r.Ok(); ++i) modules.Append(WeaponModule(r));
                    weapons["weapons"] = std::move(modules);
                }
                Value &artillery = systems["ARTILLERY"];
                for (size_t i = 0; i < artillery.list.size() && r.Ok(); ++i)
                {
                    // The table's: the first artillery_count of them (1053). The game's: each one that is there.
                    if (layout.game ? artillery.list[i]["capacity"].i > 0 : (int64_t)i < layout.artillery)
                        artillery.list[i]["artillery_state"] = WeaponModule(r);
                }

                // The drones in space of no ship's (the flagship's). read_standalone_drone (1625) reads each and returns
                // None (sic): the list holds a None for each.
                const int64_t standaloneCount = r.Number();
                Value standalone = Value::List();
                for (int64_t i = 0; i < standaloneCount && r.Ok(); ++i)
                {
                    const std::string name = r.Text();
                    DronePod(r, name, false);
                    r.Number();
                    r.Number();
                    r.Number();
                    standalone.Append(Value());
                }
                ship["standalone_drone_count"] = Value::Int(standaloneCount);
                ship["standalone_drones"] = std::move(standalone);
            }
        }

        bool ParseSave(const std::string &bytes, const LayoutSource &layouts, Value &save, std::string &problem)
        {
            save = Value::Dict();
            problem.clear();
            Reader r(bytes);
            const int64_t format = r.Number();
            if (format != 11)
            {
                // (parse_ftl's None.)
                problem = r.Ok() ? "file format " + std::to_string(format) + ", not 11" : r.problem;
                save = Value();
                return false;
            }
            save["file_format"] = Value::Int(format);
            save["random_native"] = Bool(r);
            save["advanced"] = Bool(r);
            const int64_t level = r.Number();
            const std::string difficulty = level == 0 ? "easy" : level == 1 ? "normal" : "hard";
            save["difficulty"] = Value::Text(difficulty);
            Ints(save, r, {"total_ships_defeated", "total_beacons_explored", "total_scrap_collected",
                           "total_crew_hired"});
            save["ship_name"] = Str(r);
            save["blueprint_name"] = Str(r);
            const int64_t sector = r.Number();
            save["sector"] = Value::Int(sector);
            save["unknown_beta"] = Value::Text(r.Raw(4));   // (fin.read(4): its bytes)
            const int64_t varCount = r.Number();
            save["state_vars_count"] = Value::Int(varCount);
            save["nebula_count"] = Value::Int(0);
            Value vars = Value::List();
            Value envDanger;
            for (int64_t i = 0; i < varCount && r.Ok(); ++i)
            {
                Value var = Value::Dict();
                const std::string name = r.Text();
                const int64_t value = r.Number();
                var["name"] = Value::Text(name);
                var["value"] = Value::Int(value);
                vars.Append(var);
                if (name == "env_danger") envDanger = Value::Int(value);
                if (name == "nebula") save["nebula_count"] = Value::Int(value);
            }
            save["state_vars"] = std::move(vars);
            // (Only where the run has the variable: after state_vars, as parse_ftl adds it.)
            if (!envDanger.IsNone()) save["env_danger"] = envDanger;

            Layout playerLayout, enemyLayout;
            save["player_ship"] = Ship(r, difficulty, sector, layouts, playerLayout);
            const int64_t cargoCount = r.Number();
            Value cargo = Value::List();
            for (int64_t i = 0; i < cargoCount && r.Ok(); ++i) cargo.Append(Str(r));
            save["cargo"] = std::move(cargo);
            Ints(save, r, {"sector_tree_seed", "sector_layout_seed", "rebel_fleet_offset", "rebel_fleet_fudge",
                           "rebel_pursuit_mod", "current_beacon_id"});
            save["waiting"] = Bool(r);
            save["wait_event_seed"] = Int(r);
            save["unknown_epsilon"] = Str(r);
            save["sector_hazard_visible"] = Bool(r);
            save["rebel_flagship_visible"] = Bool(r);
            save["rebel_flagship_hop"] = Int(r);
            save["rebel_flagship_moving"] = Bool(r);
            save["rebel_flagship_retreating"] = Bool(r);
            save["rebel_flagship_base_turns"] = Int(r);
            const int64_t visited = r.Number();
            save["sector_visitation_count"] = Value::Int(visited);
            Value route = Value::List();
            for (int64_t i = 0; i < visited && r.Ok(); ++i) route.Append(Bool(r));
            save["route"] = std::move(route);
            save["sector_number"] = Int(r);
            save["hidden_crystal_world"] = Bool(r);
            const int64_t beaconCount = r.Number();
            save["beacon_count"] = Value::Int(beaconCount);
            Value beacons = Value::List();
            for (int64_t i = 0; i < beaconCount && r.Ok(); ++i) beacons.Append(Beacon(r));
            save["beacons"] = std::move(beacons);
            const int64_t questCount = r.Number();
            save["quest_event_count"] = Value::Int(questCount);
            Value quests = Value::List();
            for (int64_t i = 0; i < questCount && r.Ok(); ++i)
            {
                Value quest = Value::Dict();
                quest["quest_event_id"] = Str(r);
                quest["quest_beacon_id"] = Int(r);
                quests.Append(quest);
            }
            save["quest_events"] = std::move(quests);
            const int64_t distantCount = r.Number();
            save["distant_quest_event_count"] = Value::Int(distantCount);
            Value distant = Value::List();
            for (int64_t i = 0; i < distantCount && r.Ok(); ++i) distant.Append(Str(r));
            save["distant_quest_events"] = std::move(distant);
            save["unknown_mu"] = Int(r);
            save["encounter"] = Encounter(r);

            const bool enemy = r.Flag();
            save["enemy_present"] = Value::Bool(enemy);
            if (enemy)
            {
                save["flagship_present"] = Bool(r);
                save["enemy_ship"] = Ship(r, difficulty, sector, layouts, enemyLayout);
                save["enemy_ai"] = EnemyAi(r);
            }
            else
            {
                Nones(save, {"flagship_present", "enemy_ship", "enemy_ai"});
            }
            save["environment"] = Environment(r);
            if (save["encounter"]["ion_storm"].b) save["environment"]["ion_storm_present"] = Value::Bool(true);
            save["projectiles"] = Value::List();
            const int64_t projectileCount = r.Number();
            save["projectile_count"] = Value::Int(projectileCount);
            Value projectiles = Value::List();
            for (int64_t i = 0; i < projectileCount && r.Ok(); ++i) projectiles.Append(Projectile(r));
            save["projectiles"] = std::move(projectiles);

            if (r.Ok()) Extended(r, save["player_ship"], playerLayout);
            if (enemy && r.Ok()) Extended(r, save["enemy_ship"], enemyLayout);
            save["unknown_nu"] = Int(r);
            if (enemy) save["unknown_xi"] = Int(r);
            save["autofire"] = Bool(r);
            Ints(save, r, {"flagship_unknown_alpha", "flagship_pending_stage", "flagship_unknown_gamma",
                           "flagship_unknown_delta"});
            const int64_t occupancyCount = r.Number();
            save["flagship_occupancy_count"] = Value::Int(occupancyCount);
            Value occupancy = Value::List();
            for (int64_t i = 0; i < occupancyCount && r.Ok(); ++i) occupancy.Append(Int(r));
            save["flagship_previous_occupancy"] = std::move(occupancy);
            // (What follows, Rewind's seeds after FTL's data, parse_ftl never reads.)

            if (!r.Ok())
            {
                problem = r.problem;
                save = Value();
                return false;
            }
            return true;
        }
    }
}
