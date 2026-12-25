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
// the source (the profile, or the external folder) is a column. The columns: the date, the play time (real time from the briefing's
// Continue, pauses and the time between sessions too: a won run's is its speedrun time), the demo's length (all of it), the
// player, the comment's start, the ship, the score, the result, the status (all of the run, part of it, or a run that
// goes on), the sector reached, and whether the player paused; on request also the difficulty, the run's seed and the
// file's name. COLUMNS says which are shown, and in which order. A click on a column's head sorts by it (again: the
// other way round); the search field finds a text in one column or in all of them (the whole comment, the demo's
// notes and the file's name too); a click on a row picks it, WATCH (or a second click on it, or Enter) watches it; a
// right click opens its menu (its folder, another profile, the Recycle Bin). Nothing here changes a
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
        enum Column { DATE, SOURCE, TITLE, PLAY_TIME, DEMO, PLAYER, COMMENT, FROM, AT, PLAYED, SHIP_NAME, SHIP, SCORE, RESULT, STATUS,
                      SECTOR, PAUSED, DIFFICULTY, RULES, SEED, FILE_NAME, COLUMNS };
        // (As the site has them: a run's demos; fragments, a REWIND's play kept; clips, a stretch of a demo's own play.)
        enum Tab { DEMOS_TAB, FRAGMENTS_TAB, CLIPS_TAB, TABS };
        static const char *const TAB_TITLES[TABS] = {"DEMOS", "FRAGMENTS", "CLIPS"};
        static const char *const TAB_NAMES[TABS] = {"demos", "fragments", "clips"};   // (placed as "tab:<name>")
        static const int D = 1 << DEMOS_TAB, F = 1 << FRAGMENTS_TAB, C = 1 << CLIPS_TAB;
        struct ColumnInfo
        {
            const char *head, *name;
            float width;           // (the comment's: what the others leave)
            bool numeric, optional;   // (optional: shown only once COLUMNS says so)
            int tabs;              // the tabs it is a column of
        };
        static const ColumnInfo INFO[COLUMNS] = {
            {"DATE", "date", 116.f, true, false, D | F | C},           {"SOURCE", "source", 150.f, false, false, D | F | C},
            {"TITLE", "title", 150.f, false, false, F | C},
            {"PLAY TIME", "playtime", 80.f, true, false, D},           {"DEMO", "demo", 62.f, true, false, D},
            {"PLAYER", "player", 96.f, false, false, D | F | C},         {"COMMENT", "comment", 0.f, false, false, D | F | C},
            {"FROM", "from", 116.f, false, false, F | C},              {"AT", "at", 62.f, true, false, F | C},
            {"PLAYED", "played", 70.f, true, false, F | C},             {"SHIP NAME", "shipname", 110.f, false, false, D | F | C},
            {"SHIP", "ship", 92.f, false, false, D | F | C},           {"SCORE", "score", 66.f, true, false, D},
            {"RESULT", "result", 72.f, false, false, D},               {"STATUS", "status", 92.f, false, false, D},
            {"SECTOR", "sector", 62.f, true, false, D | F | C},        {"PAUSED", "paused", 64.f, false, false, D},
            {"DIFFICULTY", "difficulty", 72.f, true, true, D | F | C}, {"RULES", "rules", 62.f, false, false, D | F | C},
            {"SEED", "seed", 84.f, true, true, D | F | C},
            {"FILE", "file", 220.f, false, true, D | F | C},
        };
        // A column's width as the mouse sets it (the line between two heads, dragged): no narrower, and the comment,
        // which takes what the others leave, keeps this much.
        static const float MIN_COLUMN = 30.f, MAX_COLUMN = 600.f, MIN_COMMENT = 76.f;
        static const float BX = 40.f, BY = 70.f, BW = 1200.f, BH = 600.f;
        static const float LX = BX + 30.f, LW = BW - 60.f, LIST_Y = BY + 104.f, ROW_H = 24.f;
        static const int ROWS = 16;
        static const int FONT = 10;

        static GL_Color Rgb(int r, int g, int b, float a = 1.f) { return GL_Color(r / 255.f, g / 255.f, b / 255.f, a); }

        // A file's size as the report's page says it: whole KB, from 1000 of them on MB with a decimal.
        static std::string FileSize(uint64_t bytes)
        {
            char text[32];
            if (bytes < 1000u * 1024u) std::snprintf(text, sizeof(text), "%u KB", (unsigned)std::max<uint64_t>(1, (bytes + 512) / 1024));
            else std::snprintf(text, sizeof(text), "%.1f MB", (double)bytes / 1048576.0);
            return text;
        }

        static void Text(float x, float y, const std::string &text, const GL_Color &color)
        {
            CSurface::GL_SetColor(color);
            freetype::easy_print(FONT, x, y, text);
        }

        // ... cut where it is wider than its room, the whole of it shown under the mouse.
        static void FitText(float x, float y, const std::string &text, float width, const GL_Color &color)
        {
            CSurface::GL_SetColor(color);
            Windows::PrintFit(FONT, x, y, text, width);
        }

        // The line left of the buttons under the list, whole: on one line where that holds it, else on as many as
        // it needs (two to four), around the buttons' middle and not above `top`.
        static void Note(float x, float middle, float top, float width, const std::string &text, const GL_Color &color)
        {
            if (width <= 0.f) return;
            CSurface::GL_SetColor(color);
            const size_t lines = Style::Wrap(FONT, text, width, 4).size();
            const float height = Style::LineHeight(FONT) + Style::LinePitch(FONT) * (float)(std::max<size_t>(1, lines) - 1);
            const float y = lines <= 1 ? middle - 5.f : std::max(top, std::floor(middle - height / 2.f) - 1.f);
            Windows::PrintWrapped(FONT, x, y, text, width, 4);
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
            bool longer;                   // the comment has more than the cell's one line
            std::string all;               // every cell, the whole comment and the file's name, in lower case
        };

        static double Number(const std::string &text) { return text.empty() ? -1.0 : std::atof(text.c_str()); }
        static const char *const CURRENT_RUN = "Current run";   // (the comment of a run saved for Continue)

        // `place`: "Profile: <its name>", or the external folder's ("External", "External: <subfolder>").
        static Row MakeRow(const Library::Summary &s, const std::string &place)
        {
            Row r;
            r.s = s;
            for (double &key : r.keys) key = -1.0;
            r.cells[SOURCE] = place;
            r.cells[FILE_NAME] = s.file;
            double start = UtcSeconds(s.Meta("start"));
            r.cells[DATE] = LocalDate(start);
            r.keys[DATE] = start;
            // The play time: real time from the briefing's Continue (the timer's start) to the flagship's end or the
            // run's loss (its stop), or the demo's end (Index::RunTimer): a won run's is its speedrun time.
            double ticks = Number(s.Meta("ticks")), from = Number(s.Meta("timer_start")), to = Number(s.Meta("timer_stop"));
            if (from >= 0.0 && ticks >= from)
            {
                r.keys[PLAY_TIME] = ((to >= from ? to : ticks) - from + std::max(0.0, Number(s.Meta("timer_away")))) * 1000.0 / Tick::RATE;
                r.cells[PLAY_TIME] = Duration(r.keys[PLAY_TIME]);
            }
            // The demo's length: all its ticks, as the time line has them (a fragment's or clip's: PLAYED).
            const double demo = s.Meta("result") == "fragment" ? -1.0 : ticks;
            r.cells[DEMO] = demo < 0.0 ? std::string() : Duration(demo * 1000.0 / Tick::RATE);
            r.keys[DEMO] = demo;
            r.cells[PLAYER] = s.Meta("player");
            std::string comment = s.Meta("comment");
            r.cells[COMMENT] = comment.substr(0, comment.find('\n'));
            r.longer = comment.find_first_not_of(" \r\n", std::min(comment.size(), r.cells[COMMENT].size())) != std::string::npos;
            // (A run still going on, saved for Continue: a comment of its own until it ends and gets the player's.)
            if (r.cells[COMMENT].empty() && !r.longer && StatusOf(s) == IN_PROGRESS) r.cells[COMMENT] = CURRENT_RUN;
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
            // (The rules the run was played by: FTL's own, or a mod's. A demo of before 0.6 doesn't say.)
            const std::string data = s.Head("data");
            r.cells[RULES] = data.empty() ? "" : data == "vanilla" ? "Vanilla" : "Modded";
            r.cells[SEED] = s.Meta("run_seed");
            r.keys[SEED] = Number(r.cells[SEED]);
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
        static int g_runOver = 0;              // the windows of this kind open (one, or none)
        bool RunOverOpen() { return g_runOver > 0; }

        struct RunOver : Windows::Window
        {
            std::string summary;               // what the run was, in a line
            Windows::TextEdit name, comment;
            Windows::Button skip, save;
            Windows::TextEdit *focus = nullptr;

            ~RunOver() override { --g_runOver; }
            RunOver()
            {
                ++g_runOver;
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
                FitText(x + 30.f, y + 28.f, summary, w - 60.f, light);
                Text(x + 30.f, y + 58.f, "PLAYER", soft);
                name.Render(x + 30.f, y + 74.f, 300.f, 34.f, focus == &name);
                Text(x + 30.f, y + 122.f, "COMMENT", soft);
                comment.Render(x + 30.f, y + 138.f, w - 60.f, 190.f, focus == &comment);
                Text(x + 30.f, y + h - 58.f, "The demo is kept either way.", soft);
                Text(x + 30.f, y + h - 40.f, "It can't be changed afterwards.", soft);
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
                Input::NoteMeta();   // (the demo isn't written yet: a game that dies now leaves it with them)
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
                FitText(x + 30.f, y + 28.f, summary, w - 60.f, light);
                Text(x + 30.f, y + 50.f, "Keep its demo, with your name and a comment? DELETE throws it away.", soft);
                Text(x + 30.f, y + 80.f, "PLAYER", soft);
                name.Render(x + 30.f, y + 96.f, 300.f, 34.f, focus == &name);
                Text(x + 30.f, y + 144.f, "COMMENT", soft);
                comment.Render(x + 30.f, y + 160.f, w - 60.f, 190.f, focus == &comment);
                Text(x + 30.f, y + h - 50.f, "The demo can't be changed afterwards.", soft);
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
            double ticks = std::atof(get("ticks").c_str()) + std::atof(get("timer_away").c_str());
            double from = get("timer_start").empty() ? -1.0 : std::atof(get("timer_start").c_str());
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
                FitText(x + 30.f, y + 28.f, summary, w - 60.f, light);
                Text(x + 30.f, y + 58.f, "PLAYER", soft);
                player.Render(x + 30.f, y + 74.f, 220.f, 34.f, focus == &player);
                Text(x + 270.f, y + 58.f, "TITLE", soft);
                title.Render(x + 270.f, y + 74.f, w - 300.f, 34.f, focus == &title);
                Text(x + 30.f, y + 122.f, "COMMENT", soft);
                comment.Render(x + 30.f, y + 138.f, w - 60.f, 190.f, focus == &comment);
                const float keepX = x + w - 30.f - 140.f, backX = keepX - 12.f - 120.f, discardX = backX - 12.f - 120.f;
                Text(x + 30.f, y + h - 50.f, clip ? "In DEMOS, under CLIPS." : "In DEMOS, under FRAGMENTS.", soft);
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
            enum Page { RUN, SECTORS, SHIP_PAGE, ITEMS, SHOTS, MOMENTS, PAGES };
            typedef std::vector<std::pair<std::string, std::string>> Rows;
            struct Line
            {
                std::string sector, kind, type, what, supply;
                std::string name;        // as the summary has it ("crew human Bob")
                int amount = 0, scrap = 0;
                int tone = 0;            // 1: it came, -1: it went
            };
            static const int SECTOR_COLUMNS = 14;
            const std::string file;
            Rows run, demo, counters, ship;
            std::string comment;         // the player's, whole
            std::vector<std::string> below;                  // under the counters: what the scrap went to, the fights, the dives
            std::vector<std::vector<std::string>> sectors;   // a row each, its cells
            std::string ofCeiling;                           // how much of all its maps' scrap the run took
            std::string upgrades;
            std::vector<Line> lines;
            // The fights' shots over the whole run (Fights, from the demo's log; since 0.73): what came at the player's ship
            // [0] and at the enemies' [1] by weapon, and those that the ships shot, summed up. The close calls, a row each.
            bool counted = false;
            std::vector<Fights::Weapon> weapons[2];
            Fights::Weapon shots[2];
            struct Moment
            {
                uint32_t tick;
                std::string time, sector, what, enemy;
            };
            std::vector<Moment> moments;
            std::function<void(uint32_t)> watch;             // the demo, from a tick on
            int page = RUN;
            Style::Box tabs[PAGES];
            Windows::List list, high;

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

            static int Sum(const std::string &numbers)
            {
                int sum = 0;
                for (const std::string &n : Parts(numbers, ',')) sum += std::atoi(n.c_str());
                return sum;
            }

            // "3 in stores, 2 in events": a number and its word each, the zeros left out.
            static std::string Counted(const std::vector<std::pair<int, std::string>> &each)
            {
                std::string all;
                for (const auto &one : each)
                {
                    if (one.first > 0) all += (all.empty() ? "" : ", ") + std::to_string(one.first) + " " + one.second;
                }
                return all;
            }

            // A crew line's species, "crew human " ("" for another line).
            static std::string Species(const std::string &name)
            {
                if (name.compare(0, 5, "crew ") != 0) return std::string();
                return name.substr(0, std::min(name.size(), name.find(' ', 5)) + 1);
            }

            // What the scrap went to: the summary's eight lists put together ("" for a demo without them, of before 0.67).
            enum Spending { STORES, UPGRADES, REPAIRS, EVENTS, SPENDINGS };
            static bool Spent(const Library::Summary &s, int on[SPENDINGS])
            {
                static const struct { const char *key; Spending on; } LISTS[] = {
                    {"sector_spent_systems", STORES},    {"sector_spent_equipment", STORES}, {"sector_spent_crew", STORES},
                    {"sector_spent_supplies", STORES},   {"sector_spent_upgrades", UPGRADES}, {"sector_spent_reactor", UPGRADES},
                    {"sector_spent_repair", REPAIRS},    {"sector_spent_events", EVENTS}};
                bool any = false;
                for (const auto &list : LISTS)
                {
                    const std::string numbers = s.Meta(list.key);
                    any = any || !numbers.empty();
                    on[list.on] += Sum(numbers);
                }
                return any;
            }

            // What came and went: "<sector> <kind> <scrap> <name>" a line; supplies bought one after another added up.
            // Returns how many renamings it found in a demo of before 0.72 (FindRenames).
            int ReadLines(const Library::Summary &s)
            {
                bool renames = false;
                for (const std::string &item : Parts(s.Meta("items"), '\n'))
                {
                    const size_t a = item.find(' '), b = a == std::string::npos ? a : item.find(' ', a + 1), c = b == std::string::npos ? b : item.find(' ', b + 1);
                    if (c == std::string::npos) continue;
                    Line line;
                    line.sector = item.substr(0, a);
                    line.kind = item.substr(a + 1, b - a - 1);
                    line.scrap = std::abs(std::atoi(item.c_str() + b + 1));
                    const std::string name = line.name = item.substr(c + 1);
                    line.tone = line.kind == "bought" || line.kind == "gained" || line.kind == "cloned" ? 1
                              : line.kind == "lost" || line.kind == "died" || line.kind == "dismissed" || line.kind == "left" ? -1 : 0;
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
                        // ("crew human Mannis -> Bob", renamed; what was left behind for want of room. Since 0.72.)
                        const size_t to = line.kind == "renamed" ? name.find(" -> ") : std::string::npos;
                        line.what = to == std::string::npos ? Capital(Player::ItemTitle(name)) : Renamed(name.substr(0, to), name.substr(to + 4));
                        if (line.kind == "left")
                        {
                            line.kind = "left behind";
                            line.what += " (no room)";
                        }
                        // (One came as one of its kind went: perhaps a renaming, in a demo of before 0.72.)
                        renames = renames || (!lines.empty() && (line.kind == "dismissed" || line.kind == "lost") && !Species(name).empty() &&
                                              (lines.back().kind == "gained" || lines.back().kind == "bought") && Species(lines.back().name) == Species(name));
                    }
                    lines.push_back(line);
                }
                const int paired = renames ? FindRenames(s.path) : 0;
                for (Line &line : lines)
                {
                    if (line.supply.empty()) continue;
                    line.what = Capital(line.supply) + " " + std::to_string(line.amount);
                    if (line.supply != "hull" || line.kind != "bought") continue;
                    line.kind = "repaired";
                    line.type = "Ship";
                }
                return paired;
            }

            void ReadFights(const Library::Summary &s)
            {
                counted = std::atof(s.Head("rewind").c_str()) >= 0.73 - 1e-9;
                const std::vector<Index::Mark> marks = Index::ReadMarks(s.path);
                const uint32_t start = (uint32_t)std::max(0, std::atoi(s.Meta("timer_start").c_str()));
                std::string enemy;
                for (const Index::LogLine &line : Index::ReadLog(s.path))
                {
                    if (line.kind == Index::LOG_FOUGHT) enemy = line.text.substr(0, line.text.find('\n'));
                    if (line.kind != Index::LOG_SHOTS && line.kind != Index::LOG_MOMENT) continue;
                    counted = true;
                    if (line.kind == Index::LOG_SHOTS)
                    {
                        for (const Fights::Weapon &w : Fights::Read(line.text))
                        {
                            Fights::Add(weapons[w.target], w);
                            if (w.side == 1 - w.target) Fights::Add(shots[w.target], w);
                        }
                        continue;
                    }
                    Moment m;
                    m.tick = line.tick - std::min(line.tick, Fights::Ago(line.text));
                    m.time = Duration((m.tick - std::min(m.tick, start)) * 1000.0 / Tick::RATE);
                    for (const Index::Mark &mark : marks)
                    {
                        if (mark.tick <= m.tick && mark.kind == Index::SECTOR) m.sector = std::to_string(mark.value);
                    }
                    m.what = Fights::Words(line.value, line.text);
                    if (!enemy.empty()) m.enemy = Fights::EnemyTitle(enemy);
                    moments.push_back(m);
                }
                for (std::vector<Fights::Weapon> &of : weapons)
                {
                    std::stable_sort(of.begin(), of.end(), [](const Fights::Weapon &a, const Fights::Weapon &b) {
                        if ((a.side == 3) != (b.side == 3)) return b.side == 3;   // (what no shot did, last)
                        return a.hull != b.hull ? a.hull > b.hull : a.shots > b.shots;
                    });
                }
                high.name = "moment";
                high.rowHeight = 24.f;
                high.count = (int)moments.size();
                Log("Browser: DETAILS: our shots %d, %d hits, %.1f expected, luck %d; the enemy's %d, %d hits, %.1f expected, luck %d; %d and %d weapons; %d highlights",
                    shots[1].rolled, shots[1].rolled - shots[1].evaded, Fights::Expected(shots[1]), Fights::Luck(shots[1]), shots[0].rolled, shots[0].rolled - shots[0].evaded,
                    Fights::Expected(shots[0]), Fights::Luck(shots[0]),
                    (int)weapons[1].size(), (int)weapons[0].size(), (int)moments.size());
            }

            Details(const Row &r, std::function<void(uint32_t)> play) : file(r.s.file), watch(play)
            {
                const Library::Summary &s = r.s;
                ReadFights(s);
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
                // (Since 0.72 with how long, in fights and outside them.)
                const double fought = number("paused_fight") * 1000.0 / Tick::RATE, calm = number("paused_calm") * 1000.0 / Tick::RATE;
                Add(run, "Paused", meta("paused") == "1" ? "yes" + (meta("pauses").empty() ? std::string() : " (" + meta("pauses") + (meta("pauses") == "1" ? " time)" : " times)")) +
                                                               (fought + calm > 0.0 ? ", " + Duration(fought) + " in fights and " + Duration(calm) + " outside" : std::string())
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
                comment = meta("comment");

                // The demo: its file, what made it, the game file it was recorded with.
                Add(demo, "File", s.file);
                Add(demo, "Size", FileSize(s.size));
                Add(demo, "FTL: Rewind", s.Head("rewind") + (s.Head("build").empty() ? std::string() : " (" + s.Head("build") + ")"));
                Add(demo, "Game", s.Head("game"));
                Add(demo, "Platform", s.Head("platform"));
                const std::string data = s.Head("data");
                Add(demo, "Game file", meta("game_file").empty() ? "the game's own ftl.dat" : meta("game_file"));
                // (The rules' fingerprint decides where the demo plays and whether the site takes it; a game file of the
                // same rules, with other pictures or sounds, has another checksum only.)
                Add(demo, "Rules", data.empty() || data == "vanilla" ? "Vanilla"
                                   : "Modded, fingerprint " + (data.compare(0, 8, "content-") == 0 ? data.substr(8) : data));
                Add(demo, "File checksum", meta("game_file_sha"));
                Add(demo, "Mods", meta("game_mods"));

                const int paired = summary ? ReadLines(s) : 0;
                if (summary)
                {
                    static const char *const COUNTERS[][2] = {
                        {"ships_defeated", "Ships defeated"}, {"beacons_explored", "Beacons explored"}, {"scrap_collected", "Scrap collected"},
                        {"crew_hired", "Crew hired"},         {"jumps", "Jumps"},                       {"fights", "Fights"},
                        {"stores", "Stores"},                 {"events", "Events"},                     {"choices", "Choices"},
                        {"scrap_spent", "Spent in stores"},   {"scrap_sold", "Scrap from sales"},       {"crew_gained", "Crew gained"},
                        {"crew_lost", "Crew lost"},           {"dives", "Dives"},                       {"kills_hull", "Ships destroyed"},
                        {"kills_crew", "Crews killed"}};
                    int on[SPENDINGS] = {};
                    const bool lists = Spent(s, on);
                    // (How the crew went, since 0.72: those killed, the cloned among them back again, those dismissed, those
                    // an event took. In a demo of before, or a fragment of one, they are one number: one sent away "died"
                    // there, and one renamed was gained and dismissed, so the renamings found are taken off both.)
                    const bool told = !meta("systems_start").empty() && meta("log_rules").empty();
                    int died = 0, cloned = 0, dismissed = 0, taken = 0;
                    for (const Line &line : lines)
                    {
                        if (!told || Species(line.name).empty()) continue;
                        died += line.kind == "died" ? 1 : 0;
                        cloned += line.kind == "cloned" ? 1 : 0;
                        dismissed += line.kind == "dismissed" ? 1 : 0;
                        taken += line.kind == "lost" ? 1 : 0;
                    }
                    for (const auto &c : COUNTERS)
                    {
                        const std::string key = c[0];
                        // (An older demo's number has those dismissed in it: its log has them among the dead.)
                        const char *name = key == "crew_lost" && !told && number(c[0]) - paired > 0 ? "Crew lost/dismissed" : c[1];
                        if (key == "scrap_spent" && lists) Add(counters, "Scrap spent", std::to_string(on[STORES] + on[UPGRADES] + on[REPAIRS] + on[EVENTS]));
                        else if (paired > 0 && (key == "crew_gained" || key == "crew_lost")) Add(counters, name, std::to_string(number(c[0]) - paired));
                        else if (key == "crew_lost" && died + dismissed + taken > 0)
                        {
                            if (died > 0) Add(counters, "Crew died", std::to_string(died) + (cloned > 0 ? " (" + std::to_string(cloned) + " cloned)" : std::string()));
                            if (dismissed > 0) Add(counters, "Crew dismissed", std::to_string(dismissed));
                            if (taken > 0) Add(counters, "Crew lost in events", std::to_string(taken));
                        }
                        else Add(counters, name, key == "jumps" ? s.Jumps() : meta(c[0]));
                    }
                    static const char *const SUMS[][2] = {{"sector_damage", "Hull lost"}, {"sector_repaired", "Hull repaired"}};
                    for (const auto &sum : SUMS)
                    {
                        if (!meta(sum[0]).empty()) Add(counters, sum[1], std::to_string(Sum(meta(sum[0]))));
                    }
                    const std::string spent = Counted({{on[STORES], "in stores"}, {on[UPGRADES], "on the ship (upgrades, reactor)"}, {on[REPAIRS], "on repairs"}, {on[EVENTS], "in events"}});
                    if (!spent.empty()) below.push_back("Scrap spent: " + spent + ".");
                    // (How each fight ended, a line each: "<sector> <how> ...". Since 0.72.)
                    static const char *const ENDS[][2] = {{"destroyed", "destroyed"}, {"crew", "crew killed"}, {"fled", "left by a jump"},
                                                          {"escaped", "got away"},    {"peace", "ended in peace"}, {"lost", "lost"}};
                    std::vector<std::pair<int, std::string>> ends;
                    for (const auto &end : ENDS) ends.emplace_back(0, end[1]);
                    Index::Fight last = {};
                    for (const std::string &enemy : Parts(meta("enemies"), '\n'))
                    {
                        const std::vector<std::string> words = Parts(enemy, ' ');
                        if (words.size() < 5) continue;
                        const Index::Fight fight = {words[4], words[1], std::atoi(words[2].c_str()), std::atoi(words[3].c_str())};
                        const bool twice = Index::LeftTwice(last, fight);   // (an older demo's second line for one fight)
                        last = twice ? Index::Fight() : fight;
                        if (twice) continue;
                        for (size_t i = 0; words.size() > 1 && i < ends.size(); ++i) ends[i].first += words[1] == ENDS[i][0] ? 1 : 0;
                    }
                    const std::string fights = Counted(ends);
                    if (!fights.empty()) below.push_back("Fights: " + fights + ".");
                    if (number("dives") > 0)
                    {
                        below.push_back("Dives into the rebels' beacons: " + meta("dives_won") + " won, " + meta("dives_fled") + " fled, " + meta("dives_lost") + " lost" +
                                        (number("dive_streak") > 1 ? "; at most " + meta("dive_streak") + " in a row" : std::string()) + ".");
                    }
                }

                // The sectors: a row each.
                const std::vector<std::string> at = Parts(meta("sector_ticks"), ',');
                if (summary && !at.empty())
                {
                    auto column = [&s](const char *key) { return Parts(s.Meta(key), ','); };
                    auto cell = [](const std::vector<std::string> &of, size_t i) { return i < of.size() ? of[i] : std::string(); };
                    const std::vector<std::string> types = column("sector_types"), scrap = column("sector_scrap"), sold = column("sector_sold"),
                                                   jumps = s.SectorJumps(), fights = column("sector_fights"), dived = column("sector_dives"),
                                                   hull = column("sector_hull"), damage = column("sector_damage"), repaired = column("sector_repaired"),
                                                   ceilings = column("sector_ceiling");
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
                    // (The sectors' times are the demo's, from the timer's start: the last one ends where it stops.)
                    const double start = number("timer_start"), stop = meta("timer_stop").empty() ? number("ticks") : number("timer_stop");
                    const double end = !meta("timer_start").empty() && stop >= start ? stop - start : -1.0;
                    int allHeld = 0, allTook = 0;
                    for (size_t i = 0; i < at.size(); ++i)
                    {
                        const double began = std::atof(at[i].c_str()), ended = i + 1 < at.size() ? std::atof(at[i + 1].c_str()) : end;
                        // (The first and the last are sectors of their own, whatever type the game gives them.)
                        const int which = first + (int)i;
                        // (All the scrap the sector's map held, and how much of it the run took.)
                        // (The sector that a run ended in isn't a whole one: not in the run's share, as on the site.)
                        const int held = std::atoi(cell(ceilings, i).c_str());
                        const bool whole = i + 1 < at.size() || meta("result") == "victory";
                        if (held > 0 && whole)
                        {
                            allHeld += held;
                            allTook += std::atoi(cell(scrap, i).c_str());
                        }
                        const std::string ceiling = held <= 0 ? std::string("-") : std::to_string(held) + " (" +
                                                    std::to_string((int)std::lround(100.0 * std::atoi(cell(scrap, i).c_str()) / held)) + "%)";
                        const std::string name = which == 1 ? "Starting sector" : which == 8 ? "Last Stand"
                                               : cell(types, i).empty() ? std::string() : SectorTitle(cell(types, i));
                        sectors.push_back({std::to_string(which), name,
                                           Duration(began * 1000.0 / Tick::RATE), ended >= began ? Duration((ended - began) * 1000.0 / Tick::RATE) : std::string(),
                                           cell(scrap, i), ceiling, anySpent ? std::to_string(spent[i]) : std::string(), cell(sold, i), cell(jumps, i),
                                           cell(fights, i), cell(dived, i), cell(hull, i), cell(damage, i), cell(repaired, i)});
                    }
                    if (allHeld > 0)
                    {
                        ofCeiling = "The run took " + std::to_string(allTook) + " of the " + std::to_string(allHeld) + " scrap that its maps held (" +
                                    std::to_string((int)std::lround(100.0 * allTook / allHeld)) + "%)" +
                                    (meta("result") == "victory" ? "." : ", its last sector not counted.");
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

                list.name = "item";
                list.rowHeight = 20.f;
                list.count = (int)lines.size();
                Log("Browser: DETAILS of %s: %d facts of the run, %d of the demo, %d counters, %d sectors, %d of the ship, %d lines of what came and went",
                    file.c_str(), (int)run.size(), (int)demo.size(), (int)counters.size(), (int)sectors.size(), (int)ship.size(), (int)lines.size());
                std::string named;
                for (const std::vector<std::string> &sector : sectors) named += (named.empty() ? "" : ", ") + (sector.size() > 1 ? sector[1] : std::string());
                if (!sectors.empty()) Log("Browser: DETAILS: its sectors are %s", named.c_str());
            }

            std::string Name() const override { return "details"; }

            static std::string Renamed(const std::string &from, const std::string &to) { return Player::ItemTitle(from) + " is now called " + to; }

            // The renamings of a demo of before 0.72, whose lines have one gained and one gone: its log says that both were
            // the same moment (Index::Shown); without it, a newcomer and a dismissal to make room look the same.
            int FindRenames(const std::string &path)
            {
                int paired = 0;
                std::vector<std::string> found;   // "crew human Mannis\nBob"
                for (const Index::LogLine &line : Index::Shown(Index::ReadLog(path)))
                {
                    if (line.kind == Index::LOG_RENAMED) found.push_back(line.text);
                }
                for (size_t i = 0; i + 1 < lines.size(); ++i)
                {
                    const std::string species = Species(lines[i].name);
                    if (species.empty() || !(lines[i].kind == "gained" || (lines[i].kind == "bought" && lines[i].scrap == 0))) continue;
                    const std::string to = lines[i].name.substr(std::min(lines[i].name.size(), species.size()));
                    const auto at = std::find(found.begin(), found.end(), lines[i + 1].name + "\n" + to);
                    if (at == found.end()) continue;
                    found.erase(at);
                    lines[i].what = Renamed(lines[i + 1].name, to);
                    lines[i].kind = "renamed";
                    lines[i].tone = 0;
                    lines.erase(lines.begin() + (long)i + 1);
                    ++paired;
                }
                return paired;
            }

            // A text from `y` down, on as many lines as it needs (no further than `low`); where the next one goes.
            static float Wrapped(float x, float y, float width, const std::string &text, const GL_Color &color, float low)
            {
                CSurface::GL_SetColor(color);
                const float height = Windows::PrintWrapped(FONT, x, y, text, width, Room(y, low));
                return y + std::max(20.f, std::ceil(height) + 6.f);
            }

            // How many lines there is room for from `y` down to `low` (one at least).
            static size_t Room(float y, float low) { return (size_t)std::max(1.f, std::floor((low - y) / Style::LinePitch(FONT))); }

            static float Pairs(const Rows &rows, float x, float y, float labelW, float valueW, float pitch, float low)
            {
                for (const auto &row : rows)
                {
                    if (y + 14.f > low) break;
                    Text(x, y, row.first, Rgb(178, 186, 196));
                    FitText(x + labelW, y, row.second, valueW, Rgb(255, 255, 255));
                    y += pitch;
                }
                return y;
            }

            // Green: good for the player; red: bad (the enemy's luck is the player's bad luck).
            static GL_Color LuckColor(int luck, bool theirs)
            {
                if (luck < 0) return Rgb(178, 186, 196);
                if (luck > 25 && luck < 75) return Rgb(255, 255, 255);
                return (luck >= 75) != theirs ? Rgb(140, 255, 130) : Rgb(255, 140, 120);
            }

            // What came at a ship, by weapon.
            void WeaponTable(float x, float y, const std::vector<Fights::Weapon> &of, float low) const
            {
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236), white = Rgb(255, 255, 255);
                static const char *const HEADS[] = {"SHOTS", "EXPECTED", "REAL", "LUCK", "SHIELD", "HULL", "SYSTEMS"};
                static const float COLS[] = {164.f, 210.f, 280.f, 320.f, 414.f, 464.f, 501.f};
                if (of.empty())
                {
                    Text(x, y, "Nothing.", soft);
                    return;
                }
                Text(x + COLS[5], y, "DAMAGE TO", soft);
                y += 16.f;
                Text(x, y, "WEAPON", soft);
                for (int c = 0; c < 7; ++c) Text(x + COLS[c], y, HEADS[c], soft);
                y += 21.f;
                const auto row = [&](const std::string &name, const Fights::Weapon &w, const GL_Color &color) {
                    FitText(x, y, name, (w.shots ? COLS[0] : COLS[4]) - 6.f, color);
                    const auto number = [&](int c, int n, bool always) {
                        if (n || always) Text(x + COLS[c], y, std::to_string(n), n ? white : soft);
                    };
                    const bool shot = w.shots > 0;
                    const int luck = Fights::Luck(w);
                    const Fights::Rates rates = Fights::RatesOf(w.rolled, w.evaded, w.chance, 0);
                    number(0, w.shots, shot);
                    if (shot) Text(x + COLS[1], y, w.rolled ? rates.expected : "-", w.rolled ? white : soft);
                    if (shot) Text(x + COLS[2], y, w.rolled ? rates.real : "-", w.rolled ? white : soft);
                    if (shot) Text(x + COLS[3], y, luck >= 0 ? Fights::LuckWord(luck) : !w.rolled && !w.missed ? "can't miss" : "-", LuckColor(luck, w.target == 0));
                    number(4, w.shield, shot);
                    number(5, w.hull, false);
                    number(6, w.systems, false);
                    y += 20.f;
                };
                const size_t room = (size_t)std::max(1.f, std::floor((low - y) / 20.f)), all = of.size() <= room ? of.size() : room - 1;
                for (size_t i = 0; i < all; ++i) row(Fights::Title(of[i]), of[i], light);
                if (all == of.size()) return;
                Fights::Weapon rest;
                rest.target = of[0].target;
                for (size_t i = all; i < of.size(); ++i) Fights::Add(rest, of[i]);
                row(std::to_string(of.size() - all) + " others", rest, soft);
            }

            void Render() override
            {
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236), white = Rgb(255, 255, 255), gold = Rgb(255, 225, 140),
                               red = Rgb(255, 140, 120), green = Rgb(140, 255, 130);
                const float w = 1200.f, h = 612.f, x = std::floor((1280.f - w) / 2.f), y = 54.f, left = x + 30.f, inner = w - 60.f, bottom = y + h - 84.f;
                static const char *const TITLES[PAGES] = {"RUN", "SECTORS", "SHIP", "CAME AND WENT", "FIGHTS", "HIGHLIGHTS"};
                static const char *const NAMES[PAGES] = {"run", "sectors", "ship", "items", "fights", "highlights"};
                const char *const notCounted = "The shots, the damage and the close calls of a run's fights are in demos recorded with FTL: Rewind 0.73 or later.";
                Frame(x, y, w, h, "");
                const float low = y + h - 58.f;   // (the file's name under it)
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
                    // (The run's facts and its comment, whole, on the left; the counters and the demo on the right: their
                    // lines closer together where there are many.)
                    const float right = left + 580.f, linePitch = Style::LinePitch(FONT);
                    const size_t said = Style::Wrap(FONT, comment, 550.f, 60).size();
                    const float commentH = said == 0 ? 0.f : 40.f + linePitch * (float)said;
                    Style::SectionLabel(left, row, "THE RUN");
                    float at = Pairs(run, left, row + 32.f, 150.f, 400.f, row + 32.f + 21.f * (float)run.size() + commentH <= low ? 21.f : 18.f, low);
                    if (said > 0)
                    {
                        at += 10.f;
                        Style::SectionLabel(left, at, "COMMENT");
                        Wrapped(left, at + 28.f, 550.f, comment, white, low);
                    }
                    at = row;
                    const int half = ((int)counters.size() + 1) / 2;
                    const float needed = 80.f + 21.f * (float)(half + (int)below.size() + (int)demo.size());
                    const float pitch = row + needed <= low ? 21.f : 18.f;
                    if (!counters.empty())
                    {
                        Style::SectionLabel(right, at, "COUNTERS");
                        at += 32.f;
                        for (int i = 0; i < (int)counters.size(); ++i)
                        {
                            const float cx = right + (float)(i / half) * 280.f, cy = at + (float)(i % half) * pitch;
                            Text(cx, cy, counters[i].first, soft);
                            FitText(cx + 150.f, cy, counters[i].second, 120.f, white);
                        }
                        at += (float)half * pitch + 2.f;
                        for (const std::string &line : below)
                        {
                            FitText(right, at, line, 560.f, light);
                            at += pitch;
                        }
                        at += 14.f;
                    }
                    Style::SectionLabel(right, at, "THE DEMO");
                    at = Pairs(demo, right, at + 32.f, 110.f, 450.f, pitch, low);
                    if (counters.empty()) Wrapped(right, at + 10.f, 560.f, none, soft, low);
                }
                else if (page == SECTORS)
                {
                    static const char *const HEADS[SECTOR_COLUMNS] = {"SECTOR", "TYPE", "REACHED AT", "TIME IN IT", "SCRAP", "MAP CEILING", "SPENT", "SOLD", "JUMPS",
                                                                      "FIGHTS", "DIVES", "HULL", "HULL LOST", "REPAIRED"};
                    static const float COLS[SECTOR_COLUMNS + 1] = {0.f, 62.f, 254.f, 346.f, 436.f, 496.f, 606.f, 666.f, 722.f, 784.f, 850.f, 910.f, 964.f, 1052.f, 1140.f};
                    if (sectors.empty()) Wrapped(left, row, inner, none, soft, low);
                    else
                    {
                        for (int c = 0; c < SECTOR_COLUMNS; ++c) Text(left + COLS[c], row, HEADS[c], soft);
                        row += 24.f;
                        for (const std::vector<std::string> &sector : sectors)
                        {
                            if (row > bottom) break;
                            for (int c = 0; c < SECTOR_COLUMNS && c < (int)sector.size(); ++c)
                            {
                                FitText(left + COLS[c], row, sector[c], COLS[c + 1] - COLS[c] - 8.f, c == 1 ? light : white);
                            }
                            row += 21.f;
                        }
                        if (!ofCeiling.empty() && row + 12.f <= bottom)
                        {
                            Text(left, row + 12.f, ofCeiling, light);
                            row += 26.f;
                        }
                        Wrapped(left, std::min(row + 12.f, bottom), inner,
                                "Reached at: the demo's time when the sector began. Scrap: collected in it (stores and sales don't count). Map ceiling: all the "
                                "scrap this sector's own map held, every beacon together, and how much of it the run took (demos recorded since 0.73). Spent: in "
                                "stores, on upgrades and repairs, in events. Hull: when the sector was left.", soft, low);
                    }
                }
                else if (page == SHIP_PAGE)
                {
                    if (ship.empty() && upgrades.empty()) Wrapped(left, row, inner, none, soft, low);
                    if (!ship.empty())
                    {
                        Style::SectionLabel(left, row, "THE SHIP AT THE END");
                        row += 32.f;
                        for (const auto &line : ship)
                        {
                            if (row > bottom) break;
                            Text(left, row, line.first, soft);
                            row = Wrapped(left + 160.f, row, inner - 160.f, line.second, white, low) + 1.f;
                        }
                        row += 14.f;
                    }
                    if (!upgrades.empty() && row <= bottom - 40.f)
                    {
                        Style::SectionLabel(left, row, "UPGRADES");
                        Wrapped(left, row + 32.f, inner, upgrades, white, low);
                    }
                }
                else if (page == SHOTS)
                {
                    if (!counted) Wrapped(left, row, inner, notCounted, soft, low);
                    else
                    {
                        // Each side for itself: how many of its shots should have hit, how many did, and how lucky that is; then what
                        // each weapon did.
                        static const char *const HEADS[] = {"EXPECTED HIT RATE", "REAL HIT RATE", "DIFFERENCE", "LUCK"};
                        static const float COLS[] = {0.f, 165.f, 300.f, 415.f};
                        const float notes = low - 44.f;
                        for (int i = 0; i < 2; ++i)
                        {
                            const Fights::Weapon &all = shots[1 - i];
                            const float sx = left + 580.f * (float)i;
                            Style::SectionLabel(sx, row, i == 0 ? "OUR SHOTS" : "ENEMY SHOTS");
                            const int luck = Fights::Luck(all), hits = all.rolled - all.evaded, more = (int)std::lround(hits - Fights::Expected(all));
                            const Fights::Rates rates = Fights::RatesOf(all.rolled, all.evaded, all.chance, 1);
                            const std::string values[] = {rates.expected, rates.real, rates.difference, luck < 0 ? "-" : Fights::LuckWord(luck)};
                            for (int c = 0; c < 4; ++c)
                            {
                                Text(sx + COLS[c], row + 28.f, HEADS[c], soft);
                                Text(sx + COLS[c], row + 48.f, all.rolled ? values[c] : "-", !all.rolled ? soft : c >= 2 ? LuckColor(luck, i == 1) : white);
                            }
                            if (all.rolled)
                            {
                                const std::string off = more == 0 ? "as many as expected" : std::to_string(std::abs(more)) + (more > 0 ? " more than expected" : " fewer than expected");
                                Text(sx, row + 70.f, std::to_string(hits) + " of " + std::to_string(all.rolled) + " shots hit, " + off + ".", light);
                                const bool close = Fights::AsExpected(all.rolled, all.evaded, all.chance);
                                if (luck >= 0) Text(sx, row + 87.f, close ? "Less than 1% from the expected rate." : "Luckier than " + std::to_string(luck) + " of 100 tries with the same shots.", light);
                            }
                            WeaponTable(sx, row + 112.f, weapons[1 - i], notes - 6.f);
                        }
                        Wrapped(left, notes, inner,
                                "Expected hit rate: a shot's chance to hit is 100% less the evasion that it met in that moment (engines, pilot, cloak); this is the average of all shots. A shot "
                                "that the shields stop has hit. Beams can't miss, so the rates leave them out. Luck: how unusual the difference is for so many shots. Green is good for the "
                                "player, red is bad.", soft, low);
                    }
                }
                else if (page == MOMENTS)
                {
                    static const float COLS[] = {12.f, 110.f, 190.f, 800.f, 1050.f};
                    static const char *const HEADS[] = {"TIME", "SECTOR", "WHAT", "AGAINST"};
                    if (!counted) Wrapped(left, row, inner, notCounted, soft, low);
                    else if (moments.empty()) Wrapped(left, row, inner, "No close calls: the hull and the crew were never nearly gone, and no enemy was about to jump away.", soft, low);
                    else
                    {
                        for (int c = 0; c < 4; ++c) Text(left + COLS[c], row, HEADS[c], soft);
                        high.Render(left, row + 20.f, inner, 24.f * 17 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                            const Moment &m = moments[index];
                            Text(left + COLS[0], ry + 5.f, m.time, gold);
                            Text(left + COLS[1], ry + 5.f, m.sector, light);
                            FitText(left + COLS[2], ry + 5.f, m.what, COLS[3] - COLS[2] - 10.f, white);
                            FitText(left + COLS[3], ry + 5.f, m.enemy, COLS[4] - COLS[3] - 10.f, light);
                            if (watch) Text(left + COLS[4], ry + 5.f, "WATCH", gold);
                            (void)rx;
                            (void)rw;
                            (void)rh;
                        });
                        if (watch) Text(left, low - 18.f, "A click on a line watches the demo from ten seconds before.", soft);
                    }
                }
                else
                {
                    static const float COLS[] = {12.f, 90.f, 200.f, 330.f, 980.f, 1140.f};
                    static const char *const HEADS[] = {"SECTOR", "", "TYPE", "WHAT", "SCRAP"};
                    if (lines.empty()) Wrapped(left, row, inner, Nothing(), soft, low);
                    else
                    {
                        for (int c = 0; c < 5; ++c) Text(left + COLS[c], row, HEADS[c], soft);
                        list.Render(left, row + 20.f, inner, 20.f * 22 + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                            const Line &line = lines[index];
                            Text(left + COLS[0], ry + 3.f, line.sector, light);
                            Text(left + COLS[1], ry + 3.f, line.kind, line.tone > 0 ? green : line.tone < 0 ? red : gold);
                            Text(left + COLS[2], ry + 3.f, line.type, soft);
                            FitText(left + COLS[3], ry + 3.f, line.what, COLS[4] - COLS[3] - 8.f, white);
                            if (line.scrap && (line.kind == "bought" || line.kind == "repaired" || line.kind == "sold"))
                                Text(left + COLS[4], ry + 3.f, std::to_string(line.scrap), white);
                            (void)rx;
                            (void)rw;
                            (void)rh;
                        });
                    }
                }
                FitText(left, y + h - 46.f, file, inner, soft);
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
                static const char *const NAMES[PAGES] = {"the run", "the sectors", "the ship", "what came and went", "the fights", "the highlights"};
                Log("Browser: DETAILS: %s", NAMES[page]);
            }

            void Click(int x, int y) override
            {
                for (int t = 0; t < PAGES; ++t)
                {
                    if (tabs[t].Contains(x, y)) return Switch(t);
                }
                if (page == ITEMS) list.Click(x, y);
                const int row = page == MOMENTS ? high.Click(x, y) : -1;
                if (row < 0 || row >= (int)moments.size() || !watch) return;
                // (From ten seconds before; the fight went on then.)
                const uint32_t before = 10 * Tick::RATE, tick = moments[row].tick;
                Log("Browser: DETAILS: the highlight at tick %u to watch", tick);
                Close();
                watch(tick > before ? tick - before : 1);
            }

            void Wheel(int steps) override
            {
                if (page == ITEMS) list.Wheel(steps);
                if (page == MOMENTS) high.Wheel(steps);
            }

            void Key(int key) override
            {
                if (page == ITEMS && list.Key(key)) return;
                if (page == MOMENTS && high.Key(key)) return;
                if (key == 27) Close();
            }
        };

        // ---- The columns: their order, which are shown, how wide

        // The player's own, the profile's setting "demos_columns": "order=1", then every column in its order, "-" before
        // one that isn't shown, "=<width>" after one wider or narrower than the table has it ("order=1,date,ship,-seed,
        // score=90,..."); "" while all are as the table has them. Before 0.72 it held widths alone ("date=130,..."). The
        // date and the ship are always shown; the comment has no width of its own (it takes what the others leave).
        struct ColumnSet
        {
            std::vector<int> order;
            bool shown[COLUMNS];
            float widths[COLUMNS];

            ColumnSet() { Read(Setting("demos_columns")); }

            static bool Fixed(int c) { return c == DATE || c == SHIP; }

            void Reset()
            {
                order.clear();
                for (int c = 0; c < COLUMNS; ++c)
                {
                    order.push_back(c);
                    shown[c] = !INFO[c].optional;
                    widths[c] = INFO[c].width;
                }
            }

            void Read(const std::string &kept)
            {
                Reset();
                const std::vector<std::string> parts = Parts(kept, ',');
                const bool ordered = !parts.empty() && parts[0] == "order=1";
                std::vector<int> named;
                for (const std::string &part : parts)
                {
                    const size_t from = !part.empty() && part[0] == '-' ? 1 : 0, eq = part.find('=');
                    std::string name = part.substr(from, eq == std::string::npos ? eq : eq - from);
                    if (name == "profile") name = INFO[SOURCE].name;   // (as it was called before 0.72)
                    for (int c = 0; c < COLUMNS; ++c)
                    {
                        if (name != INFO[c].name) continue;
                        const double w = eq == std::string::npos ? 0.0 : std::atof(part.c_str() + eq + 1);
                        if (c != COMMENT && w >= MIN_COLUMN && w <= MAX_COLUMN) widths[c] = (float)(int)w;
                        if (!ordered || std::find(named.begin(), named.end(), c) != named.end()) continue;
                        named.push_back(c);
                        shown[c] = from == 0 || Fixed(c);
                    }
                }
                if (!ordered) return;
                // (One that isn't named, a later version's: after the one before it in the table.)
                for (int c = 0; c < COLUMNS; ++c)
                {
                    if (std::find(named.begin(), named.end(), c) != named.end()) continue;
                    named.insert(c == 0 ? named.begin() : std::find(named.begin(), named.end(), c - 1) + 1, c);
                }
                order = named;
            }

            std::string Text() const
            {
                bool changed = false;
                std::string text = "order=1";
                for (int i = 0; i < COLUMNS; ++i)
                {
                    const int c = order[i];
                    const bool sized = c != COMMENT && widths[c] != INFO[c].width;
                    changed = changed || c != i || shown[c] == INFO[c].optional || sized;
                    text += std::string(",") + (shown[c] ? "" : "-") + INFO[c].name + (sized ? "=" + std::to_string((int)widths[c]) : std::string());
                }
                return changed ? text : std::string();
            }

            void Keep() const { SetSetting("demos_columns", Text()); }
        };

        // ---- A demo moved to another profile, or deleted (its right click's menu)

        static bool InFolder(const std::string &path, const std::string &folder) { return path.compare(0, folder.size(), folder) == 0; }

        // Why a demo can't be moved or deleted now ("" when it can): it is being recorded, or its run goes on, saved for
        // its profile's Continue, which records the rest of it. (While one is watched, the browser can't be opened.)
        static std::string Busy(const Library::Summary &s)
        {
            if (s.path == Input::RecordingPath()) return "It is being recorded.";
            bool goesOn = s.waiting;
            for (const auto &p : Profiles::All())
            {
                const std::string owner = s.Meta("continue_save").empty() ? std::string() : Profiles::OwnerOf(p.first);
                goesOn = goesOn || (!owner.empty() && s.Meta("continue_owner") == owner && InFolder(s.path, Profiles::DemosFolderOf(p.first)));
            }
            return goesOn ? "Its run goes on: Continue in the main menu records the rest of it." : std::string();
        }

        // The profiles a demo can be moved to: those whose demos it isn't among.
        static std::vector<std::pair<std::string, std::string>> OtherProfiles(const Library::Summary &s)
        {
            std::vector<std::pair<std::string, std::string>> others;
            for (const auto &p : Profiles::All())
            {
                if (!InFolder(s.path, Profiles::DemosFolderOf(p.first))) others.push_back(p);
            }
            return others;
        }

        // Into the profile's demos folder (a fragment or a clip: its folder in there), the report of its check with it.
        static bool MoveTo(const Library::Summary &s, const std::string &id, std::string &problem)
        {
            const std::string folder = Profiles::DemosFolderOf(id) + (s.Meta("result") == "fragment" ? "fragments/" : ""), to = folder + s.file;
            if (Files::Exists(to))
            {
                problem = "Not moved: that profile has a demo of this name already.";
                Log("Browser: %s NOT moved to profile %s: a demo of that name is there", s.file.c_str(), id.c_str());
                return false;
            }
            if (!Files::MakeFolder(folder) || !Files::Move(s.path, to))
            {
                problem = "Not moved: the file can't be moved there (the log says why).";
                Log("Browser: %s NOT moved to %s (%lu)", s.file.c_str(), to.c_str(), Files::LastError());
                return false;
            }
            const std::string report = Verify::ReportPath(s.path), reportTo = Verify::ReportPath(to);
            if (Files::Exists(report)) Files::Move(report, reportTo);   // (never over another)
            Log("Browser: %s moved to profile %s", s.file.c_str(), id.c_str());
            return true;
        }

        struct MoveDemo : Windows::Window
        {
            const Library::Summary demo;
            const std::vector<std::pair<std::string, std::string>> profiles;   // id, name
            std::function<void(const std::string &)> done;   // moved: the profile's name
            Windows::List list;
            Windows::Button move, cancel;
            std::string problem;

            MoveDemo(const Library::Summary &s, const std::function<void(const std::string &)> &then) : demo(s), profiles(OtherProfiles(s)), done(then)
            {
                list.name = "profile";
                list.rowHeight = 28.f;
                list.count = (int)profiles.size();
                list.picked = profiles.size() == 1 ? 0 : -1;
                move.name = "move";
                move.label = "MOVE";
                cancel.name = "cancel";
                cancel.label = "CANCEL";
            }

            std::string Name() const override { return "move demo"; }

            void Render() override
            {
                const float w = 600.f, textW = w - 60.f;
                const std::vector<std::string> name = Style::Wrap(FONT, demo.file, textW, 4);
                const float nameH = Style::LinePitch(FONT) * (float)name.size(), listH = list.rowHeight * 8.f + 8.f;
                const float h = 30.f + nameH + 34.f + listH + 100.f, x = std::floor((1280.f - w) / 2.f), y = std::floor((720.f - h) / 2.f);
                Style::Dialog(x, y, w, h, "MOVE TO PROFILE");
                float at = y + 30.f;
                CSurface::GL_SetColor(Rgb(255, 255, 255));
                Style::PrintLines(FONT, x + 30.f, at, name);
                at += nameH + 12.f;
                Text(x + 30.f, at, "Into the demos of:", Rgb(178, 186, 196));
                at += 22.f;
                list.Render(x + 30.f, at, textW, listH, [&](int index, float rx, float ry, float rw, float rh) {
                    (void)rh;
                    CSurface::GL_SetColor(Rgb(255, 255, 255));
                    Windows::PrintFit(12, rx + 8.f, ry + 8.f, profiles[index].second, rw - 16.f);
                });
                at += listH + 10.f;
                if (!problem.empty()) FitText(x + 30.f, at, problem, textW, Rgb(255, 140, 120));
                move.enabled = list.picked >= 0;
                move.Render(x + w - 30.f - 130.f, y + h - 56.f, 130.f, 34.f);
                cancel.Render(x + w - 30.f - 130.f - 12.f - 120.f, y + h - 56.f, 120.f, 34.f);
                CSurface::GL_SetColor(Rgb(255, 255, 255));
            }

            void Move()
            {
                if (list.picked < 0 || list.picked >= (int)profiles.size()) return;
                const std::pair<std::string, std::string> to = profiles[list.picked];
                if (!MoveTo(demo, to.first, problem)) return;
                Close();
                if (done) done(to.second);
            }

            void Click(int x, int y) override
            {
                if (move.Hit(x, y)) Move();
                else if (cancel.Hit(x, y)) Close();
                else if (list.Click(x, y) >= 0) problem.clear();
            }

            void Wheel(int steps) override { list.Wheel(steps); }

            void Key(int key) override
            {
                if (key == 27) Close();
                else if (key == 13 || key == 271) Move();
                else if (list.Key(key)) problem.clear();
            }
        };

        // A file away: to the Recycle Bin (Linux: the Trash), or for good where its drive has none.
        static bool Away(const std::string &path, bool trash)
        {
            if (!Files::Exists(path)) return true;
            return trash ? Files::Trash(path) : std::remove(path.c_str()) == 0;
        }

        // Asked with the demo's name, and where it goes. The report of its check goes with it, its own report (a page,
        // Library::ReportPath) when that is ticked.
        struct DeleteDemo : Windows::Window
        {
            const std::string path, file;
            const bool trash, reported;
            std::function<void(const std::string &)> done;   // what came of it
            Windows::CheckBox report;
            Windows::Button remove, cancel;

            DeleteDemo(const Library::Summary &s, const std::function<void(const std::string &)> &then)
                : path(s.path), file(s.file), trash(Files::HasTrash(s.path)), reported(Files::Exists(Library::ReportPath(s.path))), done(then)
            {
                report.name = "report too";
                report.label = "Its report too";
                remove.name = "delete";
                remove.label = "DELETE";
                cancel.name = "cancel";
                cancel.label = "CANCEL";
            }

            std::string Name() const override { return "delete demo"; }

            void Render() override
            {
                const float w = 600.f, textW = w - 60.f;
                const std::vector<std::string> name = Style::Wrap(FONT, file, textW, 4);
                const float nameH = Style::LinePitch(FONT) * (float)name.size();
                const float h = 60.f + nameH + 40.f + (reported ? 36.f : 0.f) + 64.f, x = std::floor((1280.f - w) / 2.f), y = std::floor((720.f - h) / 2.f);
                Style::Dialog(x, y, w, h, "DELETE THE DEMO");
                const GL_Color light = Rgb(226, 230, 236);
                float at = y + 30.f;
                Text(x + 30.f, at, "Delete this demo?", light);
                at += 26.f;
                CSurface::GL_SetColor(Rgb(255, 255, 255));
                Style::PrintLines(FONT, x + 30.f, at, name);
                at += nameH + 12.f;
#ifdef _WIN32
                Text(x + 30.f, at, trash ? "It goes to the Recycle Bin." : "It is deleted for good: its drive has no Recycle Bin.", trash ? light : Rgb(255, 140, 120));
#else
                Text(x + 30.f, at, trash ? "It goes to the Trash." : "It is deleted for good: there is no Trash here.", trash ? light : Rgb(255, 140, 120));
#endif
                at += 28.f;
                if (reported) report.Render(x + 30.f, at);
                cancel.marked = !Windows::Hover(remove.box);
                cancel.Render(x + w - 30.f - 120.f, y + h - 56.f, 120.f, 34.f);
                remove.Render(x + w - 30.f - 120.f - 12.f - 130.f, y + h - 56.f, 130.f, 34.f);
                CSurface::GL_SetColor(Rgb(255, 255, 255));
            }

            void Delete()
            {
                const bool gone = Away(path, trash);
                if (gone) Away(Verify::ReportPath(path), trash);
                const bool both = gone && reported && report.on && Away(Library::ReportPath(path), trash);
                Log("Browser: %s %s%s", file.c_str(), gone ? (trash ? "deleted (in the trash)" : "deleted for good") : "NOT deleted",
                    both ? ", its report too" : "");
                Close();
                if (done) done(gone ? "Deleted: " + file : "Not deleted: the file can't be removed (in use?).");
            }

            void Click(int x, int y) override
            {
                if (remove.Hit(x, y)) Delete();
                else if (cancel.Hit(x, y)) Close();
                else if (reported) report.Toggle(x, y);
            }

            void Key(int key) override
            {
                if (key == 27 || key == 13 || key == 271) Close();   // (Enter: CANCEL, marked)
            }
        };

