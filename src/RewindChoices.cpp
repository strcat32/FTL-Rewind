#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

// Outcomes (OPTIONS' other_choices, the E key): while a demo is watched, what each choice of an event's box
// brings, in a panel beside the box. FTL makes the events behind an event's choices with the event itself, as it makes
// the sector's map (EventGenerator::CreateEvent: their scrap, items, ships and further choices, all picked by then), so
// they are read from the event whose box is open (WorldManager::lastLocationEvent: its choices are the box's, in the
// box's order), and nothing is made and no random number is drawn. What a fight pays is picked as it ends and what a
// store sells as it opens: the panel says "a fight", "a store".
//
// Opened by hand (the button "?", E) while there is no such box, it has the event answered last: as it was read when the
// demo played through its answer here (Answered; kept over the restores of the seeks). FTL drops a beacon's event as the
// ship leaves it, so of one the demo hasn't played through here the log has the choice alone (Last): a button in the
// window looks the rest up (Player's LookUp: a seek to its answer and back).
//
// Only while a demo is watched: never in a run being played, nor after REWIND, where it would help.
namespace Rewind
{
    namespace Choices
    {
        namespace
        {
            const int FONT = 10;
            const float PITCH = 15.f, PAD = 14.f, INDENT = 16.f;
            const size_t MOST_LINES = 28;
            const int DEEPEST = 3;            // how many choices after one another are shown at most
            const int CHAIN = 12;             // events after one another at most (FTL's go 4 or 5 deep)

            // What a piece is, by its colour: a letter, for what is kept (Write).
            enum class Tone : char { Gain = '+', Loss = '-', Fight = '!', Other = '*', Dim = '.' };
            Tone Gain() { return Tone::Gain; }
            Tone Loss() { return Tone::Loss; }
            Tone Fight() { return Tone::Fight; }
            Tone Other() { return Tone::Other; }
            Tone Dim() { return Tone::Dim; }

            GL_Color Color(Tone tone)
            {
                switch (tone)
                {
                case Tone::Gain: return GL_Color(0.5f, 0.95f, 0.5f, 1.f);
                case Tone::Loss: return GL_Color(1.f, 0.5f, 0.45f, 1.f);
                case Tone::Fight: return GL_Color(1.f, 0.72f, 0.35f, 1.f);
                case Tone::Other: return GL_Color(0.45f, 0.9f, 1.f, 1.f);
                default: return GL_Color(0.62f, 0.68f, 0.76f, 1.f);
                }
            }
            GL_Color Plain() { return GL_Color(0.92f, 0.95f, 1.f, 1.f); }

            // (FTL's own function, not marked const.)
            std::string Text(const TextString &text) { return const_cast<TextString &>(text).GetText(); }

            struct Piece
            {
                std::string text;
                Tone tone;
            };

            struct Row
            {
                int depth = 0;                // 0: a choice of the box; 1 and on: a choice after it
                std::string head;             // the choice's text
                std::vector<Piece> pieces;    // what it brings
                bool taken = false, blue = false;
            };

            void Count(std::vector<Piece> &out, int n, const char *one, const char *many)
            {
                if (!n) return;
                out.push_back(Piece{(n > 0 ? "+" : "-") + std::to_string(std::abs(n)) + " " + (std::abs(n) == 1 ? one : many), n > 0 ? Gain() : Loss()});
            }

            std::string SystemTitle(int id)
            {
                // (FTL's own for an event's upgrades and limits: 16 all of them, 17 the reactor.)
                if (id == 16) return "Every system";
                if (id == 17) return "Reactor";
                return id >= 0 && id < 16 ? Player::ItemTitle("system " + ShipSystem::SystemIdToName(id)) : std::string("A system");
            }

