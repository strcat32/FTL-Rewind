#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// The watching player's own pointer, a small dot (FTL's cursor is the recorded mouse), as the system's cursor. Drawn
// with the game's frames, it moved only as often as they came: a few times a second while a seek runs, and in jerks
// where many ticks go into each frame. The system (Windows, X, for the web player the browser) moves its own cursor
// however long the game takes for a frame.
//
// FTL has the system's cursor hidden over its window; Rewind shows it for as long as the dot is the watching player's
// (Player::RenderPointer), then leaves it to FTL again. Where it can't be had, the dot is drawn as before (rewind.cfg
// "viewer_pointer drawn": always).
namespace Rewind
{
    namespace Cursor
    {
        static Keep g_now = {false, 0, 0, 0, 0};
        static bool g_failed = false;

        Keep Kept() { return g_now; }
        void PutBack(const Keep &keep) { g_now = keep; }

#ifdef REWIND_WEB
        // The page has the picture (the canvas's cursor): it is told when.
        static const bool EVERY_FRAME = false;
        static uintptr_t Window() { return Web::ShowsPointer() ? 1 : 0; }
        static uintptr_t MakeDot(uintptr_t, int) { return 1; }
        static bool Show(uintptr_t, uintptr_t cursor)
        {
            Web::TellPointer(cursor != 0);
            return true;
        }
        static bool Hide(uintptr_t window) { return Show(window, 0); }
#else
        // The dot's picture, `size` pixels square: how much of a pixel lies within `radius` of the middle, its edge smooth.
        static int Size(int radius) { return 2 * radius + 3; }
        static float Within(int x, int y, int size, float radius)
        {
            const float dx = (float)(x - size / 2), dy = (float)(y - size / 2);
            return std::max(0.f, std::min(1.f, radius + 0.5f - std::sqrt(dx * dx + dy * dy)));
        }
        static float White(int radius) { return (float)radius * 0.6f; }   // (the drawn dot's: white to 3, black to 5)

#ifdef _WIN32
        // FTL's window has a thread of its own (its platform layer's), which goes on while the game's is busy. Its
        // procedure hides the system's cursor again at each move of the mouse over the window (WM_SETCURSOR), so
        // Rewind's stands before it (as the window is, wide or ANSI: typed letters reach FTL's as they did). What that
        // thread needs is kept with the window: the procedure before, and the cursor to show (none: FTL's way). Rewind's
        // own variables go back to an earlier state with a keyframe.
        static const bool EVERY_FRAME = false;
        static const wchar_t *const BEFORE = L"FTLRewindProcedure";
        static const wchar_t *const SHOWN = L"FTLRewindCursor";

