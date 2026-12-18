#include "Global.h"
#include "Rewind.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

// FTL's own look for what Rewind draws: FTL's button colours and letters, its button
// frame, window outline and title tab, fields and check boxes. The frames are the game's own images and primitives,
// from its resources at run time; the rest is drawn to match them, at any size.
namespace Rewind
{
    namespace Style
    {
        static GL_Color Rgb(int r, int g, int b, float a = 1.f)
        {
            return GL_Color(r / 255.f, g / 255.f, b / 255.f, a);
        }

        // TextButton's colours in FTL 1.6 (TextButton::InitColors): off, on, under the mouse; the letters.
        GL_Color ButtonBody(Look look)
        {
            switch (look)
            {
            case Look::Hover: return Rgb(255, 230, 94);
            case Look::Off: return Rgb(164, 171, 160);
            case Look::Pressed: return Rgb(196, 204, 190);
            default: return Rgb(235, 245, 229);
            }
        }

        GL_Color ButtonText() { return Rgb(25, 49, 51); }

        GL_Color FrameLine() { return Rgb(53, 75, 89); }   // the dark line in FTL's button frames

        GL_Color Mix(const GL_Color &a, const GL_Color &b, float t)
        {
            t = std::max(0.f, std::min(1.f, t));
            return GL_Color(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
        }

        void CutRect(float x, float y, float w, float h, float cut, const GL_Color &color)
        {
            int c = (int)cut;
            if (c <= 0 || w <= 2.f * c || h <= 2.f * c)
            {
                CSurface::GL_DrawRect(x, y, w, h, color);
                return;
            }
            CSurface::GL_DrawRect(x + c, y, w - 2.f * c, h, color);
            for (int i = 0; i < c; ++i)
            {
                float inset = (float)(c - i);   // the column i pixels in from the edge is that much shorter at each end
                CSurface::GL_DrawRect(x + i, y + inset, 1.f, h - 2.f * inset, color);
                CSurface::GL_DrawRect(x + w - 1.f - i, y + inset, 1.f, h - 2.f * inset, color);
            }
        }

        void Blend(float x, float y, float w, float h, const GL_Color &left, const GL_Color &right, float cut)
        {
            int c = std::max(0, (int)cut);
            float sx = 0.f;
            while (sx < w)
            {
                // Pixel columns where the corners are cut, broader strips between them.
                bool edge = sx < c || sx >= w - c;
                float strip = edge ? 1.f : std::min(4.f, std::max(1.f, w - c - sx));
                float fromEdge = std::min(sx, w - 1.f - sx);
                float inset = edge ? (float)c - fromEdge : 0.f;
                GL_Color color = Mix(left, right, (sx + strip / 2.f) / w);
                if (h - 2.f * inset > 0.f) CSurface::GL_DrawRect(x + sx, y + inset, strip, h - 2.f * inset, color);
                sx += strip;
            }
        }

        float LineHeight(int font)
        {
            return freetype::easy_measurePrintLines(font, 0.f, 0.f, 9999, "A").y;
        }

        void Button(float x, float y, float w, float h, const std::string &label, int font, Look look)
        {
            // Outside in: the glow (three fading rings), the light border (3 px), the dark line (2 px), the body. Held
            // down: no glow, a darker body, the letters a pixel lower.
            const bool pressed = look == Look::Pressed;
            const GL_Color glow = Rgb(121, 242, 253);
            for (int i = 3; i >= 1 && !pressed; --i)
            {
                CutRect(x - i, y - i, w + 2.f * i, h + 2.f * i, 4.f + i, GL_Color(glow.r, glow.g, glow.b, 0.07f * (4 - i)));
            }
            CutRect(x, y, w, h, 4.f, ButtonBody(Look::Idle));
            CutRect(x + 3.f, y + 3.f, w - 6.f, h - 6.f, 3.f, FrameLine());
            float inset = pressed ? 6.f : 5.f;
            CutRect(x + inset, y + inset, w - 2.f * inset, h - 2.f * inset, 2.f, ButtonBody(look));
            if (label.empty()) return;
            GL_Color text = ButtonText();
            if (look == Look::Off) text.a = 0.55f;
            CSurface::GL_SetColor(text);
            // FTL's line of a font has room for letters below the line: font 12's capitals sit lower than its middle.
            float lower = (font == 12 ? 3.f : 1.f) + (pressed ? 1.f : 0.f);
            freetype::easy_printCenter(font, x + w / 2.f, y + std::floor((h - LineHeight(font)) / 2.f) + lower, label);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
        }

        void CloseButton(float x, float y, Look look)
        {
            Button(x, y, CLOSE_SIZE, CLOSE_SIZE, "", 12, look);
            // The X in the buttons' dark letter colour: two strokes of 2 px, 8 px high, in steps of a pixel.
            const int size = 8;
            const float cx = x + (CLOSE_SIZE - (float)size) / 2.f, cy = y + (CLOSE_SIZE - (float)size) / 2.f + (look == Look::Pressed ? 1.f : 0.f);
            for (int i = 0; i < size; ++i)
            {
                CSurface::GL_DrawRect(cx + (float)i - 0.5f, cy + (float)i, 2.f, 1.f, ButtonText());
                CSurface::GL_DrawRect(cx + (float)(size - 1 - i) - 0.5f, cy + (float)i, 2.f, 1.f, ButtonText());
            }
        }

        float Label(float x, float y, float h, const std::string &text, int font, const GL_Color &color)
        {
            float w = (float)freetype::easy_measureWidth(font, text) + 12.f;
            CSurface::GL_DrawRect(x, y, w, h, GL_Color(0.f, 0.f, 0.f, 0.65f));
            CSurface::GL_SetColor(color);
            freetype::easy_print(font, x + 6.f, y + std::floor((h - LineHeight(font)) / 2.f) + (font == 12 ? 3.f : 1.f), text);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            return w;
        }

        void WindowOutline(int x, int y, int w, int h)
        {
            // FTL builds a frame's primitives for its place and size: one for each.
            static std::map<std::tuple<int, int, int, int>, WindowFrame *> frames;
            WindowFrame *&frame = frames[std::make_tuple(x, y, w, h)];
            if (!frame) frame = new WindowFrame(x, y, w, h);
            frame->DrawOutline();
        }

        // The tab's image, its title on it, tinted (white: as FTL draws it); returns its width. `corner`: with the
        // window's top left corner below it (the first tab's), else cut at the frame's top line.
        static float DrawTab(float frameX, float frameY, const std::string &title, const GL_Color &tint, bool corner = true)
        {
            GL_Texture *texture = G_->GetResources()->GetImageId("box_options_configure_tab.png");
            float textWidth = (float)freetype::easy_measureWidth(63, title);
            float middle = std::max(1.f, textWidth - 16.f);
            if (texture && texture->width_ > 0)
            {
                // As FTL's controls screen: the tab's image 7 px left of the frame and 42 px above it, its left 39 px
                // and right 51 px kept, the pixel column between them stretched under the title.
                const float iw = (float)texture->width_, ih = (float)texture->height_;
                float x = frameX - 7.f, y = frameY - 42.f, h = corner ? ih : std::min(ih, 44.f), v = h / ih;
                CSurface::GL_BlitImagePartial(texture, x, y, 39.f, h, 0.f, 39.f / iw, 0.f, v, 1.f, tint, false);
                CSurface::GL_BlitImagePartial(texture, x + 39.f, y, middle, h, 39.f / iw, 40.f / iw, 0.f, v, 1.f, tint, false);
                CSurface::GL_BlitImagePartial(texture, x + 39.f + middle, y, 51.f, h, 40.f / iw, 1.f, 0.f, v, 1.f, tint, false);
            }
            CSurface::GL_SetColor(ButtonText());
            freetype::easy_print(63, frameX + 24.f, frameY - 31.f, title);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            return 39.f + middle + 51.f;
        }

        void TitleTab(float frameX, float frameY, const std::string &title) { DrawTab(frameX, frameY, title, GL_Color(1.f, 1.f, 1.f, 1.f)); }

        bool TopFrame(float x, float y, float w, const GL_Color &tint)
        {
            GL_Texture *texture = G_->GetResources()->GetImageId("statusUI/top_store_base.png");
            if (!texture || texture->width_ <= 0) return false;
            // The image is even along its length between its corners (x 12 to 89): 20 px kept at each end, the middle
            // stretched (or squeezed) to the width.
            const float iw = (float)texture->width_, ih = (float)texture->height_, cap = 20.f;
            float middle = std::max(0.f, w - 2.f * cap);
            CSurface::GL_BlitImagePartial(texture, x, y, cap, ih, 0.f, cap / iw, 0.f, 1.f, 1.f, tint, false);
            CSurface::GL_BlitImagePartial(texture, x + cap, y, middle, ih, cap / iw, (iw - cap) / iw, 0.f, 1.f, 1.f, tint, false);
            CSurface::GL_BlitImagePartial(texture, x + cap + middle, y, cap, ih, (iw - cap) / iw, 1.f, 0.f, 1.f, 1.f, tint, false);
            return true;
        }

        Box Tab(float x, float frameY, const std::string &title, bool first, bool open, bool hover, float &next)
        {
            float shade = open ? 1.f : hover ? 0.8f : 0.6f;
            float w = DrawTab(x, frameY, title, GL_Color(shade, shade, shade, 1.f), first);
            next = x + w - 20.f;   // (the next one's left edge against this one's slanted right)
            return Box(x - 7.f, frameY - 42.f, w - 20.f, 40.f);
        }

        void Dialog(float x, float y, float w, float h, const std::string &title, bool dim)
        {
            if (dim) CSurface::GL_DrawRect(0.f, 0.f, 1280.f, 720.f, GL_Color(0.f, 0.f, 0.f, 0.55f));
            // FTL's dark window, a little lighter on the left.
            Blend(x + 2.f, y + 2.f, w - 4.f, h - 4.f, Rgb(24, 32, 44), Rgb(12, 18, 28), 9.f);
            WindowOutline((int)x, (int)y, (int)w, (int)h);
            if (!title.empty()) TitleTab(x, y, title);
        }

        static const size_t LONGEST = 400;   // bytes of a line (no line of Rewind's takes more)
        static const char *const CUT = "...";

        // How far a text fits a width with `after` behind it, from `from` up to `to`: in whole UTF-8 characters, found by
        // halving, LONGEST bytes at most.
        static size_t Fits(int font, const std::string &text, size_t from, size_t to, float width, const char *after)
        {
            std::vector<size_t> ends;   // where each character ends
            for (size_t i = from + 1; i <= std::min(to, from + LONGEST); ++i)
            {
                if (i == text.size() || ((unsigned char)text[i] & 0xC0) != 0x80) ends.push_back(i);
            }
            int fits = -1, high = (int)ends.size() - 1;   // (the last end known to fit, -1: none; the highest left)
            while (fits < high)
            {
                const int mid = (fits + high + 1) / 2;
                if ((float)freetype::easy_measureWidth(font, text.substr(from, ends[mid] - from) + after) <= width) fits = mid;
                else high = mid - 1;
            }
            return fits < 0 ? from : ends[fits];
        }

        std::string Fit(int font, const std::string &text, float width)
        {
            if (width <= 0.f) return std::string();
            if (text.size() <= LONGEST && (float)freetype::easy_measureWidth(font, text) <= width) return text;
            return text.substr(0, Fits(font, text, 0, text.size(), width, CUT)) + CUT;
        }

        std::vector<std::string> Wrap(int font, const std::string &text, float width, size_t most, bool *cut)
        {
            std::vector<std::string> lines;
            if (cut) *cut = false;
            size_t end = text.size();   // (without the line breaks and spaces at its end)
            while (end > 0 && (text[end - 1] == ' ' || text[end - 1] == '\n' || text[end - 1] == '\r')) --end;
            size_t at = 0;
            while (at < end && lines.size() < most)
            {
                size_t stop = std::min(end, text.find('\n', at)), next = stop + 1;
                if (stop > at && text[stop - 1] == '\r') --stop;
                size_t to = Fits(font, text, at, stop, width, "");
                if (to < stop)
                {
                    const size_t space = text.rfind(' ', to);
                    if (space != std::string::npos && space > at) next = (to = space) + 1;
                    else
                    {
                        // (A word longer than the line: inside it. At least one character, or it would never end.)
                        for (to += to == at ? 1 : 0; to < stop && ((unsigned char)text[to] & 0xC0) == 0x80;) ++to;
                        next = to;
                    }
                }
                if (lines.size() + 1 == most && next < end)
                {
                    lines.push_back(text.substr(at, Fits(font, text, at, stop, width, CUT) - at) + CUT);
                    if (cut) *cut = true;
                    break;
                }
                lines.push_back(text.substr(at, to - at));
                at = next;
            }
            return lines;
        }

        float LinePitch(int font)
        {
            static std::map<int, float> pitches;
            auto at = pitches.find(font);
            if (at != pitches.end()) return at->second;
            const float two = freetype::easy_measurePrintLines(font, 0.f, 0.f, 9999, "A\nA").y;
            return pitches[font] = std::max(1.f, two - LineHeight(font));
        }

        void PrintLines(int font, float x, float y, const std::vector<std::string> &lines)
        {
            const float pitch = LinePitch(font);
            for (size_t i = 0; i < lines.size(); ++i) freetype::easy_print(font, x, y + pitch * (float)i, lines[i]);
        }

        float DialogWidth(float least, const std::string &title, float content)
        {
            // (The tab ends at frameX - 7 + 39 + (text - 16) + 51: DrawTab. 24 px of the frame's top line stay right
            // of it.)
            float tab = title.empty() ? 0.f : (float)freetype::easy_measureWidth(63, title) + 67.f + 24.f;
            return std::ceil(std::max(least, std::max(content + 60.f, tab)));
        }

        float SectionLabel(float x, float y, const std::string &title)
        {
            const float h = 20.f;
            float w = (float)freetype::easy_measureWidth(62, title) + 16.f;
            GL_Color light = ButtonBody(Look::Idle);
            CSurface::GL_DrawRect(x, y, w, h, light);
            CSurface::GL_DrawTriangle(Point((int)(x + w), (int)y), Point((int)(x + w + h), (int)(y + h)), Point((int)(x + w), (int)(y + h)), light);
            CSurface::GL_SetColor(ButtonText());
            freetype::easy_print(62, x + 8.f, y + std::floor((h - LineHeight(62)) / 2.f) + 1.f, title);
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            return h;
        }

        void CheckBox(float x, float y, bool on, bool hover, bool usable)
        {
            const float s = CHECK_SIZE;
            CutRect(x, y, s, s, 2.f, ButtonBody(!usable ? Look::Off : hover ? Look::Hover : Look::Idle));
            CutRect(x + 3.f, y + 3.f, s - 6.f, s - 6.f, 1.f, Rgb(8, 10, 14));
            if (on) CutRect(x + 6.f, y + 6.f, s - 12.f, s - 12.f, 0.f, ButtonBody(usable ? Look::Idle : Look::Off));
        }

        void Field(float x, float y, float w, float h, bool focus)
        {
            CutRect(x, y, w, h, 3.f, ButtonBody(focus ? Look::Hover : Look::Idle));
            CutRect(x + 2.f, y + 2.f, w - 4.f, h - 4.f, 2.f, Rgb(8, 10, 14));
        }

        void TextField(float x, float y, float w, float h, const std::string &text, int caret, bool focus)
        {
            const int font = 12;
            Field(x, y, w, h, focus);
            // Font 12's capitals sit in the middle of its line 3 px lower than the line's middle (as on the buttons).
            float ty = y + std::floor((h - LineHeight(font)) / 2.f) + 3.f;
            // A text longer than the field shows the part around the caret.
            const float room = w - 20.f;
            int at = std::max(0, std::min(caret, (int)text.size()));
            size_t from = 0;
            while (from < (size_t)at && (float)freetype::easy_measureWidth(font, text.substr(from, (size_t)at - from)) > room) ++from;
            std::string visible = text.substr(from);
            while (!visible.empty() && (float)freetype::easy_measureWidth(font, visible) > room) visible.pop_back();
            CSurface::GL_SetColor(GL_Color(1.f, 1.f, 1.f, 1.f));
            freetype::easy_print(font, x + 10.f, ty, visible);
            if (focus && std::fmod(RealMs(), 1000.0) < 600.0)
            {
                float cx = x + 10.f + (float)freetype::easy_measureWidth(font, text.substr(from, (size_t)at - from)) + 1.f;
                CSurface::GL_DrawRect(cx, y + 6.f, 1.f, h - 12.f, GL_Color(1.f, 1.f, 1.f, 1.f));
            }
        }
    }
}
