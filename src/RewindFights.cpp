#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

// What the fights were like (since 0.73): every shot that came at a ship, how likely it was to hit, and the damage by
// weapon (LOG_SHOTS, a line as a fight ends); and the moments worth seeing again (LOG_MOMENT): the hull or the crew
// nearly gone, many systems damaged at once, an enemy beaten just before it jumped away.
//
// It only reads the game: nothing of the game's is written, no random number is drawn. It counts while a run is recorded
// and while a demo plays (VERIFY compares the two; a demo of before 0.73 plays without the lines: Input::LogBefore).
//
// A shot's way in FTL (1.6.9's Projectile::CollisionCheck, run every tick for each thing in the shot's space): at the
// ship's edge its miss is rolled (ShipManager::GetDodged: a random number below the evasion, 60 more while cloaked).
// Missed, it flies on; else the shield stops it, or it goes on to its room and hits. A bomb rolls as it arrives
// (BombProjectile's own), a beam never does. So what a shot does to a ship is what changes in that one call.
namespace Rewind
{
    namespace Fights
    {
        namespace
        {
            // The last shots fired, and the weapon or drone each is from (a projectile doesn't say).
            struct Shot
            {
                int id = 0;
                std::string name;
                int side = -1;                        // whose it is: as it was first counted (FTL takes the owner off some in flight)
                bool weapon = true;                   // a weapon's or a drone's
                bool counted = false, done = false;   // its roll is in the numbers; its end too
            };
            std::vector<Shot> g_fired;
            const size_t MOST_FIRED = 256;

            std::vector<Weapon> g_weapons;       // what came since the last line

            // The ships' hull and systems as the last tick left them, and how much of what they lost since a shot did.
            struct Health
            {
                const ShipManager *ship = nullptr;
                size_t count = 0;
                int hull = 0, systems = 0, shotHull = 0, shotSystems = 0;
            };
            Health g_health[2];

            // One call of a shot's CollisionCheck with a ship.
            struct Watch
            {
                ShipManager *ship = nullptr;
                Projectile *shot = nullptr;
                int hull = 0, systems = 0;
                bool missed = false, hit = false, ended = false;
                bool rolled = false, dodged = false;
                int chance = 0;                  // to miss, in percent
                bool off = false;                // a bomb: it goes off in this call
            };
            Watch *g_watch = nullptr;

            enum Kind { SHOT, BOMB, BEAM, BATTERY };

            int Hull(const ShipManager *ship) { return std::max(0, ship->ship.hullIntegrity.first); }

            int Systems(const ShipManager *ship)
            {
                int sum = 0;
                for (const ShipSystem *system : ship->vSystemList)
                {
                    if (system) sum += system->healthState.first;
                }
                return sum;
            }

            ShipManager *ShipOf(const Collideable *other)
            {
                WorldManager *world = G_->GetWorld();
                CompleteShip *own = world ? world->playerShip : nullptr;
                if (!own) return nullptr;
                if (own->shipManager && &own->shipManager->_collideable == other) return own->shipManager;
                CompleteShip *enemy = own->enemyShip;
                return enemy && enemy->shipManager && &enemy->shipManager->_collideable == other ? enemy->shipManager : nullptr;
            }

            void Fired(int id, const std::string &name)
            {
                if (g_fired.size() >= MOST_FIRED) g_fired.erase(g_fired.begin(), g_fired.begin() + MOST_FIRED / 2);
                Shot shot;
                shot.id = id;
                shot.name = name;
                g_fired.push_back(shot);
            }

            Shot &ShotOf(const Projectile &p, Kind kind)
            {
                for (size_t i = g_fired.size(); i-- > 0;)
                {
                    if (g_fired[i].id == p.selfId) return g_fired[i];
                }
                // (Not from a weapon or a drone: a piece of an asteroid field, a battery's, a crystal ship's shards, the
                // flagship's power surge.)
                Fired(p.selfId, kind == BATTERY ? "BATTERY" : p.damage.crystalShard ? "SHARDS" : p.ownerId != 0 && p.ownerId != 1 ? "ASTEROID" : "SURGE");
                g_fired.back().weapon = false;
                return g_fired.back();
            }

            Weapon &WeaponOf(int target, int side, const std::string &name)
            {
                for (Weapon &w : g_weapons)
                {
                    if (w.target == target && w.side == side && w.name == name) return w;
                }
                Weapon w;
                w.target = target;
                w.side = side;
                w.name = name;
                g_weapons.push_back(w);
                return g_weapons.back();
            }