        static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
        {
            const WNDPROC before = (WNDPROC)GetPropW(window, BEFORE);
            if (message == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT)
            {
                if (HCURSOR cursor = (HCURSOR)GetPropW(window, SHOWN))
                {
                    // (Windows counts these calls, and shows the cursor from 0 up; FTL's way back is -1.)
                    int count = ShowCursor(TRUE);
                    for (int i = 0; i < 100 && count < 0; ++i) count = ShowCursor(TRUE);
                    for (int i = 0; i < 100 && count > 0; ++i) count = ShowCursor(FALSE);
                    SetCursor(cursor);
                    return TRUE;
                }
            }
            if (message == WM_NCDESTROY)
            {
                RemovePropW(window, SHOWN);
                RemovePropW(window, BEFORE);
            }
            if (!IsWindowUnicode(window))
                return before ? CallWindowProcA(before, window, message, wParam, lParam) : DefWindowProcA(window, message, wParam, lParam);
            return before ? CallWindowProcW(before, window, message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
        }

        // The window drawn to.
        static uintptr_t Window()
        {
            HDC drawn = wglGetCurrentDC();
            return (uintptr_t)(drawn ? WindowFromDC(drawn) : NULL);
        }

        static uintptr_t MakeDot(uintptr_t, int radius)
        {
            const int size = Size(radius);
            BITMAPV5HEADER header = {};
            header.bV5Size = sizeof(header);
            header.bV5Width = size;
            header.bV5Height = -size;   // (rows from the top)
            header.bV5Planes = 1;
            header.bV5BitCount = 32;
            header.bV5Compression = BI_BITFIELDS;
            header.bV5RedMask = 0x00FF0000;
            header.bV5GreenMask = 0x0000FF00;
            header.bV5BlueMask = 0x000000FF;
            header.bV5AlphaMask = 0xFF000000;
            void *bits = nullptr;
            HDC screen = GetDC(NULL);
            HBITMAP color = CreateDIBSection(screen, (const BITMAPINFO *)&header, DIB_RGB_COLORS, &bits, NULL, 0);
            ReleaseDC(NULL, screen);
            if (!color || !bits) return 0;
            // (The mask, for a screen without transparency in cursors: 1 where nothing shows. Its rows are whole words.)
            const int row = (size + 15) / 16 * 2;
            std::vector<uint8_t> mask((size_t)(row * size), 0xFF);
            for (int y = 0; y < size; ++y)
            {
                for (int x = 0; x < size; ++x)
                {
                    const float white = Within(x, y, size, White(radius));
                    const float all = white + 0.8f * Within(x, y, size, (float)radius) * (1.f - white);
                    const uint32_t shade = all > 0.f ? (uint32_t)(255.f * white / all + 0.5f) : 0;
                    ((uint32_t *)bits)[y * size + x] = (uint32_t)(255.f * all + 0.5f) << 24 | shade << 16 | shade << 8 | shade;
                    if (all > 0.5f) mask[(size_t)(y * row + x / 8)] &= (uint8_t)~(0x80 >> (x % 8));
                }
            }
            GdiFlush();
            HBITMAP opaque = CreateBitmap(size, size, 1, 1, mask.data());
            ICONINFO icon = {FALSE, (DWORD)(size / 2), (DWORD)(size / 2), opaque, color};
            HCURSOR cursor = opaque ? (HCURSOR)CreateIconIndirect(&icon) : NULL;
            if (opaque) DeleteObject(opaque);
            DeleteObject(color);
            return (uintptr_t)cursor;
        }

        // The cursor to show over the window (0: FTL's way again), at once if the mouse rests there: the window asks for
        // its cursor only when the mouse moves.
        static bool Show(uintptr_t at, uintptr_t cursor)
        {
            HWND window = (HWND)at;
            if (cursor && !GetPropW(window, BEFORE))
            {
                const bool wide = IsWindowUnicode(window) != FALSE;
                const LONG_PTR before = wide ? GetWindowLongPtrW(window, GWLP_WNDPROC) : GetWindowLongPtrA(window, GWLP_WNDPROC);
                if (!before || !SetPropW(window, BEFORE, (HANDLE)before)) return false;
                if (wide) SetWindowLongPtrW(window, GWLP_WNDPROC, (LONG_PTR)&Procedure);
                else SetWindowLongPtrA(window, GWLP_WNDPROC, (LONG_PTR)&Procedure);
            }
            if (!cursor) RemovePropW(window, SHOWN);
            else if (!SetPropW(window, SHOWN, (HANDLE)cursor)) return false;
            POINT mouse;
            RECT inside;
            if (GetCursorPos(&mouse) && WindowFromPoint(mouse) == window && ScreenToClient(window, &mouse) &&
                GetClientRect(window, &inside) && PtInRect(&inside, mouse))
                PostMessageW(window, WM_SETCURSOR, (WPARAM)window, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
            return true;
        }
        static bool Hide(uintptr_t window) { return Show(window, 0); }
#else
        // Xlib's functions, from the library the game has loaded, and its colours as it lays them out. The cursor is one
        // of X's own, in two colours. FTL defines its cursor again where its window changes (full screen, the focus): the
        // dot's is defined at every frame.
        static const bool EVERY_FRAME = true;
        struct Shade
        {
            unsigned long pixel;
            unsigned short red, green, blue;
            char flags, pad;
        };
        struct Xlib
        {
            unsigned long (*bitmap)(void *, unsigned long, const char *, unsigned int, unsigned int);
            unsigned long (*cursor)(void *, unsigned long, unsigned long, Shade *, Shade *, unsigned int, unsigned int);
            int (*freePixmap)(void *, unsigned long);
            int (*define)(void *, unsigned long, unsigned long);
            bool there;
        };

        static const Xlib &Calls()
        {
            static Xlib x = {};
            if (x.there) return x;
            x.bitmap = reinterpret_cast<decltype(x.bitmap)>(dlsym(RTLD_DEFAULT, "XCreateBitmapFromData"));
            x.cursor = reinterpret_cast<decltype(x.cursor)>(dlsym(RTLD_DEFAULT, "XCreatePixmapCursor"));
            x.freePixmap = reinterpret_cast<decltype(x.freePixmap)>(dlsym(RTLD_DEFAULT, "XFreePixmap"));
            x.define = reinterpret_cast<decltype(x.define)>(dlsym(RTLD_DEFAULT, "XDefineCursor"));
            x.there = x.bitmap && x.cursor && x.freePixmap && x.define;
            return x;
        }

        static uintptr_t Window() { return Calls().there && linux_x11_display() ? (uintptr_t)linux_x11_window() : 0; }

        // A cursor of `size` pixels square: white where `inner` says, black elsewhere where `outer` does.
        static uintptr_t Make(uintptr_t window, int size, float inner, float outer)
        {
            const Xlib &x = Calls();
            void *display = linux_x11_display();
            const int row = (size + 7) / 8;
            std::vector<char> white((size_t)(row * size), 0), shown((size_t)(row * size), 0);
            for (int y = 0; y < size; ++y)
            {
                for (int at = 0; at < size; ++at)
                {
                    const size_t byte = (size_t)(y * row + at / 8);
                    if (Within(at, y, size, inner) >= 0.5f) white[byte] |= (char)(1 << (at % 8));
                    if (Within(at, y, size, outer) >= 0.5f) shown[byte] |= (char)(1 << (at % 8));
                }
            }
            unsigned long picture = x.bitmap(display, window, white.data(), (unsigned int)size, (unsigned int)size);
            unsigned long mask = x.bitmap(display, window, shown.data(), (unsigned int)size, (unsigned int)size);
            Shade light = {0, 0xFFFF, 0xFFFF, 0xFFFF, 0, 0}, dark = {0, 0, 0, 0, 0, 0};
            unsigned long cursor = picture && mask ? x.cursor(display, picture, mask, &light, &dark, (unsigned int)(size / 2), (unsigned int)(size / 2)) : 0;
            if (picture) x.freePixmap(display, picture);
            if (mask) x.freePixmap(display, mask);
            return cursor;
        }

        static uintptr_t MakeDot(uintptr_t window, int radius) { return Make(window, Size(radius), White(radius), (float)radius); }

        static bool Show(uintptr_t window, uintptr_t cursor)
        {
            Calls().define(linux_x11_display(), window, cursor);
            return true;
        }

        // (An empty one, as FTL has it over its window.)
        static bool Hide(uintptr_t window)
        {
            if (!g_now.none) g_now.none = Make(window, 8, -1.f, -1.f);
            return Show(window, g_now.none);
        }
#endif
#endif

        bool Follow(bool dot)
        {
            static int wanted = -1;
            if (wanted < 0) wanted = Config("viewer_pointer") == "drawn" ? 0 : 1;
            if (!wanted || g_failed || (!dot && !g_now.shown)) return false;
            const uintptr_t window = Window();
            if (!window) return false;
            if (!dot)
            {
                if (window == g_now.window) Hide(window);   // (FTL's window made anew: the new one is FTL's way)
                g_now.shown = false;
                return false;
            }
            // (As large as the drawn one: 5 of the game's 1280x720 pixels, in the window's.)
            const float game = G_->GetCApp()->mouseModifier_x;
            const int radius = std::max(4, std::min(40, (int)std::lround(5.f / (game > 0.f ? game : 1.f))));
            if (!g_now.dot || radius != g_now.radius)
            {
                g_now.dot = MakeDot(window, radius);
                g_now.radius = radius;
                g_now.shown = false;
                g_failed = !g_now.dot;
                Log("Cursor: the watching player's pointer is %s (%d pixels from its middle to its edge)",
                    g_failed ? "drawn, the system made no cursor of it" : "the system's cursor", radius);
                if (g_failed) return false;
            }
            if (!g_now.shown || window != g_now.window || EVERY_FRAME)
            {
                if (!Show(window, g_now.dot)) return false;
                g_now.window = window;
                g_now.shown = true;
            }
            return true;
        }
    }
}
