#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>

// The way in from FTL's title screen, and the demo browser.
//
// FTL's main menu gets DEMOS and PROFILES among its own buttons, after STATS: DEMOS opens the browser (F9 still plays
// the newest demo at once), PROFILES the profile manager (RewindProfiles.cpp). The browser lists the profile's demos (Library::List), a row each;
// FROM (a list that drops down: all of them, the external folder's, this profile's, then the other profiles') picks
// where they come from: the external folder holds demos from elsewhere (subfolders too); when the list mixes places,
// the profile (or the external folder) is a column. The columns: the date, the play time (from the briefing's Continue, all of it as it was played, pauses too: a complete
// won run's is its speedrun time), the demo's length (its demo time: where the game stood still, cut short), the
// player, the comment's start, the ship, the score, the result, the status (all of the run, part of it, or a run that
// goes on), the sector reached, and whether the player paused; on request also the difficulty and the run's seed (a
// handpicked one marked). A click on a column's head sorts by it (again: the
// other way round); the search field finds a text in one column or in all of them (the whole comment, the demo's
// notes and the file's name too); a click on a row picks it, WATCH (or a second click on it, or Enter) watches it. Nothing here changes a
// demo: a finished demo is final (its player and comment come from the end of its run). A demo that can't be
// watched here is greyed, and says why when picked. Its second tab, FRAGMENTS (Tab switches), lists the fragments kept
// from REWIND plays (in their own folder), with their own columns: when kept, the name and comment given at
// RETURN, the demo they branched from and where, how long the player played on. Its third, CLIPS, the clips kept
// (CLIP: a stretch of a demo's own play; the same folder, META clip 1), as the site lists them apart too: their
// title, the demo and where, how long.
namespace Rewind
{
    namespace Menu
    {
        // FTL's column of buttons, top to bottom, with Rewind's among them: CONTINUE, NEW GAME, TUTORIAL, STATS, DEMOS,
        // PROFILES, OPTIONS, CREDITS, QUIT. FTL's keep their images, closer together: QUIT stays where FTL puts it (y 623), the
        // top stays clear of the logo (y 259).
        //
        // FTL's buttons are pictures of their words, not text: img/main_menus/<word>_on.png, and _select2.png (yellow)
        // under the mouse, 62 high, the letters' rim in rows 15 to 46, 2 columns between letters, a glow 7 wide
        // around the word. Rewind's words are cut from those pictures, letter by letter, so they look exactly like
        // FTL's; German's CONTINUE (FORTFAHREN) has the F. ResourceControl::LoadImage takes the English pictures in
        // any language (GetImageId would take the language's own, other words). Pictures that aren't FTL's (a mod's)
        // leave Rewind's words in font 63, as like FTL's as it goes.
        static const int BOTTOM = 623, TOP = 259, RIGHT = 1200;
        static const char *const ITEMS[] = {"DEMOS", "PROFILES"};
        static const int ITEM_COUNT = 2, AFTER_STATS = 4;   // (Rewind's come after FTL's fourth, STATS)
        static const float SCALE = 1.25f;                   // font 63 as large as FTL's letters
        static Style::Box g_items[ITEM_COUNT];
        static float g_right = (float)RIGHT;                // where FTL's words end (their glow)

        enum { NEW_GAME, CONTINUE, TUTORIAL, STATS, OPTIONS, CREDITS, FORTFAHREN, PICTURES };
        static const struct { const char *path; int width; } PICTURE[PICTURES] = {
            {"img/main_menus/start", 244}, {"img/main_menus/continue", 220}, {"img/main_menus/tutorial", 224},
            {"img/main_menus/stats", 146}, {"img/main_menus/options", 190}, {"img/main_menus/credits", 186},
            {"img/loc-de/main_menus/continue", 288}};
        static const struct { char c; int picture, x0, x1; } LETTERS[] = {   // (the rim's columns, x0 to x1)
            {'D', CREDITS, 85, 112}, {'E', NEW_GAME, 33, 56}, {'F', FORTFAHREN, 7, 30}, {'I', CONTINUE, 119, 130},
            {'L', TUTORIAL, 197, 216}, {'M', NEW_GAME, 175, 210}, {'O', CONTINUE, 33, 60}, {'P', OPTIONS, 37, 60},
            {'R', CREDITS, 33, 56}, {'S', STATS, 119, 138}};
        static const int PICTURE_H = 62, GLOW = 7;
        static GL_Texture *g_pictures[PICTURES][2];   // (as shown, under the mouse)
        static bool g_letters = false;

        static int LetterOf(char c)
        {
            for (int i = 0; i < (int)(sizeof(LETTERS) / sizeof(LETTERS[0])); ++i)
            {
                if (LETTERS[i].c == c) return i;
            }
            return -1;
        }

        // A word's width in FTL's letters: the glow at both ends, each letter with one of the columns between letters
        // at each side.
        static float WordWidth(const char *word)
        {
            int width = 2 * (GLOW - 1);
            for (const char *c = word; *c; ++c) width += LETTERS[LetterOf(*c)].x1 - LETTERS[LetterOf(*c)].x0 + 3;
            return (float)width;
        }

        static void LoadLetters()
        {
            static bool loaded = false;
            if (loaded) return;
            loaded = true;
            g_letters = true;
            for (int p = 0; p < PICTURES; ++p)
            {
                for (int look = 0; look < 2; ++look)
                {
                    GL_Texture *t = G_->GetResources()->LoadImage(std::string(PICTURE[p].path) + (look ? "_select2.png" : "_on.png"));
                    g_pictures[p][look] = t;
                    if (!t || t->width_ != PICTURE[p].width || t->height_ != PICTURE_H) g_letters = false;
                }
            }
            for (const char *item : ITEMS)
            {
                for (const char *c = item; *c; ++c)
                {
                    if (LetterOf(*c) < 0) g_letters = false;
                }
            }
            Log("Menu: %s", g_letters ? "Rewind's items in FTL's letters" : "FTL's menu pictures aren't FTL's own: Rewind's items in font 63");
        }

        static void DrawWord(const char *word, float x, float y, bool hover)
        {
            auto piece = [&](int p, int from, int to) {   // the picture's columns from to to
                GL_Texture *t = g_pictures[p][hover ? 1 : 0];
                float w = (float)(to - from + 1);
                CSurface::GL_BlitImagePartial(t, x, y, w, (float)PICTURE_H, from / (float)t->width_, (to + 1) / (float)t->width_,
                                              0.f, 1.f, 1.f, GL_Color(1.f, 1.f, 1.f, 1.f), false);
                x += w;
            };
            piece(NEW_GAME, 0, GLOW - 2);   // (the glow left of N: a letter's stem, as D's and P's)
            for (const char *c = word; *c; ++c)
            {
                int i = LetterOf(*c);
                piece(LETTERS[i].picture, LETTERS[i].x0 - 1, LETTERS[i].x1 + 1);
            }
            piece(STATS, PICTURE[STATS].width - GLOW + 1, PICTURE[STATS].width - 1);   // (right of S)
        }

        // FTL's menu shows its title screen: not the hangar, the options, the stats, the credits, the changelog or
        // the warning of New Game over a run in progress; and no demo is being watched. (The warning shows while
        // bSelectSave: FTL's Escape clears that alone and leaves the warning's window "open", issue #30, so
        // confirmNewGame.bOpen says nothing.)
        static bool OnTitle()
        {
            CApp *app = G_->GetCApp();
            if (!app || !app->menu.bOpen || Player::Watching()) return false;
            MainMenu &m = app->menu;
            return !m.shipBuilder.bOpen && !m.bScoreScreen && !m.bCreditScreen && !m.optionScreen.bOpen && !m.changelog.bOpen &&
                   !m.bSelectSave;
        }

        static int Slot(int i)
        {
            const int count = 7 + ITEM_COUNT, step = (BOTTOM - TOP) / (count - 1);
            return BOTTOM - (count - 1 - i) * step;
        }

        void Place(MainMenu &menu)
        {
            Button *buttons[] = {&menu.continueButton, &menu.startButton, &menu.helpButton, &menu.statButton,
                                 &menu.optionsButton, &menu.creditsButton, &menu.quitButton};
            const int step = Slot(1) - Slot(0);
            for (int i = 0; i < 7; ++i)
            {
                Button *b = buttons[i];
                int slot = i < AFTER_STATS ? i : i + ITEM_COUNT;
                b->SetLocation(Point(b->position.x, Slot(slot)));
                b->hitbox.h = std::min(b->hitbox.h, step);   // (the slots are closer than FTL's)
            }
            LoadLetters();
            // (Hit boxes as FTL's buttons have them: STATS's, from where its picture is.)
            const Button &stats = menu.statButton;
            g_right = (float)(stats.position.x + stats.imageSize.x);
            for (int k = 0; k < ITEM_COUNT; ++k)
            {
                if (g_letters)
                {
                    float w = WordWidth(ITEMS[k]);
                    g_items[k] = Style::Box(g_right - w + (stats.hitbox.x - stats.position.x), (float)(Slot(AFTER_STATS + k) + stats.hitbox.y - stats.position.y),
                                            w + (stats.hitbox.w - stats.imageSize.x), (float)std::min(stats.hitbox.h, step));
                    continue;
                }
                float w = (float)freetype::easy_measureWidth(63, ITEMS[k]) * SCALE + 24.f;
                g_items[k] = Style::Box(RIGHT - w, (float)Slot(AFTER_STATS + k) + 2.f, w, (float)step);
            }
        }

        // Rewind's items are drawn with FTL's own menu buttons, right after STATS (the hook on Button::OnRender, below):
        // where FTL draws its buttons behind one of its windows (the options, the warning of New Game), Rewind's are
        // behind it too, as they are part of the same menu. (Before 0.71 they were drawn over the whole menu, so only
        // on the title screen itself: behind a window the menu showed without them.) They take the pointer and a
        // click on the title screen only (OnTitle).
        static bool g_inRender = false, g_drawn = false;

