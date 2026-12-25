#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

// Rewind's own keys, in one table: what they do, in which mode they act, their keys by default. The player sets
// them on the REWIND page of FTL's Options > Controls (below); they are kept with the profile's settings
// (profiles.ini, "key_<name> <code>"; 0: none), so a keyframe's restore leaves them as the file has them
// (Profiles::SettingsAfterRestore).
//
// The modes, and what a key may share:
// - WATCH: while a demo is watched. FTL's own controls don't act then (a demo is watched, not played), so these keys
//   may be FTL's too: M shows the whole map here and powers mind control in a game. The few of FTL's keys that open
//   a screen to look at while the demo is paused (the ship's, the store's, the map) come after Rewind's.
// - PLAY: while playing, a run of one's own or on from a demo after REWIND. FTL's controls act there, so a key of
//   FTL's is FTL's alone: Rewind's control with that key does nothing until it has another (the page says so).
// - MENU: in the main menu.
// In one mode no two of Rewind's controls have the same key: a key given to one is taken from the other.
// Some controls have more keys by default (the keypad's, the arrows): those act as long as no control of the mode
// has them as its own.
// While FTL's controls page is open, none of Rewind's keys act: the key pressed there is the one a control gets.
namespace Rewind
{
    namespace Controls
    {
        struct Def
        {
            const char *name;    // in profiles.ini: key_<name>
            const char *label;   // on the page
            Group group;
            int key;             // by default
            int also[3];         // more keys by default (0: none)
        };
        // (SDL 1.2's key codes, as FTL has them: 273 Up, 274 Down, 275 Right, 276 Left, 278 Home, 269 and 270 the
        // keypad's - and +, 271 its Enter, 290 F9, 292 F11.)
        static const Def DEFS[ACTIONS] = {
            {"watch_pause", "Pause, play", WATCH, ' ', {0, 0, 0}},
            {"watch_rewind", "REWIND (play on)", WATCH, 13, {271, 0, 0}},
            {"watch_faster", "Faster", WATCH, '=', {'+', 270, 273}},
            {"watch_slower", "Slower", WATCH, '-', {269, 274, 0}},
            {"watch_frame", "One tick on", WATCH, '.', {0, 0, 0}},
            {"watch_frame_back", "One tick back", WATCH, ',', {0, 0, 0}},
            {"watch_back", "A step back", WATCH, 276, {0, 0, 0}},
            {"watch_on", "A step on", WATCH, 275, {0, 0, 0}},
            {"watch_start", "To the start", WATCH, 278, {0, 0, 0}},
            {"watch_skip", "Skip", WATCH, 's', {0, 0, 0}},
            {"watch_retract", "Small controls", WATCH, 'h', {0, 0, 0}},
            {"watch_bar", "Hide the controls", WATCH, 'b', {0, 0, 0}},
            {"watch_sensors", "Full sensors", WATCH, 'f', {0, 0, 0}},
            {"watch_map", "The whole map", WATCH, 'm', {0, 0, 0}},
            {"watch_oxygen", "Oxygen levels", WATCH, 'o', {0, 0, 0}},
            {"watch_choices", "Outcomes of choices", WATCH, 'e', {0, 0, 0}},
            {"watch_hits", "Hit probabilities", WATCH, 'l', {0, 0, 0}},
            {"watch_timer", "The run's timer", WATCH, 't', {0, 0, 0}},
            {"watch_clip", "Clip", WATCH, 'c', {0, 0, 0}},
            {"note", "Write a demo note", PLAY, 292, {0, 0, 0}},
            {"speed_up", "Speed up", PLAY, 273, {0, 0, 0}},
            {"speed_down", "Speed down", PLAY, 274, {0, 0, 0}},
            {"menu_newest", "Watch the newest demo", MENU, 290, {0, 0, 0}},
            // (The speed keys, on the SPEED page: Tab and Backspace as 0.70's "fast while held" and "fast on, off".)
            {"speed_1", "Speed key 1", PLAY, 9, {0, 0, 0}},
            {"speed_2", "Speed key 2", PLAY, 8, {0, 0, 0}},
            {"speed_3", "Speed key 3", PLAY, 0, {0, 0, 0}},
            {"speed_4", "Speed key 4", PLAY, 0, {0, 0, 0}},
            {"speed_5", "Speed key 5", PLAY, 0, {0, 0, 0}},
            {"speed_6", "Speed key 6", PLAY, 0, {0, 0, 0}},
            {"speed_7", "Speed key 7", PLAY, 0, {0, 0, 0}},
            {"speed_8", "Speed key 8", PLAY, 0, {0, 0, 0}},
        };

        // (The web player has no CLIP, and no main menu to use: their controls aren't on its page.)
        static bool Offered(int action) { return !Web::ViewOnly() || (action != WATCH_CLIP && DEFS[action].group != MENU); }