            bool Begin(Watch &w, Projectile *shot, const Collideable *other, Kind kind)
            {
                if (g_watch || Input::GetMode() == Input::Mode::Off) return false;
                ShipManager *ship = ShipOf(other);
                // (Its own ship's: a bomb that heals or repairs. Its explosion: nothing more comes of it.)
                if (!ship || shot->ownerId == ship->iShipId || (shot->startedDeath && kind != BEAM)) return false;
                w.ship = ship;
                w.shot = shot;
                w.hull = Hull(ship);
                w.systems = Systems(ship);
                w.missed = shot->missed;
                w.hit = shot->hitTarget;
                w.ended = shot->startedDeath;
                g_watch = &w;
                return true;
            }

            void End(const Watch &w, Kind kind)
            {
                g_watch = nullptr;
                const Projectile &p = *w.shot;
                const int hull = std::max(0, w.hull - Hull(w.ship)), systems = std::max(0, w.systems - Systems(w.ship));
                const bool ended = kind == BOMB ? w.off : p.startedDeath && !w.ended, flewBy = p.missed && !w.missed && !ended;
                const bool over = kind == BEAM && (p.currentSpace == w.ship->iShipId || hull || systems);   // (the beam is on the ship)
                if (kind == BEAM ? !hull && !systems && !over : !w.rolled && !ended && !flewBy && !hull && !systems) return;
                Shot &s = ShotOf(p, kind);
                const int target = w.ship->iShipId == 0 ? 0 : 1;
                if (s.side < 0) s.side = p.ownerId == 0 || p.ownerId == 1 ? p.ownerId : s.weapon ? 1 - target : 2;
                Weapon &weapon = WeaponOf(target, s.side, s.name);
                if (!s.counted)
                {
                    s.counted = true;
                    ++weapon.shots;
                    if (w.rolled && w.chance >= 0 && kind != BEAM)
                    {
                        ++weapon.rolled;
                        weapon.evaded += w.dodged;
                        weapon.chance += 100 - w.chance;
                        weapon.spread += w.chance * (100 - w.chance);
                    }
                    if (w.rolled ? w.dodged : flewBy && kind != BEAM)
                    {
                        ++weapon.missed;
                        s.done = true;
                    }
                    else if (kind == BEAM) ++weapon.shield;   // (until it gets through)
                }
                if (!s.done && kind == BEAM && (hull || systems || ((const BeamWeapon &)p).piercedShield))
                {
                    --weapon.shield;
                    ++weapon.hit;
                    s.done = true;
                }
                if (!s.done && kind == BATTERY)   // (it arrives, and that was it; shields don't stop it)
                {
                    ++weapon.hit;
                    s.done = true;
                }
                if (!s.done && ended && kind != BEAM)
                {
                    const bool stopped = kind == BOMB ? ((const BombProjectile &)p).bSuperShield : p.hitTarget && !w.hit && !hull && !systems;
                    ++(stopped ? weapon.shield : weapon.hit);
                    s.done = true;
                }
                weapon.hull += hull;
                weapon.systems += systems;
                Health &h = g_health[w.ship->iShipId == 0 ? 0 : 1];
                h.shotHull += hull;
                h.shotSystems += systems;
            }

            // ---- A fight's moments

            struct Member
            {
                const CrewMember *member = nullptr;
                float least = 0.f, whole = 0.f;
                uint32_t at = 0;
                bool air = false;
            };

            struct Fight
            {
                bool on = false;
                std::string enemy;                     // the enemy ship's blueprint
                int hull = 0, low = 0;                 // the player's hull at its start, and at its lowest
                uint32_t lowAt = 0;
                int crew = 0, alive = 0;               // the player's crew at its start; alive at their worst
                float whole = 0.f, worst = 1.f;        // their full health; how much of it was left at the worst
                uint32_t worstAt = 0;
                bool worstAir = false;                 // (someone out of air then)
                std::vector<Member> members;
                int broken = 0, brokenBefore = 0;      // the most systems damaged at once, and at the start
                uint32_t brokenAt = 0;
                std::string brokenNames;
                float left = -1.f;                     // the enemy's time before it jumps away (-1: it isn't about to)
                bool beaten = false;
                float beatenLeft = -1.f;
                uint32_t beatenAt = 0;
            };
            Fight g_fight;

            // The player's crew, on either ship.
            template <class Each> void Crew(ShipManager *own, ShipManager *enemy, Each each)
            {
                for (ShipManager *ship : {own, enemy})
                {
                    if (!ship) continue;
                    for (CrewMember *member : ship->vCrewList)
                    {
                        if (member && member->iShipId == 0 && !member->IsDrone() && !member->bDead && member->health.first > 0.f) each(member);
                    }
                }
            }

