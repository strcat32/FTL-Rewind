#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

// UI state that FTL sets while drawing and that input reads: buttons that drawing switches on or off, moves or sizes,
// hit boxes it lays out, dialogs it opens. In vanilla FTL a frame draws once after each logic update, so input always
// finds the last frame's state. With the fixed tick a frame has none, one or several ticks, and a playback draws other
// frames than its recording did, or none: the same input would find other state. So:
// - after every tick, AfterTick works the state out as a draw right after the tick would leave it, and
// - every draw leaves it as it found it (BeforeDraw keeps it, AfterDraw puts it back): the tick is its only writer.
// The tick follows FTL 1.6.9's own drawing code (read from its executable where it says "vanilla").
//
// The check: when no input came since the last tick, a draw must find nothing to change. Where it does, the tick works
// out something other than the draw, and the log names the field ("UI: drawing changed ...").
//
// Left out: the main menu's own screens (options, stats, changelog, credits), which no run's recording reaches; the
// tutorial; and what drawing sets that only save files read (the clone bay's dying progress, a weapon's slide).

namespace Rewind
{
    namespace UiLogic
    {
        // ---- What a draw reaches (CApp::OnRender, CommandGui::RenderStatic) ----

        // The game's screen: system boxes, crew list, weapons. It is drawn while jumping and under any window.
        static bool GuiDrawn(CApp *app)
        {
            return app && app->rendering && !app->langChooser.bOpen && !app->menu.bOpen && app->gui &&
                   app->gui->shipComplete;
        }

        // The window drawn over it: the first open one of CommandGui's focus windows, none while jumping.
        static FocusWindow *DrawnFocusWindow(CApp *app)
        {
            if (!GuiDrawn(app) || app->gui->shipComplete->shipManager->bJumping) return nullptr;
            for (FocusWindow *window : app->gui->focusWindows)
            {
                if (window && window->bOpen) return window;
            }
            return nullptr;
        }

        // ---- Fields kept around a draw ----

        class Kept
        {
            struct Field
            {
                const char *name;
                bool accumulator;                     // advances with every draw: put back, not checked
                std::function<bool()> changed;
                std::function<void()> restore;
            };
            std::vector<Field> fields;

            static bool Moved(const GenericButton &b, const Point &position, const Globals::Rect &hitbox)
            {
                return std::memcmp(&b.position, &position, sizeof(Point)) != 0 ||
                       std::memcmp(&b.hitbox, &hitbox, sizeof(Globals::Rect)) != 0;
            }

        public:
            void Clear() { fields.clear(); }
            void Release() { std::vector<Field>().swap(fields); }   // (and its memory: nothing of them is left in it)

            // A plain value: bool, int, float, a pointer, Point, Globals::Rect.
            template <class T> void Keep(const char *name, T &field, bool accumulator = false)
            {
#if defined(__GLIBCXX__) && !defined(_GLIBCXX_RELEASE)   // (GCC 4.8's library, Linux's FTL: clang's own test)
                static_assert(__is_trivially_copyable(T), "a plain value");
#else
                static_assert(std::is_trivially_copyable<T>::value, "a plain value");
#endif
                T copy = field;
                T *at = &field;
                fields.push_back({name, accumulator, [at, copy]() { return std::memcmp(at, &copy, sizeof(T)) != 0; },
                                  [at, copy]() { *at = copy; }});
            }

            // A button: whether it is on, and where. One put back elsewhere builds its primitives again at its next
            // draw, as FTL's own SetLocation makes it do.
            void KeepButton(const char *name, GenericButton &button)
            {
                Keep(name, button.bActive);
                Keep(name, button.bActivated);
                Keep(name, button.bSelected);
                GenericButton *b = &button;
                Point position = button.position;
                Globals::Rect hitbox = button.hitbox;
                fields.push_back({name, false, [b, position, hitbox]() { return Moved(*b, position, hitbox); },
                                  [b, position, hitbox]() {
                                      if (!Moved(*b, position, hitbox)) return;
                                      b->position = position;
                                      b->hitbox = hitbox;
                                      b->ResetPrimitives();
                                  }});
            }

            void KeepRects(const char *name, std::vector<Globals::Rect> &field)
            {
                std::vector<Globals::Rect> copy = field;
                std::vector<Globals::Rect> *at = &field;
                fields.push_back({name, false,
                                  [at, copy]() {
                                      return at->size() != copy.size() ||
                                             (!copy.empty() &&
                                              std::memcmp(at->data(), copy.data(), copy.size() * sizeof(Globals::Rect)) != 0);
                                  },
                                  [at, copy]() { *at = copy; }});
            }

            // A text button with autoWidth also takes its label's width when drawn.
            void KeepTextButton(const char *name, TextButton &button)
            {
                Keep(name, button.buttonSize);
                KeepButton(name, button);
            }

            void KeepText(const char *name, std::string &field)
            {
                std::string copy = field;
                std::string *at = &field;
                fields.push_back({name, false, [at, copy]() { return *at != copy; }, [at, copy]() { *at = copy; }});
            }