        static void Draw()
        {
            const bool title = OnTitle();
            for (int k = 0; k < ITEM_COUNT; ++k)
            {
                const Style::Box &box = g_items[k];
                bool hover = title && Windows::Hover(box) && !Windows::IsOpen();
                if (g_letters)
                {
                    DrawWord(ITEMS[k], g_right - WordWidth(ITEMS[k]), (float)Slot(AFTER_STATS + k), hover);
                    continue;
                }
                float w = (float)freetype::easy_measureWidth(63, ITEMS[k]) * SCALE;
                float x = RIGHT - 8.f - w, y = box.y + 12.f;
                // As FTL's images: a soft glow, the letters' inside pale, their rim bright (font 63 draws the rim).
                GL_Color rim = hover ? GL_Color(1.f, 0.85f, 0.3f, 1.f) : GL_Color(1.f, 1.f, 1.f, 1.f);
                GL_Color inside = hover ? GL_Color(0.85f, 0.7f, 0.3f, 1.f) : GL_Color(0.68f, 0.69f, 0.72f, 1.f);
                CSurface::GL_PushMatrix();
                CSurface::GL_Translate(x, y, 0.f);
                CSurface::GL_Scale(SCALE, SCALE, 1.f);
                CSurface::GL_SetColor(GL_Color(rim.r, rim.g, rim.b, 0.07f));
                for (int dx = -3; dx <= 3; ++dx)
                {
                    for (int dy = -3; dy <= 3; ++dy)
                    {
                        if (dx * dx + dy * dy <= 9 && (dx || dy)) freetype::easy_print(63, dx * 0.8f, dy * 0.8f, ITEMS[k]);
                    }
                }
                CSurface::GL_SetColor(inside);
                for (float d : {0.8f, -0.8f})
                {
                    freetype::easy_print(63, d, 0.f, ITEMS[k]);
                    freetype::easy_print(63, 0.f, d, ITEMS[k]);
                }
                CSurface::GL_SetColor(rim);
                freetype::easy_print(63, 0.f, 0.f, ITEMS[k]);
                CSurface::GL_PopMatrix();
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        void BeforeRender()
        {
            g_inRender = true;
            g_drawn = false;
        }

        // One of FTL's buttons was drawn: after the main menu's STATS, Rewind's items.
        void AfterButton(const Button *button)
        {
            if (!g_inRender || g_drawn) return;
            CApp *app = G_->GetCApp();
            if (!app || button != &app->menu.statButton || !app->menu.bOpen || Player::Watching()) return;
            g_drawn = true;
            Draw();
        }

        void Render()
        {
            g_inRender = false;
            if (!OnTitle()) return;
            Import::OfferOnce();   // (the first start: the player's FTL progress, when there is some)
            if (!g_drawn) Draw();  // (a menu whose STATS button FTL didn't draw: over it, as before)
        }

        bool Click(int x, int y)
        {
            if (Windows::IsOpen() || !OnTitle()) return false;
            if (g_items[0].Contains(x, y)) Browser::Open();
            else if (g_items[1].Contains(x, y)) Profiles::OpenManager();
            else return false;
            return true;
        }

    }

    namespace Browser
    {
        enum Column { DATE, PROFILE, TITLE, PLAY_TIME, DEMO, PLAYER, COMMENT, FROM, AT, PLAYED, SHIP_NAME, SHIP, SCORE, RESULT, STATUS,
                      SECTOR, PAUSED, DIFFICULTY, SEED, FILE_NAME, COLUMNS };
        // (As the site has them: a run's demos; fragments, a REWIND's play kept; clips, a stretch of a demo's own play.)
        enum Tab { DEMOS_TAB, FRAGMENTS_TAB, CLIPS_TAB, TABS };
        static const char *const TAB_TITLES[TABS] = {"DEMOS", "FRAGMENTS", "CLIPS"};
        static const char *const TAB_NAMES[TABS] = {"demos", "fragments", "clips"};   // (placed as "tab:<name>")
        static const int D = 1 << DEMOS_TAB, F = 1 << FRAGMENTS_TAB, C = 1 << CLIPS_TAB;
        struct ColumnInfo
        {
            const char *head, *name;
            float width;           // (the comment's: what the others leave)
            bool numeric, optional;
            int tabs;              // the tabs it is a column of
        };
        static const ColumnInfo INFO[COLUMNS] = {
            {"DATE", "date", 116.f, true, false, D | F | C},           {"PROFILE", "profile", 110.f, false, false, D | F | C},
            {"TITLE", "title", 150.f, false, false, F | C},
            {"PLAY TIME", "playtime", 80.f, true, false, D},           {"DEMO", "demo", 62.f, true, false, D},
            {"PLAYER", "player", 96.f, false, false, D | F | C},         {"COMMENT", "comment", 0.f, false, false, D | F | C},
            {"FROM", "from", 116.f, false, false, F | C},              {"AT", "at", 62.f, true, false, F | C},
            {"PLAYED", "played", 70.f, true, false, F | C},             {"SHIP NAME", "shipname", 110.f, false, false, D | F | C},
            {"SHIP", "ship", 92.f, false, false, D | F | C},           {"SCORE", "score", 66.f, true, false, D},
            {"RESULT", "result", 72.f, false, false, D},               {"STATUS", "status", 92.f, false, false, D},
            {"SECTOR", "sector", 62.f, true, false, D | F | C},        {"PAUSED", "paused", 64.f, false, false, D},
            {"DIFFICULTY", "difficulty", 72.f, true, true, D | F | C}, {"SEED", "seed", 128.f, true, true, D | F | C},
            {"FILE", "file", 220.f, false, true, D | F | C},
        };
        // A column's width as the mouse sets it (the line between two heads, dragged): no narrower, and the comment,
        // which takes what the others leave, keeps this much.
        static const float MIN_COLUMN = 30.f, MAX_COLUMN = 600.f, MIN_COMMENT = 40.f;
        static const float BX = 40.f, BY = 70.f, BW = 1200.f, BH = 600.f;
        static const float LX = BX + 30.f, LW = BW - 60.f, LIST_Y = BY + 104.f, ROW_H = 24.f;
        static const int ROWS = 16;
        static const int FONT = 10;

        static GL_Color Rgb(int r, int g, int b, float a = 1.f) { return GL_Color(r / 255.f, g / 255.f, b / 255.f, a); }

        static void Text(float x, float y, const std::string &text, const GL_Color &color)
        {
            CSurface::GL_SetColor(color);
            freetype::easy_print(FONT, x, y, text);
        }

        // The text cut to fit a width ("The Kestr..").
        static std::string Fit(const std::string &text, float width) { return Style::Fit(FONT, text, width); }

        // The line left of the buttons under the list, whole: on one line where that holds it, else on as many as
        // it needs (two or three), around the buttons' middle and not above `top`.
        static void Note(float x, float middle, float top, float width, const std::string &text, const GL_Color &color)
        {
            CSurface::GL_SetColor(color);
            if (width <= 0.f || (float)freetype::easy_measureWidth(FONT, text) <= width)
            {
                freetype::easy_print(FONT, x, middle - 5.f, text);
                return;
            }
            const float height = freetype::easy_measurePrintLines(FONT, 0.f, 0.f, (int)width, text).y;
            freetype::easy_printAutoNewlines(FONT, x, std::max(top, std::floor(middle - height / 2.f) - 1.f), (int)width, text);
        }

        static std::string Lower(std::string text)
        {
            for (char &c : text) c = (char)std::tolower((unsigned char)c);
            return text;
        }

        // ---- The cells

        // h:mm:ss, or m:ss.
        static std::string Duration(double ms)
        {
            if (ms < 0.0) return std::string();
            long long seconds = (long long)ms / 1000;
            char text[40];
            if (seconds >= 3600) std::snprintf(text, sizeof(text), "%lld:%02lld:%02lld", seconds / 3600, seconds / 60 % 60, seconds % 60);
            else std::snprintf(text, sizeof(text), "%lld:%02lld", seconds / 60, seconds % 60);
            return text;
        }

        // "2026-10-25T08:22:29Z" as seconds since 1970 (UTC), -1 if it isn't one.
        static double UtcSeconds(const std::string &iso)
        {
            int y, mo, d, h, mi, s;
            if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return -1.0;
            // Days from the civil date (Howard Hinnant's algorithm).
            y -= mo <= 2;
            long long era = (y >= 0 ? y : y - 399) / 400;
            long long yoe = y - era * 400;
            long long doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
            long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
            long long days = era * 146097 + doe - 719468;
            return (double)(days * 86400 + h * 3600 + mi * 60 + s);
        }

        static std::string LocalDate(double utc)
        {
            if (utc < 0.0) return "?";
            std::time_t t = (std::time_t)utc;
            std::tm *local = std::localtime(&t);
            if (!local) return "?";
            char text[32];
            std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", local);
            return text;
        }

        static std::string ShipTitle(const std::string &blueprint)
        {
            std::string type = Library::ShipType(blueprint);
            return type.empty() ? std::string("?") : type;
        }

        // How the run ended (META's result): won, lost, given up (a new run over it), left without a save to go on
        // with (the tutorial), or cut short (a crash ended its recording). Nothing while it goes on.
        static std::string ResultText(const std::string &result)
        {
            if (result == "victory") return "Won";
            if (result == "defeat") return "Lost";
            if (result == "abandoned") return "Given up";
            if (result == "left" || result == "closed") return "Left";
            if (result == "unfinished") return "Cut short";
            if (result == "split") return "Went on";
            if (result == "fragment") return "Rewind play";
            return std::string();
        }

        // How much of its run a demo holds: all of it, from the hangar to its end (Complete);
        // part of it (Partial: it begins with a save no demo waited for, a run begun before this demo, or a crash cut
        // it short); or a run that goes on (In progress: saved for Continue, the demo grows with it). Only a complete
        // won run's play time is a speedrun time.
        enum Status { COMPLETE, PARTIAL, IN_PROGRESS };
        static const char *const STATUS_TEXT[] = {"Complete", "Partial", "In progress"};

        static Status StatusOf(const Library::Summary &s)
        {
            std::string result = s.Meta("result");
            if (s.waiting || result == "partial" || result == "waiting") return IN_PROGRESS;
            if (s.Meta("begins") == "save" || result == "unfinished" || result == "fragment" || result == "split") return PARTIAL;
            return COMPLETE;
        }

        // A line on the picked demo's status, when it isn't complete.
        static std::string StatusNote(const Library::Summary &s)
        {
            if (s.Meta("result") == "fragment")
            {
                if (s.Meta("clip") == "1") return "A clip of the demo it comes from: watched, it begins where the clip does.";
                return "A REWIND play: the demo it branched from, from its checkpoint before, then the play. It counted for nothing.";
            }
            bool begun = s.Meta("begins") == "save";
            switch (StatusOf(s))
            {
            case IN_PROGRESS:
            {
                // (This profile's own: in its demos folder, with its mark. Another's, a friend's copied in or another
                // profile's, waits for a Continue elsewhere.)
                const std::string folder = Profiles::DemosFolder();
                const bool mine = s.waiting || (s.path.compare(0, folder.size(), folder) == 0 && s.Meta("continue_owner") == Profiles::Owner());
                if (!mine) return "In progress: a run saved for Continue in another profile or game; this demo holds it as far as it got.";
                return std::string("In progress: Continue in the main menu goes on with the run, and with this demo") +
                       (begun ? " (it begins with the save it was continued from)." : ".");
            }
            case PARTIAL:
                if (s.Meta("result") == "split")
                    return "Partial: the run went on in a demo of its own, after an update of FTL: Rewind (Continue there).";
                return begun ? "Partial: the run began before this demo, which begins with the save it was continued from."
                             : "Partial: the game stopped before the run's end (a crash).";
            default:
            {
                // (Another FTL build of the same rules made it: it plays alike here. Which one, for the record.)
                std::string game = s.Head("game"), ours = std::string("FTL ") + REWIND_FTL_VERSION + " ";
                if (game.compare(0, 8, "FTL 1.6.") == 0 && game.compare(0, ours.size(), ours) != 0)
                {
                    return "Recorded with " + game.substr(0, game.find(" (")) + ": it plays here as it was played.";
                }
                return std::string();
            }
            }
        }

        struct Row
        {
            Library::Summary s;
            std::string cells[COLUMNS];
            double keys[COLUMNS];          // the numeric columns' sort keys (-1: none)
            std::string all;               // every cell, the whole comment and the file's name, in lower case
        };

        static double Number(const std::string &text) { return text.empty() ? -1.0 : std::atof(text.c_str()); }

        // `place`: the profile's name, or the external folder's ("External", "External/<subfolder>").
        static Row MakeRow(const Library::Summary &s, const std::string &place)
        {
            Row r;
            r.s = s;
            for (double &key : r.keys) key = -1.0;
            r.cells[PROFILE] = place;
            r.cells[FILE_NAME] = s.file;
            double start = UtcSeconds(s.Meta("start"));
            r.cells[DATE] = LocalDate(start);
            r.keys[DATE] = start;
            // The play time: from the briefing's Continue (the timer's start) to the flagship's end (its stop) or the
            // demo's, every tick of it, paused or not: a won run's is its speedrun time, if the demo holds all of the run.
            double ticks = Number(s.Meta("ticks")), from = Number(s.Meta("timer_start")), to = Number(s.Meta("timer_stop"));
            if (from >= 0.0 && ticks >= from)
            {
                r.keys[PLAY_TIME] = ((to >= from ? to : ticks) - from) * 1000.0 / Tick::RATE;
                r.cells[PLAY_TIME] = Duration(r.keys[PLAY_TIME]);
            }
            double demo = Number(s.Meta("demo_ticks"));
            r.cells[DEMO] = demo < 0.0 ? std::string() : Duration(demo * 1000.0 / Tick::RATE);
            r.keys[DEMO] = demo;
            r.cells[PLAYER] = s.Meta("player");
            std::string comment = s.Meta("comment");
            r.cells[COMMENT] = comment.substr(0, comment.find('\n'));
            // (A run still going on, saved for Continue: a comment of its own until it ends and gets the player's.)
            if (r.cells[COMMENT].empty() && StatusOf(s) == IN_PROGRESS) r.cells[COMMENT] = "Current run..";
            r.cells[SHIP_NAME] = s.Meta("ship_name");
            r.cells[SHIP] = ShipTitle(s.Meta("ship"));
            r.cells[SCORE] = s.Meta("score");
            r.keys[SCORE] = Number(r.cells[SCORE]);
            r.cells[RESULT] = s.Meta("result") == "fragment" && s.Meta("clip") == "1" ? "Clip" : ResultText(s.Meta("result"));
            r.cells[STATUS] = STATUS_TEXT[StatusOf(s)];
            r.cells[SECTOR] = s.Meta("sector");
            r.keys[SECTOR] = Number(r.cells[SECTOR]);
            std::string paused = s.Meta("paused");
            r.cells[PAUSED] = paused == "1" ? "yes" : paused == "0" ? "no" : "";
            std::string difficulty = s.Meta("difficulty");
            r.cells[DIFFICULTY] = difficulty == "0" ? "Easy" : difficulty == "1" ? "Normal" : difficulty == "2" ? "Hard" : "";
            r.keys[DIFFICULTY] = Number(difficulty);
            std::string seed = s.Meta("run_seed");
            r.cells[SEED] = seed.empty() ? std::string() : seed + (s.Meta("run_seed_picked") == "1" ? " picked" : "");
            r.keys[SEED] = Number(seed);
            // A fragment's: its title (META name), the demo it branched from (a run's by its date, from its file's name),
            // the run's time there, and how long the player played on from there.
            r.cells[TITLE] = s.Meta("name");
            std::string of = s.Meta("fragment_of");
            int y, mo, d, h, mi, sec;
            char when[32];
            if (std::sscanf(of.c_str(), "%4d-%2d-%2d_%2d-%2d-%2d", &y, &mo, &d, &h, &mi, &sec) == 6 ||
                std::sscanf(of.c_str(), "run-%4d-%2d-%2d-%2d%2d%2d.dem", &y, &mo, &d, &h, &mi, &sec) == 6)   // (before 0.54's names)
            {
                std::snprintf(when, sizeof(when), "%04d-%02d-%02d %02d:%02d", y, mo, d, h, mi);
                r.cells[FROM] = when;
            }
            else r.cells[FROM] = of.size() > 4 && of.compare(of.size() - 4, 4, ".dem") == 0 ? of.substr(0, of.size() - 4) : of;
            double at = Number(s.Meta("fragment_time")), branch = Number(s.Meta("fragment_branch"));
            r.cells[AT] = at < 0.0 ? std::string() : Duration(at * 1000.0 / Tick::RATE);
            r.keys[AT] = at;
            if (branch >= 0.0 && ticks >= branch)
            {
                r.keys[PLAYED] = (ticks - branch) * 1000.0 / Tick::RATE;
                r.cells[PLAYED] = Duration(r.keys[PLAYED]);
            }
            for (int c = 0; c < COLUMNS; ++c) r.all += r.cells[c] + "\n";
            r.all = Lower(r.all + comment + "\n" + s.Meta("notes") + "\n" + s.file);
            return r;
        }

        // ---- The end of a run: the player's name and a comment

        // At the end of a run (victory or defeat), for the demo being recorded: into its META as the run goes on. The
        // demo is written when the run is left, and is final then: nothing changes a finished demo. The name entered
        // last comes back the next time (the profile's settings; a new profile's: another's). SAVE is Enter's choice,
        // marked yellow; SKIP (or Escape) asks first: the demo is kept either way, but without a name and a comment,
        // which can't be added later.
        struct RunOver : Windows::Window
        {
            std::string summary;               // what the run was, in a line
            Windows::TextEdit name, comment;
            Windows::Button skip, save;
            Windows::TextEdit *focus = nullptr;

            RunOver()
            {
                name.name = "name";
                name.max = 32;
                comment.name = "comment";
                comment.max = 1000;
                comment.multiline = true;
                skip.name = "skip";
                skip.label = "SKIP";
                save.name = "save";
                save.label = "SAVE";
                focus = &name;
            }

            std::string Name() const override { return "run over"; }
            Windows::TextEdit *Focus() override { return focus; }

            void Render() override
            {
                const float w = 640.f, h = 430.f, x = (1280.f - w) / 2.f, y = 150.f;
                Style::Dialog(x, y, w, h, "THE RUN'S DEMO");
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236);
                Text(x + 30.f, y + 28.f, Fit(summary, w - 60.f), light);
                Text(x + 30.f, y + 58.f, "PLAYER", soft);
                name.Render(x + 30.f, y + 74.f, 300.f, 34.f, focus == &name);
                Text(x + 30.f, y + 122.f, "COMMENT", soft);
                comment.Render(x + 30.f, y + 138.f, w - 60.f, 190.f, focus == &comment);
                Text(x + 30.f, y + h - 58.f, Fit("The demo is kept either way.", w - 60.f - 300.f), soft);
                Text(x + 30.f, y + h - 40.f, Fit("It can't be changed afterwards.", w - 60.f - 300.f), soft);
                skip.Render(x + w - 30.f - 140.f - 12.f - 120.f, y + h - 64.f, 120.f, 34.f);
                save.marked = !Windows::Hover(skip.box);
                save.Render(x + w - 30.f - 140.f, y + h - 64.f, 140.f, 34.f);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Save()
            {
                std::string player = name.Get(), text = comment.Get();
                Input::SetMeta("player", player);
                Input::SetMeta("comment", text);
                if (!player.empty()) SetSetting("player", player);
                std::string shown;
                for (char c : text) shown += c == '\n' ? std::string("\\n") : std::string(1, c);
                Log("Browser: the run's demo: player \"%s\", comment \"%s\"", player.c_str(), shown.c_str());
                Close();
            }

            void AskSkip()
            {
                Windows::ShowNotice("NO NAME, NO COMMENT", "The run's demo is kept, but without your name and a comment: they can't be "
                                    "added to it later.", {"BACK", "SKIP"}, [this](int choice) {
                                        if (choice != 1) return;
                                        Log("Browser: the run's demo: no player, no comment (skipped)");
                                        Close();
                                    });
            }

            void Click(int x, int y) override
            {
                if (name.box.Contains(x, y)) focus = &name;
                else if (comment.box.Contains(x, y)) focus = &comment;
                else if (save.Hit(x, y)) Save();
                else if (skip.Hit(x, y)) AskSkip();
            }

            void Key(int key) override
            {
                if (key == 27) AskSkip();
                else if (key == 9) focus = focus == &name ? &comment : &name;   // Tab
                else if (key == 13 || key == 271) Save();                        // (in the name: in the comment, a new line)
            }
        };

        void OpenRunOver(bool victory)
        {
            RunOver *d = new RunOver();
            WorldManager *world = G_->GetWorld();
            std::string ship = world && world->playerShip && world->playerShip->shipManager ? world->playerShip->shipManager->myBlueprint.blueprintName : "";
            CommandGui *gui = world ? world->commandGui : nullptr;
            d->summary = std::string(victory ? "Victory" : "Defeat") + ": " + ShipTitle(ship) +
                         (gui && gui->starMap ? ", sector " + std::to_string(gui->starMap->worldLevel + 1) : std::string()) +
                         ", score " + std::to_string(G_->GetScoreKeeper()->CalculateScore()) + ".";
            std::string player = Input::GetMeta("player");   // (a restart in the same demo: what was entered before)
            d->name.Set(player.empty() ? PlayerName() : player);
            d->comment.Set(Input::GetMeta("comment"));
            Windows::Open(d);
            Log("Browser: the run's demo asks for its player (\"%s\") and a comment", d->name.Get().c_str());
        }

        // A run given up (New Game over a run saved for Continue, or the pause menu's Hangar), over the new run's
        // hangar: its demo, finished as given up, is kept with the player's name and a comment (KEEP, Enter's choice,
        // marked yellow), or deleted (DELETE, asked first). Escape keeps it as it is.
        struct GivenUp : Windows::Window
        {
            std::string path, file, summary;
            Windows::TextEdit name, comment;
            Windows::Button remove, keep;
            Windows::TextEdit *focus = nullptr;

            GivenUp()
            {
                name.name = "name";
                name.max = 32;
                comment.name = "comment";
                comment.max = 1000;
                comment.multiline = true;
                remove.name = "delete";
                remove.label = "DELETE";
                keep.name = "keep";
                keep.label = "KEEP";
                focus = &name;
            }

            std::string Name() const override { return "run given up"; }
            Windows::TextEdit *Focus() override { return focus; }

            void Render() override
            {
                const float w = 640.f, h = 450.f, x = (1280.f - w) / 2.f, y = 140.f;
                Style::Dialog(x, y, w, h, "A RUN GIVEN UP");
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236);
                Text(x + 30.f, y + 28.f, Fit(summary, w - 60.f), light);
                Text(x + 30.f, y + 50.f, Fit("Keep its demo, with your name and a comment? DELETE throws it away.", w - 60.f), soft);
                Text(x + 30.f, y + 80.f, "PLAYER", soft);
                name.Render(x + 30.f, y + 96.f, 300.f, 34.f, focus == &name);
                Text(x + 30.f, y + 144.f, "COMMENT", soft);
                comment.Render(x + 30.f, y + 160.f, w - 60.f, 190.f, focus == &comment);
                Text(x + 30.f, y + h - 50.f, Fit("The demo can't be changed afterwards.", w - 60.f - 300.f), soft);
                remove.Render(x + w - 30.f - 140.f - 12.f - 120.f, y + h - 64.f, 120.f, 34.f);
                keep.marked = !Windows::Hover(remove.box);
                keep.Render(x + w - 30.f - 140.f, y + h - 64.f, 140.f, 34.f);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Keep()
            {
                std::string player = name.Get(), text = comment.Get();
                std::string written = Input::SetDemoMeta(path, {{"player", player}, {"comment", text}});
                if (!player.empty()) SetSetting("player", player);
                std::string shown;
                for (char c : text) shown += c == '\n' ? std::string("\\n") : std::string(1, c);
                Log("Browser: the given-up run's demo %s %s: player \"%s\", comment \"%s\"%s", file.c_str(), !written.empty() ? "kept" : "NOT changed",
                    player.c_str(), shown.c_str(), written.empty() || written == path ? "" : (", as " + written.substr(written.find_last_of("/\\") + 1)).c_str());
                Close();
            }

            void AskDelete()
            {
                Windows::ShowNotice("DELETE THE DEMO", "Delete the given-up run's demo? It goes for good: it can't be watched or "
                                    "uploaded afterwards.", {"BACK", "DELETE"}, [this](int choice) {
                                        if (choice == 1) Delete();
                                    });
            }

            void Delete()
            {
                bool deleted = std::remove(path.c_str()) == 0;
                Log("Browser: the given-up run's demo %s %s", file.c_str(), deleted ? "deleted" : "NOT deleted (it can't be removed)");
                Close();
            }

            void Click(int x, int y) override
            {
                if (name.box.Contains(x, y)) focus = &name;
                else if (comment.box.Contains(x, y)) focus = &comment;
                else if (keep.Hit(x, y)) Keep();
                else if (remove.Hit(x, y)) AskDelete();
            }

            void Key(int key) override
            {
                if (key == 27)
                {
                    Log("Browser: the given-up run's demo %s kept as it was", file.c_str());
                    Close();
                }
                else if (key == 9) focus = focus == &name ? &comment : &name;   // Tab
                else if (key == 13 || key == 271) Keep();                        // (in the name: in the comment, a new line)
            }
        };

        void OpenGivenUp(const std::string &demo)
        {
            std::vector<Demo::Chunk> chunks;
            std::string error;
            std::vector<std::pair<std::string, std::string>> meta;
            Demo::ReadStart(demo, chunks, error);
            for (const Demo::Chunk &chunk : chunks)
            {
                if (chunk.tag == "META") Demo::ParsePairs(chunk.data, meta);
            }
            auto get = [&](const char *key) {
                for (const auto &p : meta)
                {
                    if (p.first == key) return p.second;
                }
                return std::string();
            };
            GivenUp *d = new GivenUp();
            d->path = demo;
            d->file = demo.substr(demo.find_last_of("/\\") + 1);
            std::string sector = get("sector"), score = get("score");
            double ticks = std::atof(get("ticks").c_str()), from = get("timer_start").empty() ? -1.0 : std::atof(get("timer_start").c_str());
            d->summary = "Given up: " + ShipTitle(get("ship")) + (sector.empty() ? std::string() : ", sector " + sector) +
                         (score.empty() ? std::string() : ", score " + score) +
                         (from >= 0.0 && ticks >= from ? ", played " + Duration((ticks - from) * 1000.0 / Tick::RATE) : std::string()) + ".";
            std::string player = get("player");
            d->name.Set(player.empty() ? PlayerName() : player);
            d->comment.Set(get("comment"));
            Windows::Open(d);
            Log("Browser: the given-up run's demo %s asks whether to keep it, with its player (\"%s\") and a comment", d->file.c_str(),
                d->name.Get().c_str());
        }

        // ---- RETURN's KEEP and CLIP: the player's name, the fragment's title and a comment

        // Over the demo held at RETURN: the player's name (as a demo's: whoever played what is kept), a title for the
        // play since REWIND, and a comment, for the fragment kept (it is written once, then final, as a demo is). BACK
        // (Escape) goes back to RETURN's question. A clip's (CLIP's second click, the demo paused at the clip's end):
        // KEEP THE CLIP, with DISCARD too; BACK (Escape) goes back to watching, the clip going on.
        struct Fragment : Windows::Window
        {
            std::string summary;
            bool clip = false;
            Windows::TextEdit player, title, comment;
            Windows::Button discard, back, keep;
            Windows::TextEdit *focus = nullptr;
            // KEEP 1, DISCARD 2, BACK 0; the player's name, the title, the comment
            std::function<void(int, const std::string &, const std::string &, const std::string &)> done;

            Fragment()
            {
                player.name = "player";
                player.max = 32;
                title.name = "title";
                title.max = 48;
                comment.name = "comment";
                comment.max = 1000;
                comment.multiline = true;
                discard.name = "discard";
                discard.label = "DISCARD";
                back.name = "back";
                back.label = "BACK";
                keep.name = "keep";
                keep.label = "KEEP";
                focus = &title;   // (the player's name is filled in)
            }

            std::string Name() const override { return clip ? "keep clip" : "keep fragment"; }
            Windows::TextEdit *Focus() override { return focus; }

            void Render() override
            {
                const float w = 640.f, h = 430.f, x = (1280.f - w) / 2.f, y = 150.f;
                Style::Dialog(x, y, w, h, clip ? "KEEP THE CLIP" : "KEEP THE FRAGMENT");
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236);
                Text(x + 30.f, y + 28.f, Fit(summary, w - 60.f), light);
                Text(x + 30.f, y + 58.f, "PLAYER", soft);
                player.Render(x + 30.f, y + 74.f, 220.f, 34.f, focus == &player);
                Text(x + 270.f, y + 58.f, "TITLE", soft);
                title.Render(x + 270.f, y + 74.f, w - 300.f, 34.f, focus == &title);
                Text(x + 30.f, y + 122.f, "COMMENT", soft);
                comment.Render(x + 30.f, y + 138.f, w - 60.f, 190.f, focus == &comment);
                const float keepX = x + w - 30.f - 140.f, backX = keepX - 12.f - 120.f, discardX = backX - 12.f - 120.f;
                Text(x + 30.f, y + h - 50.f, Fit(clip ? "In DEMOS, under CLIPS." : "In DEMOS, under FRAGMENTS.",(clip ? discardX : backX) - x - 42.f), soft);
                if (clip) discard.Render(discardX, y + h - 64.f, 120.f, 34.f);
                else discard.box = Style::Box();
                back.Render(backX, y + h - 64.f, 120.f, 34.f);
                keep.Render(keepX, y + h - 64.f, 140.f, 34.f);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Finish(int choice)
            {
                std::string who = player.Get(), named = title.Get(), text = comment.Get();
                std::string shown;
                for (char c : text) shown += c == '\n' ? std::string("\\n") : std::string(1, c);
                const char *what = clip ? "clip" : "fragment";
                if (choice == 1)
                {
                    Log("Browser: the %s: player \"%s\", title \"%s\", comment \"%s\"", what, who.c_str(), named.c_str(), shown.c_str());
                    // (A fragment's player is the one who played on: the name comes back next time, as a demo's. A clip's
                    // may be another's, whose demo it is.)
                    if (!clip && !who.empty()) SetSetting("player", who);
                }
                else if (choice == 2) Log("Browser: the clip: discarded");
                else Log("Browser: the %s: %s", what, clip ? "back to watching, the clip goes on" : "back to RETURN");
                Close();
                if (done) done(choice, who, named, text);
            }

            void Click(int x, int y) override
            {
                if (player.box.Contains(x, y)) focus = &player;
                else if (title.box.Contains(x, y)) focus = &title;
                else if (comment.box.Contains(x, y)) focus = &comment;
                else if (keep.Hit(x, y)) Finish(1);
                else if (clip && discard.Hit(x, y)) Finish(2);
                else if (back.Hit(x, y)) Finish(0);
            }

            void Key(int key) override
            {
                if (key == 27) Finish(0);
                else if (key == 9) focus = focus == &player ? &title : focus == &title ? &comment : &player;   // Tab
                else if (key == 13 || key == 271) Finish(1);   // (in the name or title: in the comment, a new line)
            }
        };

        void OpenFragment(const std::string &summary, const std::string &player,
                          std::function<void(bool, const std::string &, const std::string &, const std::string &)> done)
        {
            Fragment *d = new Fragment();
            d->summary = summary;
            d->player.Set(player);
            d->done = [done](int choice, const std::string &who, const std::string &title, const std::string &text) {
                if (done) done(choice == 1, who, title, text);
            };
            Windows::Open(d);
            Log("Browser: the fragment asks for its player (\"%s\"), a title and a comment", player.c_str());
        }

        void OpenClip(const std::string &summary, const std::string &player,
                      std::function<void(int, const std::string &, const std::string &, const std::string &)> done)
        {
            Fragment *d = new Fragment();
            d->summary = summary;
            d->clip = true;
            d->player.Set(player);
            d->done = done;
            Windows::Open(d);
            Log("Browser: the clip asks for its player (\"%s\"), a title and a comment", player.c_str());
        }

        // ---- DETAILS: what a demo says of its run, from its own summary (META), as the site's demo page shows it: the
        // run's facts and counters, the sectors, the ship at the end, what came and went, the game file. What only the
        // site knows (the uploader, a tournament's line, other runs' means) isn't here.
        static std::vector<std::string> Parts(const std::string &text, char by)
        {
            std::vector<std::string> parts;
            if (text.empty()) return parts;
            for (size_t at = 0;;)
            {
                const size_t end = text.find(by, at);
                parts.push_back(text.substr(at, end == std::string::npos ? end : end - at));
                if (end == std::string::npos) break;
                at = end + 1;
            }
            return parts;
        }

        static std::string Capital(std::string text)
        {
            if (!text.empty()) text[0] = (char)std::toupper((unsigned char)text[0]);
            return text;
        }

        // A sector type's name as the game's data has it ("CIVILIAN_SECTOR": "Civilian Sector"): the first name of its
        // description in data/sector_data.xml, a text's id or the name itself. (The event generator knows the sectors
        // only during a run.) Read once, into a buffer of its own: lines of type, tab, `i` or `l`, id or name.
        static char g_sectorNames[16384] = "";
        static bool g_sectorNamesRead = false;
        static void ReadSectorNames()
        {
            if (g_sectorNamesRead) return;
            g_sectorNamesRead = true;
            size_t size = 0;
            const char *data = G_->GetResources()->LoadFromResourceFile("data/sector_data.xml", size, nullptr);
            if (!data || size == 0 || size > (1u << 22)) return;
            const std::string xml(data, size);
            std::string lines;
            auto attribute = [&xml](size_t from, size_t to, const char *name) {
                const std::string key = std::string(" ") + name + "=\"";
                const size_t at = xml.find(key, from);
                if (at == std::string::npos || at >= to) return std::string();
                const size_t end = xml.find('"', at + key.size());
                return end == std::string::npos || end > to ? std::string() : xml.substr(at + key.size(), end - at - key.size());
            };
            for (size_t at = xml.find("<sectorDescription "); at != std::string::npos; at = xml.find("<sectorDescription ", at + 1))
            {
                const size_t head = xml.find('>', at), close = xml.find("</sectorDescription>", at);
                if (head == std::string::npos || close == std::string::npos || head > close) break;
                const std::string type = attribute(at, head, "name");
                size_t name = xml.find("<name", head);   // (not <nameList>)
                while (name != std::string::npos && name < close && xml[name + 5] != ' ' && xml[name + 5] != '>' && xml[name + 5] != '/')
                    name = xml.find("<name", name + 1);
                if (type.empty() || name == std::string::npos || name > close) continue;
                const size_t nameEnd = xml.find('>', name);
                if (nameEnd == std::string::npos || nameEnd > close) continue;
                std::string id = attribute(name, nameEnd, "id"), literal;
                if (id.empty() && xml[nameEnd - 1] != '/')
                {
                    const size_t textEnd = xml.find('<', nameEnd);
                    if (textEnd != std::string::npos && textEnd <= close) literal = xml.substr(nameEnd + 1, textEnd - nameEnd - 1);
                }
                if (id.empty() && literal.empty()) continue;
                const std::string line = type + "\t" + (id.empty() ? "l" + literal : "i" + id) + "\n";
                if (line.find('\t') != type.size() || line.find('\t', type.size() + 1) != std::string::npos || line.find('\n') != line.size() - 1 ||
                    lines.size() + line.size() >= sizeof(g_sectorNames))
                    continue;
                lines += line;
            }
            std::snprintf(g_sectorNames, sizeof(g_sectorNames), "%s", lines.c_str());
        }

        static std::string SectorTitle(const std::string &type)
        {
            ReadSectorNames();
            // (The type is a demo's text: one that isn't a single word names no sector.)
            if (type.empty() || type.find_first_of("\t\r\n") != std::string::npos) return type;
            const std::string key = type + "\t";
            for (const char *line = g_sectorNames; *line;)
            {
                const char *end = std::strchr(line, '\n');
                if (!end) break;
                if (std::strncmp(line, key.c_str(), key.size()) == 0 && line + key.size() + 1 <= end)
                {
                    const std::string value(line + key.size() + 1, end);
                    if (line[key.size()] == 'l') return value;
                    TextLibrary *texts = G_->GetTextLibrary();
                    const std::string name = texts ? texts->GetText(value, texts->currentLanguage) : std::string();
                    return name.empty() ? type : name;
                }
                line = end + 1;
            }
            return type;
        }

        struct Details : Windows::Window
        {
            enum Page { RUN, SECTORS, SHIP_PAGE, ITEMS, PAGES };
            typedef std::vector<std::pair<std::string, std::string>> Rows;
            struct Line
            {
                std::string sector, kind, type, what, supply;
                int amount = 0, scrap = 0;
                int tone = 0;            // 1: it came, -1: it went
            };
            static const int SECTOR_COLUMNS = 13;
            const std::string file;
            Rows run, demo, counters, ship;
            std::vector<std::vector<std::string>> sectors;   // a row each, its cells
            std::string upgrades, dives;
            std::vector<Line> lines;
            int page = RUN;
            Style::Box tabs[PAGES];
            Windows::List list;
            Windows::Button close;

            static void Add(Rows &rows, const std::string &label, const std::string &value)
            {
                if (!value.empty()) rows.emplace_back(label, value);
            }

            // Blueprints' names as the game shows them, in a line.
            static std::string Titles(const std::string &names, const char *type)
            {
                std::string all;
                for (const std::string &name : Parts(names, ',')) all += (all.empty() ? "" : ", ") + Player::ItemTitle(std::string(type) + name);
                return all;
            }

            explicit Details(const Row &r) : file(r.s.file)
            {
                const Library::Summary &s = r.s;
                auto meta = [&s](const char *key) { return s.Meta(key); };
                auto number = [&s](const char *key) { return std::atoi(s.Meta(key).c_str()); };
                const bool fragment = meta("result") == "fragment", clip = fragment && meta("clip") == "1", summary = meta("summary") == "1";

                // The run.
                if (fragment)
                {
                    Add(run, "Title", r.cells[TITLE]);
                    Add(run, "From the demo", r.cells[FROM]);
                    Add(run, clip ? "Clip from" : "Taken over at", r.cells[AT]);
                }
                Add(run, "Name", r.cells[PLAYER]);
                std::string shipText = r.cells[SHIP] == "?" ? std::string() : r.cells[SHIP];
                if (!meta("ship_name").empty()) shipText += std::string(shipText.empty() ? "" : ", ") + "\"" + meta("ship_name") + "\"";
                Add(run, "Ship", shipText);
                Add(run, "Difficulty", r.cells[DIFFICULTY]);
                Add(run, "Advanced Edition", meta("advanced_edition") == "1" ? "on" : meta("advanced_edition") == "0" ? "off" : "");
                Add(run, "Result", r.cells[RESULT]);
                Add(run, "Demo", r.cells[STATUS]);
                Add(run, "Sector reached", meta("sector"));
                Add(run, "Score", meta("score"));
                Add(run, "Play time", r.cells[PLAY_TIME]);
                Add(run, "Demo length", r.cells[DEMO]);
                Add(run, "Paused", meta("paused") == "1" ? "yes" + (meta("pauses").empty() ? std::string() : " (" + meta("pauses") + (meta("pauses") == "1" ? " time)" : " times)"))
                                   : meta("paused") == "0" ? "no" : "");
                Add(run, "Sessions", meta("sessions"));
                Add(run, "Seed", r.cells[SEED]);
                const double from = UtcSeconds(meta("start")), to = UtcSeconds(meta("end"));
                if (from >= 0.0) Add(run, "Played", LocalDate(from) + (to >= 0.0 ? " to " + LocalDate(to) : std::string()));
                Add(run, "Speed keys", meta("speedhack") == "1" ? "used" : "");
                if (meta("result") == "defeat" && summary)
                {
                    const std::string death = meta("death");
                    Add(run, "Lost", death == "hull" ? "the ship was destroyed" : death == "crew" ? "the crew was lost"
                                     : meta("sector") == "8" ? "the flagship reached the base" : "");
                }
                if (number("flagship_phase") > 0) Add(run, "Flagship", "fought to phase " + meta("flagship_phase"));
                Add(run, meta("cycle_code").size() > 16 ? "Tournament run code" : "Cycle run code", meta("cycle_code"));
                Add(run, "Comment", r.cells[COMMENT] == "Current run.." ? std::string() : r.cells[COMMENT]);

                // The demo: its file, what made it, the game file it was recorded with.
                Add(demo, "File", s.file);
                char size[40];
                std::snprintf(size, sizeof(size), "%.1f KiB", (double)s.size / 1024.0);
                Add(demo, "Size", size);
                Add(demo, "FTL: Rewind", s.Head("rewind") + (s.Head("build").empty() ? std::string() : " (" + s.Head("build") + ")"));
                Add(demo, "Game", s.Head("game"));
                Add(demo, "Platform", s.Head("platform"));
                const std::string data = s.Head("data");
                Add(demo, "Game file", meta("game_file").empty() ? "the game's own ftl.dat" : meta("game_file"));
                // (The rules' fingerprint decides where the demo plays and whether the site takes it; a game file of the
                // same rules, with other pictures or sounds, has another checksum only.)
                Add(demo, "Rules", data.empty() || data == "vanilla" ? "FTL's own (vanilla)"
                                   : "modded, fingerprint " + (data.compare(0, 8, "content-") == 0 ? data.substr(8) : data));
                Add(demo, "File checksum", meta("game_file_sha"));
                Add(demo, "Mods", meta("game_mods"));

                if (summary)
                {
                    static const char *const COUNTERS[][2] = {
                        {"ships_defeated", "Ships defeated"}, {"beacons_explored", "Beacons explored"}, {"scrap_collected", "Scrap collected"},
                        {"crew_hired", "Crew hired"},         {"jumps", "Jumps"},                       {"fights", "Fights"},
                        {"stores", "Stores"},                 {"events", "Events"},                     {"choices", "Choices"},
                        {"scrap_spent", "Scrap spent"},       {"scrap_sold", "Scrap from sales"},       {"crew_gained", "Crew gained"},
                        {"crew_lost", "Crew lost"},           {"dives", "Dives"},                       {"kills_hull", "Ships destroyed"},
                        {"kills_crew", "Crews killed"}};
                    for (const auto &c : COUNTERS) Add(counters, c[1], meta(c[0]));
                    static const char *const SUMS[][2] = {{"sector_damage", "Hull lost"}, {"sector_repaired", "Hull repaired"}};
                    for (const auto &sum : SUMS)
                    {
                        const std::vector<std::string> each = Parts(meta(sum[0]), ',');
                        int total = 0;
                        for (const std::string &n : each) total += std::atoi(n.c_str());
                        if (!each.empty()) Add(counters, sum[1], std::to_string(total));
                    }
                    if (number("dives") > 0)
                    {
                        dives = "Dives into the rebels' beacons: " + meta("dives_won") + " won, " + meta("dives_fled") + " fled, " + meta("dives_lost") + " lost" +
                                (number("dive_streak") > 1 ? "; at most " + meta("dive_streak") + " in a row" : std::string()) + ".";
                    }
                }

                // The sectors: a row each.
                const std::vector<std::string> at = Parts(meta("sector_ticks"), ',');
                if (summary && !at.empty())
                {
                    auto column = [&s](const char *key) { return Parts(s.Meta(key), ','); };
                    auto cell = [](const std::vector<std::string> &of, size_t i) { return i < of.size() ? of[i] : std::string(); };
                    const std::vector<std::string> types = column("sector_types"), scrap = column("sector_scrap"), sold = column("sector_sold"),
                                                   jumps = column("sector_jumps"), fights = column("sector_fights"), dived = column("sector_dives"),
                                                   hull = column("sector_hull"), damage = column("sector_damage"), repaired = column("sector_repaired");
                    std::vector<int> spent(at.size(), 0);
                    bool anySpent = false;
                    for (const char *key : {"sector_spent_upgrades", "sector_spent_reactor", "sector_spent_systems", "sector_spent_equipment",
                                            "sector_spent_crew", "sector_spent_supplies", "sector_spent_repair", "sector_spent_events"})
                    {
                        const std::vector<std::string> each = column(key);
                        anySpent = anySpent || !each.empty();
                        for (size_t i = 0; i < each.size() && i < spent.size(); ++i) spent[i] += std::atoi(each[i].c_str());
                    }
                    // (A demo that begins with a continued session has its sectors from the one it began in.)
                    const int reached = number("sector"), first = reached >= (int)at.size() ? reached - (int)at.size() + 1 : 1;
                    const double end = r.keys[PLAY_TIME] >= 0.0 ? r.keys[PLAY_TIME] * Tick::RATE / 1000.0 : -1.0;
                    for (size_t i = 0; i < at.size(); ++i)
                    {
                        const double began = std::atof(at[i].c_str()), ended = i + 1 < at.size() ? std::atof(at[i + 1].c_str()) : end;
                        sectors.push_back({std::to_string(first + (int)i), cell(types, i).empty() ? std::string() : SectorTitle(cell(types, i)),
                                           Duration(began * 1000.0 / Tick::RATE), ended >= began ? Duration((ended - began) * 1000.0 / Tick::RATE) : std::string(),
                                           cell(scrap, i), anySpent ? std::to_string(spent[i]) : std::string(), cell(sold, i), cell(jumps, i),
                                           cell(fights, i), cell(dived, i), cell(hull, i), cell(damage, i), cell(repaired, i)});
                    }
                }

                // The ship at the end, and the highest level each system was upgraded to (the highest first).
                if (summary && !meta("hull").empty())
                {
                    Add(ship, "Hull", meta("hull") + " / " + meta("hull_max"));
                    Add(ship, "Supplies", meta("scrap") + " scrap, " + meta("fuel") + " fuel, " + meta("missiles") + " missiles, " + meta("drone_parts") + " drone parts");
                    Add(ship, "Reactor", meta("reactor"));
                    std::string systems;
                    for (const std::string &system : Parts(meta("systems"), ','))
                    {
                        const size_t is = system.find('=');
                        systems += (systems.empty() ? "" : ", ") + Capital(Player::ItemTitle("system " + system.substr(0, is))) +
                                   (is == std::string::npos ? std::string() : " " + system.substr(is + 1));
                    }
                    Add(ship, "Systems", systems);
                    Add(ship, "Weapons", meta("weapons").empty() ? "none" : Titles(meta("weapons"), "weapon "));
                    Add(ship, "Drones", meta("drones").empty() ? "none" : Titles(meta("drones"), "drone "));
                    Add(ship, "Augments", meta("augments").empty() ? "none" : Titles(meta("augments"), "augment "));
                    Add(ship, "Cargo", Titles(meta("cargo"), ""));
                    std::vector<std::pair<std::string, int>> species;
                    for (const std::string &member : Parts(meta("crew"), ','))
                    {
                        auto found = std::find_if(species.begin(), species.end(), [&member](const std::pair<std::string, int> &p) { return p.first == member; });
                        if (found == species.end()) species.emplace_back(member, 1);
                        else ++found->second;
                    }
                    std::string crew;
                    for (const auto &p : species)
                    {
                        crew += (crew.empty() ? "" : ", ") + (p.second > 1 ? std::to_string(p.second) + " x " : std::string()) + Player::ItemTitle("crew " + p.first);
                    }
                    Add(ship, "Crew", crew.empty() ? "none" : crew);
                    Add(ship, "Held during the run", Titles(meta("equipment"), ""));
                }
                if (summary)
                {
                    std::vector<std::pair<std::string, int>> levels;
                    for (const std::string &u : Parts(meta("upgrades"), ','))
                    {
                        const size_t is = u.find('=');
                        if (is != std::string::npos) levels.emplace_back(u.substr(0, is), std::atoi(u.c_str() + is + 1));
                    }
                    std::stable_sort(levels.begin(), levels.end(), [](const std::pair<std::string, int> &a, const std::pair<std::string, int> &b) { return a.second > b.second; });
                    for (const auto &u : levels)
                    {
                        upgrades += (upgrades.empty() ? "" : ", ") + Capital(Player::ItemTitle("system " + u.first)) + " to " + std::to_string(u.second);
                    }
                }

                // What came and went: "<sector> <kind> <scrap> <name>" a line; supplies bought one after another added up.
                for (const std::string &item : Parts(summary ? meta("items") : std::string(), '\n'))
                {
                    const size_t a = item.find(' '), b = a == std::string::npos ? a : item.find(' ', a + 1), c = b == std::string::npos ? b : item.find(' ', b + 1);
                    if (c == std::string::npos) continue;
                    Line line;
                    line.sector = item.substr(0, a);
                    line.kind = item.substr(a + 1, b - a - 1);
                    line.scrap = std::abs(std::atoi(item.c_str() + b + 1));
                    const std::string name = item.substr(c + 1);
                    line.tone = line.kind == "bought" || line.kind == "gained" || line.kind == "cloned" ? 1
                              : line.kind == "lost" || line.kind == "died" || line.kind == "dismissed" ? -1 : 0;
                    for (const char *supply : {"fuel ", "missiles ", "drone parts ", "hull "})
                    {
                        const size_t n = std::strlen(supply);
                        if (name.compare(0, n, supply) != 0 || name.find_first_not_of("0123456789", n) != std::string::npos) continue;
                        line.supply = std::string(supply, n - 1);
                        line.amount = std::atoi(name.c_str() + n);
                    }
                    if (!line.supply.empty())
                    {
                        line.type = "Supplies";
                        if (!lines.empty() && lines.back().supply == line.supply && lines.back().sector == line.sector && lines.back().kind == line.kind)
                        {
                            lines.back().amount += line.amount;
                            lines.back().scrap += line.scrap;
                            continue;
                        }
                    }
                    else
                    {
                        static const char *const TYPES[][2] = {{"weapon ", "Weapon"}, {"drone ", "Drone"}, {"augment ", "Augment"},
                                                               {"item ", "Item"},     {"crew ", "Crew member"}, {"system ", "System"}};
                        for (const auto &type : TYPES)
                        {
                            if (name.compare(0, std::strlen(type[0]), type[0]) == 0) line.type = type[1];
                        }
                        line.what = Capital(Player::ItemTitle(name));
                    }
                    lines.push_back(line);
                }
                for (Line &line : lines)
                {
                    if (!line.supply.empty()) line.what = Capital(line.supply) + " " + std::to_string(line.amount);
                }
                list.name = "item";
                list.rowHeight = 20.f;
                list.count = (int)lines.size();
                close.name = "close";
                close.label = "CLOSE";
                Log("Browser: DETAILS of %s: %d facts of the run, %d of the demo, %d counters, %d sectors, %d of the ship, %d lines of what came and went",
                    file.c_str(), (int)run.size(), (int)demo.size(), (int)counters.size(), (int)sectors.size(), (int)ship.size(), (int)lines.size());
                std::string named;
                for (const std::vector<std::string> &sector : sectors) named += (named.empty() ? "" : ", ") + (sector.size() > 1 ? sector[1] : std::string());
                if (!sectors.empty()) Log("Browser: DETAILS: its sectors are %s", named.c_str());
            }

            std::string Name() const override { return "details"; }

            // A text from `y` down, on as many lines as it needs; where the next one goes.
            static float Wrapped(float x, float y, float width, const std::string &text, const GL_Color &color)
            {
                CSurface::GL_SetColor(color);
                if ((float)freetype::easy_measureWidth(FONT, text) <= width)
                {
                    freetype::easy_print(FONT, x, y, text);
                    return y + 20.f;
                }
                const float height = freetype::easy_measurePrintLines(FONT, 0.f, 0.f, (int)width, text).y;
                freetype::easy_printAutoNewlines(FONT, x, y, (int)width, text);
                return y + std::max(20.f, std::ceil(height) + 6.f);
            }

            static float Pairs(const Rows &rows, float x, float y, float labelW, float valueW, float bottom)
            {
                for (const auto &row : rows)
                {
                    if (y > bottom) break;
                    Text(x, y, row.first, Rgb(178, 186, 196));
                    Text(x + labelW, y, Fit(row.second, valueW), Rgb(255, 255, 255));
                    y += 21.f;
                }
                return y;
            }

            void Render() override
            {
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236), white = Rgb(255, 255, 255), gold = Rgb(255, 225, 140),
                               red = Rgb(255, 140, 120), green = Rgb(140, 255, 130);
                const float w = 1200.f, h = 612.f, x = std::floor((1280.f - w) / 2.f), y = 54.f, left = x + 30.f, inner = w - 60.f, bottom = y + h - 84.f;
                static const char *const TITLES[PAGES] = {"THE RUN", "SECTORS", "THE SHIP", "CAME AND WENT"};
                static const char *const NAMES[PAGES] = {"run", "sectors", "ship", "items"};
                Style::Dialog(x, y, w, h, "");
                float tx = x;
                for (int t = 0; t < PAGES; ++t)
                {
                    float next = tx;
                    tabs[t] = Style::Tab(tx, y, TITLES[t], t == 0, t == page, t != page && Windows::Hover(tabs[t]), next);
                    Windows::Place(std::string("tab:") + NAMES[t], tabs[t]);
                    tx = next;
                }
                if (page != PAGES - 1)
                {
                    float next = 0.f;
                    Style::Tab(tabs[page].x + 7.f, y, TITLES[page], page == 0, true, false, next);
                }
                float row = y + 44.f;
                const char *const none = "This demo has no summary of its run: an unfinished one, or one of an older FTL: Rewind.";
                if (page == RUN)
                {
                    const float right = left + 580.f;
                    Style::SectionLabel(left, row, "THE RUN");
                    Pairs(run, left, row + 32.f, 150.f, 400.f, bottom);
                    float at = row;
                    if (!counters.empty())
                    {
                        Style::SectionLabel(right, at, "COUNTERS");
                        at += 32.f;
                        const int half = ((int)counters.size() + 1) / 2;
                        for (int i = 0; i < (int)counters.size(); ++i)
                        {
                            const float cx = right + (float)(i / half) * 280.f, cy = at + (float)(i % half) * 21.f;
                            Text(cx, cy, counters[i].first, soft);
                            Text(cx + 150.f, cy, counters[i].second, white);
                        }
                        at += (float)half * 21.f + 2.f;
                        if (!dives.empty())
                        {
                            Text(right, at, Fit(dives, 560.f), light);
                            at += 21.f;
                        }
                        at += 14.f;
                    }
                    Style::SectionLabel(right, at, "THE DEMO");
                    at = Pairs(demo, right, at + 32.f, 110.f, 450.f, bottom);
                    if (counters.empty()) Wrapped(right, at + 10.f, 560.f, none, soft);
                }
                else if (page == SECTORS)
                {
                    static const char *const HEADS[SECTOR_COLUMNS] = {"SECTOR", "TYPE", "REACHED AT", "TIME IN IT", "SCRAP", "SPENT", "SOLD", "JUMPS",
                                                                      "FIGHTS", "DIVES", "HULL", "HULL LOST", "REPAIRED"};
                    static const float COLS[SECTOR_COLUMNS + 1] = {0.f, 70.f, 280.f, 380.f, 480.f, 545.f, 610.f, 675.f, 745.f, 815.f, 880.f, 940.f, 1040.f, 1140.f};
                    if (sectors.empty()) Wrapped(left, row, inner, none, soft);
                    else
                    {
                        for (int c = 0; c < SECTOR_COLUMNS; ++c) Text(left + COLS[c], row, HEADS[c], soft);
                        row += 24.f;
                        for (const std::vector<std::string> &sector : sectors)
                        {
                            if (row > bottom) break;
                            for (int c = 0; c < SECTOR_COLUMNS && c < (int)sector.size(); ++c)
                            {
                                Text(left + COLS[c], row, Fit(sector[c], COLS[c + 1] - COLS[c] - 8.f), c == 1 ? light : white);
                            }
                            row += 21.f;
                        }
                        Wrapped(left, std::min(row + 12.f, bottom + 20.f), inner,
                                "Reached at: the play time when the sector began. Scrap: collected in it (stores and sales don't count). Spent: in stores, on "
                                "upgrades and in events. Hull: when the sector was left.", soft);
                    }
                }
                else if (page == SHIP_PAGE)
                {
                    if (ship.empty() && upgrades.empty()) Wrapped(left, row, inner, none, soft);
                    if (!ship.empty())
                    {
                        Style::SectionLabel(left, row, "THE SHIP AT THE END");
                        row += 32.f;
                        for (const auto &line : ship)
                        {
                            if (row > bottom) break;
                            Text(left, row, line.first, soft);
                            row = Wrapped(left + 160.f, row, inner - 160.f, line.second, white) + 1.f;
                        }
                        row += 14.f;
                    }
                    if (!upgrades.empty() && row <= bottom - 40.f)
                    {
                        Style::SectionLabel(left, row, "UPGRADES");
                        Wrapped(left, row + 32.f, inner, upgrades, white);
                    }
                }
                else
                {
                    static const float COLS[] = {12.f, 90.f, 200.f, 330.f, 980.f, 1140.f};
                    static const char *const HEADS[] = {"SECTOR", "", "TYPE", "WHAT", "SCRAP"};
                    if (lines.empty()) Wrapped(left, row, inner, Nothing(), soft);
                    else
                    {
                        for (int c = 0; c < 5; ++c) Text(left + COLS[c], row, HEADS[c], soft);
                        list.Render(left, row + 20.f, inner, 20.f * 22 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                            const Line &line = lines[index];
                            Text(left + COLS[0], ry + 3.f, line.sector, light);
                            Text(left + COLS[1], ry + 3.f, line.kind, line.tone > 0 ? green : line.tone < 0 ? red : gold);
                            Text(left + COLS[2], ry + 3.f, line.type, soft);
                            Text(left + COLS[3], ry + 3.f, Fit(line.what, COLS[4] - COLS[3] - 8.f), white);
                            if (line.scrap && (line.kind == "bought" || line.kind == "sold")) Text(left + COLS[4], ry + 3.f, std::to_string(line.scrap), white);
                            (void)rx;
                            (void)rw;
                            (void)rh;
                        });
                    }
                }
                Text(left, y + h - 46.f, Fit(file, inner - 160.f), soft);
                close.Render(x + w - 30.f - 130.f, y + h - 56.f, 130.f, 34.f);
                CSurface::GL_SetColor(white);
            }

            const char *Nothing() const
            {
                return counters.empty() ? "This demo has no summary of its run: an unfinished one, or one of an older FTL: Rewind."
                                        : "Nothing was bought, sold, gained or lost in this run.";
            }

            void Switch(int to)
            {
                if (to == page) return;
                page = to;
                static const char *const NAMES[PAGES] = {"the run", "the sectors", "the ship", "what came and went"};
                Log("Browser: DETAILS: %s", NAMES[page]);
            }

            void Click(int x, int y) override
            {
                for (int t = 0; t < PAGES; ++t)
                {
                    if (tabs[t].Contains(x, y)) return Switch(t);
                }
                if (close.Hit(x, y)) Close();
                else if (page == ITEMS) list.Click(x, y);
            }

            void Wheel(int steps) override
            {
                if (page == ITEMS) list.Wheel(steps);
            }

            void Key(int key) override
            {
                if (page == ITEMS && list.Key(key)) return;
                if (key == 27) Close();
            }
        };