            int Broken(const ShipManager *ship, std::string *names)
            {
                int count = 0;
                for (const ShipSystem *system : ship->vSystemList)
                {
                    if (!system || system->healthState.first >= system->healthState.second) continue;
                    ++count;
                    if (names) *names += (names->empty() ? "" : ",") + system->name;
                }
                return count;
            }

            void WatchFight(ShipManager *own, ShipManager *enemy, const CompleteShip *enemyShip, bool beaten)
            {
                Fight &f = g_fight;
                const uint32_t now = Input::RunTick();
                if (Hull(own) < f.low)
                {
                    f.low = Hull(own);
                    f.lowAt = now;
                }
                float sum = 0.f;
                int alive = 0;
                bool air = false;
                Crew(own, enemy, [&](CrewMember *member) {
                    sum += member->health.first;
                    ++alive;
                    air = air || member->bSuffocating;
                    auto known = std::find_if(f.members.begin(), f.members.end(), [member](const Member &m) { return m.member == member; });
                    if (known == f.members.end())
                    {
                        Member m;
                        m.member = member;
                        m.least = m.whole = member->health.second;
                        known = f.members.insert(f.members.end(), m);
                    }
                    if (member->health.first >= known->least) return;
                    known->least = member->health.first;
                    known->at = now;
                    known->air = member->bSuffocating;
                });
                if (f.whole > 0.f && sum / f.whole < f.worst)
                {
                    f.worst = sum / f.whole;
                    f.worstAt = now;
                    f.alive = alive;
                    f.worstAir = air;
                }
                const int broken = Broken(own, nullptr);
                if (broken > f.broken)
                {
                    f.broken = broken;
                    f.brokenAt = now;
                    f.brokenNames.clear();
                    Broken(own, &f.brokenNames);
                }
                if (beaten && !f.beaten)
                {
                    f.beaten = true;
                    f.beatenLeft = f.left;
                    f.beatenAt = now;
                    // (With the player's FTL Jammer its drive charges at half speed.)
                    if (f.left >= 0.f && own->HasAugmentation("FTL_JAMMER") != 0) f.beatenLeft *= 2.f;
                }
                f.left = enemyShip && enemyShip->shipAI.escaping ? std::max(0.f, enemyShip->shipAI.escapeTimer) : -1.f;
            }

            // What of it is worth a line, at its end (but for a fight that ended the run).
            const int CLOSE_HULL = 6, CLOSE_SYSTEMS = 4;
            const float CLOSE_CREW = 0.3f, CLOSE_MEMBER = 0.1f, CLOSE_JUMP = 5.f;

            void Moments(ShipManager *own, ShipManager *enemy, std::vector<Line> &out)
            {
                const Fight &f = g_fight;
                const uint32_t now = Input::RunTick();
                const auto add = [&](int moment, uint32_t at, const std::string &text) {
                    out.push_back(Line{Index::LOG_MOMENT, moment, std::to_string(now - at) + "\n" + text});
                };
                if (f.low < f.hull && f.low <= CLOSE_HULL) add(HULL, f.lowAt, std::to_string(f.low) + " " + std::to_string(own->ship.hullIntegrity.second));
                const bool crew = f.crew >= 2 && f.worst <= CLOSE_CREW && f.alive > 0;
                if (crew)
                {
                    add(CREW, f.worstAt, std::to_string(f.alive) + " " + std::to_string(f.crew) + " " + std::to_string((int)std::ceil(f.worst * 100.f)) + (f.worstAir ? " air" : " fight"));
                }
                else if (!own->HasSystem(13))
                {
                    // (The one who came closest, and lives. Not with a clone bay: a death costs little there, and some play
                    // for it.)
                    const Member *closest = nullptr;
                    std::string name;
                    Crew(own, enemy, [&](CrewMember *member) {
                        for (const Member &m : f.members)
                        {
                            if (m.member != member || m.whole <= 0.f || m.least > m.whole * CLOSE_MEMBER) continue;
                            if (closest && closest->least <= m.least) continue;
                            closest = &m;
                            name = member->species + " " + member->GetName();
                        }
                    });
                    if (closest)
                    {
                        add(MEMBER, closest->at, std::to_string(std::max(1, (int)std::ceil(closest->least))) + " " + std::to_string((int)std::ceil(closest->whole)) +
                                                     (closest->air ? " air " : " fight ") + name);
                    }
                }
                if (f.broken >= CLOSE_SYSTEMS && f.broken >= f.brokenBefore + 3)
                    add(SYSTEMS, f.brokenAt, std::to_string(f.broken) + " " + std::to_string((int)own->vSystemList.size()) + " " + f.brokenNames);
                if (f.beaten && f.beatenLeft >= 0.f && f.beatenLeft <= CLOSE_JUMP)
                    add(JUMP, f.beatenAt, std::to_string((int)std::ceil(f.beatenLeft * 10.f)));
                std::stable_sort(out.begin(), out.end(), [](const Line &a, const Line &b) {   // (in the order they came)
                    if (a.kind != b.kind) return a.kind < b.kind;
                    return a.kind == Index::LOG_MOMENT && std::atoi(a.text.c_str()) > std::atoi(b.text.c_str());
                });
            }