        const char *Name(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].name : ""; }
        const char *Label(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].label : ""; }
        Group GroupOf(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].group : MENU; }
        int Default(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].key : 0; }

        // (0.70 had two speed keys, kept as key_speed_hold and key_speed_toggle: the first two speed keys' until they
        // get a key here.)
        static const char *Before(int action)
        {
            return action == SPEED_1 ? "key_speed_hold" : action == SPEED_2 ? "key_speed_toggle" : nullptr;
        }

        // A control's default key that the player has given another control of its mode: theirs stays (a control that came
        // with a later version finds the keys as the player has set them; Set takes a key from one itself).
        static bool DefaultTaken(int action)
        {
            for (int other = 0; other < ACTIONS; ++other)
            {
                if (other == action || DEFS[other].group != DEFS[action].group) continue;
                const std::string set = Setting(std::string("key_") + DEFS[other].name);
                if (!set.empty() && std::atoi(set.c_str()) == DEFS[action].key) return true;
            }
            return false;
        }

        // The key a control was given: set on the page, or its default.
        static int Bound(int action)
        {
            if (action < 0 || action >= ACTIONS) return 0;
            std::string set = Setting(std::string("key_") + DEFS[action].name);
            if (set.empty() && Before(action)) set = Setting(Before(action));
            if (set.empty()) return DEFS[action].key && DefaultTaken(action) ? 0 : DEFS[action].key;
            const int key = std::atoi(set.c_str());
            return key > 0 && key < 512 ? key : 0;
        }

        // FTL's own control with this key (the controls in force), if any.
        const char *FtlControl(int key)
        {
            if (key <= 0) return nullptr;
            // (While a demo is watched FTL has the demo's player's controls: the viewer's own are the ones that count.)
            if (Player::TakesSpeedKeys() && !Player::OwnOptionsOpen()) return Input::PlayersControl(key);
            for (const auto &page : G_->GetSettings()->hotkeys)
            {
                for (const HotkeyDesc &hotkey : page)
                {
                    if (hotkey.key == key && !hotkey.name.empty()) return hotkey.name.c_str();
                }
            }
            return nullptr;
        }

        // A control used while playing whose key one of FTL's controls has (the player's own choice there, or a
        // default of Rewind's that met it): the key is FTL's alone, and the control is left without one. Nothing of
        // the player's is ever changed for it; once FTL's control has another key, this one has its own again.
        bool Blocked(int action)
        {
            return GroupOf(action) == PLAY && Bound(action) > 0 && FtlControl(Bound(action)) != nullptr;
        }

        // The key in force: none for a control FTL's controls have taken the key of (the page shows it empty).
        int Key(int action) { return Blocked(action) ? 0 : Bound(action); }

        // FTL's controls page open (the main menu's options, or a run's): a key pressed there is a control's new key.
        // (The player's own: while a demo is watched, the controls page its run opened is the demo's, and the
        // watching keys act over it as over anything it shows.)
        static OptionsScreen *Usable();
        bool PageOpen() { return Usable() != nullptr; }

        int Find(Group group, int key)
        {
            if (key <= 0 || PageOpen()) return NONE;
            int found = NONE;
            for (int action = 0; action < ACTIONS && found == NONE; ++action)
            {
                if (DEFS[action].group == group && Key(action) == key) found = action;
            }
            for (int action = 0; action < ACTIONS && found == NONE; ++action)
            {
                if (DEFS[action].group != group || !Key(action)) continue;   // (unbound: its other keys with it)
                for (int also : DEFS[action].also)
                {
                    if (also == key) found = action;
                }
            }
            // (Playing, FTL's controls act too: a key FTL has is FTL's alone.)
            if (found != NONE && group == PLAY && FtlControl(key)) return NONE;
            return found;
        }

        static void Store(int action, int key)
        {
            if (Before(action) && !Setting(Before(action)).empty()) SetSetting(Before(action), std::string());
            SetSetting(std::string("key_") + DEFS[action].name, key == DEFS[action].key ? std::string() : std::to_string(key));
        }

        bool Set(int action, int key, std::string &note)
        {
            note.clear();
            if (action < 0 || action >= ACTIONS || key < 0 || key >= 512) return false;
            // (Escape leaves the page, the modifiers go with other keys: never a control's.)
            if (key == 27 || (key >= 300 && key <= 314)) return false;
            if (key && DEFS[action].group == PLAY)
            {
                if (const char *ftl = FtlControl(key))
                {
                    std::string control = G_->GetTextLibrary()->GetText(std::string("hotkey_") + ftl);
                    note = KeyName(key) + " is FTL's \"" + control + "\" while playing: choose another key, or free it on FTL's pages first.";
                    return false;
                }
            }
            for (int other = 0; key && other < ACTIONS; ++other)
            {
                if (other == action || !Offered(other) || DEFS[other].group != DEFS[action].group || Key(other) != key) continue;
                Store(other, 0);
                note = std::string("\"") + DEFS[other].label + "\" had " + KeyName(key) + " and has no key now.";
                Log("Controls: %s loses key %d to %s", DEFS[other].name, key, DEFS[action].name);
            }
            Store(action, key);
            Log("Controls: %s is key %d now", DEFS[action].name, key);
            return true;
        }

        void Reset()
        {
            for (int action = 0; action < ACTIONS; ++action)
            {
                SetSetting(std::string("key_") + DEFS[action].name, std::string());
                if (Before(action) && !Setting(Before(action)).empty()) SetSetting(Before(action), std::string());
            }
            Speed::Defaults();
            Log("Controls: Rewind's keys are the default ones again");
        }

        std::string KeyName(int key)
        {
            static const std::pair<int, const char *> NAMES[] = {
                {8, "Backspace"}, {9, "Tab"}, {13, "Enter"}, {27, "Escape"}, {32, "Space"}, {127, "Delete"}, {266, "Keypad ."},
                {267, "Keypad /"}, {268, "Keypad *"}, {269, "Keypad -"}, {270, "Keypad +"}, {271, "Keypad Enter"}, {273, "Up"},
                {274, "Down"}, {275, "Right"}, {276, "Left"}, {277, "Insert"}, {278, "Home"}, {279, "End"}, {280, "Page Up"},
                {281, "Page Down"}, {303, "Shift"}, {304, "Shift"}, {305, "Ctrl"}, {306, "Ctrl"}, {307, "Alt"}, {308, "Alt"}};
            if (key <= 0) return "none";
            for (const auto &n : NAMES)
            {
                if (n.first == key) return n.second;
            }
            if (key > 32 && key < 127) return std::string(1, (char)std::toupper(key));
            if (key >= 256 && key <= 265) return "Keypad " + std::to_string(key - 256);
            if (key >= 282 && key <= 296) return "F" + std::to_string(key - 281);
            return "Key " + std::to_string(key);
        }

        // The demo note's key was one of FTL's controls before 0.70 (settings.ini's rewind_note, on FTL's second
        // page): FTL has read it into its list (RewindNotes.cpp puts the control there for the read); here it becomes
        // Rewind's own, once, and leaves FTL's list.
        void TakeNoteKey()
        {
            for (auto &page : G_->GetSettings()->hotkeys)
            {
                for (auto it = page.begin(); it != page.end(); ++it)
                {
                    if (it->name != "rewind_note") continue;
                    const int key = it->key;
                    page.erase(it);
                    if (key > 0 && key != DEFS[PLAY_NOTE].key && Setting("key_note").empty() && Setting("key_note_taken").empty())
                    {
                        Store(PLAY_NOTE, key);
                        Log("Controls: the demo note's key %d taken over from FTL's controls", key);
                    }
                    if (Setting("key_note_taken").empty()) SetSetting("key_note_taken", "1");
                    break;
                }
            }
            // (The player's own controls are never changed: one of Rewind's with a key of theirs waits for another.)
            for (int action = 0; action < ACTIONS; ++action)
            {
                if (!Blocked(action)) continue;
                Log("Controls: %s's key %d is FTL's \"%s\" too: it does nothing until it has another key (Options > Controls, REWIND)",
                    DEFS[action].name, Bound(action), FtlControl(Bound(action)));
            }
        }

        // The REWIND page of FTL's Options > Controls: a fifth tab, left of FTL's four, and behind it Rewind's controls
        // in FTL's layout (two columns of key boxes, each with what it does on its left). A click on a box, then a
        // key: the control's new key; a right click: none. DEFAULTS, on this page, sets Rewind's keys back (FTL's own
        // question and reset are for its four pages).
        //
        // Nothing of it is FTL's: the page is drawn over FTL's screen (its own page's buttons left out for that draw,
        // ControlsScreen::OnRender's hook below) and FTL's screen is never changed, not its page, its selection or its
        // tabs. What the player does on the page is taken before the game and the recorder see it (PageInput, from
        // Input::Allow), as Rewind's windows take theirs: a recording has none of it, and its replay, where the page
        // never opens, shows FTL's page meanwhile. Not while a demo is watched: the options screen there is the demo's,
        // but for those the viewer opens from the menu (Player::OwnOptionsOpen).
        //
        // Since 0.71 a second tab, SPEED, left of REWIND: the eight speed keys, a line each: the key's box, HOLD or
        // TOGGLE (a click changes it), and its speed, 1.25x to 32x in steps of 0.25: a slider to drag, - and + beside
        // it, the mouse wheel over the line.
        enum { FTLS = 0, REWIND = 1, SPEED = 2 };
        static int g_page = FTLS;            // the page shown: FTL's own, REWIND's or SPEED's
        static int g_waiting = NONE;         // the control whose box waits for a key
        static int g_drag = -1;              // the speed key whose slider the mouse holds (-1: none)
        static int g_mouseX = 0, g_mouseY = 0;
        static std::string g_note;           // the last change's (what else lost its key, or why not)

        static OptionsScreen *Options()
        {
            CApp *app = G_->GetCApp();
            if (!app) return nullptr;
            if (app->menu.bOpen) return app->menu.optionScreen.bOpen && app->menu.optionScreen.bCustomizeControls ? &app->menu.optionScreen : nullptr;
            return app->gui && app->gui->optionsBox.bOpen && app->gui->optionsBox.bCustomizeControls ? &app->gui->optionsBox : nullptr;
        }

        // The options screen whose controls page has Rewind's tab: the player's own (not a watched demo's, but the
        // viewer's own while watching one).
        static OptionsScreen *Usable()
        {
            if (Input::GetMode() == Input::Mode::Play && !Input::TakenOver() && !Player::OwnOptionsOpen()) return nullptr;
            return Options();
        }

        // FTL's tabs are 74 wide, 66 apart, from x 939 (their hit boxes 64 wide, 5 in); Rewind's ends where the first
        // begins, as wide as its name needs.
        static const float TAB_Y = 83.f, TAB_H = 29.f, TAB_CAP = 30.f;
        static const char *TabName(int page) { return page == SPEED ? "SPEED" : "REWIND"; }
        static float TabWidth(int page) { return std::max(74.f, (float)freetype::easy_measureWidth(62, TabName(page)) + 2.f * TAB_CAP - 12.f); }
        // (A tab's hit box: 5 in on each side, as FTL's. Each tab's slanted end lies 8 over its right neighbour's.)
        static Style::Box TabBox(int page = REWIND)
        {
            float right = 939.f + 8.f;
            if (page == SPEED) right -= TabWidth(REWIND) - 8.f;
            const float w = TabWidth(page);
            return Style::Box(right - w + 5.f, TAB_Y, w - 10.f, TAB_H);
        }
        static Style::Box FtlTab(int page) { return Style::Box(944.f + 66.f * page, TAB_Y, 64.f, TAB_H); }

        // The page a control is on (-1: on none).
        static int PageOf(int action) { return !Offered(action) ? -1 : action >= SPEED_1 ? SPEED : REWIND; }

        // The controls' boxes, as FTL places its own: 105 x 25, 40 apart. REWIND's page in three columns, each group
        // under its heading (in the first line): WATCHING A DEMO over the first two, nine controls at most each; PLAYING in
        // the third and, below it, MAIN MENU. A speed key's box is at its line's start.
        static const int WATCH_ROWS = 10, MENU_ROW = 5;
        static const float COLUMN_X[3] = {330.f, 650.f, 1010.f};
        static float RowY(int row) { return 150.f + 40.f * row; }
        static float SpeedY(int slot) { return 150.f + 40.f * slot; }
        static Style::Box KeyBox(int action)
        {
            if (action >= SPEED_1) return Style::Box(300.f, SpeedY(action - SPEED_1), 105.f, 25.f);
            if (action <= WATCH_CLIP) return Style::Box(COLUMN_X[action / WATCH_ROWS], RowY(1 + action % WATCH_ROWS), 105.f, 25.f);
            if (action == MENU_NEWEST) return Style::Box(COLUMN_X[2], RowY(MENU_ROW + 1), 105.f, 25.f);
            return Style::Box(COLUMN_X[2], RowY(1 + action - PLAY_NOTE), 105.f, 25.f);
        }
        // A speed key's line after its key: HOLD or TOGGLE, -, the slider (its knob's middle from TRACK_X0 to
        // TRACK_X1), +, and the speed in digits.
        static const float TRACK_X0 = 592.f, TRACK_X1 = 1002.f, KNOB_W = 12.f;
        static Style::Box KindBox(int slot) { return Style::Box(420.f, SpeedY(slot), 100.f, 25.f); }
        static Style::Box MinusBox(int slot) { return Style::Box(545.f, SpeedY(slot), 25.f, 25.f); }
        static Style::Box PlusBox(int slot) { return Style::Box(1024.f, SpeedY(slot), 25.f, 25.f); }
        static Style::Box TrackBox(int slot) { return Style::Box(TRACK_X0 - 10.f, SpeedY(slot), TRACK_X1 - TRACK_X0 + 20.f, 25.f); }
        static Style::Box LineBox(int slot) { return Style::Box(180.f, SpeedY(slot) - 7.f, 1140.f - 180.f, 39.f); }
        // (The slider goes by the speed's logarithm: as much room from 2x to 4x as from 16x to 32x, so the low speeds,
        // a quarter apart, are easy to set.)
        static float KnobX(double value)
        {
            return TRACK_X0 + (float)(std::log(value / Speed::LEAST) / std::log(Speed::MOST / Speed::LEAST)) * (TRACK_X1 - TRACK_X0);
        }
        static double ValueAt(int x)
        {
            const double part = std::max(0.0, std::min(1.0, ((double)x - TRACK_X0) / (TRACK_X1 - TRACK_X0)));
            return Speed::LEAST * std::exp(part * std::log(Speed::MOST / Speed::LEAST));
        }

        static void LeavePage()
        {
            g_page = FTLS;
            g_waiting = NONE;
            g_drag = -1;
            g_note.clear();
        }

        bool PageInput(PageEvent event, int a, int b)
        {
            OptionsScreen *options = Usable();
            if (!options)
            {
                if (g_page) LeavePage();
                return false;
            }
            ControlsScreen &screen = options->controls;
            if (event == PAGE_MOVE)
            {
                g_mouseX = a;
                g_mouseY = b;
                if (g_drag >= 0 && g_page == SPEED) Speed::SetValue(g_drag, ValueAt(a));
                return false;   // (FTL's too: its tabs' and buttons' hover)
            }
            if (screen.resetDialog.bOpen) return false;   // (FTL's question about its own keys: all its)
            for (int page : {REWIND, SPEED})
            {
                if (event != PAGE_LEFT || !TabBox(page).Contains(a, b)) continue;
                if (g_page != page) Log("Controls: the %s page opens", TabName(page));
                g_page = page;
                g_waiting = NONE;
                g_drag = -1;
                g_note.clear();
                return true;
            }
            if (g_page == FTLS) return false;
            // (A speed key's line under the mouse, on the SPEED page.)
            auto line = [&](int x, int y) {
                for (int slot = 0; g_page == SPEED && slot < Speed::SLOTS; ++slot)
                {
                    if (LineBox(slot).Contains(x, y)) return slot;
                }
                return -1;
            };
            switch (event)
            {
            case PAGE_RELEASE:
                g_drag = -1;
                return true;
            case PAGE_WHEEL:
            {
                const int slot = line(g_mouseX, g_mouseY);
                if (slot >= 0) Speed::SetValue(slot, Speed::Value(slot) + a * Speed::STEP);
                return true;
            }
            case PAGE_LEFT:
                for (int page = 0; page < 4; ++page)
                {
                    if (!FtlTab(page).Contains(a, b)) continue;
                    // (One of FTL's pages: FTL's click, but on the tab of the page it has open, which it takes no
                    // click on: that page shows again.)
                    Log("Controls: the %s page closes for FTL's page %d", TabName(g_page), page + 1);
                    LeavePage();
                    return page == screen.currentPage;
                }
                {
                    const Globals::Rect &close = options->closeButton.hitbox, &defaults = screen.defaultButton.hitbox;
                    if (a >= close.x && a < close.x + close.w && b >= close.y && b < close.y + close.h) return false;   // (FTL closes the page)
                    if (a >= defaults.x && a < defaults.x + defaults.w && b >= defaults.y && b < defaults.y + defaults.h)
                    {
                        // (Asked first, as FTL asks before its own pages' reset: set back only after a yes, and only
                        // while one of Rewind's pages is still the one shown.)
                        g_waiting = NONE;
                        g_drag = -1;
                        g_note.clear();
                        Windows::ShowNotice("DEFAULTS", "Set FTL: Rewind's keys and speeds back to the default ones?", {"BACK", "SET DEFAULTS"}, [](int choice) {
                            if (choice != 1 || g_page == FTLS) return;
                            Reset();
                            g_note = "Rewind's keys and speeds are the default ones again.";
                        });
                        return true;
                    }
                }
                for (int action = 0; action < ACTIONS; ++action)
                {
                    if (PageOf(action) != g_page || !KeyBox(action).Contains(a, b)) continue;
                    g_waiting = action;
                    g_note.clear();
                }
                {
                    // (A speed key's kind and speed: no box waits for a key after a click there.)
                    const int slot = line(a, b);
                    if (slot < 0 || KeyBox(SPEED_1 + slot).Contains(a, b)) return true;
                    const bool kind = KindBox(slot).Contains(a, b), minus = MinusBox(slot).Contains(a, b),
                               plus = PlusBox(slot).Contains(a, b), track = TrackBox(slot).Contains(a, b);
                    if (!kind && !minus && !plus && !track) return true;
                    g_waiting = NONE;
                    g_note.clear();
                    if (kind) Speed::SetToggles(slot, !Speed::Toggles(slot));
                    else if (track)
                    {
                        g_drag = slot;
                        Speed::SetValue(slot, ValueAt(a));
                    }
                    else Speed::SetValue(slot, Speed::Value(slot) + (plus ? Speed::STEP : -Speed::STEP));
                }
                return true;
            case PAGE_RIGHT:
                for (int action = 0; action < ACTIONS; ++action)
                {
                    if (PageOf(action) != g_page || !KeyBox(action).Contains(a, b)) continue;
                    g_waiting = NONE;
                    Set(action, 0, g_note);
                }
                return true;
            case PAGE_KEY:
                if (a == 27)
                {
                    // (Escape: the waiting box lets go; else it is FTL's, which closes its screen.)
                    if (g_waiting == NONE) return false;
                    g_waiting = NONE;
                    return true;
                }
                if (g_waiting == NONE || (a >= 300 && a <= 314)) return true;   // (Shift and the like: with other keys)
                if (Set(g_waiting, a, g_note)) g_waiting = NONE;
                return true;
            default: return true;
            }
        }

        static bool PageShown(ControlsScreen *screen)
        {
            OptionsScreen *options = Usable();
            if (!options || &options->controls != screen)
            {
                if (g_page != FTLS && !Options()) LeavePage();
                return false;
            }
            return g_page != FTLS;
        }

        // A tab in FTL's look (its image, the slanted ends kept, the middle as wide as needed), with its name.
        static void DrawTab(float x, float w, const char *look, const std::string &name, float shade)
        {
            GL_Texture *texture = G_->GetResources()->GetImageId(std::string("optionsUI/tab_page_") + look + ".png");
            const GL_Color tint(shade, shade, shade, 1.f);
            if (texture && texture->width_ > 0)
            {
                const float iw = (float)texture->width_, ih = (float)texture->height_, middle = std::max(0.f, w - 2.f * TAB_CAP);
                CSurface::GL_BlitImagePartial(texture, x, TAB_Y, TAB_CAP, ih, 0.f, TAB_CAP / iw, 0.f, 1.f, 1.f, tint, false);
                CSurface::GL_BlitImagePartial(texture, x + TAB_CAP, TAB_Y, middle, ih, TAB_CAP / iw, (iw - TAB_CAP) / iw, 0.f, 1.f, 1.f, tint, false);
                CSurface::GL_BlitImagePartial(texture, x + TAB_CAP + middle, TAB_Y, TAB_CAP, ih, (iw - TAB_CAP) / iw, 1.f, 0.f, 1.f, 1.f, tint, false);
            }
            CSurface::GL_SetColor(GL_Color(25.f / 255.f * shade, 49.f / 255.f * shade, 51.f / 255.f * shade, 1.f));
            freetype::easy_printCenter(62, x + w / 2.f, TAB_Y + 7.f, name);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // Rewind's tab, on FTL's screen as FTL has drawn it (dimmed with it under FTL's question).
        static void RenderTab(ControlsScreen *screen)
        {
            OptionsScreen *options = Usable();
            if (!options || &options->controls != screen) return;
            // (The one shown last: its slanted end lies over its neighbour's.)
            for (int page : {g_page == SPEED ? REWIND : SPEED, g_page == SPEED ? SPEED : REWIND})
            {
                const Style::Box box = TabBox(page);
                const bool hover = !screen->resetDialog.bOpen && box.Contains(g_mouseX, g_mouseY);
                DrawTab(box.x - 5.f, box.w + 10.f, g_page == page ? "off" : hover ? "select2" : "on", TabName(page),
                        screen->resetDialog.bOpen ? 0.5f : 1.f);
            }
        }

        static void Outline(const Style::Box &box, const GL_Color &color)
        {
            CSurface::GL_DrawRect(box.x, box.y, box.w, 2.f, color);
            CSurface::GL_DrawRect(box.x, box.y + box.h - 2.f, box.w, 2.f, color);
            CSurface::GL_DrawRect(box.x, box.y, 2.f, box.h, color);
            CSurface::GL_DrawRect(box.x + box.w - 2.f, box.y, 2.f, box.h, color);
        }

        // The page itself, where FTL has drawn its screen without a page's buttons.
        static void RenderPage(ControlsScreen *screen)
        {
            // (FTL draws the tab of the page it has open as the open one: here it is one to click, as the others.)
            if (screen->currentPage >= 0 && screen->currentPage < 4)
            {
                const Style::Box tab = FtlTab(screen->currentPage);
                DrawTab(tab.x - 5.f, 74.f, tab.Contains(g_mouseX, g_mouseY) ? "select2" : "on", std::to_string(screen->currentPage + 1), 1.f);
            }
            const GL_Color white(1.f, 1.f, 1.f, 1.f), yellow(1.f, 1.f, 50.f / 255.f, 1.f), red(1.f, 0.45f, 0.35f, 1.f);
            const std::string press = G_->GetTextLibrary()->GetText("press_key");
            // (A box in the page's look: filled, outlined, its text in the middle.)
            auto button = [&](const Style::Box &box, const std::string &text, bool lit) {
                CSurface::GL_DrawRect(box.x, box.y, box.w, box.h, GL_Color(50.f / 255.f, 50.f / 255.f, 50.f / 255.f, 0.5f));
                Outline(box, lit ? yellow : white);
                CSurface::GL_SetColor(white);
                freetype::easy_printCenter(12, box.x + box.w / 2.f + 1.f, box.y + 6.f, text);
            };
            for (int slot = 0; g_page == SPEED && slot < Speed::SLOTS; ++slot)
            {
                const double value = Speed::Value(slot);
                const bool held = g_drag == slot, over = g_drag < 0 && !screen->resetDialog.bOpen;
                button(KindBox(slot), Speed::Toggles(slot) ? "TOGGLE" : "HOLD", over && KindBox(slot).Contains(g_mouseX, g_mouseY));
                // (- and +: drawn, the font's are too small to see.)
                for (const Style::Box &box : {MinusBox(slot), PlusBox(slot)})
                {
                    button(box, std::string(), over && box.Contains(g_mouseX, g_mouseY));
                    const float cx = box.x + (float)(int)(box.w / 2.f), cy = box.y + (float)(int)(box.h / 2.f);
                    CSurface::GL_DrawRect(cx - 5.f, cy - 1.f, 11.f, 3.f, white);
                    if (box.x > TRACK_X1) CSurface::GL_DrawRect(cx - 1.f, cy - 5.f, 3.f, 11.f, white);
                }
                // The slider: a line, filled up to the knob.
                const float y = SpeedY(slot), x = (float)(int)KnobX(value);
                const bool lit = held || (over && TrackBox(slot).Contains(g_mouseX, g_mouseY));
                CSurface::GL_DrawRect(TRACK_X0, y + 11.f, TRACK_X1 - TRACK_X0, 3.f, GL_Color(1.f, 1.f, 1.f, 0.35f));
                CSurface::GL_DrawRect(TRACK_X0, y + 11.f, x - TRACK_X0, 3.f, lit ? yellow : white);
                CSurface::GL_DrawRect(x - KNOB_W / 2.f, y + 2.f, KNOB_W, 21.f, lit ? yellow : white);
                CSurface::GL_SetColor(white);
                freetype::easy_print(13, 1062.f, y + 6.f, Speed::Text(value) + "x");
            }
            if (g_page == SPEED)
            {
                CSurface::GL_SetColor(white);
                const float y = SpeedY(Speed::SLOTS) + 12.f;
                freetype::easy_print(13, 190.f, y, "HOLD: fast while the key is down. TOGGLE: a press switches the speed on, the next one off.");
                freetype::easy_print(13, 190.f, y + 25.f, "The speed: drag the slider, click the boxes beside it, or turn the mouse wheel: 1.25x to 32x.");
                freetype::easy_print(13, 190.f, y + 50.f, "\"Speed up\" and \"Speed down\" (REWIND page) double and halve the speed that is on.");
                // (While a demo is watched the player's own speeds are used, and these keys do nothing.)
                if (Web::ViewOnly()) freetype::easy_print(13, 190.f, y + 75.f, "These keys work after REWIND, while you play on from the demo yourself.");
            }
            if (g_page == REWIND)
            {
                // The groups' headings, a line under each as wide as its columns.
                auto heading = [&](float x, float right, int row, const char *title) {
                    Style::SectionLabel(x, RowY(row), title);
                    CSurface::GL_DrawRect(x, RowY(row) + 20.f, right - x, 2.f, Style::ButtonBody(Style::Look::Idle));
                };
                heading(175.f, COLUMN_X[1] + 105.f, 0, "WATCHING A DEMO");
                heading(805.f, COLUMN_X[2] + 105.f, 0, "PLAYING");
                if (Offered(MENU_NEWEST)) heading(805.f, COLUMN_X[2] + 105.f, MENU_ROW, "MAIN MENU");
            }
            for (int action = 0; action < ACTIONS; ++action)
            {
                if (PageOf(action) != g_page) continue;
                const Style::Box box = KeyBox(action);
                const bool waiting = action == g_waiting, hover = box.Contains(g_mouseX, g_mouseY);
                const float fill = waiting ? 125.f / 255.f : 50.f / 255.f;
                CSurface::GL_DrawRect(box.x, box.y, box.w, box.h, GL_Color(fill, fill, fill, 0.5f));
                Outline(box, waiting || hover ? yellow : white);
                std::string key = KeyName(Key(action));
                for (char &c : key) c = (char)std::toupper((unsigned char)c);
                if (!Key(action)) key = "----";
                CSurface::GL_SetColor(white);
                freetype::easy_printCenter(12, box.x + box.w / 2.f + 1.f, box.y + 6.f, waiting ? press : key);
                CSurface::GL_SetColor(white);
                const std::string label = Label(action);
                freetype::easy_print(13, box.x - (float)(int)freetype::easy_measurePrintLines(13, 0.f, 0.f, 1000, label).x - 5.f, box.y + 6.f, label);
            }
            // Below, beside DEFAULTS (where FTL has its note about the power keys): what the last change did, the
            // control under the mouse that can't act, or how the page works.
            std::string note = g_note;
            GL_Color color = g_note.empty() ? white : yellow;
            for (int action = 0; action < ACTIONS && g_note.empty(); ++action)
            {
                if (PageOf(action) != g_page || !Blocked(action) || !KeyBox(action).Contains(g_mouseX, g_mouseY)) continue;
                const char *ftl = FtlControl(Bound(action));
                note = KeyName(Bound(action)) + " is FTL's \"" + G_->GetTextLibrary()->GetText(std::string("hotkey_") + (ftl ? ftl : "")) +
                       "\": this control has no key now.";
                color = red;
            }
            if (note.empty())
                note = g_page == REWIND ? "Click a box, press a key. Right click: no key. Playing: FTL's keys stay FTL's."
                                        : "Click a box, press a key. Right click: no key. FTL's keys stay FTL's.";
            CSurface::GL_SetColor(color);
            const std::vector<std::string> lines = Style::Wrap(12, note, 1190.f - 345.f - 110.f, 2);
            Style::PrintLines(12, 345.f, 625.f - std::floor(Style::LinePitch(12) * (float)(std::max<size_t>(1, lines.size()) - 1) / 2.f), lines);
            CSurface::GL_SetColor(white);
        }

        bool PageBox(const std::string &name, int &x, int &y, int &w, int &h)
        {
            if (!Usable()) return false;
            Style::Box box;
            if (name == "rewind") box = TabBox(REWIND);
            if (name == "speed") box = TabBox(SPEED);
            for (int action = 0; action < ACTIONS; ++action)
            {
                if (PageOf(action) == g_page && name == DEFS[action].name) box = KeyBox(action);
            }
            // (A speed key's other controls: "kind_3", "minus_3", "plus_3", "slider_3": the slider's middle.)
            for (int slot = 0; g_page == SPEED && slot < Speed::SLOTS; ++slot)
            {
                const std::string n = std::to_string(slot + 1);
                if (name == "kind_" + n) box = KindBox(slot);
                else if (name == "minus_" + n) box = MinusBox(slot);
                else if (name == "plus_" + n) box = PlusBox(slot);
                else if (name == "slider_" + n) box = TrackBox(slot);
            }
            if (box.w <= 0.f) return false;
            x = (int)box.x, y = (int)box.y, w = (int)box.w, h = (int)box.h;
            return true;
        }

        void LogPage()
        {
            if (!Usable()) return;
            const Style::Box tab = TabBox(REWIND), speed = TabBox(SPEED);
            Log("Controls: REWIND tab at %d,%d %dx%d, its page %s%s", (int)tab.x, (int)tab.y, (int)tab.w, (int)tab.h,
                g_page == REWIND ? "shown" : "not shown",
                g_waiting == NONE ? "" : (std::string(", waiting for the key of ") + DEFS[g_waiting].name).c_str());
            Log("Controls: SPEED tab at %d,%d %dx%d, its page %s", (int)speed.x, (int)speed.y, (int)speed.w, (int)speed.h,
                g_page == SPEED ? "shown" : "not shown");
            for (int action = 0; action < ACTIONS; ++action)
            {
                const Style::Box box = KeyBox(action);
                std::string more;
                if (action >= SPEED_1)
                {
                    more = std::string(", ") + (Speed::Toggles(action - SPEED_1) ? "toggle" : "hold") + ", " +
                           Speed::Text(Speed::Value(action - SPEED_1)) + "x";
                }
                Log("Controls: %s: key %d (%s)%s%s at %d,%d", DEFS[action].name, Key(action), KeyName(Key(action)).c_str(), more.c_str(),
                    Blocked(action) ? (", none: FTL's control has its key " + std::to_string(Bound(action))).c_str() : "", (int)box.x, (int)box.y);
            }
            if (!g_note.empty()) Log("Controls: note: %s", g_note.c_str());
        }

        bool RenderHook(ControlsScreen *screen, bool after)
        {
            if (!after) return PageShown(screen);
            if (PageShown(screen)) RenderPage(screen);
            RenderTab(screen);
            return true;
        }
    }

    // Faster play: the speed keys (above: speed_1 to speed_8, speed_up, speed_down), while a run is played, one's own or
    // on from a demo after REWIND. Each speed key has a speed of its own, 1.25x to 32x in steps of 0.25, and is one of
    // two kinds: held (the game runs at its speed while the key is down) or a switch (a press: its speed on; the next:
    // off; another switch's press: that one's speed). A held key goes before a speed switched on; of two held, the one
    // pressed last. "Speed up" and "speed down" double and halve the speed that is on (up from normal: 2x; down below
    // 1.25x: normal), for as long as it is on: the keys' own speeds stay as the SPEED page has them.
    // Kept with the profile's settings: "speed_value_<n>" and "speed_kind_<n>" (hold, toggle), the keys as every
    // control's ("key_speed_<n>"). 0.70 had one speed for two keys ("speed", key_speed_hold, key_speed_toggle): the
    // first two keys' until they are set here.
    // The speed is game time per real time (Tick::SetRate, as a watched demo's speeds are): more ticks a frame, each of
    // them the same tick. So a demo is the same at any speed and plays at normal speed, unless its watcher wants the
    // run's own (OPTIONS, recorded_speed): each change is in its log (Index::AddSpeed), with the key and the speeds.
    // Never while a demo is watched: its player has its own speeds, and these keys are others' there (Up, Down).
    namespace Speed
    {
        static bool g_on = false;            // a speed is switched on (a switch's, or walked up from normal)
        static int g_onSlot = -1;            // the switch whose speed that is (-1: g_walked, speed up's and down's)
        static double g_walked = 2.0;
        static int g_held[4][2] = {};        // the held keys down, in the order pressed: key (0: none), slot
        static int g_taken[8] = {};          // the keys whose key-down was taken here and that are still down
        static double g_set = 1.0;           // the rate set here (1: none)
        // Whose the keys are: the play's, or the watcher's of a demo (Player: its rate, these are one of its speeds).
        enum { NOWHERE = 0, PLAYED = 1, WATCHED = 2 };
        static int g_where = NOWHERE;
        // The keys as the demo's log has them (NoteChanges): the held ones' speeds, a key each (0: not held), and the
        // speed switched on (0: none) with its key (-1: speed up's and down's).
        struct Noted
        {
            double held[SLOTS] = {};
            double on = 0.0;
            int onSlot = -1;
        };
        static Noted g_noted;

        // (In quarters, written and read here: the C library's would follow a locale's decimal comma.)
        std::string Text(double value)
        {
            const int quarters = (int)(value * 4.0 + 0.5);
            static const char *const PARTS[] = {"", ".25", ".5", ".75"};
            return std::to_string(quarters / 4) + PARTS[quarters % 4];
        }

        double Parse(const std::string &text)
        {
            double value = 0.0, place = 1.0;
            bool after = false;
            for (char c : text)
            {
                if (c == '.' && !after) after = true;
                else if (c >= '0' && c <= '9')
                {
                    if (after) place /= 10.0;
                    value = after ? value + (c - '0') * place : value * 10.0 + (c - '0');
                }
                else return 0.0;
            }
            return value;
        }

        static double Rounded(double value)
        {
            value = std::max(LEAST, std::min(MOST, value));
            return (double)(int)(value / STEP + 0.5) * STEP;
        }

        static std::string Number(int slot) { return std::to_string(slot + 1); }

        double Value(int slot)
        {
            if (slot < 0 || slot >= SLOTS) return 1.0;
            const std::string set = Setting("speed_value_" + Number(slot));
            if (!set.empty() && Parse(set) > 0.0) return Rounded(Parse(set));
            // (By default: the first two 0.70's chosen speed, 2x at first; the others a speed each.)
            static const double OTHERS[SLOTS] = {2.0, 2.0, 4.0, 8.0, 16.0, 32.0, 1.5, 3.0};
            if (slot < 2 && Parse(Setting("speed")) >= 2.0) return Rounded(Parse(Setting("speed")));
            return OTHERS[slot];
        }

        void SetValue(int slot, double value)
        {
            if (slot < 0 || slot >= SLOTS) return;
            const std::string text = Text(Rounded(value));
            if (text == Text(Value(slot))) return;
            SetSetting("speed_value_" + Number(slot), text);
            Log("Speed: key %d's speed is %sx now", slot + 1, text.c_str());
        }

        bool Toggles(int slot)
        {
            if (slot < 0 || slot >= SLOTS) return false;
            const std::string set = Setting("speed_kind_" + Number(slot));
            return set.empty() ? slot == 1 : set == "toggle";   // (by default the second, 0.70's "fast on, off")
        }

        void SetToggles(int slot, bool toggles)
        {
            if (slot < 0 || slot >= SLOTS || toggles == Toggles(slot)) return;
            SetSetting("speed_kind_" + Number(slot), toggles ? "toggle" : "hold");
            Log("Speed: key %d is %s now", slot + 1, toggles ? "a switch (toggle)" : "held (hold)");
        }

        void Defaults()
        {
            for (int slot = 0; slot < SLOTS; ++slot)
            {
                SetSetting("speed_value_" + Number(slot), std::string());
                SetSetting("speed_kind_" + Number(slot), std::string());
            }
            if (!Setting("speed").empty()) SetSetting("speed", std::string());
        }

        // The held key pressed last that is still down: its slot (-1: none).
        static int Held()
        {
            int slot = -1;
            for (const auto &held : g_held)
            {
                if (held[0]) slot = held[1];
            }
            return slot;
        }

        static void Release(int key)
        {
            // (Those after it move up: the order stays the one pressed.)
            int kept = 0;
            for (auto &held : g_held)
            {
                if (!held[0] || held[0] == key) continue;
                g_held[kept][0] = held[0];
                g_held[kept][1] = held[1];
                ++kept;
            }
            for (; kept < 4; ++kept) g_held[kept][0] = g_held[kept][1] = 0;
        }

        // A run being played: the player's own, or on from a demo after REWIND. Not a watched demo, nor the main menu
        // or the hangar.
        static bool Playing()
        {
            if (Input::GetMode() == Input::Mode::Play && !Input::TakenOver()) return false;
            CApp *app = G_->GetCApp();
            if (!app || !app->world || !app->gui) return false;
            // (A checkpoint shows the main menu for a tick, the run going on: a speed that is on stays on.)
            if (Recorder::Reloading() && Input::GetMode() != Input::Mode::Play) return g_on || Held() >= 0;
            return !app->menu.bOpen && app->world->bStartedGame;
        }

        // One of FTL's text fields has the keys (the console, a crew member's or the ship's name): Backspace is its.
        static bool Typing()
        {
            CommandGui *gui = G_->GetCApp()->gui;
            return gui && (gui->inputBox.bOpen || gui->shipScreens.bOpen);
        }

        // The speed the keys ask for, whatever the game is doing.
        static double Wanted()
        {
            if (Held() >= 0) return Value(Held());
            if (!g_on) return 1.0;
            return g_onSlot >= 0 ? Value(g_onSlot) : g_walked;
        }

        double Factor() { return Playing() && !Player::RewindHeld() ? Wanted() : 1.0; }

        double HeldSpeed() { return Held() >= 0 ? Value(Held()) : 0.0; }
        double SwitchedSpeed() { return !g_on ? 0.0 : g_onSlot >= 0 ? Value(g_onSlot) : g_walked; }
        void SwitchOff() { g_on = false; }

        Keep Kept()
        {
            Keep k = {g_on, g_onSlot, g_where, g_walked, {}, {}};
            for (int i = 0; i < 4; ++i) k.held[i][0] = g_held[i][0], k.held[i][1] = g_held[i][1];
            for (int i = 0; i < 8; ++i) k.taken[i] = g_taken[i];
            return k;
        }

        void PutBack(const Keep &k)
        {
            g_on = k.on;
            g_onSlot = k.onSlot;
            g_where = k.where;
            g_walked = k.walked;
            for (int i = 0; i < 4; ++i) g_held[i][0] = k.held[i][0], g_held[i][1] = k.held[i][1];
            for (int i = 0; i < 8; ++i) g_taken[i] = k.taken[i];
        }

        bool Key(int key, bool down)
        {
            if (!down)
            {
                // (A key let go whose key-down was taken is taken too, wherever the game is by then: the run has
                // neither. A held key's ends its hold.)
                Release(key);
                for (int &taken : g_taken)
                {
                    if (taken != key) continue;
                    taken = 0;
                    return true;
                }
                return false;
            }
            // (While a demo is watched: the viewer's, once the watching keys had the key, Player::Key.)
            const bool watched = Player::TakesSpeedKeys();
            if (!watched && (!Playing() || Typing())) return false;
            const int action = Controls::Find(Controls::PLAY, key);
            const int slot = action >= Controls::SPEED_1 && action <= Controls::SPEED_8 ? action - Controls::SPEED_1 : -1;
            if (slot < 0 && action != Controls::SPEED_UP && action != Controls::SPEED_DOWN) return false;
            for (int &taken : g_taken)
            {
                if (taken && taken != key) continue;
                taken = key;
                break;
            }
            if (slot >= 0 && !Toggles(slot))
            {
                Release(key);   // (a repeat of a key still down: once in the list)
                for (auto &held : g_held)
                {
                    if (held[0]) continue;
                    held[0] = key;
                    held[1] = slot;
                    break;
                }
            }
            else if (slot >= 0)
            {
                // (A switch: its own speed off again; another's, or the walked one, becomes its.)
                g_on = !(g_on && g_onSlot == slot);
                g_onSlot = slot;
                if (watched) Player::SpeedChosen();
            }
            else if (watched)
            {
                Player::StepSpeed(action == Controls::SPEED_UP ? 1 : -1);   // (as its own keys for faster and slower)
                return true;
            }
            else
            {
                // (Speed up, speed down: the speed that is on doubled or halved, from then on no switch's.)
                const double now = g_on ? (g_onSlot >= 0 ? Value(g_onSlot) : g_walked) : 1.0;
                const double next = action == Controls::SPEED_UP ? std::min(MOST, now * 2.0) : now / 2.0;
                g_on = next >= LEAST;
                g_onSlot = -1;
                g_walked = g_on ? Rounded(next) : 2.0;
            }
            Log("Speed: %s: %sx (%s)", Controls::Name(action), Text(watched ? Wanted() : Factor()).c_str(), Held() >= 0 ? "held" : g_on ? "on" : "off");
            return true;
        }

        void LostFocus()
        {
            for (auto &held : g_held) held[0] = held[1] = 0;
            for (int &taken : g_taken) taken = 0;
        }

        // The demo's lines (Index::AddSpeed): each held key pushed and let go, a speed switched on (another one than
        // before: a line of its own) and off, with the key and the speed it has, and the game's from there on. As the
        // keys' state stands each frame, whatever changed it (a key, the focus lost, REWIND's question, the run left).
        static void NoteChanges(bool playing)
        {
            Noted now;
            if (playing)
            {
                for (const auto &held : g_held)
                {
                    if (held[0]) now.held[held[1]] = Value(held[1]);
                }
                if (g_on)
                {
                    now.onSlot = g_onSlot;
                    now.on = g_onSlot >= 0 ? Value(g_onSlot) : g_walked;
                }
            }
            const std::string speed = " " + Text(playing ? Wanted() : 1.0);
            auto line = [&](int what, double value, int slot) { Index::AddSpeed(what, Text(value) + " " + std::to_string(slot + 1) + speed); };
            for (int slot = 0; slot < SLOTS; ++slot)
            {
                if (g_noted.held[slot] > 0.0 && !(now.held[slot] > 0.0)) line(Index::SPEED_RELEASE, g_noted.held[slot], slot);
            }
            for (int slot = 0; slot < SLOTS; ++slot)
            {
                if (now.held[slot] > 0.0 && now.held[slot] != g_noted.held[slot]) line(Index::SPEED_PUSH, now.held[slot], slot);
            }
            if (now.on > 0.0 && (now.on != g_noted.on || now.onSlot != g_noted.onSlot)) line(Index::SPEED_ON, now.on, now.onSlot);
            else if (g_noted.on > 0.0 && !(now.on > 0.0)) line(Index::SPEED_OFF, g_noted.on, g_noted.onSlot);
            g_noted = now;
        }

        void Frame()
        {
            const bool playing = Playing();
            const int where = playing ? PLAYED : Player::TakesSpeedKeys() ? WATCHED : NOWHERE;
            // (Not on from a watched demo into REWIND's play, nor back.)
            if (where == NOWHERE || (g_where != NOWHERE && g_where != where))
            {
                g_on = false;
                for (auto &held : g_held) held[0] = held[1] = 0;
            }
            g_where = where;
            if (where == WATCHED) Player::FollowSpeedKeys();
            // (REWIND's question holds the game: the rate is the demo player's alone, or the game would run on behind
            // the question and its answer never come about. The hold key ends there: the question's window takes its
            // release. A speed switched on goes on after PLAY ON.)
            if (Player::RewindHeld())
            {
                if (g_set > 1.0) Log("Speed: held by REWIND's question at tick %u", Input::RunTick());
                for (auto &held : g_held) held[0] = held[1] = 0;
                g_set = 1.0;
                NoteChanges(playing);
                return;
            }
            NoteChanges(playing);
            const double want = Factor();
            if (want > 1.0)
            {
                // (Each frame: the rate is the demo player's too, which sets it as its own play goes.)
                Tick::SetRate(want);
            }
            else if (g_set > 1.0 && (playing || Input::GetMode() != Input::Mode::Play))
            {
                Tick::SetRate(1.0);   // (not a watched demo's rate: its player's)
            }
            if (want != g_set) Log("Speed: %sx from tick %u", Text(want).c_str(), Input::RunTick());
            g_set = want;
        }

        GL_Color RunColor() { return GL_Color(1.f, 0.84f, 0.3f, 1.f); }
        GL_Color OwnColor() { return GL_Color(0.45f, 0.8f, 1.f, 1.f); }

        static const float LEFT_OF_SIGN = 1238.f;   // (a paused demo's sign, at the top right)
        static std::string Line(double speed) { return "SPEED " + (speed == 0.25 ? "1/4" : speed == 0.5 ? "1/2" : Text(speed)) + "x"; }
        static float LineWidth(double speed) { return (float)freetype::easy_measureWidth(12, Line(speed)) + 14.f; }

        float LinesFrom()
        {
            static const float widest = [] {
                float most = 0.f;
                for (double speed = STEP; speed <= MOST; speed += STEP) most = std::max(most, LineWidth(speed));
                return most;
            }();
            return LEFT_OF_SIGN - widest;
        }

        void Render()
        {
            // (A watched demo's: the speed it was played at, OPTIONS' recorded_speed, as while playing; under it, in another
            // colour, the watcher's own that counts instead: the run's is faded then. Both lines end above the flagship's
            // window's text, whose window begins at the screen's top; other enemies' windows begin below them.)
            double run = 0.0, own = 0.0;
            Player::SpeedsShown(run, own);
            if (Factor() > 1.0) run = Factor();
            const float right = Player::PausedForViewer() ? LEFT_OF_SIGN : 1274.f;
            static const float LINE = 14.f;   // (two lines between the paused frame and FTL's warning over the enemy, y 4 to 32)
            float y = 4.f;
            auto label = [&](double speed, GL_Color color, bool counts) {
                if (!(speed > 0.0)) return;
                if (!counts) color.a = 0.4f;
                Style::Label(right - LineWidth(speed), y, LINE, Line(speed), 12, color);
                y += LINE;
            };
            label(run, RunColor(), !(own > 0.0));
            label(own, OwnColor(), true);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }
    }
}

// FTL's controls screen, drawn: with the REWIND page shown, without the buttons of FTL's own page (its list empty for
// the call, and its page one of the first two: the others have a note about the power keys below), then Rewind's tab
// and page over it. FTL's screen is as it was after the call.
HOOK_METHOD_PRIORITY(ControlsScreen, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> ControlsScreen::OnRender -> Begin (RewindControls.cpp)\n")
    if (!Rewind::Controls::RenderHook(this, false) || currentPage < 0 || currentPage > 3)
    {
        super();
        Rewind::Controls::RenderHook(this, true);
        return;
    }
    const int page = currentPage;
    if (currentPage > 1) currentPage = 0;
    const int drawn = currentPage;
    std::vector<ControlButton> none;
    buttons[drawn].swap(none);
    super();
    buttons[drawn].swap(none);
    currentPage = page;
    Rewind::Controls::RenderHook(this, true);
}
