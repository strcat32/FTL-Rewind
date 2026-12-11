#pragma once
// The mod engine (ModEngine.cpp): mods applied to FTL's data the way ftlman does (github.com/afishhh/ftlman), so a
// game file ftlman patched and one Rewind made from the same mods hold the same files. Written from Slipstream's
// modders' readme and from what ftlman's results are (it is run beside this as the measure; its code isn't here).
// No FTL in it, and no library but C++'s own: compiled once, and it builds on its own.
//
// The results must stay the same bytes on every system and in every later version: the rules' fingerprint, which
// demos are matched by, is a hash of them. A change in what any input gives is a new VERSION.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Rewind
{
    namespace ModEngine
    {
        constexpr int VERSION = 1;

        // An .xml.append file's text applied to a document's text. False: `error` says why (the document is then
        // to be left as it was). Warnings: what ftlman warns of too.
        bool Append(const std::string &document, const std::string &patch, std::string &result, std::string &error,
                    std::vector<std::string> *warnings = nullptr);

        // What a mod's other files become in the game file. A plain .xml: written again tag by tag (false: ftlman
        // refuses it too, or it has something that isn't supported; `error` says which). A .txt: its lines end as
        // Windows' do. An .xml.rawappend's text put after a document's.
        bool PlainXml(const std::string &text, std::string &result, std::string &error, std::vector<std::string> *warnings = nullptr);
        std::string PlainText(const std::string &text);
        std::string RawAppend(const std::string &document, const std::string &added);

        // A game file (FTL's ftl.dat) with mods (.ftl or .zip files, in this order) applied, written to `out`: the
        // bytes `ftlman patch` writes for them. False: nothing is left at `out`, and `error` says why; an error that
        // ends in "not supported" is one of this engine's (ftlman may take that mod), any other ftlman has too.
        // While it works a file `out` + ".parts" stands beside the result.
        bool Patch(const std::string &base, const std::vector<std::string> &mods, const std::string &out, std::string &error,
                   std::vector<std::string> *warnings = nullptr);

        // A mod file looked at, nothing applied (its archive's directory read, and its mod-appendix/metadata.xml).
        struct Look
        {
            std::vector<std::string> files;   // the package's files it writes or changes, as Patch would name them
            std::string metadata;             // mod-appendix/metadata.xml as it is ("": none)
            std::string problem;              // what Patch would refuse by the names alone ("": nothing)
        };
        // False: the archive can't be read (`error` says why).
        bool Inspect(const std::string &mod, Look &look, std::string &error);
    }
}