            // The line of what came since the last one ("": nothing).
            std::string TakeShots()
            {
                std::string text;
                for (const Weapon &w : g_weapons)
                {
                    if (!w.shots && !w.hull && !w.systems) continue;
                    text += (text.empty() ? "" : "\n") + std::to_string(w.target) + " " + std::to_string(w.side) + " " + w.name;
                    for (const int n : {w.shots, w.missed, w.shield, w.hit, w.rolled, w.evaded, w.chance, w.spread, w.hull, w.systems}) text += " " + std::to_string(n);
                }
                g_weapons.clear();
                return text;
            }
        }

        std::vector<Weapon> Read(const std::string &text)
        {
            std::vector<Weapon> weapons;
            for (size_t at = 0; at < text.size();)
            {
                const size_t end = std::min(text.find('\n', at), text.size());
                std::vector<std::string> words;
                for (size_t from = at; from < end;)
                {
                    const size_t space = std::min(text.find(' ', from), end);
                    words.push_back(text.substr(from, space - from));
                    from = space + 1;
                }
                at = end + 1;
                if (words.size() < 13) continue;
                Weapon w;
                w.target = std::atoi(words[0].c_str()) == 0 ? 0 : 1;
                w.side = std::max(0, std::min(3, std::atoi(words[1].c_str())));
                w.name = words[2];
                int *const numbers[] = {&w.shots, &w.missed, &w.shield, &w.hit, &w.rolled, &w.evaded, &w.chance, &w.spread, &w.hull, &w.systems};
                for (size_t i = 0; i < 10; ++i) *numbers[i] = std::max(0, std::min(10000000, std::atoi(words[3 + i].c_str())));
                weapons.push_back(w);
            }
            return weapons;
        }

        const std::vector<Weapon> &Current() { return g_weapons; }

        void Add(Weapon &to, const Weapon &w)
        {
            to.shots += w.shots;
            to.missed += w.missed;
            to.shield += w.shield;
            to.hit += w.hit;
            to.rolled += w.rolled;
            to.evaded += w.evaded;
            to.chance += w.chance;
            to.spread += w.spread;
            to.hull += w.hull;
            to.systems += w.systems;
        }

        void Add(std::vector<Weapon> &to, const Weapon &w)
        {
            auto known = std::find_if(to.begin(), to.end(), [&w](const Weapon &o) { return o.target == w.target && o.side == w.side && o.name == w.name; });
            if (known != to.end()) Add(*known, w);
            else to.push_back(w);
        }

        std::string Title(const Weapon &w)
        {
            if (w.side == 3) return "Fires, boarders, other";
            static const char *const NAMES[][2] = {{"ASTEROID", "Asteroids"}, {"BATTERY", "Anti-ship battery"}, {"SHARDS", "Crystal shards"}, {"SURGE", "Power surge"}};
            for (const auto &name : NAMES)
            {
                if (w.name == name[0]) return name[1];
            }
            return Player::ItemTitle(w.name);
        }

        double Expected(const Weapon &w) { return w.chance / 100.0; }

        Rates RatesOf(int shots, int evaded, int chance, int digits)
        {
            const double steps = digits ? 10.0 : 1.0;
            const long expected = std::lround(chance * steps / std::max(1, shots)), real = std::lround(100.0 * steps * (shots - evaded) / std::max(1, shots));
            const auto text = [&](long of, bool sign) {
                char out[32];
                std::snprintf(out, sizeof(out), sign && of ? "%+.*f%%" : "%.*f%%", digits, of / steps);
                return std::string(out);
            };
            return Rates{text(expected, false), text(real, false), text(real - expected, true)};
        }

        bool AsExpected(int shots, int evaded, int chance) { return std::abs(100.0 * (shots - evaded) - chance) < shots; }

