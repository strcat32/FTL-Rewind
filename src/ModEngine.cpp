// The mod engine: see ModEngine.h. What ftlman does with each input was measured by running it, the oddities
// included: where this file does something that looks wrong, something no "wellformed" XML tool would do, it is on
// purpose. It gives ftlman's result or refuses.
#define _FILE_OFFSET_BITS 64   // (places beyond 2 GB in a game file, on every system; before any header)
#include "ModEngine.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <exception>
#include <utility>

namespace Rewind
{
    namespace ModEngine
    {
        namespace
        {
            // ---- The document: top-level nodes, no single root needed.
            struct Node;
            typedef std::vector<std::unique_ptr<Node>> Nodes;
            struct Node
            {
                enum Kind { ELEMENT, TEXT, CDATA };
                Kind kind = ELEMENT;
                std::string name;                               // an element's
                std::map<std::string, std::string> attributes;  // in the order of their bytes, as they are written
                Nodes children;
                std::string text;                               // a text's (decoded), a CDATA's (as it is)
            };

            const size_t NONE = std::string::npos;

            bool Begins(const std::string &s, size_t at, const char *with)
            {
                return s.compare(at, std::strlen(with), with) == 0;
            }

            bool ValidUtf8(const std::string &s)
            {
                for (size_t i = 0; i < s.size();)
                {
                    const unsigned char c = (unsigned char)s[i];
                    size_t more = 0;
                    uint32_t value = c;
                    if (c < 0x80) more = 0;
                    else if (c >= 0xC2 && c <= 0xDF) more = 1, value = c & 0x1F;
                    else if (c >= 0xE0 && c <= 0xEF) more = 2, value = c & 0x0F;
                    else if (c >= 0xF0 && c <= 0xF4) more = 3, value = c & 0x07;
                    else return false;
                    if (i + more >= s.size() + (more ? 0 : 1) && more) return false;
                    for (size_t k = 1; k <= more; ++k)
                    {
                        if (i + k >= s.size()) return false;
                        const unsigned char d = (unsigned char)s[i + k];
                        if ((d & 0xC0) != 0x80) return false;
                        value = (value << 6) | (d & 0x3F);
                    }
                    if (more == 2 && (value < 0x800 || (value >= 0xD800 && value <= 0xDFFF))) return false;
                    if (more == 3 && (value < 0x10000 || value > 0x10FFFF)) return false;
                    i += more + 1;
                }
                return true;
            }

            void PutUtf8(std::string &out, uint32_t c)
            {
                if (c < 0x80) out += (char)c;
                else if (c < 0x800)
                {
                    out += (char)(0xC0 | (c >> 6));
                    out += (char)(0x80 | (c & 0x3F));
                }
                else if (c < 0x10000)
                {
                    out += (char)(0xE0 | (c >> 12));
                    out += (char)(0x80 | ((c >> 6) & 0x3F));
                    out += (char)(0x80 | (c & 0x3F));
                }
                else
                {
                    out += (char)(0xF0 | (c >> 18));
                    out += (char)(0x80 | ((c >> 12) & 0x3F));
                    out += (char)(0x80 | ((c >> 6) & 0x3F));
                    out += (char)(0x80 | (c & 0x3F));
                }
            }

            // A text piece's or an attribute value's references, decoded as ftlman decodes them: the five names and
            // number references; a number reference of nothing or of 0 ends the value; anything else stays as written,
            // unless the value has a decoded reference too: then the text before that `&` (back to the last decoded
            // one) and the `&` are lost.
            std::string Decode(const std::string &s)
            {
                std::string out;
                bool any = false;
                size_t last = 0;
                for (size_t i = s.find('&'); i != NONE; i = s.find('&', i + 1))
                {
                    const size_t end = s.find(';', i + 1);
                    bool known = false, stop = false;
                    std::string decoded;
                    if (end != NONE)
                    {
                        const std::string name = s.substr(i + 1, end - i - 1);
                        static const char *const NAMES[][2] = {{"amp", "&"}, {"lt", "<"}, {"gt", ">"}, {"quot", "\""}, {"apos", "'"}};
                        for (const auto &n : NAMES)
                        {
                            if (name == n[0]) decoded = n[1], known = true;
                        }
                        if (!known && !name.empty() && name[0] == '#')
                        {
                            const bool hex = name.size() >= 2 && name[1] == 'x';
                            const std::string digits = name.substr(hex ? 2 : 1);
                            bool valid = true;
                            uint64_t value = 0;
                            for (char d : digits)
                            {
                                int v = d >= '0' && d <= '9' ? d - '0' : hex && d >= 'a' && d <= 'f' ? d - 'a' + 10 : hex && d >= 'A' && d <= 'F' ? d - 'A' + 10 : -1;
                                if (v < 0) valid = false;
                                else value = std::min<uint64_t>(value * (hex ? 16 : 10) + (uint64_t)v, 0xFFFFFFFFull);
                            }
                            if (valid && (digits.empty() || value == 0)) stop = true;
                            else if (valid && value <= 0x10FFFF && !(value >= 0xD800 && value <= 0xDFFF))
                            {
                                PutUtf8(decoded, (uint32_t)value);
                                known = true;
                            }
                        }
                    }
                    if (stop)
                    {
                        out.append(s, last, i - last);
                        return out;
                    }
                    if (known)
                    {
                        any = true;
                        out.append(s, last, i - last);
                        out += decoded;
                        last = end + 1;
                        i = end;
                    }
                    else last = i + 1;
                }
                if (!any) return s;
                out.append(s, last, NONE);
                return out;
            }

            bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