            // What one event does as it comes, in the words of the panel (WorldManager::UpdateLocation, ModifyResources).
            void Effects(const LocationEvent &e, std::vector<Piece> &out)
            {
                const ResourceEvent &s = e.stuff;
                Count(out, s.scrap, "scrap", "scrap");
                Count(out, s.fuel, "fuel", "fuel");
                Count(out, s.missiles, "missile", "missiles");
                Count(out, s.drones, "drone part", "drone parts");
                if (s.weapon) out.push_back(Piece{Text(s.weapon->desc.title), Gain()});
                if (s.drone) out.push_back(Piece{Text(s.drone->desc.title), Gain()});
                if (s.augment) out.push_back(Piece{Text(s.augment->desc.title), Gain()});
                if (s.crew > 0)
                {
                    const std::string race = Text(s.crewBlue.desc.title);
                    out.push_back(Piece{"+" + std::to_string(s.crew) + " crew" + (race.empty() ? "" : " (" + race + ")"), Gain()});
                }
                else if (s.crew < 0) out.push_back(Piece{std::to_string(s.crew) + " crew" + (s.cloneable ? " (a Clone Bay brings them back)" : ""), Loss()});
                if (s.traitor) out.push_back(Piece{"a crew member turns on the ship", Loss()});
                if (!s.removeItem.empty()) out.push_back(Piece{"loses " + Player::ItemTitle(s.removeItem), Loss()});
                if (s.systemId != -1) out.push_back(Piece{"new system: " + SystemTitle(s.systemId), Gain()});
                if (s.upgradeAmount > 0) out.push_back(Piece{SystemTitle(s.upgradeId) + " +" + std::to_string(s.upgradeAmount), Gain()});
                int hull = 0;
                for (const EventDamage &d : e.damage) hull -= d.amount;
                Count(out, hull, "hull", "hull");
                for (const EventDamage &d : e.damage)
                {
                    // (-1: the hull alone; 18 a system FTL picks, 19 a room.)
                    if (d.amount > 0 && d.system >= 0 && d.system != 19) out.push_back(Piece{(d.system == 18 ? std::string("a system") : SystemTitle(d.system)) + " damaged", Loss()});
                    static const char *const EFFECTS[] = {"", "a fire", "a breach", "a fire and a breach", "a fire or a breach"};
                    if (d.effect > 0 && d.effect < 5) out.push_back(Piece{EFFECTS[d.effect], Loss()});
                }
                // (Every event names a race of boarders: they come if there is a number of them, WorldManager::AddBoarders.)
                if (e.boarders.amount > 0) out.push_back(Piece{std::to_string(e.boarders.amount) + (e.boarders.amount == 1 ? " boarder" : " boarders"), Loss()});
                for (const StatusEffect &effect : e.statusEffects)
                {
                    const std::string system = SystemTitle(effect.system) + (effect.target == 1 ? " of the enemy" : effect.target == 2 ? " of both ships" : "");
                    const std::string n = std::to_string(effect.amount);
                    const std::string how = effect.type == 1 ? " loses " + n + " power" : effect.type == 2 ? " limited to " + n + " power"
                                            : effect.type == 3 ? (effect.amount == 2 ? std::string(" at half power") : " at 1/" + n + " power") : std::string(" as before");
                    out.push_back(Piece{system + how, effect.type == 4 ? Other() : effect.target == 1 ? Gain() : Loss()});
                }
                static const char *const HAZARDS[] = {"", "asteroids", "a sun close by", "a nebula", "an ion storm", "a pulsar", "anti-ship batteries"};
                if (e.environment > 0 && e.environment < 7) out.push_back(Piece{HAZARDS[e.environment], Loss()});
                if (e.modifyPursuit)
                {
                    const int jumps = std::abs(e.modifyPursuit);
                    out.push_back(Piece{std::string("the fleet ") + (e.modifyPursuit < 0 ? "loses " : "gains ") + std::to_string(jumps) + (jumps == 1 ? " jump" : " jumps"),
                                        e.modifyPursuit < 0 ? Gain() : Loss()});
                }
                if (e.reveal_map) out.push_back(Piece{"the sector's map", Other()});
                if (e.store) out.push_back(Piece{"a store", Other()});
                if (!e.quest.empty()) out.push_back(Piece{"a quest", Other()});
                if (e.unlockShip != -1) out.push_back(Piece{"a new ship to fly", Gain()});
                if (e.secretSector) out.push_back(Piece{"the way to a hidden sector", Other()});
                if (e.ship.present && e.ship.hostile)
                {
                    const std::string enemy = Text(e.ship.actualBlueprint.shipClass);
                    out.push_back(Piece{"a fight" + (enemy.empty() ? std::string() : " (" + enemy + ")"), Fight()});
                }
            }

