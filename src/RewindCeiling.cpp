#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

// The map ceiling (since 0.73): all the scrap that a sector's own map holds, every beacon's together, as the run arrives
// in it (META's sector_ceiling). What the site calls "Mean ceiling" is the mean of a thousand maps of such a sector; this
// is the one that was played.
//
// A beacon's worth is counted as RewindMeasure.cpp counts it for the mean: the most scrap its event can give, its own, the
// best of its choices, and where a ship is fought the better of what comes after its ship is destroyed and after its crew
// is dead. FTL has made the beacons' events with their choices by then, so those numbers are the map's own. What a fight
// pays it makes only as the fight ends, by chance; so that is taken as it is on average, from the game's data (its events'
// templates, a mod's too), with dice of our own.
//
// It only reads: no event is made, nothing of the game's is written, none of its random numbers is drawn.
namespace Rewind
{
    namespace Ceiling
    {
        namespace
        {
            // (xorshift: the same numbers on every system, from the same start for every map.)
            struct Dice
            {
                uint32_t state = 0x9E3779B9u;
                int Below(int n)
                {
                    state ^= state << 13;
                    state ^= state >> 17;
                    state ^= state << 5;
                    return n > 1 ? (int)(state % (uint32_t)n) : 0;
                }
                int Between(int least, int most) { return most > least ? least + Below(most - least + 1) : least; }
            };

            // What a low, a medium and a high reward pays, by the game's rule: each sector pays a step more, Easy is a step
            // ahead of Normal, Hard one behind (its first two sectors pay the same). Measured with FTL's own GenerateReward
            // ("measure rewards"), and the same as Mike Hopley's tables on the site.
            const int PAYS[9][3][2] = {
                {{7, 10}, {12, 19}, {19, 23}}, {{10, 14}, {16, 27}, {27, 32}}, {{13, 18}, {21, 35}, {35, 41}},
                {{16, 23}, {26, 42}, {42, 51}}, {{19, 27}, {31, 50}, {50, 60}}, {{22, 31}, {36, 58}, {58, 69}},
                {{25, 35}, {40, 66}, {66, 79}}, {{28, 39}, {45, 74}, {74, 88}}, {{31, 44}, {50, 81}, {81, 97}}};

            struct Walk
            {
                EventGenerator *events = nullptr;
                Dice dice;
                int step = 0;            // the line of PAYS
                bool chance = false;     // a fight was in it: another walk can come out differently
            };
            const int DEEPEST = 16;

            int RewardOf(Walk &w, const RewardDesc &reward)
            {
                static const char *const PAYING[] = {"standard", "stuff", "scrap_only", "fuel", "missiles", "droneparts", "weapon", "drone", "augment"};
                if (reward.level < 0 || std::none_of(std::begin(PAYING), std::end(PAYING), [&](const char *kind) { return reward.reward == kind; })) return 0;
                int level = reward.level > 2 ? w.dice.Below(3) : reward.level;
                if (reward.reward == "stuff" && w.dice.Below(16)) level = 0;   // (its scrap is a low one's, but for one in sixteen)
                return w.dice.Between(PAYS[w.step][level][0], PAYS[w.step][level][1]);
            }

            int AmountOf(Walk &w, const RandomAmount &amount)
            {
                if (amount.max <= 0 || (amount.chanceNone > 0.f && w.dice.Below(10000) < (int)std::lround(amount.chanceNone * 10000.0))) return 0;
                return std::max(0, w.dice.Between(amount.min, amount.max));
            }

            int AfterFight(Walk &w, const ShipEvent &ship, int depth);

            // An event that isn't made yet, by its name in the game's data (a list's: one of the events in it).
            int Named(Walk &w, const std::string &name, int depth)
            {
                if (name.empty() || depth > DEEPEST) return 0;
                const auto list = w.events->eventLists.find(name);
                if (list != w.events->eventLists.end() && !list->second.empty()) return Named(w, list->second[w.dice.Below((int)list->second.size())], depth + 1);
                auto known = w.events->events.find(name);
                if (known == w.events->events.end())
                {
                    known = w.events->usedEvents.find(name);
                    if (known == w.events->usedEvents.end()) return 0;
                }
                const EventTemplate *event = known->second;
                if (!event) return 0;
                int worth = AmountOf(w, event->resources.scrap) + RewardOf(w, event->reward);
                if (event->shipTemplate.hostile && !event->shipTemplate.shipEventName.empty())
                {
                    const auto ship = w.events->shipTemplates.find(event->shipTemplate.shipEventName);
                    if (ship != w.events->shipTemplates.end()) worth += AfterFight(w, ship->second, depth);
                }
                int best = 0;
                for (const auto &choice : event->choices) best = std::max(best, Named(w, choice.eventName, depth + 1));
                return worth + best;
            }

            int AfterFight(Walk &w, const ShipEvent &ship, int depth)
            {
                w.chance = true;
                const int destroyed = Named(w, ship.destroyed, depth + 1), crewDead = Named(w, ship.deadCrew, depth + 1);
                return std::max(destroyed, crewDead);
            }

            // An event of the map. `ship`: the one at the beacon, as an event above this one brought it (a choice's event
            // turns it hostile without naming it again).
            int Made(Walk &w, const LocationEvent *event, const ShipEvent *ship, int depth)
            {
                if (!event || depth > DEEPEST) return 0;
                int worth = std::max(0, event->stuff.scrap) + std::max(0, event->reward.scrap);
                if (event->ship.present && !(event->ship.destroyed.empty() && event->ship.deadCrew.empty())) ship = &event->ship;
                if (ship && event->ship.hostile)
                {
                    worth += AfterFight(w, *ship, depth);
                    ship = nullptr;   // (fought: no second fight with it further down)
                }
                int best = 0;
                for (const auto &choice : event->choices) best = std::max(best, Made(w, choice.event, ship, depth + 1));
                return worth + best;
            }
        }

        int Of(StarMap *map)
        {
            EventGenerator *events = G_->GetEventGenerator();
            SettingValues *settings = G_->GetSettings();
            if (!map || !events || !settings || map->locations.empty()) return -1;
            Walk w;
            w.events = events;
            w.step = std::max(0, std::min(8, map->worldLevel + (settings->difficulty == 0 ? 1 : settings->difficulty == 1 ? 0 : -1)));
            const int WALKS = 128;
            double all = 0.0;
            for (const Location *beacon : map->locations)
            {
                if (!beacon || !beacon->event) continue;
                w.chance = false;
                double sum = Made(w, beacon->event, nullptr, 0);
                int walks = 1;
                for (; w.chance && walks < WALKS; ++walks) sum += Made(w, beacon->event, nullptr, 0);
                all += sum / walks;
            }
            return (int)(all + 0.5);
        }

        // The last map made, for the time line. FTL makes a sector's map a moment after the sector's number has counted up
        // (the jump there takes its time), so it is counted as it is made. A load makes the run's map again, the same one
        // (CarryOver): that is where the sector comes from that a demo begins in, or that a run was saved in on arrival.
        static int g_made = -1, g_level = -1;
        static bool g_more = false;   // a secret sector's, just arrived in
        void NoteMap(StarMap *map, bool again)
        {
            g_made = Of(map);
            g_level = map ? map->worldLevel : -1;
            g_more = map && map->bSecretSector && !again;
        }

        void OfSector(int level, int &ceiling)
        {
            if (g_made < 0 || g_level != level) return;
            if (ceiling < 0) ceiling = g_made;
            else if (g_more) ceiling += g_made;   // (a secret sector has no number of its own: the sector's that led there)
            g_more = false;
        }
    }
}
