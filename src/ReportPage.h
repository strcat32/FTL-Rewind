#pragma once
// A run's report (RewindReport.cpp): one HTML file that shows a demo's run as the demo site's page of it does. This is
// the file's template and the community's numbers a run is compared with, both made by the demo site's build
// (RewindReportPage.inc from the code that draws its pages, RewindReportMeans.inc from the community's published
// runs), and what fills the template in.
// No FTL in it, and no library but C++'s own: compiled once, and it builds on its own.

#include <string>

namespace Rewind
{
    namespace ReportPage
    {
        // The report: the template with its places filled in. `title`: text (escaped here). `run`: JSON, as Text and
        // Json make it (no '<' in it: the page holds it in a script element). `demo`: the demo file as Base64 has it,
        // or nothing. The page allows its own style and script alone, by their hashes: it is written as it is here,
        // its lines ending with a line feed.
        std::string Fill(const std::string &title, const std::string &run, const std::string &demo);
        // The community's numbers, which a run is compared with unless the player picks others: a file of means as its
        // text (CSV, its lines ending with a line feed), as the game writes it into its "means" folder. The file says
        // whose runs they are and where they come from; the report's page reads it (the demo site's src/meansfile.ts
        // says what is in one).
        std::string Community();
        // What a medium scrap reward pays on average in a sector of that number (1 to 8) on that difficulty (0 Easy,
        // 1 Normal, 2 Hard): the middle of its range: the mean reward for a sector. A sector's scrap divided
        // by it compares sectors of any depth. 0: no such sector.
        double MediumReward(int difficulty, int sector);
        // A text as a JSON string, quotes and all: UTF-8 (a byte that isn't becomes the replacement character), with
        // no '<' in it.
        std::string Text(const std::string &text);
        // JSON as it is, but for '<' (which is only ever inside its strings).
        std::string Json(const std::string &json);
        std::string Base64(const std::string &bytes);
    }
}