        int Luck(int shots, int evaded, int chance, int spread)
        {
            // Each shot is a throw with a chance of its own. Their misses are taken as those of so many equal throws that
            // have as many misses on average and the same spread: exact where every shot met the same evasion (or none),
            // and close to it else. Added up from the likeliest number outwards; many shots: a normal distribution.
            const double expected = shots - chance / 100.0, v = spread / 10000.0;
            if (v <= 0.0 || expected <= v) return -1;
            if (AsExpected(shots, evaded, chance)) return 50;
            double luck;
            if (v >= 100.0) luck = 50.0 * std::erfc((evaded - expected) / std::sqrt(2.0 * v));
            else
            {
                const double p = 1.0 - v / expected, n = expected / p, step = p / (1.0 - p);
                const int middle = (int)expected;
                double all = 0.0, worse = 0.0, w = 1.0;
                const auto add = [&](int misses) {
                    all += w;
                    worse += misses > evaded ? w : misses == evaded ? w / 2.0 : 0.0;
                };
                for (int j = middle; w > 1e-15; ++j)
                {
                    add(j);
                    if (n - j <= 0.0) break;
                    w *= (n - j) / (j + 1) * step;
                }
                w = 1.0;
                for (int j = middle; j > 0; --j)
                {
                    w *= j / ((n - j + 1) * step);
                    if (w <= 1e-15) break;
                    add(j - 1);
                }
                luck = 100.0 * worse / all;
            }
            return std::max(1, std::min(99, (int)std::lround(luck)));
        }

        int Luck(const Weapon &w) { return Luck(w.rolled, w.evaded, w.chance, w.spread); }

        const char *LuckWord(int luck)
        {
            return luck < 0 ? "" : luck <= 5 ? "very unlucky" : luck <= 25 ? "unlucky" : luck < 75 ? "average" : luck < 95 ? "lucky" : "very lucky";
        }

        uint32_t Ago(const std::string &text) { return (uint32_t)std::strtoul(text.c_str(), nullptr, 10); }

        std::string Words(int moment, const std::string &text)
        {
            const size_t from = std::min(text.find('\n'), text.size() - (text.empty() ? 0 : 1)) + 1;
            std::vector<std::string> w;
            for (size_t at = from; at < text.size();)
            {
                const size_t space = std::min(text.find(' ', at), text.size());
                w.push_back(text.substr(at, space - at));
                at = space + 1;
            }
            const auto word = [&w](size_t i) { return i < w.size() ? w[i] : std::string(); };
            const auto air = [&word](size_t i) { return std::string(word(i) == "air" ? ", out of air" : ""); };
            switch (moment)
            {
                case HULL: return "Hull down to " + word(0) + " of " + word(1);
                case CREW: return "Crew down to " + word(0) + " of " + word(1) + ", " + word(2) + "% of their health left" + air(3);
                case MEMBER:
                {
                    std::string name;
                    for (size_t i = 4; i < w.size(); ++i) name += (name.empty() ? "" : " ") + w[i];
                    return (name.empty() ? Player::ItemTitle("crew " + word(3)) : name) + " down to " + word(0) + " of " + word(1) + " health" + air(2);
                }
                case SYSTEMS:
                {
                    std::string names;
                    for (size_t at = 0; at < word(2).size();)
                    {
                        const size_t comma = std::min(word(2).find(',', at), word(2).size());
                        names += (names.empty() ? "" : ", ") + Player::ItemTitle("system " + word(2).substr(at, comma - at));
                        at = comma + 1;
                    }
                    return word(0) + " of " + word(1) + " systems damaged at once: " + names;
                }
                case JUMP:
                {
                    const int tenths = std::atoi(word(0).c_str());
                    return "Enemy beaten " + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " s before it jumped away";
                }
                default: return std::string();
            }
        }

        void Reset()
        {
            g_fired.clear();
            g_weapons.clear();
            g_health[0] = g_health[1] = Health();
            g_fight = Fight();
        }

        void Tick(ShipManager *own, ShipManager *enemy, const CompleteShip *enemyShip, bool fight, bool beaten)
        {
            // What the ships lost in this tick without a shot: fires, crew, a system's end, an event.
            ShipManager *const ships[2] = {own, enemy};
            for (int i = 0; i < 2; ++i)
            {
                Health now;
                now.ship = ships[i];
                if (ships[i])
                {
                    now.count = ships[i]->vSystemList.size();
                    now.hull = Hull(ships[i]);
                    now.systems = Systems(ships[i]);
                }
                const Health &was = g_health[i];
                if (fight && now.ship && was.ship == now.ship && was.count == now.count)
                {
                    const int hull = was.hull - now.hull - was.shotHull, systems = was.systems - now.systems - was.shotSystems;
                    if (hull > 0 || systems > 0)
                    {
                        Weapon &w = WeaponOf(i, 3, "-");
                        w.hull += std::max(0, hull);
                        w.systems += std::max(0, systems);
                    }
                }
                g_health[i] = now;
            }
            if (g_fight.on) WatchFight(own, enemy, enemyShip, beaten);
        }

