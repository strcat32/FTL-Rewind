#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

// The steps of FTL's that take the most of a tick, done here in a quicker way with the very same result, bit for bit.
// Only while a watched demo's ticks run unseen: a jump, and what runs ahead of a pause. A game being played or recorded,
// the parts of a demo that are shown and VERIFY run FTL's own code alone, so no run is ever verified by this.
// - ROOMS, ShipGraph::ConnectivityDFS: how many open doors away every room is from one. FTL's oxygen asks it for each
//   room in every tick, and FTL goes through the doors with four or five lists made and thrown away for each answer.
// - FIRE, Spreader<Fire>::UpdateSpread, on a ship where nothing burns: FTL asks each square of it for its neighbours'
//   fire all the same. What is left to do there: the squares' animations.
// - FRAMES, Animation::Update: hundreds in a tick, most of them standing still.
// - LISTS, BlueprintManager::GetBlueprintList: each time a ship is asked for a piece of equipment, some twenty times a
//   tick, FTL first looks whether the name is one of the game's lists. It hardly ever is.
// Where a case isn't one of the plain ones, FTL's own code runs. rewind.cfg "faster_ticks off": always. (Development:
// "faster_ticks check" runs both and compares them, and a list, "rooms,fire", says which to use.)
namespace Rewind
{
    namespace Faster
    {
        enum Part { ROOMS = 1, FIRE = 2, FRAMES = 4, LISTS = 8, ALL = 15 };

        static int g_parts = -1;                     // those in use; -1: rewind.cfg not read yet
        static bool g_check = false;
        static bool g_on = false;                    // in this tick

        static void Setup()
        {
            const std::string value = Config("faster_ticks");
            g_parts = value == "off" ? 0 : ALL;
        }

        static inline bool Does(Part part) { return g_on && (g_parts & part) != 0; }

        void BeforeTick()
        {
            if (g_parts < 0) Setup();
            g_on = g_parts != 0 && Tick::Unseen() && Player::Watching() && !Player::Verifying();
        }

        void AfterTick()
        {
            g_on = false;
        }

        // The open doors between `room` and each of the ship's rooms, -1 where none lead: FTL's search takes every way
        // there and keeps the shortest. False: not a plain case.
        static bool Reach(const ShipGraph &graph, int room, std::vector<int> &reach)
        {
            const int rooms = (int)graph.rooms.size();
            if (room < 0 || room >= rooms) return false;
            static const int MOST = 256;
            static int from[MOST], to[MOST];
            int open = 0;
            for (const Door *door : graph.doors)
            {
                if (!door->bOpen && !door->forcedOpen.running) continue;
                if (door->iRoom1 < 0 || door->iRoom1 >= rooms || door->iRoom2 < 0 || door->iRoom2 >= rooms || open == MOST) return false;
                from[open] = door->iRoom1;
                to[open++] = door->iRoom2;
            }
            reach.assign(rooms, -1);
            reach[room] = 0;
            bool more = open > 0;
            for (int away = 1; more; ++away)
            {
                more = false;
                for (int i = 0; i < open; ++i)
                {
                    int &a = reach[from[i]], &b = reach[to[i]];
                    if (a == away - 1 && b < 0) { b = away; more = true; }
                    else if (b == away - 1 && a < 0) { a = away; more = true; }
                }
            }
            return true;
        }

        // A tick's time, for an animation.
        static inline float Step() { return G_->GetCFPS()->SpeedFactor * 0.0625f; }