            void KeepText(const char *name, TextString &field)
            {
                KeepText(name, field.data);
                Keep(name, field.isLiteral);
            }

            // The names of the fields that differ from what was kept.
            void Changed(std::vector<const char *> &names) const
            {
                for (const Field &f : fields)
                {
                    if (!f.accumulator && f.changed()) names.push_back(f.name);
                }
            }

            void Restore()
            {
                for (Field &f : fields) f.restore();
            }
        };

        static Kept g_kept;
        static bool g_ticked = false;                // a tick has worked the state out
        static uint32_t g_inputAtTick = 0;           // Input::Handled() after the last tick
        static uint32_t g_tickAtDraw = 0;
        static std::set<std::string> g_reported;

        // ---- The game's screen ----

        static const int SYS_DOORS = 8, SYS_TELEPORTER = 9, SYS_CLOAKING = 10, SYS_BATTERY = 12, SYS_MIND = 14,
                         SYS_HACKING = 15, SYS_DRONES = 4;

        // CloakingBox and HackBox show one of four buttons, by the system's power.
        static void PickByPower(std::vector<Button *> &buttons, Button *&current, int power)
        {
            if (power == 0) current = buttons[0];
            else if ((unsigned)(power - 1) <= 2u) current = buttons[power - 1];
        }

        // The top of a system's power bars with what stands on them (the manning bar, an ion or hacking lock, sabotage,
        // fire), as ShipSystem::RenderPowerBoxes works it out while drawing them: its return, which SystemBox::OnRender
        // keeps as topPower. (From FTL: Hyperspace's rewrite of it, GPL-3.0-or-later, without its erosion; checked
        // against vanilla by the draw check below.)
        static int PowerTop(SystemBox *box)
        {
            ShipSystem *s = box->pSystem;
            const int height = 6, gap = 2;
            float top = (float)(box->location.y + 10 - gap), spacing = (float)(height + gap);
            for (int i = 0; i < s->powerState.second; ++i)
            {
                if (s->iSystemType == 0 && i + 1 < s->powerState.second && (i & 1) != 0) top -= gap * 2;   // (the shields' pairs)
                top -= spacing;
            }
            top += spacing;
            if (s->bBoostable && !s->BlockedBoosted(!s->bLevelBoostable))
            {
                if (!s->bLevelBoostable)
                {
                    if (s->iActiveManned < 1 || s->healthState.first != s->healthState.second || s->iActiveManned == 1) spacing = 16.f;
                    else if (s->iActiveManned == 2 || s->iActiveManned == 3) spacing = 24.f;
                }
                top -= spacing;
            }
            int heightMod = box->GetHeightModifier();
            if (heightMod > 0) top -= heightMod;
            bool hackLock = s->iHackEffect >= 2 && s->bUnderAttack;
            if (hackLock || s->iLockCount == -1 || s->iLockCount > 0 || s->iHackEffect >= 2)
            {
                top -= (float)(gap / 2 + 2);
                if (!hackLock) top -= 21.f;
            }
            if (s->bUnderAttack && s->iHackEffect > 0) top -= 22.f;
            if (s->bOccupied && s->fDamageOverTime != 0.f && !s->CompletelyDestroyed()) top -= 24.f;
            if (s->bOnFire) top -= 22.f;
            return (int)(top - 20.f);
        }

        // A system box's power bars: where they end (they grow with the system's state) and the hit box over them,
        // which takes the clicks that power the system up and down. SystemBox::OnRender sets them; a
        // box is new after every load (a checkpoint's too), with no hit box until it is drawn, so a demo's seek, which
        // draws nothing, would go on with clicks on the power bars that miss.
        static void PowerBarsTick(SystemBox *box)
        {
            ShipSystem *s = box->pSystem;
            box->bShowPower = box->bShowPower || (s->iHackEffect > 0 && s->bUnderAttack);
            if (box->bShowPower && !box->bSimplePower) box->topPower = PowerTop(box);
            box->hitBox = Globals::Rect{box->location.x + 24, box->topPower + 16, 15, box->location.y - box->topPower + 15};
        }

