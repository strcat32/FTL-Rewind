// Adapted from FTL Hindsight (codeberg.org/jicka/FTL-Hindsight, v4.0.5, (c) jicka): translated to C++ and changed for
// FTL: Rewind in December 2026. Like FTL Hindsight under the GNU Affero General Public License, version 3
// (LICENSE-AGPL-3.0, COPYRIGHT.md).
//
// FTL Hindsight's tracker (source/run.py, class Run; Hindsight v4.0.5) ported for the export of a demo's run
// (src/RewindHindsight.h). Tracker::Process is Run.process for one poll's save: the
// same statements (run.py's SQL, re-indented), in the same order, with the same values, and the same state carried from
// poll to poll (Run's attributes: State). "run.py:N" below is that file's line.
//
// On purpose unlike run.py:
// - The caller's database (made by CreateSchema, database_init.init_db's new database) instead of a connection and
//   init_db per poll; no commit or close (the caller's transactions).
// - `now` instead of datetime.fromtimestamp(int(time.time())) (the text Python's sqlite3 stores for it).
// - The sector's type and name from the game (SectorInfo) instead of sector_tree.py's generator; its title from
//   sector_tree.py's table (kSectorTitles), a name the table doesn't have (a mod's sector) as its own title. The
//   hidden crystal world keeps run.py's CRYSTAL_HOME and "Hidden Crystal Worlds".
// - No logging.
// - Where Hindsight raises and its tracker process dies, this goes on: an unknown cargo item is left out of the
//   inventory (run.py:763 calls self.logging, which Run doesn't have), an unknown player ship takes its blueprint as
//   its class (db_translations.get_ship_type_by_ship_code raises KeyError: the intended fallback), a standalone drone
//   that isn't a dict is skipped (parser.py's read_standalone_drone returns None), a loop over a count goes no further
//   than its list (IndexError), a store shelf without a type and a weapon or artillery without its state are skipped
//   (KeyError, or NULL in a NOT NULL column), and any other missing value is None (KeyError: NULL in its column), as
//   for the empty pods parser.py gives BATTLE and REPAIR drones and the drone types it has no branch for.
// - SQLite as Rewind builds it has SQLITE_DQS=0: run.py:219's and database_init.py:51's "..." literals are '...'.
//
// Python's semantics kept: ints as int64 (the save's are 0 to 2^32 - 1); "x is True" only for a bool (IsTrue);
// == and != as Python compares (PyEq: None, numbers across bool/int/float, text); the score's
// round()-based rounding down (Score); the scrap arms' float sums (run.py:712-717); math.floor(value / 2);
// str.isalpha()/isdigit() over UTF-8 names (KeepWordsAndSpaces).

#include "RewindHindsight.h"

namespace Rewind
{
    namespace Hindsight
    {
        namespace
        {
            typedef std::vector<Value> Row;

            Value Int(int64_t v) { return Value::Int(v); }
            Value Bool(bool v) { return Value::Bool(v); }
            Value Text(const std::string &v) { return Value::Text(v); }
            Value Null() { return Value(); }

            // ---- Python's semantics

            // "x is True" / "x is False": only a bool is either (parser.py's read_bool gives bools).
            bool IsTrue(const Value &v) { return v.kind == Value::Kind::Bool && v.b; }
            bool IsFalse(const Value &v) { return v.kind == Value::Kind::Bool && !v.b; }

            bool IsNumber(const Value &v)
            {
                return v.kind == Value::Kind::Bool || v.kind == Value::Kind::Int || v.kind == Value::Kind::Real;
            }

            // Python's ==: None equals None only; bools, ints and floats by their number (True == 1 == 1.0); str by
            // its text; lists and dicts by their items.
            bool PyEq(const Value &a, const Value &b)
            {
                if (IsNumber(a) && IsNumber(b))
                {
                    if (a.kind == Value::Kind::Real || b.kind == Value::Kind::Real) return a.AsReal() == b.AsReal();
                    return a.AsInt() == b.AsInt();
                }
                if (a.kind != b.kind) return false;
                switch (a.kind)
                {
                case Value::Kind::Text: return a.s == b.s;
                case Value::Kind::List:
                    if (a.list.size() != b.list.size()) return false;
                    for (size_t i = 0; i < a.list.size(); i++)
                    {
                        if (!PyEq(a.list[i], b.list[i])) return false;
                    }
                    return true;
                case Value::Kind::Dict:
                    if (a.dict.size() != b.dict.size()) return false;
                    for (const auto &e : a.dict)
                    {
                        if (!b.Has(e.first) || !PyEq(e.second, b[e.first])) return false;
                    }
                    return true;
                default: return true;   // (None)
                }
            }

            std::string Decimal(int64_t v)
            {
                char text[24];
                char *end = text + sizeof text, *at = end;
                uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
                do
                {
                    *--at = (char)('0' + u % 10);
                    u /= 10;
                } while (u != 0);
                if (v < 0) *--at = '-';
                return std::string(at, end);
            }

            // str(x) for the values in run.py's file names (run.py:606-612: the save's ints and strs).
            std::string PyStr(const Value &v)
            {
                switch (v.kind)
                {
                case Value::Kind::None: return "None";
                case Value::Kind::Bool: return v.b ? "True" : "False";
                case Value::Kind::Int: return Decimal(v.i);
                case Value::Kind::Real:
                {
                    // (Not met. Python's repr: the shortest text that reads back as the same float.)
                    char text[40];
                    for (int digits = 1; digits <= 17; digits++)
                    {
                        snprintf(text, sizeof text, "%.*g", digits, v.r);
                        if (strtod(text, nullptr) == v.r) break;
                    }
                    std::string s = text;
                    if (s.find_first_of(".eni") == std::string::npos) s += ".0";
                    return s;
                }
                case Value::Kind::Text: return v.s;
                default: return "";
                }
            }

            // A list index from a save's int (a missing entry: None, where Python raises).
            size_t Index(const Value &v)
            {
                int64_t i = v.AsInt();
                return i < 0 ? (size_t)-1 : (size_t)i;
            }

            // "for i in range(count)" over list[i]: Hindsight raises IndexError past the list's end, this stops there.
            size_t Count(const Value &count, const Value &list)
            {
                int64_t n = count.AsInt();
                if (n <= 0 || list.kind != Value::Kind::List) return 0;
                return std::min((size_t)n, list.list.size());
            }

