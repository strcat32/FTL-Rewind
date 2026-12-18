#include "ReportPage.h"

#include <cstring>

// A run's report: the page's template and the community's numbers a run is compared with, and what fills the template
// in. Both come from the demo site's build: the template (its scripts/report.ts) of the same code that draws the site's
// pages, so that a report shows a run as its page there does, and needs no site for it; the numbers (its
// scripts/community.ts) of the runs the community published, as a file of means.
namespace Rewind
{
    namespace ReportPage
    {
        namespace
        {
            // The template, part by part: its text, and the three places the game fills in.
            enum Place { TEXT, TITLE, RUN, DEMO };
            struct Piece
            {
                Place place;
                const char *text;
            };
            const Piece PAGE[] = {
#define REWIND_REPORT_TEXT(text) {TEXT, text},
#define REWIND_REPORT_TITLE() {TITLE, nullptr},
#define REWIND_REPORT_RUN() {RUN, nullptr},
#define REWIND_REPORT_DEMO() {DEMO, nullptr},
#include "RewindReportPage.inc"
#undef REWIND_REPORT_TEXT
#undef REWIND_REPORT_TITLE
#undef REWIND_REPORT_RUN
#undef REWIND_REPORT_DEMO
            };

            // The community's numbers: a file of means, as text.
            const char *const COMMUNITY =
#define REWIND_REPORT_COMMUNITY(text) text
#define REWIND_REPORT_UNITS(...)
#include "RewindReportMeans.inc"
#undef REWIND_REPORT_COMMUNITY
#undef REWIND_REPORT_UNITS
                ;

            // A medium scrap reward on average in sector 1 to 8, on Easy, Normal and Hard: the middle of its range
            // (the demo site's src/rewards.ts has the tables and their source).
            const double UNITS[][8] = {
#define REWIND_REPORT_COMMUNITY(text)
#define REWIND_REPORT_UNITS(...) {__VA_ARGS__},
#include "RewindReportMeans.inc"
#undef REWIND_REPORT_COMMUNITY
#undef REWIND_REPORT_UNITS
            };

            // How many bytes the UTF-8 character at `p` has (0: it isn't one), of `left` bytes there.
            size_t Character(const unsigned char *p, size_t left)
            {
                const unsigned char c = p[0];
                if (c < 0x80) return 1;
                const size_t n = c >= 0xC2 && c <= 0xDF ? 2 : c >= 0xE0 && c <= 0xEF ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
                if (n == 0 || left < n) return 0;
                for (size_t i = 1; i < n; ++i)
                {
                    if ((p[i] & 0xC0) != 0x80) return 0;
                }
                // (No longer forms, no surrogates, nothing past U+10FFFF.)
                if ((c == 0xE0 && p[1] < 0xA0) || (c == 0xED && p[1] > 0x9F) || (c == 0xF0 && p[1] < 0x90) || (c == 0xF4 && p[1] > 0x8F)) return 0;
                return n;
            }

            const char *const REPLACEMENT = "\xEF\xBF\xBD";

            // A text in a page's title: no tag begins in it, and no control character is left.
            std::string InTitle(const std::string &text)
            {
                std::string out;
                const unsigned char *p = (const unsigned char *)text.data();
                for (size_t at = 0; at < text.size();)
                {
                    const size_t n = Character(p + at, text.size() - at);
                    if (n == 0) out += REPLACEMENT;
                    else if (p[at] == '&') out += "&amp;";
                    else if (p[at] == '<') out += "&lt;";
                    else if (p[at] == '>') out += "&gt;";
                    else if (p[at] >= 0x20 && p[at] != 0x7F) out.append(text, at, n);
                    at += n == 0 ? 1 : n;
                }
                return out;
            }

            // (The template's lines end with a line feed, whatever the compiler made of the source's line ends: the
            // page's policy goes by the hashes of its style and script.)
            void Add(std::string &out, const char *text)
            {
                for (const char *from = text;;)
                {
                    const char *cr = std::strchr(from, '\r');
                    if (!cr)
                    {
                        out += from;
                        return;
                    }
                    out.append(from, (size_t)(cr - from));
                    from = cr + 1;
                }
            }
        }

        std::string Fill(const std::string &title, const std::string &run, const std::string &demo)
        {
            std::string out;
            size_t size = run.size() + demo.size() + title.size() + 64;
            for (const Piece &piece : PAGE) size += piece.text ? std::strlen(piece.text) : 0;
            out.reserve(size);
            for (const Piece &piece : PAGE)
            {
                if (piece.place == TEXT) Add(out, piece.text);
                else if (piece.place == TITLE) out += InTitle(title);
                else if (piece.place == RUN) out += run;
                else out += demo;
            }
            return out;
        }

        // (Its lines end with a line feed, whatever the compiler made of the source's line ends: a file the game wrote
        // is known by the hash of its text.)
        std::string Community()
        {
            std::string out;
            Add(out, COMMUNITY);
            return out;
        }

        double MediumReward(int difficulty, int sector)
        {
            const int difficulties = (int)(sizeof(UNITS) / sizeof(UNITS[0]));
            return difficulty >= 0 && difficulty < difficulties && sector >= 1 && sector <= 8 ? UNITS[difficulty][sector - 1] : 0.0;
        }

        std::string Text(const std::string &text)
        {
            static const char HEX[] = "0123456789abcdef";
            std::string out = "\"";
            const unsigned char *p = (const unsigned char *)text.data();
            for (size_t at = 0; at < text.size();)
            {
                const unsigned char c = p[at];
                const size_t n = Character(p + at, text.size() - at);
                if (n == 0) out += REPLACEMENT;
                else if (c == '"') out += "\\\"";
                else if (c == '\\') out += "\\\\";
                else if (c < 0x20 || c == 0x7F || c == '<' || c == '>' || c == '&')
                {
                    out += "\\u00";
                    out += HEX[c >> 4];
                    out += HEX[c & 15];
                }
                else out.append(text, at, n);
                at += n == 0 ? 1 : n;
            }
            return out + "\"";
        }

        std::string Json(const std::string &json)
        {
            std::string out;
            out.reserve(json.size());
            for (char c : json)
            {
                if (c == '<') out += "\\u003c";
                else if (c != '\r' && c != '\n') out += c;
            }
            return out;
        }

        std::string Base64(const std::string &bytes)
        {
            static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string out;
            out.reserve((bytes.size() + 2) / 3 * 4);
            const unsigned char *p = (const unsigned char *)bytes.data();
            size_t at = 0;
            for (; at + 3 <= bytes.size(); at += 3)
            {
                const unsigned v = (unsigned)p[at] << 16 | (unsigned)p[at + 1] << 8 | p[at + 2];
                out += LETTERS[v >> 18];
                out += LETTERS[(v >> 12) & 63];
                out += LETTERS[(v >> 6) & 63];
                out += LETTERS[v & 63];
            }
            if (at < bytes.size())
            {
                const bool two = bytes.size() - at == 2;
                const unsigned v = (unsigned)p[at] << 16 | (two ? (unsigned)p[at + 1] << 8 : 0u);
                out += LETTERS[v >> 18];
                out += LETTERS[(v >> 12) & 63];
                out += two ? LETTERS[(v >> 6) & 63] : '=';
                out += '=';
            }
            return out;
        }
    }
}