#ifdef REWIND_REPORTS
        // A report shown in its folder, the file marked.
        static void RevealReport(const std::string &path)
        {
            Log("Browser: the report %s shown in its folder", path.c_str());
            Files::ShowFile(path);
        }

        // (A place as the system writes it.)
        static std::string ReportDemoShown(std::string path)
        {
#ifdef _WIN32
            std::replace(path.begin(), path.end(), '/', '\\');
#endif
            return path;
        }

        // ---- The player's own other runs a report compares a run with, as REPORT's windows read them (their text's
        // tables: Report::NumbersTables)

        static std::string Low(std::string text)
        {
            for (char &c : text)
            {
                if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            }
            return text;
        }

        static int ColumnOf(const Report::Sheet &sheet, const char *name)
        {
            for (size_t i = 0; i < sheet.head.size(); ++i)
            {
                if (sheet.head[i] == name) return (int)i;
            }
            return -1;
        }

        static std::string CellOf(const std::vector<std::string> &row, int column) { return column >= 0 && column < (int)row.size() ? row[column] : std::string(); }

        // A run as the numbers' rows name it: its ship, its difficulty, how it ended.
        struct RunOf
        {
            std::string ship, level, ended;   // "Kestrel A"; "Hard"; "wins" or "losses" ("": neither won nor lost)
            int difficulty = -1;
            explicit RunOf(const Library::Summary &demo)
            {
                static const char *const LEVELS[] = {"Easy", "Normal", "Hard"};
                ship = Library::ShipType(demo.Meta("ship"));
                const std::string d = demo.Meta("difficulty"), result = demo.Meta("result");
                if (d.size() == 1 && d[0] >= '0' && d[0] <= '2') difficulty = d[0] - '0';
                if (difficulty >= 0) level = LEVELS[difficulty];
                ended = result == "victory" ? "wins" : result == "defeat" ? "losses" : "";
            }
            bool Level(const std::string &cell) const { return difficulty >= 0 && (Low(cell) == Low(level) || cell == std::to_string(difficulty)); }
        };

        // The row of a set of runs: `what` (wins, losses, sector) of a ship ("": every ship's) on the run's difficulty,
        // of that sector (0: the whole run). `in`: its table.
        static const std::vector<std::string> *RowOf(const std::vector<Report::Sheet> &sheets, const RunOf &run, const std::string &what, const std::string &ship, int sector,
                                                     const Report::Sheet *&in)
        {
            for (const Report::Sheet &sheet : sheets)
            {
                const int shipAt = ColumnOf(sheet, "ship"), levelAt = ColumnOf(sheet, "difficulty"), sectorAt = ColumnOf(sheet, "sector");
                if (shipAt < 0 || levelAt < 0 || ColumnOf(sheet, "runs") < 0) continue;
                for (const std::vector<std::string> &row : sheet.rows)
                {
                    const std::string of = Low(CellOf(row, shipAt));
                    if (Low(CellOf(row, 0)) != what || !run.Level(CellOf(row, levelAt))) continue;
                    if (ship.empty() ? of != "all" && of != "*" : of != Low(ship)) continue;
                    if (std::atoi(CellOf(row, sectorAt).c_str()) != sector) continue;
                    in = &sheet;
                    return &row;
                }
            }
            return nullptr;
        }

        static int RunsOf(const std::vector<Report::Sheet> &sheets, const RunOf &run, const std::string &what, const std::string &ship, int sector)
        {
            const Report::Sheet *in = nullptr;
            const std::vector<std::string> *row = RowOf(sheets, run, what, ship, sector, in);
            return row ? std::atoi(CellOf(*row, ColumnOf(*in, "runs")).c_str()) : 0;
        }

        // The kinds of sector on the run's difficulty: name, sectors, in rewards.
        static std::vector<std::vector<std::string>> KindsOf(const std::vector<Report::Sheet> &sheets, const RunOf &run)
        {
            std::vector<std::vector<std::string>> kinds;
            for (const Report::Sheet &sheet : sheets)
            {
                const int kindAt = ColumnOf(sheet, "kind"), levelAt = ColumnOf(sheet, "difficulty"), sectorsAt = ColumnOf(sheet, "sectors"), payAt = ColumnOf(sheet, "in rewards");
                if (kindAt < 0 || levelAt < 0) continue;
                for (const std::vector<std::string> &row : sheet.rows)
                {
                    if (Low(CellOf(row, 0)) == "kind" && run.Level(CellOf(row, levelAt))) kinds.push_back({CellOf(row, kindAt), CellOf(row, sectorsAt), CellOf(row, payAt)});
                }
            }
            return kinds;
        }

        // What a report of that run would find in the numbers, where that is little: said in REPORT's window, so that a
        // page without means is no surprise. "": the run's numbers have their means.
        static std::string TooFew(const std::vector<Report::Sheet> &sheets, const Library::Summary &demo)
        {
            const RunOf run(demo);
            if (run.ended.empty() || run.difficulty < 0) return std::string();
            const int runs = RunsOf(sheets, run, run.ended, "", 0);
            if (runs >= Report::FEWEST) return std::string();
            int kinds = 0;
            for (const std::vector<std::string> &kind : KindsOf(sheets, run)) kinds += std::atoi(kind[1].c_str()) >= Report::FEWEST ? 1 : 0;
            const std::string have = (runs == 0 ? "no " : std::to_string(runs) + " ") + (runs == 1 ? run.ended.substr(0, run.ended.size() - (run.ended == "wins" ? 1 : 2)) : run.ended) + " on " + run.level;
            const std::string needed = std::to_string(Report::FEWEST) + " are needed";
            return kinds > 0 ? "Too few runs: your other runs have " + have + " (" + needed + "). Only the sectors' scrap is compared with them."
                             : "Too few runs: your other runs have " + have + " (" + needed + "). The report will compare nothing with them.";
        }

        // VIEW in REPORT's window: the player's other runs as tables, as far as a report of the picked demo's run uses
        // them (the runs that ended as it did, its ship's and every ship's), on three pages: the runs, sector by
        // sector, the kinds of sector.
        struct ViewNumbers : Windows::Window
        {
            enum { RUNS, SECTORS, KINDS, PAGES };
            enum { MOST_ROWS = 22 };
            struct Table
            {
                std::string said;                              // above it
                std::vector<std::string> head;
                std::vector<std::vector<std::string>> rows;
                size_t more = 0;                               // rows left out
                std::string none;                              // why it has no rows
            };
            const Report::Own own;
            const RunOf run;
            Table tables[PAGES];
            Windows::Button tabs[PAGES], ok;
            int page = RUNS;

            static std::string Counted(int runs, const char *one, const char *many)
            {
                return std::to_string(runs) + " " + (runs == 1 ? one : many) + (runs < Report::FEWEST ? " (too few: not used)" : "");
            }

            ViewNumbers(const Report::Own &runs, const Library::Summary &demo) : own(runs), run(demo)
            {
                static const char *const TABS[PAGES] = {"RUNS", "SECTORS", "KINDS OF SECTOR"};
                static const char *const NAMES_OF[PAGES] = {"view:runs", "view:sectors", "view:kinds"};
                for (int i = 0; i < PAGES; ++i)
                {
                    tabs[i].name = NAMES_OF[i];
                    tabs[i].label = TABS[i];
                    tabs[i].font = 10;
                }
                ok.name = "ok";
                ok.label = "OK";
                const std::vector<Report::Sheet> sheets = Report::NumbersTables(own.csv);
                const std::string ended = run.ended.empty() ? "wins" : run.ended, level = run.level.empty() ? "this difficulty" : run.level;
                const std::string ship = run.ship.empty() ? "This ship" : run.ship;

                // The runs that ended as this one: a row for each number, the ship's mean and every ship's.
                {
                    Table &t = tables[RUNS];
                    const Report::Sheet *inShip = nullptr, *inAll = nullptr;
                    const std::vector<std::string> *ofShip = RowOf(sheets, run, ended, run.ship, 0, inShip), *ofAll = RowOf(sheets, run, ended, "", 0, inAll);
                    t.said = "The means of the " + ended + " on " + level + ": what the run's numbers are compared with.";
                    t.head = {"Number", ship + ": " + Counted(ofShip ? std::atoi(CellOf(*ofShip, ColumnOf(*inShip, "runs")).c_str()) : 0, "run", "runs"),
                              "Every ship: " + Counted(ofAll ? std::atoi(CellOf(*ofAll, ColumnOf(*inAll, "runs")).c_str()) : 0, "run", "runs")};
                    const Report::Sheet *in = inAll ? inAll : inShip;
                    for (size_t c = 0; in && c < in->head.size(); ++c)
                    {
                        const std::string &name = in->head[c];
                        if (name == "what" || name == "ship" || name == "difficulty" || name == "sector" || name == "runs" || name.empty()) continue;
                        const std::string a = ofShip ? CellOf(*ofShip, ColumnOf(*inShip, name.c_str())) : std::string(), b = ofAll ? CellOf(*ofAll, ColumnOf(*inAll, name.c_str())) : std::string();
                        if (a.empty() && b.empty()) continue;
                        std::string title = name;
                        title[0] = (char)std::toupper((unsigned char)title[0]);
                        t.rows.push_back({title, a.empty() ? "-" : a, b.empty() ? "-" : b});
                    }
                    t.none = "Your other runs have no " + ended + " on " + level + ".";
                }
                // Sector by sector: the mean reward, and the means of the runs that got past the sector.
                {
                    static const char *const COLUMNS[][2] = {{"scrap collected", "scrap"}, {"hull left", "hull left"}, {"hull lost", "hull lost"}, {"time", "time"}};
                    Table &t = tables[SECTORS];
                    t.said = "Sector by sector on " + level + ": the mean reward, then the runs that got past the sector and their means. All: every ship's runs. Ship: " + ship + "'s.";
                    struct Pair
                    {
                        const std::vector<std::string> *row;
                        const Report::Sheet *in;
                    };
                    std::vector<Pair> ofShip, ofAll;
                    bool any = false;
                    for (int n = 1; n <= 8; ++n)
                    {
                        const Report::Sheet *a = nullptr, *b = nullptr;
                        const std::vector<std::string> *x = RowOf(sheets, run, "sector", run.ship, n, a), *y = RowOf(sheets, run, "sector", "", n, b);
                        ofShip.push_back({x, a});
                        ofAll.push_back({y, b});
                        any = any || x || y;
                    }
                    auto has = [](const std::vector<Pair> &set, const char *column) {
                        for (const Pair &p : set)
                        {
                            if (p.row && !CellOf(*p.row, ColumnOf(*p.in, column)).empty()) return true;
                        }
                        return false;
                    };
                    t.head = {"Sector", "Reward"};
                    std::vector<std::pair<const std::vector<Pair> *, const char *>> shown;
                    for (const auto &set : {std::make_pair(&ofAll, "All"), std::make_pair(&ofShip, "Ship")})
                    {
                        if (!has(*set.first, "runs")) continue;
                        t.head.push_back(std::string(set.second) + ": runs");   // (short: the columns are narrow)
                        shown.push_back({set.first, "runs"});
                        for (const auto &column : COLUMNS)
                        {
                            if (!has(*set.first, column[0])) continue;
                            t.head.push_back(column[1]);
                            shown.push_back({set.first, column[0]});
                        }
                    }
                    for (int n = 1; n <= 8; ++n)
                    {
                        char reward[32];
                        const double unit = Report::MeanReward(run.difficulty, n);
                        std::snprintf(reward, sizeof(reward), "%.1f", unit);
                        std::vector<std::string> row = {std::to_string(n), unit > 0.0 ? reward : "-"};
                        for (const auto &column : shown)
                        {
                            const Pair &p = (*column.first)[n - 1];
                            const std::string cell = p.row ? CellOf(*p.row, ColumnOf(*p.in, column.second)) : std::string();
                            row.push_back(cell.empty() ? "-" : cell);
                        }
                        t.rows.push_back(row);
                    }
                    if (!any) t.none = "Your other runs have no sectors' means on " + level + ": only the mean rewards are used.";
                }
                // The kinds of sector: what a sector's scrap in rewards is compared with.
                {
                    Table &t = tables[KINDS];
                    t.said = "The kinds of sector on " + level + ": the median of their scrap in rewards. A run's sector is compared with its own kind.";
                    t.head = {"Kind of sector", "Sectors", "In rewards"};
                    for (const std::vector<std::string> &kind : KindsOf(sheets, run))
                    {
                        const int sectors = std::atoi(kind[1].c_str());
                        t.rows.push_back({kind[0], kind[1] + (sectors < Report::FEWEST ? " (too few: not used)" : ""), kind[2]});
                    }
                    t.none = "Your other runs have no kinds of sector on " + level + ".";
                }
                for (Table &t : tables)
                {
                    if (t.rows.size() <= MOST_ROWS) continue;
                    t.more = t.rows.size() - MOST_ROWS;
                    t.rows.resize(MOST_ROWS);
                }
                Log("Browser: numbers shown: %d own runs for %s on %s (%s): %u numbers, %u kinds of sector", own.runs, ship.c_str(), level.c_str(), ended.c_str(),
                    (unsigned)tables[RUNS].rows.size(), (unsigned)tables[KINDS].rows.size());
            }

            std::string Name() const override { return "numbers"; }

            void Render() override
            {
                const float w = 1040.f, h = 660.f, x = std::floor((1280.f - w) / 2.f), y = std::floor((720.f - h) / 2.f), textW = w - 60.f;
                const float pitch = Style::LinePitch(FONT);
                Frame(x, y, w, h, "MY OWN RUNS");
                const GL_Color light = Rgb(226, 230, 236), soft = Rgb(178, 186, 196), yellow = Rgb(255, 230, 94);
                float at = y + 30.f;
                FitText(x + 30.f, at, own.said + " This run itself isn't among them.", textW, light);
                at += pitch + 10.f;
                float tabX = x + 30.f;
                for (int i = 0; i < PAGES; ++i)
                {
                    const float tabW = i == KINDS ? 190.f : 130.f;
                    tabs[i].marked = i == page;
                    tabs[i].Render(tabX, at, tabW, 28.f);
                    tabX += tabW + 8.f;
                }
                at += 28.f + 12.f;
                const Table &t = tables[page];
                CSurface::GL_SetColor(soft);
                const std::vector<std::string> said = Style::Wrap(FONT, t.said, textW, 2);
                Style::PrintLines(FONT, x + 30.f, at, said);
                at += pitch * (float)said.size() + 10.f;
                // (The first column is the wide one; the others share the rest.)
                const size_t columns = t.head.size();
                const float first = columns <= 3 ? 300.f : 90.f, each = columns > 1 ? std::floor((textW - first) / (float)(columns - 1)) : 0.f;
                auto left = [&](size_t c) { return x + 30.f + (c == 0 ? 0.f : first + each * (float)(c - 1)); };
                for (size_t c = 0; c < columns; ++c) FitText(left(c), at, t.head[c], (c == 0 ? first : each) - 10.f, soft);
                at += pitch + 3.f;
                CSurface::GL_DrawRect(x + 30.f, at, textW, 1.f, soft);
                at += 5.f;
                if (t.rows.empty()) Text(x + 30.f, at, t.none, yellow);
                for (const std::vector<std::string> &row : t.rows)
                {
                    for (size_t c = 0; c < row.size() && c < columns; ++c) FitText(left(c), at, row[c], (c == 0 ? first : each) - 10.f, light);
                    at += pitch + 2.f;
                }
                if (!t.rows.empty() && !t.none.empty() && page == SECTORS) Text(x + 30.f, at + 4.f, t.none, yellow);
                if (t.more > 0) Text(x + 30.f, at + 4.f, "and " + std::to_string(t.more) + " more", soft);
                const float by = y + h - 56.f;
                FitText(x + 30.f, by - pitch - 10.f, "Fewer than " + std::to_string(Report::FEWEST) + " runs or sectors aren't used. Counted: whole runs that were won or lost, by vanilla rules.",
                        textW, soft);
                ok.marked = true;
                ok.Render(x + w - 30.f - 120.f, by, 120.f, 34.f);
                CSurface::GL_SetColor(Rgb(255, 255, 255));
            }

            void Click(int x, int y) override
            {
                if (ok.Hit(x, y)) return Close();
                for (int i = 0; i < PAGES; ++i)
                {
                    if (!tabs[i].Hit(x, y)) continue;
                    page = i;
                    Log("Browser: numbers: page %s", tabs[i].label.c_str());
                }
            }

            void Key(int key) override
            {
                if (key == 27 || key == 13 || key == 271) Close();
            }
        };

        // REPORT: the picked demo's run as a page (RewindReport.cpp). What goes into it (the profile's choices, changed
        // here), where it goes, and whether one is there already. FTL's own sector yardsticks are in every report, and
        // its reader switches them on: the window only says so. The player's own other runs are in it where they tick
        // that: whose demos count (every profile's or one's) and since when is chosen here, the window says how many
        // runs that makes and where they are too few, and VIEW shows them as tables. The legacy report is the run's
        // tables as the demo site had them before 0.72: the other choices don't count for it. MAKE writes the report
        // and shows it in its folder; SHOW shows the one that is there. Enter is SHOW where there is one, else MAKE.
        struct ReportDemo : Windows::Window
        {
            enum { OWN, DEMO, LOG, NAMES, TECHNICAL, LEGACY, CHOICES };
            const Library::Summary demo;
            std::function<void(const std::string &)> done;   // what came of it
            Windows::CheckBox checks[CHOICES];
            Windows::Choice from, played;    // the own runs: whose demos count, and since when
            Windows::Button view, make, show, cancel;
            Report::Own own;                 // the own runs as chosen, and by which choices they were counted
            std::string ownBy, few;          // ... and what they lack for this run
            std::string problem;             // why not
            std::string looked;              // the place last looked at, and whether a report was there
            bool there = false;
            int frames = 0;

            ReportDemo(const Library::Summary &s, const std::function<void(const std::string &)> &then) : demo(s), done(then)
            {
                static const char *const NAMES_OF[CHOICES] = {"report:own", "report:demo", "report:log", "report:names", "report:technical", "report:legacy"};
                Report::RemoveOldNumbers();
                const Report::Options o = Report::Saved();
                const bool on[CHOICES] = {o.own, o.demo, o.log, o.names, o.technical, o.legacy};
                for (int i = 0; i < CHOICES; ++i)
                {
                    checks[i].name = NAMES_OF[i];
                    checks[i].on = on[i];
                }
                checks[OWN].label = "Compare with my own runs: the other runs in my demos";
                checks[LOG].label = "Full log: everything that came and went, with its time";
                checks[NAMES].label = "Names: the player's and the ship's, the comment, the notes";
                checks[TECHNICAL].label = "Technical details: version, game file, checksums";
                checks[LEGACY].label = "Legacy report: the run's tables as before 0.72, and nothing else";
                from.name = "report:from";
                from.items.push_back({"", "Every profile"});
                for (const auto &profile : Profiles::All()) from.items.push_back({profile.first, profile.second});
                from.Set(o.ownProfile);
                played.name = "report:played";
                for (const int days : Report::OWN_DAYS) played.items.push_back({std::to_string(days), days == 0 ? std::string("Any time") : "The last " + std::to_string(days) + " days"});
                played.Set(std::to_string(o.ownDays));
                view.name = "report:view";
                view.label = "VIEW";
                view.font = 10;
                make.name = "make";
                make.label = "MAKE";
                show.name = "show";
                show.label = "SHOW";
                cancel.name = "cancel";
                cancel.label = "CANCEL";
            }

            std::string Name() const override { return "report"; }

            // The run is compared with the player's own: ticked, and the report isn't the legacy one.
            bool Comparing() const { return checks[OWN].on && !checks[LEGACY].on; }

            Report::Options Chosen() const
            {
                Report::Options o;
                o.own = checks[OWN].on;
                o.demo = checks[DEMO].on;
                o.log = checks[LOG].on;
                o.names = checks[NAMES].on;
                o.technical = checks[TECHNICAL].on;
                o.legacy = checks[LEGACY].on;
                o.ownProfile = from.Value();
                o.ownDays = std::atoi(played.Value().c_str());
                return o;
            }

            void Render() override
            {
                const Report::Options o = Chosen();
                const std::string path = Report::Path(demo, o);
                // (Whether one is there: asked again twice a second, not sixty times.)
                if (path != looked || ++frames >= 30)
                {
                    looked = path;
                    there = Files::Exists(path);
                    frames = 0;
                }
                const bool legacy = o.legacy, comparing = Comparing();
                // (The own runs: counted once for each choice of whose and since when.)
                const std::string by = o.ownProfile + " " + std::to_string(o.ownDays) + (o.names ? " named" : "");
                if (comparing && ownBy != by)
                {
                    ownBy = by;
                    own = Report::OwnRuns(demo, o);
                    few = own.csv.empty() ? std::string() : TooFew(Report::NumbersTables(own.csv), demo);
                    Log("Browser: report: own runs: %s%s%s", own.said.c_str(), few.empty() ? "" : " ", few.c_str());
                }
                checks[DEMO].enabled = o.names && !legacy;
                checks[DEMO].label = o.names || legacy ? "Embed the demo: the page can save it again (" + FileSize(demo.size) + ")"
                                                       : "Embed the demo: not without the names, which the demo holds";
                for (int i : {OWN, LOG, NAMES, TECHNICAL}) checks[i].enabled = !legacy;
                from.enabled = played.enabled = comparing;
                view.enabled = comparing && !own.csv.empty();
                const float w = 760.f, textW = w - 60.f, pitch = Style::LinePitch(FONT), inset = Style::CHECK_SIZE + 10.f, inner = textW - inset;
                const std::vector<std::string> name = Style::Wrap(FONT, demo.file, textW, 2);
                // (The place on the lines it needs: room for two, so the window doesn't jump with the choice of names.)
                const std::vector<std::string> place = Style::Wrap(FONT, "It goes to " + ReportDemoShown(path), textW, 3);
                const std::vector<std::string> yards = Style::Wrap(
                    FONT, "Every report has FTL's own sector yardsticks: the mean shortest route, the mean best route and the mean ceiling. Its \"Compare with\" switches show them.", textW, 2);
                // (Under the tick while the run is compared with the own runs: whose and since when, how many that
                // makes, and what they lack for this run.)
                const std::vector<std::string> said = comparing ? Style::Wrap(FONT, own.said, inner, 2) : std::vector<std::string>();
                const std::vector<std::string> lack = comparing && !few.empty() ? Style::Wrap(FONT, few, inner, 2) : std::vector<std::string>();
                const float saidH = said.empty() ? 0.f : pitch * (float)said.size() + 6.f, lackH = lack.empty() ? 0.f : pitch * (float)lack.size() + 6.f;
                const float ownH = 34.f + (comparing ? 40.f + saidH + lackH + 4.f : 0.f);
                const float nameH = pitch * (float)name.size(), placeH = pitch * (float)std::max<size_t>(2, place.size()), yardsH = legacy ? 0.f : pitch * (float)yards.size() + 12.f;
                const float h = 30.f + 22.f + nameH + 14.f + yardsH + 34.f * (float)(CHOICES - 1) + ownH + 6.f + placeH + 6.f + 22.f + 70.f;
                const float x = std::floor((1280.f - w) / 2.f), y = std::floor((720.f - h) / 2.f);
                Style::Dialog(x, y, w, h, "REPORT");
                const GL_Color light = Rgb(226, 230, 236), soft = Rgb(178, 186, 196), yellow = Rgb(255, 230, 94);
                float at = y + 30.f;
                Text(x + 30.f, at, "This run as a page, to open in a web browser or to pass on:", light);
                at += 22.f;
                CSurface::GL_SetColor(Rgb(255, 255, 255));
                Style::PrintLines(FONT, x + 30.f, at, name);
                at += nameH + 14.f;
                if (!legacy)
                {
                    CSurface::GL_SetColor(soft);
                    Style::PrintLines(FONT, x + 30.f, at, yards);
                    at += yardsH;
                }
                for (int i = 0; i < CHOICES; ++i)
                {
                    checks[i].Render(x + 30.f, at);
                    at += 34.f;
                    if (i != OWN || !comparing) continue;
                    // Whose demos count and since when, and VIEW.
                    const float left = x + 30.f + inset;
                    Text(left, at + 7.f, "Runs from", light);
                    const float fromX = left + (float)freetype::easy_measureWidth(FONT, "Runs from") + 10.f;
                    view.Render(x + w - 30.f - 80.f, at, 80.f, 30.f);
                    const float playedW = 190.f, playedX = view.box.x - 14.f - playedW;
                    const float playedLabel = playedX - 10.f - (float)freetype::easy_measureWidth(FONT, "Played");
                    Text(playedLabel, at + 7.f, "Played", light);
                    played.Render(playedX, at, playedW);
                    from.Render(fromX, at, playedLabel - 16.f - fromX);
                    at += 40.f;
                    if (!said.empty())
                    {
                        // (No runs: in yellow, as what they lack is.)
                        CSurface::GL_SetColor(own.csv.empty() ? yellow : soft);
                        Style::PrintLines(FONT, left, at, said);
                        at += saidH;
                    }
                    if (!lack.empty())
                    {
                        CSurface::GL_SetColor(yellow);
                        Style::PrintLines(FONT, left, at, lack);
                        at += lackH;
                    }
                    at += 4.f;
                }
                at += 6.f;
                CSurface::GL_SetColor(soft);
                Style::PrintLines(FONT, x + 30.f, at, place);
                at += placeH + 6.f;
                if (!problem.empty()) FitText(x + 30.f, at, problem, textW, Rgb(255, 140, 120));
                else if (there) Text(x + 30.f, at, "There is one already: SHOW opens its folder, MAKE writes it again.", yellow);
                const float buttonsY = y + h - 56.f;
                show.enabled = there;
                // (Yellow: what Enter does, while the mouse is on no button.)
                const bool hover = Windows::Hover(make.box) || Windows::Hover(show.box) || Windows::Hover(cancel.box);
                make.marked = !there && !hover;
                show.marked = there && !hover;
                make.Render(x + w - 30.f - 120.f, buttonsY, 120.f, 34.f);
                show.Render(x + w - 30.f - 120.f - 12.f - 120.f, buttonsY, 120.f, 34.f);
                cancel.Render(x + w - 30.f - 120.f - 12.f - 120.f - 12.f - 120.f, buttonsY, 120.f, 34.f);
                if (comparing)   // (over the rest)
                {
                    from.RenderList();
                    played.RenderList();
                }
                CSurface::GL_SetColor(Rgb(255, 255, 255));
            }

            // A choice changed: the profile's from now on.
            void Changed(const std::string &what)
            {
                Report::Save(Chosen());
                problem.clear();
                Log("Browser: report: %s", what.c_str());
            }

            void Make()
            {
                std::string path, error;
                if (!Report::Write(demo, Chosen(), path, error))
                {
                    problem = error;
                    return;
                }
                Close();
                if (done) done("Report written: " + path.substr(path.rfind('/') + 1));
                RevealReport(path);
            }

            void Show()
            {
                const std::string path = Report::Path(demo, Chosen());
                if (!Files::Exists(path)) return;
                Close();
                RevealReport(path);
            }

            void Click(int x, int y) override
            {
                // (An open list takes the click first: an item picked, or the list closed.)
                for (Windows::Choice *list : {&from, &played})
                {
                    if (!list->open) continue;
                    bool changed = false;
                    list->Click(x, y, changed);
                    if (changed) Changed(list == &from ? "own runs from " + (from.Value().empty() ? std::string("every profile") : "the profile " + from.Value())
                                                       : "own runs played in " + (played.Value() == "0" ? std::string("any time") : "the last " + played.Value() + " days"));
                    return;
                }
                if (make.Hit(x, y)) return Make();
                if (show.Hit(x, y)) return Show();
                if (cancel.Hit(x, y)) return Close();
                if (Comparing())
                {
                    bool changed = false;
                    if (from.Click(x, y, changed) || played.Click(x, y, changed)) return;   // (opened)
                    if (view.Hit(x, y) && !own.csv.empty()) return Windows::Open(new ViewNumbers(own, demo));
                }
                for (int i = 0; i < CHOICES; ++i)
                {
                    if (!checks[i].Toggle(x, y)) continue;
                    Changed(std::string(checks[i].name.c_str() + 7) + (checks[i].on ? " on" : " off"));
                    return;
                }
            }

            void Key(int key) override
            {
                // (Escape with a list open closes the list.)
                if ((from.open || played.open) && key == 27) from.open = played.open = false;
                else if (key == 27) Close();
                else if (key == 13 || key == 271)
                {
                    if (there) Show();
                    else Make();
                }
            }
        };