        // The system boxes' buttons (BatteryBox, MindBox, DoorBox, TeleportBox, CloakingBox and HackBox::OnRender;
        // SystemControl::OnRender draws every box once a frame), and their power bars.
        static void SystemBoxesTick(CommandGui *gui)
        {
            for (SystemBox *box : gui->sysControl.sysBoxes)
            {
                if (!box || !box->pSystem) continue;
                PowerBarsTick(box);
                switch (box->pSystem->iSystemType)
                {
                case SYS_BATTERY:
                {
                    BatteryBox *b = static_cast<BatteryBox *>(box);
                    BatterySystem *s = b->batterySystem;
                    bool ready = !s->GetLocked() && !s->bTurnedOn;   // BatterySystem::Ready, not in the lists
                    b->batteryButton.SetActive(ready ? s->Functioning() : false);
                    break;
                }
                case SYS_MIND:
                {
                    MindBox *b = static_cast<MindBox *>(box);
                    b->mindControl.SetActive(b->mindSystem->CanUse() ? !b->mindSystem->GetLocked() : false);
                    break;
                }
                case SYS_DOORS:
                {
                    DoorBox *b = static_cast<DoorBox *>(box);
                    bool working = b->ship->DoorsFunction();
                    b->openDoors.SetActive(working);
                    b->closeDoors.SetActive(working);
                    break;
                }
                case SYS_TELEPORTER:
                {
                    TeleportBox *b = static_cast<TeleportBox *>(box);
                    b->teleportLeave.SetActive(b->teleSystem->CanSend());
                    b->teleportArrive.SetActive(b->teleSystem->CanReceive(false));
                    break;
                }
                case SYS_CLOAKING:
                {
                    CloakingBox *b = static_cast<CloakingBox *>(box);
                    PickByPower(b->buttons, b->currentButton, b->cloakSystem->GetEffectivePower());
                    b->currentButton->SetActive(b->cloakSystem->Ready() ? b->cloakSystem->Functioning() : false);
                    break;
                }
                case SYS_HACKING:
                {
                    HackBox *b = static_cast<HackBox *>(box);
                    if (b->hackSys->GetHacking())
                    {
                        PickByPower(b->buttons, b->currentButton, b->hackSys->GetEffectivePower());
                        b->currentButton->SetActive(b->hackSys->CanPulse());
                    }
                    break;
                }
                default:
                    break;
                }
            }
        }

        static void KeepSystemBoxes(CommandGui *gui)
        {
            for (SystemBox *box : gui->sysControl.sysBoxes)
            {
                if (!box || !box->pSystem) continue;
                g_kept.Keep("system box's power bars", box->bShowPower);
                g_kept.Keep("system box's power bars", box->topPower);
                g_kept.Keep("system box's power bars", box->hitBox);
                switch (box->pSystem->iSystemType)
                {
                case SYS_BATTERY: g_kept.KeepButton("battery button", static_cast<BatteryBox *>(box)->batteryButton); break;
                case SYS_MIND: g_kept.KeepButton("mind control button", static_cast<MindBox *>(box)->mindControl); break;
                case SYS_DOORS:
                    g_kept.KeepButton("open doors button", static_cast<DoorBox *>(box)->openDoors);
                    g_kept.KeepButton("close doors button", static_cast<DoorBox *>(box)->closeDoors);
                    break;
                case SYS_TELEPORTER:
                    g_kept.KeepButton("teleport send button", static_cast<TeleportBox *>(box)->teleportLeave);
                    g_kept.KeepButton("teleport return button", static_cast<TeleportBox *>(box)->teleportArrive);
                    break;
                case SYS_CLOAKING:
                {
                    CloakingBox *b = static_cast<CloakingBox *>(box);
                    for (Button *button : b->buttons) g_kept.KeepButton("cloaking buttons", *button);
                    g_kept.Keep("cloaking button shown", b->currentButton);
                    break;
                }
                case SYS_HACKING:
                {
                    HackBox *b = static_cast<HackBox *>(box);
                    for (Button *button : b->buttons) g_kept.KeepButton("hacking buttons", *button);
                    g_kept.Keep("hacking button shown", b->currentButton);
                    break;
                }
                default:
                    break;
                }
            }
        }

        // The crew list (CrewControl::OnRender, vanilla): the save and return stations buttons under the last crew box.
        static void CrewControlTick(CommandGui *gui)
        {
            CrewControl &cc = gui->crewControl;
            if (!cc.crewBoxes.empty())
            {
                const Globals::Rect &box = cc.crewBoxes.back()->box;
                cc.saveStations.GenericButton::SetLocation(Point(box.x + 14, box.y + box.h + 10));
                cc.returnStations.GenericButton::SetLocation(Point(box.x + 53, box.y + box.h + 10));
            }
        }

        static void KeepCrewControl(CommandGui *gui)
        {
            CrewControl &cc = gui->crewControl;
            g_kept.KeepButton("save stations button", cc.saveStations);
            g_kept.KeepButton("return stations button", cc.returnStations);
            for (CrewBox *box : cc.crewBoxes)
            {
                if (box) g_kept.Keep("crew box hover", box->mouseHover);
            }
        }

        // A weapon or drone box dragged further than a few pixels is a drag, not a click, once the bar is drawn
        // (ArmamentControl::OnRender and RenderLabels). The tick keeps weapons up to date, but drones only while one
        // is hovered.
        static void ArmamentTick(CommandGui *gui)
        {
            ArmamentControl *bars[2] = {&gui->combatControl.weapControl, &gui->combatControl.droneControl};
            for (ArmamentControl *bar : bars)
            {
                if (bar->shipManager && bar->shipManager->HasSystem(bar->systemId) && bar->draggingBox >= 0 &&
                    bar->draggingBox < (int)bar->boxes.size())
                {
                    bar->Dragging();
                }
            }
        }

