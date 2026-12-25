#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

// Auxiliary info while a demo is watched (OPTIONS' AUXILIARY INFO; the enemy's missiles and drone parts with full
// sensors are the player's, RenderSensors):
// - Each room's oxygen in percent, on both ships, with full sensors (room_oxygen, the O key; Zeso Dzleasa's idea): a
//   small number in the room's bottom right corner where it has less than all its oxygen, green to orange to red (the
//   crew suffocating), drawn with the ship (ShipManager::OnRender), only where FTL drew its rooms (not a neutral
//   ship's, whose hull alone it shows). Not in a room blacked out, nor while the ship jumps.
// - Weapon timing (travel_bars; Mike Hopley's earlier work, Zeso Dzleasa's idea): beside each enemy weapon's charge bar
//   (on full sensors, or where the player's sensors show them), after the weapon fired, two bars for its shot's flight:
//   the left one until it reaches the player's shields (empty while none are up, or once it is past them), the right one
//   until it reaches its target on the ship; a missile, which the shields don't stop, has the right one alone. The
//   player's own shots the same way, in two flat bars over each of their weapons' boxes. A weapon's several shots on
//   their way (a burst, flak's pieces) are each a fill of their own, in a slightly different shade; one stays until it
//   hits, is stopped, or has missed. FTL flies a shot in two legs (1.6.9's code): in the enemy's space
//   straight along its heading (Projectile::OnUpdate) until it is more than 800 px out on either axis
//   (SpaceManager::OnLoop), then from a point on a circle round the player's space (600 px round 200,200, at its
//   entryAngle in degrees, random as it enters unless the weapon set one: Projectile::EnterDestinationSpace) straight to
//   its target; the shields stop it where it crosses their ellipse (Shields::CollisionTest: the centre, a, and
//   ellipseRatio times a). Both legs at the same speed: the bar is the length flown over the whole. Before it enters,
//   the second leg's length is the mean over the circle, unless its angle is set; then it is exact (and the bar goes on
//   from where it was, at the exact leg's pace: Progress). Lasers, missiles
//   and flak (beams hit at once, bombs aren't flown).
// - The enemy's jump away, with full sensors: over FTL's "FTL charging" / "Jump imminent" / "FTL delayed", a bar of its
//   FTL drive's charge, the imminent part shaded red, and the seconds until the enemy ship jumps away (RenderEscape).
namespace Rewind
{
    namespace Aux
    {
        // ---- The shots in flight

        struct Shot
        {
            const ProjectileFactory *weapon;   // (compared only, never read through)
            const Projectile *projectile;      // (the same: Live finds it among the shots in flight first)
            unsigned selfId;
            int ownerId;
            int ship;                          // the firing ship's (0 the player's, 1 the enemy's)
            Pointf from;                       // where it left the weapon, in the firing ship's space
            uint32_t tick;                     // the tick it left at (a restore to before it: not this shot)
            float shieldGuess, hullGuess;      // the second leg's length to the shields, and to the target, as the first leg
                                               // showed them (-1: not seen)
            float first;                       // the first leg's length, by the heading it left with (-1: none)
            bool missile;                      // (the shields don't stop it)
        };
        // (A ring outside the game's memory: a restore leaves it as it is, and each entry is checked against the shots
        // the game has.)
        static const int SHOTS = 64;
        static Shot g_shots[SHOTS];
        static int g_nextShot = 0;
        static const ProjectileFactory *g_drawing = nullptr;   // the weapon whose charge bar FTL draws now
        static const int MISSILE = 1;                          // (a weapon blueprint's type)