        // Animation::Update: the animation's time goes on by a tick's, and its frame with it. False, nothing changed: not a
        // plain case (a frame with a sound, one drawn by lot).
        static inline __attribute__((always_inline)) bool Advance(Animation &animation, const float step)
        {
            AnimationTracker &t = animation.tracker;
            const int frames = animation.info.numFrames;
            if (frames < 1) return false;
            if (!t.running)
            {
                if (t.done && animation.fadeOut > 0.f) animation.fadeOut -= step;
                if (!animation.randomizeFrames && animation.currentFrame != 0) animation.currentFrame = 0;
                return true;
            }
            if (!(t.time > 0.f) || !(t.current_time <= 1000.f * t.time)) return false;
            const float count = (float)frames;
            auto frameAt = [&](float time) {
                float part = time / t.time;
                if (!(part > 0.f)) part = 0.f;
                return std::min((int)(part * count), frames - 1);
            };
            // (The frame it was at only matters where a new one does something.)
            const bool plain = !animation.randomizeFrames && animation.soundQueue.empty();
            const int before = plain ? 0 : frameAt(t.current_time);
            float time = t.current_time, delay = t.currentDelay;
            bool done = t.done;
            if (t.loop && delay > 0.f) delay -= step;
            else
            {
                if (t.loop && time == (t.reverse ? 0.f : t.time))
                {
                    delay = t.loopDelay;
                    time = t.reverse ? t.time : 0.f;
                }
                time = t.reverse ? time - step : time + step;
                if (t.reverse ? time <= 0.f : time > t.time)
                {
                    if (t.loop) delay = t.loopDelay;
                    else done = true;
                    time = t.reverse ? 0.f : t.time;
                }
            }
            const int after = frameAt(time);
            if (!plain && after != before)
            {
                if (animation.randomizeFrames) return false;
                if ((size_t)after < animation.soundQueue.size() && !animation.soundQueue[after].empty()) return false;
            }
            t.current_time = time;
            t.currentDelay = delay;
            t.done = done;
            if (done && animation.fadeOut > 0.f) animation.fadeOut -= step;
            if (!animation.randomizeFrames) animation.currentFrame = after;
            return true;
        }

        // The squares of a ship's rooms, in the order FTL goes through them. False: something burns on the ship (or beside
        // a room, which would spread into it), did in the last tick, or the grid isn't FTL's plain one.
        static const int SQUARE = 35, MOST_SQUARES = 1600;
        static Fire *g_squares[MOST_SQUARES];
        static int g_squareCount = 0;

        static bool NothingBurns(Spreader_Fire &fires, const ShipGraph &graph)
        {
            g_squareCount = 0;
            std::vector<std::vector<Fire>> &grid = fires.grid;
            const int columns = (int)grid.size();
            for (size_t id = 0; id < graph.rooms.size(); ++id)
            {
                const Room *room = graph.rooms[id];
                if (!room || room->iRoomId != (int)id) return false;
                const int x0 = (room->rect.x + 17) / SQUARE, y0 = (room->rect.y + 17) / SQUARE;
                const int x1 = x0 + room->rect.w / SQUARE, y1 = y0 + room->rect.h / SQUARE;
                if (x0 >= x1 || y0 >= y1) continue;
                if (x0 < 0 || y0 < 0 || x1 > columns) return false;
                for (int x = std::max(x0 - 1, 0); x < std::min(x1 + 1, columns); ++x)
                {
                    std::vector<Fire> &column = grid[x];
                    const int rows = (int)column.size();
                    if (y1 > rows) return false;
                    if (x < x0 || x == x1)           // (the squares beside the room; off the grid, FTL doesn't look either)
                    {
                        for (int y = y0; y < y1; ++y)
                        {
                            if (column[y].fDamage > 0.f) return false;
                        }
                        continue;
                    }
                    if ((y0 > 0 && column[y0 - 1].fDamage > 0.f) || (y1 < rows && column[y1].fDamage > 0.f)) return false;
                    for (int y = y0; y < y1; ++y)
                    {
                        Fire &fire = column[y];
                        if (fire.fDamage > 0.f || fire.bWasOnFire || g_squareCount == MOST_SQUARES) return false;
                        g_squares[g_squareCount++] = &fire;
                    }
                }
            }
            return true;
        }

