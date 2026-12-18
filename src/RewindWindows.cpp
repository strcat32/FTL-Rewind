#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <memory>

#ifdef _WIN32
#include <windows.h>
#endif

// Rewind's windows over the game: the browser, the end of a run, the profile manager, notices. They wear
// FTL's look (RewindStyle.cpp) and are drawn over everything but the cursor. While one is open, the top one takes all
// input before FTL and before the recorder (Input::Allow): nothing clicked or typed in it reaches the game, or a demo.
// That includes the release of a key or button pressed in it, and, until the next frame, the rest of the input that
// closed it (a key's release, a text event of the same key), so FTL never sees half of a press.
//
// Typing: characters come from FTL's text input (CApp::OnTextInput), which FTL's platform layer delivers only while
// text input is on: a hidden FTL TextInput is started while one of our fields has the keyboard (TextInput::Start
// turns it on, Stop off). The editing keys come as key presses (Backspace, Delete, the arrows, Home, End, Enter);
// FTL's text events for the same keys are ignored, so a key never counts twice. Ctrl+V and Shift+Insert paste the
// system's clipboard into the field, Ctrl+C copies what is selected (the field's text when nothing is), Ctrl+X cuts it
// (FTL's platform layer has no clipboard: Windows'). Shift with the arrows, Home and End selects, as do Ctrl+A, a drag
// of the mouse and a double click (a word); Ctrl with the arrows, Backspace and Delete goes by words. A key held down
// repeats: FTL's platform layer sends a held key once, so the layer repeats it itself, from real time, while the
// windows are drawn. None of it reaches the game or a demo.
namespace Rewind
{
    namespace Windows
    {
        static std::vector<std::unique_ptr<Window>> g_windows;   // bottom to top
        static std::vector<std::unique_ptr<Window>> g_closed;    // closed while handling input: deleted when drawing
        static Window *g_drawing = nullptr;                       // the window whose controls are being drawn
        static int g_mouseX = -1, g_mouseY = -1;
        // (A list's scroll bar held by its thumb: the list, only ever compared, and where in the thumb it was taken.)
        static const void *g_barHeld = nullptr;
        static const Window *g_held = nullptr;       // (Hold: the window that holds something with the left button)
        static float g_barGrab = 0.f;
        static bool g_quiet = false;                               // a window closed: the rest of this frame's input goes too
        static struct TextInput *g_typing = nullptr;               // FTL's text input, on while a field has the keyboard
        static bool g_typingOn = false;
        static bool g_shift = false, g_ctrl = false, g_alt = false;   // as the keys the windows took left them
        static int g_dropText = 0;                                 // the text event of a Ctrl key taken (its letter)
        // A key pressed with no window open, which may open one (C: CLIP's question): its character, if it comes as text
        // within these frames, isn't meant for the window's field.
        static int g_openingKey = 0;
        // The key held down in a field, repeated while it stays down: an editing key, or the character it typed.
        static const double REPEAT_AFTER_MS = 400.0, REPEAT_EVERY_MS = 33.0;
        static int g_heldKey = 0;
        static uint32_t g_heldChar = 0;
        static bool g_heldRepeats = false, g_heldShift = false, g_heldCtrl = false;
        static double g_heldNext = 0.0;
        static struct TextEdit *g_heldField = nullptr;
        static struct TextEdit *g_dragging = nullptr;              // the field the mouse selects in, its button held
        static double g_clickAt = -1e9;                            // the last click in a field (a second one soon: a word)
        static int g_clickX = 0, g_clickY = 0;
        static std::string g_tip;                                  // the text shown at the mouse this frame (Tip)

        static const int FONT = 12;

        // ---- Text: code points, and UTF-8 for FTL's fonts

        static std::string Utf8(const std::u32string &text, size_t from, size_t to)
        {
            std::string out;
            for (size_t i = from; i < to && i < text.size(); ++i)
            {
                uint32_t c = text[i];
                if (c < 0x80) out += (char)c;
                else if (c < 0x800)
                {
                    out += (char)(0xC0 | c >> 6);
                    out += (char)(0x80 | (c & 0x3F));
                }
                else if (c < 0x10000)
                {
                    out += (char)(0xE0 | c >> 12);
                    out += (char)(0x80 | (c >> 6 & 0x3F));
                    out += (char)(0x80 | (c & 0x3F));
                }
                else
                {
                    out += (char)(0xF0 | c >> 18);
                    out += (char)(0x80 | (c >> 12 & 0x3F));
                    out += (char)(0x80 | (c >> 6 & 0x3F));
                    out += (char)(0x80 | (c & 0x3F));
                }
            }
            return out;
        }

        static std::u32string Decode(const std::string &utf8)
        {
            std::u32string out;
            for (size_t i = 0; i < utf8.size();)
            {
                unsigned char c = (unsigned char)utf8[i];
                int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
                if (more < 0 || (more > 0 && i + more >= utf8.size()))
                {
                    ++i;   // (not UTF-8: left out)
                    continue;
                }
                uint32_t point = more == 0 ? c : c & (0x3F >> more);
                for (int k = 1; k <= more; ++k) point = point << 6 | ((unsigned char)utf8[i + k] & 0x3F);
                out += (char32_t)point;
                i += more + 1;
            }
            return out;
        }

        static float Width(const std::u32string &text, size_t from, size_t to)
        {
            return to <= from ? 0.f : (float)freetype::easy_measureWidth(FONT, Utf8(text, from, to));
        }

        // ---- The clipboard (Windows')

        static std::u32string ReadClipboard()
        {
            // (At most 64K characters: Rewind's fields hold a few hundred, and the clipboard may hold a book.)
            const size_t MOST = 1 << 16;
            std::u32string out;
#ifdef _WIN32
            if (!OpenClipboard(nullptr)) return out;
            if (HANDLE data = GetClipboardData(CF_UNICODETEXT))
            {
                if (const wchar_t *text = (const wchar_t *)GlobalLock(data))
                {
                    size_t size = GlobalSize(data) / sizeof(wchar_t);
                    for (size_t i = 0; i < size && text[i] && out.size() < MOST; ++i)
                    {
                        uint32_t c = (uint16_t)text[i];
                        if (c >= 0xD800 && c < 0xDC00 && i + 1 < size && text[i + 1] >= 0xDC00 && text[i + 1] < 0xE000)
                            c = 0x10000 + ((c - 0xD800) << 10) + ((uint16_t)text[++i] - 0xDC00);   // (a surrogate pair)
                        out += (char32_t)c;
                    }
                    GlobalUnlock(data);
                }
            }
            else if (HANDLE data = GetClipboardData(CF_TEXT))
            {
                if (const char *text = (const char *)GlobalLock(data))
                {
                    size_t size = GlobalSize(data);
                    for (size_t i = 0; i < size && text[i] && out.size() < MOST; ++i) out += (char32_t)(unsigned char)text[i];
                    GlobalUnlock(data);
                }
            }
            CloseClipboard();
#endif
            (void)MOST;
            return out;
        }