        // ---- The window

        static std::string g_source;   // FROM, as last picked (this game's)

        // The external folder as Windows writes it.
        static std::string ExternalPath()
        {
            std::string path = Profiles::ExternalFolder();
#ifdef _WIN32
            std::replace(path.begin(), path.end(), '/', '\\');
#endif
            return path;
        }

        struct Window : Windows::Window
        {
            std::vector<Row> all;
            std::vector<int> shown;        // rows of `all` the search lets through, in the sort's order
            int sortColumn = DATE;
            bool descending = true;        // (the newest first)
            bool optional[COLUMNS] = {};
            int searchIn = -1;             // the column searched (-1: all)
            Windows::TextEdit search;
            std::string searched;
            Windows::List list;
            Windows::CheckBox checks[COLUMNS];
            Windows::Button in, watch, verify, close, options;
            Windows::Button details;       // the picked demo's own summary (Details)
            // Demos of other game files' rules: not listed, unless this is on (the profile's option "demos_other_rules").
            Windows::CheckBox others;
            int otherCount = 0;
#ifdef REWIND_HINDSIGHT
            Windows::Button hindsight;     // the picked demo's run into FTL Hindsight's database (RewindHindsight.cpp)
#endif
            Style::Box heads[COLUMNS];
            // The columns' widths: the table's, or the player's own (the profile's setting "demos_columns",
            // "<name>=<width>,..."). The line at a head's right edge is held and dragged: `edges` are those lines as
            // drawn, `sizing` the column whose width the drag changes (-1: none), from the mouse's place and the
            // width as the drag began; the comment's edge changes the column after it.
            float widths[COLUMNS];
            Style::Box edges[COLUMNS];
            int sizing = -1;
            bool sizingBack = false;       // (the comment's edge: the column right of it grows as the mouse goes left)
            float sizeFrom = 0.f, sizeStart = 0.f;
            std::string message;
            int tab = DEMOS_TAB;
            std::vector<Row> held[TABS];   // the other tabs' rows (`all` is the open one's; its own here is empty)
            Style::Box tabs[TABS];
            // Where the rows come from (FROM): the active profile, another one, the external folder, or all of them.
            struct Source
            {
                std::string key, label;    // key: "profile:<id>", "external" or "all"
            };
            std::vector<Source> sources;
            int source = 0;
            Windows::Button from;
            bool fromOpen = false;         // FROM's list, dropped down under it
            std::vector<Style::Box> fromRows;   // its rows, as drawn
            size_t fromFirst = 0;          // its first row shown (more than fit: the wheel, Up and Down scroll it)
            size_t activeSource = 2;       // the active profile's (ALL and EXTERNAL come first)