        static void Rest(Spreader_Fire &fires, const ShipGraph &graph)
        {
            const float step = Step();
            for (int i = 0; i < g_squareCount; ++i)
            {
                Fire &fire = *g_squares[i];
                fire.fDeathTimer = -1.f;
                fire.fStartTimer = 0.f;
                if (!Advance(fire.fireAnimation, step)) fire.fireAnimation.Update();
                Animation &smoke = fire.smokeAnimation;
                if (!Advance(smoke, step)) smoke.Update();
                if (smoke.tracker.done && smoke.fadeOut <= 0.f)
                {
                    smoke.tracker.running = false;
                    smoke.tracker.current_time = 0.f;
                }
            }
            if (fires.iShipId != 0) return;
            fires.count = 0;
            for (int id = 0; id < (int)graph.rooms.size(); ++id)
            {
                if (id < (int)fires.roomCount.size()) fires.roomCount[id] = 0;
                else fires.CounterRoom(id);
            }
            G_->GetSoundControl()->UpdateSoundLoop("fire", 0.f);
        }

        // The names asked for that had no list, for as long as the lists are as many (they come with the game's data) and
        // the expansion, which has some of its own, is on or off as it was.
        struct Unlisted
        {
            char name[31];
            uint8_t length;                          // 0: none
        };
        static Unlisted g_unlisted[128];
        static const BlueprintManager *g_listsOf = nullptr;
        static size_t g_listCount = 0;
        static bool g_listsDlc = false;

        // The name's place there; null: a name too long for it.
        static Unlisted *PlaceOf(const BlueprintManager &blueprints, const std::string &name)
        {
            const bool dlc = Settings::GetDlcEnabled();
            const size_t count = blueprints.blueprintLists.size();
            if (g_listsOf != &blueprints || g_listCount != count || g_listsDlc != dlc)
            {
                std::memset(g_unlisted, 0, sizeof g_unlisted);
                g_listsOf = &blueprints;
                g_listCount = count;
                g_listsDlc = dlc;
            }
            const size_t length = name.size();
            if (length == 0 || length > sizeof(Unlisted::name)) return nullptr;
            uint32_t hash = 2166136261u;
            for (size_t i = 0; i < length; ++i) hash = (hash ^ (uint8_t)name[i]) * 16777619u;
            return &g_unlisted[(hash ^ (hash >> 15)) % 128];
        }

        static inline bool Is(const Unlisted &known, const std::string &name)
        {
            return known.length == name.size() && std::memcmp(known.name, name.data(), name.size()) == 0;
        }

    }
}

HOOK_METHOD_PRIORITY(ShipGraph, ConnectivityDFS, -9000, (int roomId) -> std::vector<int>)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipGraph::ConnectivityDFS -> Begin (RewindFaster.cpp)\n")
    using namespace Rewind::Faster;
    if (!Does(ROOMS)) return super(roomId);
    std::vector<int> reach;
    if (!Reach(*this, roomId, reach))
    {
        return super(roomId);
    }
    return reach;
}

HOOK_METHOD_PRIORITY(Animation, Update, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> Animation::Update -> Begin (RewindFaster.cpp)\n")
    using namespace Rewind::Faster;
    if (!Does(FRAMES))
    {
        super();
        return;
    }
    if (!Advance(*this, Step())) super();
}

HOOK_METHOD_PRIORITY(BlueprintManager, GetBlueprintList, -9000, (const std::string &name) -> std::vector<std::string>)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> BlueprintManager::GetBlueprintList -> Begin (RewindFaster.cpp)\n")
    using namespace Rewind::Faster;
    Unlisted *place = Does(LISTS) ? PlaceOf(*this, name) : nullptr;
    if (!place) return super(name);
    if (Is(*place, name))
    {
        return std::vector<std::string>();
    }
    std::vector<std::string> list = super(name);
    if (list.empty())
    {
        std::memcpy(place->name, name.data(), name.size());
        place->length = (uint8_t)name.size();
    }
    return list;
}

HOOK_METHOD_PRIORITY(Spreader_Fire, UpdateSpread, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> Spreader_Fire::UpdateSpread -> Begin (RewindFaster.cpp)\n")
    using namespace Rewind::Faster;
    if (!Does(FIRE))
    {
        super();
        return;
    }
    const ShipGraph &graph = *ShipGraph::GetShipInfo(iShipId);
    if (!NothingBurns(*this, graph))
    {
        super();
        return;
    }
    Rest(*this, graph);
}