            // An event's choices as FTL offers them (WorldManager::CreateChoiceBox): those whose equipment the ship has,
            // between the levels named, and of one group the one that asks for the most.
            std::vector<const LocationEvent::Choice *> Offered(const LocationEvent &e)
            {
                WorldManager *world = G_->GetWorld();
                ShipManager *own = world && world->playerShip ? world->playerShip->shipManager : nullptr;
                std::vector<const LocationEvent::Choice *> out;
                for (const LocationEvent::Choice &choice : e.choices)
                {
                    const ChoiceReq &r = choice.requirement;
                    if (own && !r.object.empty())
                    {
                        const int has = own->HasEquipment(r.object);
                        if (has < r.min_level || has > r.max_level) continue;
                    }
                    if (r.max_group != -1)
                    {
                        const auto same = std::find_if(out.begin(), out.end(), [&r](const LocationEvent::Choice *c) { return c->requirement.max_group == r.max_group; });
                        if (same != out.end())
                        {
                            if (r.min_level > (*same)->requirement.min_level) *same = &choice;
                            continue;
                        }
                    }
                    out.push_back(&choice);
                }
                return out;
            }

            // What an event brings, and what comes after it: on through every box with one way on, up to the next choice
            // (its choices in rows of their own, `most` choices after one another).
            void Follow(const LocationEvent *e, int depth, int most, std::vector<Row> &rows, size_t row)
            {
                std::vector<const LocationEvent::Choice *> offered;
                for (int i = 0; e && i < CHAIN; ++i)
                {
                    Effects(*e, rows[row].pieces);
                    offered = Offered(*e);
                    if (offered.size() != 1) break;
                    e = offered[0]->event;
                    offered.clear();
                }
                if (!e || offered.size() < 2)
                {
                    if (rows[row].pieces.empty()) rows[row].pieces.push_back(Piece{"nothing", Dim()});
                    return;
                }
                rows[row].pieces.push_back(Piece{depth >= most ? "then another choice" : "then a choice:", Dim()});   // (LATER, THEN)
                if (depth >= most) return;
                for (const LocationEvent::Choice *choice : offered)
                {
                    Row next;
                    next.depth = depth + 1;
                    next.head = Text(choice->text);
                    next.blue = !choice->requirement.object.empty() && choice->requirement.blue;
                    rows.push_back(next);
                    Follow(choice->event, depth + 1, most, rows, rows.size() - 1);
                }
            }

            // An event without a text opens no box of its own: it is paid as it comes (WorldManager::CreateChoiceBox).
            bool Silent(const LocationEvent &e) { return Text(e.text).empty(); }

            // The open box's event, if its choices are the box's (a box of FTL's without one: none).
            const LocationEvent *EventOf(const ChoiceBox &box)
            {
                const WorldManager *world = G_->GetWorld();
                const LocationEvent *event = world ? world->lastLocationEvent : nullptr;
                return event && box.choices.size() >= 2 && event->choices.size() == box.choices.size() ? event : nullptr;
            }

            const char *const THEN = "then a choice:", *const LATER = "then another choice";