        static void KeepArmament(CommandGui *gui)
        {
            g_kept.Keep("weapon bar dragging", gui->combatControl.weapControl.bDragging);
            g_kept.Keep("drone bar dragging", gui->combatControl.droneControl.bDragging);
        }

        // ---- Choice boxes: events, the options, error messages ----

        // ResourceEvent::GetEmpty (not in the function lists): no resource box to show.
        static bool NoResources(const ResourceEvent &r, bool simple)
        {
            if (r.missiles || r.fuel || r.drones || r.scrap) return false;
            if (r.weapon && r.weapon->type != -1) return false;
            if (r.drone && r.drone->type != -1) return false;
            if (r.augment && !r.augment->name.empty()) return false;
            if (simple) return r.crew <= 0;
            if (r.crew != 0 || r.intruders || r.hullDamage || r.fleetDelay || r.systemId != -1 || r.upgradeAmount) return false;
            return r.removeItem.empty();
        }

        // Where the printed main text ends. FTL's text cache measured it line by line when it first printed it, from
        // where it printed it: for these boxes always the same place.
        static float MainTextEnd(ChoiceBox &cb, float y)
        {
            freetype::font_data &font = G_->GetResources()->GetFontData(cb.fontSize, false);
            Pointf size = freetype::easy_measurePrintLines(cb.fontSize, 0.f, 0.f, 565, cb.mainText);
            int lines = font.lineHeight > 0.f ? (int)std::lround(size.y / font.lineHeight) : 0;
            float at = y + font.baseline;
            for (int i = 0; i < lines; ++i) at += font.lineHeight;
            float end = (at - font.baseline) - y;
            return end + y;
        }

        // ChoiceBox::OnRender without the drawing: the font size's bounds, then the choices' hit boxes (choiceBoxes,
        // which nothing else fills: a box not drawn yet takes no click) and where they end (lastChoice). FTL's first draw after SetChoices gives choices that can't be taken an empty hit box, its
        // second draw the real one: this is the second draw's, which every later draw keeps.
        static void LayoutChoiceBox(ChoiceBox &cb)
        {
            cb.fontSize = cb.fontSize <= 9 ? 9 : std::min(cb.fontSize, 13);
            if (!cb.bOpen) return;
            bool twoColumns = cb.columnSize < cb.choices.size();
            float x = (twoColumns ? 227.f : 327.f) - (cb.centered ? 0.f : 150.f) + 25.f;
            float y = (twoColumns ? 140.f : 125.f) + 45.f;
            float mainEnd = MainTextEnd(cb, y);
            Pointf last(0.f, (float)cb.gap_size + mainEnd);
            if (!NoResources(cb.rewards, false)) last.y += 50.f;
            if (twoColumns) x += 10.f;
            std::vector<Globals::Rect> boxes;
            for (unsigned i = 0; i < cb.choices.size(); ++i)
            {
                ChoiceText &choice = cb.choices[i];
                if (i == cb.columnSize)
                {
                    x += 400.f;
                    last.y = (float)cb.gap_size + mainEnd;
                }
                std::string text = (twoColumns ? std::string() : std::to_string(i + 1) + ". ") + choice.text;
                Pointf measured = freetype::easy_measurePrintLines(cb.fontSize, 0.f, 0.f, 565, text);
                Pointf withBox(0.f, 0.f);
                float gap = 10.f;
                int lineLength = 565;
                if (!NoResources(choice.rewards, true))
                {
                    last.y += 10.f;
                    // It draws (invisibly) to measure, and can pick a random blueprint: the numbers are put back.
                    Random::State random = Random::Get();
                    ResourceEvent rewards = choice.rewards;
#ifdef _WIN32
                    ResourceBoxDesc box = cb.MeasureResources(&rewards, true);
#else
                    ResourceBoxDesc box = cb.MeasureResources(rewards, true);   // (by value on amd64)
#endif
                    Random::Set(random);
                    if ((float)box.w + measured.x > 565.f)
                    {
                        lineLength = 545 - box.w;
                        measured.y = freetype::easy_measurePrintLines(cb.fontSize, 0.f, 0.f, lineLength, text).y;
                    }
                    else
                    {
                        lineLength = (int)(measured.x + 10.f);
                    }
                    float boxHeight = (float)box.h;
                    gap = (float)(boxHeight > measured.y ? (int)((boxHeight - measured.y) * 0.5f) : 10);
                    withBox = Pointf((float)(lineLength + box.w + 10), boxHeight);
                }
                Pointf printed = freetype::easy_measurePrintLines(cb.fontSize, x, gap + last.y, lineLength, text);
                float h = withBox.y > printed.y + 12.f ? withBox.y : printed.y + 12.f;
                float w = withBox.x > printed.x ? withBox.x : printed.x;
                Globals::Rect r((int)x, (int)last.y, (int)w, (int)h);
                boxes.push_back(r);
                last = Pointf(0.f, (float)(r.y + r.h));
            }
            cb.lastChoice = last;
            cb.choiceBoxes = boxes;
        }