            // Python's c.isalpha() or c.isdigit() for the code points from U+0080: generated from Hindsight's own Python
            // (its str.isalpha and str.isdigit, asked for every code point).
            // Python 3.14.3's, Unicode 16.0.0: 741 ranges.
            const uint32_t kWordRanges[][2] = {
                {0xAA, 0xAA}, {0xB2, 0xB3}, {0xB5, 0xB5}, {0xB9, 0xBA}, {0xC0, 0xD6}, {0xD8, 0xF6}, {0xF8, 0x2C1},
                {0x2C6, 0x2D1}, {0x2E0, 0x2E4}, {0x2EC, 0x2EC}, {0x2EE, 0x2EE}, {0x370, 0x374}, {0x376, 0x377},
                {0x37A, 0x37D}, {0x37F, 0x37F}, {0x386, 0x386}, {0x388, 0x38A}, {0x38C, 0x38C}, {0x38E, 0x3A1},
                {0x3A3, 0x3F5}, {0x3F7, 0x481}, {0x48A, 0x52F}, {0x531, 0x556}, {0x559, 0x559}, {0x560, 0x588},
                {0x5D0, 0x5EA}, {0x5EF, 0x5F2}, {0x620, 0x64A}, {0x660, 0x669}, {0x66E, 0x66F}, {0x671, 0x6D3},
                {0x6D5, 0x6D5}, {0x6E5, 0x6E6}, {0x6EE, 0x6FC}, {0x6FF, 0x6FF}, {0x710, 0x710}, {0x712, 0x72F},
                {0x74D, 0x7A5}, {0x7B1, 0x7B1}, {0x7C0, 0x7EA}, {0x7F4, 0x7F5}, {0x7FA, 0x7FA}, {0x800, 0x815},
                {0x81A, 0x81A}, {0x824, 0x824}, {0x828, 0x828}, {0x840, 0x858}, {0x860, 0x86A}, {0x870, 0x887},
                {0x889, 0x88E}, {0x8A0, 0x8C9}, {0x904, 0x939}, {0x93D, 0x93D}, {0x950, 0x950}, {0x958, 0x961},
                {0x966, 0x96F}, {0x971, 0x980}, {0x985, 0x98C}, {0x98F, 0x990}, {0x993, 0x9A8}, {0x9AA, 0x9B0},
                {0x9B2, 0x9B2}, {0x9B6, 0x9B9}, {0x9BD, 0x9BD}, {0x9CE, 0x9CE}, {0x9DC, 0x9DD}, {0x9DF, 0x9E1},
                {0x9E6, 0x9F1}, {0x9FC, 0x9FC}, {0xA05, 0xA0A}, {0xA0F, 0xA10}, {0xA13, 0xA28}, {0xA2A, 0xA30},
                {0xA32, 0xA33}, {0xA35, 0xA36}, {0xA38, 0xA39}, {0xA59, 0xA5C}, {0xA5E, 0xA5E}, {0xA66, 0xA6F},
                {0xA72, 0xA74}, {0xA85, 0xA8D}, {0xA8F, 0xA91}, {0xA93, 0xAA8}, {0xAAA, 0xAB0}, {0xAB2, 0xAB3},
                {0xAB5, 0xAB9}, {0xABD, 0xABD}, {0xAD0, 0xAD0}, {0xAE0, 0xAE1}, {0xAE6, 0xAEF}, {0xAF9, 0xAF9},
                {0xB05, 0xB0C}, {0xB0F, 0xB10}, {0xB13, 0xB28}, {0xB2A, 0xB30}, {0xB32, 0xB33}, {0xB35, 0xB39},
                {0xB3D, 0xB3D}, {0xB5C, 0xB5D}, {0xB5F, 0xB61}, {0xB66, 0xB6F}, {0xB71, 0xB71}, {0xB83, 0xB83},
                {0xB85, 0xB8A}, {0xB8E, 0xB90}, {0xB92, 0xB95}, {0xB99, 0xB9A}, {0xB9C, 0xB9C}, {0xB9E, 0xB9F},
                {0xBA3, 0xBA4}, {0xBA8, 0xBAA}, {0xBAE, 0xBB9}, {0xBD0, 0xBD0}, {0xBE6, 0xBEF}, {0xC05, 0xC0C},
                {0xC0E, 0xC10}, {0xC12, 0xC28}, {0xC2A, 0xC39}, {0xC3D, 0xC3D}, {0xC58, 0xC5A}, {0xC5D, 0xC5D},
                {0xC60, 0xC61}, {0xC66, 0xC6F}, {0xC80, 0xC80}, {0xC85, 0xC8C}, {0xC8E, 0xC90}, {0xC92, 0xCA8},
                {0xCAA, 0xCB3}, {0xCB5, 0xCB9}, {0xCBD, 0xCBD}, {0xCDD, 0xCDE}, {0xCE0, 0xCE1}, {0xCE6, 0xCEF},
                {0xCF1, 0xCF2}, {0xD04, 0xD0C}, {0xD0E, 0xD10}, {0xD12, 0xD3A}, {0xD3D, 0xD3D}, {0xD4E, 0xD4E},
                {0xD54, 0xD56}, {0xD5F, 0xD61}, {0xD66, 0xD6F}, {0xD7A, 0xD7F}, {0xD85, 0xD96}, {0xD9A, 0xDB1},
                {0xDB3, 0xDBB}, {0xDBD, 0xDBD}, {0xDC0, 0xDC6}, {0xDE6, 0xDEF}, {0xE01, 0xE30}, {0xE32, 0xE33},
                {0xE40, 0xE46}, {0xE50, 0xE59}, {0xE81, 0xE82}, {0xE84, 0xE84}, {0xE86, 0xE8A}, {0xE8C, 0xEA3},
                {0xEA5, 0xEA5}, {0xEA7, 0xEB0}, {0xEB2, 0xEB3}, {0xEBD, 0xEBD}, {0xEC0, 0xEC4}, {0xEC6, 0xEC6},
                {0xED0, 0xED9}, {0xEDC, 0xEDF}, {0xF00, 0xF00}, {0xF20, 0xF29}, {0xF40, 0xF47}, {0xF49, 0xF6C},
                {0xF88, 0xF8C}, {0x1000, 0x102A}, {0x103F, 0x1049}, {0x1050, 0x1055}, {0x105A, 0x105D},
                {0x1061, 0x1061}, {0x1065, 0x1066}, {0x106E, 0x1070}, {0x1075, 0x1081}, {0x108E, 0x108E},
                {0x1090, 0x1099}, {0x10A0, 0x10C5}, {0x10C7, 0x10C7}, {0x10CD, 0x10CD}, {0x10D0, 0x10FA},
                {0x10FC, 0x1248}, {0x124A, 0x124D}, {0x1250, 0x1256}, {0x1258, 0x1258}, {0x125A, 0x125D},
                {0x1260, 0x1288}, {0x128A, 0x128D}, {0x1290, 0x12B0}, {0x12B2, 0x12B5}, {0x12B8, 0x12BE},
                {0x12C0, 0x12C0}, {0x12C2, 0x12C5}, {0x12C8, 0x12D6}, {0x12D8, 0x1310}, {0x1312, 0x1315},
                {0x1318, 0x135A}, {0x1369, 0x1371}, {0x1380, 0x138F}, {0x13A0, 0x13F5}, {0x13F8, 0x13FD},
                {0x1401, 0x166C}, {0x166F, 0x167F}, {0x1681, 0x169A}, {0x16A0, 0x16EA}, {0x16F1, 0x16F8},
                {0x1700, 0x1711}, {0x171F, 0x1731}, {0x1740, 0x1751}, {0x1760, 0x176C}, {0x176E, 0x1770},
                {0x1780, 0x17B3}, {0x17D7, 0x17D7}, {0x17DC, 0x17DC}, {0x17E0, 0x17E9}, {0x1810, 0x1819},
                {0x1820, 0x1878}, {0x1880, 0x1884}, {0x1887, 0x18A8}, {0x18AA, 0x18AA}, {0x18B0, 0x18F5},
                {0x1900, 0x191E}, {0x1946, 0x196D}, {0x1970, 0x1974}, {0x1980, 0x19AB}, {0x19B0, 0x19C9},
                {0x19D0, 0x19DA}, {0x1A00, 0x1A16}, {0x1A20, 0x1A54}, {0x1A80, 0x1A89}, {0x1A90, 0x1A99},
                {0x1AA7, 0x1AA7}, {0x1B05, 0x1B33}, {0x1B45, 0x1B4C}, {0x1B50, 0x1B59}, {0x1B83, 0x1BA0},
                {0x1BAE, 0x1BE5}, {0x1C00, 0x1C23}, {0x1C40, 0x1C49}, {0x1C4D, 0x1C7D}, {0x1C80, 0x1C8A},
                {0x1C90, 0x1CBA}, {0x1CBD, 0x1CBF}, {0x1CE9, 0x1CEC}, {0x1CEE, 0x1CF3}, {0x1CF5, 0x1CF6},
                {0x1CFA, 0x1CFA}, {0x1D00, 0x1DBF}, {0x1E00, 0x1F15}, {0x1F18, 0x1F1D}, {0x1F20, 0x1F45},
                {0x1F48, 0x1F4D}, {0x1F50, 0x1F57}, {0x1F59, 0x1F59}, {0x1F5B, 0x1F5B}, {0x1F5D, 0x1F5D},
                {0x1F5F, 0x1F7D}, {0x1F80, 0x1FB4}, {0x1FB6, 0x1FBC}, {0x1FBE, 0x1FBE}, {0x1FC2, 0x1FC4},
                {0x1FC6, 0x1FCC}, {0x1FD0, 0x1FD3}, {0x1FD6, 0x1FDB}, {0x1FE0, 0x1FEC}, {0x1FF2, 0x1FF4},
                {0x1FF6, 0x1FFC}, {0x2070, 0x2071}, {0x2074, 0x2079}, {0x207F, 0x2089}, {0x2090, 0x209C},
                {0x2102, 0x2102}, {0x2107, 0x2107}, {0x210A, 0x2113}, {0x2115, 0x2115}, {0x2119, 0x211D},
                {0x2124, 0x2124}, {0x2126, 0x2126}, {0x2128, 0x2128}, {0x212A, 0x212D}, {0x212F, 0x2139},
                {0x213C, 0x213F}, {0x2145, 0x2149}, {0x214E, 0x214E}, {0x2183, 0x2184}, {0x2460, 0x2468},
                {0x2474, 0x247C}, {0x2488, 0x2490}, {0x24EA, 0x24EA}, {0x24F5, 0x24FD}, {0x24FF, 0x24FF},
                {0x2776, 0x277E}, {0x2780, 0x2788}, {0x278A, 0x2792}, {0x2C00, 0x2CE4}, {0x2CEB, 0x2CEE},
                {0x2CF2, 0x2CF3}, {0x2D00, 0x2D25}, {0x2D27, 0x2D27}, {0x2D2D, 0x2D2D}, {0x2D30, 0x2D67},
                {0x2D6F, 0x2D6F}, {0x2D80, 0x2D96}, {0x2DA0, 0x2DA6}, {0x2DA8, 0x2DAE}, {0x2DB0, 0x2DB6},
                {0x2DB8, 0x2DBE}, {0x2DC0, 0x2DC6}, {0x2DC8, 0x2DCE}, {0x2DD0, 0x2DD6}, {0x2DD8, 0x2DDE},
                {0x2E2F, 0x2E2F}, {0x3005, 0x3006}, {0x3031, 0x3035}, {0x303B, 0x303C}, {0x3041, 0x3096},
                {0x309D, 0x309F}, {0x30A1, 0x30FA}, {0x30FC, 0x30FF}, {0x3105, 0x312F}, {0x3131, 0x318E},
                {0x31A0, 0x31BF}, {0x31F0, 0x31FF}, {0x3400, 0x4DBF}, {0x4E00, 0xA48C}, {0xA4D0, 0xA4FD},
                {0xA500, 0xA60C}, {0xA610, 0xA62B}, {0xA640, 0xA66E}, {0xA67F, 0xA69D}, {0xA6A0, 0xA6E5},
                {0xA717, 0xA71F}, {0xA722, 0xA788}, {0xA78B, 0xA7CD}, {0xA7D0, 0xA7D1}, {0xA7D3, 0xA7D3},
                {0xA7D5, 0xA7DC}, {0xA7F2, 0xA801}, {0xA803, 0xA805}, {0xA807, 0xA80A}, {0xA80C, 0xA822},
                {0xA840, 0xA873}, {0xA882, 0xA8B3}, {0xA8D0, 0xA8D9}, {0xA8F2, 0xA8F7}, {0xA8FB, 0xA8FB},
                {0xA8FD, 0xA8FE}, {0xA900, 0xA925}, {0xA930, 0xA946}, {0xA960, 0xA97C}, {0xA984, 0xA9B2},
                {0xA9CF, 0xA9D9}, {0xA9E0, 0xA9E4}, {0xA9E6, 0xA9FE}, {0xAA00, 0xAA28}, {0xAA40, 0xAA42},
                {0xAA44, 0xAA4B}, {0xAA50, 0xAA59}, {0xAA60, 0xAA76}, {0xAA7A, 0xAA7A}, {0xAA7E, 0xAAAF},
                {0xAAB1, 0xAAB1}, {0xAAB5, 0xAAB6}, {0xAAB9, 0xAABD}, {0xAAC0, 0xAAC0}, {0xAAC2, 0xAAC2},
                {0xAADB, 0xAADD}, {0xAAE0, 0xAAEA}, {0xAAF2, 0xAAF4}, {0xAB01, 0xAB06}, {0xAB09, 0xAB0E},
                {0xAB11, 0xAB16}, {0xAB20, 0xAB26}, {0xAB28, 0xAB2E}, {0xAB30, 0xAB5A}, {0xAB5C, 0xAB69},
                {0xAB70, 0xABE2}, {0xABF0, 0xABF9}, {0xAC00, 0xD7A3}, {0xD7B0, 0xD7C6}, {0xD7CB, 0xD7FB},
                {0xF900, 0xFA6D}, {0xFA70, 0xFAD9}, {0xFB00, 0xFB06}, {0xFB13, 0xFB17}, {0xFB1D, 0xFB1D},
                {0xFB1F, 0xFB28}, {0xFB2A, 0xFB36}, {0xFB38, 0xFB3C}, {0xFB3E, 0xFB3E}, {0xFB40, 0xFB41},
                {0xFB43, 0xFB44}, {0xFB46, 0xFBB1}, {0xFBD3, 0xFD3D}, {0xFD50, 0xFD8F}, {0xFD92, 0xFDC7},
                {0xFDF0, 0xFDFB}, {0xFE70, 0xFE74}, {0xFE76, 0xFEFC}, {0xFF10, 0xFF19}, {0xFF21, 0xFF3A},
                {0xFF41, 0xFF5A}, {0xFF66, 0xFFBE}, {0xFFC2, 0xFFC7}, {0xFFCA, 0xFFCF}, {0xFFD2, 0xFFD7},
                {0xFFDA, 0xFFDC}, {0x10000, 0x1000B}, {0x1000D, 0x10026}, {0x10028, 0x1003A}, {0x1003C, 0x1003D},
                {0x1003F, 0x1004D}, {0x10050, 0x1005D}, {0x10080, 0x100FA}, {0x10280, 0x1029C}, {0x102A0, 0x102D0},
                {0x10300, 0x1031F}, {0x1032D, 0x10340}, {0x10342, 0x10349}, {0x10350, 0x10375}, {0x10380, 0x1039D},
                {0x103A0, 0x103C3}, {0x103C8, 0x103CF}, {0x10400, 0x1049D}, {0x104A0, 0x104A9}, {0x104B0, 0x104D3},
                {0x104D8, 0x104FB}, {0x10500, 0x10527}, {0x10530, 0x10563}, {0x10570, 0x1057A}, {0x1057C, 0x1058A},
                {0x1058C, 0x10592}, {0x10594, 0x10595}, {0x10597, 0x105A1}, {0x105A3, 0x105B1}, {0x105B3, 0x105B9},
                {0x105BB, 0x105BC}, {0x105C0, 0x105F3}, {0x10600, 0x10736}, {0x10740, 0x10755}, {0x10760, 0x10767},
                {0x10780, 0x10785}, {0x10787, 0x107B0}, {0x107B2, 0x107BA}, {0x10800, 0x10805}, {0x10808, 0x10808},
                {0x1080A, 0x10835}, {0x10837, 0x10838}, {0x1083C, 0x1083C}, {0x1083F, 0x10855}, {0x10860, 0x10876},
                {0x10880, 0x1089E}, {0x108E0, 0x108F2}, {0x108F4, 0x108F5}, {0x10900, 0x10915}, {0x10920, 0x10939},
                {0x10980, 0x109B7}, {0x109BE, 0x109BF}, {0x10A00, 0x10A00}, {0x10A10, 0x10A13}, {0x10A15, 0x10A17},
                {0x10A19, 0x10A35}, {0x10A40, 0x10A43}, {0x10A60, 0x10A7C}, {0x10A80, 0x10A9C}, {0x10AC0, 0x10AC7},
                {0x10AC9, 0x10AE4}, {0x10B00, 0x10B35}, {0x10B40, 0x10B55}, {0x10B60, 0x10B72}, {0x10B80, 0x10B91},
                {0x10C00, 0x10C48}, {0x10C80, 0x10CB2}, {0x10CC0, 0x10CF2}, {0x10D00, 0x10D23}, {0x10D30, 0x10D39},
                {0x10D40, 0x10D65}, {0x10D6F, 0x10D85}, {0x10E60, 0x10E68}, {0x10E80, 0x10EA9}, {0x10EB0, 0x10EB1},
                {0x10EC2, 0x10EC4}, {0x10F00, 0x10F1C}, {0x10F27, 0x10F27}, {0x10F30, 0x10F45}, {0x10F70, 0x10F81},
                {0x10FB0, 0x10FC4}, {0x10FE0, 0x10FF6}, {0x11003, 0x11037}, {0x11052, 0x1105A}, {0x11066, 0x1106F},
                {0x11071, 0x11072}, {0x11075, 0x11075}, {0x11083, 0x110AF}, {0x110D0, 0x110E8}, {0x110F0, 0x110F9},
                {0x11103, 0x11126}, {0x11136, 0x1113F}, {0x11144, 0x11144}, {0x11147, 0x11147}, {0x11150, 0x11172},
                {0x11176, 0x11176}, {0x11183, 0x111B2}, {0x111C1, 0x111C4}, {0x111D0, 0x111DA}, {0x111DC, 0x111DC},
                {0x11200, 0x11211}, {0x11213, 0x1122B}, {0x1123F, 0x11240}, {0x11280, 0x11286}, {0x11288, 0x11288},
                {0x1128A, 0x1128D}, {0x1128F, 0x1129D}, {0x1129F, 0x112A8}, {0x112B0, 0x112DE}, {0x112F0, 0x112F9},
                {0x11305, 0x1130C}, {0x1130F, 0x11310}, {0x11313, 0x11328}, {0x1132A, 0x11330}, {0x11332, 0x11333},
                {0x11335, 0x11339}, {0x1133D, 0x1133D}, {0x11350, 0x11350}, {0x1135D, 0x11361}, {0x11380, 0x11389},
                {0x1138B, 0x1138B}, {0x1138E, 0x1138E}, {0x11390, 0x113B5}, {0x113B7, 0x113B7}, {0x113D1, 0x113D1},
                {0x113D3, 0x113D3}, {0x11400, 0x11434}, {0x11447, 0x1144A}, {0x11450, 0x11459}, {0x1145F, 0x11461},
                {0x11480, 0x114AF}, {0x114C4, 0x114C5}, {0x114C7, 0x114C7}, {0x114D0, 0x114D9}, {0x11580, 0x115AE},
                {0x115D8, 0x115DB}, {0x11600, 0x1162F}, {0x11644, 0x11644}, {0x11650, 0x11659}, {0x11680, 0x116AA},
                {0x116B8, 0x116B8}, {0x116C0, 0x116C9}, {0x116D0, 0x116E3}, {0x11700, 0x1171A}, {0x11730, 0x11739},
                {0x11740, 0x11746}, {0x11800, 0x1182B}, {0x118A0, 0x118E9}, {0x118FF, 0x11906}, {0x11909, 0x11909},
                {0x1190C, 0x11913}, {0x11915, 0x11916}, {0x11918, 0x1192F}, {0x1193F, 0x1193F}, {0x11941, 0x11941},
                {0x11950, 0x11959}, {0x119A0, 0x119A7}, {0x119AA, 0x119D0}, {0x119E1, 0x119E1}, {0x119E3, 0x119E3},
                {0x11A00, 0x11A00}, {0x11A0B, 0x11A32}, {0x11A3A, 0x11A3A}, {0x11A50, 0x11A50}, {0x11A5C, 0x11A89},
                {0x11A9D, 0x11A9D}, {0x11AB0, 0x11AF8}, {0x11BC0, 0x11BE0}, {0x11BF0, 0x11BF9}, {0x11C00, 0x11C08},
                {0x11C0A, 0x11C2E}, {0x11C40, 0x11C40}, {0x11C50, 0x11C59}, {0x11C72, 0x11C8F}, {0x11D00, 0x11D06},
                {0x11D08, 0x11D09}, {0x11D0B, 0x11D30}, {0x11D46, 0x11D46}, {0x11D50, 0x11D59}, {0x11D60, 0x11D65},
                {0x11D67, 0x11D68}, {0x11D6A, 0x11D89}, {0x11D98, 0x11D98}, {0x11DA0, 0x11DA9}, {0x11EE0, 0x11EF2},
                {0x11F02, 0x11F02}, {0x11F04, 0x11F10}, {0x11F12, 0x11F33}, {0x11F50, 0x11F59}, {0x11FB0, 0x11FB0},
                {0x12000, 0x12399}, {0x12480, 0x12543}, {0x12F90, 0x12FF0}, {0x13000, 0x1342F}, {0x13441, 0x13446},
                {0x13460, 0x143FA}, {0x14400, 0x14646}, {0x16100, 0x1611D}, {0x16130, 0x16139}, {0x16800, 0x16A38},
                {0x16A40, 0x16A5E}, {0x16A60, 0x16A69}, {0x16A70, 0x16ABE}, {0x16AC0, 0x16AC9}, {0x16AD0, 0x16AED},
                {0x16B00, 0x16B2F}, {0x16B40, 0x16B43}, {0x16B50, 0x16B59}, {0x16B63, 0x16B77}, {0x16B7D, 0x16B8F},
                {0x16D40, 0x16D6C}, {0x16D70, 0x16D79}, {0x16E40, 0x16E7F}, {0x16F00, 0x16F4A}, {0x16F50, 0x16F50},
                {0x16F93, 0x16F9F}, {0x16FE0, 0x16FE1}, {0x16FE3, 0x16FE3}, {0x17000, 0x187F7}, {0x18800, 0x18CD5},
                {0x18CFF, 0x18D08}, {0x1AFF0, 0x1AFF3}, {0x1AFF5, 0x1AFFB}, {0x1AFFD, 0x1AFFE}, {0x1B000, 0x1B122},
                {0x1B132, 0x1B132}, {0x1B150, 0x1B152}, {0x1B155, 0x1B155}, {0x1B164, 0x1B167}, {0x1B170, 0x1B2FB},
                {0x1BC00, 0x1BC6A}, {0x1BC70, 0x1BC7C}, {0x1BC80, 0x1BC88}, {0x1BC90, 0x1BC99}, {0x1CCF0, 0x1CCF9},
                {0x1D400, 0x1D454}, {0x1D456, 0x1D49C}, {0x1D49E, 0x1D49F}, {0x1D4A2, 0x1D4A2}, {0x1D4A5, 0x1D4A6},
                {0x1D4A9, 0x1D4AC}, {0x1D4AE, 0x1D4B9}, {0x1D4BB, 0x1D4BB}, {0x1D4BD, 0x1D4C3}, {0x1D4C5, 0x1D505},
                {0x1D507, 0x1D50A}, {0x1D50D, 0x1D514}, {0x1D516, 0x1D51C}, {0x1D51E, 0x1D539}, {0x1D53B, 0x1D53E},
                {0x1D540, 0x1D544}, {0x1D546, 0x1D546}, {0x1D54A, 0x1D550}, {0x1D552, 0x1D6A5}, {0x1D6A8, 0x1D6C0},
                {0x1D6C2, 0x1D6DA}, {0x1D6DC, 0x1D6FA}, {0x1D6FC, 0x1D714}, {0x1D716, 0x1D734}, {0x1D736, 0x1D74E},
                {0x1D750, 0x1D76E}, {0x1D770, 0x1D788}, {0x1D78A, 0x1D7A8}, {0x1D7AA, 0x1D7C2}, {0x1D7C4, 0x1D7CB},
                {0x1D7CE, 0x1D7FF}, {0x1DF00, 0x1DF1E}, {0x1DF25, 0x1DF2A}, {0x1E030, 0x1E06D}, {0x1E100, 0x1E12C},
                {0x1E137, 0x1E13D}, {0x1E140, 0x1E149}, {0x1E14E, 0x1E14E}, {0x1E290, 0x1E2AD}, {0x1E2C0, 0x1E2EB},
                {0x1E2F0, 0x1E2F9}, {0x1E4D0, 0x1E4EB}, {0x1E4F0, 0x1E4F9}, {0x1E5D0, 0x1E5ED}, {0x1E5F0, 0x1E5FA},
                {0x1E7E0, 0x1E7E6}, {0x1E7E8, 0x1E7EB}, {0x1E7ED, 0x1E7EE}, {0x1E7F0, 0x1E7FE}, {0x1E800, 0x1E8C4},
                {0x1E900, 0x1E943}, {0x1E94B, 0x1E94B}, {0x1E950, 0x1E959}, {0x1EE00, 0x1EE03}, {0x1EE05, 0x1EE1F},
                {0x1EE21, 0x1EE22}, {0x1EE24, 0x1EE24}, {0x1EE27, 0x1EE27}, {0x1EE29, 0x1EE32}, {0x1EE34, 0x1EE37},
                {0x1EE39, 0x1EE39}, {0x1EE3B, 0x1EE3B}, {0x1EE42, 0x1EE42}, {0x1EE47, 0x1EE47}, {0x1EE49, 0x1EE49},
                {0x1EE4B, 0x1EE4B}, {0x1EE4D, 0x1EE4F}, {0x1EE51, 0x1EE52}, {0x1EE54, 0x1EE54}, {0x1EE57, 0x1EE57},
                {0x1EE59, 0x1EE59}, {0x1EE5B, 0x1EE5B}, {0x1EE5D, 0x1EE5D}, {0x1EE5F, 0x1EE5F}, {0x1EE61, 0x1EE62},
                {0x1EE64, 0x1EE64}, {0x1EE67, 0x1EE6A}, {0x1EE6C, 0x1EE72}, {0x1EE74, 0x1EE77}, {0x1EE79, 0x1EE7C},
                {0x1EE7E, 0x1EE7E}, {0x1EE80, 0x1EE89}, {0x1EE8B, 0x1EE9B}, {0x1EEA1, 0x1EEA3}, {0x1EEA5, 0x1EEA9},
                {0x1EEAB, 0x1EEBB}, {0x1F100, 0x1F10A}, {0x1FBF0, 0x1FBF9}, {0x20000, 0x2A6DF}, {0x2A700, 0x2B739},
                {0x2B740, 0x2B81D}, {0x2B820, 0x2CEA1}, {0x2CEB0, 0x2EBE0}, {0x2EBF0, 0x2EE5D}, {0x2F800, 0x2FA1D},
                {0x30000, 0x3134A}, {0x31350, 0x323AF},
            };

            bool IsWordChar(uint32_t c)
            {
                if (c < 0x80) return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
                size_t lo = 0, hi = sizeof kWordRanges / sizeof kWordRanges[0];
                while (lo < hi)
                {
                    size_t mid = (lo + hi) / 2;
                    if (c < kWordRanges[mid][0]) hi = mid;
                    else if (c > kWordRanges[mid][1]) lo = mid + 1;
                    else return true;
                }
                return false;
            }

            // The length of the UTF-8 character at s[at] and its code point; 0 where the bytes aren't UTF-8 (parser.py's
            // decode would have raised: not met).
            size_t DecodeUtf8(const std::string &s, size_t at, uint32_t &c)
            {
                unsigned char b = (unsigned char)s[at];
                size_t n = b < 0x80 ? 1 : (b & 0xE0) == 0xC0 ? 2 : (b & 0xF0) == 0xE0 ? 3 : (b & 0xF8) == 0xF0 ? 4 : 0;
                if (n == 0 || at + n > s.size()) return 0;
                c = n == 1 ? b : n == 2 ? (b & 0x1F) : n == 3 ? (b & 0x0F) : (b & 0x07);
                for (size_t k = 1; k < n; k++)
                {
                    unsigned char f = (unsigned char)s[at + k];
                    if ((f & 0xC0) != 0x80) return 0;
                    c = (c << 6) | (f & 0x3F);
                }
                static const uint32_t least[] = {0, 0, 0x80, 0x800, 0x10000};
                if (c < least[n] || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) return 0;
                return n;
            }

            // "".join(c for c in s if c.isalpha() or c.isdigit() or c == ' ').rstrip() (run.py:604, 615): s is UTF-8;
            // each character is kept or left out whole (non-ASCII letters and digits kept as they are), stray bytes
            // left out. (Only ' ' of the whitespace is kept: rstrip() takes off spaces.)
            std::string KeepWordsAndSpaces(const std::string &s)
            {
                std::string out;
                for (size_t at = 0; at < s.size();)
                {
                    uint32_t c = 0;
                    size_t n = DecodeUtf8(s, at, c);
                    if (n == 0)
                    {
                        at++;
                        continue;
                    }
                    if (c == ' ' || IsWordChar(c)) out.append(s, at, n);
                    at += n;
                }
                while (!out.empty() && out.back() == ' ') out.pop_back();
                return out;
            }

            // ---- db_translations.py (what run.py uses of it), generated from Hindsight's own tables