            // The choices offered, each with what it brings, as far as DEEPEST; `taken`: the one the run takes, from 1.
            std::vector<Row> Rows(const std::vector<const LocationEvent::Choice *> &offered, const std::vector<std::string> &names, int taken)
            {
                std::vector<Row> rows;
                for (size_t i = 0; i < offered.size(); ++i)
                {
                    Row row;
                    row.head = std::to_string(i + 1) + ". " + names[i];
                    row.blue = !offered[i]->requirement.object.empty() && offered[i]->requirement.blue;
                    row.taken = (int)i + 1 == taken;
                    rows.push_back(row);
                    Follow(offered[i]->event, 0, DEEPEST, rows, rows.size() - 1);
                }
                return rows;
            }

            std::vector<Row> Rows(const ChoiceBox &box, const LocationEvent &event, int taken)
            {
                std::vector<const LocationEvent::Choice *> offered;
                std::vector<std::string> names;
                for (size_t i = 0; i < event.choices.size(); ++i)
                {
                    offered.push_back(&event.choices[i]);
                    names.push_back(box.choices[i].text);
                }
                return Rows(offered, names, taken);
            }

            // ... with only `most` choices after one another.
            std::vector<Row> Upto(const std::vector<Row> &all, int most)
            {
                std::vector<Row> rows;
                for (const Row &row : all)
                {
                    if (row.depth > most) continue;
                    rows.push_back(row);
                    for (Piece &piece : rows.back().pieces)
                    {
                        if (row.depth == most && piece.text == THEN) piece.text = LATER;
                    }
                }
                return rows;
            }

            // Rows as letters: a line each, its depth, whether the run took it, whether it is a blue one, its text; what it
            // brings after it, a tab and the tone before each.
            std::string Write(const std::vector<Row> &rows)
            {
                const auto flat = [](std::string text) {
                    for (char &c : text)
                    {
                        if ((unsigned char)c < ' ') c = ' ';
                    }
                    return text;
                };
                std::string out;
                for (const Row &row : rows)
                {
                    out += std::string(1, (char)('0' + row.depth)) + (row.taken ? "t" : "-") + (row.blue ? "b" : "-") + flat(row.head);
                    for (const Piece &piece : row.pieces) out += std::string("\t") + (char)piece.tone + flat(piece.text);
                    out += "\n";
                }
                return out;
            }

            std::vector<Row> Read(const std::string &text)
            {
                std::vector<Row> rows;
                for (size_t at = 0, end; (end = text.find('\n', at)) != std::string::npos; at = end + 1)
                {
                    const std::string line = text.substr(at, end - at);
                    if (line.size() < 3) continue;
                    Row row;
                    row.depth = line[0] - '0';
                    row.taken = line[1] == 't';
                    row.blue = line[2] == 'b';
                    size_t tab = std::min(line.find('\t'), line.size());
                    row.head = line.substr(3, tab - 3);
                    while (tab + 1 < line.size())
                    {
                        const size_t next = std::min(line.find('\t', tab + 1), line.size());
                        row.pieces.push_back(Piece{line.substr(tab + 2, next - tab - 2), (Tone)line[tab + 1]});
                        tab = next;
                    }
                    rows.push_back(row);
                }
                return rows;
            }

            // The event answered last
            Seen g_seen = {};

            // The event answered last, at a tick: when, its text, its rows; `whole`: with all its choices. False: none yet.
            bool Last(uint32_t now, uint32_t &tick, std::string &text, std::vector<Row> &rows, bool &whole)
            {
                const Told *told = nullptr;
                for (const Told &t : g_seen.told)
                {
                    if (t.tick && t.tick <= now && (!told || t.tick > told->tick)) told = &t;
                }
                const auto single = [](uint32_t answer) {
                    return std::any_of(std::begin(g_seen.single), std::end(g_seen.single), [answer](uint32_t s) { return s && answer >= s && answer <= s + 2; });
                };
                const Index::LogLine *line = Player::AnswerBefore(now);
                while (line && single(line->tick)) line = Player::AnswerBefore(line->tick - 1);
                if (line && (!told || line->tick > told->tick + 2))   // (answered since, not played through here)
                {
                    const size_t end = line->text.rfind('\n');
                    const std::string choice = end == std::string::npos ? std::string() : line->text.substr(end + 1);
                    tick = line->tick;
                    text = line->text.substr(0, end);
                    whole = false;
                    Row row;
                    row.head = std::to_string(line->value) + ". " + choice;
                    row.taken = true;
                    rows.assign(1, row);
                    return true;
                }
                if (!told) return false;
                tick = told->tick;
                text = told->text;
                rows = Read(told->rows);
                whole = true;
                return true;
            }