        void Begins(ShipManager *own, ShipManager *enemy)
        {
            Fight f;
            f.on = true;
            f.hull = f.low = Hull(own);
            Crew(own, enemy, [&f](CrewMember *member) {
                ++f.crew;
                f.whole += member->health.second;
            });
            f.alive = f.crew;
            f.broken = f.brokenBefore = Broken(own, nullptr);
            if (enemy) f.enemy = enemy->myBlueprint.blueprintName;
            g_fight = f;
            g_fired.clear();   // (FTL numbers its shots anew after a load: a rock isn't an old shot with its number)
        }

        // ---- The live window

        namespace
        {
            Seen g_seen = {};

            void Name(Fought &f, const std::string &enemy) { std::snprintf(f.enemy, sizeof f.enemy, "%s", enemy.c_str()); }

            void Add(Count &to, const Weapon &w)
            {
                if (!w.rolled) return;   // (a beam's: they can't miss)
                to.shots += w.rolled;
                to.missed += w.evaded;
                to.shield += w.shield;
                to.hit += w.hit;
                to.chance += w.chance;
                to.spread += w.spread;
            }

            void Add(Count to[2], const std::vector<Weapon> &weapons)
            {
                for (const Weapon &w : weapons)
                {
                    if (w.side == 1 - w.target) Add(to[w.side], w);
                }
            }

            // The fight at hand ends: its numbers for the window, where this demo's log doesn't have them.
            void NoteEnd()
            {
                if (g_seen.told || Input::GetMode() != Input::Mode::Play) return;
                const uint32_t now = Input::RunTick();
                for (int i = g_seen.fights - 1; i >= 0; --i)
                {
                    Fought &f = g_seen.fought[i];
                    if (f.from >= now) continue;
                    if (!f.known)
                    {
                        f.known = true;
                        f.until = now;
                        Add(f.of, g_weapons);
                        if (!g_fight.enemy.empty()) Name(f, g_fight.enemy);
                    }
                    return;
                }
            }
        }

        void Open(const std::string &demo)
        {
            g_seen = Seen();
            for (const Index::Mark &mark : Index::ReadMarks(demo))
            {
                if (mark.kind != Index::FIGHT || mark.value != 1 || g_seen.fights >= Seen::MOST) continue;
                g_seen.fought[g_seen.fights++].from = mark.tick;
            }
            const std::vector<Index::LogLine> log = Index::ReadLog(demo);
            g_seen.told = std::any_of(log.begin(), log.end(), [](const Index::LogLine &line) { return line.kind == Index::LOG_SHOTS; });
            // (The enemy, since 0.72: a line where the fight ends, before the one of its shots.)
            const auto enemyOf = [](const Index::LogLine &line) { return line.text.substr(0, line.text.find('\n')); };
            for (const Index::LogLine &line : log)
            {
                if (g_seen.told || line.kind != Index::LOG_FOUGHT) continue;
                for (int i = g_seen.fights - 1; i >= 0; --i)
                {
                    if (g_seen.fought[i].from >= line.tick) continue;
                    Name(g_seen.fought[i], enemyOf(line));
                    break;
                }
            }
            if (!g_seen.told) return;
            g_seen.fights = 0;   // (a fight's as its line says; what came after it with it)
            std::string enemy;
            for (const Index::LogLine &line : log)
            {
                if (line.kind == Index::LOG_FOUGHT) enemy = enemyOf(line);
                if (line.kind != Index::LOG_SHOTS) continue;
                if (line.value == 1 || !g_seen.fights)
                {
                    if (g_seen.fights >= Seen::MOST) break;
                    Fought &f = g_seen.fought[g_seen.fights++];
                    f.from = f.until = line.tick;
                    f.known = true;
                    if (line.value == 1) Name(f, enemy);
                }
                Add(g_seen.fought[g_seen.fights - 1].of, Read(line.text));
            }
        }

        const Seen &Kept() { return g_seen; }
        void PutBack(const Seen &seen) { g_seen = seen; }

        static float g_leftTop = 0.f;
        float LeftTop() { return g_leftTop; }

        std::string EnemyTitle(const std::string &blueprint)
        {
            BlueprintManager *b = G_->GetBlueprints();
            const auto ship = b->shipBlueprints.find(blueprint);
            return ship == b->shipBlueprints.end() ? blueprint : ship->second.desc.title.GetText();
        }