            Window()
            {
                search.name = "search";
                search.max = 64;
                list.name = "demo";
                list.rowHeight = ROW_H;
                in.name = "in";
                watch.name = "watch";
                watch.label = "WATCH";
                others.name = "others";
                details.name = "details";
                details.label = "DETAILS";
                others.on = Setting("demos_other_rules") == "on";
                verify.name = "verify";
                verify.label = "VERIFY";
#ifdef REWIND_HINDSIGHT
                hindsight.name = "hindsight";
                hindsight.label = "HINDSIGHT";
#endif
                close.name = "close";
                close.label = "CLOSE";
                options.name = "options";
                options.label = "OPTIONS";
                from.name = "from";
                for (int c = 0; c < COLUMNS; ++c) widths[c] = INFO[c].width;
                {
                    const std::string kept = Setting("demos_columns");
                    for (size_t at = 0; at < kept.size();)
                    {
                        size_t end = kept.find(',', at);
                        if (end == std::string::npos) end = kept.size();
                        const std::string one = kept.substr(at, end - at);
                        const size_t eq = one.find('=');
                        for (int c = 0; eq != std::string::npos && c < COLUMNS; ++c)
                        {
                            if (c == COMMENT || one.compare(0, eq, INFO[c].name) != 0) continue;
                            const double w = std::atof(one.c_str() + eq + 1);
                            if (w >= MIN_COLUMN && w <= MAX_COLUMN) widths[c] = (float)(int)w;
                        }
                        at = end + 1;
                    }
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
                    checks[c].name = std::string("show:") + INFO[c].name;
                    std::string label = INFO[c].head;
                    for (size_t i = 1; i < label.size(); ++i) label[i] = (char)std::tolower((unsigned char)label[i]);
                    checks[c].label = label;
                }
                const std::string active = Profiles::ActiveId();
                sources.push_back(Source{"all", "ALL"});
                sources.push_back(Source{"external", "EXTERNAL"});
                activeSource = sources.size();
                sources.push_back(Source{"profile:" + active, Profiles::ActiveName()});
                for (const auto &p : Profiles::All())
                {
                    if (p.first != active) sources.push_back(Source{"profile:" + p.first, p.second});
                }
                source = (int)activeSource;   // (this profile's demos, unless FROM was set to another this game)
                for (size_t i = 0; i < sources.size(); ++i)
                {
                    if (sources[i].key == g_source) source = (int)i;
                }
                Load("opened");
            }

