#include "Global.h"
#include "Rewind.h"

#include <cstdlib>
#include <string>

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
            {"watch_pause", "Watching: pause, play", WATCH, ' ', {0, 0, 0}},
            {"watch_rewind", "Watching: REWIND (play on)", WATCH, 13, {271, 0, 0}},
            {"watch_faster", "Watching: faster", WATCH, '=', {'+', 270, 273}},
            {"watch_slower", "Watching: slower", WATCH, '-', {269, 274, 0}},
            {"watch_frame", "Watching: one tick on", WATCH, '.', {0, 0, 0}},
            {"watch_back", "Watching: a step back", WATCH, 276, {0, 0, 0}},
            {"watch_on", "Watching: a step on", WATCH, 275, {0, 0, 0}},
            {"watch_start", "Watching: to the start", WATCH, 278, {0, 0, 0}},
            {"watch_skip", "Watching: skip", WATCH, 's', {0, 0, 0}},
            {"watch_retract", "Watching: small controls", WATCH, 'h', {0, 0, 0}},
            {"watch_bar", "Watching: hide the controls", WATCH, 'b', {0, 0, 0}},
            {"watch_sensors", "Watching: full sensors", WATCH, 'f', {0, 0, 0}},
            {"watch_map", "Watching: the whole map", WATCH, 'm', {0, 0, 0}},
            {"watch_oxygen", "Watching: oxygen levels", WATCH, 'o', {0, 0, 0}},
            {"watch_timer", "Watching: the run's timer", WATCH, 't', {0, 0, 0}},
            {"watch_clip", "Watching: clip", WATCH, 'c', {0, 0, 0}},
            {"note", "Playing: write a demo note", PLAY, 292, {0, 0, 0}},
            {"speed_up", "Playing: speed up", PLAY, 273, {0, 0, 0}},
            {"speed_down", "Playing: speed down", PLAY, 274, {0, 0, 0}},
            {"speed_hold", "Playing: fast while held", PLAY, 9, {0, 0, 0}},
            {"speed_toggle", "Playing: fast on, off", PLAY, 8, {0, 0, 0}},
            {"menu_newest", "Main menu: watch the newest demo", MENU, 290, {0, 0, 0}},
        };

        const char *Name(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].name : ""; }
        const char *Label(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].label : ""; }
        Group GroupOf(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].group : MENU; }
        int Default(int action) { return action >= 0 && action < ACTIONS ? DEFS[action].key : 0; }

        int Key(int action)
        {
            if (action < 0 || action >= ACTIONS) return 0;
            const std::string set = Setting(std::string("key_") + DEFS[action].name);
            if (set.empty()) return DEFS[action].key;
            const int key = std::atoi(set.c_str());
            return key > 0 && key < 512 ? key : 0;
        }

        // FTL's own control with this key (the controls in force), if any.
        const char *FtlControl(int key)
        {
            if (key <= 0) return nullptr;
            for (const auto &page : G_->GetSettings()->hotkeys)
            {
                for (const HotkeyDesc &hotkey : page)
                {
                    if (hotkey.key == key && !hotkey.name.empty()) return hotkey.name.c_str();
                }
            }
            return nullptr;
        }

        bool Blocked(int action)
        {
            return GroupOf(action) == PLAY && Key(action) > 0 && FtlControl(Key(action)) != nullptr;
        }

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
                if (other == action || DEFS[other].group != DEFS[action].group || Key(other) != key) continue;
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
            for (int action = 0; action < ACTIONS; ++action) SetSetting(std::string("key_") + DEFS[action].name, std::string());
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
                    DEFS[action].name, Key(action), FtlControl(Key(action)));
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
        // never opens, shows FTL's page meanwhile. Not while a demo is watched: the options screen there is the demo's.
        static bool g_page = false;          // the REWIND page is the one shown
        static int g_waiting = NONE;         // the control whose box waits for a key
        static int g_mouseX = 0, g_mouseY = 0;
        static std::string g_note;           // the last change's (what else lost its key, or why not)

        static OptionsScreen *Options()
        {
            CApp *app = G_->GetCApp();
            if (!app) return nullptr;
            if (app->menu.bOpen) return app->menu.optionScreen.bOpen && app->menu.optionScreen.bCustomizeControls ? &app->menu.optionScreen : nullptr;
            return app->gui && app->gui->optionsBox.bOpen && app->gui->optionsBox.bCustomizeControls ? &app->gui->optionsBox : nullptr;
        }

        // The options screen whose controls page has Rewind's tab: the player's own (not a watched demo's).
        static OptionsScreen *Usable()
        {
            if (Input::GetMode() == Input::Mode::Play && !Input::TakenOver()) return nullptr;
            return Options();
        }

        // FTL's tabs are 74 wide, 66 apart, from x 939 (their hit boxes 64 wide, 5 in); Rewind's ends where the first
        // begins, as wide as its name needs.
        static const float TAB_Y = 83.f, TAB_H = 29.f, TAB_CAP = 30.f;
        static float TabWidth() { return std::max(74.f, (float)freetype::easy_measureWidth(62, "REWIND") + 2.f * TAB_CAP - 12.f); }
        static Style::Box TabBox()
        {
            const float w = TabWidth();
            return Style::Box(939.f + 8.f - w + 5.f, TAB_Y, w - 10.f, TAB_H);
        }
        static Style::Box FtlTab(int page) { return Style::Box(944.f + 66.f * page, TAB_Y, 64.f, TAB_H); }

        // The controls' boxes, as FTL places its own: 105 x 25, 40 apart, two columns of 11.
        static const int ROWS = 11;
        static Style::Box KeyBox(int action)
        {
            return Style::Box(480.f + 440.f * (action / ROWS), 150.f + 40.f * (action % ROWS), 105.f, 25.f);
        }

        static void LeavePage()
        {
            g_page = false;
            g_waiting = NONE;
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
                return false;   // (FTL's too: its tabs' and buttons' hover)
            }
            if (screen.resetDialog.bOpen) return false;   // (FTL's question about its own keys: all its)
            if (event == PAGE_LEFT && TabBox().Contains(a, b))
            {
                if (!g_page) Log("Controls: the REWIND page opens");
                g_page = true;
                g_waiting = NONE;
                g_note.clear();
                return true;
            }
            if (!g_page) return false;
            switch (event)
            {
            case PAGE_LEFT:
                for (int page = 0; page < 4; ++page)
                {
                    if (!FtlTab(page).Contains(a, b)) continue;
                    // (One of FTL's pages: FTL's click, but on the tab of the page it has open, which it takes no
                    // click on: that page shows again.)
                    Log("Controls: the REWIND page closes for FTL's page %d", page + 1);
                    LeavePage();
                    return page == screen.currentPage;
                }
                {
                    const Globals::Rect &close = options->closeButton.hitbox, &defaults = screen.defaultButton.hitbox;
                    if (a >= close.x && a < close.x + close.w && b >= close.y && b < close.y + close.h) return false;   // (FTL closes the page)
                    if (a >= defaults.x && a < defaults.x + defaults.w && b >= defaults.y && b < defaults.y + defaults.h)
                    {
                        Reset();
                        g_waiting = NONE;
                        g_note = "Rewind's keys are the default ones again.";
                        return true;
                    }
                }
                for (int action = 0; action < ACTIONS; ++action)
                {
                    if (!KeyBox(action).Contains(a, b)) continue;
                    g_waiting = action;
                    g_note.clear();
                }
                return true;
            case PAGE_RIGHT:
                for (int action = 0; action < ACTIONS; ++action)
                {
                    if (!KeyBox(action).Contains(a, b)) continue;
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
                if (g_page && !Options()) LeavePage();
                return false;
            }
            return g_page;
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
            const Style::Box box = TabBox();
            const bool hover = !screen->resetDialog.bOpen && box.Contains(g_mouseX, g_mouseY);
            DrawTab(box.x - 5.f, box.w + 10.f, g_page ? "off" : hover ? "select2" : "on", "REWIND", screen->resetDialog.bOpen ? 0.5f : 1.f);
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
            for (int action = 0; action < ACTIONS; ++action)
            {
                const Style::Box box = KeyBox(action);
                const bool waiting = action == g_waiting, hover = box.Contains(g_mouseX, g_mouseY), blocked = Blocked(action);
                const float fill = waiting ? 125.f / 255.f : 50.f / 255.f;
                CSurface::GL_DrawRect(box.x, box.y, box.w, box.h, GL_Color(fill, fill, fill, 0.5f));
                Outline(box, waiting || hover ? yellow : white);
                std::string key = KeyName(Key(action));
                for (char &c : key) c = (char)std::toupper((unsigned char)c);
                if (!Key(action)) key = "----";
                CSurface::GL_SetColor(blocked && !waiting ? red : white);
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
                if (!Blocked(action) || !KeyBox(action).Contains(g_mouseX, g_mouseY)) continue;
                const char *ftl = FtlControl(Key(action));
                note = KeyName(Key(action)) + " is FTL's \"" + G_->GetTextLibrary()->GetText(std::string("hotkey_") + (ftl ? ftl : "")) +
                       "\" while playing: this control does nothing until it has another key.";
                color = red;
            }
            if (note.empty()) note = "Click a box, then press its new key. Right click: no key. Red: FTL has that key.";
            CSurface::GL_SetColor(color);
            freetype::easy_print(12, 345.f, 625.f, Style::Fit(12, note, 1190.f - 345.f - 110.f));
            CSurface::GL_SetColor(white);
        }

        bool PageBox(const std::string &name, int &x, int &y, int &w, int &h)
        {
            if (!Usable()) return false;
            Style::Box box;
            if (name == "rewind") box = TabBox();
            for (int action = 0; action < ACTIONS && g_page; ++action)
            {
                if (name == DEFS[action].name) box = KeyBox(action);
            }
            if (box.w <= 0.f) return false;
            x = (int)box.x, y = (int)box.y, w = (int)box.w, h = (int)box.h;
            return true;
        }

        void LogPage()
        {
            if (!Usable()) return;
            const Style::Box tab = TabBox();
            Log("Controls: REWIND tab at %d,%d %dx%d, its page %s%s", (int)tab.x, (int)tab.y, (int)tab.w, (int)tab.h, g_page ? "shown" : "not shown",
                g_waiting == NONE ? "" : (std::string(", waiting for the key of ") + DEFS[g_waiting].name).c_str());
            for (int action = 0; action < ACTIONS; ++action)
            {
                const Style::Box box = KeyBox(action);
                Log("Controls: %s: key %d (%s)%s at %d,%d", DEFS[action].name, Key(action), KeyName(Key(action)).c_str(),
                    Blocked(action) ? ", blocked by FTL's control" : "", (int)box.x, (int)box.y);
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

    // Faster play: the speed keys (above: speed_up, speed_down, speed_hold, speed_toggle), while a run is played, one's
    // own or on from a demo after REWIND. The steps are 1x (normal), 2x, 4x, 8x, 16x and 32x: "speed up" and "speed
    // down" walk them; the last step above 1x is the chosen one (kept with the profile's settings: "speed <factor>"),
    // which "fast on, off" switches on and off and "fast while held" holds for as long as its key is down.
    // The speed is game time per real time (Tick::SetRate, as a watched demo's speeds are): more ticks a frame, each of
    // them the same tick. So a demo is the same at any speed and plays at normal speed; it says only that the keys were
    // used (Index::AddSpeed: a log line where they go on, META speedhack), never the factor.
    // Never while a demo is watched: its player has its own speeds, and these keys are others' there (Up, Down).
    namespace Speed
    {
        static const double FACTORS[] = {2.0, 4.0, 8.0, 16.0, 32.0};
        static const int STEPS = (int)(sizeof(FACTORS) / sizeof(FACTORS[0]));
        static bool g_on = false;            // switched on (the toggle, or walked up from 1x)
        static int g_held = 0;               // the hold key, while it is down (0: not)
        static int g_taken[8] = {};          // the keys whose key-down was taken here and that are still down
        static double g_set = 1.0;           // the rate set here (1: none)
        static bool g_noted = false;         // the demo has its line for this stretch of use
        static uint32_t g_notedTick = 0;

        // The chosen step (FACTORS' index).
        static int Chosen()
        {
            const int factor = std::atoi(Setting("speed").c_str());
            for (int i = 0; i < STEPS; ++i)
            {
                if ((int)FACTORS[i] == factor) return i;
            }
            return 0;
        }

        // A run being played: the player's own, or on from a demo after REWIND. Not a watched demo, nor the main menu
        // or the hangar.
        static bool Playing()
        {
            if (Input::GetMode() == Input::Mode::Play && !Input::TakenOver()) return false;
            CApp *app = G_->GetCApp();
            if (!app || !app->world || !app->gui) return false;
            // (A checkpoint shows the main menu for a tick, the run going on: a speed that is on stays on.)
            if (Recorder::Reloading() && Input::GetMode() != Input::Mode::Play) return g_on || g_held;
            return !app->menu.bOpen && app->world->bStartedGame;
        }

        // One of FTL's text fields has the keys (the console, a crew member's or the ship's name): Backspace is its.
        static bool Typing()
        {
            CommandGui *gui = G_->GetCApp()->gui;
            return gui && (gui->inputBox.bOpen || gui->shipScreens.bOpen);
        }

        double Factor() { return Playing() && !Player::RewindHeld() && (g_on || g_held) ? FACTORS[Chosen()] : 1.0; }

        bool Key(int key, bool down)
        {
            if (!down)
            {
                // (A key let go whose key-down was taken is taken too, wherever the game is by then: the run has
                // neither. The hold key's ends its hold.)
                if (key == g_held) g_held = 0;
                for (int &taken : g_taken)
                {
                    if (taken != key) continue;
                    taken = 0;
                    return true;
                }
                return false;
            }
            if (!Playing() || Typing()) return false;
            const int action = Controls::Find(Controls::PLAY, key);
            if (action != Controls::SPEED_UP && action != Controls::SPEED_DOWN && action != Controls::SPEED_HOLD && action != Controls::SPEED_TOGGLE)
            {
                return false;
            }
            for (int &taken : g_taken)
            {
                if (taken && taken != key) continue;
                taken = key;
                break;
            }
            if (action == Controls::SPEED_HOLD) g_held = key;
            else if (action == Controls::SPEED_TOGGLE) g_on = !g_on;
            else
            {
                // (The steps, 0: 1x.)
                const int now = g_on || g_held ? Chosen() + 1 : 0;
                int step = now + (action == Controls::SPEED_UP ? 1 : -1);
                step = std::max(g_held ? 1 : 0, std::min(STEPS, step));
                if (step == 0) g_on = false;
                else
                {
                    if (step - 1 != Chosen()) SetSetting("speed", std::to_string((int)FACTORS[step - 1]));
                    if (!g_held) g_on = true;
                }
            }
            Log("Speed: %s: %dx (chosen %dx, %s)", Controls::Name(action), (int)Factor(), (int)FACTORS[Chosen()],
                g_held ? "held" : g_on ? "on" : "off");
            return true;
        }

        void LostFocus()
        {
            g_held = 0;
            for (int &taken : g_taken) taken = 0;
        }

        void Frame()
        {
            const bool playing = Playing();
            if (!playing) g_on = false, g_held = 0;
            // (REWIND's question holds the game: the rate is the demo player's alone, or the game would run on behind
            // the question and its answer never come about. The hold key ends there: the question's window takes its
            // release. A speed switched on goes on after PLAY ON.)
            if (Player::RewindHeld())
            {
                if (g_set > 1.0) Log("Speed: held by REWIND's question at tick %u", Input::RunTick());
                g_held = 0;
                g_set = 1.0;
                return;
            }
            const double want = Factor();
            if (want > 1.0)
            {
                // (Each frame: the rate is the demo player's too, which sets it as its own play goes.)
                Tick::SetRate(want);
                // The demo's line, once for a stretch of use (not one for every tap of the hold key: a minute apart).
                const uint32_t tick = Input::RunTick();
                if (g_set == 1.0 && (!g_noted || tick < g_notedTick || tick - g_notedTick >= 3600))
                {
                    Index::AddSpeed();
                    g_noted = true;
                    g_notedTick = tick;
                }
            }
            else if (g_set > 1.0 && (playing || Input::GetMode() != Input::Mode::Play))
            {
                Tick::SetRate(1.0);   // (not a watched demo's rate: its player's)
            }
            if (want != g_set) Log("Speed: %dx from tick %u", (int)want, Input::RunTick());
            g_set = want;
        }

        void Render()
        {
            const double factor = Factor();
            if (factor <= 1.0) return;
            const std::string text = "SPEED " + std::to_string((int)factor) + "x";
            const float w = (float)freetype::easy_measureWidth(12, text) + 14.f;
            Style::Label(1280.f - w - 6.f, 4.f, 22.f, text, 12, GL_Color(1.f, 0.84f, 0.3f, 1.f));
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