        // A shot's first leg: from where it left, along its heading, until it is 800 px out on either axis (-1: none).
        static float FirstLeg(const Pointf &from, float heading)
        {
            const float h = heading * 3.14159274f / 180.f, dx = std::cos(h), dy = std::sin(h);
            float first = 1e9f;
            if (dx > 1e-6f) first = std::min(first, (800.f - from.x) / dx);
            if (dx < -1e-6f) first = std::min(first, (-800.f - from.x) / dx);
            if (dy > 1e-6f) first = std::min(first, (800.f - from.y) / dy);
            if (dy < -1e-6f) first = std::min(first, (-800.f - from.y) / dy);
            return first > 0.f && first <= 5000.f ? first : -1.f;
        }

        static void Fired(const ProjectileFactory *weapon, const Projectile *projectile)
        {
            if (!projectile || !weapon || (weapon->iShipId != 0 && weapon->iShipId != 1) || !weapon->blueprint) return;
            const int type = weapon->blueprint->type;   // (0 laser, 1 missile, 2 beam, 3 bomb, 4 flak)
            if (type != 0 && type != 1 && type != 4) return;
            // (The first leg as it leaves: for a shot first drawn in its second leg, after a seek.)
            g_shots[g_nextShot] = Shot{weapon, projectile, projectile->selfId, projectile->ownerId, weapon->iShipId, projectile->position, Input::RunTick(), -1.f,
                                       -1.f, FirstLeg(projectile->position, projectile->heading), type == MISSILE};
            g_nextShot = (g_nextShot + 1) % SHOTS;
        }

        // The shot as the game has it now, if it is still flying.
        static const Projectile *Live(const Shot &shot)
        {
            if (!shot.projectile || shot.tick > Input::RunTick()) return nullptr;
            WorldManager *world = G_->GetWorld();
            if (!world) return nullptr;
            for (const Projectile *p : world->space.projectiles)
            {
                if (p != shot.projectile) continue;
                if (p->selfId != shot.selfId || p->ownerId != shot.ownerId || p->dead || p->startedDeath) return nullptr;
                return p;
            }
            return nullptr;
        }