            // The rows of the source picked. (A fragment in a demos folder is listed with the others; a clip, META clip
            // 1, under CLIPS, as the site lists them.)
            void Load(const char *why)
            {
                std::vector<Row> rows[TABS];
                auto folder = [&](const std::string &path, const std::string &name, bool fragmentsFolder) {
                    for (const Library::Summary &s : Library::List(path))
                    {
                        const bool fragment = fragmentsFolder || s.Meta("result") == "fragment";
                        rows[!fragment ? DEMOS_TAB : s.Meta("clip") == "1" ? CLIPS_TAB : FRAGMENTS_TAB].push_back(MakeRow(s, name));
                    }
                };
                std::function<void(const std::string &, const std::string &, int)> external =
                    [&](const std::string &path, const std::string &name, int depth) {
                        folder(path, name, false);
                        if (depth >= 3) return;
                        for (const std::string &sub : Library::Subfolders(path)) external(path + sub + "/", name + "/" + sub, depth + 1);
                    };
                const std::string &key = sources[source].key;
                for (const auto &p : Profiles::All())
                {
                    if (key != "all" && key != "profile:" + p.first) continue;
                    std::string demosFolder = Profiles::DemosFolderOf(p.first);
                    folder(demosFolder, p.second, false);
                    folder(demosFolder + "fragments/", p.second, true);
                }
                if (key == "all" || key == "external") external(Profiles::ExternalFolder(), "External", 0);
                all.swap(rows[tab]);
                for (int t = 0; t < TABS; ++t) held[t].swap(rows[t]);
                list.picked = -1;
                list.first = 0;
                Update(why);
            }

            // The profile column: with rows from more than one place.
            bool Mixed() const { return sources[source].key == "all" || sources[source].key == "external"; }

            bool InTab(int c) const { return (INFO[c].tabs & (1 << tab)) != 0; }
            bool On(int c) const { return InTab(c) && (!INFO[c].optional || optional[c]) && (c != PROFILE || Mixed()); }
            const char *Things() const { return TAB_NAMES[tab]; }

            void SwitchTab(int to)
            {
                if (to == tab) return;
                held[tab].swap(all);
                all.swap(held[to]);
                tab = to;
                if (!InTab(sortColumn))
                {
                    sortColumn = DATE;
                    descending = true;
                }
                if (searchIn >= 0 && !InTab(searchIn)) searchIn = -1;
                list.picked = -1;
                list.first = 0;
                message.clear();
                Update(TAB_NAMES[tab]);
            }