            // The rows' words set in lines: what is drawn where.
            struct Word
            {
                float x;
                size_t line;
                std::string text;
                GL_Color color;
            };

            struct Page
            {
                std::vector<Word> words;
                std::vector<std::pair<size_t, size_t>> taken;   // the lines of the choice the run takes (first, last)
                size_t lines = 0;
            };

            // (roomy: a later choice that doesn't fit on one line with what it brings has a line of its own.)
            Page SetIn(const std::vector<Row> &rows, float width, bool roomy)
            {
                Page page;
                bool inTaken = false;
                for (const Row &row : rows)
                {
                    const float left = INDENT * (float)row.depth;
                    if (row.depth == 0)
                    {
                        if (inTaken) page.taken.back().second = page.lines - 1;
                        inTaken = row.taken;
                        if (row.taken) page.taken.emplace_back(page.lines, page.lines);
                    }
                    const GL_Color head = row.blue ? GL_Color(0.45f, 0.75f, 1.f, 1.f) : row.depth ? Color(Dim()) : Plain();
                    float x;
                    if (row.depth == 0)
                    {
                        // A choice of the box: its text on a line of its own, what it brings under it.
                        const float room = width - (row.taken ? (float)freetype::easy_measureWidth(FONT, "TAKEN") + 12.f : 0.f);
                        page.words.push_back(Word{0.f, page.lines, Style::Fit(FONT, row.head, room), head});
                        if (row.taken) page.words.push_back(Word{width - (float)freetype::easy_measureWidth(FONT, "TAKEN"), page.lines, "TAKEN", GL_Color(1.f, 0.9f, 0.4f, 1.f)});
                        ++page.lines;
                        x = INDENT;
                    }
                    else
                    {
                        float all = left + (float)freetype::easy_measureWidth(FONT, row.head + ":") + 6.f;
                        for (const Piece &piece : row.pieces) all += (float)freetype::easy_measureWidth(FONT, piece.text + ",") + 5.f;
                        const bool alone = roomy && all > width;
                        const std::string text = alone ? Style::Fit(FONT, row.head, width - left)
                                                       : (all > width ? Style::Fit(FONT, row.head, (width - left) * 0.5f) : row.head) + ":";
                        page.words.push_back(Word{left, page.lines, text, head});
                        x = left + (float)freetype::easy_measureWidth(FONT, text) + 6.f;
                        if (alone)
                        {
                            ++page.lines;
                            x = left + INDENT;
                        }
                    }
                    const float back = left + INDENT;
                    bool begun = false;
                    for (size_t i = 0; i < row.pieces.size(); ++i)
                    {
                        const std::string text = Style::Fit(FONT, row.pieces[i].text, width - back) + (i + 1 < row.pieces.size() ? "," : "");
                        const float w = (float)freetype::easy_measureWidth(FONT, text);
                        if (begun && x + w > width) { x = back; ++page.lines; }
                        else if (!begun && x + w > width && x > back) { x = back; ++page.lines; }
                        page.words.push_back(Word{x, page.lines, text, Color(row.pieces[i].tone)});
                        x += w + 5.f;
                        begun = true;
                    }
                    ++page.lines;
                }
                if (inTaken) page.taken.back().second = page.lines - 1;
                return page;
            }