        // One draw of a choice box: its layout, and the time it has been open, which (with the dialog keys setting
        // "wait a moment") gates its clicks and keys.
        static void ChoiceBoxTick(ChoiceBox &cb)
        {
            LayoutChoiceBox(cb);
            if (cb.bOpen) cb.openTime += G_->GetCFPS()->GetSpeedFactor() * 0.0625f;
        }

        static void KeepChoiceBox(const char *name, ChoiceBox &cb)
        {
            g_kept.Keep(name, cb.fontSize);
            g_kept.Keep(name, cb.lastChoice);
            g_kept.KeepRects(name, cb.choiceBoxes);
            g_kept.Keep(name, cb.openTime, true);
        }

        static void KeepChoiceBoxes(CommandGui *gui)
        {
            KeepChoiceBox("event box", gui->choiceBox);
            KeepChoiceBox("write error box", gui->writeErrorDialog);
        }

        // ---- The star map ----

        static std::string Text(const std::string &id)
        {
            TextLibrary *library = G_->GetTextLibrary();
            return library->GetText(id, library->currentLanguage);
        }

        // At the end of a sector, the next sectors' names are the hit boxes (StarMap::RenderSectorMap and
        // RenderSectorName). On the map, the wait button sits beside a text measured while drawing, and the
        // beacons the rebel fleet will reach next turn get fleetChanging (vanilla RenderLabels). It is saved.
        static void StarMapTick(StarMap *map)
        {
            if (map->bChoosingNewSector)
            {
                map->closeSectorButton.UpdateAutoWidth();
                map->sectorMapOffset = Point(415, 300);
                map->sectorHitBoxes.clear();
                std::vector<Sector *> &next = map->currentSector->neighbors;
                for (Sector *sector : map->sectors)
                {
                    if (std::find(next.begin(), next.end(), sector) == next.end()) continue;
                    const TextString &shortName = sector->description.shortName;
                    std::string name = shortName.isLiteral ? shortName.data : Text(shortName.data);
                    int number = 1, up = next.size() == 1 ? 40 : 0;
                    if (next.size() >= 2)
                    {
                        if (next[0] == sector) up = 40;
                        if (next[1] == sector)
                        {
                            number = 2;
                            up = -20;
                        }
                    }
                    Pointf size = freetype::easy_measurePrintLines(7, 5.f, 3.f, 10000, std::to_string(number) + ". " + name);
                    int left = (int)(size.x - 35.f);
                    map->sectorHitBoxes.push_back(Globals::Rect(sector->location.x - left, sector->location.y - up,
                                                                (int)(size.x + 7.f), (int)(size.y + 3.f)));
                }
                return;
            }
            if (!map->currentLoc) return;
            map->closeButton.UpdateAutoWidth();
            if (map->outOfFuel)
            {
                // StarMap::RenderDistressButtons
                float text = std::round(freetype::easy_measurePrintLines(59, 0.f, 0.f, 999, Text("map_distress_beacon")).x);
                float right = ((740.f - (float)map->distressButton.GetSize().x) - 12.f) - text - 19.f;
                float x = (right + 2.f) - (float)map->waitButton.GetSize().x;
                map->waitButton.SetLocation(Point((int)x, 486));
                map->waitButton.UpdateAutoWidth();
                map->distressButton.UpdateAutoWidth();
            }
            else
            {
                if (map->currentLoc->beacon && !map->bossLevel) map->endButton.UpdateAutoWidth();
                if (map->waitButton.bActive)
                {
                    // StarMap::RenderLeftInsetButton
                    float x = 740.f - freetype::easy_measurePrintLines(7, 0.f, 0.f, 1000, Text("final_sector_wait")).x;
                    float left = x - (float)(map->waitButton.GetSize().x + 33);
                    map->waitButton.SetLocation(Point((int)(left + 19.f), (int)(470.f + 16.f)));
                    map->waitButton.UpdateAutoWidth();
                }
                for (Location *location : map->locations)
                {
                    int move = map->GetNextDangerMove1();
                    if (map->bossLevel || map->waiting.running) continue;
                    Pointf fleet((float)(map->dangerZone.x + move), (float)map->dangerZone.y);
                    float distance = location->loc.RelativeDistance(fleet);
                    if (588289.f > distance && !location->fleetChanging) location->fleetChanging = !location->dangerZone;
                }
            }
        }

        static void KeepStarMap(StarMap *map)
        {
            g_kept.Keep("sector map offset", map->sectorMapOffset);
            g_kept.KeepRects("sector hit boxes", map->sectorHitBoxes);
            g_kept.KeepTextButton("map wait button", map->waitButton);
            g_kept.KeepTextButton("map close button", map->closeButton);
            g_kept.KeepTextButton("map end button", map->endButton);
            g_kept.KeepTextButton("sector map close button", map->closeSectorButton);
            g_kept.KeepTextButton("map distress button", map->distressButton);
            for (Location *location : map->locations)
            {
                if (location) g_kept.Keep("beacon fleetChanging", location->fleetChanging);
            }
        }