            struct ItemValue
            {
                const char *name;
                int value;
            };
            struct PlayerShip
            {
                const char *blueprint, *name, *variant;
            };
            const char *const kAugmentNames[] = {
                "ADV_SCANNERS", "AUTO_COOLDOWN", "BACKUP_DNA", "BATTERY_BOOSTER", "CLOAK_FIRE", "CREW_STIMS",
                "CRYSTAL_SHARDS", "DEFENSE_SCRAMBLER", "DRONE_RECOVERY", "DRONE_SPEED", "ENERGY_SHIELD",
                "EXPLOSIVE_REPLICATOR", "FIRE_EXTINGUISHERS", "FLEET_DISTRACTION", "FTL_BOOSTER", "FTL_JAMMER",
                "FTL_JUMPER", "HACKING_STUN", "ION_ARMOR", "LIFE_SCANNER", "NANO_MEDBAY", "O2_MASKS", "REPAIR_ARM",
                "ROCK_ARMOR", "SCRAP_COLLECTOR", "SHIELD_RECHARGE", "SLUG_GEL", "STASIS_POD", "SYSTEM_CASING",
                "TELEPORT_HEAL", "WEAPON_PREIGNITE", "ZOLTAN_BYPASS",
            };
            const char *const kDroneNames[] = {
                "ANTI_DRONE", "ANTI_DRONE_short", "BATTLE", "BATTLE_short", "BOARDER_BOSS", "BOARDER_BOSS_short",
                "BOARDER", "BOARDER_short", "BOARDER_ION", "BOARDER_ION_short", "COMBAT_1", "COMBAT_1_short",
                "COMBAT_2", "COMBAT_2_short", "COMBAT_BEAM", "COMBAT_BEAM_short", "COMBAT_BEAM_2",
                "COMBAT_BEAM_2_short", "COMBAT_FIRE", "COMBAT_FIRE_short", "DEFENSE_1", "DEFENSE_1_short", "DEFENSE_2",
                "DEFENSE_2_short", "DEFENSE_2_ENEMY", "DEFENSE_2_ENEMY_short", "DRONE_SHIELD", "DRONE_SHIELD_short",
                "DRONE_SHIELD_PLAYER", "DRONE_SHIELD_PLAYER_short", "REPAIR", "REPAIR_short", "SHIP_REPAIR",
                "SHIP_REPAIR_short", "HACKING", "HACKING_short",
            };
            const char *const kWeaponNames[] = {
                "ARTILLERY_FED", "ARTILLERY_FED_short", "ARTILLERY_FED_C", "ARTILLERY_FED_C_short", "BEAM_1",
                "BEAM_1_short", "BEAM_1_EASIER", "BEAM_1_EASIER_short", "BEAM_2", "BEAM_2_short", "BEAM_3",
                "BEAM_3_short", "BEAM_BIO", "BEAM_BIO_short", "BEAM_FIRE", "BEAM_FIRE_short", "BEAM_HULL",
                "BEAM_HULL_short", "BEAM_LONG", "BEAM_LONG_short", "BOMB_1", "BOMB_1_short", "BOMB_BREACH_1",
                "BOMB_BREACH_1_short", "BOMB_BREACH_2", "BOMB_BREACH_2_short", "BOMB_FIRE", "BOMB_FIRE_short",
                "BOMB_HEAL", "BOMB_HEAL_short", "BOMB_HEAL_SYSTEM", "BOMB_HEAL_SYSTEM_short", "BOMB_ION",
                "BOMB_ION_short", "BOMB_LOCK", "BOMB_LOCK_short", "BOMB_STUN", "BOMB_STUN_short", "CRYSTAL_BURST_1",
                "CRYSTAL_BURST_1_short", "CRYSTAL_BURST_2", "CRYSTAL_BURST_2_short", "CRYSTAL_HEAVY_1",
                "CRYSTAL_HEAVY_1_short", "CRYSTAL_HEAVY_2", "CRYSTAL_HEAVY_2_short", "ION_1", "ION_1_short", "ION_2",
                "ION_2_short", "ION_4", "ION_4_short", "ION_CHAINGUN", "ION_CHAINGUN_short", "ION_CHARGEGUN",
                "ION_CHARGEGUN_short", "ION_STUN", "ION_STUN_short", "LASER_BURST_1", "LASER_BURST_1_short",
                "LASER_BURST_2", "LASER_BURST_2_short", "LASER_BURST_2_A", "LASER_BURST_2_A_short", "LASER_BURST_3",
                "LASER_BURST_3_short", "LASER_BURST_5", "LASER_BURST_5_short", "LASER_CHAINGUN",
                "LASER_CHAINGUN_short", "LASER_CHAINGUN_2", "LASER_CHAINGUN_2_short", "LASER_CHARGEGUN",
                "LASER_CHARGEGUN_short", "LASER_CHARGEGUN_2", "LASER_CHARGEGUN_2_short", "LASER_CHARGEGUN_PLAYER",
                "LASER_CHARGEGUN_PLAYER_short", "LASER_HEAVY_1", "LASER_HEAVY_1_short", "LASER_HEAVY_1_SP",
                "LASER_HEAVY_1_SP_short", "LASER_HEAVY_2", "LASER_HEAVY_2_short", "LASER_HULL_1", "LASER_HULL_1_short",
                "LASER_HULL_2", "LASER_HULL_2_short", "MISSILES_1", "MISSILES_1_short", "MISSILES_2",
                "MISSILES_2_short", "MISSILES_2_PLAYER", "MISSILES_2_PLAYER_short", "MISSILES_3", "MISSILES_3_short",
                "MISSILES_BREACH", "MISSILES_BREACH_short", "MISSILES_BURST", "MISSILES_BURST_short", "MISSILES_HULL",
                "MISSILES_HULL_short", "MISSILE_CHARGEGUN", "MISSILE_CHARGEGUN_short", "SHOTGUN", "SHOTGUN_short",
                "SHOTGUN_2", "SHOTGUN_2_short", "SHOTGUN_PLAYER", "SHOTGUN_PLAYER_short",
            };
            const ItemValue kItemValues[] = {
                {"ARTILLERY_BOSS_1", 55}, {"ARTILLERY_BOSS_2", 80}, {"ARTILLERY_BOSS_3", 70}, {"ARTILLERY_BOSS_4", 40},
                {"ARTILLERY_FED", 0}, {"LASER_BURST_1", 20}, {"LASER_BURST_2", 25}, {"LASER_BURST_2_A", 50},
                {"LASER_BURST_3", 80}, {"LASER_BURST_5", 95}, {"LASER_HEAVY_1", 50}, {"LASER_HEAVY_2", 65},
                {"LASER_HEAVY_1_SP", 55}, {"CRYSTAL_1", 20}, {"MISSILES_1", 20}, {"MISSILES_2_PLAYER", 38},
                {"MISSILES_2", 38}, {"MISSILES_3", 45}, {"MISSILES_BURST", 60}, {"MISSILES_BREACH", 65},
                {"BEAM_1", 20}, {"BEAM_1_EASIER", 20}, {"BEAM_LONG", 55}, {"BEAM_2", 65}, {"BEAM_3", 95},
                {"BEAM_FIRE", 50}, {"BEAM_BIO", 50}, {"LASER_HULL_1", 55}, {"LASER_HULL_2", 75}, {"BEAM_HULL", 70},
                {"MISSILES_HULL", 65}, {"ION_1", 30}, {"ION_2", 45}, {"ION_4", 70}, {"BOMB_1", 45},
                {"BOMB_BREACH_1", 50}, {"BOMB_BREACH_2", 60}, {"BOMB_FIRE", 50}, {"BOMB_ION", 55}, {"BOMB_HEAL", 40},
                {"BOMB_LOCK", 45}, {"CRYSTAL_BURST_1", 20}, {"CRYSTAL_BURST_2", 20}, {"CRYSTAL_HEAVY_1", 20},
                {"CRYSTAL_HEAVY_2", 20}, {"DRONE_LASER", 0}, {"DRONE_LASER_2", 0}, {"DRONE_BEAM", 0}, {"DRONE_ION", 0},
                {"DRONE_MISSILE", 0}, {"ANTI_DRONE_ION", 0}, {"DRONE_BEAM2", 0}, {"DRONE_FIREBEAM", 0},
                {"BOMB_HEAL_SYSTEM", 40}, {"SHOTGUN_PLAYER", 60}, {"SHOTGUN", 65}, {"ARTILLERY_FED_C", 75},
                {"SHOTGUN_2", 80}, {"MISSILE_CHARGEGUN", 65}, {"LASER_CHAINGUN", 65}, {"LASER_CHAINGUN_2", 95},
                {"ION_CHAINGUN", 55}, {"LASER_CHARGEGUN_PLAYER", 30}, {"LASER_CHARGEGUN", 55},
                {"LASER_CHARGEGUN_2", 70}, {"ION_CHARGEGUN", 50}, {"ION_STUN", 35}, {"BOMB_STUN", 45},
                {"PDS_SHOT", 55}, {"COMBAT_ION", 50}, {"COMBAT_MISSILE", 50}, {"COMBAT_1", 50}, {"COMBAT_BEAM", 50},
                {"COMBAT_2", 75}, {"SHIP_REPAIR", 85}, {"DEFENSE_1", 50}, {"DEFENSE_2", 70}, {"DEFENSE_2_ENEMY", 70},
                {"BOSS_DEFENSE_2", 75}, {"REPAIR", 30}, {"BATTLE", 35}, {"BOARDER", 70}, {"BOARDER_BOSS", 70},
                {"BOARDER_ION", 65}, {"DRONE_HACKING", 70}, {"ANTI_DRONE", 35}, {"COMBAT_BEAM_2", 60},
                {"COMBAT_FIRE", 50}, {"DRONE_SHIELD", 60}, {"DRONE_SHIELD_PLAYER", 60}, {"ROCK_ARMOR", 80},
                {"CRYSTAL_SHARDS", 80}, {"ENERGY_SHIELD", 80}, {"NANO_MEDBAY", 60}, {"SLUG_GEL", 60},
                {"CREW_STIMS", 50}, {"DRONE_SPEED", 50}, {"SYSTEM_CASING", 80}, {"ION_ARMOR", 45}, {"CLOAK_FIRE", 50},
                {"REPAIR_ARM", 50}, {"SCRAP_COLLECTOR", 50}, {"ADV_SCANNERS", 30}, {"AUTO_COOLDOWN", 40},
                {"SHIELD_RECHARGE", 45}, {"WEAPON_PREIGNITE", 120}, {"FTL_BOOSTER", 50}, {"FTL_JUMPER", 50},
                {"DRONE_RECOVERY", 50}, {"FTL_JAMMER", 30}, {"STASIS_POD", 30}, {"O2_MASKS", 50},
                {"EXPLOSIVE_REPLICATOR", 60}, {"FIRE_EXTINGUISHERS", 65}, {"FLEET_DISTRACTION", 55},
                {"TELEPORT_HEAL", 70}, {"BATTERY_BOOSTER", 40}, {"DEFENSE_SCRAMBLER", 80}, {"BACKUP_DNA", 40},
                {"HACKING_STUN", 60}, {"LIFE_SCANNER", 40}, {"ZOLTAN_BYPASS", 55}, {"DRONE_PART", 8}, {"MISSILE", 6},
                {"FUEL", 3}, {"shields", 125}, {"medbay", 50}, {"clonebay", 50}, {"teleporter", 90}, {"cloaking", 150},
                {"mind", 75}, {"hacking", 80}, {"drones", 85}, {"sensors", 40}, {"doors", 60}, {"battery", 35},
                {"anaerobic", 50}, {"crystal", 60}, {"energy", 60}, {"engi", 50}, {"human", 45}, {"mantis", 55},
                {"rock", 55}, {"slug", 45},
            };
            const PlayerShip kPlayerShips[] = {
                {"PLAYER_SHIP_HARD", "Kestrel", "A"}, {"PLAYER_SHIP_HARD_2", "Kestrel", "B"},
                {"PLAYER_SHIP_HARD_3", "Kestrel", "C"}, {"PLAYER_SHIP_CIRCLE", "Engi", "A"},
                {"PLAYER_SHIP_CIRCLE_2", "Engi", "B"}, {"PLAYER_SHIP_CIRCLE_3", "Engi", "C"},
                {"PLAYER_SHIP_FED", "Federation", "A"}, {"PLAYER_SHIP_FED_2", "Federation", "B"},
                {"PLAYER_SHIP_FED_3", "Federation", "C"}, {"PLAYER_SHIP_ENERGY", "Zoltan", "A"},
                {"PLAYER_SHIP_ENERGY_2", "Zoltan", "B"}, {"PLAYER_SHIP_ENERGY_3", "Zoltan", "C"},
                {"PLAYER_SHIP_MANTIS", "Mantis", "A"}, {"PLAYER_SHIP_MANTIS_2", "Mantis", "B"},
                {"PLAYER_SHIP_MANTIS_3", "Mantis", "C"}, {"PLAYER_SHIP_JELLY", "Slug", "A"},
                {"PLAYER_SHIP_JELLY_2", "Slug", "B"}, {"PLAYER_SHIP_JELLY_3", "Slug", "C"},
                {"PLAYER_SHIP_ROCK", "Rock", "A"}, {"PLAYER_SHIP_ROCK_2", "Rock", "B"},
                {"PLAYER_SHIP_ROCK_3", "Rock", "C"}, {"PLAYER_SHIP_STEALTH", "Stealth", "A"},
                {"PLAYER_SHIP_STEALTH_2", "Stealth", "B"}, {"PLAYER_SHIP_STEALTH_3", "Stealth", "C"},
                {"PLAYER_SHIP_ANAEROBIC", "Lanius", "A"}, {"PLAYER_SHIP_ANAEROBIC_2", "Lanius", "B"},
                {"PLAYER_SHIP_CRYSTAL", "Crystal", "A"}, {"PLAYER_SHIP_CRYSTAL_2", "Crystal", "B"},
            };

            template <size_t N>
            bool Listed(const char *const (&names)[N], const std::string &name)
            {
                for (size_t k = 0; k < N; k++)
                {
                    if (name == names[k]) return true;
                }
                return false;
            }

            // get_inventory_type (db_translations.py:759): "AUGMENT", "DRONE", "WEAPON", or "" (None).
            std::string InventoryType(const Value &name)
            {
                if (name.kind != Value::Kind::Text) return "";
                if (Listed(kAugmentNames, name.s)) return "AUGMENT";
                if (Listed(kDroneNames, name.s)) return "DRONE";
                if (Listed(kWeaponNames, name.s)) return "WEAPON";
                return "";
            }

            // get_price(name, sell_price=True) (db_translations.py:671): math.floor(value / 2), 0 for an unknown item.
            int64_t SellPrice(const Value &name)
            {
                for (const ItemValue &item : kItemValues)
                {
                    if (name.kind == Value::Kind::Text && name.s == item.name) return item.value / 2;
                }
                return 0;
            }

            // get_ship_type_by_ship_code (db_translations.py:771): class and variant of a player ship. Hindsight's lookup
            // raises KeyError for a ship it doesn't know (its handler catches ValueError only): the blueprint and "",
            // what that handler meant to give.
            void ShipClass(const Value &blueprint, std::string &name, std::string &variant)
            {
                for (const PlayerShip &ship : kPlayerShips)
                {
                    if (blueprint.kind == Value::Kind::Text && blueprint.s == ship.blueprint)
                    {
                        name = ship.name;
                        variant = ship.variant;
                        return;
                    }
                }
                name = PyStr(blueprint);
                variant = "";
            }

            // ---- sector_tree.py's titles (sector_tree.py:22-45, 60, 66)

            const char *const kSectorTitles[][2] = {
                {"CIVILIAN_SECTOR", "Civilian Sector"}, {"ENGI_SECTOR", "Engi Controlled Sector"},
                {"ENGI_HOME", "Engi Homeworlds"}, {"ZOLTAN_SECTOR", "Zoltan Controlled Sector"},
                {"ZOLTAN_HOME", "Zoltan Homeworlds"}, {"REBEL_SECTOR", "Rebel Controlled Sector"},
                {"REBEL_SECTOR_MINIBOSS", "Rebel Stronghold"}, {"PIRATE_SECTOR", "Pirate Controlled Sector"},
                {"MANTIS_SECTOR", "Mantis Controlled Sector"}, {"MANTIS_HOME", "Mantis Homeworlds"},
                {"ROCK_SECTOR", "Rock Controlled Sector"}, {"ROCK_HOME", "Rock Homeworlds"},
                {"LANIUS_SECTOR", "Abandoned Sector"}, {"NEBULA_SECTOR", "Uncharted Nebula"},
                {"SLUG_HOME", "Slug Home Nebula"}, {"SLUG_SECTOR", "Slug Controlled Nebula"},
                {"FINAL", "The Last Stand"},
            };

            // A sector's title by its name; a name the table doesn't have (a mod's sector: never in Hindsight's own
            // tree) is its own title.
            std::string SectorTitle(const std::string &id)
            {
                for (const auto &entry : kSectorTitles)
                {
                    if (id == entry[0]) return entry[1];
                }
                return id;
            }

            // ---- The save's keys, in the order of the INSERTs' columns