#endif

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
            int searchIn = -1;             // the column searched (-1: all)
            Windows::TextEdit search;
            std::string searched;
            Windows::List list;
            Windows::Button in, watch, verify, options, columnsButton;
            Windows::Button details;       // the picked demo's own summary (Details)
            // Demos of other game files' rules: not listed, unless this is on (the profile's option "demos_other_rules").
            Windows::CheckBox others;
            int otherCount = 0;
#ifdef REWIND_HINDSIGHT
            Windows::Button hindsight;     // the picked demo's run into FTL Hindsight's database (RewindHindsight.cpp)
#endif
#ifdef REWIND_REPORTS
            Windows::Button report;        // the picked demo's run as a page (ReportDemo, RewindReport.cpp)
#endif
            Style::Box heads[COLUMNS];
            // The line between two heads is held and dragged: `edges` are those lines as drawn, each by the column left of
            // it, `sizing` the column whose width the drag changes (Sized; -1: none), from the mouse's place and the
            // width as the drag began.
            ColumnSet columns;
            Style::Box edges[COLUMNS];
            int sizing = -1;
            bool sizingBack = false;       // (its left edge is held: it grows as the mouse goes left)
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
#ifdef REWIND_REPORTS
                report.name = "report";
                report.label = "REPORT";
#endif
                options.name = "options";
                options.label = "OPTIONS";
                columnsButton.name = "columns";
                columnsButton.label = "COLUMNS";
                from.name = "from";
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
                        folder(path, name.empty() ? std::string("External") : "External: " + name, false);
                        if (depth >= 3) return;
                        for (const std::string &sub : Library::Subfolders(path)) external(path + sub + "/", name.empty() ? sub : name + "/" + sub, depth + 1);
                    };
                const std::string &key = sources[source].key;
                for (const auto &p : Profiles::All())
                {
                    if (key != "all" && key != "profile:" + p.first) continue;
                    std::string demosFolder = Profiles::DemosFolderOf(p.first);
                    folder(demosFolder, "Profile: " + p.second, false);
                    folder(demosFolder + "fragments/", "Profile: " + p.second, true);
                }
                if (key == "all" || key == "external") external(Profiles::ExternalFolder(), std::string(), 0);
                all.swap(rows[tab]);
                for (int t = 0; t < TABS; ++t) held[t].swap(rows[t]);
                list.picked = -1;
                list.first = 0;
                Update(why);
            }

            // The list made again after a demo left it: where it was scrolled to.
            void Again(const char *why, const std::string &said)
            {
                const int first = list.first;
                Load(why);
                list.first = first;
                message = said;
            }

            // The source column: with rows from more than one place.
            bool Mixed() const { return sources[source].key == "all" || sources[source].key == "external"; }

            bool InTab(int c) const { return (INFO[c].tabs & (1 << tab)) != 0; }
            bool On(int c) const { return InTab(c) && columns.shown[c] && (c != SOURCE || Mixed()); }
            const char *Things() const { return TAB_NAMES[tab]; }

            // No sorting by a column that isn't shown, and no searching in it.
            void LeaveHidden()
            {
                if (!On(sortColumn))
                {
                    sortColumn = DATE;
                    descending = true;
                }
                if (searchIn >= 0 && !On(searchIn)) searchIn = -1;
            }

            // COLUMNS changed them: kept with the profile, the list in step.
            void ColumnsChanged(const char *why)
            {
                columns.Keep();
                LeaveHidden();
                Update(why);
                Log("Browser: columns: demos_columns \"%s\"", columns.Text().c_str());
            }

            void SwitchTab(int to)
            {
                if (to == tab) return;
                held[tab].swap(all);
                all.swap(held[to]);
                tab = to;
                LeaveHidden();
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
                std::string picked = Picked() ? Picked()->s.path : std::string();   // (names can be equal: ALL's folders)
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
                        // (Of one source, the newest first, whichever way the sources go.)
                        if (order == 0 && column == SOURCE && x.keys[DATE] != y.keys[DATE]) return x.keys[DATE] > y.keys[DATE];
                    }
                    if (order == 0) order = x.s.file < y.s.file ? -1 : x.s.file > y.s.file ? 1 : 0;
                    if (order == 0) order = x.s.path < y.s.path ? -1 : x.s.path > y.s.path ? 1 : 0;
                    return down ? order > 0 : order < 0;
                });
                list.count = (int)shown.size();
                list.picked = -1;
                for (size_t i = 0; i < shown.size(); ++i)
                {
                    if (all[shown[i]].s.path == picked) list.picked = (int)i;
                }
                list.Show(list.picked);
                searched = search.Get();
                Log("Browser: %s: %u of %u %s shown%s, by %s %s; first %s, last %s", why, (unsigned)shown.size(), (unsigned)all.size(), Things(),
                    needle.empty() ? "" : (" (\"" + needle + "\" in " + (searchIn < 0 ? std::string("all") : INFO[searchIn].name) + ")").c_str(),
                    INFO[sortColumn].name, descending ? "descending" : "ascending",
                    shown.empty() ? "-" : all[shown.front()].s.file.c_str(), shown.empty() ? "-" : all[shown.back()].s.file.c_str());
            }

            // Where each column shown begins, and its width: the comment takes what the others leave (nothing does while it
            // isn't shown).
            void Layout(float x[COLUMNS], float w[COLUMNS]) const
            {
                // (Names and files: they read well enough cut short, a date or a time doesn't.)
                auto words = [](int c) { return c == SOURCE || c == TITLE || c == PLAYER || c == FROM || c == SHIP_NAME || c == FILE_NAME; };
                float inner = LW - 8.f - 16.f, fixed = 0.f, names = 0.f;
                for (int c = 0; c < COLUMNS; ++c)
                {
                    if (c == COMMENT || !On(c)) continue;
                    fixed += columns.widths[c];
                    if (words(c)) names += columns.widths[c];
                }
                // (More than the list holds, with more columns or widths of the player's: the names give way first, down to
                // half, then all of them by the same share, so that none lies outside and the comment keeps its least.)
                const float room = inner - 8.f - (On(COMMENT) ? MIN_COMMENT : 0.f), over = std::max(0.f, fixed - room);
                const float given = std::min(over, names / 2.f), narrow = names > 0.f ? 1.f - given / names : 1.f;
                const float scale = over > given ? room / (fixed - given) : 1.f;
                float at = 8.f, used = 0.f;
                for (int c = 0; c < COLUMNS; ++c)
                {
                    w[c] = c == COMMENT || !On(c) ? 0.f : std::floor(columns.widths[c] * (words(c) ? narrow : 1.f) * scale);
                    used += w[c];
                }
                if (On(COMMENT)) w[COMMENT] = std::max(0.f, inner - used - 8.f);
                for (int c : columns.order)
                {
                    x[c] = at;
                    at += w[c];
                }
            }

            // The column that a drag of the line at c's right edge changes: c itself, or, from the comment on, the column
            // right of it, whose left edge the line is (`back`), so that the line goes with the mouse; -1: none.
            int Sized(int c, const float w[COLUMNS], bool &back) const
            {
                bool found = false;
                back = false;
                for (int o : columns.order)
                {
                    if (w[o] <= 0.f) continue;
                    if (found) return back ? o : c;
                    back = back || o == COMMENT;
                    found = o == c;
                }
                return back ? -1 : c;
            }

            void Render() override
            {
                if (search.Get() != searched) Update("searched");
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236), white = Rgb(255, 255, 255), gold = Rgb(255, 225, 140),
                               red = Rgb(255, 140, 120), green = Rgb(140, 255, 130);
                Frame(BX, BY, BW, BH, "");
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

                // The search, the column it searches, where the rows come from, and COLUMNS.
                Text(LX, BY + 34.f, "SEARCH", soft);
                search.Render(LX + 62.f, BY + 26.f, 280.f, 30.f, true);
                in.label = searchIn < 0 ? std::string("IN ALL COLUMNS") : std::string("IN ") + INFO[searchIn].head;
                in.Render(LX + 352.f, BY + 26.f, 190.f, 30.f);
                const std::string &whole = sources[source].label, ends = fromOpen ? "  ^" : "  v";
                const std::string label = Style::Fit(12, whole, 230.f - 24.f - (float)freetype::easy_measureWidth(12, "FROM " + ends));
                from.label = "FROM " + label + ends;
                from.Render(LX + 552.f, BY + 26.f, 230.f, 30.f);
                if (label != whole && !fromOpen) Windows::Tip(from.box, whole);
                columnsButton.Render(LX + 792.f, BY + 26.f, 130.f, 30.f);

                // The heads: a click sorts by the column (again: the other way round).
                float colX[COLUMNS], colW[COLUMNS];
                Layout(colX, colW);
                for (int c = 0; c < COLUMNS; ++c)
                {
                    // (The line at a column's right edge, between two heads: brighter under the mouse and while held.)
                    edges[c] = Style::Box();
                    if (colW[c] <= 0.f) continue;
                    bool back = false;
                    const int sized = Sized(c, colW, back);
                    if (sized < 0) continue;   // (nothing right of it to change)
                    const float ex = LX + colX[c] + colW[c] - 4.f;
                    edges[c] = Style::Box(ex - 5.f, LIST_Y - 26.f, 10.f, 22.f);
                    const bool lit = sizing >= 0 ? sizing == sized && sizingBack == back : Windows::Hover(edges[c]);
                    CSurface::GL_DrawRect(ex - 1.f, LIST_Y - 24.f, lit ? 2.f : 1.f, 18.f, lit ? gold : Rgb(178, 186, 196, 0.35f));
                    Windows::Place(std::string("edge:") + INFO[c].name, edges[c]);
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
                    heads[c] = Style::Box();
                    if (colW[c] <= 0.f) continue;
                    heads[c] = Style::Box(LX + colX[c] - 4.f, LIST_Y - 26.f, colW[c], 22.f);
                    std::string head = std::string(INFO[c].head) + (sortColumn == c ? (descending ? " v" : " ^") : "");
                    FitText(LX + colX[c], LIST_Y - 20.f, head, colW[c] - 6.f, sortColumn == c ? gold : Windows::Hover(heads[c]) ? white : soft);
                    Windows::Place(std::string("head:") + INFO[c].name, heads[c]);
                }

                // The rows.
                list.Render(LX, LIST_Y, LW, ROW_H * ROWS + 8.f, [&](int index, float rx, float ry, float rw, float rh) {
                    const Row &r = all[shown[index]];
                    bool playable = r.s.problem.empty();
                    for (int c = 0; c < COLUMNS; ++c)
                    {
                        if (colW[c] <= 0.f) continue;
                        GL_Color color = !playable ? soft : c == RESULT && r.s.Meta("result") == "victory" ? green
                                       : c == RESULT && r.s.Meta("result") == "defeat" ? red : c == COMMENT ? light : white;
                        CSurface::GL_SetColor(color);
                        // (The comment's cell has its first line: "..." where there are more, all of them at the mouse.)
                        Windows::PrintFit(FONT, LX + colX[c], ry + 5.f, r.cells[c], colW[c] - 8.f,
                                          c == COMMENT && r.longer ? r.s.Meta("comment") : std::string());
                    }
                    (void)rx;
                    (void)rw;
                    (void)rh;
                });

                // Under the list: how many; the picked demo's problem, if it has one; OPTIONS, DETAILS, VERIFY and WATCH.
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
                FitText(LX, sy, count, LW, light);
                if (otherCount > 0)
                {
                    // (The demos this game file doesn't play: a mod's, while the game plays vanilla rules.)
                    others.label = std::string(std::strcmp(Data::Kind(), "vanilla") == 0 ? "Show demos with modded rules (" : "Show demos with other rules (") +
                                   std::to_string(otherCount) + ")";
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
                                                     : "A click on a row picks it, a right click opens its menu; a click on a column's head sorts by it; drag the line between two heads to resize.";
                // (From the right: WATCH, VERIFY, HINDSIGHT and REPORT where the build has them, DETAILS, OPTIONS; the note
                // in what is left.)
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
#else
                place(watch, 150.f);
                place(verify, 120.f);
#endif
#ifdef REWIND_REPORTS
                // (REPORT: a demo's run as a page, to open in a web browser or to pass on.)
                report.enabled = picked && Report::Problem(picked->s).empty();
                place(report, 104.f);
#endif
#ifdef REWIND_HINDSIGHT
                place(details, 104.f);
                place(options, 110.f);
#else
                place(details, 120.f);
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
                    FitText(row.x + 8.f, row.y + 7.f, text, row.w - 16.f,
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
                LeaveHidden();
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

            // The right click's menu of a demo, picked by it.
            void RightClick(int x, int y) override
            {
                message.clear();
                fromOpen = false;
                if (!list.box.Contains(x, y) || list.bar.Contains(x, y) || list.Click(x, y) < 0 || !Picked()) return;
                const Library::Summary &s = Picked()->s;
                const std::string busy = Busy(s), stays = !busy.empty() ? busy : OtherProfiles(s).empty() ? "There is no other profile." : "";
                std::vector<Windows::MenuItem> items = {
                    {"menu:watch", "Watch", s.problem.empty() || s.otherData, s.problem},
                    {"menu:details", "Details", s.error.empty() && !s.head.empty(), s.problem}};
#ifdef REWIND_REPORTS
                const std::string unreported = Report::Problem(s);
                items.push_back(Windows::MenuItem("menu:report", "Report...", unreported.empty(), unreported));
#endif
                const std::string once = Cycle::CantPlayAgain(s);
                items.push_back(Windows::MenuItem("menu:again", "Play again...", once.empty(), once));
                const std::string kept = CantUpload(s);
                items.push_back(Windows::MenuItem("menu:upload", "Upload...", kept.empty(), kept));
                items.push_back(Windows::MenuItem("menu:folder", "Open folder"));
                items.push_back(Windows::MenuItem("menu:move", "Move to profile...", stays.empty(), stays));
                items.push_back(Windows::MenuItem("menu:delete", "Delete...", busy.empty(), busy));
                Windows::ShowMenu(x, y, items, [this](const std::string &item) { MenuChoice(item); });
            }

            // Why ftlrewind.link wouldn't take a demo ("" if it does): it lists runs of FTL's own rules.
            static std::string CantUpload(const Library::Summary &s)
            {
                if (!s.error.empty()) return s.error;
                if (s.path == Input::RecordingPath()) return "It is being recorded.";
                const std::string data = s.Head("data");
                return data.empty() || data == "vanilla" ? std::string() : "Its run was played with a mod that changes the rules: ftlrewind.link takes FTL's own only.";
            }

            // UPLOAD: the site's page and the demo's folder, side by side for the player to drag the demo over. (The game
            // itself sends nothing.)
            void Upload(const Library::Summary &s)
            {
                Log("Browser: UPLOAD for %s", s.file.c_str());
                Windows::ShowNotice("UPLOAD",
#ifdef _WIN32
                                    "Two windows open: ftlrewind.link's upload page in your web browser, and this demo's folder with the "
                                    "demo marked. Drag the demo from the folder onto the page's file field, then click Upload there.",
#else
                                    "Two windows open: ftlrewind.link's upload page in your web browser, and this demo's folder. Drag " + s.file +
                                    " from the folder onto the page's file field, then click Upload there.",
#endif
                                    {"OPEN", "CANCEL"}, [this, s](int button) {
                                        if (button != 0) return;
                                        const std::string page = "https://ftlrewind.link/upload";
                                        Log("Browser: UPLOAD: %s and the folder of %s", page.c_str(), s.file.c_str());
                                        Files::ShowFile(s.path);
                                        if (!Files::OpenLink(page)) message = "Your web browser didn't open: the page is ftlrewind.link/upload.";
                                    });
            }

            void MenuChoice(const std::string &item)
            {
                const Row *picked = Picked();
                if (!picked) return;
                const Library::Summary s = picked->s;
                if (item == "menu:watch") Watch();
                else if (item == "menu:details") OpenDetails();
#ifdef REWIND_REPORTS
                else if (item == "menu:report") OpenReport();
#endif
                else if (item == "menu:again") Cycle::PlayAgain(s, [this]() { Close(); });
                else if (item == "menu:upload") Upload(s);
                else if (item == "menu:folder")
                {
                    Log("Browser: the folder of %s shown", s.path.c_str());
                    Files::ShowFile(s.path);
                }
                else if (item == "menu:move")
                    Windows::Open(new MoveDemo(s, [this, s](const std::string &profile) { Again("moved", "Moved to " + profile + ": " + s.file); }));
                else if (item == "menu:delete")
                    Windows::Open(new DeleteDemo(s, [this](const std::string &said) { Again("deleted", said); }));
            }

#ifdef REWIND_REPORTS
            // REPORT: the picked demo's run as a page (ReportDemo: what goes into it, MAKE and SHOW).
            void OpenReport()
            {
                const Row *picked = Picked();
                if (!picked || !Report::Problem(picked->s).empty()) return;
                Log("Browser: REPORT for %s", picked->s.file.c_str());
                Windows::Open(new ReportDemo(picked->s, [this](const std::string &said) { message = said; }));
            }
#endif

            // DETAILS: what the picked demo says of its run.
            void OpenDetails()
            {
                const Row *picked = Picked();
                if (!picked || !picked->s.error.empty() || picked->s.head.empty()) return;
                const bool plays = picked->s.problem.empty() && !picked->s.otherData;
                Windows::Open(new Details(*picked, plays ? std::function<void(uint32_t)>([this](uint32_t from) { Watch(from); }) : nullptr));
            }

            void Watch(uint32_t from = 0)   // (from that tick on: a highlight's)
            {
                const Row *picked = Picked();
                if (picked && picked->s.otherData) return WatchOther(picked->s);
                if (!picked || !picked->s.problem.empty()) return;
                std::string path = picked->s.path;
                Log("Browser: watching %s", picked->s.file.c_str());
                Close();
                if (!Player::Open(path)) Windows::ShowNotice("DEMOS", "The demo didn't start: the log (rewind_log.txt) says why.", {"OK"});
                else if (from) Player::SeekTo(from);   // (as the run begins)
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
                    // All columns, then each column shown in turn, as they lie.
                    const std::vector<int> &order = columns.order;
                    size_t next = searchIn < 0 ? 0 : (size_t)(std::find(order.begin(), order.end(), searchIn) - order.begin()) + 1;
                    while (next < order.size() && !On(order[next])) ++next;
                    searchIn = next < order.size() ? order[next] : -1;
                    Update("search column");
                    return;
                }
                if (columnsButton.Hit(x, y)) return OpenColumns();
                for (int c = 0; c < COLUMNS; ++c)
                {
                    // (A column's edge: held, the mouse changes the width. Before the heads, which it lies on.)
                    if (!edges[c].Contains(x, y)) continue;
                    float colX[COLUMNS], colW[COLUMNS];
                    Layout(colX, colW);
                    sizing = Sized(c, colW, sizingBack);
                    if (sizing < 0) return;
                    sizeFrom = (float)x;
                    sizeStart = columns.widths[sizing];
                    Windows::Hold(this);
                    return;
                }
                for (int c = 0; c < COLUMNS; ++c)
                {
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
#ifdef REWIND_REPORTS
                else if (report.Hit(x, y)) OpenReport();
#endif
                else if (details.Hit(x, y)) OpenDetails();
                else if (options.Hit(x, y)) OpenOptions();
            }

            // A column's edge held: its width goes with the mouse; let go, the widths are kept.
            void Drag(int x, int y) override
            {
                (void)y;
                if (sizing < 0) return;
                const float moved = ((float)x - sizeFrom) * (sizingBack ? -1.f : 1.f);
                columns.widths[sizing] = (float)(int)std::max(MIN_COLUMN, std::min(sizeStart + moved, MAX_COLUMN));
            }

            void Drop() override
            {
                if (sizing < 0) return;
                columns.Keep();
                Log("Browser: column %s is %d wide now (demos_columns \"%s\")", INFO[sizing].name, (int)columns.widths[sizing], columns.Text().c_str());
                sizing = -1;
            }

            // (Escape or Enter while an edge is held: its width is kept as well.)
            void Close()
            {
                Drop();
                Windows::Window::Close();
            }

            void OpenColumns();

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

        // COLUMNS: the open tab's columns in their order, each with a tick; a row held and dragged moves its column. The list
        // behind shows each change at once. RESET TO DEFAULT: the order, the ticks and the widths as they came.
        // DEFAULTS asks first: the answer goes to the window that asked, if it is still the one on top.
        template <class W> static void AskDefaults(const std::string &what, void (W::*set)())
        {
            Windows::ShowNotice("DEFAULTS", what, {"BACK", "SET DEFAULTS"}, [set](int choice) {
                W *window = dynamic_cast<W *>(Windows::Top());
                if (choice == 1 && window) (window->*set)();
            });
        }

        struct ColumnsWindow : Windows::Window
        {
            static constexpr float ROW = 28.f;
            Browser::Window &browser;
            Windows::Button reset, ok;
            Style::Box list, ticks[COLUMNS];   // as drawn: the rows; each column's tick with its label
            int dragged = -1;                  // the column held
            bool moved = false;                // ... and moved

            explicit ColumnsWindow(Browser::Window &of) : browser(of)
            {
                reset.name = "reset";
                reset.label = "RESET TO DEFAULT";
                ok.name = "ok";
                ok.label = "OK";
            }

            void Reset()
            {
                browser.columns.Reset();
                browser.ColumnsChanged("columns as they came");
            }

            std::string Name() const override { return "columns"; }

            std::vector<int> Rows() const
            {
                std::vector<int> rows;
                for (int c : browser.columns.order)
                {
                    if (browser.InTab(c)) rows.push_back(c);
                }
                return rows;
            }

            static std::string Label(int c)
            {
                std::string label = INFO[c].head;
                for (size_t i = 1; i < label.size(); ++i) label[i] = (char)std::tolower((unsigned char)label[i]);
                return label + (c == SOURCE ? " (in ALL and EXTERNAL)" : c == COMMENT ? " (takes the room that is left)" : "");
            }

            void Render() override
            {
                const std::vector<int> rows = Rows();
                const float w = 440.f, h = 58.f + ROW * (float)rows.size() + 76.f, x = std::floor((1280.f - w) / 2.f), y = std::floor((760.f - h) / 2.f);
                Frame(x, y, w, h, "COLUMNS");
                const GL_Color soft = Rgb(178, 186, 196), light = Rgb(226, 230, 236);
                Text(x + 30.f, y + 30.f, "Ticked: shown. Drag a row up or down to move its column.", soft);
                list = Style::Box(x + 24.f, y + 54.f, w - 48.f, ROW * (float)rows.size());
                for (Style::Box &tick : ticks) tick = Style::Box();
                for (size_t i = 0; i < rows.size(); ++i)
                {
                    const int c = rows[i];
                    const Style::Box row(list.x, list.y + ROW * (float)i, list.w, ROW);
                    const bool fixed = ColumnSet::Fixed(c), held = dragged == c;
                    if (held) CSurface::GL_DrawRect(row.x, row.y, row.w, row.h, GL_Color(1.f, 0.9f, 0.37f, 0.28f));
                    else if (dragged < 0 && Windows::Hover(row)) CSurface::GL_DrawRect(row.x, row.y, row.w, row.h, GL_Color(1.f, 1.f, 1.f, 0.08f));
                    const std::string label = Label(c);
                    ticks[c] = Style::Box(row.x + 8.f, row.y + 3.f, Style::CHECK_SIZE + 10.f + (float)freetype::easy_measureWidth(12, label), Style::CHECK_SIZE);
                    Style::CheckBox(ticks[c].x, ticks[c].y, browser.columns.shown[c], !fixed && dragged < 0 && Windows::Hover(ticks[c]), !fixed);
                    CSurface::GL_SetColor(light);
                    freetype::easy_print(12, ticks[c].x + Style::CHECK_SIZE + 10.f, ticks[c].y + 5.f, label);
                    if (fixed) Windows::Tip(ticks[c], "Always shown.");
                    // (What a row is held by: three short lines at its right end.)
                    for (int line = 0; line < 3; ++line)
                        CSurface::GL_DrawRect(row.x + row.w - 26.f, row.y + 8.f + 5.f * (float)line, 16.f, 2.f, held ? Style::ButtonBody(Style::Look::Hover) : soft);
                    Windows::Place(std::string("row:") + INFO[c].name, Style::Box(row.x + row.w - 36.f, row.y, 36.f, row.h));
                    Windows::Place(std::string("show:") + INFO[c].name, ticks[c]);
                }
                ok.Render(x + w - 30.f - 100.f, y + h - 56.f, 100.f, 34.f);
                reset.Render(x + 30.f, y + h - 56.f, 200.f, 34.f);
                CSurface::GL_SetColor(Rgb(255, 255, 255));
            }

            void Click(int x, int y) override
            {
                if (ok.Hit(x, y))
                {
                    Drop();
                    Close();
                    return;
                }
                if (reset.Hit(x, y))
                {
                    AskDefaults<ColumnsWindow>("Set the columns back to the default ones: their order, which are shown, and their widths?", &ColumnsWindow::Reset);
                    return;
                }
                for (int c : Rows())
                {
                    if (!ticks[c].Contains(x, y) || ColumnSet::Fixed(c)) continue;
                    browser.columns.shown[c] = !browser.columns.shown[c];
                    browser.ColumnsChanged((std::string("column ") + INFO[c].name + (browser.columns.shown[c] ? " shown" : " hidden")).c_str());
                    return;
                }
                if (!list.Contains(x, y)) return;
                const std::vector<int> rows = Rows();
                dragged = rows[std::min(rows.size() - 1, (size_t)(((float)y - list.y) / ROW))];
                moved = false;
                Windows::Hold(this);
            }

            // The row held goes where the mouse is: beside the column there, the others in the order they had (the other tabs'
            // too).
            void Drag(int x, int y) override
            {
                (void)x;
                const std::vector<int> rows = Rows();
                const auto at = std::find(rows.begin(), rows.end(), dragged);
                if (at == rows.end()) return;
                const int from = (int)(at - rows.begin());
                const int to = std::max(0, std::min((int)std::floor(((float)y - list.y) / ROW), (int)rows.size() - 1));
                if (to == from) return;
                std::vector<int> &order = browser.columns.order;
                order.erase(std::find(order.begin(), order.end(), dragged));
                order.insert(std::find(order.begin(), order.end(), rows[to]) + (to > from ? 1 : 0), dragged);
                moved = true;
            }

            void Drop() override
            {
                if (dragged < 0) return;
                const std::string why = std::string("column ") + INFO[dragged].name + " moved";
                dragged = -1;
                if (moved) browser.ColumnsChanged(why.c_str());
            }

            void Key(int key) override
            {
                if (key != 27 && key != 13 && key != 271) return;
                Drop();
                Close();
            }
        };

        void Window::OpenColumns() { Windows::Open(new ColumnsWindow(*this)); }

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
            static const int COUNT = 22;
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
                {"prepare_demos", "Quick seeks anywhere: a demo runs through once as it opens", nullptr, false, SEEKS},
                {"verify_report", "VERIFY: a report folder always (else only if not verified)", nullptr, false, SEEKS},
                {"pause_frame", "A shimmering frame while you pause the demo", "A shimmering frame while you pause the demo", true, FLOW},
                {"recorded_speed", "Recorded speed: as fast as the run was played (speed keys)",
                 "Recorded speed: as fast as the run was played", false, FLOW},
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
                {"other_choices", "Events: what each choice brings, beside the box (E switches)",
                 "Events: what each choice brings (E)", true, AUX},
                {"hit_window", "Hit probabilities: a window with the shots of both sides (L switches)",
                 "Hit probabilities: the shots of both sides (L)", false, AUX},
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
            Windows::Button defaults, ok;
            const bool watching;

            explicit Options(bool whileWatching = false) : watching(whileWatching)
            {
                for (int i = 0; i < COUNT; ++i)
                {
                    checks[i].name = std::string("option:") + options[i].key;
                    checks[i].label = watching && options[i].now ? options[i].now : options[i].label;
                    if (WebSeeks(i)) checks[i].label = "Quick seeks (from the next demo on; slow in the browser)";
                    if (watching && std::strcmp(options[i].key, "recorded_speed") == 0 && Player::SpeedsUnsaid())
                    {
                        checks[i].label = "Recorded speed: this demo doesn't say it (before 0.72)";
                        checks[i].enabled = false;
                    }
                    std::string value = Setting(options[i].key);
                    checks[i].on = value.empty() ? options[i].byDefault : value == "on";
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
                ok.name = "ok";
                ok.label = "OK";
            }

            // DEFAULTS: every option the window shows as it is by default, the profile's settings with them (and the
            // demo's at once while watching).
            void Defaults()
            {
                int changed = 0;
                for (int i = 0; i < COUNT; ++i)
                {
                    if (!Shown(i) || !checks[i].enabled || checks[i].on == options[i].byDefault) continue;
                    checks[i].on = options[i].byDefault;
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
            // have the quick seeks too, for the next demo.
            bool WebSeeks(int i) const { return watching && Web::ViewOnly() && std::strcmp(options[i].key, "prepare_demos") == 0; }

            // A section's options, from `row` down (`pitch` px each); `row` after them.
            void RenderSection(Section section, float x, float &row, float pitch = 31.f)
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
                    const float w = 1100.f, h = 551.f + extra, x = std::floor((1280.f - w) / 2.f), y = 90.f - std::floor(extra / 2.f),
                                left = x + 30.f, right = x + 30.f + 520.f;
                    Frame(x, y, w, h, "OPTIONS");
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
                    ok.Render(x + w - 30.f - 130.f, y + h - 56.f, 130.f, 34.f);
                    defaults.Render(x + w - 30.f - 130.f - 12.f - 130.f, y + h - 56.f, 130.f, 34.f);
                    RenderChoiceLists();   // (over the rest)
                    CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
                    return;
                }
                const float column = 560.f, w = 1200.f, h = 670.f, x = std::floor((1280.f - w) / 2.f), y = 37.f;
                Frame(x, y, w, h, "OPTIONS");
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
                ok.Render(x + w - 30.f - 130.f, y + h - 64.f, 130.f, 34.f);
                defaults.Render(x + w - 30.f - 130.f - 12.f - 130.f, y + h - 64.f, 130.f, 34.f);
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
                if (ok.Hit(x, y))
                {
                    Close();
                    return;
                }
                if (defaults.Hit(x, y))
                {
                    AskDefaults<Options>(watching ? "Set every option of this window back to its default? That changes this demo's view now, and the next ones'."
                                                  : "Set every option of this window back to its default?", &Options::Defaults);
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
    bool result;
    {
        // (A load in line while a watched demo runs ahead of a pause: the fight's music under the pause plays on.)
        Rewind::Sound::FightHeld held(Rewind::Player::Ahead());
        result = super();
    }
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