        static void WriteClipboard(const std::u32string &text)
        {
#ifdef _WIN32
            std::wstring wide;
            for (char32_t c : text)
            {
                if (c < 0x10000) wide += (wchar_t)c;
                else
                {
                    wide += (wchar_t)(0xD800 + ((c - 0x10000) >> 10));
                    wide += (wchar_t)(0xDC00 + ((c - 0x10000) & 0x3FF));
                }
            }
            HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, (wide.size() + 1) * sizeof(wchar_t));
            if (!data) return;
            if (wchar_t *to = (wchar_t *)GlobalLock(data))
            {
                std::copy(wide.c_str(), wide.c_str() + wide.size() + 1, to);
                GlobalUnlock(data);
            }
            if (OpenClipboard(nullptr))
            {
                EmptyClipboard();
                if (SetClipboardData(CF_UNICODETEXT, data)) data = nullptr;   // (the system's now)
                CloseClipboard();
            }
            if (data) GlobalFree(data);
#endif
        }

        std::string ClipboardText()
        {
            std::u32string text = ReadClipboard();
            return Utf8(text, 0, text.size());
        }

        void SetClipboardText(const std::string &utf8) { WriteClipboard(Decode(utf8)); }

        // ---- The layer

        void Hold(const Window *window) { g_held = window; }
        bool Held(const Window *window) { return window && g_held == window; }

        // The window that holds something, while it is open.
        static Window *Holder()
        {
            for (const auto &window : g_windows)
            {
                if (window.get() == g_held && !window->closed) return window.get();
            }
            return nullptr;
        }
        int MouseX() { return g_mouseX; }
        int MouseY() { return g_mouseY; }
        bool Hover(const Style::Box &box) { return box.Contains(g_mouseX, g_mouseY); }

        void Place(const std::string &name, const Style::Box &box)
        {
            if (g_drawing) g_drawing->placed.emplace_back(name, box);
        }

        void Window::Close()
        {
            closed = true;
        }

        void Window::Frame(float x, float y, float w, float h, const std::string &title, bool dim)
        {
            Style::Dialog(x, y, w, h, title, dim);
            closeBox = Style::Box(x + w - 10.f - Style::CLOSE_SIZE, y + 10.f, Style::CLOSE_SIZE, Style::CLOSE_SIZE);
            Style::CloseButton(closeBox.x, closeBox.y, Top() == this && Hover(closeBox) ? Style::Look::Hover : Style::Look::Idle);
            Place("close", closeBox);
        }

        // ---- Texts too long for their room

        void Tip(const Style::Box &box, const std::string &text)
        {
            if (g_drawing && g_drawing == Top() && Hover(box)) g_tip = text;
        }

        static void NoteCut(const std::string &text)
        {
            (void)text;
        }

        bool PrintFit(int font, float x, float y, const std::string &text, float width, const std::string &whole)
        {
            const bool more = !whole.empty() && whole != text;
            const std::string shown = Style::Fit(font, more ? text + " ..." : text, width);
            freetype::easy_print(font, x, y, shown);
            if (shown == text) return false;
            NoteCut(more ? whole : text);
            Tip(Style::Box(x, y - 3.f, width, Style::LineHeight(font) + 6.f), more ? whole : text);
            return true;
        }

        float PrintWrapped(int font, float x, float y, const std::string &text, float width, size_t most)
        {
            bool cut = false;
            const std::vector<std::string> lines = Style::Wrap(font, text, width, most, &cut);
            Style::PrintLines(font, x, y, lines);
            const float height = lines.empty() ? 0.f : Style::LineHeight(font) + Style::LinePitch(font) * (float)(lines.size() - 1);
            if (cut)
            {
                NoteCut(text);
                Tip(Style::Box(x, y - 3.f, width, height + 6.f), text);
            }
            return height;
        }