            // The rows in the lines there is room for: with fewer choices after one another where they don't fit.
            Page Fitted(const std::vector<Row> &all, float width, size_t lines)
            {
                Page page;
                for (int most = DEEPEST; most >= 0; --most)
                {
                    const std::vector<Row> rows = Upto(all, most);
                    page = SetIn(rows, width, true);
                    if (page.lines > lines) page = SetIn(rows, width, false);
                    if (page.lines <= lines) break;
                }
                return page;
            }

            // How wide the words of a page are ("TAKEN" at the right end of its line).
            float Needs(const Page &page)
            {
                float most = 0.f;
                for (size_t i = 0; i < page.words.size(); ++i)
                {
                    const Word &word = page.words[i];
                    const float w = (float)freetype::easy_measureWidth(FONT, word.text);
                    most = std::max(most, word.text == "TAKEN" && i > 0 ? (float)freetype::easy_measureWidth(FONT, page.words[i - 1].text) + 14.f + w : word.x + w);
                }
                return most;
            }

        }

        bool Room()
        {
            const CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            return gui && !gui->menuBox.bOpen && !gui->optionsBox.bOpen && !gui->gameOverScreen.bOpen && !gui->shipScreens.bOpen && !gui->storeScreens.bOpen &&
                   !(gui->starMap && gui->starMap->bOpen);
        }

        bool Offers()
        {
            const CommandGui *gui = Room() ? G_->GetWorld()->commandGui : nullptr;
            return gui && gui->choiceBox.bOpen && EventOf(gui->choiceBox);
        }

        void Open() { g_seen = Seen(); }
        const Seen &Kept() { return g_seen; }
        void PutBack(const Seen &seen) { g_seen = seen; }

        void Answered(const ChoiceBox &box, int choice)
        {
            const uint32_t tick = Input::RunTick();
            if (!Player::Watching() || !tick) return;
            const LocationEvent *event = EventOf(box);
            if (box.choices.size() < 2 && std::find(std::begin(g_seen.single), std::end(g_seen.single), tick) == std::end(g_seen.single))
            {
                g_seen.single[g_seen.nextSingle] = tick;
                g_seen.nextSingle = (g_seen.nextSingle + 1) % Seen::SINGLE;
            }
            if (!event) return;
            Told *to = &g_seen.told[g_seen.next];
            for (Told &t : g_seen.told)
            {
                if (t.tick == tick) to = &t;   // (played through again)
            }
            if (to == &g_seen.told[g_seen.next]) g_seen.next = (g_seen.next + 1) % Seen::MOST;
            const std::vector<Row> rows = Rows(box, *event, choice + 1);
            std::string all;
            for (int most = DEEPEST; most >= 0; --most)
            {
                all = Write(Upto(rows, most));
                if (all.size() < sizeof to->rows) break;
            }
            if (all.size() >= sizeof to->rows) all.resize(all.rfind('\n', sizeof to->rows - 2) + 1);   // (whole lines)
            std::string text = box.mainText;
            if (text.size() >= sizeof to->text)
            {
                size_t end = sizeof to->text - 4;
                while (end > 0 && ((unsigned char)text[end] & 0xC0) == 0x80) --end;   // (whole characters)
                text = text.substr(0, end) + "...";
            }
            *to = Told();
            to->tick = tick;
            std::memcpy(to->text, text.c_str(), text.size() + 1);
            std::memcpy(to->rows, all.c_str(), all.size() + 1);
        }

        static float g_leftTop = 0.f;
        float LeftTop() { return g_leftTop; }

        // The button that looks an event up, while it is there, and the event's answer.
        static Style::Box g_ask;
        static uint32_t g_askTick = 0;
        uint32_t Asked(int x, int y) { return g_ask.Contains(x, y) ? g_askTick : Input::NO_ACTION; }
        void LookedUp(uint32_t tick) { g_seen.looked = tick; }
        uint32_t Unknown(uint32_t now)
        {
            uint32_t tick = 0;
            std::string text;
            std::vector<Row> rows;
            bool whole = true;
            return Last(now, tick, text, rows, whole) && !whole && tick != g_seen.looked ? tick : Input::NO_ACTION;
        }