            std::string Name() const override { return "demo browser"; }
            Windows::TextEdit *Focus() override { return &search; }

            const Row *Picked() const
            {
                return list.picked >= 0 && list.picked < (int)shown.size() ? &all[shown[list.picked]] : nullptr;
            }

            // The rows the search lets through, sorted; the pick stays on its demo if it is still shown.
            void Update(const char *why)
            {
                std::string picked = Picked() ? Picked()->s.file : std::string();
                std::string needle = Lower(search.Get());
                shown.clear();
                for (size_t i = 0; i < all.size(); ++i)
                {
                    const Row &r = all[i];
                    const std::string haystack = searchIn < 0 ? r.all : Lower(r.cells[searchIn]);
                    if (r.s.otherData && !others.on) continue;
                    if (needle.empty() || haystack.find(needle) != std::string::npos) shown.push_back((int)i);
                }
                otherCount = 0;
                for (const Row &r : all) otherCount += r.s.otherData ? 1 : 0;
                const int column = sortColumn;
                const bool down = descending;
                std::stable_sort(shown.begin(), shown.end(), [&](int a, int b) {
                    const Row &x = all[a], &y = all[b];
                    int order;
                    if (INFO[column].numeric) order = x.keys[column] < y.keys[column] ? -1 : x.keys[column] > y.keys[column] ? 1 : 0;
                    else
                    {
                        std::string p = Lower(x.cells[column]), q = Lower(y.cells[column]);
                        order = p < q ? -1 : p > q ? 1 : 0;
                    }
                    if (order == 0) order = x.s.file < y.s.file ? -1 : x.s.file > y.s.file ? 1 : 0;
                    return down ? order > 0 : order < 0;
                });
                list.count = (int)shown.size();
                list.picked = -1;
                for (size_t i = 0; i < shown.size(); ++i)
                {
                    if (all[shown[i]].s.file == picked) list.picked = (int)i;
                }
                list.Show(list.picked);
                searched = search.Get();
                Log("Browser: %s: %u of %u %s shown%s, by %s %s; first %s, last %s", why, (unsigned)shown.size(), (unsigned)all.size(), Things(),
                    needle.empty() ? "" : (" (\"" + needle + "\" in " + (searchIn < 0 ? std::string("all") : INFO[searchIn].name) + ")").c_str(),
                    INFO[sortColumn].name, descending ? "descending" : "ascending",
                    shown.empty() ? "-" : all[shown.front()].s.file.c_str(), shown.empty() ? "-" : all[shown.back()].s.file.c_str());
            }

            // Where each column shown begins, and its width: the comment takes what the others leave.
            void Layout(float x[COLUMNS], float w[COLUMNS]) const
            {
                float inner = LW - 8.f - 16.f, fixed = 0.f;
                for (int c = 0; c < COLUMNS; ++c)
                {
                    if (c != COMMENT && On(c)) fixed += widths[c];
                }
                // (More than the list holds, with the optional columns or widths of the player's: all of them narrower
                // by the same share, so that none lies outside and the comment keeps its least.)
                const float room = inner - 8.f - MIN_COMMENT;
                const float scale = fixed > room && fixed > 0.f ? room / fixed : 1.f;
                float at = 8.f, used = 0.f;
                for (int c = 0; c < COLUMNS; ++c)
                {
                    if (c != COMMENT && On(c)) used += std::floor(widths[c] * scale);
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
                    bool on = On(c);
                    w[c] = !on ? 0.f : c == COMMENT ? std::max(0.f, inner - used - 8.f) : std::floor(widths[c] * scale);
                    x[c] = at;
                    at += w[c];
                }
            }

            void Render() override
            {
                if (search.Get() != searched) Update("searched");
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236), white = Rgb(255, 255, 255), gold = Rgb(255, 225, 140),
                               red = Rgb(255, 140, 120), green = Rgb(140, 255, 130);
                Style::Dialog(BX, BY, BW, BH, "");
                // The tabs, the open one over the others.
                float tx = BX;
                for (int t = 0; t < TABS; ++t)
                {
                    float next = tx;
                    tabs[t] = Style::Tab(tx, BY, TAB_TITLES[t], t == 0, t == tab, t != tab && Windows::Hover(tabs[t]), next);
                    Windows::Place(std::string("tab:") + TAB_NAMES[t], tabs[t]);
                    tx = next;
                }
                if (tab != TABS - 1)
                {
                    float next = 0.f;
                    Style::Tab(tabs[tab].x + 7.f, BY, TAB_TITLES[tab], tab == 0, true, false, next);
                }

                // The search, the column it searches, and the optional columns.
                Text(LX, BY + 34.f, "SEARCH", soft);
                search.Render(LX + 62.f, BY + 26.f, 280.f, 30.f, true);
                in.label = searchIn < 0 ? std::string("IN ALL COLUMNS") : std::string("IN ") + INFO[searchIn].head;
                in.Render(LX + 352.f, BY + 26.f, 190.f, 30.f);
                std::string label = sources[source].label;
                if (label.size() > 18)
                {
                    label.resize(16);
                    while (!label.empty() && ((unsigned char)label.back() & 0xC0) == 0x80) label.pop_back();   // (whole UTF-8 characters)
                    if (!label.empty() && (unsigned char)label.back() >= 0xC0) label.pop_back();
                    label += "..";
                }
                from.label = "FROM " + label + (fromOpen ? "  ^" : "  v");
                from.Render(LX + 552.f, BY + 26.f, 230.f, 30.f);
                float cx = LX + LW;
                for (int c = COLUMNS - 1; c >= 0; --c)
                {
                    if (!INFO[c].optional || !InTab(c)) continue;
                    cx -= Style::CHECK_SIZE + 10.f + (float)freetype::easy_measureWidth(12, checks[c].label);
                    checks[c].on = optional[c];
                    checks[c].Render(cx, BY + 30.f);
                    cx -= 22.f;
                }

                // The heads: a click sorts by the column (again: the other way round).
                float colX[COLUMNS], colW[COLUMNS];
                if (sizing >= 0)
                {
                    // (A column's edge held: its width follows the mouse; let go, the widths are kept.)
                    if (Windows::Held(this))
                    {
                        const float moved = ((float)Windows::MouseX() - sizeFrom) * (sizingBack ? -1.f : 1.f);
                        widths[sizing] = (float)(int)std::max(MIN_COLUMN, std::min(sizeStart + moved, MAX_COLUMN));
                    }
                    else
                    {
                        std::string kept;
                        for (int c = 0; c < COLUMNS; ++c)
                        {
                            if (c == COMMENT || widths[c] == INFO[c].width) continue;
                            kept += (kept.empty() ? "" : ",") + std::string(INFO[c].name) + "=" + std::to_string((int)widths[c]);
                        }
                        SetSetting("demos_columns", kept);
                        Log("Browser: column %s is %d wide now (demos_columns \"%s\")", INFO[sizing].name, (int)widths[sizing], kept.c_str());
                        sizing = -1;
                    }
                }
                Layout(colX, colW);
                for (int c = 0; c < COLUMNS; ++c)
                {
                    // (The line at a column's right edge, between two heads: brighter under the mouse and while held.)
                    edges[c] = Style::Box();
                    if (colW[c] <= 0.f) continue;
                    int after = c + 1;
                    while (after < COLUMNS && colW[after] <= 0.f) ++after;
                    if (c == COMMENT && after >= COLUMNS) continue;   // (nothing right of it to change)
                    const float ex = LX + colX[c] + colW[c] - 4.f;
                    edges[c] = Style::Box(ex - 5.f, LIST_Y - 26.f, 10.f, 22.f);
                    const bool lit = sizing >= 0 ? sizing == (c == COMMENT ? after : c) && sizingBack == (c == COMMENT) : Windows::Hover(edges[c]);
                    CSurface::GL_DrawRect(ex - 1.f, LIST_Y - 24.f, lit ? 2.f : 1.f, 18.f, lit ? gold : Rgb(178, 186, 196, 0.35f));
                    Windows::Place(std::string("edge:") + INFO[c].name, edges[c]);
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
                    heads[c] = Style::Box();
                    if (colW[c] <= 0.f) continue;
                    heads[c] = Style::Box(LX + colX[c] - 4.f, LIST_Y - 26.f, colW[c], 22.f);
                    std::string head = std::string(INFO[c].head) + (sortColumn == c ? (descending ? " v" : " ^") : "");
                    Text(LX + colX[c], LIST_Y - 20.f, Fit(head, colW[c] - 6.f), sortColumn == c ? gold : Windows::Hover(heads[c]) ? white : soft);
                    Windows::Place(std::string("head:") + INFO[c].name, heads[c]);
                }

                // The rows.
                list.Render(LX, LIST_Y, LW, ROW_H * ROWS + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Row &r = all[shown[index]];
                    bool playable = r.s.problem.empty();
                    for (int c = 0; c < COLUMNS; ++c)
                    {
                        if (colW[c] <= 0.f) continue;
                        const std::string &cell = r.cells[c];
                        GL_Color color = !playable ? soft : c == RESULT && r.s.Meta("result") == "victory" ? green
                                       : c == RESULT && r.s.Meta("result") == "defeat" ? red : c == COMMENT ? light : white;
                        if (c == SEED && playable && cell.size() > 7 && cell.compare(cell.size() - 7, 7, " picked") == 0)
                        {
                            // A handpicked seed: the number, and "picked" in gold.
                            std::string number = cell.substr(0, cell.size() - 7);
                            Text(LX + colX[c], ry + 5.f, number, color);
                            Text(LX + colX[c] + (float)freetype::easy_measureWidth(FONT, number + " "), ry + 5.f, "picked", gold);
                            continue;
                        }
                        Text(LX + colX[c], ry + 5.f, Fit(cell, colW[c] - 8.f), color);
                    }
                    (void)rx;
                    (void)rw;
                    (void)rh;
                });

                // Under the list: how many; the picked demo's problem, if it has one; OPTIONS, CLOSE, VERIFY and WATCH.
                float sy = LIST_Y + ROW_H * ROWS + 16.f;
                static const char *const ONE[TABS] = {" demo.", " fragment.", " clip."};
                const std::string things = std::string(" ") + Things() + ".";
                const std::string &key = sources[source].key;
                const std::string plural = Things();
                static const char *const FIRST[TABS] = {"No demos yet: every run you play is recorded here.",
                                                        "No fragments yet: REWIND while you watch a demo, and keep your play.",
                                                        "No clips yet: CLIP a stretch of a demo you watch."};
                std::string none = key == "external" ? (tab != DEMOS_TAB ? "No " + plural + " here." : "No demos here yet: put demos from elsewhere into " + ExternalPath() + " (subfolders too).")
                                 : key == "all"      ? "No " + plural + " yet."
                                 : source != (int)activeSource ? "No " + plural + " in this profile."
                                                     : std::string(FIRST[tab]);
                std::string count = all.empty() ? none
                                  : shown.size() == all.size() ? std::to_string(all.size()) + (all.size() == 1 ? std::string(ONE[tab]) : things)
                                                               : std::to_string(shown.size()) + " of " + std::to_string(all.size()) + things;
                Text(LX, sy, Fit(count, LW), light);
                if (otherCount > 0)
                {
                    others.label = "Other game files' rules too (" + std::to_string(otherCount) + ")";
                    others.Render(LX + LW - Style::CHECK_SIZE - 10.f - (float)freetype::easy_measureWidth(12, others.label), sy - 4.f);
                }
                const Row *picked = Picked();
                float by = BY + BH - 58.f;
                std::string status = picked ? StatusNote(picked->s) : std::string();
                std::string note = !message.empty() ? message
                                 : picked && picked->s.otherData ? picked->s.problem + " WATCH looks for a game file that has its rules; VERIFY can check it anyway."
                                 : picked ? (!picked->s.problem.empty() ? picked->s.problem
                                             : !OtherLooks(picked->s).empty() ? OtherLooks(picked->s)
                                             : !status.empty()          ? status
                                                                        : "WATCH, a second click on it, or Enter watches it.")
                                 : key == "external" ? "Demos from elsewhere: " + ExternalPath() + " (subfolders too)."
                                                     : "A click on a row picks it; a click on a column's head sorts by it; drag the line between two heads to resize.";
                // (From the right: WATCH, VERIFY, HINDSIGHT where the build has it, DETAILS, CLOSE, OPTIONS; the note in
                // what is left.)
                float edge = BX + BW - 30.f;
                auto place = [&edge, by](Windows::Button &button, float w) {
                    edge -= w;
                    button.Render(edge, by, w, 34.f);
                    edge -= 10.f;
                };
                watch.enabled = picked && (picked->s.problem.empty() || picked->s.otherData);
                // (VERIFY: the demo played through unseen and checked against itself: a real, unedited run or not.)
                // (A demo of other rules: after a warning, VERIFY ANYWAY.)
                verify.enabled = picked && (picked->s.problem.empty() || picked->s.otherData);
                details.enabled = picked && picked->s.error.empty() && !picked->s.head.empty();
#ifdef REWIND_HINDSIGHT
                place(watch, 124.f);
                place(verify, 104.f);
                // (HINDSIGHT: a demo's whole run, verified, into FTL Hindsight's database.)
                hindsight.enabled = picked && picked->s.problem.empty() && tab == DEMOS_TAB;
                place(hindsight, 128.f);
                place(details, 104.f);
                place(close, 96.f);
                place(options, 110.f);
#else
                place(watch, 150.f);
                place(verify, 120.f);
                place(details, 120.f);
                place(close, 110.f);
                place(options, 124.f);
#endif
                Note(LX, by + 17.f, sy + 20.f, edge - 14.f - LX, note, picked && !picked->s.problem.empty() ? red : soft);
                if (fromOpen) RenderSources(white, gold, soft);
                CSurface::GL_SetColor(white);
            }

            // FROM's list, under the button: ALL, EXTERNAL, this profile, the other profiles; the one shown in gold, the
            // one under the mouse in FTL's yellow. Its rows are placed as "from:all", "from:external", "from:this" and
            // "from:<n>" (the other profiles, from 1).
            void RenderSources(const GL_Color &white, const GL_Color &gold, const GL_Color &soft)
            {
                const float x = LX + 552.f, y = BY + 26.f + 32.f, w = 230.f, rowH = 26.f;
                const size_t fits = (size_t)((BY + BH - 70.f - y) / rowH);
                const size_t rows = std::min(sources.size(), fits);
                fromFirst = std::min(fromFirst, sources.size() - rows);
                const float h = rowH * (float)rows + 10.f;
                Style::CutRect(x, y, w, h, 4.f, Style::ButtonBody(Style::Look::Idle));
                Style::CutRect(x + 2.f, y + 2.f, w - 4.f, h - 4.f, 3.f, Rgb(18, 26, 32));
                fromRows.assign(rows, Style::Box());
                for (size_t k = 0; k < rows; ++k)
                {
                    const size_t i = fromFirst + k;
                    Style::Box row(x + 5.f, y + 5.f + rowH * (float)k, w - 10.f, rowH);
                    fromRows[k] = row;
                    bool hover = Windows::Hover(row);
                    if (hover) Style::CutRect(row.x, row.y, row.w, row.h, 2.f, Style::ButtonBody(Style::Look::Hover));
                    std::string text = sources[i].label + (i == activeSource ? "  (this profile)" : "");
                    Text(row.x + 8.f, row.y + 7.f, Fit(text, row.w - 16.f),
                         hover ? Style::ButtonText() : (int)i == source ? gold : i < activeSource ? soft : white);
                    std::string name = i == 0 ? "all" : i == 1 ? "external" : i == activeSource ? "this" : std::to_string(i - activeSource);
                    Windows::Place("from:" + name, row);
                }
                if (activeSource > fromFirst && activeSource < fromFirst + rows)
                {
                    // (A line between the folders and the profiles.)
                    Style::CutRect(x + 10.f, y + 5.f + rowH * (float)(activeSource - fromFirst) - 1.f, w - 20.f, 1.f, 0.f, Style::FrameLine());
                }
                // (More above or below: a mark at the right.)
                if (fromFirst > 0) Text(x + w - 18.f, y + 8.f, "^", soft);
                if (fromFirst + rows < sources.size()) Text(x + w - 18.f, y + h - 22.f, "v", soft);
            }