        // The whole of a text that was cut, in a box beside the mouse (above it where the screen ends).
        static void RenderTip()
        {
            if (g_tip.empty()) return;
            const int font = 10;
            const std::vector<std::string> lines = Style::Wrap(font, g_tip, 620.f, 36);
            float w = 0.f;
            for (const std::string &line : lines) w = std::max(w, (float)freetype::easy_measureWidth(font, line));
            w = std::ceil(w) + 20.f;
            const float h = Style::LineHeight(font) + Style::LinePitch(font) * (float)(std::max<size_t>(1, lines.size()) - 1) + 14.f;
            const float x = std::max(4.f, std::min((float)g_mouseX + 12.f, 1276.f - w));
            float y = (float)g_mouseY + 26.f;
            if (y + h > 716.f) y = std::max(4.f, (float)g_mouseY - 8.f - h);
            Style::CutRect(x, y, w, h, 3.f, Style::ButtonBody(Style::Look::Idle));
            Style::CutRect(x + 2.f, y + 2.f, w - 4.f, h - 4.f, 2.f, GL_Color(0.04f, 0.05f, 0.07f, 1.f));
            CSurface::GL_SetColor(GL_Color(0.94f, 0.95f, 0.96f, 1.f));
            Style::PrintLines(font, x + 10.f, y + 8.f, lines);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        bool Window::Center(const std::string &name, int &x, int &y) const
        {
            for (const auto &control : placed)
            {
                if (control.first != name || control.second.w <= 0.f) continue;
                x = (int)(control.second.x + control.second.w / 2.f);
                y = (int)(control.second.y + control.second.h / 2.f);
                return true;
            }
            return false;
        }

        // Closed windows leave the stack (they are deleted when drawing comes, after the input that closed them).
        static void Settle()
        {
            for (size_t i = 0; i < g_windows.size();)
            {
                if (!g_windows[i]->closed)
                {
                    ++i;
                    continue;
                }
                Log("Windows: %s closed", g_windows[i]->Name().c_str());
                g_closed.push_back(std::move(g_windows[i]));
                g_windows.erase(g_windows.begin() + i);
                g_quiet = true;
            }
            TextEdit *focus = g_windows.empty() ? nullptr : g_windows.back()->Focus();
            if (focus != g_heldField) g_heldKey = 0;   // (the key held belongs to the field it was pressed in)
            if (g_dragging && focus != g_dragging) g_dragging = nullptr;
            bool typing = focus != nullptr;
            if (typing == g_typingOn) return;
            if (!g_typing) g_typing = new struct TextInput(4096, TextInput::ALLOW_ANY, "");
            if (typing) g_typing->Start();
            else g_typing->Stop();
            g_typingOn = typing;
        }

        void Open(Window *window)
        {
            g_windows.emplace_back(window);
            Log("Windows: %s opened", window->Name().c_str());
            Settle();
        }

        Window *Top()
        {
            for (auto it = g_windows.rbegin(); it != g_windows.rend(); ++it)
            {
                if (!(*it)->closed) return it->get();
            }
            return nullptr;
        }

        bool IsOpen() { return Top() != nullptr; }

        bool HasOpen(const std::string &name)
        {
            for (const auto &window : g_windows)
            {
                if (!window->closed && window->Name() == name) return true;
            }
            return false;
        }

        bool CloseNamed(const std::string &name)
        {
            bool any = false;
            for (auto &window : g_windows)
            {
                if (window->closed || window->Name() != name) continue;
                Log("Windows: %s closed", name.c_str());
                window->Close();
                any = true;
            }
            return any;
        }

        // Shift and Ctrl, as the keys the windows took left them or as the keyboard has them (they may have been
        // pressed for the game). A test run (the harness): its own keys only, not whoever types at the machine meanwhile.
#ifdef _WIN32
        static bool Keyboard()
        {
            return true;
        }
#endif

        static bool Shift()
        {
#ifdef _WIN32
            if (Keyboard() && (GetKeyState(VK_SHIFT) & 0x8000)) return true;
#endif
            return g_shift;
        }

        // (Not with Alt: AltGr is Ctrl and Alt to Windows, and types Polish ą, Czech @ and more. No shortcut here
        // takes Ctrl with Alt.)
        static bool Ctrl()
        {
#ifdef _WIN32
            if (Keyboard() && (GetKeyState(VK_MENU) & 0x8000)) return false;
            if (Keyboard() && (GetKeyState(VK_CONTROL) & 0x8000)) return true;
#endif
            return g_ctrl && !g_alt;
        }

        // A key for the field that has the keyboard: the clipboard's keys, then the field's own. True if it took it.
        static bool FieldKey(TextEdit *field, int key, bool shift, bool ctrl, bool first)
        {
            if ((ctrl && key == 'v') || (shift && key == 277))
            {
                field->Paste(ReadClipboard());
                if (first) Log("Windows: pasted into \"%s\": %u characters now", field->name.c_str(), (unsigned)field->text.size());
                return true;
            }
            if (ctrl && (key == 'c' || key == 277))
            {
                WriteClipboard(field->Selected() ? field->Selection() : field->text);
                return true;
            }
            if ((ctrl && key == 'x') || (shift && key == 127))
            {
                // (Cut: what is selected; nothing when nothing is.)
                if (field->Selected())
                {
                    WriteClipboard(field->Selection());
                    field->Erase();
                }
                return true;
            }
            return field->Key(key, shift, ctrl);
        }

        // The key held down, again: after a moment, then many times a second, as a keyboard repeats it.
        static void Repeat()
        {
            if (!g_heldKey) return;
            Window *top = Top();
            if (!top || top->Focus() != g_heldField)
            {
                g_heldKey = 0;
                return;
            }
            if (!g_heldRepeats && !g_heldChar) return;
            double now = RealMs();
            for (int i = 0; i < 8 && now >= g_heldNext; ++i)   // (a few at once after a slow frame, no more)
            {
                if (g_heldChar) g_heldField->Insert(g_heldChar);
                else FieldKey(g_heldField, g_heldKey, g_heldShift, g_heldCtrl, false);
                g_heldNext += REPEAT_EVERY_MS;
            }
            if (now >= g_heldNext) g_heldNext = now + REPEAT_EVERY_MS;
        }

        void Render()
        {
            // (Closed outside the windows' input too, as a restore's PutBack closes a question answered before it
            // (CloseNamed): off the stack now, else it would be drawn on until the next window opens.)
            Settle();
            g_closed.clear();
            g_quiet = false;
            if (g_openingKey > 0) --g_openingKey;
            // (By index: a window may open another while it is drawn, which moves the list.)
            g_tip.clear();
            for (size_t i = 0; i < g_windows.size(); ++i)
            {
                Window *window = g_windows[i].get();
                window->placed.clear();
                window->closeBox = Style::Box();
                g_drawing = window;
                window->Render();
            }
            g_drawing = nullptr;
            RenderTip();
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            Repeat();
        }

        // Each of these: true when Rewind's windows took the input (the game doesn't see it).
        bool MouseMove(int x, int y)
        {
            g_mouseX = x;
            g_mouseY = y;
            if (g_dragging && Top() && Top()->Focus() == g_dragging) g_dragging->Drag(x, y);
            if (Window *holder = Holder()) holder->Drag(x, y);
            return IsOpen() || g_quiet;
        }

        bool MouseButton(int x, int y, bool right, bool down)
        {
            Window *top = Top();
            if (!right && !down) g_dragging = nullptr;
            if (!right && !down) g_barHeld = nullptr;
            if (!right && !down)
            {
                Window *holder = Holder();
                g_held = nullptr;
                if (holder) holder->Drop();
            }
            if (!top) return g_quiet;
            if (down && right)
            {
                g_heldKey = 0;
                top->RightClick(x, y);
            }
            else if (down && top->closeBox.Contains(x, y))
            {
                g_heldKey = 0;
                top->Key(27);   // (the X: what Escape does)
            }
            else if (down)
            {
                g_heldKey = 0;
                top->Click(x, y);
                // (A click in the field that has the keyboard, perhaps since this click: the caret goes there.)
                TextEdit *field = top->closed ? nullptr : top->Focus();
                if (field && field->box.Contains(x, y))
                {
                    double now = RealMs();
                    bool twice = now - g_clickAt < 400.0 && std::abs(x - g_clickX) < 4 && std::abs(y - g_clickY) < 4;
                    field->Press(x, y, Shift(), twice);
                    g_dragging = field;
                    g_clickAt = twice ? -1e9 : now;
                    g_clickX = x;
                    g_clickY = y;
                }
            }
            Settle();
            return true;
        }

        bool Key(int key, bool down)
        {
            // (Shift and Ctrl as the keys left them, or as the keyboard has them: they may have been pressed for the game.)
            if (key == 303 || key == 304) g_shift = down;
            if (key == 305 || key == 306) g_ctrl = down;
            if (key == 307 || key == 308 || key == 313) g_alt = down;   // (Alt, the right one or AltGr, the left one)
            Window *top = Top();
            bool modifier = key >= 300 && key <= 313;   // (Shift, Ctrl, Alt and the lock keys: they hold nothing up)
            if (down && !modifier) g_openingKey = top ? 0 : 2;
            if (!top) return g_quiet;
            if (!down && key == g_heldKey) g_heldKey = 0;
            if (!down && key == g_dropText) g_dropText = 0;   // (its text event comes with the press, if at all)
            if (down && !modifier)
            {
                bool shift = Shift(), ctrl = Ctrl();
                g_dropText = 0;
                g_heldKey = 0;
                TextEdit *field = top->Focus();
                bool taken = field && FieldKey(field, key, shift, ctrl, true);
                if (!taken) top->Key(key);
                if (ctrl && key >= 'a' && key <= 'z') g_dropText = key;
                // (Held from now on: an editing key repeats; any other key's character does, once it has come as text.
                // Not the window's keys, nor the clipboard's but the paste.)
                bool windows = key == 13 || key == 271 || key == 27 || key == 9;
                bool once = (ctrl && key >= 'a' && key <= 'z' && key != 'v') || (taken && (key == 13 || key == 271));
                if (field && !top->closed && top->Focus() == field && (taken || !windows) && !once)
                {
                    g_heldKey = key;
                    g_heldChar = 0;
                    g_heldRepeats = taken;
                    g_heldShift = shift;
                    g_heldCtrl = ctrl;
                    g_heldField = field;
                    g_heldNext = RealMs() + REPEAT_AFTER_MS;
                }
            }
            Settle();
            return true;
        }

        void LostFocus()
        {
            g_heldKey = 0;
            g_dragging = nullptr;
            g_shift = g_ctrl = g_alt = false;
        }

        bool Wheel(int steps)
        {
            Window *top = Top();
            if (!top) return g_quiet;
            top->Wheel(steps);
            Settle();
            return true;
        }

        bool Text(int ch)
        {
            Window *top = Top();
            const bool opening = g_openingKey > 0;
            g_openingKey = 0;
            if (!top) return g_quiet;
            // (Control characters too, such as an Enter that also comes as text: the keys are taken as keys.)
            // (Nor a Ctrl key's letter, if the platform sends one, nor the character of the key that opened the window.)
            TextEdit *field = top->Focus();
            bool dropped = opening || (g_dropText && (ch == g_dropText || ch == g_dropText - 32));
            g_dropText = 0;
            if (field && ch >= 32 && ch != 127 && !dropped)
            {
                field->Insert((uint32_t)ch);
                // (The character of the key held down: it repeats while the key stays down.)
                if (g_heldKey && g_heldField == field && !g_heldRepeats && !g_heldChar) g_heldChar = (uint32_t)ch;
            }
            Settle();
            return true;
        }

        // FTL's pointer where the mouse is, as MouseControl::OnRender draws it (it doesn't see the moves the windows
        // take, and the game's state keeps the mouse where the game last saw it).
        void RenderPointer(GL_Texture *pointer)
        {
            if (!pointer || g_mouseX < 0) return;
            CSurface::GL_BlitPixelImage(pointer, (float)g_mouseX, (float)g_mouseY, 32.f, 32.f, 0.f, GL_Color(1.f, 1.f, 1.f, 1.f), false
#ifdef FTL_1_6_22
                                        , false   // (1.6.22's: false as FTL's own calls pass)
#endif
            );
        }

        bool OtherInput()
        {
            return IsOpen() || g_quiet;
        }

        // ---- Controls

        void Button::Render(float x, float y, float w, float h)
        {
            box = Style::Box(x, y, w, h);
            Style::Button(x, y, w, h, label, font, !enabled ? Style::Look::Off : marked || Hover(box) ? Style::Look::Hover : Style::Look::Idle);
            Place(name, box);
        }

        bool Button::Hit(int x, int y) const { return enabled && box.Contains(x, y); }

        void CheckBox::Render(float x, float y)
        {
            float textWidth = (float)freetype::easy_measureWidth(FONT, label);
            box = Style::Box(x, y, Style::CHECK_SIZE + 10.f + textWidth, Style::CHECK_SIZE);
            Style::CheckBox(x, y, on && enabled, enabled && Hover(box));
            CSurface::GL_SetColor(enabled ? GL_Color(0.88f, 0.9f, 0.92f, 1.f) : GL_Color(0.43f, 0.45f, 0.47f, 1.f));
            freetype::easy_print(FONT, x + Style::CHECK_SIZE + 10.f, y + 5.f, label);
            Place(name, box);
        }

        bool CheckBox::Toggle(int x, int y)
        {
            if (!enabled || !box.Contains(x, y)) return false;
            on = !on;
            return true;
        }

        static const float CHOICE_ROW = 26.f;

        // Where an open list's items are: under the field, or above it where the screen ends first.
        static Style::Box ChoiceList(const Choice &choice)
        {
            const float h = CHOICE_ROW * (float)choice.items.size() + 4.f;
            const float below = choice.box.y + choice.box.h + 2.f;
            const float y = below + h <= 716.f ? below : choice.box.y - 2.f - h;
            return Style::Box(choice.box.x, y, choice.box.w, h);
        }

        void Choice::Render(float x, float y, float w)
        {
            const float h = 30.f;
            box = Style::Box(x, y, w, h);
            if (!enabled) open = false;
            const Style::Look look = !enabled ? Style::Look::Off : open || Hover(box) ? Style::Look::Hover : Style::Look::Idle;
            Style::CutRect(x, y, w, h, 3.f, Style::ButtonBody(look));
            Style::CutRect(x + 2.f, y + 2.f, w - 4.f, h - 4.f, 2.f, GL_Color(8.f / 255.f, 10.f / 255.f, 14.f / 255.f, 1.f));
            const std::string label = picked >= 0 && picked < (int)items.size() ? items[picked].second : std::string();
            CSurface::GL_SetColor(enabled ? GL_Color(1.f, 1.f, 1.f, 1.f) : GL_Color(0.45f, 0.47f, 0.5f, 1.f));
            PrintFit(FONT, x + 10.f, y + std::floor((h - Style::LineHeight(FONT)) / 2.f) + 3.f, label, w - 40.f);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            // (The arrow: a small triangle pointing down, at the right.)
            const float ax = x + w - 22.f, ay = y + std::floor(h / 2.f) - 3.f;
            for (int row = 0; row < 6; ++row) CSurface::GL_DrawRect(ax + row, ay + row, 12.f - 2.f * row, 1.f, Style::ButtonBody(look));
            Place(name, box);
        }

        void Choice::RenderList()
        {
            if (!open) return;
            const Style::Box list = ChoiceList(*this);
            Style::CutRect(list.x, list.y, list.w, list.h, 3.f, Style::ButtonBody(Style::Look::Idle));
            Style::CutRect(list.x + 2.f, list.y + 2.f, list.w - 4.f, list.h - 4.f, 2.f, GL_Color(0.04f, 0.05f, 0.07f, 1.f));
            for (size_t i = 0; i < items.size(); ++i)
            {
                const Style::Box row(list.x + 2.f, list.y + 2.f + CHOICE_ROW * (float)i, list.w - 4.f, CHOICE_ROW);
                const bool greyed = std::find(off.begin(), off.end(), items[i].first) != off.end();
                const bool hover = !greyed && Hover(row);
                if (hover) CSurface::GL_DrawRect(row.x, row.y, row.w, row.h, GL_Color(0.25f, 0.3f, 0.38f, 1.f));
                CSurface::GL_SetColor(greyed ? GL_Color(0.4f, 0.42f, 0.45f, 1.f)
                                      : (int)i == picked ? Style::ButtonBody(Style::Look::Hover) : GL_Color(0.88f, 0.9f, 0.92f, 1.f));
                PrintFit(FONT, row.x + 8.f, row.y + std::floor((CHOICE_ROW - Style::LineHeight(FONT)) / 2.f) + 3.f, items[i].second, row.w - 16.f);
                Place(name + ":" + items[i].first, row);
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        bool Choice::Click(int x, int y, bool &changed)
        {
            changed = false;
            if (open)
            {
                const Style::Box list = ChoiceList(*this);
                open = false;
                if (list.Contains(x, y))
                {
                    const int i = (int)((float)y - list.y - 2.f) / (int)CHOICE_ROW;
                    if (i >= 0 && i < (int)items.size() && i != picked &&
                        std::find(off.begin(), off.end(), items[i].first) == off.end())   // (a greyed one: nothing)
                    {
                        picked = i;
                        changed = true;
                    }
                }
                return true;   // (a click anywhere closes the list, and does nothing else)
            }
            if (!enabled || !box.Contains(x, y)) return false;
            open = true;
            return true;
        }

        std::string Choice::Value() const { return picked >= 0 && picked < (int)items.size() ? items[picked].first : std::string(); }

        void Choice::Set(const std::string &value)
        {
            picked = 0;
            for (size_t i = 0; i < items.size(); ++i)
            {
                if (items[i].first == value) picked = (int)i;
            }
        }

        void TextEdit::Set(const std::string &utf8)
        {
            text = Decode(utf8);
            if (text.size() > max) text.resize(max);
            if (!multiline) text.erase(std::remove(text.begin(), text.end(), U'\n'), text.end());
            caret = mark = text.size();
            wrapped = -1.f;
        }

        std::string TextEdit::Get() const { return Utf8(text, 0, text.size()); }

        std::u32string TextEdit::Selection() const
        {
            size_t from = std::min(std::min(mark, caret), text.size()), to = std::min(std::max(mark, caret), text.size());
            return text.substr(from, to - from);
        }

        void TextEdit::SelectAll()
        {
            mark = 0;
            caret = text.size();
        }

        bool TextEdit::Erase()
        {
            size_t from = std::min(std::min(mark, caret), text.size()), to = std::min(std::max(mark, caret), text.size());
            caret = mark = from;
            if (to == from) return false;
            text.erase(from, to - from);
            wrapped = -1.f;
            return true;
        }

        void TextEdit::Insert(uint32_t ch)
        {
            if (ch == '\n' && !multiline) return;
            // (What is selected makes room for it, in a full field too.)
            if (text.size() >= max && !Selected()) return;
            Erase();
            if (text.size() >= max) return;
            text.insert(text.begin() + caret, (char32_t)ch);
            mark = ++caret;
            wrapped = -1.f;
        }

        static bool Blank(char32_t c) { return c == U' ' || c == U'\n' || c == U'\t'; }

        // The edge of the word before or after a place: over the blanks next to it, then over the word.
        size_t TextEdit::Word(size_t from, bool forward) const
        {
            size_t at = std::min(from, text.size());
            if (forward)
            {
                while (at < text.size() && !Blank(text[at])) ++at;
                while (at < text.size() && Blank(text[at])) ++at;
            }
            else
            {
                while (at > 0 && Blank(text[at - 1])) --at;
                while (at > 0 && !Blank(text[at - 1])) --at;
            }
            return at;
        }

        // The character at a place of the field as it was last drawn: the nearest gap between two characters.
        size_t TextEdit::At(int x, int y) const
        {
            float tx = (float)x - (box.x + 10.f);
            size_t from = std::min(first, text.size()), to = text.size();
            if (multiline)
            {
                if (lines.empty()) return std::min(caret, text.size());
                float lineHeight = Style::LineHeight(FONT);
                int row = (int)std::floor(((float)y - (box.y + 6.f)) / lineHeight) + (int)first;
                row = std::max(0, std::min(row, (int)lines.size() - 1));
                from = lines[row].first;
                to = lines[row].second;
            }
            size_t best = from;
            float bestGap = std::fabs(tx);
            for (size_t i = from + 1; i <= to; ++i)
            {
                float width = Width(text, from, i), gap = std::fabs(width - tx);
                if (gap < bestGap)
                {
                    bestGap = gap;
                    best = i;
                }
                else if (width > tx) break;
            }
            return best;
        }

        void TextEdit::Press(int x, int y, bool shift, bool twice)
        {
            size_t at = At(x, y);
            if (twice)
            {
                size_t from = at, to = at;   // (the word there)
                while (from > 0 && !Blank(text[from - 1])) --from;
                while (to < text.size() && !Blank(text[to])) ++to;
                mark = from;
                caret = to;
                return;
            }
            caret = at;
            if (!shift) mark = caret;
        }

        void TextEdit::Drag(int x, int y)
        {
            caret = At(x, y);
        }

        // Pasted text: without the white space around it; a line break a new line where the field has them (else a
        // space), a tab a space, other control characters left out; as much as the field takes.
        void TextEdit::Paste(const std::u32string &pasted)
        {
            auto blank = [](char32_t c) { return c == U' ' || c == U'\t' || c == U'\r' || c == U'\n'; };
            size_t from = 0, to = pasted.size();
            while (from < to && blank(pasted[from])) ++from;
            while (to > from && blank(pasted[to - 1])) --to;
            if (from < to) Erase();   // (over what is selected)
            for (size_t i = from; i < to; ++i)
            {
                char32_t c = pasted[i];
                if (c == U'\r') continue;
                if (c == U'\n' && !(multiline && newlines)) c = U' ';
                if (c == U'\t') c = U' ';
                if ((c < 32 && c != U'\n') || c == 127) continue;
                Insert((uint32_t)c);
            }
        }

        // The lines of a multi-line field: paragraphs (at '\n') broken where a line is full, after a space if there is one.
        void TextEdit::Wrap(float width)
        {
            if (wrapped == width) return;
            wrapped = width;
            lines.clear();
            size_t start = 0;
            while (true)
            {
                size_t end = text.find(U'\n', start);
                if (end == std::u32string::npos) end = text.size();
                size_t from = start;
                while (Width(text, from, end) > width && end - from > 1)
                {
                    size_t lo = from + 1, hi = end;   // the longest part that fits (at least a character)
                    while (lo < hi)
                    {
                        size_t mid = (lo + hi + 1) / 2;
                        if (Width(text, from, mid) <= width) lo = mid;
                        else hi = mid - 1;
                    }
                    size_t space = text.rfind(U' ', lo - 1);
                    if (space != std::u32string::npos && space >= from) lo = space + 1;
                    lines.emplace_back(from, lo);
                    from = lo;
                }
                lines.emplace_back(from, end);
                if (end >= text.size()) break;
                start = end + 1;
            }
        }

        size_t TextEdit::CaretLine() const
        {
            size_t line = 0;
            for (size_t i = 0; i < lines.size(); ++i)
            {
                if (lines[i].first <= caret) line = i;
            }
            return line;
        }

        bool TextEdit::Key(int key, bool shift, bool ctrl)
        {
            caret = std::min(caret, text.size());
            mark = std::min(mark, text.size());
            // (Left and Right without Shift let a selection go at its end on that side, as editors do.)
            size_t from = std::min(mark, caret), to = std::max(mark, caret);
            bool had = Selected();
            switch (key)
            {
            case 8:   // Backspace: what is selected, else the character (with Ctrl: the word) before the caret
                if (!Erase() && caret > 0)
                {
                    size_t start = ctrl ? Word(caret, false) : caret - 1;
                    text.erase(start, caret - start);
                    caret = mark = start;
                }
                break;
            case 127:   // Delete: what is selected, else the character (with Ctrl: the word) after the caret
                if (!Erase() && caret < text.size())
                {
                    size_t end = ctrl ? Word(caret, true) : caret + 1;
                    text.erase(caret, end - caret);
                }
                break;
            case 276:   // Left
                if (had && !shift && !ctrl) caret = from;
                else if (ctrl) caret = Word(caret, false);
                else if (caret > 0) --caret;
                if (!shift) mark = caret;
                return true;
            case 275:   // Right
                if (had && !shift && !ctrl) caret = to;
                else if (ctrl) caret = Word(caret, true);
                else if (caret < text.size()) ++caret;
                if (!shift) mark = caret;
                return true;
            case 278:   // Home: the line's start (with Ctrl: the text's)
                caret = multiline && !lines.empty() && !ctrl ? lines[CaretLine()].first : 0;
                if (!shift) mark = caret;
                return true;
            case 279:   // End
                caret = multiline && !lines.empty() && !ctrl ? lines[CaretLine()].second : text.size();
                if (!shift) mark = caret;
                return true;
            case 'a':   // Ctrl+A: all of it
                if (!ctrl) return false;
                SelectAll();
                return true;
            case 13: case 271:   // Enter: a new line in a multi-line field; the window's otherwise
                if (!multiline || !newlines) return false;
                Insert('\n');
                return true;
            case 273: case 274:   // Up, Down: the line above or below, as near the same place as it goes
            {
                if (!multiline || lines.empty()) return false;
                size_t line = CaretLine();
                if ((key == 273 && line == 0) || (key == 274 && line + 1 >= lines.size()))
                {
                    if (shift) caret = key == 273 ? 0 : text.size();   // (no line there: selects to the text's end)
                    else mark = caret;
                    return true;
                }
                float x = Width(text, lines[line].first, caret);
                const auto &row = lines[key == 273 ? line - 1 : line + 1];
                size_t best = row.first;
                for (size_t i = row.first; i <= row.second; ++i)
                {
                    if (std::fabs(Width(text, row.first, i) - x) < std::fabs(Width(text, row.first, best) - x)) best = i;
                }
                caret = best;
                if (!shift) mark = caret;
                return true;
            }
            default: return false;   // (the characters come as text)
            }
            wrapped = -1.f;
            return true;
        }

        void TextEdit::Render(float x, float y, float w, float h, bool focus)
        {
            box = Style::Box(x, y, w, h);
            if (framed) Style::Field(x, y, w, h, focus);
            Place(name, box);
            const float lineHeight = Style::LineHeight(FONT), room = w - 20.f;
            const GL_Color selected(0.25f, 0.55f, 0.9f, 0.55f);
            caret = std::min(caret, text.size());
            mark = std::min(mark, text.size());
            bool blink = focus && std::fmod(RealMs(), 1000.0) < 600.0;
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            if (!multiline)
            {
                // The part around the caret, as much as fits.
                if (caret < first) first = caret;
                while (first < caret && Width(text, first, caret) > room) ++first;
                size_t to = text.size();
                while (to > first && Width(text, first, to) > room) --to;
                float ty = y + std::floor((h - lineHeight) / 2.f) + 3.f;
                size_t selFrom = std::max(std::min(mark, caret), first), selTo = std::min(std::max(mark, caret), to);
                if (focus && selTo > selFrom)
                {
                    CSurface::GL_DrawRect(x + 10.f + Width(text, first, selFrom), y + 6.f, Width(text, selFrom, selTo) + 1.f, h - 12.f, selected);
                    CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
                }
                freetype::easy_print(FONT, x + 10.f, ty, Utf8(text, first, to));
                if (blink) CSurface::GL_DrawRect(x + 10.f + Width(text, first, caret) + 1.f, y + 6.f, 1.f, h - 12.f, GL_Color(1.f, 1.f, 1.f, 1.f));
                return;
            }
            Wrap(room);
            size_t rows = (size_t)std::max(1.f, std::floor((h - 12.f) / lineHeight));
            size_t line = CaretLine();
            if (line < first) first = line;
            if (line >= first + rows) first = line + 1 - rows;
            for (size_t i = first; i < lines.size() && i < first + rows; ++i)
            {
                float ly = y + 6.f + (float)(i - first) * lineHeight;
                size_t low = std::min(mark, caret), high = std::max(mark, caret);
                if (focus && high > low && high > lines[i].first && low <= lines[i].second)
                {
                    // (A line the selection runs past shows a little more: its end is selected too.)
                    size_t selFrom = std::max(low, lines[i].first), selTo = std::min(high, lines[i].second);
                    float more = high > lines[i].second ? 6.f : 1.f;
                    CSurface::GL_DrawRect(x + 10.f + Width(text, lines[i].first, selFrom), ly + 1.f, Width(text, selFrom, selTo) + more, lineHeight - 2.f, selected);
                    CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
                }
                freetype::easy_print(FONT, x + 10.f, ly + 3.f, Utf8(text, lines[i].first, lines[i].second));
                if (blink && i == line) CSurface::GL_DrawRect(x + 10.f + Width(text, lines[i].first, caret) + 1.f, ly + 1.f, 1.f, lineHeight - 2.f, GL_Color(1.f, 1.f, 1.f, 1.f));
            }
            // How much there is (when it gets near the end).
            if (counted && text.size() * 10 >= max * 8)
            {
                std::string count = std::to_string(text.size()) + " / " + std::to_string(max);
                CSurface::GL_SetColor(GL_Color(0.7f, 0.72f, 0.75f, 1.f));
                freetype::easy_printRightAlign(10, x + w - 8.f, y + h - 16.f, count);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }
        }

        int List::Visible() const { return std::max(1, (int)std::floor((box.h - 8.f) / rowHeight)); }

        void List::Show(int row)
        {
            if (row < 0) return;
            if (row < first) first = row;
            if (row >= first + Visible()) first = row + 1 - Visible();
        }

        void List::Render(float x, float y, float w, float h, const std::function<void(int, float, float, float, float)> &row)
        {
            box = Style::Box(x, y, w, h);
            Style::Field(x, y, w, h, false);
            int visible = Visible();
            first = std::max(0, std::min(first, count - visible));
            bool scrolling = count > visible;
            float rowWidth = w - 8.f - (scrolling ? 14.f : 0.f);
            for (int i = 0; i < visible && first + i < count; ++i)
            {
                int index = first + i;
                Style::Box rowBox(x + 4.f, y + 4.f + rowHeight * i, rowWidth, rowHeight);
                if (index == picked) CSurface::GL_DrawRect(rowBox.x, rowBox.y, rowBox.w, rowBox.h, GL_Color(1.f, 0.9f, 0.37f, 0.28f));
                else if (Hover(rowBox)) CSurface::GL_DrawRect(rowBox.x, rowBox.y, rowBox.w, rowBox.h, GL_Color(1.f, 1.f, 1.f, 0.08f));
                row(index, rowBox.x, rowBox.y, rowBox.w, rowBox.h);
                Place(name + ":" + std::to_string(index), rowBox);
            }
            bar = Style::Box();
            if (scrolling)
            {
                // The scroll bar: its track, and the part shown.
                bar = Style::Box(x + w - 16.f, y + 4.f, 12.f, h - 8.f);
                CSurface::GL_DrawRect(bar.x, bar.y, bar.w, bar.h, GL_Color(1.f, 1.f, 1.f, 0.08f));
                float thumb = std::max(20.f, bar.h * visible / (float)count);
                // (Held by its thumb: the list follows the mouse; the rows drawn above are a frame behind.)
                if (g_barHeld == this && bar.h > thumb)
                {
                    float to = ((float)g_mouseY - g_barGrab - bar.y) / (bar.h - thumb);
                    first = std::max(0, std::min((int)std::lround(to * (count - visible)), count - visible));
                }
                float at = bar.y + (bar.h - thumb) * first / (float)std::max(1, count - visible);
                Style::CutRect(bar.x + 2.f, at, bar.w - 4.f, thumb, 2.f,
                               Style::ButtonBody(Hover(bar) || g_barHeld == this ? Style::Look::Hover : Style::Look::Idle));
            }
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        int List::Click(int x, int y)
        {
            if (bar.Contains(x, y))
            {
                // Above the part shown: a page up; below it: a page down.
                float thumb = std::max(20.f, bar.h * Visible() / (float)count);
                float at = bar.y + (bar.h - thumb) * first / (float)std::max(1, count - Visible());
                Wheel(y < at ? -Visible() : y > at + thumb ? Visible() : 0);
                if (y >= at && y <= at + thumb)
                {
                    g_barHeld = this;   // (until the button is let go: MouseButton)
                    g_barGrab = (float)y - at;
                }
                return -1;
            }
            if (!box.Contains(x, y)) return -1;
            int index = first + (int)std::floor((y - box.y - 4.f) / rowHeight);
            if (index < first || index >= count || index >= first + Visible()) return -1;
            picked = index;
            return index;
        }

        void List::Wheel(int steps)
        {
            first = std::max(0, std::min(first + steps, count - Visible()));
        }

        bool List::Key(int key)
        {
            int page = Visible();
            switch (key)
            {
            case 273: picked = std::max(0, picked - 1); break;                  // Up
            case 274: picked = std::min(count - 1, picked + 1); break;          // Down
            case 280: picked = std::max(0, picked - page); break;               // Page Up
            case 281: picked = std::min(count - 1, std::max(0, picked) + page); break;   // Page Down
            case 278: picked = 0; break;                                        // Home
            case 279: picked = count - 1; break;                                // End
            default: return false;
            }
            if (count == 0) picked = -1;
            Show(picked);
            return true;
        }

        // ---- A notice: a title, a text, buttons

        struct Notice : Window
        {
            std::string title, text;
            std::vector<Button> buttons;
            std::function<void(int)> done;

            std::string Name() const override { return "notice \"" + title + "\""; }

            void Choose(int index)
            {
                Log("Windows: %s: %s", Name().c_str(), index >= 0 ? buttons[index].label.c_str() : "closed");
                Close();
                if (done) done(index);
            }

            // It only tells something (an OK, and no CANCEL beside it): it has the X. One that asks has its answers.
            bool Tells() const
            {
                bool ok = false;
                for (const Button &button : buttons)
                {
                    if (button.label == "CANCEL") return false;
                    ok = ok || button.label == "OK";
                }
                return ok;
            }

            void Render() override
            {
                const float w = Style::DialogWidth(560.f, title), textW = w - 60.f;
                const std::vector<std::string> lines = Style::Wrap(FONT, text, textW, 26);
                const float textH = Style::LineHeight(FONT) + Style::LinePitch(FONT) * (float)(std::max<size_t>(1, lines.size()) - 1);
                float h = 130.f + textH, x = std::floor((1280.f - w) / 2.f), y = std::max(60.f, (720.f - h) / 2.f);
                if (Tells()) Frame(x, y, w, h, title);
                else Style::Dialog(x, y, w, h, title);
                CSurface::GL_SetColor(GL_Color(0.92f, 0.94f, 0.95f, 1.f));
                Style::PrintLines(FONT, x + 30.f, y + 34.f, lines);
                // The first button (Enter's) on the right, yellow while the mouse isn't on another one; the others to
                // its left.
                bool otherHovered = false;
                for (size_t i = 1; i < buttons.size(); ++i) otherHovered = otherHovered || Hover(buttons[i].box);
                float bx = x + w - 30.f;
                for (size_t i = 0; i < buttons.size(); ++i)
                {
                    float bw = std::max(110.f, (float)freetype::easy_measureWidth(FONT, buttons[i].label) + 40.f);
                    bx -= bw;
                    buttons[i].marked = i == 0 && !otherHovered;
                    buttons[i].Render(bx, y + h - 64.f, bw, 34.f);
                    bx -= 12.f;
                }
            }

            void Click(int x, int y) override
            {
                for (size_t i = 0; i < buttons.size(); ++i)
                {
                    if (buttons[i].Hit(x, y)) Choose((int)i);
                }
            }

            void Key(int key) override
            {
                if (key == 13 || key == 271) Choose(0);
                else if (key == 27) Choose(-1);
            }
        };

        bool CloseNotice(const std::string &title)
        {
            const std::string name = "notice \"" + title + "\"";
            bool any = false;
            for (auto &window : g_windows)
            {
                if (window->closed || window->Name() != name) continue;
                Log("Windows: %s closed", name.c_str());
                window->Close();
                any = true;
            }
            return any;
        }

        void ShowNotice(const std::string &title, const std::string &text, const std::vector<std::string> &labels, std::function<void(int)> done)
        {
            Notice *notice = new Notice();
            notice->title = title;
            notice->text = text;
            for (const std::string &label : labels)
            {
                Button button;
                button.label = label;
                button.name = label;
                for (char &c : button.name) c = (char)std::tolower((unsigned char)c);
                notice->buttons.push_back(button);
            }
            notice->done = done;
            Open(notice);
        }

        // ---- A menu at the mouse: a right click's

        struct MenuWindow : Window
        {
            static constexpr float ROW = 28.f;
            int atX = 0, atY = 0, picked = -1;
            bool byMouse = false;                // (picked by the mouse over it: no longer once it is elsewhere)
            std::vector<MenuItem> items;
            std::vector<Style::Box> rows;
            std::function<void(const std::string &)> done;

            std::string Name() const override { return "menu"; }

            void Render() override
            {
                float w = 150.f;
                for (const MenuItem &item : items) w = std::max(w, (float)freetype::easy_measureWidth(FONT, item.label) + 32.f);
                w = std::ceil(w);
                const float h = ROW * (float)items.size() + 10.f;
                // (At the mouse: up or to the left of it where the screen ends.)
                const float x = std::max(4.f, (float)atX + w > 1276.f ? (float)atX - w : (float)atX);
                const float y = std::max(4.f, (float)atY + h > 716.f ? (float)atY - h : (float)atY);
                Style::CutRect(x, y, w, h, 4.f, Style::ButtonBody(Style::Look::Idle));
                Style::CutRect(x + 2.f, y + 2.f, w - 4.f, h - 4.f, 3.f, Style::FrameLine());
                Style::CutRect(x + 3.f, y + 3.f, w - 6.f, h - 6.f, 2.f, GL_Color(0.04f, 0.05f, 0.07f, 1.f));
                Place("menu", Style::Box(x, y, w, h));
                rows.clear();
                if (byMouse) picked = -1;
                byMouse = false;
                for (size_t i = 0; i < items.size(); ++i)
                {
                    const MenuItem &item = items[i];
                    const Style::Box row(x + 5.f, y + 5.f + ROW * (float)i, w - 10.f, ROW);
                    rows.push_back(row);
                    if (Hover(row))
                    {
                        picked = (int)i;
                        byMouse = true;
                    }
                    const bool lit = item.enabled && picked == (int)i;
                    if (lit) CSurface::GL_DrawRect(row.x, row.y, row.w, row.h, Style::ButtonBody(Style::Look::Hover));
                    CSurface::GL_SetColor(lit ? Style::ButtonText() : item.enabled ? GL_Color(0.9f, 0.92f, 0.94f, 1.f) : GL_Color(0.43f, 0.45f, 0.47f, 1.f));
                    freetype::easy_print(FONT, row.x + 11.f, row.y + std::floor((ROW - Style::LineHeight(FONT)) / 2.f) + 3.f, item.label);
                    if (!item.enabled && !item.why.empty()) Tip(row, item.why);
                    Place(item.name, row);
                }
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Choose(int index)
            {
                if (index < 0 || index >= (int)items.size() || !items[index].enabled) return;
                const std::string name = items[index].name;
                Log("Windows: menu: %s", items[index].label.c_str());
                Close();
                if (done) done(name);
            }

            void Click(int x, int y) override
            {
                for (size_t i = 0; i < rows.size(); ++i)
                {
                    if (rows[i].Contains(x, y)) return Choose((int)i);
                }
                Close();
            }

            // (Beside the menu: the window under it gets the click, and opens the menu of what is there.)
            void RightClick(int x, int y) override
            {
                for (const Style::Box &row : rows)
                {
                    if (row.Contains(x, y)) return;
                }
                Close();
                if (Window *below = Top()) below->RightClick(x, y);
            }

            void Key(int key) override
            {
                if (key == 27) return Close();
                if (key == 13 || key == 271) return Choose(picked);
                const int step = key == 273 ? -1 : key == 274 ? 1 : 0, n = (int)items.size();
                for (int i = 0; step && i < n; ++i)
                {
                    picked = picked < 0 ? (step > 0 ? 0 : n - 1) : (picked + step + n) % n;
                    if (items[picked].enabled) break;
                }
            }
        };

        void ShowMenu(int x, int y, const std::vector<MenuItem> &items, std::function<void(const std::string &)> done)
        {
            MenuWindow *menu = new MenuWindow();
            menu->atX = x;
            menu->atY = y;
            menu->items = items;
            menu->done = done;
            Open(menu);
        }

        // ---- A run to start: a line, the run in bold, a note, perhaps a checkbox; START RUN and CANCEL

        struct RunWindow : Window
        {
            std::string title, lead, bold, note;
            bool checking = false;
            CheckBox check;
            Button start, cancel;
            std::function<void(bool, bool)> done;

            std::string Name() const override { return "run \"" + title + "\""; }

            void Finish(bool started)
            {
                Log("Windows: %s: %s%s", Name().c_str(), started ? "START RUN" : "CANCEL",
                    checking ? (check.on ? " (checked)" : " (not checked)") : "");
                Close();
                if (done) done(started, checking && check.on);
            }

            void Render() override
            {
                // (The lead, the bold line and the checkbox are one line each: the window is as wide as they need.)
                float lines = std::max((float)freetype::easy_measureWidth(FONT, lead), (float)freetype::easy_measureWidth(FONT, bold) + 1.f);
                if (checking) lines = std::max(lines, Style::CHECK_SIZE + 10.f + (float)freetype::easy_measureWidth(FONT, check.label));
                const float w = Style::DialogWidth(560.f, title, lines), textW = w - 60.f;
                float noteH = note.empty() ? 0.f : freetype::easy_measurePrintLines(FONT, 0.f, 0.f, (int)textW, note).y + 16.f;
                float h = 34.f + 26.f + 34.f + noteH + (checking ? 36.f : 0.f) + 74.f;
                float x = std::floor((1280.f - w) / 2.f), y = std::max(60.f, (720.f - h) / 2.f);
                Style::Dialog(x, y, w, h, title);
                float at = y + 34.f;
                CSurface::GL_SetColor(GL_Color(0.75f, 0.8f, 0.84f, 1.f));
                freetype::easy_print(FONT, x + 30.f, at, lead);
                at += 26.f;
                // (Bold: the line drawn twice, a pixel apart: FTL's fonts have no bold of this size.)
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
                freetype::easy_print(FONT, x + 30.f, at, bold);
                freetype::easy_print(FONT, x + 31.f, at, bold);
                at += 34.f;
                if (!note.empty())
                {
                    CSurface::GL_SetColor(GL_Color(0.75f, 0.8f, 0.84f, 1.f));
                    freetype::easy_printAutoNewlines(FONT, x + 30.f, at, (int)textW, note);
                    at += noteH;
                }
                if (checking) check.Render(x + 30.f, at);
                bool cancelHovered = Hover(cancel.box);
                start.marked = !cancelHovered;
                start.Render(x + w - 30.f - 150.f, y + h - 64.f, 150.f, 34.f);
                cancel.Render(x + w - 30.f - 150.f - 12.f - 120.f, y + h - 64.f, 120.f, 34.f);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Click(int x, int y) override
            {
                if (start.Hit(x, y)) Finish(true);
                else if (cancel.Hit(x, y)) Finish(false);
                else if (checking) check.Toggle(x, y);
            }

            void Key(int key) override
            {
                if (key == 27) Finish(false);
                else if (key == 13 || key == 271) Finish(true);
            }
        };

        void ShowRun(const std::string &title, const std::string &lead, const std::string &bold, const std::string &note,
                     const std::string &check, std::function<void(bool, bool)> done)
        {
            RunWindow *run = new RunWindow();
            run->title = title;
            run->lead = lead;
            run->bold = bold;
            run->note = note;
            run->checking = !check.empty();
            run->check.name = "check";
            run->check.label = check;
            run->start.name = "start run";
            run->start.label = "START RUN";
            run->cancel.name = "cancel";
            run->cancel.label = "CANCEL";
            run->done = done;
            Open(run);
        }

        // ---- A prompt: a title, a line of text, a field, OK and CANCEL (and PASTE, if asked for)

        struct Prompt : Window
        {
            std::string title, text;
            TextEdit field;
            Button cancel, ok, paste;
            bool pasting = false;
            std::function<void(const std::string &)> done;

            std::string Name() const override { return "prompt \"" + title + "\""; }
            TextEdit *Focus() override { return &field; }

            void Render() override
            {
                // (The window as wide as its line; a long name's goes on under it.)
                const float w = Style::DialogWidth(520.f, title, std::min(740.f, (float)freetype::easy_measureWidth(10, text)));
                const std::vector<std::string> lines = Style::Wrap(10, text, w - 60.f, 6);
                const float more = Style::LinePitch(10) * (float)(std::max<size_t>(1, lines.size()) - 1), h = 200.f + more;
                const float x = std::floor((1280.f - w) / 2.f), y = 230.f;
                Style::Dialog(x, y, w, h, title);
                CSurface::GL_SetColor(GL_Color(0.88f, 0.9f, 0.92f, 1.f));
                Style::PrintLines(10, x + 30.f, y + 30.f, lines);
                field.Render(x + 30.f, y + 52.f + more, w - 60.f, 34.f, true);
                if (pasting) paste.Render(x + 30.f, y + h - 64.f, 120.f, 34.f);
                cancel.Render(x + w - 30.f - 130.f - 12.f - 120.f, y + h - 64.f, 120.f, 34.f);
                ok.Render(x + w - 30.f - 130.f, y + h - 64.f, 130.f, 34.f);
                CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            }

            void Finish(bool accepted)
            {
                std::string value = field.Get();
                Log("Windows: %s: %s", Name().c_str(), accepted ? ("\"" + value + "\"").c_str() : "cancelled");
                Close();
                if (accepted && done) done(value);
            }

            void Click(int x, int y) override
            {
                if (ok.Hit(x, y)) Finish(true);
                else if (cancel.Hit(x, y)) Finish(false);
                else if (pasting && paste.Hit(x, y))
                {
                    // (In place of what the field holds: a code is pasted whole.)
                    field.Set("");
                    field.Paste(ReadClipboard());
                }
            }

            void Key(int key) override
            {
                if (key == 27) Finish(false);
                else if (key == 13 || key == 271) Finish(true);
            }
        };

        void ShowPrompt(const std::string &title, const std::string &text, const std::string &value, size_t max,
                        std::function<void(const std::string &)> done, bool paste)
        {
            Prompt *prompt = new Prompt();
            prompt->title = title;
            prompt->text = text;
            prompt->field.name = "field";
            prompt->field.max = max;
            prompt->field.Set(value);
            prompt->cancel.name = "cancel";
            prompt->cancel.label = "CANCEL";
            prompt->ok.name = "ok";
            prompt->ok.label = "OK";
            prompt->paste.name = "paste";
            prompt->paste.label = "PASTE";
            prompt->pasting = paste;
            prompt->done = done;
            Open(prompt);
        }

    }
}