        // ---- The ship's and the store's screens, the options ----

        // The store's sell box takes the sale's price, and the drop boxes measure their texts, when drawn
        // (Equipment::OnRender and DropBox::OnRender, vanilla; the sell box stays where Equipment puts it).
        static void EquipmentTick(Equipment &eq)
        {
            if (eq.bStoreMode)
            {
                eq.sellBox.sellCostText = eq.sellCostText;
                eq.sellBox.CalcHeight();
            }
            if (eq.bOverCapacity) eq.overBox.CalcHeight();
            if (eq.bOverAugCapacity) eq.overAugImage.CalcHeight();
        }

        static void KeepDropBox(const char *name, DropBox &box)
        {
            g_kept.Keep(name, box.insertHeight);
            g_kept.Keep(name, box.titleInsert);
        }

        static void KeepEquipment(Equipment &eq)
        {
            g_kept.Keep("sell box position", eq.sellBox.position);
            g_kept.KeepText("sell box cost text", eq.sellBox.sellCostText);
            KeepDropBox("sell box height", eq.sellBox);
            KeepDropBox("over capacity box height", eq.overBox);
            KeepDropBox("over augment capacity box height", eq.overAugImage);
        }

        // The options' close button: placed when drawn, where depends on the controls page being open
        // (OptionsScreen::OnRender), and the options' own choice box.
        static void OptionsScreenTick(OptionsScreen &options)
        {
            TextButton &close = options.closeButton;
            if (options.bCustomizeControls)
            {
                Point size = close.GetSize();
                close.GenericButton::SetLocation(Point(1190 - size.x, 619));
                options.controls.defaultButton.UpdateAutoWidth();
            }
            else
            {
                Point size = close.GetSize();
                close.GenericButton::SetLocation(Point(options.position.x + 692 - size.x, options.position.y + 301));
                ChoiceBoxTick(options);
                if (options.showWipeButton) options.wipeProfileButton.UpdateAutoWidth();
            }
            close.UpdateAutoWidth();
        }

        static void KeepOptionsScreen(const char *name, OptionsScreen &options)
        {
            g_kept.KeepTextButton(name, options.closeButton);
            g_kept.KeepTextButton(name, options.wipeProfileButton);
            g_kept.KeepTextButton(name, options.controls.defaultButton);
            KeepChoiceBox(name, options);
        }

        // ---- Crew boxes: dismissing, renaming ----

        // CrewEquipBox::OnRender without the drawing (vanilla): whether the dismiss button works (not for the last crew
        // member), and a quick rename that Enter ended, which only a draw applies in FTL.
        static void CrewEquipBoxTick(CrewEquipBox *box)
        {
            box->deleteButton.SetActive(G_->GetCrewFactory()->GetPlayerCrewCount() > 1);
            if (box->bQuickRenaming && !box->nameInput.GetActive())
            {
                box->bQuickRenaming = false;
                box->nameInput.Stop();
                TextString name(box->nameInput.GetText(), true);
                box->item.pCrew->SetName(&name, false);
            }
        }

        // A click on dismiss only marks the box; the next draw asks "are you sure?" (CrewManifest::OnRender, vanilla:
        // the dialog under the box, by 53 left and 86 down). Until it does, the dialog's clicks go to the boxes.
        static void AskToDismiss(CrewManifest *manifest, int slot, Point at)
        {
            manifest->confirmingDelete = slot;
            TextString text;
            text.data = "confirm_dismiss";
            text.isLiteral = false;
            TextString none;
            none.data = "";
            none.isLiteral = true;
            manifest->deleteDialog.SetText(text, 300, false, none, none);
            manifest->deleteDialog.SetPosition(Point(at.x - 53, at.y + 86));
            manifest->deleteDialog.Open();
        }

        static void CrewManifestTick(CommandGui *gui)
        {
            int slot = 0;
            for (CrewEquipBox *box : gui->crewScreen.crewBoxes)
            {
                if (!box) continue;
                CrewEquipBoxTick(box);
                if (box->GetConfirmDelete()) AskToDismiss(&gui->crewScreen, slot, box->location);
                ++slot;
            }
        }

        static void KeepCrewManifest(CommandGui *gui)
        {
            for (CrewEquipBox *box : gui->crewScreen.crewBoxes)
            {
                if (box) g_kept.KeepButton("crew dismiss button", box->deleteButton);
            }
        }

        // The hangar's crew boxes (CrewCustomizeBox::OnRender, vanilla): a box shows its quick rename, or, while its
        // crew member is being customized, the big rename, which every draw applies once the typing is over.
        static void CrewCustomizeBoxTick(CrewCustomizeBox *box)
        {
            if (!box->bCustomizing)
            {
                CrewEquipBoxTick(box);
            }
            else if (!box->nameInput.GetActive() && box->item.pCrew)
            {
                box->bRenaming = false;
                TextString name(box->nameInput.GetText(), true);
                box->item.pCrew->SetName(&name, false);
            }
        }

        // ---- The hangar ----