        void Render()
        {
            g_leftTop = 0.f;
            if (!Player::HitWindow()) return;
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (!gui || Player::OwnMenuOpen()) return;
            const GL_Color soft = GL_Color(0.7f, 0.73f, 0.77f, 1.f), white = GL_Color(1.f, 1.f, 1.f, 1.f), gold = GL_Color(1.f, 0.88f, 0.55f, 1.f),
                           green = GL_Color(0.55f, 1.f, 0.51f, 1.f), red = GL_Color(1.f, 0.55f, 0.47f, 1.f);
            // The fight at hand, or the last one.
            Fought now = {};
            bool seen = g_fight.on, any = g_fight.on;
            std::string enemy = g_fight.enemy;
            if (g_fight.on) Add(now.of, g_weapons);
            for (int i = g_seen.fights - 1; i >= 0 && !g_fight.on; --i)
            {
                const Fought &f = g_seen.fought[i];
                if (f.from > Input::RunTick()) continue;
                if (f.known) now = f;
                enemy = f.enemy;
                seen = f.known;
                any = true;
                break;
            }
            const int FONT = 10;
            const float PITCH = 14.f, w = 272.f, h = 168.f;
            float y = Player::BarTop() - 36.f - h;
            // (Between the ships; in the flagship's fight, whose window reaches further left, over the player's engines, right
            // of the crew. While one of FTL's windows is open, an event's box or a screen: right of that.)
            const bool open = Player::GameWindowOpen(), boss = !open && gui->combatControl.boss_visual && gui->combatControl.currentTarget;
            float x = open ? 1268.f - w : boss ? 106.f : 590.f;
            if (boss && !Player::WindowMoved(Player::HITS)) g_leftTop = y - 14.f;
            Player::PlaceWindow(Player::HITS, x, y, w, h);
            Style::Dialog(x, y, w, h, "", false);
            Style::SectionLabel(x + 12.f, y - 10.f, "HIT PROBABILITIES");
            Player::WindowClose(true, x, y, w);
            // A column for each side: how many of its shots should have hit, how many did, the difference, and how lucky that is.
            static const float ENDS[] = {174.f, 258.f};
            static const char *const ROWS[] = {"Shots", "Expected hit rate", "Real hit rate", "Difference", "Luck", "Missed", "Stopped by shields", "Hit the ship"};
            const float top = y + 18.f;
            const auto text = [&](float at, float ry, const std::string &what, const GL_Color &color) {
                CSurface::GL_SetColor(color);
                freetype::easy_print(FONT, at, ry, what);
            };
            const auto strong = [](int row) { return row >= 1 && row <= 4; };
            // (Which fight, by its enemy; under it the two sides.)
            std::string told = g_fight.on ? "This fight" : any ? "Last fight" : "No fight yet";
            if (any && !enemy.empty()) told += ": " + EnemyTitle(enemy);
            text(x + 14.f, top, Style::Fit(FONT, told, w - 28.f), gold);
            for (int i = 0; i < 8; ++i) text(x + 14.f, top + PITCH * (float)(i + 2), ROWS[i], strong(i) ? white : soft);
            told += ";";
            for (int side = 0; side < 2; ++side)
            {
                const Count &of = now.of[side];
                const bool known = seen && of.shots > 0;
                const int luck = known ? Luck(of.shots, of.missed, of.chance, of.spread) : -1;
                // (Green: good for the player, red: bad; the enemy's luck is the player's bad luck.)
                const bool much = luck >= 75, little = luck >= 0 && luck <= 25;
                const GL_Color &color = (side ? little : much) ? green : (side ? much : little) ? red : white;
                const Rates rates = RatesOf(of.shots, of.missed, of.chance, 0);
                const std::string values[] = {std::to_string(of.shots), rates.expected, rates.real, rates.difference, luck < 0 ? "-" : LuckWord(luck),
                                              std::to_string(of.missed), std::to_string(of.shield), std::to_string(of.hit)};
                const auto right = [&](int row, const std::string &what, const GL_Color &as) {
                    CSurface::GL_SetColor(as);
                    freetype::easy_printRightAlign(FONT, x + ENDS[side], top + PITCH * (float)row, what);
                };
                right(1, side ? "Enemy" : "Ours", gold);
                for (int i = 0; i < 8; ++i)
                    right(i + 2, known ? values[i] : i == 0 && seen ? "0" : "-", !known ? soft : i == 3 || i == 4 ? color : strong(i) ? white : soft);
                for (const std::string &value : values) told += " " + value;
                told += side ? " (" + std::to_string(luck) + ")" : " (" + std::to_string(luck) + ");";
            }
            CSurface::GL_SetColor(white);
        }

        std::vector<Line> Ends(ShipManager *own, ShipManager *enemy, bool lost)
        {
            NoteEnd();
            std::vector<Line> lines;
            const std::string shots = TakeShots();
            if (!shots.empty()) lines.push_back(Line{Index::LOG_SHOTS, 1, shots});
            if (g_fight.on && !lost) Moments(own, enemy, lines);
            g_fight = Fight();
            return lines;
        }