        static float Length(const Pointf &a, const Pointf &b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

        // Where a shot enters the player's space at an angle (degrees), as FTL puts it.
        static Pointf EntryPoint(float angle)
        {
            const float r = angle * 3.14159274f / 180.f;
            return Pointf(std::cos(r) * 0.75f * 800.f + 200.f, std::sin(r) * 0.75f * 800.f + 200.f);
        }

        // The second leg's length from `from` towards `target`: to where it crosses the shields' ellipse (none: to the
        // target).
        static float SecondLeg(const Pointf &from, const Pointf &target, const Shields *shields)
        {
            const float whole = Length(from, target);
            if (!shields || shields->baseShield.a <= 0.f || shields->ellipseRatio <= 0.f || whole <= 0.f) return whole;
            const float a = shields->baseShield.a, b = shields->ellipseRatio * a;
            const float ux = (from.x - (float)shields->baseShield.center.x) / a, uy = (from.y - (float)shields->baseShield.center.y) / b;
            const float vx = (target.x - from.x) / a, vy = (target.y - from.y) / b;
            const float A = vx * vx + vy * vy, B = 2.f * (ux * vx + uy * vy), C = ux * ux + uy * uy - 1.f;
            if (C <= 0.f) return 0.f;   // (in them already)
            const float disc = B * B - 4.f * A * C;
            if (A <= 0.f || disc < 0.f) return whole;
            const float s = (-B - std::sqrt(disc)) / (2.f * A);
            return s >= 0.f && s <= 1.f ? s * whole : whole;
        }

        // How far a shot is on its way, each 0 to 1: to where it meets the other ship's shields (-1: none are up that
        // stop it, a missile only a super shield, or it is past them), and to its target (-1: it has missed, or isn't to
        // be shown).
        struct Way
        {
            float shields, hull;
        };

        // While the second leg's start is unknown its length is a guess (the mean over the circle). Where it enters, the
        // guess becomes the exact length: a bar goes on from where the guess had it, so it doesn't jump there, and
        // fills the rest over the exact second leg, full as the shot arrives.
        static Way Progress(Shot &shot, const Projectile *p)
        {
            Way way = {-1.f, -1.f};
            ShipManager *target = G_->GetShipManager(1 - shot.ship);
            const Shields *shields = target ? target->shieldSystem : nullptr;
            // (A missile passes the shields' layers; a super shield stops it as any shot.)
            const bool up = shields && (shields->shields.power.super.first > 0 || (!shot.missile && shields->shields.power.first > 0));
            // (The first leg, by the heading the shot left with. As it enters the other ship's space its heading turns to
            // its target, so the length is kept from the first leg: worked out again from the new heading it came out
            // several times too long, and the bar jumped there, by a third of it for the player's shots.)
            if (p->currentSpace != p->destinationSpace) shot.first = FirstLeg(shot.from, p->heading);
            const float first = shot.first;
            if (first <= 0.f || p->passedTarget) return way;
            const bool entered = p->currentSpace == p->destinationSpace;
            float toShields = 0.f, toHull = 0.f;   // the second leg's lengths
            if (entered || p->entryAngle != -1.f)
            {
                const Pointf entry = EntryPoint(p->entryAngle);
                toShields = SecondLeg(entry, p->target, shields);
                toHull = Length(entry, p->target);
            }
            else
            {
                // (Where it will enter isn't drawn yet: the mean over the circle.)
                const int N = 24;
                for (int i = 0; i < N; ++i)
                {
                    const Pointf entry = EntryPoint(360.f * (float)i / (float)N);
                    toShields += SecondLeg(entry, p->target, shields) / (float)N;
                    toHull += Length(entry, p->target) / (float)N;
                }
            }
            if (!entered)
            {
                shot.shieldGuess = toShields;
                shot.hullGuess = toHull;
                const float done = std::min(Length(p->position, shot.from), first);
                if (up) way.shields = done / (first + toShields);
                way.hull = done / (first + toHull);
                return way;
            }
            const float done = Length(p->position, EntryPoint(p->entryAngle));
            // (A bar's share the first leg had, by the guess; not seen in the first leg (a seek landed after it): exact.)
            auto filled = [first, done](float guess, float exact) {
                const float atEntry = first / (first + (guess >= 0.f ? guess : exact));
                return atEntry + (1.f - atEntry) * (exact > 0.f ? std::min(1.f, done / exact) : 1.f);
            };
            if (up && done < toShields) way.shields = filled(shot.shieldGuess, toShields);
            way.hull = filled(shot.hullGuess, toHull);
            return way;
        }

        // A weapon's shots on their way (a burst's, a flak's pieces: several), each its own fill in the bar, in a
        // slightly different colour by the order they left in (the first the bar's own cyan); drawn the furthest first,
        // so each nearer one shows over it.
        struct Fill
        {
            Way way;
            int colour;
        };
        static const int FILLS = 8;
        static const GL_Color FILL_COLOURS[] = {GL_Color(0.35f, 0.85f, 1.f, 1.f), GL_Color(0.3f, 0.55f, 1.f, 1.f),
                                                GL_Color(0.45f, 1.f, 0.8f, 1.f), GL_Color(0.72f, 0.76f, 1.f, 1.f),
                                                GL_Color(0.2f, 0.72f, 0.75f, 1.f)};
        static const int COLOURS = (int)(sizeof(FILL_COLOURS) / sizeof(FILL_COLOURS[0]));

        static GL_Color FillColour(const Fill &fill, float alpha)
        {
            GL_Color c = FILL_COLOURS[fill.colour % COLOURS];
            c.a = alpha;
            return c;
        }

        // This weapon's shots on their way, the furthest first (none: 0).
        static int WeaponFills(const ProjectileFactory *weapon, Fill *fills)
        {
            struct Flying
            {
                uint32_t tick;
                unsigned selfId;
                Way way;
            } flying[FILLS];
            int n = 0;
            for (Shot &shot : g_shots)
            {
                if (shot.weapon != weapon || n == FILLS) continue;
                const Projectile *p = Live(shot);
                if (!p) continue;
                const Way way = Progress(shot, p);
                if (way.hull >= 0.f) flying[n++] = Flying{shot.tick, shot.selfId, way};
            }
            // (Their colours by the order they left in; then the furthest first.)
            std::sort(flying, flying + n, [](const Flying &a, const Flying &b) { return a.tick != b.tick ? a.tick < b.tick : a.selfId < b.selfId; });
            for (int i = 0; i < n; ++i) fills[i] = Fill{flying[i].way, i};
            std::stable_sort(fills, fills + n, [](const Fill &a, const Fill &b) { return a.way.hull > b.way.hull; });
            return n;
        }

        // Whether a weapon has the bar to the shields: any but a missile's, and a missile's while a super shield stops
        // one of its shots.
        static bool ToShields(const ProjectileFactory *weapon, const Fill *fills, int n)
        {
            bool shown = !(weapon->blueprint && weapon->blueprint->type == MISSILE);
            for (int i = 0; i < n; ++i) shown = shown || fills[i].way.shields >= 0.f;
            return shown;
        }

        // FTL has just drawn the weapon's charge box (WeaponAnimation::RenderChargeBar: from its corner, as it is
        // placed and turned): the two travel bars beside it, each as large, filling from the bottom as the charge does:
        // to the shields (a missile's only where a super shield stops it), then to the hull.
        static void RenderTravelBar(const ProjectileFactory *weapon, const GL_Color &tint)
        {
            Fill fills[FILLS];
            const int n = WeaponFills(weapon, fills);
            if (n == 0) return;
            const CachedImage &box = weapon->weaponVisual.chargeBox;
            const float w = box.texture ? (float)box.texture->width_ * (box.wScale > 0.f ? box.wScale : 1.f) : 8.f;
            const float h = box.texture ? (float)box.texture->height_ * (box.hScale > 0.f ? box.hScale : 1.f) : 35.f;
            const float x = (float)box.x + w + 1.f, y = (float)box.y;
            const bool turned = box.rotation != 0.f;
            if (turned)
            {
                // (Turned as the box is, about its own centre.)
                CSurface::GL_PushMatrix();
                CSurface::GL_Translate((float)box.x + w / 2.f, (float)box.y + h / 2.f, 0.f);
                CSurface::GL_Rotate(box.rotation, 0.f, 0.f, 1.f);
                CSurface::GL_Translate(-((float)box.x + w / 2.f), -((float)box.y + h / 2.f), 0.f);
            }
            const float alpha = tint.a, inner = h - 4.f;
            for (int hull = ToShields(weapon, fills, n) ? 0 : 1; hull < 2; ++hull)
            {
                const float bx = x + (float)hull * (w - 1.f);   // (their edges on one another)
                CSurface::GL_DrawRect(bx, y, w, h, GL_Color(0.f, 0.f, 0.f, 0.85f * alpha));
                CSurface::GL_DrawRect(bx + 1.f, y + 1.f, w - 2.f, h - 2.f, GL_Color(0.18f, 0.45f, 0.55f, 0.9f * alpha));
                CSurface::GL_DrawRect(bx + 2.f, y + 2.f, w - 4.f, h - 4.f, GL_Color(0.f, 0.f, 0.f, 0.9f * alpha));
                for (int i = 0; i < n; ++i)
                {
                    const float fill = std::ceil(inner * std::min(1.f, hull ? fills[i].way.hull : fills[i].way.shields));
                    if (fill > 0.f) CSurface::GL_DrawRect(bx + 2.f, y + 2.f + inner - fill, w - 4.f, fill, FillColour(fills[i], alpha));
                }
            }
            if (turned) CSurface::GL_PopMatrix();
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // The player's weapons (the boxes at the bottom, WeaponControl): over each box whose weapon has a shot in flight,
        // between it and the player bar, two flat bars as wide as the box together, filling from the left: the left one to
        // the enemy's shields (a missile's only where a super shield stops it), the right one to its hull. The boxes' place: the
        // control's, then each box's own (ArmamentControl::OnRender); a box's width from the next one's place (the
        // last one's as the one before it).
        // (From a box's place, its frame's top: 12 px over it, in the gap to the player bar. 1.6.9 at 1280 x 720: the
        // control at 234,607, the boxes at 16,16 and 97 px apart.)
        static const float BAR_Y = -12.f;

        static void RenderPlayerTravelBars(const WeaponControl &control)
        {
            const std::vector<ArmamentBox *> &boxes = control.boxes;
            for (size_t i = 0; i < boxes.size(); ++i)
            {
                const WeaponBox *box = (const WeaponBox *)boxes[i];
                if (!box || !box->pWeapon) continue;
                Fill fills[FILLS];
                const int n = WeaponFills(box->pWeapon, fills);
                if (n == 0) continue;
                float step = 97.f;
                if (i + 1 < boxes.size() && boxes[i + 1]) step = (float)(boxes[i + 1]->location.x - box->location.x);
                else if (i > 0 && boxes[i - 1]) step = (float)(box->location.x - boxes[i - 1]->location.x);
                const float x = (float)(control.location.x + box->location.x) + 2.f, w = std::max(20.f, step - 6.f);
                const float y = (float)(control.location.y + box->location.y) + BAR_Y, h = 6.f, half = std::floor((w - 2.f) / 2.f), inner = half - 2.f;
                for (int hull = ToShields(box->pWeapon, fills, n) ? 0 : 1; hull < 2; ++hull)
                {
                    const float bx = hull ? x + w - half : x;
                    CSurface::GL_DrawRect(bx, y, half, h, GL_Color(0.f, 0.f, 0.f, 0.85f));
                    CSurface::GL_DrawRect(bx + 1.f, y + 1.f, half - 2.f, h - 2.f, GL_Color(0.18f, 0.45f, 0.55f, 0.9f));
                    for (int f = 0; f < n; ++f)
                    {
                        const float fill = std::ceil(inner * std::min(1.f, hull ? fills[f].way.hull : fills[f].way.shields));
                        if (fill > 0.f) CSurface::GL_DrawRect(bx + 1.f, y + 1.f, fill, h - 2.f, FillColour(fills[f], 1.f));
                    }
                }
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // ---- The rooms' oxygen

        // FTL's crew lose health in a room whose oxygen is below 5 (ShipManager::UpdateCrewmembers, 1.6.9's constant).
        static const float SUFFOCATING = 5.f;

        static GL_Color Mix(const GL_Color &a, const GL_Color &b, float t)
        {
            t = std::max(0.f, std::min(1.f, t));
            return GL_Color(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1.f);
        }

        // Green at full, orange at half, red where the crew suffocate.
        static GL_Color OxygenColor(float level)
        {
            const GL_Color green(0.45f, 0.95f, 0.4f, 1.f), orange(1.f, 0.62f, 0.15f, 1.f), red(1.f, 0.25f, 0.2f, 1.f);
            if (level >= 50.f) return Mix(orange, green, (level - 50.f) / 50.f);
            return Mix(red, orange, (level - SUFFOCATING) / (50.f - SUFFOCATING));
        }

        // Whether FTL drew the ship's rooms (Ship::OnRenderFloor) in the ShipManager::OnRender under way. It doesn't
        // for a ship that is neither hostile nor holds the player's crew (a neutral one: its hull alone), nor while it
        // jumps: the numbers only where the rooms are seen.
        static bool g_floorDrawn = false;

        // A small number in each room's bottom right corner where the room has less than all its oxygen. Only where
        // FTL drew the ship's rooms (g_floorDrawn), not once destroyed. Whatever the sensors show: in a room blacked
        // out too (0.71).
        static void RenderRoomOxygen(ShipManager *ship)
        {
            if (!ship || !ship->oxygenSystem || (ship->iShipId != 0 && ship->iShipId != 1)) return;
            if (ship->jumpAnimation.running || ship->bDestroyed) return;
            const std::vector<float> &levels = ship->oxygenSystem->oxygenLevels;
            const int font = 8;
            const float lineHeight = Style::LineHeight(font);
            for (const Room *room : ship->ship.vRoomList)
            {
                if (!room || room->iRoomId < 0 || room->iRoomId >= (int)levels.size()) continue;
                const float raw = std::max(0.f, std::min(100.f, levels[room->iRoomId]));
                const int level = (int)std::lround(raw);
                if (level >= 100) continue;
                const std::string text = std::to_string(level);
                const float w = (float)freetype::easy_measureWidth(font, text) + 3.f, h = lineHeight + 1.f;
                const float x = (float)(room->rect.x + room->rect.w) - w - 1.f, y = (float)(room->rect.y + room->rect.h) - h - 1.f;
                CSurface::GL_DrawRect(x, y, w, h, GL_Color(0.f, 0.f, 0.f, 0.55f));
                CSurface::GL_SetColor(OxygenColor(raw));
                freetype::easy_print(font, x + 2.f, y, text);
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // ---- The enemy's jump away

        // FTL's escape (1.6.9's ShipAI::OnLoop): once the enemy ship's AI escapes (its hull below the event's
        // threshold, or a stalemate), its escapeTimer counts down while its FTL drive charges (ShipManager::JumpCharging:
        // its engines and piloting up), at half speed where the player's ship has the FTL Jammer; at 0 it jumps away.
        // It begins at the ship's event's escape timer (WorldManager::CreateShip: ShipAI::SetEscapeTimer, 15 where the
        // event gives none; the event is the world's currentShipEvent, saved and loaded with the run), a stalemate's at
        // least 90. FTL's warning over the enemy (CombatControl::RenderTarget, its ftlWarning, only while the drive
        // charges, its warning (CombatControl::RenderTarget, its ftlWarning): "FTL charging" while more than 5 are left,
        // then "Jump imminent", flashing; "FTL delayed" while the drive doesn't charge (its timer stands still).
        static const float IMMINENT = 5.f, DEFAULT_ESCAPE = 15.f, STALEMATE_ESCAPE = 90.f;

        struct Escape
        {
            float left = 0.f, whole = 0.f;   // the escape timer, and where it began
            bool jammed = false;             // the player's FTL Jammer: half speed
            bool charging = true;            // the drive charges (not: FTL's "delayed", the timer stands still)
            float Seconds() const { return left / (jammed ? 0.5f : 1.f); }
        };

        // The enemy's escape under way (false: none). `drawing`: the FTL Jammer (a string made) and the charge looked
        // up too.
        static bool EnemyEscape(Escape &e, bool drawing)
        {
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            CompleteShip *enemy = gui ? gui->combatControl.currentTarget : nullptr;
            if (!enemy || !enemy->shipManager || !enemy->shipAI.escaping) return false;
            const ShipAI &ai = enemy->shipAI;
            e.left = std::max(0.f, ai.escapeTimer);
            const int given = world->currentShipEvent.escapeTimer;
            e.whole = given > 0 ? (float)given : DEFAULT_ESCAPE;
            if (ai.bStalemateTrigger) e.whole = std::max(e.whole, STALEMATE_ESCAPE);
            e.whole = std::max(e.whole, e.left);
            e.jammed = drawing && ai.target && ai.target->HasAugmentation("FTL_JAMMER") != 0;
            e.charging = !drawing || enemy->shipManager->JumpCharging();
            return true;
        }

        // With full sensors, in a row over FTL's warning (which sits close under the screen's top): a bar of the
        // drive's charge filling from the left, its last 5 (the part FTL calls imminent) shaded red, and after it the
        // seconds until the enemy jumps away, exact (the timer as the game counts it, at 1x); while it is delayed, the
        // charging still to do.
        static void RenderEscape(const WarningMessage &warning)
        {
            Escape e;
            if (!EnemyEscape(e, true) || e.whole <= 0.f) return;
            TextString said = warning.text;
            const Pointf size = freetype::easy_measurePrintLines(59, 0.f, 0.f, 9999, said.GetText());
            const float centre = warning.centerText ? (float)warning.position.x : (float)warning.position.x + size.x / 2.f;
            char text[80];
            if (e.charging) std::snprintf(text, sizeof(text), "Jumps away in %.1f s%s", e.Seconds(), e.jammed ? " (FTL Jammer)" : "");
            else std::snprintf(text, sizeof(text), "Delayed: %.1f s to charge%s", e.Seconds(), e.jammed ? " (FTL Jammer)" : "");
            const float H = 16.f, barW = 150.f, barH = 8.f, gap = 8.f;
            const float tw = (float)freetype::easy_measureWidth(12, text), total = barW + gap + tw;
            // (Left of the speeds and the paused demo's sign at the top right.)
            const float x = std::floor(std::max(6.f, std::min(Speed::LinesFrom() - 12.f - total, centre - total / 2.f)));
            const float y = std::floor(std::max(2.f, (float)warning.position.y - H - 4.f));
            CSurface::GL_DrawRect(x - 4.f, y - 1.f, total + 8.f, H + 2.f, GL_Color(0.f, 0.f, 0.f, 0.6f));
            // (The track: the charging part dark, the imminent part dark red; the charge done over it, amber, red in the
            // imminent part.)
            const float bx = x, by = y + std::floor((H - barH) / 2.f), inner = barW - 2.f;
            const float done = inner * std::min(1.f, 1.f - e.left / e.whole), imminentAt = inner * std::max(0.f, 1.f - IMMINENT / e.whole);
            CSurface::GL_DrawRect(bx, by, barW, barH, GL_Color(0.f, 0.f, 0.f, 0.85f));
            CSurface::GL_DrawRect(bx + 1.f, by + 1.f, imminentAt, barH - 2.f, GL_Color(0.16f, 0.16f, 0.18f, 1.f));
            CSurface::GL_DrawRect(bx + 1.f + imminentAt, by + 1.f, inner - imminentAt, barH - 2.f, GL_Color(0.42f, 0.08f, 0.06f, 1.f));
            const float amber = std::min(done, imminentAt);
            if (amber > 0.f) CSurface::GL_DrawRect(bx + 1.f, by + 1.f, std::ceil(amber), barH - 2.f, GL_Color(1.f, 0.75f, 0.25f, 1.f));
            if (done > imminentAt) CSurface::GL_DrawRect(bx + 1.f + imminentAt, by + 1.f, std::ceil(done - imminentAt), barH - 2.f, GL_Color(1.f, 0.3f, 0.22f, 1.f));
            if (imminentAt > 0.f) CSurface::GL_DrawRect(bx + 1.f + std::floor(imminentAt), by - 1.f, 1.f, barH + 2.f, GL_Color(0.95f, 0.95f, 0.95f, 0.9f));
            CSurface::GL_SetColor(!e.charging ? GL_Color(0.82f, 0.84f, 0.86f, 1.f) : e.left <= IMMINENT ? GL_Color(1.f, 0.42f, 0.32f, 1.f)
                                                                                                    : GL_Color(1.f, 0.85f, 0.45f, 1.f));
            freetype::easy_print(12, x + barW + gap, y + std::floor((H - Style::LineHeight(12)) / 2.f) + 3.f, text);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // FTL draws one of its warnings: the enemy's FTL warning gets the countdown over it, with full sensors.
        static void AfterWarning(const WarningMessage *warning)
        {
            if (!Player::FullSensors()) return;
            WorldManager *world = G_->GetWorld();
            CommandGui *gui = world ? world->commandGui : nullptr;
            if (gui && warning == &gui->combatControl.ftlWarning) RenderEscape(*warning);
        }

    }
}

// FTL's warnings (the enemy's FTL warning among them): the countdown to the enemy's jump over it, with full sensors.
HOOK_METHOD_PRIORITY(WarningMessage, RenderWithAlpha, -9000, (float alpha) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WarningMessage::RenderWithAlpha -> Begin (RewindAux.cpp)\n")
    super(alpha);
    Rewind::Aux::AfterWarning(this);
}

// A shot leaves an enemy weapon: kept for its travel bar (while a demo is watched).
HOOK_METHOD_PRIORITY(ProjectileFactory, GetProjectile, -9000, () -> Projectile *)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ProjectileFactory::GetProjectile -> Begin (RewindAux.cpp)\n")
    Projectile *projectile = super();
    if (projectile && Rewind::Player::Watching()) Rewind::Aux::Fired(this, projectile);
    return projectile;
}

HOOK_METHOD_PRIORITY(ProjectileFactory, RenderChargeBar, -9000, (float alpha) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ProjectileFactory::RenderChargeBar -> Begin (RewindAux.cpp)\n")
    if (!Rewind::Player::TravelBars())
    {
        super(alpha);
        return;
    }
    Rewind::Aux::g_drawing = this;
    super(alpha);
    Rewind::Aux::g_drawing = nullptr;
}

HOOK_METHOD_PRIORITY(CachedPrimitive, OnRender, -9000, (const GL_Color &color) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CachedPrimitive::OnRender -> Begin (RewindAux.cpp)\n")
    super(color);
    const ProjectileFactory *weapon = Rewind::Aux::g_drawing;
    // (The enemy's beside its charge bars; the player's over their weapons' boxes: WeaponControl::OnRender.)
    if (weapon && weapon->iShipId == 1 && this == (const CachedPrimitive *)&weapon->weaponVisual.chargeBox)
        Rewind::Aux::RenderTravelBar(weapon, color);
}

HOOK_METHOD_PRIORITY(WeaponControl, OnRender, -9000, (bool unk) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> WeaponControl::OnRender -> Begin (RewindAux.cpp)\n")
    super(unk);
    if (Rewind::Player::TravelBars()) Rewind::Aux::RenderPlayerTravelBars(*this);
}

HOOK_METHOD_PRIORITY(ShipManager, OnRender, -8000, (bool showInterior, bool doorControlMode) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ShipManager::OnRender -> Begin (RewindAux.cpp)\n")
    // (The tick between the jump's two legs, the ship flown away and not yet flying in at the new beacon: bJumping is
    // still on, its animation stopped (RenderLogic's StepJump; the next tick starts the arrival). FTL would draw the
    // ship whole there, interior and all, a frame's flash in the middle of the jump: nothing of it is drawn.)
    if (Rewind::Tick::Fixed() && iShipId == 0 && bJumping && !jumpAnimation.running) return;
    Rewind::Aux::g_floorDrawn = false;
    super(showInterior, doorControlMode);
    if (showInterior && Rewind::Aux::g_floorDrawn && Rewind::Player::RoomOxygen()) Rewind::Aux::RenderRoomOxygen(this);
    Rewind::Aux::g_floorDrawn = false;
}

// The ship's rooms drawn (ShipManager::OnRender draws them only where they are seen): its oxygen numbers may go on them.
HOOK_METHOD_PRIORITY(Ship, OnRenderFloor, -9000, (bool unk) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> Ship::OnRenderFloor -> Begin (RewindAux.cpp)\n")
    super(unk);
    Rewind::Aux::g_floorDrawn = true;
}