        static bool HangarDrawn(CApp *app)
        {
            return app && app->rendering && !app->langChooser.bOpen && app->menu.bOpen && !app->menu.bCreditScreen &&
                   app->menu.shipBuilder.bOpen;
        }

        // ShipBuilder::OnRender: the crew boxes (all of them, or the one being customized), the advanced edition
        // buttons' widths, the intro box and the ship list's tutorial box.
        static void HangarTick(ShipBuilder &hangar)
        {
            if (!hangar.bCustomizingCrew)
            {
                for (CrewCustomizeBox *box : hangar.vCrewBoxes) CrewCustomizeBoxTick(box);
            }
            for (CrewCustomizeBox *box : hangar.vCrewBoxes)
            {
                if (box->bCustomizing)
                {
                    CrewCustomizeBoxTick(box);
                    break;
                }
            }
            hangar.advancedOffButton.UpdateAutoWidth();
            hangar.advancedOnButton.UpdateAutoWidth();
            ChoiceBoxTick(hangar.introScreen);
            if (hangar.shipSelect.bOpen) ChoiceBoxTick(hangar.shipSelect.tutorial);
        }

        static void KeepHangar(ShipBuilder &hangar)
        {
            for (CrewCustomizeBox *box : hangar.vCrewBoxes)
            {
                if (!box) continue;
                g_kept.KeepButton("hangar crew dismiss button", box->deleteButton);
                g_kept.Keep("hangar crew renaming", box->bRenaming);
                if (box->item.pCrew)
                {
                    g_kept.KeepText("hangar crew name", box->item.pCrew->blueprint.crewNameLong);
                    g_kept.KeepText("hangar crew name", box->item.pCrew->blueprint.crewName);
                }
            }
            g_kept.KeepTextButton("hangar advanced off button", hangar.advancedOffButton);
            g_kept.KeepTextButton("hangar advanced on button", hangar.advancedOnButton);
            KeepChoiceBox("hangar intro box", hangar.introScreen);
            KeepChoiceBox("ship list tutorial box", hangar.shipSelect.tutorial);
        }

        // ---- The end of a run: the credits ----

        // FTL's credits scroll as they are drawn, and the game over screen waits for them to finish. Vanilla
        // CreditScreen::OnRender (read from FTL 1.6.9): the wait (pausing) runs down by 1/16 of the game's speed, then
        // the credits move up by 3.5 of it, and stop once more at -720 for a wait of 3. The skip message (touch screens
        // only) fades the same way as the wait. In 1.6.14 and 1.6.22 (the same code), the wait and the scroll go by
        // scrollSpeed times as much (CreditScreen::Start sets it to 1), in this order.
        static void CreditsTick(CreditScreen &credits)
        {
            float speed = G_->GetCFPS()->GetSpeedFactor();
#ifdef FTL_1_6_9
            credits.pausing -= speed * 0.0625f;
            const float step = 3.5f;
#else
            credits.pausing -= speed * 0.0625f * credits.scrollSpeed;
            const float step = 3.5f * credits.scrollSpeed;
#endif
            if (0.f > credits.pausing)
            {
                float before = credits.scroll;
                float after = credits.scroll - speed * step;
                if (-720.f >= after && before > -720.f)
                {
                    credits.scroll = -720.f;
                    credits.pausing = 3.f;
                }
                else
                {
                    credits.scroll = after;
                }
            }
            if (credits.touchesDown > 0) credits.skipMessageTimer = 1.f;
            else credits.skipMessageTimer = std::max(credits.skipMessageTimer - speed * 0.0625f, 0.f);
        }

        static void KeepCredits(CreditScreen &credits)
        {
            g_kept.Keep("credits", credits.scroll, true);
            g_kept.Keep("credits", credits.pausing, true);
            g_kept.Keep("credits", credits.skipMessageTimer, true);
        }

        // The upgrade screen's reactor button: ReactorButton::OnClick buys no bar while bActive is off, and besides a
        // right click and Undo only ReactorButton::OnRender sets it: on below the reactor's 25 bars, or with a bar
        // bought on this screen (vanilla, the same in every build). A game that drew the reactor at 25 kept it off
        // into its next run, where a playback that doesn't draw (a verify, a seek) lost every bar the run bought.
        static void ReactorTick(ReactorButton &reactor)
        {
            PowerManager *power = reactor.ship ? PowerManager::GetPowerManager(reactor.ship->iShipId) : nullptr;
            if (!power) return;
            reactor.bActive = power->currentPower.second + reactor.tempUpgrade <= 24 || reactor.tempUpgrade != 0;
        }

        // The tab a ship or store screen draws (TabbedWindow::OnRender), and its done button's width, after the tab.
        static void TabsTick(CommandGui *gui, TabbedWindow &tabs)
        {
            FocusWindow *tab = tabs.currentTab < tabs.windows.size() ? tabs.windows[tabs.currentTab] : nullptr;
            if (tab == &gui->upgradeScreen)
            {
                gui->upgradeScreen.undoButton.UpdateAutoWidth();
                ReactorTick(gui->upgradeScreen.reactorButton);
            }
            else if (tab == &gui->crewScreen) CrewManifestTick(gui);
            else if (tab == &gui->equipScreen) EquipmentTick(gui->equipScreen);
            tabs.doneButton.UpdateAutoWidth();
        }