        void Render()
        {
            g_leftTop = g_ask.w = 0.f;
            const CommandGui *gui = G_->GetWorld() ? G_->GetWorld()->commandGui : nullptr;
            if (!Player::OtherChoices() || !gui || Player::OwnMenuOpen()) return;
            const ChoiceBox &box = gui->choiceBox;
            const LocationEvent *event = box.bOpen ? EventOf(box) : nullptr;
            const Player::Pane window = box.bOpen ? Player::OUTCOMES : Player::LAST_EVENT;
            const bool moved = Player::WindowMoved(window), beside = box.bOpen || Player::GameWindowOpen();
            static const char *const TITLE = "OUTCOMES";
            const GL_Color gold(1.f, 0.88f, 0.55f, 1.f);
            std::vector<Row> rows;
            std::vector<std::string> head;   // (without the event's box: which one it was)
            std::string first;
            float x, y = 125.f, w = 460.f;
            if (box.bOpen)
            {
                // Beside the box: FTL draws it 615 px wide from x 177 (327 centred), two columns of choices from 77 (227) on.
                const bool columns = box.columnSize < box.choices.size();
                const float boxRight = (columns ? 227.f + 1015.f : 327.f + 615.f) - (box.centered ? 0.f : 150.f);
                x = boxRight + 14.f;
                if (!moved) w = std::min(1280.f - 12.f - x, 460.f);
                if (w < 220.f) return;   // (no room beside it)
            }
            else if (beside)   // (the last event's, with a screen of FTL's open: right of that)
            {
                x = 956.f;
                if (!moved) w = 1268.f - x;
            }
            else x = 106.f;   // (over the player's ship, right of the crew: the hit probabilities stand between the ships)
            bool ask = false;
            const std::string label = "SHOW ALL CHOICES";
            const float askHigh = 24.f, askWide = (float)freetype::easy_measureWidth(12, label) + 34.f;
            if (event) rows = Rows(box, *event, Player::ChoiceTaken(box));
            else
            {
                uint32_t tick = 0;
                std::string text;
                bool whole = true;
                if (!Last(Player::LineTick(), tick, text, rows, whole)) first = "No event yet";
                else
                {
                    const std::string place = Player::PlaceOf(tick);
                    first = "Last event" + (place.empty() ? "" : ": " + place);
                    for (char &c : text)
                    {
                        if (c == '\n' || c == '\r') c = ' ';
                    }
                    head = Style::Wrap(FONT, text, w - 2.f * PAD, 2);
                    ask = !whole && g_seen.looked != tick;   // (looked up once, and not found: no use asking again)
                    g_askTick = tick;
                }
            }
            const size_t above = first.empty() ? 0 : 1 + head.size(), room = MOST_LINES - (event ? 0 : 6);
            Page page = Fitted(rows, w - 2.f * PAD, room);
            if (!box.bOpen || moved)
            {
                // (Where it doesn't stand beside a box: as wide as its words.)
                float needs = std::max(Needs(page), (float)freetype::easy_measureWidth(FONT, first));
                for (const std::string &line : head) needs = std::max(needs, (float)freetype::easy_measureWidth(FONT, line));
                if (ask) needs = std::max(needs, askWide);
                // (And as its title, with the X beside it.)
                const float titled = Style::DialogWidth(0.f, TITLE) + Style::CLOSE_SIZE + 12.f;
                w = std::min(w, std::max(titled, std::ceil(needs) + 2.f * PAD + 12.f));
                page = Fitted(rows, w - 2.f * PAD, room);
            }
            const size_t lines = std::min(page.lines, room);
            const float over = above ? PITCH * (float)above + (lines ? 5.f : 0.f) : 0.f, h = PITCH * (float)lines + over + 2.f * PAD + 10.f + (ask ? askHigh + 6.f : 0.f);
            if (beside)
            {
                // (Higher up, if the hit probabilities stand under it there.)
                if (Player::HitWindow() && !Player::WindowMoved(Player::HITS)) y = std::max(50.f, std::min(y, Player::BarTop() - 230.f - h));
            }
            else
            {
                y = Player::BarTop() - 36.f - h;
                if (Fights::LeftTop() > 0.f) y = Fights::LeftTop() - 12.f - h;   // (the flagship's fight: over theirs)
            }
            Player::PlaceWindow(window, x, y, w, h);
            if (!beside && !moved) g_leftTop = y - 46.f;   // (its title over it)
            Style::Dialog(x, y, w, h, TITLE, false);
            Player::WindowClose(false, x, y, w);
            const float left = x + PAD, top = y + PAD + 8.f + over;
            if (ask)
            {
                g_ask = Style::Box(left, top + PITCH * (float)lines + 6.f, askWide, askHigh);
                Style::Button(g_ask.x, g_ask.y, g_ask.w, g_ask.h, label, 12, Player::PointerIn(g_ask) ? Style::Look::Hover : Style::Look::Idle);
            }
            for (size_t i = 0; i < above; ++i)
            {
                CSurface::GL_SetColor(i ? Color(Dim()) : gold);
                freetype::easy_print(FONT, left, y + PAD + 8.f + PITCH * (float)i, i ? head[i - 1] : first);
            }
            for (const auto &t : page.taken)
            {
                if (t.first >= lines) continue;
                const size_t last = std::min(t.second, lines - 1);
                CSurface::GL_DrawRect(x + 6.f, top + PITCH * (float)t.first - 2.f, w - 12.f, PITCH * (float)(last - t.first + 1) + 2.f, GL_Color(1.f, 0.9f, 0.4f, 0.13f));
            }
            for (const Word &word : page.words)
            {
                if (word.line >= lines) break;
                CSurface::GL_SetColor(word.color);
                freetype::easy_print(FONT, left + word.x, top + PITCH * (float)word.line, word.text);
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        // (The name is the same in every language, its text isn't. What an event brings by name, crew and things, has
        // lines of its own, as a store and a fight do.)
        std::string Gave(const ChoiceBox &box, int choice)
        {
            const WorldManager *world = G_->GetWorld();
            const LocationEvent *event = world ? world->lastLocationEvent : nullptr;
            const auto offers = [](size_t n) { return std::max<size_t>(1, n); };   // (none of its own: "Continue...")
            if (!event || offers(event->choices.size()) != offers(box.choices.size())) return "";
            static const char *const WHAT[] = {"scrap", "fuel", "missiles", "drones", "hull", "fleet", "boarders", "map", "quest"};
            int all[9] = {};
            const auto add = [&all](const LocationEvent &e) {
                const ResourceEvent &s = e.stuff;
                int hull = 0;
                for (const EventDamage &d : e.damage) hull -= d.amount;
                const int its[9] = {s.scrap, s.fuel, s.missiles, s.drones, hull, e.modifyPursuit, std::max(0, e.boarders.amount), e.reveal_map ? 1 : 0, e.quest.empty() ? 0 : 1};
                for (int i = 0; i < 9; ++i) all[i] += its[i];
            };
            add(*event);
            const LocationEvent *next = choice >= 0 && choice < (int)event->choices.size() ? event->choices[choice].event : nullptr;
            if (next && Silent(*next)) add(*next);
            std::string numbers;
            for (int i = 0; i < 9; ++i)
            {
                if (all[i]) numbers += (numbers.empty() ? "" : " ") + std::string(WHAT[i]) + "=" + std::to_string(all[i]);
            }
            return (event->eventName.empty() ? std::string("-") : event->eventName) + "\n" + numbers;
        }

    }
}