        std::vector<Line> Rest()
        {
            std::vector<Line> lines;
            const std::string shots = TakeShots();
            if (!shots.empty()) lines.push_back(Line{Index::LOG_SHOTS, 0, shots});
            return lines;
        }

        bool Rolling(const ShipManager *ship) { return g_watch && g_watch->ship == ship && !g_watch->rolled; }

        // The chance of ShipManager::GetDodged, which is about to roll (as it works it out itself).
        int Chance(ShipManager *ship)
        {
            if (!ship->_targetable.hostile || ship->bJumping) return -1;   // (beaten, or on its way: every shot misses)
            const bool cloaked = ship->cloakSystem && ship->HasSystem(10) && ship->cloakSystem->bTurnedOn;
            return std::max(0, std::min(100, ship->GetDodgeFactor() + (cloaked ? 60 : 0)));
        }

        void Rolled(int chance, bool dodged)
        {
            g_watch->rolled = true;
            g_watch->dodged = dodged;
            g_watch->chance = chance < 0 ? -1 : dodged ? std::max(1, chance) : std::min(99, chance);
        }
    }
}

// ---- Hooks

HOOK_METHOD_PRIORITY(ProjectileFactory, GetProjectile, -8500, () -> Projectile *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ProjectileFactory::GetProjectile -> Begin (RewindFights.cpp)\n")
    Projectile *projectile = super();
    if (projectile && blueprint) Rewind::Fights::Fired(projectile->selfId, blueprint->name);
    return projectile;
}

HOOK_METHOD_PRIORITY(SpaceDrone, GetNextProjectile, -8500, () -> Projectile *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> SpaceDrone::GetNextProjectile -> Begin (RewindFights.cpp)\n")
    Projectile *projectile = super();
    if (projectile && blueprint) Rewind::Fights::Fired(projectile->selfId, blueprint->name);
    return projectile;
}

HOOK_METHOD_PRIORITY(ShipManager, GetDodged, -8500, () -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipManager::GetDodged -> Begin (RewindFights.cpp)\n")
    if (!Rewind::Fights::Rolling(this)) return super();
    const int chance = Rewind::Fights::Chance(this);
    const bool dodged = super();
    Rewind::Fights::Rolled(chance, dodged);
    return dodged;
}

HOOK_METHOD_PRIORITY(Projectile, CollisionCheck, -8500, (Collideable *other) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> Projectile::CollisionCheck -> Begin (RewindFights.cpp)\n")
    Rewind::Fights::Watch watch;
    const bool on = Rewind::Fights::Begin(watch, this, other, Rewind::Fights::SHOT);
    super(other);
    if (on) Rewind::Fights::End(watch, Rewind::Fights::SHOT);
}

HOOK_METHOD_PRIORITY(BombProjectile, CollisionCheck, -8500, (Collideable *other) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> BombProjectile::CollisionCheck -> Begin (RewindFights.cpp)\n")
    Rewind::Fights::Watch watch;
    const bool on = Rewind::Fights::Begin(watch, this, other, Rewind::Fights::BOMB);
    // (It arrives as its flight's animation turns back, and rolls its miss then: by the dodge's own function, which some
    // of FTL's builds have a second copy of here, out of the hook's sight. It goes off as its other animation starts.)
    const bool arrived = flight_animation.tracker.reverse, off = death_animation.tracker.running;
    const int chance = on && !arrived ? Rewind::Fights::Chance(watch.ship) : 0;
    super(other);
    if (!on) return;
    if (!arrived && flight_animation.tracker.reverse && !watch.rolled) Rewind::Fights::Rolled(chance, bMissed);
    watch.off = !off && death_animation.tracker.running;
    Rewind::Fights::End(watch, Rewind::Fights::BOMB);
}

HOOK_METHOD_PRIORITY(BeamWeapon, CollisionCheck, -8500, (Collideable *other) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> BeamWeapon::CollisionCheck -> Begin (RewindFights.cpp)\n")
    Rewind::Fights::Watch watch;
    const bool on = Rewind::Fights::Begin(watch, this, other, Rewind::Fights::BEAM);
    super(other);
    if (on) Rewind::Fights::End(watch, Rewind::Fights::BEAM);
}

HOOK_METHOD_PRIORITY(PDSFire, CollisionCheck, -8500, (Collideable *other) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> PDSFire::CollisionCheck -> Begin (RewindFights.cpp)\n")
    Rewind::Fights::Watch watch;
    const bool on = Rewind::Fights::Begin(watch, this, other, Rewind::Fights::BATTERY);
    super(other);
    if (on) Rewind::Fights::End(watch, Rewind::Fights::BATTERY);
}