        static void KeepScreens(CommandGui *gui)
        {
            g_kept.KeepTextButton("upgrades undo button", gui->upgradeScreen.undoButton);
            g_kept.Keep("upgrades reactor button", gui->upgradeScreen.reactorButton.bActive);
            g_kept.KeepTextButton("ship screens done button", gui->shipScreens.doneButton);
            g_kept.KeepTextButton("store screens done button", gui->storeScreens.doneButton);
            KeepEquipment(gui->equipScreen);
            KeepOptionsScreen("options screen", gui->optionsBox);
            if (gui->starMap) KeepStarMap(gui->starMap);
            KeepCrewManifest(gui);
            KeepCredits(gui->gameOverScreen.credits);
        }

        // ---- The tick and the draw ----

        // "uilogic off" in rewind.cfg: drawing sets this state as in vanilla FTL.
        bool Enabled()
        {
            static int enabled = -1;
            if (enabled < 0) enabled = Config("uilogic") == "off" ? 0 : 1;
            return enabled == 1;
        }

        void AfterTick()
        {
            if (!Enabled()) return;
            CApp *app = G_->GetCApp();
            if (GuiDrawn(app))
            {
                CommandGui *gui = app->gui;
                CrewControlTick(gui);
                SystemBoxesTick(gui);
                ArmamentTick(gui);
                FocusWindow *window = DrawnFocusWindow(app);
                if (window == &gui->optionsBox) OptionsScreenTick(gui->optionsBox);
                else if (window && window == gui->starMap) StarMapTick(gui->starMap);
                else if (window == &gui->choiceBox) ChoiceBoxTick(gui->choiceBox);
                else if (window == &gui->shipScreens) TabsTick(gui, gui->shipScreens);
                else if (window == &gui->storeScreens) TabsTick(gui, gui->storeScreens);
                else if (window == &gui->gameOverScreen && gui->gameOverScreen.bShowingCredits) CreditsTick(gui->gameOverScreen.credits);
                if (gui->writeErrorDialog.bOpen) ChoiceBoxTick(gui->writeErrorDialog);
            }
            else if (HangarDrawn(app))
            {
                HangarTick(app->menu.shipBuilder);
            }
            g_ticked = true;
            g_inputAtTick = Input::Handled();
        }

        void BeforeDraw()
        {
            g_kept.Clear();
            // (Looking around a paused demo: the watching player's input sets the UI's state, drawing too, and the
            // look's keyframe undoes all of it.)
            if (!Enabled() || Player::Looking()) return;
            g_tickAtDraw = Tick::Count();
            CApp *app = G_->GetCApp();
            if (!app) return;
            // Only what exists now: in the main menu the game's screen may still point at the last run's ship.
            if (!app->menu.bOpen && app->gui && app->gui->shipComplete)
            {
                KeepCrewControl(app->gui);
                KeepSystemBoxes(app->gui);
                KeepArmament(app->gui);
                KeepChoiceBoxes(app->gui);
                KeepScreens(app->gui);
            }
            else if (app->menu.bOpen && app->menu.shipBuilder.bOpen)
            {
                KeepHangar(app->menu.shipBuilder);
            }
        }

        void Forget() { g_kept.Release(); }

        void AfterDraw()
        {
            if (g_ticked && Input::Handled() == g_inputAtTick)
            {
                std::vector<const char *> names;
                g_kept.Changed(names);
                for (const char *name : names)
                {
                    if (g_reported.insert(name).second)
                    {
                        Log("UI: drawing changed the %s at tick %u, with no input since the tick", name, g_tickAtDraw);
                    }
                }
            }
            g_kept.Restore();
        }

    }
}

// Drawing must not take what the tick will: the request to dismiss a crew member (FTL's manifest asks while drawing;
// the tick asks here)...
HOOK_METHOD_PRIORITY(CrewEquipBox, GetConfirmDelete, -9000, () -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CrewEquipBox::GetConfirmDelete -> Begin (RewindUiLogic.cpp)\n")
    if (Rewind::Tick::Fixed() && Rewind::Tick::InRender() && Rewind::UiLogic::Enabled()) return false;
    return super();
}

// ... and a quick rename that Enter ended: to the draw it is still going on, so the tick finishes it.
HOOK_METHOD_PRIORITY(CrewEquipBox, OnRender, -9000, (bool dragging) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> CrewEquipBox::OnRender -> Begin (RewindUiLogic.cpp)\n")
    bool pretend = Rewind::Tick::Fixed() && Rewind::Tick::InRender() && Rewind::UiLogic::Enabled() && bQuickRenaming &&
                   !nameInput.bActive;
    if (pretend) nameInput.bActive = true;
    super(dragging);
    if (pretend) nameInput.bActive = false;
}