            // A system's (run.py:1503-1576 and the others: after run_id ... artillery_id).
            const char *const kSystemKeys[] = {
                "capacity", "power", "damaged_bars", "ionized_bars", "deionization_ticks", "repair_progress",
                "damage_progress", "battery_power", "hack_level", "hacked", "tempcapacity_cap", "tempcapacity_loss",
                "tempcapacity_divisor",
            };
            // A ship's shields_info (run.py:1563-1572).
            const char *const kShieldsKeys[] = {
                "shield_layers", "energy_shield_layers", "energy_shield_max", "shield_recharge_ticks",
                "shield_drop_anim", "shield_drop_anim_ticks", "shield_raised_anim", "shield_raised_anim_ticks",
                "energy_shield_anim", "energy_shield_anim_ticks",
            };
            // A ship (run.py:1099-1118, 1177-1196).
            const char *const kShipKeys[] = {
                "blueprint_name", "ship_name", "gfx_name", "hostile", "jump_charge_ticks", "jumping",
                "jump_animation_ticks", "hull", "fuel", "drone_parts", "missiles", "scrap", "crew_count", "power",
                "o2_average", "breach_count", "crystal_lockdown_count", "weapon_count", "drone_count", "augment_count",
            };
            // The enemy's AI (run.py:1197-1206).
            const char *const kEnemyAiKeys[] = {
                "surrendered", "escaping", "destroyed", "surrender_threshold", "escape_threshold", "escape_ticks",
                "stalemate_triggered", "stalemate_ticks", "boarding_attempts", "boarders_needed",
            };
            // A crew member (run.py:1300-1338: after run_id ... player_ship).
            const char *const kCrewKeys[] = {
                "player", "name", "race", "male", "sprite_x", "sprite_y", "boarding_drone", "health", "room_id",
                "room_square", "saved_room_id", "saved_room_square", "clone_ready", "death_order", "mind_controlled",
                "skill_pilot", "skill_engine", "skill_shield", "skill_weapon", "skill_repair", "skill_combat",
                "mastery_pilot", "mastery_engine", "mastery_shield", "mastery_weapon", "mastery_repair",
                "mastery_combat", "repairs", "combat_kills", "pilot_evasions", "jumps_survived", "masteries_earned",
                "stun_ticks", "health_boost", "clonebay_priority", "damage_boost", "universal_death_count",
                "lockdown_recharge_ticks", "lockdown_recharge_ticks_goal",
            };
            // A weapon's or an artillery's state (run.py:3597-3612, 3672-3687).
            const char *const kWeaponStateKeys[] = {
                "cooldown_ticks", "cooldown_ticks_goal", "sub_cooldown_ticks", "sub_cooldown_ticks_goal", "boost",
                "charge", "current_target_count", "previous_target_count", "autofire", "fire_when_ready", "target_id",
                "protract_anim_ticks", "firing", "anim_charge", "last_projectile_id", "pending_projectile_count",
            };
            // A drone (run.py:3983-3991: after its name and standalone).
            const char *const kDroneKeys[] = {
                "armed", "player_controlled", "body_x", "body_y", "body_room_id", "body_room_square", "health",
                "deployed", "armed_2",
            };
            // A drone's pod (run.py:3992-4011), and its boarder, hacking and combat parts (run.py:4012-4022).
            const char *const kPodKeys[] = {
                "mourning_ticks", "current_space", "destination_space", "current_position_x", "current_position_y",
                "previous_position_x", "previous_position_y", "goal_position_x", "goal_position_y", "next_target_x",
                "next_target_y", "buildup_ticks", "stationary_ticks", "cooldown_ticks", "orbit_angle", "turret_angle",
                "hops_to_live", "overload_ticks", "delta_position_x", "delta_position_y",
            };
            const char *const kPodBoarderKeys[] = {"body_health", "body_x", "body_y", "body_room_id", "body_room_square"};
            const char *const kPodHackingKeys[] = {"attach_position_x", "attach_position_y"};
            const char *const kPodCombatKeys[] = {"last_waypoint_x", "last_waypoint_y", "transit_ticks", "exhaust_angle"};
            // A projectile (run.py:4776-4835: after run_id, sector_id, beacon_id).
            const char *const kProjectileKeys[] = {
                "type", "current_position_x", "current_position_y", "previous_position_x", "previous_position_y",
                "speed", "goal_position_x", "goal_position_y", "heading", "owner_id", "self_id", "hull_damage",
                "shield_piercing", "fire_chance", "breach_chance", "ion_damage", "system_damage", "personnel_damage",
                "hull_buster", "damage_owner_id", "damage_self_id", "lockdown", "crystal_shard", "stun_chance",
                "stun_amount", "lifespan", "destination_space", "current_space", "target_id", "dead", "death_anim_id",
                "flight_anim_id", "velocity_x", "velocity_y", "missed", "hit_target", "hit_solid_sound",
                "hit_shield_sound", "miss_sound", "entry_angle", "started_dying", "passed_target", "p_type",
                "broadcast_target", "laser_spin", "bomb_fuse_ticks", "bomb_arrived", "beam_emission_end_x",
                "beam_emission_end_y", "beam_strafe_source_x", "beam_strafe_source_y", "beam_strafe_end_x",
                "beam_strafe_end_y", "beam_swath_end_x", "beam_swath_end_y", "beam_swath_start_x",
                "beam_swath_start_y", "beam_swath_length", "beam_emission_angle", "beam_from_drone_pod",
            };
            // A door, a breach, a crystal lockdown (run.py:5007-5011, 5110-5112, 5162-5175: after ship_id).
            const char *const kDoorKeys[] = {"current_max_health", "health", "nominal_health", "open", "walking_through"};
            const char *const kBreachKeys[] = {"x", "y", "health"};
            const char *const kLockdownKeys[] = {
                "current_x_pos", "current_y_pos", "speed", "goal_x_pos", "goal_y_pos", "arrived", "done", "lifetime",
                "super_freeze", "locking_room", "anim_direction", "shard_progress",
            };

            template <size_t N>
            void Append(Row &row, const Value &from, const char *const (&keys)[N])
            {
                for (size_t k = 0; k < N; k++) row.push_back(from[keys[k]]);
            }

            // ---- The statements: run.py's (re-indented), then database_init.py's for a new database (as they are)