            void ScrollSources(int steps)
            {
                const long last = (long)sources.size() - 1;
                fromFirst = (size_t)std::max(0L, std::min((long)fromFirst + steps, last));   // (RenderSources keeps the rest in)
            }

            void PickSource(int to)
            {
                fromOpen = false;
                if (to == source) return;
                source = to;
                g_source = sources[source].key;
                if (!Mixed() && sortColumn == PROFILE) sortColumn = DATE;
                if (!Mixed() && searchIn == PROFILE) searchIn = -1;
                Load(("from " + g_source).c_str());
            }

            // A demo recorded with a custom game file of this game's rules but not this game's file: said, no more
            // (its images, sounds or words may be others).
            static std::string OtherLooks(const Library::Summary &s)
            {
                const std::string file = s.Meta("game_file"), sum = s.Meta("game_file_sha");
                if (file.empty() || sum.empty() || sum == Data::InUseChecksum()) return std::string();
                return "Recorded with the game file " + file + ": the same rules, other looks than this game's. WATCH plays it.";
            }

            // WATCH for a demo of other rules: with a game file here that has them (the game starts again with it,
            // and again with this one afterwards), or as it is, after a warning.
            void WatchOther(const Library::Summary &s)
            {
                const std::string path = s.path, name = s.file, recorded = s.Meta("game_file");
                std::string kind = s.Head("data");
                if (kind.empty()) kind = "vanilla";
                const std::string file = Data::FileFor(kind, recorded);
                Log("Browser: %s has other rules (%s%s%s): %s", name.c_str(), kind.c_str(), recorded.empty() ? "" : ", recorded with ", recorded.c_str(),
                    file.empty() ? "no game file here has them" : ("a game file with them: " + file).c_str());
                if (!file.empty())
                {
                    const std::string shown = file == "*" ? std::string("ftl.dat (the game's own)") : file;
                    Windows::ShowNotice("WATCH WITH ANOTHER GAME FILE",
                                        "This demo was recorded with other rules than the game plays now. " + shown +
                                            " has them: the game starts again with it and offers the demo. When you leave the demo, "
                                            "the game starts again as it is now.",
                                        {"RESTART", "CANCEL"}, [this, file, path](int choice) {
                                            if (choice != 0) return;
                                            if (!Data::WatchWith(file, path))
                                            {
                                                message = "gamefiles.ini couldn't be written (see the log).";
                                                return;
                                            }
                                            Profiles::StartAgain("a demo of other rules is watched with " + file);
                                            Close();
                                        });
                    return;
                }
                auto anyway = [this, path, name]() {
                    Log("Browser: watching %s under other rules than its own", name.c_str());
                    Close();
                    Player::OtherRules();   // (no out-of-step notice, nothing tried again: the viewer was told)
                    if (!Player::Open(path)) Windows::ShowNotice("DEMOS", "The demo didn't start: the log (rewind_log.txt) says why.", {"OK"});
                };
                std::string mods = s.Meta("game_mods");
#ifdef REWIND_MODS
                // Its mods are in the mods folder (the same files, by their checksums): their game file is made, or
                // found where it was made before, and the demo watched with it.
                std::vector<Mods::Info> set;
                if (Mods::Named(mods, set))
                {
                    Log("Browser: the demo's %zu mods are in the mods folder: %s", set.size(), mods.c_str());
                    Windows::ShowNotice("WATCH WITH ITS MODS",
                                        "This demo was recorded with mods, and they are in your mods folder: " + mods +
                                            ". MAKE: their game file is made, the game starts again with it and offers the demo. When you leave "
                                            "the demo, the game starts again as it is now.",
                                        {"MAKE", "WATCH ANYWAY", "CANCEL"}, [this, set, path, kind, anyway](int choice) {
                                            if (choice == 1) return anyway();
                                            if (choice != 0) return;
                                            std::string made, error;
                                            std::vector<std::string> warnings;
                                            bool isMade = false;
                                            if (!Mods::Apply(set, made, isMade, error, warnings))
                                            {
                                                Windows::ShowNotice("WATCH WITH ITS MODS", "The game file wasn't made: " + error + ".", {"OK"});
                                                return;
                                            }
                                            if (Data::FileFor(kind, made) != made)
                                            {
                                                Windows::ShowNotice("WATCH WITH ITS MODS",
                                                                    "The game file of these mods has other rules than the demo all the same: its game "
                                                                    "had another ftl.dat, or other mods besides. WATCH plays it anyway, after a warning.",
                                                                    {"OK"});
                                                return;
                                            }
                                            if (!Data::WatchWith(made, path))
                                            {
                                                message = "gamefiles.ini couldn't be written (see the log).";
                                                return;
                                            }
                                            Profiles::StartAgain("a demo is watched with its mods' game file " + made);
                                            Close();
                                        });
                    return;
                }
#endif
                Windows::ShowNotice("OTHER RULES",
                                    "No game file here has this demo's rules" +
                                        (recorded.empty() ? std::string() : " (it was recorded with " + recorded + (mods.empty() ? "" : ", made of the mods " + mods) + ")") +
                                        ". It can be watched all the same, but it goes out of step where the rules differ: what shows "
                                        "from there on is NOT the run that was played. With its mods in PROFILES, MODS, or the right game file "
                                        "in GAME FILES, it plays as it was.",
                                    {"CANCEL", "WATCH ANYWAY"}, [anyway](int choice) {
                                        if (choice == 1) anyway();
                                    });
            }

            // DETAILS: what the picked demo says of its run.
            void OpenDetails()
            {
                const Row *picked = Picked();
                if (!picked || !picked->s.error.empty() || picked->s.head.empty()) return;
                Windows::Open(new Details(*picked));
            }

            void Watch()
            {
                const Row *picked = Picked();
                if (picked && picked->s.otherData) return WatchOther(picked->s);
                if (!picked || !picked->s.problem.empty()) return;
                std::string path = picked->s.path;
                Log("Browser: watching %s", picked->s.file.c_str());
                Close();
                if (!Player::Open(path)) Windows::ShowNotice("DEMOS", "The demo didn't start: the log (rewind_log.txt) says why.", {"OK"});
            }

            // VERIFY: the picked demo played through and checked (Verify), its progress in place of the game; the
            // result in a notice, the report beside the demo.
            void VerifyPicked()
            {
                const Row *picked = Picked();
                if (picked && picked->s.otherData)
                {
                    // Other rules than the game plays: the check can't verify the run, but its report says where and
                    // how the replay differs.
                    const std::string path = picked->s.path, name = picked->s.file;
                    Log("Browser: %s has other rules: asked before the check", name.c_str());
                    Windows::ShowNotice("OTHER RULES",
                                        "This demo was recorded with other rules than the game plays now, so it can't be verified here: "
                                        "load its game file (PROFILES, GAME FILES or MODS) for that. VERIFY ANYWAY checks it all the same, "
                                        "for the report: it says where the replay goes out of step. The result is never VERIFIED.",
                                        {"CANCEL", "VERIFY ANYWAY"}, [this, path, name](int choice) {
                                            if (choice != 1) return;
                                            Log("Browser: verifying %s under other rules than its own", name.c_str());
                                            Close();
                                            Verify::Start(path, true);
                                        });
                    return;
                }
                if (!picked || !picked->s.problem.empty()) return;
                std::string path = picked->s.path;
                Log("Browser: verifying %s", picked->s.file.c_str());
                Close();
                Verify::Start(path);
            }

#ifdef REWIND_HINDSIGHT
            // HINDSIGHT: where Hindsight is and what its database has, then the check with the export (Export); the
            // browser stays until it begins.
            void ExportPicked()
            {
                const Row *picked = Picked();
                if (!picked || !picked->s.problem.empty() || tab != DEMOS_TAB) return;
                Log("Browser: HINDSIGHT for %s", picked->s.file.c_str());
                Export::Ask(picked->s.path);
            }
#endif

            void Click(int x, int y) override
            {
                message.clear();
                if (fromOpen)
                {
                    fromOpen = false;
                    for (size_t k = 0; k < fromRows.size(); ++k)
                    {
                        if (fromRows[k].Contains(x, y)) PickSource((int)(fromFirst + k));
                    }
                    return;
                }
                for (int t = 0; t < TABS; ++t)
                {
                    if (tabs[t].Contains(x, y))
                    {
                        SwitchTab(t);
                        return;
                    }
                }
                if (from.Hit(x, y))
                {
                    fromOpen = true;
                    fromFirst = (size_t)std::max(0, source - 2);   // (the one picked in sight)
                    return;
                }
                if (in.Hit(x, y))
                {
                    // All columns, then each column shown in turn.
                    float colX[COLUMNS], colW[COLUMNS];
                    Layout(colX, colW);
                    do searchIn = searchIn + 1 >= COLUMNS ? -1 : searchIn + 1;
                    while (searchIn >= 0 && colW[searchIn] <= 0.f);
                    Update("search column");
                    return;
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
                    // (A column's edge: held, the mouse changes the width. Before the heads, which it lies on.)
                    if (!edges[c].Contains(x, y)) continue;
                    float colX[COLUMNS], colW[COLUMNS];
                    Layout(colX, colW);
                    int target = c;
                    if (c == COMMENT)
                    {
                        target = c + 1;
                        while (target < COLUMNS && colW[target] <= 0.f) ++target;
                        if (target >= COLUMNS) break;
                    }
                    sizing = target;
                    sizingBack = c == COMMENT;
                    sizeFrom = (float)x;
                    sizeStart = widths[target];
                    Windows::Hold(this);
                    return;
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
                    if (INFO[c].optional && checks[c].box.Contains(x, y))
                    {
                        optional[c] = !optional[c];
                        if (!optional[c] && sortColumn == c) sortColumn = DATE;
                        if (!optional[c] && searchIn == c) searchIn = -1;
                        Update((std::string("column ") + INFO[c].name + (optional[c] ? " shown" : " hidden")).c_str());
                        return;
                    }
                    if (heads[c].Contains(x, y))
                    {
                        if (sortColumn == c) descending = !descending;
                        else
                        {
                            sortColumn = c;
                            descending = INFO[c].numeric;   // the newest, longest, highest first; text from A
                        }
                        Update("sorted");
                        return;
                    }
                }
                int before = list.picked;
                int row = list.Click(x, y);
                if (row >= 0)
                {
                    if (row == before) Watch();
                    return;
                }
                if (otherCount > 0 && others.Toggle(x, y))
                {
                    SetSetting("demos_other_rules", others.on ? "on" : "off");
                    Update(others.on ? "demos of other rules too" : "demos of other rules out");
                }
                else if (watch.Hit(x, y)) Watch();
                else if (verify.Hit(x, y)) VerifyPicked();
#ifdef REWIND_HINDSIGHT
                else if (hindsight.Hit(x, y)) ExportPicked();
#endif
                else if (details.Hit(x, y)) OpenDetails();
                else if (close.Hit(x, y)) Close();
                else if (options.Hit(x, y)) OpenOptions();
            }

            void Wheel(int steps) override
            {
                if (!fromOpen) list.Wheel(steps);
                else ScrollSources(steps);
            }