            bool IsNameChar(char c, bool element)
            {
                const unsigned char u = (unsigned char)c;
                return u >= 0x80 || (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_' || u == '-' || u == '.' ||
                       (element && u == ':');
            }

            // Before anything is read: every declaration goes, with the line feeds right after it, and every <FTL> and
            // </FTL>, wherever they stand. `ftl`: there was one.
            std::string Strip(const std::string &s, bool &ftl)
            {
                std::string out;
                out.reserve(s.size());
                ftl = false;
                for (size_t at = 0; at < s.size();)
                {
                    if (s[at] == '<')
                    {
                        if (Begins(s, at, "<?xml "))
                        {
                            // (Only "<?xml " up to the first `>`, if a `?` stands right before that; "<?xml?>" and one
                            // with a `>` inside stay, and are passed over later as processing instructions.)
                            const size_t end = s.find('>', at + 6);
                            if (end != NONE && end > at + 6 && s[end - 1] == '?')
                            {
                                at = end + 1;
                                while (at < s.size() && s[at] == '\n') ++at;
                                continue;
                            }
                        }
                        if (Begins(s, at, "<FTL>"))
                        {
                            ftl = true;
                            at += 5;
                            continue;
                        }
                        if (Begins(s, at, "</FTL>"))
                        {
                            ftl = true;
                            at += 6;
                            continue;
                        }
                    }
                    out += s[at++];
                }
                return out;
            }

            std::string Where(size_t at) { return " (at byte " + std::to_string(at) + ")"; }

            // Where a name ends: its characters, then at most one colon and more of them ("mod:findLike", "a:" too; not ":a").
            size_t NameEnd(const std::string &s, size_t from)
            {
                size_t p = from;
                while (p < s.size() && IsNameChar(s[p], false)) ++p;
                if (p > from && p < s.size() && s[p] == ':')
                {
                    ++p;
                    while (p < s.size() && IsNameChar(s[p], false)) ++p;
                }
                return p;
            }

            // `lenient`: as ftlman reads an append file, not a document: a closing tag with nothing open is passed over,
            // and what is open at the end is closed there.
            bool Parse(const std::string &s, Nodes &top, std::string &error, std::vector<std::string> *warnings, bool lenient)
            {
                std::vector<Node *> open;
                auto here = [&]() -> Nodes & { return open.empty() ? top : open.back()->children; };
                size_t at = 0;
                while (at < s.size())
                {
                    if (s[at] != '<')
                    {
                        size_t end = s.find('<', at);
                        if (end == NONE) end = s.size();
                        std::unique_ptr<Node> text(new Node());
                        text->kind = Node::TEXT;
                        text->text = Decode(s.substr(at, end - at));
                        here().push_back(std::move(text));
                        at = end;
                        continue;
                    }
                    if (Begins(s, at, "<!--"))
                    {
                        const size_t end = s.find("-->", at + 4);
                        if (end == NONE)
                        {
                            error = "unclosed comment" + Where(at);
                            return false;
                        }
                        at = end + 3;
                        continue;
                    }
                    if (Begins(s, at, "<![CDATA["))
                    {
                        const size_t end = s.find("]]>", at + 9);
                        if (end == NONE)
                        {
                            error = "unclosed CDATA" + Where(at);
                            return false;
                        }
                        std::unique_ptr<Node> data(new Node());
                        data->kind = Node::CDATA;
                        data->text = s.substr(at + 9, end - at - 9);
                        here().push_back(std::move(data));
                        at = end + 3;
                        continue;
                    }
                    if (Begins(s, at, "<!"))
                    {
                        const size_t end = s.find('>', at);
                        if (end == NONE)
                        {
                            error = "unclosed doctype" + Where(at);
                            return false;
                        }
                        if (s.find('[', at) < end)
                        {
                            // (ftlman reads on past the first `>` there: where to isn't measured.)
                            error = "a doctype with declarations inside: not supported" + Where(at);
                            return false;
                        }
                        if (warnings) warnings->push_back("a doctype is ignored");
                        at = end + 1;
                        continue;
                    }
                    if (Begins(s, at, "<?"))
                    {
                        const size_t end = s.find("?>", at + 2);
                        if (end == NONE)
                        {
                            error = "unclosed processing instruction" + Where(at);
                            return false;
                        }
                        at = end + 2;
                        continue;
                    }
                    if (Begins(s, at, "</"))
                    {
                        // (The name isn't compared with the open element's: ftlman doesn't either.)
                        size_t p = NameEnd(s, at + 2);
                        if (p == at + 2)
                        {
                            error = "expected element name" + Where(at);
                            return false;
                        }
                        while (p < s.size() && IsSpace(s[p])) ++p;
                        if (p >= s.size() || s[p] != '>' || (open.empty() && !lenient))
                        {
                            error = (p < s.size() && s[p] == '>' ? "a closing tag with nothing open" : "expected `>`") + Where(at);
                            return false;
                        }
                        if (!open.empty()) open.pop_back();
                        else if (warnings) warnings->push_back("a closing tag with nothing open is passed over");
                        at = p + 1;
                        continue;
                    }
                    size_t p = NameEnd(s, at + 1);
                    if (p == at + 1)
                    {
                        error = "expected element name" + Where(at);
                        return false;
                    }
                    std::unique_ptr<Node> element(new Node());
                    element->name = s.substr(at + 1, p - at - 1);
                    bool closed = false;
                    for (;;)
                    {
                        while (p < s.size() && IsSpace(s[p])) ++p;
                        if (p >= s.size())
                        {
                            error = "unclosed tag" + Where(at);
                            return false;
                        }
                        if (s[p] == '>')
                        {
                            ++p;
                            break;
                        }
                        if (s[p] == '/')
                        {
                            if (p + 1 >= s.size() || s[p + 1] != '>')
                            {
                                error = "expected a `>`" + Where(p + 1);
                                return false;
                            }
                            closed = true;
                            p += 2;
                            break;
                        }
                        const size_t nameAt = p;
                        while (p < s.size() && IsNameChar(s[p], false)) ++p;
                        if (p == nameAt)
                        {
                            error = "expected an attribute" + Where(p);
                            return false;
                        }
                        const std::string name = s.substr(nameAt, p - nameAt);
                        while (p < s.size() && IsSpace(s[p])) ++p;
                        if (p >= s.size() || s[p] != '=')
                        {
                            error = "expected `=` after attribute name" + Where(nameAt);
                            return false;
                        }
                        ++p;
                        while (p < s.size() && IsSpace(s[p])) ++p;
                        if (p >= s.size() || (s[p] != '"' && s[p] != '\''))
                        {
                            error = "expected an attribute value enclosed in either `'` or `\"`" + Where(nameAt);
                            return false;
                        }
                        const size_t end = s.find(s[p], p + 1);
                        if (end == NONE)
                        {
                            error = "unclosed attribute value" + Where(p);
                            return false;
                        }
                        element->attributes[name] = Decode(s.substr(p + 1, end - p - 1));   // (a doubled one: the last counts)
                        p = end + 1;
                    }
                    Node *made = element.get();
                    here().push_back(std::move(element));
                    if (!closed) open.push_back(made);
                    // (The tree is written, copied and freed by functions that call themselves once a level.)
                    if (open.size() > 500)
                    {
                        error = "elements nested more than 500 deep: not supported";
                        return false;
                    }
                    at = p;
                }
                if (!open.empty())
                {
                    if (!lenient)
                    {
                        error = "unclosed element <" + open.back()->name + ">";
                        return false;
                    }
                    if (warnings) warnings->push_back("<" + open.back()->name + "> isn't closed: closed at the end");
                }
                return true;
            }

            void Escape(std::string &out, const std::string &s)
            {
                for (char c : s)
                {
                    if (c == '&') out += "&amp;";
                    else if (c == '<') out += "&lt;";
                    else out += c;
                }
            }

            void Write(std::string &out, const Node &n)
            {
                if (n.kind == Node::TEXT) Escape(out, n.text);
                else if (n.kind == Node::CDATA) out += "<![CDATA[" + n.text + "]]>";
                else
                {
                    out += '<';
                    out += n.name;
                    for (const auto &a : n.attributes)
                    {
                        out += ' ';
                        out += a.first;
                        out += "=\"";
                        Escape(out, a.second);
                        out += '"';
                    }
                    if (n.children.empty()) out += "/>";
                    else
                    {
                        out += '>';
                        for (const auto &c : n.children) Write(out, *c);
                        out += "</";
                        out += n.name;
                        out += '>';
                    }
                }
            }

            // White space as Rust's trim takes it off (Unicode's White_Space).
            size_t SpaceAt(const std::string &s, size_t i)
            {
                const unsigned char c = (unsigned char)s[i];
                if (c == ' ' || (c >= 0x09 && c <= 0x0D)) return 1;
                if (c == 0xC2 && i + 1 < s.size() && ((unsigned char)s[i + 1] == 0x85 || (unsigned char)s[i + 1] == 0xA0)) return 2;
                if (i + 2 < s.size())
                {
                    const unsigned char d = (unsigned char)s[i + 1], e = (unsigned char)s[i + 2];
                    if (c == 0xE1 && d == 0x9A && e == 0x80) return 3;                                   // U+1680
                    if (c == 0xE2 && d == 0x80 && ((e >= 0x80 && e <= 0x8A) || e == 0xA8 || e == 0xA9 || e == 0xAF)) return 3;
                    if (c == 0xE2 && d == 0x81 && e == 0x9F) return 3;                                   // U+205F
                    if (c == 0xE3 && d == 0x80 && e == 0x80) return 3;                                   // U+3000
                }
                return 0;
            }

            std::string Trim(const std::string &s)
            {
                size_t from = 0, to = s.size();
                for (size_t n; from < to && (n = SpaceAt(s, from)) > 0;) from += n;
                for (;;)
                {
                    // (Back over one whole character: 1 to 3 bytes of white space.)
                    size_t cut = 0;
                    for (size_t n = 1; n <= 3 && n <= to - from; ++n)
                    {
                        if (SpaceAt(s, to - n) == n) cut = n;
                    }
                    if (!cut) break;
                    to -= cut;
                }
                return s.substr(from, to - from);
            }

            // An element's text: its text pieces joined (not its CDATA, not its children's), trimmed.
            std::string TextOf(const Node &n)
            {
                std::string all;
                for (const auto &c : n.children)
                {
                    if (c->kind == Node::TEXT) all += c->text;
                }
                return Trim(all);
            }

            // ---- Patterns (regex="true"): the whole value must match. A small matcher of its own, so that every
            // build gives the same answer: literals, `.`, classes, \d \w \s and their opposites, groups, `|`, `* + ?
            // {n,m}` (greedy or lazy), `^ $`. Anything else is an error.
            struct Pattern
            {
                enum Kind { CHAR, ANY, CLASS, GROUP, BEGIN, END };
                struct Piece
                {
                    Kind kind = CHAR;
                    std::string chars;           // CHAR: the character's bytes
                    bool ranges[256] = {};       // CLASS (single bytes; characters beyond ASCII never match a class)
                    bool shorthand = false;      // CLASS with \w, \d, \s or their opposites
                    bool negated = false;
                    std::vector<std::vector<Piece>> alternatives;   // GROUP
                    int least = 1, most = 1;     // (-1: no end)
                    bool lazy = false;
                };
                std::vector<std::vector<Piece>> alternatives;
                std::string error;
            };

            void ClassEscape(char c, bool set[256], bool &known)
            {
                known = true;
                auto fill = [&](bool (*is)(unsigned char), bool wanted) {
                    for (int i = 0; i < 256; ++i)
                    {
                        if (is((unsigned char)i) == wanted) set[i] = true;
                    }
                };
                auto digit = [](unsigned char u) { return u >= '0' && u <= '9'; };
                auto word = [](unsigned char u) { return (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '_'; };
                auto space = [](unsigned char u) { return u == ' ' || (u >= 0x09 && u <= 0x0D); };
                switch (c)
                {
                case 'd': fill(digit, true); break;
                case 'D': fill(digit, false); break;
                case 'w': fill(word, true); break;
                case 'W': fill(word, false); break;
                case 's': fill(space, true); break;
                case 'S': fill(space, false); break;
                default: known = false;
                }
            }

            bool ParseAlternatives(const std::string &p, size_t &at, std::vector<std::vector<Pattern::Piece>> &out, std::string &error, int depth);

            bool ParsePiece(const std::string &p, size_t &at, Pattern::Piece &piece, std::string &error, int depth)
            {
                const char c = p[at];
                if (c == '(')
                {
                    ++at;
                    if (Begins(p, at, "?:")) at += 2;
                    else if (at < p.size() && p[at] == '?')
                    {
                        error = "this kind of group: not supported";
                        return false;
                    }
                    piece.kind = Pattern::GROUP;
                    if (!ParseAlternatives(p, at, piece.alternatives, error, depth + 1)) return false;
                    if (at >= p.size() || p[at] != ')')
                    {
                        error = "a group isn't closed";
                        return false;
                    }
                    ++at;
                }
                else if (c == '[')
                {
                    ++at;
                    piece.kind = Pattern::CLASS;
                    if (at < p.size() && p[at] == '^')
                    {
                        piece.negated = true;
                        ++at;
                    }
                    bool first = true;
                    for (;; first = false)
                    {
                        if (at >= p.size())
                        {
                            error = "a class isn't closed";
                            return false;
                        }
                        if (p[at] == ']' && !first)
                        {
                            ++at;
                            break;
                        }
                        unsigned char low = (unsigned char)p[at++];
                        if (low >= 0x80)
                        {
                            error = "a class with characters beyond ASCII: not supported";
                            return false;
                        }
                        if (low == '[' || ((low == '&' || low == '-' || low == '~') && at < p.size() && (unsigned char)p[at] == low))
                        {
                            error = "a class inside a class, or classes joined: not supported";
                            return false;
                        }
                        if (low == '\\')
                        {
                            if (at >= p.size())
                            {
                                error = "a pattern ends in a backslash";
                                return false;
                            }
                            bool known = false;
                            ClassEscape(p[at], piece.ranges, known);
                            if (known)
                            {
                                piece.shorthand = true;
                                ++at;
                                continue;
                            }
                            low = (unsigned char)p[at++];
                            if (low == 'n') low = '\n';
                            else if (low == 't') low = '\t';
                            else if (low == 'r') low = '\r';
                            else if ((low >= '0' && low <= '9') || (low >= 'a' && low <= 'z') || (low >= 'A' && low <= 'Z') || low == '<' || low == '>' ||
                                     low >= 0x80)
                            {
                                error = std::string("\\") + (char)low + " in a class: not supported";
                                return false;
                            }
                        }
                        unsigned char high = low;
                        if (at + 1 < p.size() && p[at] == '-' && p[at + 1] != ']')
                        {
                            high = (unsigned char)p[at + 1];
                            at += 2;
                            if (high == '\\' || high >= 0x80 || high < low)
                            {
                                error = "this range in a class: not supported";
                                return false;
                            }
                        }
                        for (int i = low; i <= high; ++i) piece.ranges[i] = true;
                    }
                }
                else if (c == '.')
                {
                    piece.kind = Pattern::ANY;
                    ++at;
                }
                else if (c == '^' || c == '$')
                {
                    piece.kind = c == '^' ? Pattern::BEGIN : Pattern::END;
                    ++at;
                }
                else if (c == '\\')
                {
                    if (at + 1 >= p.size())
                    {
                        error = "a pattern ends in a backslash";
                        return false;
                    }
                    const char e = p[at + 1];
                    at += 2;
                    bool known = false;
                    ClassEscape(e, piece.ranges, known);
                    if (known)
                    {
                        piece.kind = Pattern::CLASS;
                        piece.shorthand = true;
                    }
                    else if (e == 'n') piece.chars = "\n";
                    else if (e == 't') piece.chars = "\t";
                    else if (e == 'r') piece.chars = "\r";
                    else if ((e >= '0' && e <= '9') || (e >= 'a' && e <= 'z') || (e >= 'A' && e <= 'Z') || e == '<' || e == '>' || (unsigned char)e >= 0x80)
                    {
                        error = std::string("\\") + e + ": not supported";
                        return false;
                    }
                    else piece.chars = std::string(1, e);
                }
                else if (c == '*' || c == '+' || c == '?' || c == '{')
                {
                    error = "a repetition of nothing";
                    return false;
                }
                else
                {
                    // One whole character.
                    size_t n = 1;
                    while (at + n < p.size() && ((unsigned char)p[at + n] & 0xC0) == 0x80) ++n;
                    piece.chars = p.substr(at, n);
                    at += n;
                }
                // Its repetition.
                if (at < p.size() && (p[at] == '*' || p[at] == '+' || p[at] == '?'))
                {
                    piece.least = p[at] == '+' ? 1 : 0;
                    piece.most = p[at] == '?' ? 1 : -1;
                    ++at;
                }
                else if (at < p.size() && p[at] == '{')
                {
                    size_t q = at + 1;
                    auto number = [&](int &value) {
                        const size_t from = q;
                        long n = 0;
                        while (q < p.size() && p[q] >= '0' && p[q] <= '9' && n < 100000) n = n * 10 + (p[q++] - '0');
                        value = (int)n;
                        return q > from;
                    };
                    int least = 0, most = 0;
                    if (!number(least))
                    {
                        error = "a `{` without a number";
                        return false;
                    }
                    most = least;
                    if (q < p.size() && p[q] == ',')
                    {
                        ++q;
                        if (!number(most)) most = -1;
                    }
                    if (q >= p.size() || p[q] != '}' || (most >= 0 && most < least) || least > 1000 || most > 1000)
                    {
                        error = "a repetition of these counts: not supported";
                        return false;
                    }
                    piece.least = least;
                    piece.most = most;
                    at = q + 1;
                }
                else return true;
                if (piece.kind == Pattern::BEGIN || piece.kind == Pattern::END)
                {
                    error = "a repetition of `^` or `$`: not supported";
                    return false;
                }
                if (at < p.size() && p[at] == '?')
                {
                    piece.lazy = true;
                    ++at;
                }
                // (ftlman's patterns take one: "a**", "a+?*".)
                if (at < p.size() && (p[at] == '+' || p[at] == '*' || p[at] == '?' || p[at] == '{'))
                {
                    error = "a repetition of a repetition: not supported";
                    return false;
                }
                return true;
            }

            bool ParseAlternatives(const std::string &p, size_t &at, std::vector<std::vector<Pattern::Piece>> &out, std::string &error, int depth)
            {
                if (depth > 50)
                {
                    error = "groups too deep: not supported";
                    return false;
                }
                out.emplace_back();
                while (at < p.size() && p[at] != ')')
                {
                    if (p[at] == '|')
                    {
                        out.emplace_back();
                        ++at;
                        continue;
                    }
                    Pattern::Piece piece;
                    if (!ParsePiece(p, at, piece, error, depth)) return false;
                    out.back().push_back(std::move(piece));
                }
                return true;
            }

            struct Matcher
            {
                const std::string &s;
                long steps = 0;
                bool tooLong = false;
                int depth = 0;   // (Repeat's calls of itself that are open)
                bool beyond = false;   // (\w, \d or \s met a character beyond ASCII: ftlman's are Unicode's, these aren't)
                typedef std::function<bool(size_t)> Next;

                explicit Matcher(const std::string &value) : s(value) {}   // (C++11, as the game is built: no aggregate)

                // One go at a piece from `at`: where it may end, each tried with `next`.
                bool Once(const Pattern::Piece &piece, size_t at, const Next &next)
                {
                    switch (piece.kind)
                    {
                    case Pattern::CHAR: return s.compare(at, piece.chars.size(), piece.chars) == 0 && next(at + piece.chars.size());
                    case Pattern::ANY:
                    {
                        if (at >= s.size() || s[at] == '\n') return false;
                        size_t n = 1;
                        while (at + n < s.size() && ((unsigned char)s[at + n] & 0xC0) == 0x80) ++n;
                        return next(at + n);
                    }
                    case Pattern::CLASS:
                    {
                        if (at >= s.size()) return false;
                        const unsigned char c = (unsigned char)s[at];
                        if (c >= 0x80)
                        {
                            // (A character beyond ASCII: in no class, so only a negated one takes it, whole.)
                            if (piece.shorthand)
                            {
                                beyond = tooLong = true;
                                return false;
                            }
                            if (!piece.negated) return false;
                            size_t n = 1;
                            while (at + n < s.size() && ((unsigned char)s[at + n] & 0xC0) == 0x80) ++n;
                            return next(at + n);
                        }
                        return piece.ranges[c] != piece.negated && next(at + 1);
                    }
                    case Pattern::GROUP:
                        for (const auto &alternative : piece.alternatives)
                        {
                            if (Sequence(alternative, 0, at, next)) return true;
                        }
                        return false;
                    case Pattern::BEGIN: return at == 0 && next(at);
                    case Pattern::END: return at == s.size() && next(at);
                    }
                    return false;
                }

                bool Repeat(const Pattern::Piece &piece, int done, size_t at, const Next &next)
                {
                    // (It calls itself once a character matched: no deeper than the game's stack surely takes. Measured:
                    // a 64-bit build with FTL's 2 MB of stack ends between 4500 and 5000 deep.)
                    if (++steps > 2000000 || depth >= 3000)
                    {
                        tooLong = true;
                        return false;
                    }
                    ++depth;
                    const bool more = piece.most < 0 || done < piece.most;
                    auto again = [&](size_t to) { return (to != at || done < piece.least) && Repeat(piece, done + 1, to, next); };
                    bool matched;
                    if (done < piece.least) matched = Once(piece, at, [&](size_t to) { return Repeat(piece, done + 1, to, next); });
                    else if (piece.lazy) matched = next(at) || (more && Once(piece, at, again));
                    else matched = (more && Once(piece, at, again)) || next(at);
                    --depth;
                    return matched;
                }

                bool Sequence(const std::vector<Pattern::Piece> &pieces, size_t index, size_t at, const Next &next)
                {
                    if (tooLong) return false;
                    if (index == pieces.size()) return next(at);
                    return Repeat(pieces[index], 0, at, [&](size_t to) { return Sequence(pieces, index + 1, to, next); });
                }
            };

            // Whether the whole value matches the pattern. False with `error` set: the pattern can't be used.
            bool FullMatch(const std::string &pattern, const std::string &value, std::string &error)
            {
                Pattern compiled;
                size_t at = 0;
                if (!ParseAlternatives(pattern, at, compiled.alternatives, error, 0)) return false;
                if (at != pattern.size())
                {
                    error = "a `)` without its group";
                    return false;
                }
                // (As ftlman does it: the first match there is from the value's start, in the order of the pattern's
                // alternatives and of greedy and lazy repetitions, must be the whole value. "a|ab" doesn't match "ab".)
                Matcher m{value};
                size_t end = NONE;
                for (const auto &alternative : compiled.alternatives)
                {
                    if (m.Sequence(alternative, 0, 0, [&](size_t to) { end = to; return true; })) break;
                }
                if (m.beyond) error = "\\w, \\d or \\s met a character beyond ASCII: not supported";
                else if (m.tooLong) error = "the pattern takes too long: not supported";
                return error.empty() && end == value.size();
            }

            // Whether a pattern can be used at all.
            bool ValidPattern(const std::string &pattern, std::string &error)
            {
                Pattern compiled;
                size_t at = 0;
                if (!ParseAlternatives(pattern, at, compiled.alternatives, error, 0)) return false;
                if (at != pattern.size()) error = "a `)` without its group";
                return error.empty();
            }

            // ---- The append language
            struct State
            {
                std::string error;
                std::vector<std::string> *warnings = nullptr;
                bool warnedNamespace = false;
                bool Fail(const std::string &why)
                {
                    if (error.empty()) error = why;
                    return false;
                }
            };

            bool IsFind(const std::string &name)
            {
                return name == "mod:findName" || name == "mod:findLike" || name == "mod:findWithChildLike" || name == "mod:findComposite";
            }

            const std::string *Attribute(const Node &n, const char *name)
            {
                auto found = n.attributes.find(name);
                return found == n.attributes.end() ? nullptr : &found->second;
            }

            bool Same(const std::string &wanted, const std::string &value, bool regex, State &st)
            {
                if (!regex) return wanted == value;
                std::string error;
                const bool matches = FullMatch(wanted, value, error);
                if (!error.empty()) st.Fail("the pattern \"" + wanted + "\": " + error);
                return matches;
            }

            // The first mod:selector of a find: every attribute of it must be there and the same; its text, if it has
            // any, must be the element's.
            bool Fits(const Node *selector, const Node &element, bool regex, State &st)
            {
                if (!selector) return true;
                for (const auto &a : selector->attributes)
                {
                    const std::string *value = Attribute(element, a.first.c_str());
                    if (!value || !Same(a.second, *value, regex, st)) return false;
                }
                const std::string text = TextOf(*selector);
                return text.empty() || Same(text, TextOf(element), regex, st);
            }

            const Node *ChildNamed(const Node &n, const char *name)
            {
                for (const auto &c : n.children)
                {
                    if (c->kind == Node::ELEMENT && c->name == name) return c.get();
                }
                return nullptr;
            }

            bool Flag(const Node &find, const char *name, bool byDefault, bool &value, State &st)
            {
                value = byDefault;
                const std::string *text = Attribute(find, name);
                if (!text) return true;
                if (*text == "true") value = true;
                else if (*text == "false") value = false;
                else return st.Fail(find.name + " " + name + " attribute has invalid value");
                return true;
            }

            // A whole number as ftlman reads one (Rust's 64-bit ones): a sign (`-` only where it may be negative), digits.
            bool ReadNumber(const std::string &text, bool isSigned, uint64_t &magnitude, bool &negative)
            {
                size_t i = 0;
                negative = false;
                if (i < text.size() && (text[i] == '+' || (isSigned && text[i] == '-'))) negative = text[i++] == '-';
                if (i >= text.size()) return false;
                magnitude = 0;
                for (; i < text.size(); ++i)
                {
                    if (text[i] < '0' || text[i] > '9') return false;
                    const uint64_t digit = (uint64_t)(text[i] - '0');
                    if (magnitude > (UINT64_MAX - digit) / 10) return false;
                    magnitude = magnitude * 10 + digit;
                }
                return !isSigned || magnitude <= (negative ? 9223372036854775808ull : 9223372036854775807ull);
            }

            // A find's options. `panic`: anything but "false" (ftlman reads it only when the find found nothing).
            struct Options
            {
                bool reverse = false, regex = false, panic = false;
                uint64_t start = 0;
                int64_t limit = -1;   // (-1: no limit)
            };
            bool ReadOptions(const Node &find, Options &o, State &st)
            {
                const bool byName = find.name == "mod:findName";
                if (!Flag(find, "reverse", byName, o.reverse, st) || !Flag(find, "regex", false, o.regex, st)) return false;
                const std::string *panic = Attribute(find, "panic");
                o.panic = panic && *panic != "false";
                uint64_t magnitude = 0;
                bool negative = false;
                if (const std::string *start = Attribute(find, "start"))
                {
                    if (!ReadNumber(*start, false, magnitude, negative)) return st.Fail(find.name + " start attribute has invalid value");
                    o.start = magnitude;
                }
                o.limit = byName ? 1 : -1;
                if (const std::string *limit = Attribute(find, "limit"))
                {
                    if (!ReadNumber(*limit, true, magnitude, negative) || (negative && magnitude > 1)) return st.Fail(find.name + " limit attribute has invalid value");
                    o.limit = negative ? -(int64_t)magnitude : (int64_t)magnitude;
                }
                return true;
            }

            bool Matches(const Node &find, const Nodes &context, std::vector<Node *> &found, State &st);

            // A mod:par's set: the context's elements its finds and pars give, joined by its op.
            bool Par(const Node &par, const Nodes &context, std::vector<Node *> &found, State &st)
            {
                const std::string *op = Attribute(par, "op");
                const bool isAnd = op && (*op == "AND" || *op == "NAND"), negated = op && (*op == "NAND" || *op == "NOR");
                if (!op || (!isAnd && *op != "OR" && *op != "NOR")) return st.Fail("mod:par op attribute has invalid value");
                std::vector<Node *> set;
                bool first = true;
                for (const auto &c : par.children)
                {
                    if (c->kind != Node::ELEMENT) continue;
                    std::vector<Node *> one;
                    if (c->name == "mod:par")
                    {
                        if (!Par(*c, context, one, st)) return false;
                    }
                    else if (IsFind(c->name))
                    {
                        if (!Matches(*c, context, one, st)) return false;
                    }
                    else return st.Fail("mod:par contains unexpected tag " + c->name);
                    if (first) set = one;
                    else if (isAnd)
                    {
                        set.erase(std::remove_if(set.begin(), set.end(), [&one](Node *n) { return std::find(one.begin(), one.end(), n) == one.end(); }), set.end());
                    }
                    else
                    {
                        for (Node *n : one)
                        {
                            if (std::find(set.begin(), set.end(), n) == set.end()) set.push_back(n);
                        }
                    }
                    first = false;
                }
                // (In the document's order, and for NAND and NOR the elements that are not in the set.)
                for (const auto &c : context)
                {
                    if (c->kind != Node::ELEMENT) continue;
                    const bool in = std::find(set.begin(), set.end(), c.get()) != set.end();
                    if (in != negated) found.push_back(c.get());
                }
                return true;
            }

            // What a find gives among the context's elements: its matches in the document's order, turned round if
            // `reverse`, then those from `start`, `limit` of them at most.
            bool Matches(const Node &find, const Nodes &context, std::vector<Node *> &found, State &st)
            {
                const bool byName = find.name == "mod:findName";
                Options o;
                if (!ReadOptions(find, o, st)) return false;
                const bool reverse = o.reverse, regex = o.regex;
                const std::string *type = Attribute(find, "type");
                std::vector<Node *> all;
                if (byName)
                {
                    const std::string *name = Attribute(find, "name");
                    if (!name) return st.Fail("mod:findName is missing a name attribute");
                    for (const auto &c : context)
                    {
                        if (c->kind != Node::ELEMENT || (type && !Same(*type, c->name, regex, st))) continue;
                        const std::string *has = Attribute(*c, "name");
                        if (has && Same(*name, *has, regex, st)) all.push_back(c.get());
                    }
                }
                else if (find.name == "mod:findLike")
                {
                    const Node *selector = ChildNamed(find, "mod:selector");
                    for (const auto &c : context)
                    {
                        if (c->kind != Node::ELEMENT || (type && !Same(*type, c->name, regex, st))) continue;
                        if (Fits(selector, *c, regex, st)) all.push_back(c.get());
                    }
                }
                else if (find.name == "mod:findWithChildLike")
                {
                    const Node *selector = ChildNamed(find, "mod:selector");
                    const std::string *childType = Attribute(find, "child-type");
                    for (const auto &c : context)
                    {
                        if (c->kind != Node::ELEMENT || (type && !Same(*type, c->name, regex, st))) continue;
                        for (const auto &child : c->children)
                        {
                            if (child->kind != Node::ELEMENT || (childType && !Same(*childType, child->name, regex, st))) continue;
                            if (Fits(selector, *child, regex, st))
                            {
                                all.push_back(c.get());
                                break;
                            }
                        }
                    }
                }
                else if (find.name == "mod:findComposite")
                {
                    const Node *par = ChildNamed(find, "mod:par");
                    if (!par) return st.Fail("mod:findComposite is missing a mod:par");
                    if (!Par(*par, context, all, st)) return false;
                }
                else return st.Fail("unrecognized mod find tag " + find.name);
                if (!st.error.empty()) return false;
                if (reverse) std::reverse(all.begin(), all.end());
                // (ftlman's range ends at start + limit: with no limit, -1, and a start that is before the start, at nothing;
                // only a start of 0 with no limit is all of them.)
                if (o.limit < 0)
                {
                    if (o.start == 0) found = all;
                }
                else
                {
                    uint64_t end = o.start + (uint64_t)o.limit;
                    if (end < o.start) end = UINT64_MAX;
                    for (uint64_t i = o.start; i < all.size() && i < end; ++i) found.push_back(all[(size_t)i]);
                }
                if (found.empty() && o.panic) return st.Fail("find tag panicked: " + find.name + " found nothing");
                return true;
            }

            // ---- The whole script checked before any of it runs. ftlman reports the same faults, but goes on where
            // the faulty tag is never reached (and after some of them reads the rest of the file differently): here a
            // script with a fault is not applied at all, so nothing can come out other than ftlman's result.
            bool CheckPattern(bool regex, const std::string *value, const std::string &what, State &st)
            {
                std::string error;
                if (regex && value && !ValidPattern(*value, error)) return st.Fail(what + " has invalid value: the pattern \"" + *value + "\": " + error);
                return true;
            }

            bool CheckFind(const Node &find, State &st);

            bool CheckPar(const Node &par, State &st)
            {
                const std::string *op = Attribute(par, "op");
                if (!op) return st.Fail("mod:par is missing an op attribute");
                if (*op != "AND" && *op != "OR" && *op != "NAND" && *op != "NOR") return st.Fail("mod:par op attribute has invalid value");
                for (const auto &c : par.children)
                {
                    if (c->kind != Node::ELEMENT) continue;
                    if (c->name == "mod:par")
                    {
                        if (!CheckPar(*c, st)) return false;
                    }
                    else if (!IsFind(c->name)) return st.Fail("unrecognized mod find tag " + c->name);
                    else if (!CheckFind(*c, st)) return false;
                }
                return true;
            }

            bool CheckCommands(const Node &find, State &st)
            {
                for (const auto &c : find.children)
                {
                    if (c->kind != Node::ELEMENT) continue;
                    const std::string &name = c->name;
                    if (name == "mod:selector" || name == "mod:par" || name == "mod:setAttributes" || name == "mod:removeAttributes" || name == "mod:setValue" ||
                        name == "mod:removeTag" || name.compare(0, 11, "mod-append:") == 0 || name.compare(0, 12, "mod-prepend:") == 0 ||
                        name.compare(0, 14, "mod-overwrite:") == 0)
                        continue;
                    if (IsFind(name))
                    {
                        if (!CheckFind(*c, st)) return false;
                    }
                    else if (name == "mod:insertByFind")
                    {
                        bool anyway = true, anyFind = false, anyPlace = false;
                        if (!Flag(*c, "addAnyway", true, anyway, st)) return false;
                        for (const auto &part : c->children)
                        {
                            if (part->kind != Node::ELEMENT) continue;
                            if (IsFind(part->name))
                            {
                                anyFind = true;
                                if (!CheckFind(*part, st)) return false;
                            }
                            else if (part->name.compare(0, 11, "mod-before:") == 0 || part->name.compare(0, 10, "mod-after:") == 0) anyPlace = true;
                            else return st.Fail("mod:insertByFind contains unexpected tag " + part->name);
                        }
                        if (!anyFind) return st.Fail("mod:insertByFind without find");
                        if (!anyPlace) return st.Fail("mod:insertByFind requires at least one mod-before or mod-after tag");
                    }
                    else return st.Fail("invalid mod command " + name);
                }
                return true;
            }

            bool CheckFind(const Node &find, State &st)
            {
                if (!IsFind(find.name)) return st.Fail("unrecognized mod find tag " + find.name);
                Options o;
                if (!ReadOptions(find, o, st)) return false;
                if (find.name == "mod:findComposite")
                {
                    const Node *par = ChildNamed(find, "mod:par");
                    if (!par) return st.Fail("mod:findComposite without par");
                    if (!CheckPar(*par, st)) return false;
                }
                else
                {
                    if (find.name == "mod:findName" && !Attribute(find, "name")) return st.Fail("mod:findName is missing a name attribute");
                    if (!CheckPattern(o.regex, Attribute(find, "type"), find.name + " type attribute", st) ||
                        (find.name == "mod:findName" && !CheckPattern(o.regex, Attribute(find, "name"), find.name + " name attribute", st)) ||
                        (find.name == "mod:findWithChildLike" && !CheckPattern(o.regex, Attribute(find, "child-type"), find.name + " child-type attribute", st)))
                        return false;
                    const Node *selector = find.name == "mod:findName" ? nullptr : ChildNamed(find, "mod:selector");
                    if (selector && o.regex)
                    {
                        for (const auto &a : selector->attributes)
                        {
                            if (!CheckPattern(true, &a.second, "mod:selector attribute filter", st)) return false;
                        }
                        const std::string value = TextOf(*selector);
                        if (!value.empty() && !CheckPattern(true, &value, "mod:selector value filter", st)) return false;
                    }
                }
                return CheckCommands(find, st);
            }

            bool StripPrefix(std::string &name, bool commands)
            {
                static const char *const ALWAYS[] = {"mod:", "mod-append:", "mod-overwrite:", "mod-prepend:"};
                static const char *const COMMANDS[] = {"mod-before:", "mod-after:"};
                for (const char *prefix : ALWAYS)
                {
                    if (name.compare(0, std::strlen(prefix), prefix) == 0)
                    {
                        name.erase(0, std::strlen(prefix));
                        return true;
                    }
                }
                if (commands)
                {
                    for (const char *prefix : COMMANDS)
                    {
                        if (name.compare(0, std::strlen(prefix), prefix) == 0)
                        {
                            name.erase(0, std::strlen(prefix));
                            return true;
                        }
                    }
                }
                return false;
            }

            // A copy for the document: the mod prefixes off its name and off every name below it.
            std::unique_ptr<Node> Clone(const Node &from, bool top, bool command, State &st)
            {
                std::unique_ptr<Node> copy(new Node());
                copy->kind = from.kind;
                copy->name = from.name;
                copy->text = from.text;
                copy->attributes = from.attributes;
                if (from.kind == Node::ELEMENT && StripPrefix(copy->name, command) && !top && !st.warnedNamespace)
                {
                    st.warnedNamespace = true;
                    if (st.warnings) st.warnings->push_back("a mod: prefix inside added content is taken off (" + from.name + ")");
                }
                for (const auto &c : from.children) copy->children.push_back(Clone(*c, false, false, st));
                return copy;
            }

            bool Run(const Node &find, Nodes &context, State &st);

            // A find's commands on one match, in order. `siblings`: where the match is (mod:removeTag takes it out).
            bool Commands(const Node &find, Node *match, Nodes &siblings, State &st)
            {
                std::unique_ptr<Node> removed;   // (the match after mod:removeTag: out of the document, but the commands go on)
                for (const auto &c : find.children)
                {
                    if (c->kind != Node::ELEMENT) continue;
                    const std::string &name = c->name;
                    if (name == "mod:selector" || name == "mod:par") continue;
                    if (name.compare(0, 8, "mod:find") == 0)
                    {
                        if (!Run(*c, match->children, st)) return false;
                    }
                    else if (name == "mod:setAttributes")
                    {
                        for (const auto &a : c->attributes) match->attributes[a.first] = a.second;
                    }
                    else if (name == "mod:removeAttributes")
                    {
                        for (const auto &a : c->attributes) match->attributes.erase(a.first);
                    }
                    else if (name == "mod:setValue")
                    {
                        std::unique_ptr<Node> text(new Node());
                        text->kind = Node::TEXT;
                        text->text = TextOf(*c);
                        match->children.clear();
                        match->children.push_back(std::move(text));
                    }
                    else if (name == "mod:removeTag")
                    {
                        for (size_t i = 0; i < siblings.size(); ++i)
                        {
                            if (siblings[i].get() == match)
                            {
                                removed = std::move(siblings[i]);
                                siblings.erase(siblings.begin() + (long)i);
                                break;
                            }
                        }
                    }
                    else if (name == "mod:insertByFind")
                    {
                        bool anyway = true;
                        if (!Flag(*c, "addAnyway", true, anyway, st)) return false;
                        const Node *inner = nullptr;
                        std::vector<const Node *> before, after;
                        for (const auto &part : c->children)
                        {
                            if (part->kind != Node::ELEMENT) continue;
                            if (part->name.compare(0, 8, "mod:find") == 0) inner = part.get();   // (of several, the last)
                            else if (part->name.compare(0, 11, "mod-before:") == 0) before.push_back(part.get());
                            else if (part->name.compare(0, 10, "mod-after:") == 0) after.push_back(part.get());
                            else return st.Fail("mod:insertByFind contains unexpected tag " + part->name);
                        }
                        if (!inner) return st.Fail("mod:insertByFind without find");
                        if (before.empty() && after.empty()) return st.Fail("mod:insertByFind requires at least one mod-before or mod-after tag");
                        std::vector<Node *> found;
                        if (!Matches(*inner, match->children, found, st)) return false;
                        Nodes &into = match->children;
                        auto indexOf = [&into](Node *n) {
                            size_t i = 0;
                            while (i < into.size() && into[i].get() != n) ++i;
                            return i;
                        };
                        if (found.empty() && !anyway) continue;
                        // (Before the first match and after the last, in the document's order; with none: first and last.)
                        size_t first = into.size(), last = 0;
                        for (Node *n : found)
                        {
                            first = std::min(first, indexOf(n));
                            last = std::max(last, indexOf(n));
                        }
                        Node *lastNode = found.empty() ? nullptr : into[last].get();
                        size_t at = found.empty() ? 0 : first;
                        for (const Node *b : before) into.insert(into.begin() + (long)at++, Clone(*b, true, true, st));
                        at = lastNode ? indexOf(lastNode) + 1 : into.size();
                        for (const Node *a : after) into.insert(into.begin() + (long)at++, Clone(*a, true, true, st));
                    }
                    else if (name.compare(0, 11, "mod-append:") == 0) match->children.push_back(Clone(*c, true, false, st));
                    else if (name.compare(0, 12, "mod-prepend:") == 0) match->children.insert(match->children.begin(), Clone(*c, true, false, st));
                    else if (name.compare(0, 14, "mod-overwrite:") == 0)
                    {
                        std::unique_ptr<Node> copy = Clone(*c, true, false, st);
                        bool put = false;
                        for (auto &child : match->children)
                        {
                            if (child->kind == Node::ELEMENT && child->name == copy->name)
                            {
                                child = std::move(copy);
                                put = true;
                                break;
                            }
                        }
                        if (!put) match->children.push_back(std::move(copy));
                    }
                    else return st.Fail("invalid mod command " + name);
                }
                return true;
            }

            bool Run(const Node &find, Nodes &context, State &st)
            {
                std::vector<Node *> found;
                if (!Matches(find, context, found, st)) return false;
                for (Node *match : found)
                {
                    if (!Commands(find, match, context, st)) return false;
                }
                return true;
            }
        }

        bool Append(const std::string &document, const std::string &patch, std::string &result, std::string &error, std::vector<std::string> *warnings)
        {
            State st;
            st.warnings = warnings;
            if (!ValidUtf8(document) || !ValidUtf8(patch))
            {
                error = std::string(ValidUtf8(patch) ? "the document" : "the append file") + " isn't UTF-8";
                return false;
            }
            bool ftl = false, patchFtl = false;
            Nodes doc, commands;
            std::string why;
            if (!Parse(Strip(document, ftl), doc, why, warnings, false))
            {
                error = "the document can't be read: " + why;
                return false;
            }
            if (!Parse(Strip(patch, patchFtl), commands, why, warnings, true))
            {
                error = "the append file can't be read: " + why;
                return false;
            }
            for (const auto &c : commands)
            {
                if (c->kind == Node::ELEMENT && c->name.compare(0, 4, "mod:") == 0 && !CheckFind(*c, st))
                {
                    error = st.error;
                    return false;
                }
            }
            for (const auto &c : commands)
            {
                if (c->kind == Node::ELEMENT && c->name.compare(0, 4, "mod:") == 0)
                {
                    if (!IsFind(c->name)) st.Fail("unrecognized mod find tag " + c->name);
                    else Run(*c, doc, st);
                    if (!st.error.empty())
                    {
                        error = st.error;
                        return false;
                    }
                }
                else doc.push_back(Clone(*c, true, false, st));
            }
            result.clear();
            if (ftl) result += "<FTL>";
            for (const auto &n : doc) Write(result, *n);
            if (ftl) result += "</FTL>";
            return true;
        }

        // ---- One file of a mod, as `ftlman patch` leaves it in the game file (measured: the plan's appendix).

        bool PlainXml(const std::string &s, std::string &result, std::string &error, std::vector<std::string> *warnings)
        {
            // Not read into a tree: read tag by tag and written again as it stood (text, comments, CDATA, references and
            // quotes untouched), with the white space inside tags set right, declarations and processing instructions
            // left out, a closing tag named as its opening one, and what is still open closed at the end.
            result.clear();
            result.reserve(s.size());
            std::vector<std::string> open;
            bool mod = false;
            size_t at = 0;
            while (at < s.size())
            {
                if (s[at] != '<')
                {
                    size_t end = s.find('<', at);
                    if (end == NONE) end = s.size();
                    result.append(s, at, end - at);
                    at = end;
                    continue;
                }
                if (Begins(s, at, "<!--") || Begins(s, at, "<![CDATA["))
                {
                    const bool comment = s[at + 2] == '-';
                    const size_t end = s.find(comment ? "-->" : "]]>", at + (comment ? 4 : 9));
                    if (end == NONE)
                    {
                        error = std::string(comment ? "unclosed comment" : "unclosed CDATA") + Where(at);
                        return false;
                    }
                    result.append(s, at, end + 3 - at);
                    at = end + 3;
                    continue;
                }
                if (Begins(s, at, "<!"))
                {
                    // (ftlman keeps a doctype and leaves other such tags out: where each ends isn't measured.)
                    error = "a doctype in a file that is no append file: not supported" + Where(at);
                    return false;
                }
                if (Begins(s, at, "<?"))
                {
                    const size_t end = s.find("?>", at + 2);
                    if (end == NONE)
                    {
                        error = "unclosed processing instruction" + Where(at);
                        return false;
                    }
                    at = end + 2;
                    continue;
                }
                if (Begins(s, at, "</"))
                {
                    size_t p = NameEnd(s, at + 2);
                    const bool named = p > at + 2;
                    while (p < s.size() && IsSpace(s[p])) ++p;
                    if (!named || open.empty() || p >= s.size() || s[p] != '>')
                    {
                        error = (!named || open.empty() ? "expected element name" : "expected a `>`") + Where(at);
                        return false;
                    }
                    result += "</";
                    result += open.back();
                    result += '>';
                    open.pop_back();
                    at = p + 1;
                    continue;
                }
                size_t p = NameEnd(s, at + 1);
                if (p == at + 1)
                {
                    error = "expected element name" + Where(at);
                    return false;
                }
                const std::string name = s.substr(at + 1, p - at - 1);
                if (name.compare(0, 4, "mod:") == 0) mod = true;
                result += '<';
                result += name;
                bool closed = false;
                for (;;)
                {
                    while (p < s.size() && IsSpace(s[p])) ++p;
                    if (p >= s.size())
                    {
                        error = "unclosed tag" + Where(at);
                        return false;
                    }
                    if (s[p] == '>')
                    {
                        ++p;
                        break;
                    }
                    if (s[p] == '/')
                    {
                        if (p + 1 >= s.size() || s[p + 1] != '>')
                        {
                            error = "expected a `>`" + Where(p + 1);
                            return false;
                        }
                        closed = true;
                        p += 2;
                        break;
                    }
                    const size_t nameAt = p;
                    while (p < s.size() && IsNameChar(s[p], false)) ++p;
                    if (p == nameAt)
                    {
                        error = "expected an attribute" + Where(p);
                        return false;
                    }
                    const size_t nameEnd = p;
                    while (p < s.size() && IsSpace(s[p])) ++p;
                    if (p >= s.size() || s[p] != '=')
                    {
                        error = "expected `=` after attribute name" + Where(nameAt);
                        return false;
                    }
                    ++p;
                    while (p < s.size() && IsSpace(s[p])) ++p;
                    if (p >= s.size() || (s[p] != '"' && s[p] != '\''))
                    {
                        error = "expected an attribute value enclosed in either `'` or `\"`" + Where(nameAt);
                        return false;
                    }
                    const size_t end = s.find(s[p], p + 1);
                    if (end == NONE)
                    {
                        error = "unclosed attribute value" + Where(p);
                        return false;
                    }
                    result += ' ';
                    result.append(s, nameAt, nameEnd - nameAt);
                    result += '=';
                    result.append(s, p, end + 1 - p);   // (its quotes and what is between them, as they stand)
                    p = end + 1;
                }
                result += closed ? "/>" : ">";
                if (!closed) open.push_back(name);
                at = p;
            }
            while (!open.empty())
            {
                result += "</";
                result += open.back();
                result += '>';
                open.pop_back();
            }
            if (mod && warnings) warnings->push_back("a mod: tag in a file that is no append file does nothing");
            return true;
        }

        std::string PlainText(const std::string &s)
        {
            std::string result;
            result.reserve(s.size() + s.size() / 16);
            for (size_t i = 0; i < s.size(); ++i)
            {
                if (s[i] == '\n' && (i == 0 || s[i - 1] != '\r')) result += '\r';
                result += s[i];
            }
            return result;
        }

        std::string RawAppend(const std::string &document, const std::string &added)
        {
            // (Its text carries ftlman's name and version: a file ftlman 0.7.4 patched is the measure.)
            bool ftl = false, addedFtl = false;
            std::string result = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
            const std::string body = Strip(document, ftl);
            if (ftl) result += "<FTL>\n";
            result += body;
            result += "\n\n<!-- Appended by ftlman 0.7.4 -->\n\n";
            result += Strip(added, addedFtl);
            result += "\n";
            if (ftl) result += "</FTL>\n";
            return result;
        }

        // ---- A mod's archive and the game file's package.
        namespace
        {
            uint32_t Le16(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
            uint32_t Le32(const unsigned char *p) { return Le16(p) | (Le16(p + 2) << 16); }
            uint32_t Be16(const unsigned char *p) { return ((uint32_t)p[0] << 8) | (uint32_t)p[1]; }
            uint32_t Be32(const unsigned char *p) { return (Be16(p) << 16) | Be16(p + 2); }
            const unsigned char *Bytes(const std::string &s) { return (const unsigned char *)s.data(); }

            void PutBe16(std::string &out, uint32_t v)
            {
                out += (char)(v >> 8);
                out += (char)v;
            }

            void PutBe32(std::string &out, uint32_t v)
            {
                PutBe16(out, v >> 16);
                PutBe16(out, v & 0xFFFF);
            }

            // A file that closes itself, with places beyond 2 GB.
            struct File
            {
                FILE *f;
                File() : f(nullptr) {}
                ~File() { Close(); }
                File(const File &) = delete;
                File &operator=(const File &) = delete;

                bool Open(const std::string &path, const char *mode)
                {
                    Close();
                    f = std::fopen(path.c_str(), mode);
                    return f != nullptr;
                }

                bool Close()
                {
                    const bool fine = !f || std::fclose(f) == 0;
                    f = nullptr;
                    return fine;
                }

                bool Seek(uint64_t to)
                {
#ifdef _WIN32
                    return _fseeki64(f, (long long)to, SEEK_SET) == 0;
#else
                    return fseeko(f, (off_t)to, SEEK_SET) == 0;
#endif
                }

                bool Size(uint64_t &size)
                {
#ifdef _WIN32
                    if (_fseeki64(f, 0, SEEK_END) != 0) return false;
                    const long long at = _ftelli64(f);
#else
                    if (fseeko(f, 0, SEEK_END) != 0) return false;
                    const off_t at = ftello(f);
#endif
                    if (at < 0) return false;
                    size = (uint64_t)at;
                    return true;
                }

                bool Read(uint64_t at, size_t count, std::string &bytes)
                {
                    bytes.resize(count);
                    return Seek(at) && (count == 0 || std::fread(&bytes[0], 1, count, f) == count);
                }

                bool Write(const std::string &bytes) { return bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size(); }
            };

            uint32_t Crc32(const std::string &s)
            {
                static uint32_t table[256];
                static bool made = false;
                if (!made)
                {
                    for (uint32_t i = 0; i < 256; ++i)
                    {
                        uint32_t c = i;
                        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                        table[i] = c;
                    }
                    made = true;
                }
                uint32_t c = 0xFFFFFFFFu;
                for (size_t i = 0; i < s.size(); ++i) c = table[(c ^ (unsigned char)s[i]) & 0xFF] ^ (c >> 8);
                return ~c;
            }

            // -- Inflate (RFC 1951), for an archive's packed files: here, so that this file needs no library.
            struct Bits
            {
                const unsigned char *in;
                size_t size, at;
                uint32_t hold;
                int count;

                bool Get(int n, uint32_t &value)   // false: the input ended
                {
                    while (count < n)
                    {
                        if (at >= size) return false;
                        hold |= (uint32_t)in[at++] << count;
                        count += 8;
                    }
                    value = n ? hold & ((1u << n) - 1) : 0;
                    hold >>= n;
                    count -= n;
                    return true;
                }
            };

            // A canonical Huffman code: how many codes of each length, and the symbols in the order of their codes.
            struct Huffman
            {
                uint16_t count[16], symbol[288];

                bool Build(const uint8_t *lengths, int n)   // false: more codes than the lengths have room for
                {
                    std::memset(count, 0, sizeof(count));
                    for (int i = 0; i < n; ++i) ++count[lengths[i]];
                    int left = 1;
                    for (int length = 1; length < 16; ++length)
                    {
                        left = left * 2 - count[length];
                        if (left < 0) return false;
                    }
                    uint16_t at[16];
                    at[1] = 0;
                    for (int length = 1; length < 15; ++length) at[length + 1] = (uint16_t)(at[length] + count[length]);
                    for (int i = 0; i < n; ++i)
                    {
                        if (lengths[i]) symbol[at[lengths[i]]++] = (uint16_t)i;
                    }
                    return true;
                }

                int Decode(Bits &b) const   // -1: no such code, or the input ended
                {
                    int code = 0, first = 0, index = 0;
                    for (int length = 1; length < 16; ++length)
                    {
                        uint32_t bit;
                        if (!b.Get(1, bit)) return -1;
                        code |= (int)bit;
                        const int n = count[length];
                        if (code - n < first) return symbol[index + (code - first)];
                        index += n;
                        first = (first + n) * 2;
                        code *= 2;
                    }
                    return -1;
                }
            };

            bool Inflate(const std::string &packed, size_t expected, std::string &out)
            {
                static const uint16_t LENGTH[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
                static const uint8_t LENGTH_BITS[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
                static const uint16_t DISTANCE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
                static const uint8_t DISTANCE_BITS[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
                static const uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                Bits b = {Bytes(packed), packed.size(), 0, 0, 0};
                out.clear();
                // (Not what the archive says alone: deflate makes at most 1032 bytes of one.)
                out.reserve(std::min(expected, packed.size() * 1032 + 1024));
                for (;;)
                {
                    uint32_t last = 0, type = 0;
                    if (!b.Get(1, last) || !b.Get(2, type)) return false;
                    if (type == 0)
                    {
                        // Stored: from the next whole byte (what is held is the rest of the byte last read).
                        b.hold = 0;
                        b.count = 0;
                        if (b.at + 4 > b.size) return false;
                        const uint32_t length = Le16(b.in + b.at), check = Le16(b.in + b.at + 2);
                        b.at += 4;
                        if ((length ^ 0xFFFF) != check || b.at + length > b.size || out.size() + length > expected) return false;
                        out.append((const char *)b.in + b.at, length);
                        b.at += length;
                    }
                    else if (type == 1 || type == 2)
                    {
                        Huffman literals, distances;
                        uint8_t lengths[320];
                        if (type == 1)
                        {
                            int i = 0;
                            for (; i < 144; ++i) lengths[i] = 8;
                            for (; i < 256; ++i) lengths[i] = 9;
                            for (; i < 280; ++i) lengths[i] = 7;
                            for (; i < 288; ++i) lengths[i] = 8;
                            literals.Build(lengths, 288);
                            for (i = 0; i < 30; ++i) lengths[i] = 5;
                            distances.Build(lengths, 30);
                        }
                        else
                        {
                            uint32_t nl = 0, nd = 0, nc = 0;
                            if (!b.Get(5, nl) || !b.Get(5, nd) || !b.Get(4, nc)) return false;
                            nl += 257;
                            nd += 1;
                            nc += 4;
                            if (nl > 286 || nd > 30) return false;
                            uint8_t codeLengths[19];
                            std::memset(codeLengths, 0, sizeof(codeLengths));
                            for (uint32_t i = 0; i < nc; ++i)
                            {
                                uint32_t v = 0;
                                if (!b.Get(3, v)) return false;
                                codeLengths[ORDER[i]] = (uint8_t)v;
                            }
                            Huffman codes;
                            if (!codes.Build(codeLengths, 19)) return false;
                            for (uint32_t i = 0; i < nl + nd;)
                            {
                                const int symbol = codes.Decode(b);
                                if (symbol < 0) return false;
                                if (symbol < 16)
                                {
                                    lengths[i++] = (uint8_t)symbol;
                                    continue;
                                }
                                uint32_t repeat = 0;
                                uint8_t value = 0;
                                if (symbol == 16)
                                {
                                    if (i == 0 || !b.Get(2, repeat)) return false;
                                    value = lengths[i - 1];
                                    repeat += 3;
                                }
                                else if (symbol == 17)
                                {
                                    if (!b.Get(3, repeat)) return false;
                                    repeat += 3;
                                }
                                else
                                {
                                    if (!b.Get(7, repeat)) return false;
                                    repeat += 11;
                                }
                                if (i + repeat > nl + nd) return false;
                                while (repeat--) lengths[i++] = value;
                            }
                            if (lengths[256] == 0 || !literals.Build(lengths, (int)nl) || !distances.Build(lengths + nl, (int)nd)) return false;
                        }
                        for (;;)
                        {
                            int symbol = literals.Decode(b);
                            if (symbol < 0) return false;
                            if (symbol == 256) break;
                            if (symbol < 256)
                            {
                                if (out.size() >= expected) return false;
                                out += (char)symbol;
                                continue;
                            }
                            symbol -= 257;
                            if (symbol >= 29) return false;
                            uint32_t more = 0;
                            if (!b.Get(LENGTH_BITS[symbol], more)) return false;
                            const size_t length = LENGTH[symbol] + more;
                            const int d = distances.Decode(b);
                            if (d < 0 || d >= 30 || !b.Get(DISTANCE_BITS[d], more)) return false;
                            const size_t back = DISTANCE[d] + more;
                            if (back > out.size() || out.size() + length > expected) return false;
                            for (size_t k = 0, from = out.size() - back; k < length; ++k)
                            {
                                const char c = out[from + k];
                                out += c;
                            }
                        }
                    }
                    else return false;
                    if (last) break;
                }
                return out.size() == expected;
            }

            // -- A zip archive's files, in the order of its directory.
            struct ZipEntry
            {
                std::string name;
                uint32_t method, crc, packed, size, local;
            };

            struct Zip
            {
                File file;
                uint64_t size;
                std::vector<ZipEntry> entries;
                Zip() : size(0) {}

                bool Open(const std::string &path, std::string &error)
                {
                    if (!file.Open(path, "rb") || !file.Size(size))
                    {
                        error = "can't be opened";
                        return false;
                    }
                    const size_t tail = (size_t)std::min<uint64_t>(size, 65557);
                    std::string end;
                    if (tail < 22 || !file.Read(size - tail, tail, end))
                    {
                        error = "no zip archive";
                        return false;
                    }
                    const unsigned char *p = Bytes(end);
                    size_t at = NONE;
                    for (size_t i = tail - 22 + 1; i-- > 0;)
                    {
                        if (Le32(p + i) == 0x06054b50u && i + 22 + Le16(p + i + 20) <= tail)
                        {
                            at = i;
                            break;
                        }
                    }
                    if (at == NONE)
                    {
                        error = "no zip archive";
                        return false;
                    }
                    const uint32_t count = Le16(p + at + 10), directorySize = Le32(p + at + 12), directoryAt = Le32(p + at + 16);
                    if (Le16(p + at + 4) != 0 || Le16(p + at + 6) != 0 || Le16(p + at + 8) != count || count == 0xFFFF || directoryAt == 0xFFFFFFFFu ||
                        directorySize == 0xFFFFFFFFu)
                    {
                        error = "an archive in parts or of the 64-bit kind: not supported";
                        return false;
                    }
                    std::string directory;
                    if ((uint64_t)directoryAt + directorySize > size || !file.Read(directoryAt, directorySize, directory))
                    {
                        error = "its directory can't be read";
                        return false;
                    }
                    const unsigned char *d = Bytes(directory);
                    size_t q = 0;
                    for (uint32_t i = 0; i < count; ++i)
                    {
                        if (q + 46 > directory.size() || Le32(d + q) != 0x02014b50u)
                        {
                            error = "its directory is damaged";
                            return false;
                        }
                        ZipEntry e;
                        const uint32_t flags = Le16(d + q + 8), nameSize = Le16(d + q + 28), extra = Le16(d + q + 30), comment = Le16(d + q + 32);
                        e.method = Le16(d + q + 10);
                        e.crc = Le32(d + q + 16);
                        e.packed = Le32(d + q + 20);
                        e.size = Le32(d + q + 24);
                        e.local = Le32(d + q + 42);
                        if (q + 46 + nameSize + extra + comment > directory.size())
                        {
                            error = "its directory is damaged";
                            return false;
                        }
                        e.name.assign(directory, q + 46, nameSize);
                        if (flags & 1)
                        {
                            error = "\"" + e.name + "\" is encrypted: not supported";
                            return false;
                        }
                        if (e.packed == 0xFFFFFFFFu || e.size == 0xFFFFFFFFu || e.local == 0xFFFFFFFFu || e.size > 0x40000000u || e.packed > size)
                        {
                            error = "\"" + e.name + "\" is too large: not supported";
                            return false;
                        }
                        entries.push_back(e);
                        q += 46 + nameSize + extra + comment;
                    }
                    return true;
                }

                bool Read(const ZipEntry &e, std::string &data, std::string &error)
                {
                    std::string head, packed;
                    if (!file.Read(e.local, 30, head) || Le32(Bytes(head)) != 0x04034b50u ||
                        !file.Read((uint64_t)e.local + 30 + Le16(Bytes(head) + 26) + Le16(Bytes(head) + 28), e.packed, packed))
                    {
                        error = "can't be read from the archive";
                        return false;
                    }
                    if (e.method == 0 && e.packed == e.size) data.swap(packed);
                    else if (e.method != 8)
                    {
                        error = "packed in a way that is not supported";
                        return false;
                    }
                    else if (!Inflate(packed, e.size, data))
                    {
                        error = "can't be unpacked: the archive is damaged";
                        return false;
                    }
                    if (Crc32(data) != e.crc)
                    {
                        error = "its checksum is wrong: the archive is damaged";
                        return false;
                    }
                    return true;
                }
            };

            // A text in UTF-16 (after its byte order mark) as UTF-8. False: half a character at the end or half a pair.
            bool Utf16(const std::string &s, size_t from, bool little, std::string &out)
            {
                if ((s.size() - from) % 2) return false;
                out.clear();
                for (size_t i = from; i < s.size(); i += 2)
                {
                    const unsigned char *p = Bytes(s) + i;
                    uint32_t c = little ? Le16(p) : Be16(p);
                    if (c >= 0xDC00 && c <= 0xDFFF) return false;
                    if (c >= 0xD800 && c <= 0xDBFF)
                    {
                        if (i + 4 > s.size()) return false;
                        const uint32_t low = little ? Le16(p + 2) : Be16(p + 2);
                        if (low < 0xDC00 || low > 0xDFFF) return false;
                        c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                        i += 2;
                    }
                    PutUtf8(out, c);
                }
                return true;
            }

            // FTL's hash of a file's name in its package (the entries are sorted by it; capitals count as small letters).
            uint32_t NameHash(const std::string &name)
            {
                uint32_t h = 0;
                for (size_t i = 0; i < name.size(); ++i)
                {
                    unsigned char c = (unsigned char)name[i];
                    if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 0x20);
                    h = (h << 27) | (h >> 5);
                    h ^= c;
                }
                return h;
            }

            std::string Lower(const std::string &s)
            {
                std::string out = s;
                for (size_t i = 0; i < out.size(); ++i)
                {
                    if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] + 0x20);
                }
                return out;
            }

            bool EndsWith(const std::string &s, const char *with)
            {
                const size_t n = std::strlen(with);
                return s.size() >= n && s.compare(s.size() - n, n, with) == 0;
            }

            std::string LastPart(const std::string &path)
            {
                const size_t slash = path.find_last_of("/\\");
                return slash == NONE ? path : path.substr(slash + 1);
            }

            // One file of the package being made: where its bytes are (the game file, or the parts written beside the result).
            struct Part
            {
                std::string name;
                bool made;
                uint64_t at;
                uint32_t size;
                uint32_t nameAt;   // (in the game file's names: the order of files that begin at the same place)
            };

            bool PartBefore(const Part &a, const Part &b) { return a.at != b.at ? a.at < b.at : a.nameAt < b.nameAt; }

            // -- A mod's files by their names.
            const char *const ODD_NAME = "a name with characters beyond ASCII, a backslash or an odd path: not supported";
            const char *const TWICE = "twice in the archive: not supported";
            const char *const LUA_SCRIPT = "a Lua append script, which only ftlman runs: not supported";

            // False: a name ftlman doesn't finish on, or takes as it is where FTL would never find the file.
            bool PlainName(const std::string &name)
            {
                if (name.empty() || name[0] == '/') return false;
                for (size_t i = 0; i < name.size(); ++i)
                {
                    const unsigned char c = (unsigned char)name[i];
                    if (c >= 0x80 || c < 0x20 || c == '\\') return false;
                }
                for (size_t from = 0; from < name.size();)
                {
                    size_t slash = name.find('/', from);
                    if (slash == NONE) slash = name.size();
                    const std::string piece = name.substr(from, slash - from);
                    if ((piece.empty() && slash != name.size()) || piece == "." || piece == "..") return false;
                    from = slash + 1;
                }
                return true;
            }

            // A file's first folder ("": it is in the archive's root, which ftlman takes like any other place).
            std::string TopFolder(const std::string &name)
            {
                const size_t slash = name.find('/');
                return slash == NONE ? std::string() : name.substr(0, slash);
            }

            bool FtlsFolder(const std::string &top) { return top == "data" || top == "img" || top == "audio" || top == "fonts"; }

            // What a file is, by its name's end; `target`: the package's file it becomes or changes.
            enum Kind { RAW, XML, TXT, APPEND, RAW_APPEND, RAW_CLOBBER, LUA };
            Kind KindOf(const std::string &name, std::string &target)
            {
                target = name;
                if (EndsWith(name, ".xml.append")) return target = name.substr(0, name.size() - 7), APPEND;
                if (EndsWith(name, ".append.xml")) return target = name.substr(0, name.size() - 11) + ".xml", APPEND;
                if (EndsWith(name, ".xml.rawappend")) return target = name.substr(0, name.size() - 10), RAW_APPEND;
                if (EndsWith(name, ".rawappend.xml")) return target = name.substr(0, name.size() - 14) + ".xml", RAW_APPEND;
                if (EndsWith(name, ".xml.rawclobber")) return target = name.substr(0, name.size() - 11), RAW_CLOBBER;
                if (EndsWith(name, ".rawclobber.xml")) return target = name.substr(0, name.size() - 15) + ".xml", RAW_CLOBBER;
                if (EndsWith(name, ".append.lua")) return target = name.substr(0, name.size() - 11) + ".xml", LUA;
                if (EndsWith(name, ".xml")) return XML;
                if (EndsWith(name, ".txt")) return TXT;
                return RAW;
            }

            // What Patch leaves behind is taken away, whichever way it ends.
            struct Leftover
            {
                std::string path;
                ~Leftover()
                {
                    if (!path.empty()) std::remove(path.c_str());
                }
            };
        }

        static bool PatchInner(const std::string &base, const std::vector<std::string> &mods, const std::string &out, std::string &error, std::vector<std::string> *warnings)
        {
            auto warn = [&](const std::string &text) -> void
            {
                if (warnings) warnings->push_back(text);
            };

            // The game file's package: its files in the order of their data, which is the order ftlman keeps.
            File in;
            uint64_t inSize = 0;
            std::string head, table, names;
            if (!in.Open(base, "rb") || !in.Size(inSize) || inSize < 16 || !in.Read(0, 16, head) || head.compare(0, 4, "PKG\n") != 0)
            {
                error = "the game file is no FTL package";
                return false;
            }
            const uint32_t headSize = Be16(Bytes(head) + 4), entrySize = Be16(Bytes(head) + 6), count = Be32(Bytes(head) + 8), namesSize = Be32(Bytes(head) + 12);
            const uint64_t tableEnd = (uint64_t)headSize + (uint64_t)entrySize * count + namesSize;
            if (headSize < 16 || entrySize < 20 || tableEnd > inSize || !in.Read(headSize, (size_t)entrySize * count, table) ||
                !in.Read((uint64_t)headSize + (uint64_t)entrySize * count, namesSize, names))
            {
                error = "the game file's package is damaged";
                return false;
            }
            std::vector<Part> order;
            std::map<std::string, std::string> known;   // a name in small letters -> the name
            order.reserve(count + 64);
            for (uint32_t i = 0; i < count; ++i)
            {
                const unsigned char *e = Bytes(table) + (size_t)i * entrySize;
                const uint32_t nameAt = Be32(e + 4) & 0xFFFFFF;
                const size_t nameEnd = nameAt < names.size() ? names.find('\0', nameAt) : NONE;
                Part p;
                p.made = false;
                p.at = Be32(e + 8);
                p.size = Be32(e + 12);
                p.nameAt = nameAt;
                if (nameEnd == NONE || p.at + p.size > inSize)
                {
                    error = "the game file's package is damaged";
                    return false;
                }
                p.name = names.substr(nameAt, nameEnd - nameAt);
                if ((Be32(e + 4) >> 24) != 0 || Be32(e + 16) != p.size)
                {
                    error = "the game file has packed files (\"" + p.name + "\"): not supported";
                    return false;
                }
                if (!known.insert(std::make_pair(Lower(p.name), p.name)).second)
                {
                    error = "the game file has \"" + p.name + "\" twice (or two names that differ only in their case): not supported";
                    return false;
                }
                order.push_back(p);
            }
            std::sort(order.begin(), order.end(), PartBefore);
            // The room before the first file's data: ftlman's package writer needs it for a new name, and moves the first
            // file to the end when there is none. (FTL's own file has 3 bytes there, one ftlman wrote none.)
            int64_t room = order.empty() ? (int64_t)1 << 40 : (int64_t)order[0].at - (int64_t)tableEnd;

            Leftover parts, result;
            parts.path = out + ".parts";
            result.path = out;
            File made;
            uint64_t madeSize = 0;

            auto indexOf = [&](const std::string &name) -> size_t
            {
                for (size_t i = order.size(); i-- > 0;)
                {
                    if (order[i].name == name) return i;
                }
                return NONE;
            };
            auto bytesOf = [&](const Part &p, std::string &data) -> bool { return (p.made ? made : in).Read(p.at, p.size, data); };
            // A file put into the package: a new one, or in place of the one of that name. It goes to the end.
            auto put = [&](const std::string &name, const std::string &data) -> bool
            {
                const std::string low = Lower(name);
                const std::map<std::string, std::string>::iterator was = known.find(low);
                if (was != known.end() && was->second != name)
                {
                    // (ftlman keeps both: FTL then finds one of them, by a hash that is the same for both.)
                    error = "\"" + name + "\" beside \"" + was->second + "\", two names that differ only in their case: not supported";
                    return false;
                }
                int64_t need = (int64_t)name.size() + 1;
                if (was == known.end()) need += 20;
                else
                {
                    const size_t i = indexOf(name);
                    if (i == 0) room += order[0].size;
                    order.erase(order.begin() + (long)i);
                }
                for (size_t tries = order.size(); need > room && tries > 0; --tries)
                {
                    const Part first = order.front();
                    order.erase(order.begin());
                    order.push_back(first);
                    room += first.size;
                }
                room -= need;
                if ((!made.f && !made.Open(parts.path, "w+b")) || !made.Seek(madeSize) || !made.Write(data))
                {
                    error = "can't write " + parts.path;
                    return false;
                }
                Part p;
                p.name = name;
                p.made = true;
                p.at = madeSize;
                p.size = (uint32_t)data.size();
                p.nameAt = 0;
                order.push_back(p);
                madeSize += data.size();
                known[low] = name;
                return true;
            };

            for (size_t m = 0; m < mods.size(); ++m)
            {
                const std::string label = LastPart(mods[m]);
                Zip zip;
                std::string why;
                if (!zip.Open(mods[m], why))
                {
                    error = label + ": " + why;
                    return false;
                }
                std::map<std::string, bool> seen, skipped;
                for (size_t n = 0; n < zip.entries.size(); ++n)
                {
                    const ZipEntry &entry = zip.entries[n];
                    const std::string &name = entry.name;
                    auto fail = [&](const std::string &text) -> bool
                    {
                        error = label + ": " + name + ": " + text;
                        return false;
                    };
                    if (!PlainName(name)) return fail(ODD_NAME);
                    if (name[name.size() - 1] == '/') continue;   // a folder
                    if (seen.count(name)) return fail(TWICE);
                    seen[name] = true;
                    const std::string top = TopFolder(name);
                    if (top == "mod-appendix") continue;
                    if (!top.empty() && !FtlsFolder(top))
                    {
                        if (!skipped.count(top)) warn(label + ": the folder \"" + top + "\" is none of FTL's: passed over");
                        skipped[top] = true;
                        continue;
                    }
                    std::string target;
                    const Kind kind = KindOf(name, target);
                    if (kind == LUA) return fail(LUA_SCRIPT);

                    std::string data;
                    if (!zip.Read(entry, data, why)) return fail(why);
                    if (kind == RAW)
                    {
                        if (!put(name, data)) return false;
                        continue;
                    }
                    // A text: UTF-8, a byte order mark at its start taken off, or UTF-16 with its mark. (Looking for that
                    // mark ftlman reads the first two bytes on their own: a UTF-8 character cut by that is an error to it.)
                    std::string text;
                    if (data.compare(0, 3, "\xEF\xBB\xBF") == 0) text = data.substr(3);
                    else if (data.compare(0, 2, "\xFF\xFE") == 0 || data.compare(0, 2, "\xFE\xFF") == 0)
                    {
                        if (!Utf16(data, 2, data[0] == '\xFF', text)) return fail("UTF-16 text with half a character in it");
                    }
                    else if (!ValidUtf8(data.substr(0, 2))) return fail("isn't UTF-8 text (its first two bytes on their own)");
                    else text.swap(data);
                    if (!ValidUtf8(text)) return fail("isn't UTF-8 text");
                    if (kind == XML)
                    {
                        std::string xml;
                        if (!PlainXml(text, xml, why, warnings)) return fail(why);
                        if (!put(name, xml)) return false;
                    }
                    else if (kind == TXT)
                    {
                        if (!put(name, PlainText(text))) return false;
                    }
                    else if (kind == RAW_CLOBBER)
                    {
                        if (!put(target, text)) return false;
                    }
                    else
                    {
                        const std::map<std::string, std::string>::iterator has = known.find(Lower(target));
                        if (has == known.end())
                        {
                            warn(label + ": " + name + " has no file to change: passed over");
                            continue;
                        }
                        const std::string actual = has->second;   // (by its name, or by it in another case)
                        std::string document, changed;
                        if (!bytesOf(order[indexOf(actual)], document)) return fail("\"" + actual + "\" can't be read");
                        if (document.compare(0, 3, "\xEF\xBB\xBF") == 0 || !ValidUtf8(document))
                            return fail("\"" + actual + "\" has a byte order mark or isn't UTF-8: not supported");
                        if (kind == RAW_APPEND) changed = RawAppend(document, text);
                        else if (!Append(document, text, changed, why, warnings)) return fail(why);
                        if (!put(actual, changed)) return false;
                    }
                }
            }

            // Written as ftlman writes it: the entries sorted by their names' hashes, the names and the data in one order,
            // nothing between them.
            std::string namesOut;
            std::vector<uint32_t> nameAt(order.size());
            uint64_t dataSize = 0;
            for (size_t i = 0; i < order.size(); ++i)
            {
                nameAt[i] = (uint32_t)namesOut.size();
                namesOut += order[i].name;
                namesOut += '\0';
                dataSize += order[i].size;
            }
            const uint64_t dataAt = 16 + (uint64_t)20 * order.size() + namesOut.size();
            if (dataAt + dataSize > 0xFFFFFFFFull || namesOut.size() > 0xFFFFFF)
            {
                error = "the game file would be larger than 4 GB";
                return false;
            }
            std::vector<uint32_t> placed(order.size());
            std::vector<std::pair<uint32_t, size_t>> byHash(order.size());
            uint64_t at = dataAt;
            for (size_t i = 0; i < order.size(); ++i)
            {
                placed[i] = (uint32_t)at;
                at += order[i].size;
                byHash[i] = std::make_pair(NameHash(order[i].name), i);
            }
            std::sort(byHash.begin(), byHash.end());
            std::string top = "PKG\n";
            PutBe16(top, 16);
            PutBe16(top, 20);
            PutBe32(top, (uint32_t)order.size());
            PutBe32(top, (uint32_t)namesOut.size());
            for (size_t k = 0; k < byHash.size(); ++k)
            {
                const size_t i = byHash[k].second;
                PutBe32(top, byHash[k].first);
                PutBe32(top, nameAt[i]);
                PutBe32(top, placed[i]);
                PutBe32(top, order[i].size);
                PutBe32(top, order[i].size);
            }
            File to;
            if (!to.Open(out, "wb") || !to.Write(top) || !to.Write(namesOut))
            {
                error = "can't write " + out;
                return false;
            }
            std::string piece;
            for (size_t i = 0; i < order.size(); ++i)
            {
                File &from = order[i].made ? made : in;
                for (uint64_t done = 0; done < order[i].size;)
                {
                    const size_t step = (size_t)std::min<uint64_t>(order[i].size - done, 1 << 20);
                    if (!from.Read(order[i].at + done, step, piece))
                    {
                        error = "can't read \"" + order[i].name + "\" again";
                        return false;
                    }
                    if (!to.Write(piece))
                    {
                        error = "can't write " + out;
                        return false;
                    }
                    done += step;
                }
            }
            if (!to.Close())
            {
                error = "can't write " + out;
                return false;
            }
            made.Close();
            result.path.clear();   // (it stays)
            return true;
        }

        static bool InspectInner(const std::string &mod, Look &look, std::string &error)
        {
            look = Look();
            Zip zip;
            if (!zip.Open(mod, error)) return false;
            std::map<std::string, bool> seen;
            for (size_t n = 0; n < zip.entries.size(); ++n)
            {
                const ZipEntry &entry = zip.entries[n];
                const std::string &name = entry.name;
                if (!PlainName(name))
                {
                    if (look.problem.empty()) look.problem = ODD_NAME;
                    continue;
                }
                if (name[name.size() - 1] == '/') continue;
                if (seen.count(name) && look.problem.empty()) look.problem = name + ": " + TWICE;
                seen[name] = true;
                const std::string top = TopFolder(name);
                if (name == "mod-appendix/metadata.xml" && entry.size <= (1u << 20))
                {
                    std::string why;
                    if (!zip.Read(entry, look.metadata, why)) look.metadata.clear();
                }
                if (top == "mod-appendix" || (!top.empty() && !FtlsFolder(top))) continue;
                std::string target;
                if (KindOf(name, target) == LUA && look.problem.empty()) look.problem = name + ": " + LUA_SCRIPT;
                look.files.push_back(target);
            }
            return true;
        }

        // A mod is a file from anywhere: one that asks for more memory than there is (or for a text longer than one can
        // be) is refused, where it would else end the game.
        static const char *const NO_MEMORY = "it needs more memory than there is: not supported";

        bool Patch(const std::string &base, const std::vector<std::string> &mods, const std::string &out, std::string &error, std::vector<std::string> *warnings)
        {
            try
            {
                return PatchInner(base, mods, out, error, warnings);
            }
            catch (const std::exception &)
            {
                error = NO_MEMORY;
                return false;
            }
        }

        bool Inspect(const std::string &mod, Look &look, std::string &error)
        {
            try
            {
                return InspectInner(mod, look, error);
            }
            catch (const std::exception &)
            {
                look = Look();
                error = NO_MEMORY;
                return false;
            }
        }
    }
}