            // run.py:89
            const char *const kSelectLatestRun = R"SQL(
                SELECT
                    rowid, ship_name, total_beacons_explored, nebula_count, run_start, hull_damaged, hull_repaired, total_beacons_explored_offset, bought_fuel, bought_missiles, bought_drone_parts, sector_tree_seed
                FROM runs
                ORDER BY run_end DESC
                LIMIT 1
            )SQL";
            // run.py:98
            const char *const kSelectRunById = R"SQL(
                SELECT
                    rowid, ship_name, total_beacons_explored, nebula_count, run_start, hull_damaged, hull_repaired, total_beacons_explored_offset, bought_fuel, bought_missiles, bought_drone_parts, sector_tree_seed
                FROM runs
                WHERE rowid = ?
                ORDER BY run_end DESC
                LIMIT 1
            )SQL";
            // run.py:137
            const char *const kSelectLastSector = R"SQL(
                SELECT rowid, hidden_crystal_world, sector_number FROM sectors
                WHERE
                    run_id = ?
                ORDER BY rowid DESC LIMIT 1
            )SQL";
            // run.py:153
            const char *const kSelectLastBeacon = R"SQL(
                SELECT rowid, enemy_ship_hostile, save_type, total_scrap_collected, scrap FROM beacons
                WHERE
                    run_id = ?
                ORDER BY insert_time DESC LIMIT 1
            )SQL";
            // run.py:183
            const char *const kSelectLastPlayerShip = R"SQL(
                SELECT hull, fuel, drone_parts, missiles FROM ships
                WHERE
                    run_id = ?
                    AND sector_id = ?
                    AND beacon_id = ?
                    AND player_ship = 1
                ORDER BY beacon_id DESC LIMIT 1
            )SQL";
            // run.py:203
            const char *const kSelectLastTwoBeacons = R"SQL(
                SELECT rowid, sector_id, store_present FROM beacons
                WHERE
                    run_id = ?
                ORDER BY insert_time DESC LIMIT 2
            )SQL";
            // run.py:219
            const char *const kCountScrapCollectors = R"SQL(
                SELECT COUNT(*) FROM inventory
                WHERE
                    run_id = ?
                    AND type = 'AUGMENT'
                    AND name = 'SCRAP_COLLECTOR'
                    AND removed = 0
                ORDER BY rowid DESC
            )SQL";
            // run.py:276
            const char *const kSelectResumableRun = R"SQL(
                SELECT rowid
                FROM runs
                WHERE
                    ship_name = ?
                    AND total_beacons_explored <= ?
                    AND sector_tree_seed = ?
                    AND resumed_run = 1
                ORDER BY run_start DESC
                LIMIT 1
            )SQL";
            // run.py:351
            const char *const kInsertRun = R"SQL(
                INSERT INTO runs
                    (profile_id, run_start, run_end, ship_name, ship_class, ship_variant, difficulty, total_ships_defeated, total_beacons_explored, total_scrap_collected, total_crew_hired, nebula_count, hull_damaged, hull_repaired, score, victory, comment, total_beacons_explored_offset, bought_fuel, bought_missiles, bought_drone_parts, sector_tree_seed)
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:419
            const char *const kUpdateRun = R"SQL(
                UPDATE runs SET
                    run_end = ?
                    , total_ships_defeated = ?
                    , total_beacons_explored = ?
                    , total_scrap_collected = ?
                    , total_crew_hired = ?
                    , nebula_count = ?
                    , hull_damaged = ?
                    , hull_repaired = ?
                    , score = ?
                    , total_beacons_explored_offset = ?
                    , bought_fuel = ?
                    , bought_missiles = ?
                    , bought_drone_parts = ?
                WHERE
                    run_start = ?
                    AND ship_name = ?
            )SQL";
            // run.py:460
            const char *const kSelectRunId = R"SQL(
                SELECT rowid FROM runs
                WHERE
                    run_start = ?
                    AND ship_name = ?
                ORDER BY run_end DESC LIMIT 1
            )SQL";
            // run.py:473
            const char *const kSelectFork = R"SQL(
                SELECT rowid, source_run_id, source_beacon_id, ship_name, sector_tree_seed
                FROM fork_tracking
                ORDER BY rowid DESC
                LIMIT 1
            )SQL";
            // run.py:483
            const char *const kUpdateRunFork = R"SQL(
                UPDATE runs
                SET
                    forked_from_run = ?
                    , fork_beacon = ?
                WHERE
                    rowid = ?
            )SQL";
            // run.py:494
            const char *const kDeleteForks = R"SQL(
                DELETE FROM fork_tracking
            )SQL";
            // run.py:507, 526
            const char *const kInsertSector = R"SQL(
                INSERT INTO sectors
                    (run_id, sector_tree_seed, sector_layout_seed, rebel_fleet_fudge, sector_number, hidden_crystal_world, sector_type, sector_id, sector_title)
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:546
            const char *const kSelectSectorId = R"SQL(
                SELECT rowid FROM sectors
                WHERE
                    run_id = ?
                    AND sector_number = ?
                    AND hidden_crystal_world = ?
                ORDER BY sector_number DESC LIMIT 1
            )SQL";
            // run.py:722
            const char *const kSelectInventory = R"SQL(
                SELECT rowid, run_id, type, name, removed, rm_sector_id, rm_beacon_id FROM inventory
                WHERE
                    run_id = ?
                    AND removed = FALSE
                ORDER BY type, name ASC
            )SQL";
            // run.py:857
            const char *const kInsertBeacon = R"SQL(
                INSERT INTO beacons
                    (
                        run_id
                        ,sector_id
                        ,insert_time
                        ,savefolder_name
                        ,savefile_name
                        ,save_type
                        ,jump_id
                        ,current_beacon_id
                        ,waiting
                        ,wait_event_seed
                        ,visit_count
                        ,bg_starscape_image_inner_path
                        ,bg_sprite_image_inner_path
                        ,bg_sprite_pos_x
                        ,bg_sprite_pos_y
                        ,bg_sprite_rotation
                        ,seen
                        ,enemy_present
                        ,enemy_ship_hostile
                        ,ship_event_id
                        ,auto_blueprint_id
                        ,ship_event_seed
                        ,fleet_presence
                        ,under_attack
                        ,store_present
                        ,rebel_fleet_offset
                        ,rebel_pursuit_mod
                        ,sector_hazard_visible
                        ,env_nebula_present
                        ,env_ion_storm_present
                        ,env_red_giant_present
                        ,env_pulsar_present
                        ,env_asb_present
                        ,env_asteroids_present
                        ,env_target
                        ,env_asteroids_stray_rock_ticks
                        ,env_asteroids_background_drift_ticks
                        ,env_asteroids_current_target
                        ,env_solar_flare_ticks
                        ,env_havoc_ticks
                        ,env_asb_ticks
                        ,surrender_event
                        ,escape_event
                        ,destruction_event
                        ,crew_kill_event
                        ,got_away_event
                        ,last_event
                        ,text_prompt
                        ,affected_crew_seed
                        ,choice_count
                        ,rebel_flagship_visible
                        ,rebel_flagship_hop
                        ,rebel_flagship_moving
                        ,rebel_flagship_retreating
                        ,rebel_flagship_base_turns
                        ,rebel_flagship_pending_stage
                        ,rebel_flagship_occupancy_count
                        ,autofire_setting
                        ,score
                        ,scrap
                        ,scrap_incremental_gain
                        ,scrap_incremental_loss
                        ,total_scrap_collected)
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:995
            const char *const kSelectBeaconId = R"SQL(
                SELECT rowid FROM beacons
                WHERE
                    run_id = ?
                    AND sector_id = ?
                    AND current_beacon_id = ?
                ORDER BY rowid DESC LIMIT 1
            )SQL";
            // run.py:1022
            const char *const kUpdateInventory = R"SQL(
                UPDATE inventory SET
                    removed = ?
                    , rm_sector_id = ?
                    , rm_beacon_id = ?
                WHERE
                    rowid = ?
            )SQL";
            // run.py:1040
            const char *const kInsertInventory = R"SQL(
                INSERT INTO inventory
                    (run_id, type, name, store_bought, add_sector_id, add_beacon_id, removed)
                VALUES (?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:1063
            const char *const kInsertPlayerShip = R"SQL(
                INSERT INTO ships
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,player_ship
                        ,blueprint_name
                        ,ship_name
                        ,gfx_name
                        ,hostile
                        ,jump_charge_ticks
                        ,jumping
                        ,jump_animation_ticks
                        ,hull
                        ,fuel
                        ,drone_parts
                        ,missiles
                        ,scrap
                        ,crew_count
                        ,power
                        ,o2_average
                        ,breach_count
                        ,crystal_lockdown_count
                        ,weapon_count
                        ,drone_count
                        ,augment_count
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:1124
            const char *const kSelectPlayerShipId = R"SQL(
                SELECT rowid FROM ships
                WHERE
                    run_id = ?
                    AND sector_id = ?
                    AND beacon_id = ?
                    AND player_ship = TRUE
                ORDER BY rowid DESC LIMIT 1
            )SQL";
            // run.py:1142
            const char *const kInsertEnemyShip = R"SQL(
                INSERT INTO ships
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,player_ship
                        ,blueprint_name
                        ,ship_name
                        ,gfx_name
                        ,hostile
                        ,jump_charge_ticks
                        ,jumping
                        ,jump_animation_ticks
                        ,hull
                        ,fuel
                        ,drone_parts
                        ,missiles
                        ,scrap
                        ,crew_count
                        ,power
                        ,o2_average
                        ,breach_count
                        ,crystal_lockdown_count
                        ,weapon_count
                        ,drone_count
                        ,augment_count
                        ,ai_surrendered
                        ,ai_escaping
                        ,ai_destroyed
                        ,ai_surrender_threshold
                        ,ai_escape_threshold
                        ,ai_escape_ticks
                        ,ai_stalemate_triggered
                        ,ai_stalemate_ticks
                        ,ai_boarding_attempts
                        ,ai_boarders_needed
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:1222
            const char *const kSelectEnemyShipId = R"SQL(
                SELECT rowid FROM ships
                WHERE
                    run_id = ?
                    AND sector_id = ?
                    AND beacon_id = ?
                    AND player_ship = FALSE
                ORDER BY rowid DESC LIMIT 1
            )SQL";
            // run.py:1244, 1347
            const char *const kInsertCrew = R"SQL(
                INSERT INTO crew
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,player_crew
                        ,name
                        ,race
                        ,male
                        ,sprite_x
                        ,sprite_y
                        ,boarding_drone
                        ,health
                        ,room_id
                        ,room_square
                        ,saved_room_id
                        ,saved_room_square
                        ,clone_ready
                        ,death_order
                        ,mind_controlled
                        ,skill_pilot
                        ,skill_engine
                        ,skill_shield
                        ,skill_weapon
                        ,skill_repair
                        ,skill_combat
                        ,mastery_pilot
                        ,mastery_engine
                        ,mastery_shield
                        ,mastery_weapon
                        ,mastery_repair
                        ,mastery_combat
                        ,repairs
                        ,combat_kills
                        ,pilot_evasions
                        ,jumps_survived
                        ,masteries_earned
                        ,stun_ticks
                        ,health_boost
                        ,clonebay_priority
                        ,damage_boost
                        ,universal_death_count
                        ,lockdown_recharge_ticks
                        ,lockdown_recharge_ticks_goal
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:1457
            const char *const kInsertStoreItem = R"SQL(
                INSERT INTO stores
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,fuel
                        ,missiles
                        ,drone_parts
                        ,item_type
                        ,item_name
                        ,item_available
                        ,extra_data
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:1503, 2478
            const char *const kInsertShields = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                        ,shields_layers
                        ,shields_energy_shield_layers
                        ,shields_energy_shield_max
                        ,shields_recharge_ticks
                        ,shields_drop_anim
                        ,shields_drop_anim_ticks
                        ,shields_raised_anim
                        ,shields_raised_anim_ticks
                        ,shields_energy_shield_anim
                        ,shields_energy_shield_anim_ticks
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?,?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:1579, 1635, 1691, 1747, 1809, 1865, 1919, 1975, 2029, 2155, 2566, 2628, 2688, 2750, 2818, 2878, 2936, 2998, 3056, 3196
            const char *const kInsertSystem = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:2091, 3124
            const char *const kInsertCloaking = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                        ,cloaking_cloak_ticks_goal
                        ,cloaking_cloak_ticks
                        ,cloaking_anim_ticks
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:2221, 3268
            const char *const kInsertBattery = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                        ,battery_active
                        ,battery_used_battery
                        ,battery_discharge_ticks
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:2283, 3336
            const char *const kInsertClonebay = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                        ,clonebay_build_ticks
                        ,clonebay_build_ticks_goal
                        ,clonebay_doom_ticks
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:2347, 3408
            const char *const kInsertMind = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                        ,mind_control_ticks
                        ,mind_control_ticks_goal
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:2407, 3470
            const char *const kInsertHacking = R"SQL(
                INSERT INTO systems
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,system
                        ,artillery_id
                        ,capacity
                        ,power
                        ,damaged_bars
                        ,ionized_bars
                        ,deionization_ticks
                        ,repair_progress
                        ,damage_progress
                        ,battery_power
                        ,hack_level
                        ,hacked
                        ,tempcapacity_cap
                        ,tempcapacity_loss
                        ,tempcapacity_divisor
                        ,hacking_target_system
                        ,hacking_drone_pod_visible
                        ,hacking_disruption_ticks
                        ,hacking_disruption_ticks_goal
                        ,hacking_disrupting
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:3553, 3711
            const char *const kInsertWeapon = R"SQL(
                INSERT INTO weapons
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,is_artillery
                        ,artillery_id
                        ,blueprint
                        ,armed
                        ,cooldown_ticks
                        ,cooldown_ticks_goal
                        ,sub_cooldown_ticks
                        ,sub_cooldown_ticks_goal
                        ,boost
                        ,charge
                        ,current_target_count
                        ,previous_target_count
                        ,autofire
                        ,fire_when_ready
                        ,target_id
                        ,protract_anim_ticks
                        ,firing
                        ,anim_charge
                        ,last_projectile_id
                        ,pending_projectile_count
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:3617, 3807
            const char *const kInsertArtillery = R"SQL(
                INSERT INTO weapons
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,is_artillery
                        ,artillery_id
                        ,cooldown_ticks
                        ,cooldown_ticks_goal
                        ,sub_cooldown_ticks
                        ,sub_cooldown_ticks_goal
                        ,boost
                        ,charge
                        ,current_target_count
                        ,previous_target_count
                        ,autofire
                        ,fire_when_ready
                        ,target_id
                        ,protract_anim_ticks
                        ,firing
                        ,anim_charge
                        ,last_projectile_id
                        ,pending_projectile_count
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:3905, 4145
            const char *const kInsertDrone = R"SQL(
                INSERT INTO drones
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,name
                        ,standalone
                        ,armed
                        ,player_controlled
                        ,body_x
                        ,body_y
                        ,body_room_id
                        ,body_room_square
                        ,health
                        ,deployed
                        ,armed_2
                        ,pod_mourning_ticks
                        ,pod_current_space
                        ,pod_destination_space
                        ,pod_current_position_x
                        ,pod_current_position_y
                        ,pod_previous_position_x
                        ,pod_previous_position_y
                        ,pod_goal_position_x
                        ,pod_goal_position_y
                        ,pod_next_target_x
                        ,pod_next_target_y
                        ,pod_buildup_ticks
                        ,pod_stationary_ticks
                        ,pod_cooldown_ticks
                        ,pod_orbit_angle
                        ,pod_turret_angle
                        ,pod_hops_to_live
                        ,pod_overload_ticks
                        ,pod_delta_position_x
                        ,pod_delta_position_y
                        ,pod_boarder_body_health
                        ,pod_boarder_body_x
                        ,pod_boarder_body_y
                        ,pod_boarder_body_room_id
                        ,pod_boarder_body_room_square
                        ,pod_hacking_attach_position_x
                        ,pod_hacking_attach_position_y
                        ,pod_combat_last_waypoint_x
                        ,pod_combat_last_waypoint_y
                        ,pod_combat_transit_ticks
                        ,pod_combat_exhaust_angle
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:4028, 4277
            const char *const kInsertHackingDrone = R"SQL(
                INSERT INTO drones
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,name
                        ,standalone
                        ,pod_mourning_ticks
                        ,pod_current_space
                        ,pod_destination_space
                        ,pod_current_position_x
                        ,pod_current_position_y
                        ,pod_previous_position_x
                        ,pod_previous_position_y
                        ,pod_goal_position_x
                        ,pod_goal_position_y
                        ,pod_next_target_x
                        ,pod_next_target_y
                        ,pod_buildup_ticks
                        ,pod_stationary_ticks
                        ,pod_cooldown_ticks
                        ,pod_orbit_angle
                        ,pod_turret_angle
                        ,pod_hops_to_live
                        ,pod_overload_ticks
                        ,pod_delta_position_x
                        ,pod_delta_position_y
                        ,pod_hacking_attach_position_x
                        ,pod_hacking_attach_position_y

                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:4396, 4548
            const char *const kInsertStandaloneDrone = R"SQL(
                INSERT INTO drones
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,ship_id
                        ,player_ship
                        ,name
                        ,standalone
                        ,pod_mourning_ticks
                        ,pod_current_space
                        ,pod_destination_space
                        ,pod_current_position_x
                        ,pod_current_position_y
                        ,pod_previous_position_x
                        ,pod_previous_position_y
                        ,pod_goal_position_x
                        ,pod_goal_position_y
                        ,pod_next_target_x
                        ,pod_next_target_y
                        ,pod_buildup_ticks
                        ,pod_stationary_ticks
                        ,pod_cooldown_ticks
                        ,pod_orbit_angle
                        ,pod_turret_angle
                        ,pod_hops_to_live
                        ,pod_overload_ticks
                        ,pod_delta_position_x
                        ,pod_delta_position_y
                        ,pod_boarder_body_health
                        ,pod_boarder_body_x
                        ,pod_boarder_body_y
                        ,pod_boarder_body_room_id
                        ,pod_boarder_body_room_square
                        ,pod_hacking_attach_position_x
                        ,pod_hacking_attach_position_y
                        ,pod_combat_last_waypoint_x
                        ,pod_combat_last_waypoint_y
                        ,pod_combat_transit_ticks
                        ,pod_combat_exhaust_angle
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:4704
            const char *const kInsertProjectile = R"SQL(
                INSERT INTO projectiles
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,type
                        ,current_position_x
                        ,current_position_y
                        ,previous_position_x
                        ,previous_position_y
                        ,speed
                        ,goal_position_x
                        ,goal_position_y
                        ,heading
                        ,owner_id
                        ,self_id
                        ,hull_damage
                        ,shield_piercing
                        ,fire_chance
                        ,breach_chance
                        ,ion_damage
                        ,system_damage
                        ,personnel_damage
                        ,hull_buster
                        ,damage_owner_id
                        ,damage_self_id
                        ,lockdown
                        ,crystal_shard
                        ,stun_chance
                        ,stun_amount
                        ,lifespan
                        ,destination_space
                        ,current_space
                        ,target_id
                        ,dead
                        ,death_anim_id
                        ,flight_anim_id
                        ,velocity_x
                        ,velocity_y
                        ,missed
                        ,hit_target
                        ,hit_solid_sound
                        ,hit_shield_sound
                        ,miss_sound
                        ,entry_angle
                        ,started_dying
                        ,passed_target
                        ,p_type
                        ,broadcast_target
                        ,laser_spin
                        ,bomb_fuse_ticks
                        ,bomb_arrived
                        ,beam_emission_end_x
                        ,beam_emission_end_y
                        ,beam_strafe_source_x
                        ,beam_strafe_source_y
                        ,beam_strafe_end_x
                        ,beam_strafe_end_y
                        ,beam_swath_end_x
                        ,beam_swath_end_y
                        ,beam_swath_start_x
                        ,beam_swath_start_y
                        ,beam_swath_length
                        ,beam_emission_angle
                        ,beam_from_drone_pod
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:4848, 4919
            const char *const kInsertRoom = R"SQL(
                INSERT INTO rooms
                    (
                        ship_id
                        ,room_id
                        ,o2
                        ,station_square
                        ,station_direction
                        ,tiles_x
                        ,tiles_y
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:4875, 4946
            const char *const kSelectRoomId = R"SQL(
                SELECT rowid FROM rooms
                WHERE
                    ship_id = ?
                ORDER BY rowid DESC LIMIT 1
            )SQL";
            // run.py:4891, 4960
            const char *const kInsertTile = R"SQL(
                INSERT INTO tiles
                    (
                        room_id
                        ,fire_health
                        ,ignition_progress
                        ,extinguishment_progress
                    )
                VALUES (?, ?, ?, ?)
            )SQL";
            // run.py:4992, 5019
            const char *const kInsertDoor = R"SQL(
                INSERT INTO doors
                    (
                        ship_id
                        ,current_max_health
                        ,health
                        ,nominal_health
                        ,open
                        ,walking_through
                    )
                VALUES (?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:5047
            const char *const kInsertQuest = R"SQL(
                INSERT INTO quests
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,distant
                        ,quest_event_id
                        ,quest_beacon_id
                    )
                VALUES (?, ?, ?, ?, ?, ?)
            )SQL";
            // run.py:5071
            const char *const kInsertDistantQuest = R"SQL(
                INSERT INTO quests
                    (
                        run_id
                        ,sector_id
                        ,beacon_id
                        ,distant
                        ,quest_event_id
                    )
                VALUES (?, ?, ?, ?, ?)
            )SQL";
            // run.py:5097, 5118
            const char *const kInsertBreach = R"SQL(
                INSERT INTO breaches
                    (
                        ship_id
                        ,breach_x
                        ,breach_y
                        ,breach_health
                    )
                VALUES (?, ?, ?, ?)
            )SQL";
            // run.py:5142, 5181
            const char *const kInsertLockdown = R"SQL(
                INSERT INTO lockdowns
                    (
                        ship_id
                        ,lockdown_x
                        ,lockdown_y
                        ,speed
                        ,goal_x_pos
                        ,goal_y_pos
                        ,arrived
                        ,done
                        ,lifetime
                        ,super_freeze
                        ,locking_room
                        ,anim_direction
                        ,shard_progress
                    )
                VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            )SQL";

            // database_init.py:14
            const char *const kCreateDbInfo = R"SQL(
        CREATE TABLE IF NOT EXISTS db_info
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,db_structure_version INTEGER NOT NULL
            ,db_create_date INTEGER NOT NULL
            ,db_original_structure_version INTEGER NOT NULL
        );
        )SQL";
            // database_init.py:26
            const char *const kSelectDbVersion = R"SQL(SELECT db_structure_version FROM db_info ORDER BY rowid DESC LIMIT 1)SQL";
            // database_init.py:31
            const char *const kInsertDbInfo = R"SQL(
            INSERT INTO db_info(db_structure_version, db_create_date, db_original_structure_version)
            VALUES (6, ?, 6)
            )SQL";
            // database_init.py:37
            const char *const kCreateProfiles = R"SQL(
        CREATE TABLE IF NOT EXISTS profiles
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,profile_name TEXT NOT NULL
            ,profile_note TEXT
        );
        )SQL";
            // database_init.py:47
            const char *const kSelectFirstProfile = R"SQL(SELECT rowid FROM profiles ORDER BY rowid ASC LIMIT 1)SQL";
            // database_init.py:51
            const char *const kInsertDefaultProfile = R"SQL(
            INSERT INTO profiles(profile_name, profile_note)
            VALUES ('Default', '')
            )SQL";
            // The tables, then the indexes (database_init.py:56-722).
            const char *const kCreateTables[] = {
            // database_init.py:56
            R"SQL(
        CREATE TABLE IF NOT EXISTS runs
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,profile_id INTEGER NOT NULL
            ,run_start TEXT NOT NULL
            ,run_end TEXT NOT NULL
            ,ship_name TEXT NOT NULL
            ,ship_class TEXT NOT NULL
            ,ship_variant TEXT NOT NULL
            ,difficulty TEXT NOT NULL
            ,total_ships_defeated INTEGER NOT NULL
            ,total_beacons_explored INTEGER NOT NULL
            ,total_scrap_collected INTEGER NOT NULL
            ,total_crew_hired INTEGER NOT NULL
            ,nebula_count INTEGER NOT NULL
            ,hull_damaged INTEGER NOT NULL
            ,hull_repaired INTEGER NOT NULL
            ,score INTEGER NOT NULL
            ,victory BOOLEAN
            ,comment TEXT
            ,total_beacons_explored_offset INTEGER
            ,bought_fuel INTEGER
            ,bought_missiles INTEGER
            ,bought_drone_parts INTEGER
            ,resumed_run INTEGER DEFAULT 0
            ,sector_tree_seed INTEGER
            ,forked_from_run INTEGER
            ,fork_beacon INTEGER
            ,FOREIGN KEY (profile_id) REFERENCES profiles(rowid) ON DELETE CASCADE
        );
        )SQL",
            // database_init.py:89
            R"SQL(
        CREATE TABLE IF NOT EXISTS sectors
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_tree_seed INTEGER NOT NULL
            ,sector_layout_seed INTEGER NOT NULL
            ,rebel_fleet_fudge INTEGER NOT NULL
            ,sector_number INTEGER NOT NULL
            ,hidden_crystal_world BOOLEAN NOT NULL
            ,sector_type TEXT NOT NULL
            ,sector_id TEXT NOT NULL
            ,sector_title TEXT NOT NULL
            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:106
            R"SQL(
        CREATE TABLE IF NOT EXISTS beacons
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,insert_time TEXT NOT NULL
            ,savefolder_name TEXT NOT NULL
            ,savefile_name TEXT NOT NULL
            ,save_type TEXT NOT NULL
            ,jump_id INTEGER NOT NULL
            ,current_beacon_id INTEGER NOT NULL
            ,waiting BOOLEAN NOT NULL
            ,wait_event_seed INTEGER NOT NULL
            ,visit_count INTEGER NOT NULL
            ,bg_starscape_image_inner_path TEXT
            ,bg_sprite_image_inner_path TEXT
            ,bg_sprite_pos_x INTEGER
            ,bg_sprite_pos_y INTEGER
            ,bg_sprite_rotation INTEGER
            ,seen BOOLEAN NOT NULL
            ,enemy_present BOOLEAN NOT NULL
            ,enemy_ship_hostile BOOLEAN NOT NULL
            ,ship_event_id TEXT
            ,auto_blueprint_id TEXT
            ,ship_event_seed INTEGER
            ,fleet_presence BOOLEAN NOT NULL
            ,under_attack BOOLEAN NOT NULL
            ,store_present BOOLEAN NOT NULL
            ,rebel_fleet_offset INTEGER NOT NULL
            ,rebel_pursuit_mod INTEGER NOT NULL
            ,sector_hazard_visible BOOLEAN NOT NULL
            ,env_nebula_present BOOLEAN NOT NULL
            ,env_ion_storm_present BOOLEAN NOT NULL
            ,env_red_giant_present BOOLEAN NOT NULL
            ,env_pulsar_present BOOLEAN NOT NULL
            ,env_asb_present BOOLEAN NOT NULL
            ,env_asteroids_present BOOLEAN NOT NULL
            ,env_target TEXT
            ,env_asteroids_stray_rock_ticks INTEGER
            ,env_asteroids_background_drift_ticks INTEGER
            ,env_asteroids_current_target INTEGER
            ,env_solar_flare_ticks INTEGER
            ,env_havoc_ticks INTEGER
            ,env_asb_ticks INTEGER
            ,surrender_event TEXT
            ,escape_event TEXT
            ,destruction_event TEXT
            ,crew_kill_event TEXT
            ,got_away_event TEXT
            ,last_event TEXT
            ,text_prompt TEXT
            ,affected_crew_seed INTEGER NOT NULL
            ,choice_count INTEGER NOT NULL
            ,rebel_flagship_visible BOOLEAN NOT NULL
            ,rebel_flagship_hop INTEGER NOT NULL
            ,rebel_flagship_moving BOOLEAN NOT NULL
            ,rebel_flagship_retreating BOOLEAN NOT NULL
            ,rebel_flagship_base_turns INTEGER NOT NULL
            ,rebel_flagship_pending_stage INTEGER
            ,rebel_flagship_occupancy_count INTEGER
            ,autofire_setting BOOLEAN NOT NULL
            ,score INTEGER
            ,scrap INTEGER
            ,scrap_incremental_gain INTEGER
            ,scrap_incremental_loss INTEGER
            ,total_scrap_collected INTEGER

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:179
            R"SQL(
        CREATE TABLE IF NOT EXISTS inventory
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,type TEXT NOT NULL
            ,name TEXT NOT NULL
            ,store_bought BOOLEAN NOT NULL
            ,add_sector_id INTEGER NOT NULL
            ,add_beacon_id INTEGER NOT NULL
            ,removed INTEGER NOT NULL
            ,rm_sector_id INTEGER
            ,rm_beacon_id INTEGER
            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (add_sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (add_beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (rm_sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (rm_beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:200
            R"SQL(
        CREATE TABLE IF NOT EXISTS ships
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,player_ship INTEGER NOT NULL
            ,blueprint_name TEXT NOT NULL
            ,ship_name TEXT NOT NULL
            ,gfx_name TEXT NOT NULL
            ,hostile INTEGER NOT NULL
            ,jump_charge_ticks INTEGER NOT NULL
            ,jumping BOOLEAN NOT NULL
            ,jump_animation_ticks INTEGER NOT NULL
            ,hull INTEGER NOT NULL
            ,fuel INTEGER NOT NULL
            ,drone_parts INTEGER NOT NULL
            ,missiles INTEGER NOT NULL
            ,scrap INTEGER NOT NULL
            ,crew_count INTEGER NOT NULL
            ,power INTEGER NOT NULL
            ,o2_average INTEGER NOT NULL
            ,breach_count INTEGER NOT NULL
            ,crystal_lockdown_count INTEGER NOT NULL
            ,weapon_count INTEGER NOT NULL
            ,drone_count INTEGER NOT NULL
            ,augment_count INTEGER NOT NULL
            ,ai_surrendered BOOLEAN
            ,ai_escaping BOOLEAN
            ,ai_destroyed BOOLEAN
            ,ai_surrender_threshold INTEGER 
            ,ai_escape_threshold INTEGER 
            ,ai_escape_ticks INTEGER 
            ,ai_stalemate_triggered BOOLEAN
            ,ai_stalemate_ticks INTEGER 
            ,ai_boarding_attempts INTEGER 
            ,ai_boarders_needed INTEGER 

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:246
            R"SQL(
        CREATE TABLE IF NOT EXISTS crew
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,ship_id INTEGER NOT NULL
            ,player_ship BOOLEAN NOT NULL
            ,player_crew BOOLEAN NOT NULL
            ,name TEXT NOT NULL
            ,race TEXT NOT NULL
            ,male BOOLEAN NOT NULL
            ,sprite_x INTEGER NOT NULL
            ,sprite_y INTEGER NOT NULL
            ,boarding_drone BOOLEAN NOT NULL
            ,health INTEGER NOT NULL
            ,room_id INTEGER NOT NULL
            ,room_square INTEGER NOT NULL
            ,saved_room_id INTEGER NOT NULL
            ,saved_room_square INTEGER NOT NULL
            ,clone_ready INTEGER NOT NULL
            ,death_order INTEGER NOT NULL
            ,mind_controlled BOOLEAN NOT NULL
            ,skill_pilot INTEGER NOT NULL
            ,skill_engine INTEGER NOT NULL
            ,skill_shield INTEGER NOT NULL
            ,skill_weapon INTEGER NOT NULL
            ,skill_repair INTEGER NOT NULL
            ,skill_combat INTEGER NOT NULL
            ,mastery_pilot INTEGER NOT NULL
            ,mastery_engine INTEGER NOT NULL
            ,mastery_shield INTEGER NOT NULL
            ,mastery_weapon INTEGER NOT NULL
            ,mastery_repair INTEGER NOT NULL
            ,mastery_combat INTEGER NOT NULL
            ,repairs INTEGER NOT NULL
            ,combat_kills INTEGER NOT NULL
            ,pilot_evasions INTEGER NOT NULL
            ,jumps_survived INTEGER NOT NULL
            ,masteries_earned INTEGER NOT NULL
            ,stun_ticks INTEGER NOT NULL
            ,health_boost INTEGER NOT NULL
            ,clonebay_priority INTEGER NOT NULL
            ,damage_boost INTEGER NOT NULL
            ,universal_death_count INTEGER NOT NULL
            ,lockdown_recharge_ticks INTEGER
            ,lockdown_recharge_ticks_goal INTEGER
            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:301
            R"SQL(
        CREATE TABLE IF NOT EXISTS stores
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,fuel INTEGER NOT NULL
            ,missiles INTEGER NOT NULL
            ,drone_parts INTEGER NOT NULL
            ,item_type TEXT NOT NULL
            ,item_name TEXT NOT NULL
            ,item_available BOOLEAN NOT NULL
            ,extra_data INTEGER
            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:321
            R"SQL(
        CREATE TABLE IF NOT EXISTS systems
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,ship_id INTEGER NOT NULL
            ,player_ship BOOLEAN NOT NULL
            ,system TEXT NOT NULL
            ,artillery_id INTEGER
            ,capacity INTEGER NOT NULL
            ,power INTEGER
            ,damaged_bars INTEGER
            ,ionized_bars INTEGER
            ,deionization_ticks INTEGER
            ,repair_progress INTEGER
            ,damage_progress INTEGER
            ,battery_power INTEGER
            ,hack_level INTEGER
            ,hacked BOOLEAN
            ,tempcapacity_cap INTEGER
            ,tempcapacity_loss INTEGER
            ,tempcapacity_divisor INTEGER
            ,clonebay_build_ticks INTEGER
            ,clonebay_build_ticks_goal INTEGER
            ,clonebay_doom_ticks INTEGER
            ,battery_active INTEGER
            ,battery_used_battery INTEGER
            ,battery_discharge_ticks INTEGER
            ,cloaking_cloak_ticks_goal INTEGER
            ,cloaking_cloak_ticks INTEGER
            ,cloaking_anim_ticks INTEGER
            ,shields_layers INTEGER
            ,shields_energy_shield_layers INTEGER
            ,shields_energy_shield_max INTEGER
            ,shields_recharge_ticks INTEGER
            ,shields_drop_anim BOOLEAN
            ,shields_drop_anim_ticks INTEGER
            ,shields_raised_anim BOOLEAN
            ,shields_raised_anim_ticks INTEGER
            ,shields_energy_shield_anim BOOLEAN
            ,shields_energy_shield_anim_ticks BOOLEAN
            ,hacking_target_system TEXT
            ,hacking_drone_pod_visible BOOLEAN
            ,hacking_disruption_ticks INTEGER
            ,hacking_disruption_ticks_goal INTEGER
            ,hacking_disrupting INTEGER
            ,mind_control_ticks INTEGER
            ,mind_control_ticks_goal INTEGER

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:380
            R"SQL(
        CREATE TABLE IF NOT EXISTS weapons
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,ship_id INTEGER NOT NULL
            ,player_ship BOOLEAN NOT NULL
            ,is_artillery BOOLEAN NOT NULL
            ,artillery_id INTEGER
            ,blueprint TEXT
            ,armed BOOLEAN
            ,cooldown_ticks INTEGER NOT NULL
            ,cooldown_ticks_goal INTEGER NOT NULL
            ,sub_cooldown_ticks INTEGER NOT NULL
            ,sub_cooldown_ticks_goal INTEGER NOT NULL
            ,boost INTEGER NOT NULL
            ,charge INTEGER NOT NULL
            ,current_target_count INTEGER NOT NULL
            ,previous_target_count INTEGER NOT NULL
            ,autofire BOOLEAN NOT NULL
            ,fire_when_ready BOOLEAN NOT NULL
            ,target_id INTEGER NOT NULL
            ,protract_anim_ticks INTEGER NOT NULL
            ,firing BOOLEAN NOT NULL
            ,anim_charge BOOLEAN NOT NULL
            ,last_projectile_id INTEGER NOT NULL
            ,pending_projectile_count INTEGER NOT NULL

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:418
            R"SQL(
        CREATE TABLE IF NOT EXISTS drones
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,ship_id INTEGER NOT NULL
            ,player_ship BOOLEAN NOT NULL
            ,name TEXT NOT NULL
            ,standalone BOOLEAN NOT NULL
            ,armed BOOLEAN 
            ,player_controlled BOOLEAN 
            ,body_x INTEGER 
            ,body_y INTEGER 
            ,body_room_id INTEGER 
            ,body_room_square INTEGER 
            ,health INTEGER 
            ,deployed BOOLEAN
            ,armed_2 BOOLEAN
            ,pod_mourning_ticks INTEGER
            ,pod_current_space INTEGER
            ,pod_destination_space INTEGER
            ,pod_current_position_x INTEGER
            ,pod_current_position_y INTEGER
            ,pod_previous_position_x INTEGER
            ,pod_previous_position_y INTEGER
            ,pod_goal_position_x INTEGER
            ,pod_goal_position_y INTEGER
            ,pod_next_target_x INTEGER
            ,pod_next_target_y INTEGER
            ,pod_buildup_ticks INTEGER
            ,pod_stationary_ticks INTEGER
            ,pod_cooldown_ticks INTEGER
            ,pod_orbit_angle INTEGER
            ,pod_turret_angle INTEGER
            ,pod_hops_to_live INTEGER
            ,pod_overload_ticks INTEGER
            ,pod_delta_position_x INTEGER
            ,pod_delta_position_y INTEGER
            ,pod_boarder_body_health INTEGER
            ,pod_boarder_body_x INTEGER
            ,pod_boarder_body_y INTEGER
            ,pod_boarder_body_room_id INTEGER
            ,pod_boarder_body_room_square INTEGER
            ,pod_hacking_attach_position_x INTEGER
            ,pod_hacking_attach_position_y INTEGER
            ,pod_combat_last_waypoint_x INTEGER
            ,pod_combat_last_waypoint_y INTEGER
            ,pod_combat_transit_ticks INTEGER
            ,pod_combat_exhaust_angle INTEGER

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:478
            R"SQL(
        CREATE TABLE IF NOT EXISTS projectiles
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,type TEXT NOT NULL
            ,current_position_x INTEGER NOT NULL
            ,current_position_y INTEGER NOT NULL
            ,previous_position_x INTEGER NOT NULL
            ,previous_position_y INTEGER NOT NULL
            ,speed INTEGER NOT NULL
            ,goal_position_x INTEGER NOT NULL
            ,goal_position_y INTEGER NOT NULL
            ,heading INTEGER NOT NULL
            ,owner_id INTEGER NOT NULL
            ,self_id INTEGER NOT NULL
            ,hull_damage INTEGER NOT NULL
            ,shield_piercing INTEGER NOT NULL
            ,fire_chance INTEGER NOT NULL
            ,breach_chance INTEGER NOT NULL
            ,ion_damage INTEGER NOT NULL
            ,system_damage INTEGER NOT NULL
            ,personnel_damage INTEGER NOT NULL
            ,hull_buster BOOLEAN NOT NULL
            ,damage_owner_id INTEGER NOT NULL
            ,damage_self_id INTEGER NOT NULL
            ,lockdown BOOLEAN NOT NULL
            ,crystal_shard BOOLEAN NOT NULL
            ,stun_chance INTEGER NOT NULL
            ,stun_amount INTEGER NOT NULL
            ,lifespan INTEGER NOT NULL
            ,destination_space INTEGER NOT NULL
            ,current_space INTEGER NOT NULL
            ,target_id INTEGER NOT NULL
            ,dead BOOLEAN NOT NULL
            ,death_anim_id TEXT NOT NULL
            ,flight_anim_id TEXT NOT NULL
            ,velocity_x INTEGER NOT NULL
            ,velocity_y INTEGER NOT NULL
            ,missed BOOLEAN NOT NULL
            ,hit_target BOOLEAN NOT NULL
            ,hit_solid_sound TEXT NOT NULL
            ,hit_shield_sound TEXT NOT NULL
            ,miss_sound TEXT NOT NULL
            ,entry_angle INTEGER NOT NULL
            ,started_dying BOOLEAN NOT NULL
            ,passed_target BOOLEAN NOT NULL
            ,p_type INTEGER NOT NULL
            ,broadcast_target BOOLEAN NOT NULL
            ,laser_spin INTEGER
            ,bomb_fuse_ticks INTEGER
            ,bomb_arrived INTEGER
            ,beam_emission_end_x INTEGER
            ,beam_emission_end_y INTEGER
            ,beam_strafe_source_x INTEGER
            ,beam_strafe_source_y INTEGER
            ,beam_strafe_end_x INTEGER
            ,beam_strafe_end_y INTEGER
            ,beam_swath_end_x INTEGER
            ,beam_swath_end_y INTEGER
            ,beam_swath_start_x INTEGER
            ,beam_swath_start_y INTEGER
            ,beam_swath_length INTEGER
            ,beam_emission_angle INTEGER
            ,beam_from_drone_pod BOOLEAN

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:554
            R"SQL(
        CREATE TABLE IF NOT EXISTS rooms
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,room_id INTEGER NOT NULL
            ,ship_id INTEGER NOT NULL
            ,o2 INTEGER NOT NULL
            ,station_square INTEGER
            ,station_direction TEXT
            ,tiles_x INTEGER NOT NULL
            ,tiles_y INTEGER NOT NULL

            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:572
            R"SQL(
        CREATE TABLE IF NOT EXISTS tiles
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,room_id INTEGER NOT NULL
            ,fire_health INTEGER NOT NULL
            ,ignition_progress INTEGER NOT NULL
            ,extinguishment_progress INTEGER NOT NULL

            ,FOREIGN KEY (room_id) REFERENCES rooms(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:588
            R"SQL(
        CREATE TABLE IF NOT EXISTS doors
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,ship_id INTEGER NOT NULL
            ,current_max_health INTEGER NOT NULL
            ,health INTEGER NOT NULL
            ,nominal_health INTEGER NOT NULL
            ,open BOOLEAN NOT NULL
            ,walking_through BOOLEAN NOT NULL

            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:606
            R"SQL(
        CREATE TABLE IF NOT EXISTS quests
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,run_id INTEGER NOT NULL
            ,sector_id INTEGER NOT NULL
            ,beacon_id INTEGER NOT NULL
            ,distant INTEGER NOT NULL
            ,quest_event_id TEXT NOT NULL
            ,quest_beacon_id INTEGER

            ,FOREIGN KEY (run_id) REFERENCES runs(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (sector_id) REFERENCES sectors(rowid) ON DELETE CASCADE
            ,FOREIGN KEY (beacon_id) REFERENCES beacons(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:626
            R"SQL(
        CREATE TABLE IF NOT EXISTS breaches
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,ship_id INTEGER NOT NULL
            ,breach_x INTEGER NOT NULL
            ,breach_y INTEGER NOT NULL
            ,breach_health INTEGER NOT NULL

            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:640
            R"SQL(
        CREATE TABLE IF NOT EXISTS lockdowns
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,ship_id INTEGER NOT NULL
            ,lockdown_x INTEGER NOT NULL
            ,lockdown_y INTEGER NOT NULL
            ,speed INTEGER NOT NULL
            ,goal_x_pos INTEGER NOT NULL
            ,goal_y_pos INTEGER NOT NULL
            ,arrived BOOLEAN NOT NULL
            ,done BOOLEAN NOT NULL
            ,lifetime INTEGER NOT NULL
            ,super_freeze BOOLEAN NOT NULL
            ,locking_room INTEGER NOT NULL
            ,anim_direction INTEGER NOT NULL
            ,shard_progress INTEGER NOT NULL

            ,FOREIGN KEY (ship_id) REFERENCES ships(rowid) ON DELETE CASCADE
        );
    )SQL",
            // database_init.py:663
            R"SQL(
        CREATE TABLE IF NOT EXISTS fork_tracking
        (
            rowid INTEGER PRIMARY KEY AUTOINCREMENT
            ,source_run_id INTEGER NOT NULL
            ,source_beacon_id INTEGER NOT NULL
            ,ship_name TEXT NOT NULL
            ,sector_tree_seed INTEGER NOT NULL
        );
    )SQL",
            // database_init.py:674
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_crew_1
            ON crew(beacon_id);
        )SQL",
            // database_init.py:679
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_weapons_1
            ON weapons(ship_id);
        )SQL",
            // database_init.py:684
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_drones_1
            ON drones(ship_id);
        )SQL",
            // database_init.py:689
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_inventory_1
            ON inventory(run_id);
        )SQL",
            // database_init.py:694
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_sectors_1
            ON sectors(run_id);
        )SQL",
            // database_init.py:699
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_ships_1
            ON ships(beacon_id);
        )SQL",
            // database_init.py:704
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_ships_2
            ON ships(run_id);
        )SQL",
            // database_init.py:709
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_stores_1
            ON stores(beacon_id);
        )SQL",
            // database_init.py:714
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_systems_1
            ON systems(ship_id);
        )SQL",
            // database_init.py:719
            R"SQL(
        CREATE INDEX IF NOT EXISTS index_beacons_1
            ON beacons(run_id);
        )SQL",
            };
        }

        // Run's attributes (run.py:13-78), and what Process works with.
        struct Tracker::State
        {
            State(Db &db, std::string &error) : db(db), error(error) { InitializeExtra(); }

            Db &db;
            std::string &error;

            // run.py:18-35 (__init__)
            Value lastShipName;   // None until a run is known
            bool newDb = false;
            int64_t lastTotalBeaconsExplored = 100000;
            bool newRun = false, newBeacon = false;
            std::string beaconType = "explore", savefileAppend = "Explore";
            int64_t playerShipId = -1;
            Value enemyShipId;   // None, or the enemy ship's rowid
            Value lastSectorTreeSeed = Int(0);

            // run.py:44-78 (initialize_extra)
            int64_t runId, sectorId, lastSectorId, lastRunId;
            Value lastSector;
            int64_t lastNebulaCount, beaconId, lastBeaconId;
            Value currentBeaconId, lastHiddenCrystalWorld, lastEnemyPresent;
            std::string folderName, fileName;
            bool beaconHasAggressiveShip, lastBeaconHasAggressiveShip;
            Value ionStorm;
            bool nebulaPresent;
            Value lastStorePresent;
            int64_t lastPlayerHull, hullDamaged, hullRepaired, totalBeaconsExploredOffset, lastTotalScrapCollected;
            int64_t lastScrap, boughtFuel, boughtMissiles, boughtDroneParts, lastFuel, lastMissiles, lastDroneParts;
            int64_t lastScrapRecoveryArms;

            // Set by a new run or restore_state (run_start, run_end, ship_info), and per poll (score).
            std::string runStart, runEnd, shipClass, shipVariant;
            int64_t score = 0;

            void InitializeExtra()
            {
                runId = -1;
                sectorId = -1;
                lastSectorId = -1;
                lastRunId = -2;
                lastSector = Int(-1);
                lastNebulaCount = 0;
                beaconId = -1;
                lastBeaconId = -1;
                currentBeaconId = Int(-1);
                lastHiddenCrystalWorld = Bool(false);
                lastEnemyPresent = Bool(false);
                folderName = "";
                fileName = "";
                beaconHasAggressiveShip = false;
                lastBeaconHasAggressiveShip = false;
                ionStorm = Bool(false);
                nebulaPresent = false;
                lastStorePresent = Bool(false);
                lastPlayerHull = 30;
                hullDamaged = 0;
                hullRepaired = 0;
                totalBeaconsExploredOffset = 0;
                beaconType = "explore";
                lastTotalScrapCollected = 0;
                lastScrap = 0;
                boughtFuel = 0;
                boughtMissiles = 0;
                boughtDroneParts = 0;
                lastFuel = -1;
                lastMissiles = -1;
                lastDroneParts = -1;
                lastScrapRecoveryArms = 0;
            }

            bool Exec(const char *sql, const Row &params, int line)
            {
                if (db.Exec(sql, params)) return true;
                error = "run.py:" + Decimal(line) + ": " + db.Error();
                return false;
            }

            // A query's rows (fetchall()).
            bool Query(const char *sql, const Row &params, int line, std::vector<Row> &rows)
            {
                if (db.Query(sql, params, rows)) return true;
                error = "run.py:" + Decimal(line) + ": " + db.Error();
                return false;
            }

            // A query's first row, if any (fetchone()).
            bool QueryOne(const char *sql, const Row &params, int line, Row &row, bool &found)
            {
                std::vector<Row> rows;
                if (!Query(sql, params, line, rows)) return false;
                found = !rows.empty();
                if (found) row = rows[0];
                return true;
            }

            bool RestoreState(const Value &id);
            bool Process(const Value &save, const std::string &now, const SectorInfo &sector);
            bool WriteBeacon(const Value &save);
            bool WriteShipRows(const Value &save);
            bool WriteSystems(const Value &ship, const Value &shipId, bool player);
            bool WriteWeapons(const Value &ship, const Value &shipId, bool player);
            bool WriteDrones(const Value &ship, const Value &shipId, bool player);
            bool WriteStandaloneDrones(const Value &ship, const Value &shipId, bool player);
            bool WriteRooms(const Value &ship, const Value &shipId, bool player);
        };

        // restore_state (run.py:84-240): the run with the latest run_end, or the run `id`, and its last sector,
        // beacon, player ship and inventory.
        bool Tracker::State::RestoreState(const Value &id)
        {
            Row row;
            bool found = false;
            if (id.IsNone())
            {
                if (!QueryOne(kSelectLatestRun, Row(), 89, row, found)) return false;
            }
            else if (!QueryOne(kSelectRunById, {id}, 98, row, found)) return false;
            if (found)
            {
                runId = row[0].AsInt();
                lastShipName = row[1];
                lastTotalBeaconsExplored = row[2].AsInt();
                lastNebulaCount = row[3].AsInt();
                runStart = row[4].AsText();
                hullDamaged = row[5].AsInt();
                hullRepaired = row[6].AsInt();
                totalBeaconsExploredOffset = row[7].AsInt();
                // (run.py:123-128: None as 0)
                boughtFuel = row[8].AsInt();
                boughtMissiles = row[9].AsInt();
                boughtDroneParts = row[10].AsInt();
                lastSectorTreeSeed = row[11];
            }
            else
            {
                newDb = true;
            }
            lastRunId = runId;

            // run.py:137-150: the last sector (a crystal world's included)
            if (!QueryOne(kSelectLastSector, {Int(runId)}, 137, row, found)) return false;
            if (found)
            {
                sectorId = row[0].AsInt();
                lastHiddenCrystalWorld = row[1];
                lastSector = row[2];
            }

            // run.py:153-180: the latest beacon row
            if (!QueryOne(kSelectLastBeacon, {Int(runId)}, 153, row, found)) return false;
            if (found)
            {
                beaconId = row[0].AsInt();
                lastBeaconHasAggressiveShip = row[1].Truthy();
                beaconType = row[2].AsText();
                lastTotalScrapCollected = row[3].AsInt();
                lastScrap = row[4].AsInt();
            }
            if (beaconType == "explore") savefileAppend = "Explore";
            else if (beaconType == "fight") savefileAppend = "Fight";
            else if (beaconType == "post_fight") savefileAppend = "Post-Fight";
            else if (beaconType == "store") savefileAppend = "Store";
            else savefileAppend = "custom";

            // run.py:183-200: the player ship at that beacon
            if (!QueryOne(kSelectLastPlayerShip, {Int(runId), Int(sectorId), Int(beaconId)}, 183, row, found)) return false;
            if (found)
            {
                lastPlayerHull = row[0].AsInt();
                lastFuel = row[1].AsInt();
                lastDroneParts = row[2].AsInt();
                lastMissiles = row[3].AsInt();
            }

            // run.py:203-215
            std::vector<Row> rows;
            if (!Query(kSelectLastTwoBeacons, {Int(runId)}, 203, rows)) return false;
            if (!rows.empty())
            {
                lastBeaconId = rows[0][0].AsInt();
                lastSectorId = rows[0][1].AsInt();
                lastStorePresent = Bool(rows[0][2].Truthy());
            }

            // run.py:218-234: the scrap recovery arms owned
            if (!QueryOne(kCountScrapCollectors, {Int(runId)}, 219, row, found)) return false;
            lastScrapRecoveryArms = found ? row[0].AsInt() : 0;
            return true;
        }

        // process (run.py:246-5251) for one poll.
        bool Tracker::State::Process(const Value &save, const std::string &now, const SectorInfo &sector)
        {
            // run.py:250-255
            newDb = false;
            newRun = false;
            newBeacon = false;
            playerShipId = -1;
            enemyShipId = Null();

            // (run.py:257-263: no connection and no init_db here: the caller's database, made by CreateSchema.)
            const Value &ps = save["player_ship"];
            const std::string difficulty = save["difficulty"].kind == Value::Kind::Text ? save["difficulty"].s : "";

            if (lastShipName.IsNone() && !RestoreState(Null())) return false;

            // run.py:269-294: another run's save: a resumable run of Hindsight's UI (none in Rewind's database), or a
            // new run
            if (!PyEq(lastShipName, save["ship_name"]) || lastTotalBeaconsExplored > save["total_beacons_explored"].AsInt()
                || !PyEq(lastSectorTreeSeed, save["sector_tree_seed"]))
            {
                Row row;
                bool found = false;
                if (!QueryOne(kSelectResumableRun, {save["ship_name"], save["total_beacons_explored"], save["sector_tree_seed"]},
                              276, row, found))
                    return false;
                if (!found) newRun = true;
                else if (!RestoreState(row[0])) return false;
            }

            // run.py:297-311: the score, (scrap + 10 x beacons + 20 x ships) x 1, 1.25 or 1.5 rounded down: run.py's
            // round(x) - 1 where round() went up is math.floor for x >= 0 (exact here: x < 2^53)
            const int64_t points = save["total_scrap_collected"].AsInt() + save["total_beacons_explored"].AsInt() * 10
                                   + save["total_ships_defeated"].AsInt() * 20;
            if (difficulty == "normal") score = (int64_t)std::floor((double)points * 1.25);
            else if (difficulty == "hard") score = (int64_t)std::floor((double)points * 1.5);
            else score = points;

            // run.py:314-317
            const int64_t hull = ps["hull"].AsInt();
            if (lastPlayerHull > hull) hullDamaged = hullDamaged + lastPlayerHull - hull;
            else if (lastPlayerHull < hull) hullRepaired = hullRepaired - lastPlayerHull + hull;

            if (newRun)
            {
                // run.py:327-383
                InitializeExtra();
                ShipClass(save["blueprint_name"], shipClass, shipVariant);
                runStart = now;
                runEnd = runStart;
                if (difficulty == "hard") lastScrap = 0;
                else if (difficulty == "normal") lastScrap = 10;
                else if (difficulty == "easy") lastScrap = 30;
                lastFuel = ps["fuel"].AsInt();
                lastMissiles = ps["missiles"].AsInt();
                lastDroneParts = ps["drone_parts"].AsInt();
                boughtFuel = 0;
                boughtMissiles = 0;
                boughtDroneParts = 0;
                if (!Exec(kInsertRun,
                          {Int(1), Text(runStart), Text(runEnd), save["ship_name"], Text(shipClass), Text(shipVariant),
                           save["difficulty"], save["total_ships_defeated"], save["total_beacons_explored"],
                           save["total_scrap_collected"], save["total_crew_hired"], save["nebula_count"], Int(hullDamaged),
                           Int(hullRepaired), Int(score), Bool(false), Text(""), Int(0), Int(boughtFuel),
                           Int(boughtMissiles), Int(boughtDroneParts), save["sector_tree_seed"]},
                          351))
                    return false;
                lastShipName = save["ship_name"];
                newBeacon = true;
            }
            else
            {
                // run.py:387-406: a beacon row when the ship jumped, a fight began or ended, a store opened or
                // closed, or the run, sector or crystal world changed
                beaconHasAggressiveShip = IsTrue(save["enemy_present"]) && IsTrue(save["enemy_ship"]["hostile"]);
                const Value &beacon = save["beacons"][Index(save["current_beacon_id"])];
                const int64_t explored = save["total_beacons_explored"].AsInt();
                if (lastTotalBeaconsExplored < explored
                    || (beaconHasAggressiveShip != lastBeaconHasAggressiveShip && lastTotalBeaconsExplored == explored)
                    || (!PyEq(lastStorePresent, beacon["store_present"]) && lastTotalBeaconsExplored == explored)
                    || lastRunId != runId || !PyEq(lastSector, save["sector"])
                    || !PyEq(lastHiddenCrystalWorld, save["hidden_crystal_world"]))
                    newBeacon = true;

                // run.py:408-417: what was bought at the store the last beacon row had
                if (IsTrue(lastStorePresent) && newBeacon)
                {
                    const int64_t fuel = ps["fuel"].AsInt(), missiles = ps["missiles"].AsInt();
                    const int64_t parts = ps["drone_parts"].AsInt();
                    if (lastFuel <= fuel && explored > lastTotalBeaconsExplored) boughtFuel = boughtFuel + fuel - lastFuel + 1;
                    else if (lastFuel < fuel && explored == lastTotalBeaconsExplored) boughtFuel = boughtFuel + fuel - lastFuel;
                    if (lastMissiles < missiles) boughtMissiles = boughtMissiles + missiles - lastMissiles;
                    if (lastDroneParts < parts) boughtDroneParts = boughtDroneParts + parts - lastDroneParts;
                }
                runEnd = now;
                if (!Exec(kUpdateRun,
                          {Text(runEnd), save["total_ships_defeated"], save["total_beacons_explored"],
                           save["total_scrap_collected"], save["total_crew_hired"], save["nebula_count"], Int(hullDamaged),
                           Int(hullRepaired), Int(score), Int(totalBeaconsExploredOffset), Int(boughtFuel),
                           Int(boughtMissiles), Int(boughtDroneParts), Text(runStart), save["ship_name"]},
                          419))
                    return false;
            }

            // run.py:460-469 (always found: Hindsight's fetchone()[0] would raise on None)
            Row row;
            bool found = false;
            if (!QueryOne(kSelectRunId, {Text(runStart), save["ship_name"]}, 460, row, found)) return false;
            if (found) runId = row[0].AsInt();

            // run.py:472-494: a run started by Hindsight's "restart from beacon" (none in Rewind's database)
            if (!QueryOne(kSelectFork, Row(), 473, row, found)) return false;
            if (found && PyEq(save["ship_name"], row[3]) && PyEq(save["sector_tree_seed"], row[4]))
            {
                if (!Exec(kUpdateRunFork, {row[1], row[2], Int(runId)}, 483)) return false;
                if (!Exec(kDeleteForks, Row(), 494)) return false;
            }

            // run.py:497-556: a sector row for a new sector, run or crystal world. The sector's type and name are the
            // game's (run.py works them out with sector_tree.py); its title is sector_tree.py's for that name.
            if (!PyEq(lastSector, save["sector"]) || lastRunId != runId
                || !PyEq(lastHiddenCrystalWorld, save["hidden_crystal_world"]))
            {
                const bool crystal = !IsFalse(save["hidden_crystal_world"]);
                if (!Exec(kInsertSector,
                          {Int(runId), save["sector_tree_seed"], save["sector_layout_seed"], save["rebel_fleet_fudge"],
                           save["sector"], save["hidden_crystal_world"], Text(sector.type),
                           Text(crystal ? "CRYSTAL_HOME" : sector.id),
                           Text(crystal ? "Hidden Crystal Worlds" : SectorTitle(sector.id))},
                          crystal ? 526 : 507))
                    return false;
                if (!QueryOne(kSelectSectorId, {Int(runId), save["sector"], save["hidden_crystal_world"]}, 546, row, found))
                    return false;
                if (found) sectorId = row[0].AsInt();
            }

            if (newBeacon && !WriteBeacon(save)) return false;

            // run.py:5241-5251 (after the commit)
            lastRunId = runId;
            lastSectorId = sectorId;
            lastBeaconId = beaconId;
            lastTotalBeaconsExplored = save["total_beacons_explored"].AsInt();
            lastSector = save["sector"];
            lastHiddenCrystalWorld = save["hidden_crystal_world"];
            lastEnemyPresent = save["enemy_present"];
            lastNebulaCount = save["nebula_count"].AsInt();
            lastBeaconHasAggressiveShip = beaconHasAggressiveShip;
            lastPlayerHull = hull;
            lastSectorTreeSeed = save["sector_tree_seed"];
            return true;
        }

        // A beacon row and the whole snapshot with it (run.py:563-5226).
        bool Tracker::State::WriteBeacon(const Value &save)
        {
            const Value &ps = save["player_ship"];
            const Value &beacon = save["beacons"][Index(save["current_beacon_id"])];
            const Value &env = save["environment"];
            const Value &encounter = save["encounter"];
            const std::string difficulty = save["difficulty"].kind == Value::Kind::Text ? save["difficulty"].s : "";

            // run.py:565-590: the jump id's offset (a fight after a post-fight row), and the row's type
            if (beaconType == "post_fight" && beaconHasAggressiveShip) totalBeaconsExploredOffset++;
            currentBeaconId = save["current_beacon_id"];
            if (IsTrue(beacon["store_present"]))
            {
                savefileAppend = "Store";
                beaconType = "store";
            }
            else if (beaconHasAggressiveShip)
            {
                savefileAppend = "Fight";
                beaconType = "fight";
            }
            else if (beaconType == "fight" && newBeacon)
            {
                savefileAppend = "Post-Fight";
                beaconType = "post_fight";
            }
            else
            {
                savefileAppend = "Explore";
                beaconType = "explore";
            }

            // run.py:602-615: the backup save's folder and file names
            const int64_t jumpId = save["total_beacons_explored"].AsInt() + totalBeaconsExploredOffset;
            std::string start = runStart;
            std::replace(start.begin(), start.end(), ':', '_');
            folderName = start + " " + KeepWordsAndSpaces(lastShipName.AsText());
            fileName = KeepWordsAndSpaces(PyStr(save["ship_name"]) + " - J " + PyStr(Int(jumpId)) + " - S "
                                          + PyStr(save["sector"]) + " - B " + PyStr(save["current_beacon_id"]) + " ("
                                          + savefileAppend + ")");

            // run.py:681-690: a nebula when the "nebula" state var rose, or an ion storm (new_beacon is True here)
            ionStorm = env["ion_storm_present"];
            nebulaPresent = save["nebula_count"].AsInt() > lastNebulaCount || IsTrue(ionStorm);

            // run.py:702-717: the scrap gained since the last beacon row, with 10% per scrap recovery arm owned then
            // (a float sum per arm, as run.py adds it)
            int64_t scrapRecoveryArms = 0;
            for (const Value &augment : ps["augments"].list)
            {
                if (PyEq(augment, Text("SCRAP_COLLECTOR"))) scrapRecoveryArms++;
            }
            int64_t scrapGain = save["total_scrap_collected"].AsInt() - lastTotalScrapCollected;
            double armGains = 0;
            for (int64_t i = 0; i < lastScrapRecoveryArms; i++) armGains = armGains + (double)scrapGain * 0.1;
            scrapGain = scrapGain + (int64_t)std::floor(armGains);

            // run.py:721-816: the run's inventory (rows not removed) matched by name against the cargo, the weapons,
            // the drones and the augments now
            struct Owned
            {
                Value rowid, name, removed;
                bool check;
            };
            std::vector<Owned> lastInventory;
            std::vector<Row> rows;
            if (!Query(kSelectInventory, {Int(runId)}, 722, rows)) return false;
            for (const Row &r : rows)
            {
                Owned item = {r[0], r[3], r[4], false};
                lastInventory.push_back(item);
            }
            std::vector<Value> weapons, drones;
            for (const Value &cargo : save["cargo"].list)
            {
                const std::string type = InventoryType(cargo);
                if (type == "WEAPON") weapons.push_back(cargo);
                else if (type == "DRONE") drones.push_back(cargo);
                // (else: Hindsight's tracker dies at run.py:763; the item is left out)
            }
            for (const Value &weapon : ps["weapons"].list) weapons.push_back(weapon["blueprint"]);
            for (const Value &drone : ps["drones"].list) drones.push_back(drone["name"]);

            std::vector<std::pair<std::string, Value>> newInventory;
            auto match = [&lastInventory](const Value &name) -> bool
            {
                bool matched = false;
                for (Owned &item : lastInventory)
                {
                    if (PyEq(name, item.name) && !item.check && PyEq(item.removed, Int(0)) && !matched)
                    {
                        item.check = true;
                        matched = true;
                    }
                }
                return matched;
            };
            for (const Value &name : weapons)
            {
                if (!match(name)) newInventory.push_back(std::make_pair(std::string("WEAPON"), name));
            }
            for (const Value &name : drones)
            {
                if (!match(name)) newInventory.push_back(std::make_pair(std::string("DRONE"), name));
            }
            for (const Value &name : ps["augments"].list)
            {
                if (!match(name)) newInventory.push_back(std::make_pair(std::string("AUGMENT"), name));
            }

            // run.py:819-854: what is gone was sold (1) at the last row's store, else lost (2); half its value is
            // scrap gained; the scrap lost is what the gains don't explain
            const int64_t removed = IsTrue(lastStorePresent) ? 1 : 2;
            int64_t soldValue = 0;
            if (removed == 1)
            {
                for (const Owned &item : lastInventory)
                {
                    if (!item.check) soldValue = soldValue + SellPrice(item.name);
                }
            }
            scrapGain = scrapGain + soldValue;
            const int64_t scrap = ps["scrap"].AsInt();
            int64_t scrapLoss = 0;
            if (!(lastScrap + scrapGain < scrap)) scrapLoss = lastScrap + scrapGain - scrap;
            lastScrap = scrap;
            lastTotalScrapCollected = save["total_scrap_collected"].AsInt();
            if (newRun)
            {
                // (a run's first row: the starting scrap)
                if (difficulty == "hard") scrapGain = 0;
                else if (difficulty == "normal") scrapGain = 10;
                else if (difficulty == "easy") scrapGain = 30;
            }

            // run.py:857-992 (the bg_* and ship_event_* keys only where the save has them: None otherwise)
            const Value &asteroids = env["asteroids"];
            if (!Exec(kInsertBeacon,
                      {Int(runId), Int(sectorId), Text(runEnd), Text(folderName), Text(fileName), Text(beaconType),
                       Int(jumpId), save["current_beacon_id"], save["waiting"], save["wait_event_seed"],
                       beacon["visit_count"], beacon["bg_starscape_image_inner_path"], beacon["bg_sprite_image_inner_path"],
                       beacon["bg_sprite_pos_x"], beacon["bg_sprite_pos_y"], beacon["bg_sprite_rotation"], beacon["seen"],
                       save["enemy_present"], Bool(beaconHasAggressiveShip), beacon["ship_event_id"],
                       beacon["auto_blueprint_id"], beacon["ship_event_seed"], beacon["fleet_presence"],
                       beacon["under_attack"], beacon["store_present"], save["rebel_fleet_offset"],
                       save["rebel_pursuit_mod"], save["sector_hazard_visible"], Bool(nebulaPresent),
                       env["ion_storm_present"], env["red_giant_present"], env["pulsar_present"], env["asb_present"],
                       env["asteroids_present"], env["target"], asteroids["stray_rock_ticks"],
                       asteroids["background_drift_ticks"], asteroids["current_target"], env["solar_flare_ticks"],
                       env["pulsar_flare_ticks"],   // (env_havoc_ticks: run.py:966 takes the pulsar's)
                       env["asb_ticks"], encounter["surrender_event"], encounter["escape_event"],
                       encounter["destruction_event"], encounter["crew_kill_event"], encounter["got_away_event"],
                       encounter["last_event"], encounter["text_prompt"], encounter["affected_crew_seed"],
                       encounter["choice_count"], save["rebel_flagship_visible"], save["rebel_flagship_hop"],
                       save["rebel_flagship_moving"], save["rebel_flagship_retreating"], save["rebel_flagship_base_turns"],
                       save["flagship_pending_stage"], save["flagship_occupancy_count"], save["autofire"], Int(score),
                       ps["scrap"], Int(scrapGain), Int(scrapLoss), save["total_scrap_collected"]},
                      857))
                return false;
            Row row;
            bool found = false;
            if (!QueryOne(kSelectBeaconId, {Int(runId), Int(sectorId), save["current_beacon_id"]}, 995, row, found))
                return false;
            if (found) beaconId = row[0].AsInt();

            // run.py:1014-1055: the inventory's changes, at the last beacon row (a run's first: this one)
            if (newRun)
            {
                lastBeaconId = beaconId;
                lastSectorId = sectorId;
            }
            for (const Owned &item : lastInventory)
            {
                if (!item.check && !Exec(kUpdateInventory, {Int(removed), Int(lastSectorId), Int(lastBeaconId), item.rowid}, 1022))
                    return false;
            }
            for (const auto &item : newInventory)
            {
                if (!Exec(kInsertInventory,
                          {Int(runId), Text(item.first), item.second, lastStorePresent, Int(lastSectorId), Int(lastBeaconId),
                           Int(0)},
                          1040))
                    return false;
            }

            if (!WriteShipRows(save)) return false;

            // run.py:5222-5226
            lastStorePresent = beacon["store_present"];
            lastFuel = ps["fuel"].AsInt();
            lastMissiles = ps["missiles"].AsInt();
            lastDroneParts = ps["drone_parts"].AsInt();
            lastScrapRecoveryArms = scrapRecoveryArms;
            return true;
        }

        // The snapshot's other rows (run.py:1063-5219): ships, crew, stores, systems, weapons, drones, projectiles,
        // rooms and tiles, doors, quests, breaches, lockdowns; the player's, then the enemy's.
        bool Tracker::State::WriteShipRows(const Value &save)
        {
            const Value &ps = save["player_ship"];
            const Value &es = save["enemy_ship"];
            const bool enemy = IsTrue(save["enemy_present"]);
            const Value &beacon = save["beacons"][Index(save["current_beacon_id"])];
            const Row at = {Int(runId), Int(sectorId), Int(beaconId)};
            Row row;
            bool found = false;

            // run.py:1063-1137: the ships
            Row p = at;
            p.push_back(Bool(true));
            Append(p, ps, kShipKeys);
            if (!Exec(kInsertPlayerShip, p, 1063)) return false;
            if (!QueryOne(kSelectPlayerShipId, at, 1124, row, found)) return false;
            if (found) playerShipId = row[0].AsInt();
            const Value playerId = Int(playerShipId);
            if (enemy)
            {
                p = at;
                p.push_back(Bool(false));
                Append(p, es, kShipKeys);
                Append(p, save["enemy_ai"], kEnemyAiKeys);
                if (!Exec(kInsertEnemyShip, p, 1142)) return false;
                if (!QueryOne(kSelectEnemyShipId, at, 1222, row, found)) return false;
                if (found) enemyShipId = row[0];
            }
            const Value enemyId = enemyShipId;

            // run.py:1243-1446: the crew, each ship's list
            for (int s = 0; s < (enemy ? 2 : 1); s++)
            {
                const Value &ship = s == 0 ? ps : es;
                for (size_t i = 0; i < Count(ship["crew_count"], ship["crew"]); i++)
                {
                    p = at;
                    p.push_back(s == 0 ? playerId : enemyId);
                    p.push_back(Bool(s == 0));
                    Append(p, ship["crew"][i], kCrewKeys);
                    if (!Exec(kInsertCrew, p, s == 0 ? 1244 : 1347)) return false;
                }
            }

            // run.py:1452-1492: the store's shelves (a shelf of an unknown type has no item_type: Hindsight raises
            // KeyError; skipped)
            if (IsTrue(beacon["store_present"]))
            {
                const Value &store = beacon["store"];
                for (const Value &shelf : store["shelves"].list)
                {
                    if (!shelf.Has("item_type")) continue;
                    for (const Value &item : shelf["items"].list)
                    {
                        if (!Exec(kInsertStoreItem,
                                  {Int(runId), Int(sectorId), Int(beaconId), store["fuel"], store["missiles"],
                                   store["drone_parts"], shelf["item_type"], item["name"], item["available"],
                                   item["extra_data"]},
                                  1457))
                            return false;
                    }
                }
            }

            // run.py:1502-3543, 3552-3895, 3904-4696: systems, weapons, drones
            if (!WriteSystems(ps, playerId, true)) return false;
            if (enemy && !WriteSystems(es, enemyId, false)) return false;
            if (!WriteWeapons(ps, playerId, true)) return false;
            if (enemy && !WriteWeapons(es, enemyId, false)) return false;
            if (!WriteDrones(ps, playerId, true)) return false;
            if (enemy && !WriteDrones(es, enemyId, false)) return false;
            if (!WriteStandaloneDrones(ps, playerId, true)) return false;
            if (enemy && !WriteStandaloneDrones(es, enemyId, false)) return false;

            // run.py:4703-4836: the projectiles
            for (size_t i = 0; i < Count(save["projectile_count"], save["projectiles"]); i++)
            {
                p = at;
                Append(p, save["projectiles"][i], kProjectileKeys);
                if (!Exec(kInsertProjectile, p, 4704)) return false;
            }

            // run.py:4847-4985: rooms and their tiles
            if (!WriteRooms(ps, playerId, true)) return false;
            if (enemy && !WriteRooms(es, enemyId, false)) return false;

            // run.py:4991-5040: doors
            for (int s = 0; s < (enemy ? 2 : 1); s++)
            {
                const Value &ship = s == 0 ? ps : es;
                for (size_t i = 0; i < Count(ship["door_count"], ship["doors"]); i++)
                {
                    p = Row(1, s == 0 ? playerId : enemyId);
                    Append(p, ship["doors"][i], kDoorKeys);
                    if (!Exec(kInsertDoor, p, s == 0 ? 4992 : 5019)) return false;
                }
            }

            // run.py:5046-5090: quests, then distant ones
            for (size_t i = 0; i < Count(save["quest_event_count"], save["quest_events"]); i++)
            {
                const Value &quest = save["quest_events"][i];
                if (!Exec(kInsertQuest,
                          {Int(runId), Int(sectorId), Int(beaconId), Bool(false), quest["quest_event_id"],
                           quest["quest_beacon_id"]},
                          5047))
                    return false;
            }
            for (size_t i = 0; i < Count(save["distant_quest_event_count"], save["distant_quest_events"]); i++)
            {
                if (!Exec(kInsertDistantQuest,
                          {Int(runId), Int(sectorId), Int(beaconId), Bool(true), save["distant_quest_events"][i]}, 5071))
                    return false;
            }

            // run.py:5096-5135: breaches; run.py:5141-5219: crystal lockdowns
            for (int s = 0; s < (enemy ? 2 : 1); s++)
            {
                const Value &ship = s == 0 ? ps : es;
                for (size_t i = 0; i < Count(ship["breach_count"], ship["breaches"]); i++)
                {
                    p = Row(1, s == 0 ? playerId : enemyId);
                    Append(p, ship["breaches"][i], kBreachKeys);
                    if (!Exec(kInsertBreach, p, s == 0 ? 5097 : 5118)) return false;
                }
            }
            for (int s = 0; s < (enemy ? 2 : 1); s++)
            {
                const Value &ship = s == 0 ? ps : es;
                for (size_t i = 0; i < Count(ship["crystal_lockdown_count"], ship["crystal_lockdowns"]); i++)
                {
                    p = Row(1, s == 0 ? playerId : enemyId);
                    Append(p, ship["crystal_lockdowns"][i], kLockdownKeys);
                    if (!Exec(kInsertLockdown, p, s == 0 ? 5142 : 5181)) return false;
                }
            }
            return true;
        }

        // A ship's systems with bars (run.py:1502-2470; the enemy's 2475-3543): SHIELDS ... CLOAKING, each
        // ARTILLERY (whatever its bars), BATTERY, CLONEBAY, MIND, HACKING, with their own columns.
        bool Tracker::State::WriteSystems(const Value &ship, const Value &shipId, bool player)
        {
            const Value &systems = ship["systems"];
            const int line = player ? 1503 : 2478;
            auto common = [&](const char *name, const Value &artilleryId, const Value &system) -> Row
            {
                Row p = {Int(runId), Int(sectorId), Int(beaconId), shipId, Bool(player), Text(name), artilleryId};
                Append(p, system, kSystemKeys);
                return p;
            };
            auto has = [&systems](const char *name) { return systems[name]["capacity"].AsInt() > 0; };

            if (has("SHIELDS"))
            {
                Row p = common("SHIELDS", Null(), systems["SHIELDS"]);
                Append(p, ship["shields_info"], kShieldsKeys);
                if (!Exec(kInsertShields, p, line)) return false;
            }
            const char *const plain[] = {"ENGINES", "OXYGEN", "WEAPONS", "DRONE_CTRL", "MEDBAY", "PILOT", "SENSORS",
                                         "DOORS", "TELEPORTER"};
            for (const char *name : plain)
            {
                if (has(name) && !Exec(kInsertSystem, common(name, Null(), systems[name]), line)) return false;
            }
            if (has("CLOAKING"))
            {
                Row p = common("CLOAKING", Null(), systems["CLOAKING"]);
                p.push_back(ship["cloaking_info"]["cloak_ticks_goal"]);
                p.push_back(ship["cloaking_info"]["cloak_ticks"]);
                p.push_back(ship["cloak_anim_ticks"]);
                if (!Exec(kInsertCloaking, p, line)) return false;
            }
            const Value &artillery = systems["ARTILLERY"];
            for (size_t i = 0; i < Count(ship["layout"]["artillery_count"], artillery); i++)
            {
                if (!Exec(kInsertSystem, common("ARTILLERY", Int((int64_t)i), artillery[i]), line)) return false;
            }
            if (has("BATTERY"))
            {
                Row p = common("BATTERY", Null(), systems["BATTERY"]);
                p.push_back(ship["battery_info"]["active"]);
                p.push_back(ship["battery_info"]["used_battery"]);
                p.push_back(ship["battery_info"]["discharge_ticks"]);
                if (!Exec(kInsertBattery, p, line)) return false;
            }
            if (has("CLONEBAY"))
            {
                Row p = common("CLONEBAY", Null(), systems["CLONEBAY"]);
                p.push_back(ship["clonebay_info"]["build_ticks"]);
                p.push_back(ship["clonebay_info"]["build_ticks_goal"]);
                p.push_back(ship["clonebay_info"]["doom_ticks"]);
                if (!Exec(kInsertClonebay, p, line)) return false;
            }
            if (has("MIND"))
            {
                Row p = common("MIND", Null(), systems["MIND"]);
                p.push_back(systems["MIND"]["mind_control_ticks"]);
                p.push_back(systems["MIND"]["mind_control_ticks_goal"]);
                if (!Exec(kInsertMind, p, line)) return false;
            }
            if (has("HACKING"))
            {
                const Value &hacking = systems["HACKING"];
                Row p = common("HACKING", Null(), hacking);
                p.push_back(hacking["target_system"]);
                p.push_back(hacking["drone_pod_visible"]);
                p.push_back(hacking["disruption_ticks"]);
                p.push_back(hacking["disruption_ticks_goal"]);
                p.push_back(hacking["disrupting"]);
                if (!Exec(kInsertHacking, p, line)) return false;
            }
            return true;
        }

        // A ship's weapons, then its artillery (run.py:3552-3700; the enemy's 3709-3895). A weapon without its state
        // in the weapon system (no weapon system: Hindsight raises KeyError) is skipped, as is an artillery without one.
        bool Tracker::State::WriteWeapons(const Value &ship, const Value &shipId, bool player)
        {
            const Value &states = ship["systems"]["WEAPONS"]["weapons"];
            for (size_t i = 0; i < Count(ship["weapon_count"], ship["weapons"]); i++)
            {
                const Value &state = states[i];
                if (state.kind != Value::Kind::Dict) continue;
                Row p = {Int(runId), Int(sectorId), Int(beaconId), shipId, Bool(player), Bool(false), Null(),
                         ship["weapons"][i]["blueprint"], ship["weapons"][i]["armed"]};
                Append(p, state, kWeaponStateKeys);
                if (!Exec(kInsertWeapon, p, player ? 3553 : 3711)) return false;
            }
            const Value &artillery = ship["systems"]["ARTILLERY"];
            for (size_t i = 0; i < Count(ship["layout"]["artillery_count"], artillery); i++)
            {
                const Value &state = artillery[i]["artillery_state"];
                if (state.kind != Value::Kind::Dict) continue;
                Row p = {Int(runId), Int(sectorId), Int(beaconId), shipId, Bool(player), Bool(true), Int((int64_t)i)};
                Append(p, state, kWeaponStateKeys);
                if (!Exec(kInsertArtillery, p, player ? 3617 : 3807)) return false;
            }
            return true;
        }

        // A ship's drones, then its hacking drone's pod (run.py:3904-4136; the enemy's 4143-4389).
        bool Tracker::State::WriteDrones(const Value &ship, const Value &shipId, bool player)
        {
            for (size_t i = 0; i < Count(ship["drone_count"], ship["drones"]); i++)
            {
                const Value &drone = ship["drones"][i];
                const Value &pod = drone["pod"];
                Row p = {Int(runId), Int(sectorId), Int(beaconId), shipId, Bool(player), drone["name"], Bool(false)};
                Append(p, drone, kDroneKeys);
                Append(p, pod, kPodKeys);
                Append(p, pod["boarder"], kPodBoarderKeys);
                Append(p, pod["hacking"], kPodHackingKeys);
                Append(p, pod["combat"], kPodCombatKeys);
                if (!Exec(kInsertDrone, p, player ? 3905 : 4145)) return false;
            }
            const Value &hacking = ship["systems"]["HACKING"];
            if (hacking["capacity"].AsInt() > 0)
            {
                const Value &pod = hacking["hacking_drone_pod"];
                Row p = {Int(runId), Int(sectorId), Int(beaconId), shipId, Bool(player), Text("HACKING"), Bool(false)};
                Append(p, pod, kPodKeys);
                Append(p, pod["hacking"], kPodHackingKeys);
                if (!Exec(kInsertHackingDrone, p, player ? 4028 : 4277)) return false;
            }
            return true;
        }

        // A ship's standalone drones (the flagship's: run.py:4395-4696). parser.py's read_standalone_drone returns
        // None, on which Hindsight raises TypeError: an entry that isn't a dict is skipped.
        bool Tracker::State::WriteStandaloneDrones(const Value &ship, const Value &shipId, bool player)
        {
            for (size_t i = 0; i < Count(ship["standalone_drone_count"], ship["standalone_drones"]); i++)
            {
                const Value &drone = ship["standalone_drones"][i];
                if (drone.kind != Value::Kind::Dict) continue;
                const Value &pod = drone["pod"];
                Row p = {Int(runId), Int(sectorId), Int(beaconId), shipId, Bool(player), drone["name"], Bool(true)};
                Append(p, pod, kPodKeys);
                Append(p, pod["boarder"], kPodBoarderKeys);
                Append(p, pod["hacking"], kPodHackingKeys);
                Append(p, pod["combat"], kPodCombatKeys);
                if (!Exec(kInsertStandaloneDrone, p, player ? 4396 : 4548)) return false;
            }
            return true;
        }

        // A ship's rooms, each followed by its tiles, x outer and y inner (run.py:4847-4911; the enemy's 4917-4985).
        bool Tracker::State::WriteRooms(const Value &ship, const Value &shipId, bool player)
        {
            const Value &shapes = ship["layout"]["rooms"];
            const Value &rooms = ship["rooms"];
            size_t count = Count(ship["layout"]["room_count"], rooms);
            count = std::min(count, shapes.kind == Value::Kind::List ? shapes.list.size() : 0);
            Value room = Null();   // (current_room)
            for (size_t i = 0; i < count; i++)
            {
                const Value &shape = shapes[i];
                if (!Exec(kInsertRoom,
                          {shipId, Int((int64_t)i), rooms[i]["o2"], rooms[i]["station_square"], rooms[i]["station_direction"],
                           shape["tiles_x"], shape["tiles_y"]},
                          player ? 4848 : 4919))
                    return false;
                Row row;
                bool found = false;
                if (!QueryOne(kSelectRoomId, {shipId}, player ? 4875 : 4946, row, found)) return false;
                if (found) room = row[0];
                const Value &tiles = rooms[i]["tile"];
                for (size_t x = 0; x < Count(shape["tiles_x"], tiles); x++)
                {
                    for (size_t y = 0; y < Count(shape["tiles_y"], tiles[x]); y++)
                    {
                        const Value &tile = tiles[x][y];
                        if (!Exec(kInsertTile,
                                  {room, tile["fire_health"], tile["ignition_progress"], tile["extinguishment_progress"]},
                                  player ? 4891 : 4960))
                            return false;
                    }
                }
            }
            return true;
        }

        Tracker::Tracker(Db &db) : m(new State(db, error)) {}

        Tracker::~Tracker() { delete m; }

        // database_init.init_db (database_init.py:9-722) for a new database: db_info's row (structure version 6, made
        // `now`), the "Default" profile, the tables and their indexes. (Its migrations: none for a new database.)
        bool Tracker::CreateSchema(Db &db, const std::string &now, std::string &error)
        {
            std::vector<Row> rows;
            auto fail = [&](const char *where) -> bool
            {
                error = std::string("database_init.py:") + where + ": " + db.Error();
                return false;
            };
            if (!db.Exec(kCreateDbInfo)) return fail("14");
            if (!db.Query(kSelectDbVersion, Row(), rows)) return fail("26");
            if (rows.empty() && !db.Exec(kInsertDbInfo, {Text(now)})) return fail("31");
            if (!db.Exec(kCreateProfiles)) return fail("37");
            if (!db.Query(kSelectFirstProfile, Row(), rows)) return fail("47");
            if (rows.empty() && !db.Exec(kInsertDefaultProfile)) return fail("51");
            for (const char *sql : kCreateTables)
            {
                if (!db.Exec(sql)) return fail("56-722");
            }
            return true;
        }

        bool Tracker::Process(const Value &save, const std::string &now, const SectorInfo &sector)
        {
            error.clear();
            const bool ok = m->Process(save, now, sector);
            newBeacon = m->newBeacon;
            folderName = m->folderName;
            fileName = m->fileName;
            return ok;
        }

        int64_t Tracker::RunId() const { return m->runId; }
    }
}