            void Key(int key) override
            {
                if (fromOpen)
                {
                    if (key == 273 || key == 274) ScrollSources(key == 273 ? -1 : 1);   // (Up, Down)
                    else fromOpen = key != 27 && key != 13 && key != 271;   // (Escape or Enter: closed)
                    return;
                }
                if (key == 27) Close();
                else if (key == 13 || key == 271) Watch();
                else if (key == 9) SwitchTab((tab + 1) % TABS);   // Tab
                else list.Key(key);
            }
        };

        void Open() { Windows::Open(new Window()); }

        // Rewind's options, the profile's (its settings in profiles.ini; each "on" or "off", the default as the
        // table has it), in two columns. WATCHING DEMOS: what is shown (the sensors and the star map a demo begins with,
        // the player bar), the logs, seeks (how far a step goes) and VERIFY; then the flow: the paused demo's frame, and what goes by on its
        // own as the demo comes to it (idle stretches skipped: no input and no hit on either ship; event boxes, the
        // store and the ship's screens fast forwarded to just before each decision, skipped at once, or so much of the
        // player's play before it shown at 1x or played at a speed: two drop-down lists, the second greyed while the
        // first skips at once; the player's pauses skipped). The run's timer is under View (shown in runs too).
        // PLAYING: whether runs are recorded. Each takes effect with the next run or demo.
        // Opened from a watched demo's menu (`watching`), it has only those that take effect at once, in two columns,
        // as the demo has them now (Player::WatchOption); a change is the demo's at once and the profile's setting too.
        struct Options : Windows::Window
        {
            enum Section { VIEW, LOGGING, SEEKS, FLOW, SKIPS, AUX, PLAYING, SECTIONS };
            struct Option
            {
                const char *key, *label;
                const char *now;         // the label while watching; none: not while watching
                bool byDefault;
                Section section;
            };
            static const int COUNT = 19;
            const Option options[COUNT] = {
                {"full_sensors", "Full sensors as a demo begins (F switches)", "Full sensors: the enemy ship's inside (F)", false, VIEW},
                {"full_map", "The star map's full information as a demo begins (M switches)", "The star map's full information (M)", false, VIEW},
                {"hide_bar", "No player bar: keys only, to play, pause and seek (B switches)", "No player bar: keys only (B)", false, VIEW},
                // (The run's timer: played and watched alike, under View in both windows; while watching,
                // T switches.)
                {"run_timer", "The run's timer at the top, while playing too (T switches)", "The run's timer at the top (T)", false, VIEW},
                {"run_log", "Log panel: choices, the store, equipment, crew, upgrades, notes", "Log panel: choices, the store, equipment, crew", true, LOGGING},
                {"input_log", "Input log: the demo's keys, clicks and wheel as it plays", "Input log: the demo's keys, clicks and wheel", false, LOGGING},
                {"click_marks", "Clicks: a ring where each click lands (blue left, orange right)", "Clicks: a ring where each click lands", true, LOGGING},
                // (Off: no red notice while a playback is out of step; the log panel's line still says so.)
                {"out_of_step_notice", "Out of step: a red notice while the game may differ from the run",
                 "Out of step: a red notice while it lasts", true, LOGGING},
                {"prepare_demos", "Quick seeks anywhere: a demo runs through once as it opens", nullptr, true, SEEKS},
                {"verify_report", "VERIFY: a report folder always (else only if not verified)", nullptr, false, SEEKS},
                {"pause_frame", "A shimmering frame while you pause the demo", "A shimmering frame while you pause the demo", true, FLOW},
                {"skip_idle", "Idle stretches: 5 s with no key, click or hit on either ship",
                 "Idle stretches: 5 s with no key, click or hit on either ship", false, SKIPS},
                {"skip_events", "Events: just before each choice", "Events: just before each choice", false, SKIPS},
                {"skip_screens", "Store, ship's screens, map: before each buy, sale, upgrade",
                 "Store, ship's screens, map: before each buy, sale, upgrade", false, SKIPS},
                {"skip_pauses", "Pauses: as if every order was given without one", "Pauses: as if every order was given without one", false, SKIPS},
                {"skip_jumps", "Jumps: the ship's flight from beacon to beacon", "Jumps: the ship's flight from beacon to beacon", false, SKIPS},
                // (The travel bars: Mike Hopley's earlier work, Zeso Dzleasa's idea; the rooms' oxygen also Zeso Dzleasa's.)
                {"travel_bars", "Weapon timing: shot flight progress", "Weapon timing: shot flight progress", true, AUX},
                {"room_oxygen", "Oxygen: each room's below full, in percent (O switches)",
                 "Oxygen: each room's below full, in percent (O)", true, AUX},
                {"record", "Record every run (its demo, in DEMOS)", nullptr, true, PLAYING},
            };
            Windows::CheckBox checks[COUNT];
            // The fast forward's two drop-down lists, under the skips (Player's g_ffSpeed, g_ffLead, g_ffAll): how it
            // goes, at once or at a speed; how much of the player's own play before each decision is shown at most, or
            // all of it at the speed ("Everything": nothing skipped, which at 1x would be no fast forward at all, so the
            // two can't be picked together). The step: how far Left and Right, the player bar's -1S and +1S go (Player's
            // g_stepTicks; their labels say it).
            static const int CHOICES = 3, STEP = 2;   // (0, 1: the fast forward's)
            struct ChoiceOption
            {
                const char *key, *label, *byDefault;
            };
            const ChoiceOption choiceOptions[CHOICES] = {
                {"ff_speed", "Fast forward:", "1"},
                {"ff_lead", "Shown before each decision: (Max.)", "1"},
                {"step", "Step back and on (Left, Right):", "1"},
            };
            Windows::Choice choices[CHOICES];
            Windows::Button defaults, close;
            const bool watching;

            explicit Options(bool whileWatching = false) : watching(whileWatching)
            {
                for (int i = 0; i < COUNT; ++i)
                {
                    checks[i].name = std::string("option:") + options[i].key;
                    checks[i].label = watching && options[i].now ? options[i].now : options[i].label;
                    if (WebSeeks(i)) checks[i].label = "Quick seeks (from the next demo on; slow in the browser)";
                    std::string value = Setting(options[i].key);
                    checks[i].on = value.empty() ? ByDefault(i) : value == "on";
                    bool now = false;
                    if (watching && options[i].now && Player::WatchOption(options[i].key, now)) checks[i].on = now;
                }
                choices[0].items = {{"skip", "Skipped at once"}, {"1", "At 1x speed"}, {"2", "At 2x speed"},
                                    {"4", "At 4x speed"}, {"8", "At 8x speed"}, {"16", "At 16x speed"}};
                choices[1].items = {{"0.5", "Half a second"}, {"1", "1 second"}, {"2", "2 seconds"}, {"3", "3 seconds"},
                                    {"5", "5 seconds"}, {"10", "10 seconds"}, {"all", "Everything"}};
                choices[STEP].items = {{"1f", "1 frame"}, {"10f", "10 frames"}, {"1", "1 second"}, {"2", "2 seconds"}, {"5", "5 seconds"}};
                for (int i = 0; i < CHOICES; ++i)
                {
                    choices[i].name = std::string("option:") + choiceOptions[i].key;
                    std::string value = Setting(choiceOptions[i].key);
                    if (watching) Player::WatchChoice(choiceOptions[i].key, value);
                    choices[i].Set(value.empty() ? choiceOptions[i].byDefault : value);
                }
                defaults.name = "defaults";
                defaults.label = "DEFAULTS";
                close.name = "close";
                close.label = "CLOSE";
            }

            // DEFAULTS: every option the window shows as it is by default, the profile's settings with them (and the
            // demo's at once while watching).
            void Defaults()
            {
                int changed = 0;
                for (int i = 0; i < COUNT; ++i)
                {
                    if (!Shown(i) || checks[i].on == ByDefault(i)) continue;
                    checks[i].on = ByDefault(i);
                    SetSetting(options[i].key, checks[i].on ? "on" : "off");
                    if (watching) Player::SetWatchOption(options[i].key, checks[i].on);
                    ++changed;
                }
                for (int i = 0; i < CHOICES; ++i)
                {
                    choices[i].open = false;
                    if (choices[i].Value() == choiceOptions[i].byDefault) continue;
                    choices[i].Set(choiceOptions[i].byDefault);
                    Choose(i);
                    ++changed;
                }
                Log("Browser: options: the defaults, %d changed%s", changed, watching ? " (while watching)" : "");
            }

            // The drop-down lists `from` to before `to`, from `row` down (a line each, its label then the list, the lists
            // in line); `row` after them.
            void RenderChoices(float x, float &row, int from, int to)
            {
                const GL_Color soft = Rgb(220, 224, 230);
                float labelW = 0.f;
                for (int i = from; i < to; ++i) labelW = std::max(labelW, (float)freetype::easy_measureWidth(12, choiceOptions[i].label));
                // (Skipped at once, nothing of the player's play before a decision is shown: its list greyed. At 1x,
                // "Everything" would skip nothing at all, so neither can be picked with the other.)
                choices[1].enabled = choices[0].Value() != "skip";
                choices[0].off.clear();
                choices[1].off.clear();
                if (choices[1].Value() == "all") choices[0].off.push_back("1");
                if (choices[0].Value() == "1") choices[1].off.push_back("all");
                for (int i = from; i < to; ++i)
                {
                    Text(x, row + 7.f, choiceOptions[i].label, choices[i].enabled ? soft : Rgb(110, 114, 120));
                    choices[i].Render(x + labelW + 14.f, row, 190.f);
                    row += 36.f;
                }
            }

            void RenderChoiceLists()
            {
                for (Windows::Choice &c : choices) c.RenderList();
            }

            std::string Name() const override { return watching ? "watch options" : "options"; }

            bool Shown(int i) const { return !watching || options[i].now || WebSeeks(i); }

            // The web player's watching OPTIONS (the only ones it has: the page keeps what they say for the next demo)
            // have the quick seeks too, for the next demo; there they are off unless switched on (Player's QuickSeeks).
            bool WebSeeks(int i) const { return watching && Web::ViewOnly() && std::strcmp(options[i].key, "prepare_demos") == 0; }
            bool ByDefault(int i) const { return Web::ViewOnly() && std::strcmp(options[i].key, "prepare_demos") == 0 ? false : options[i].byDefault; }

            // A section's options, from `row` down (`pitch` px each); `row` after them.
            void RenderSection(Section section, float x, float &row, float pitch = 34.f)
            {
                for (int i = 0; i < COUNT; ++i)
                {
                    if (options[i].section != section || !Shown(i)) continue;
                    checks[i].Render(x, row);
                    row += pitch;
                }
            }

            void Render() override
            {
                static const char *const SUBTITLES[SECTIONS] = {"View", "Logs", "Seeks and VERIFY", "Flow and pauses",
                                                                "Autoskip and fast forward, as the demo comes to them (S skips by hand):",
                                                                "Auxiliary info", ""};
                const GL_Color soft = Rgb(178, 186, 196);
                if (watching)
                {
                    // (Two columns: what is shown on the left, the flow on the right. The web player's a row taller,
                    // for its quick seeks under Seeks.)
                    const float extra = Web::ViewOnly() ? 31.f : 0.f;
                    const float w = 1100.f, h = 520.f + extra, x = std::floor((1280.f - w) / 2.f), y = 90.f - std::floor(extra / 2.f),
                                left = x + 30.f, right = x + 30.f + 520.f;
                    Style::Dialog(x, y, w, h, "OPTIONS");
                    float row = y + 34.f;
                    Text(left, row, "For this demo now, and the next ones", soft);
                    row += 30.f;
                    const float top = row;
                    for (Section s : {VIEW, LOGGING, AUX})
                    {
                        Text(left, row, SUBTITLES[s], soft);
                        row += 24.f;
                        RenderSection(s, left + 10.f, row, 31.f);
                        row += 6.f;
                    }
                    row = top;
                    for (Section s : {FLOW, SKIPS, SEEKS})
                    {
                        Text(right, row, s == SKIPS ? "Autoskip and fast forward (S skips by hand)" : s == SEEKS ? "Seeks" : SUBTITLES[s], soft);
                        row += 24.f;
                        RenderSection(s, right + 10.f, row, 31.f);
                        if (s == SKIPS) RenderChoices(right + 10.f, row, 0, STEP);
                        if (s == SEEKS) RenderChoices(right + 10.f, row, STEP, CHOICES);
                        row += 6.f;
                    }
                    defaults.Render(x + w - 30.f - 130.f - 14.f - 130.f, y + h - 56.f, 130.f, 34.f);
                    close.Render(x + w - 30.f - 130.f, y + h - 56.f, 130.f, 34.f);
                    RenderChoiceLists();   // (over the rest)
                    CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
                    return;
                }
                const float column = 560.f, w = 1200.f, h = 646.f, x = std::floor((1280.f - w) / 2.f), y = 37.f;
                Style::Dialog(x, y, w, h, "OPTIONS");
                const float left = x + 30.f, right = x + 30.f + column + 30.f;
                float row = y + 34.f;
                Style::SectionLabel(left, row, "WATCHING DEMOS");
                row += 34.f;
                const float top = row;
                for (Section s : {VIEW, LOGGING, SEEKS, AUX})
                {
                    Text(left, row, SUBTITLES[s], soft);
                    row += 24.f;
                    RenderSection(s, left + 10.f, row);
                    if (s == SEEKS) RenderChoices(left + 10.f, row, STEP, CHOICES);
                    row += 8.f;
                }
                row = top;
                Text(right, row, SUBTITLES[FLOW], soft);
                row += 24.f;
                RenderSection(FLOW, right + 10.f, row);
                Text(right + 10.f, row + 2.f, SUBTITLES[SKIPS], soft);
                row += 26.f;
                RenderSection(SKIPS, right + 20.f, row);
                RenderChoices(right + 20.f, row, 0, STEP);
                row += 18.f;
                Style::SectionLabel(right, row, "PLAYING");
                row += 34.f;
                RenderSection(PLAYING, right + 10.f, row);
                defaults.Render(x + w - 30.f - 130.f - 14.f - 130.f, y + h - 64.f, 130.f, 34.f);
                close.Render(x + w - 30.f - 130.f, y + h - 64.f, 130.f, 34.f);
                RenderChoiceLists();   // (over the rest)
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Click(int x, int y) override
            {
                // (An open list takes the click first: an item picked, or the list closed.)
                for (int i = 0; i < CHOICES; ++i)
                {
                    if (!choices[i].open) continue;
                    bool changed = false;
                    choices[i].Click(x, y, changed);
                    if (changed) Choose(i);
                    return;
                }
                if (close.Hit(x, y))
                {
                    Close();
                    return;
                }
                if (defaults.Hit(x, y))
                {
                    Defaults();
                    return;
                }
                for (int i = 0; i < COUNT; ++i)
                {
                    if (!Shown(i) || !checks[i].Toggle(x, y)) continue;
                    SetSetting(options[i].key, checks[i].on ? "on" : "off");
                    Log("Browser: options: %s %s%s", options[i].key, checks[i].on ? "on" : "off", watching ? " (while watching)" : "");
                    if (watching) Player::SetWatchOption(options[i].key, checks[i].on);
                    return;
                }
                for (int i = 0; i < CHOICES; ++i)
                {
                    bool changed = false;
                    if (choices[i].Click(x, y, changed)) return;   // (opened)
                }
            }

            // A drop-down list's new choice: the profile's setting, and the demo's at once while watching.
            void Choose(int i)
            {
                const std::string value = choices[i].Value();
                SetSetting(choiceOptions[i].key, value);
                Log("Browser: options: %s %s%s", choiceOptions[i].key, value.c_str(), watching ? " (while watching)" : "");
                if (watching) Player::SetWatchChoice(choiceOptions[i].key, value);
            }

            void Key(int key) override
            {
                // (Escape with a list open closes the list.)
                for (Windows::Choice &c : choices)
                {
                    if (c.open && key == 27)
                    {
                        c.open = false;
                        return;
                    }
                }
                if (key == 27 || key == 13 || key == 271) Close();
            }
        };

        void OpenOptions() { Windows::Open(new Options()); }
        void OpenWatchOptions() { Windows::Open(new Options(true)); }

    }
}

HOOK_METHOD_PRIORITY(MainMenu, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MainMenu::OnRender -> Begin (RewindBrowser.cpp)\n")
    Rewind::Menu::BeforeRender();
    super();
    Rewind::Menu::Render();
    Rewind::Cycle::RenderHangar();
    Rewind::Data::MenuShown();   // (a demo of other rules was left: back to the game file of before)
}

// FTL's buttons, drawn: the main menu's STATS is followed by Rewind's own items (Menu::AfterButton), in the menu's
// own layer: behind whatever FTL draws over its menu afterwards.
HOOK_METHOD_PRIORITY(Button, OnRender, -9000, () -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> Button::OnRender -> Begin (RewindBrowser.cpp)\n")
    super();
    Rewind::Menu::AfterButton(this);
}

// FTL's menu buttons where Rewind's fit among them, each time the menu opens.
HOOK_METHOD_PRIORITY(MainMenu, Open, -9000, () -> bool)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MainMenu::Open -> Begin (RewindBrowser.cpp)\n")
    bool result = super();
    Rewind::Menu::Place(*this);
    Rewind::Data::MenuOpened();   // (an incomplete ftl.dat: said once)
    return result;
}

// Into the Breach's button: FTL opens its store page in a web browser. Not under a Rewind window or from a watched
// demo's click.
HOOK_METHOD_PRIORITY(MainMenu, MouseClick, -9000, (int x, int y) -> void)
{
    LOG_HOOK("HOOK_METHOD_PRIORITY -> MainMenu::MouseClick -> Begin (RewindBrowser.cpp)\n")
#ifndef __linux__
    bool kept = Rewind::Windows::IsOpen() || Rewind::Player::Watching();
    if (kept && itbButtonActive && itbButton.bHover) return;
#endif
    // Continue with a run saved under other rules than the game plays now: refused (FTL would read ships, weapons
    // and events by names this data may lack).
    const auto &onContinue = continueButton.hitbox;
    const bool continued = continueButton.bHover || (x >= onContinue.x && x < onContinue.x + onContinue.w && y >= onContinue.y && y < onContinue.y + onContinue.h);
    if (continueButton.bActive && continued && !Rewind::Windows::IsOpen() && !Rewind::Player::Watching() &&
        Rewind::Input::GetMode() != Rewind::Input::Mode::Play)
    {
        const std::string file = Rewind::Data::RunOf(FileHelper::getSaveFile());
        if (!file.empty())
        {
            Rewind::Log("Data: Continue refused: the run was saved with %s, under other rules than the game plays", file.c_str());
            Rewind::Windows::ShowNotice("CONTINUE",
                                        "This run was saved with " + file + ", whose rules are others than the game plays now: it "
                                        "can't be continued here. PROFILES, GAME FILES: LOAD " + file + ", then CONTINUE. A new run replaces it.",
                                        {"OK"});
            return;
        }
    }
    super(x, y);
}
