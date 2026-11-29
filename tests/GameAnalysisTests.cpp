// This file is part of the SharpBlunder project.
//
// Copyright (c) 2026 stwe <https://github.com/stwe/SharpBlunder>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include "Check.h"
#include "core/GameAnalysis.h"
#include "core/Util.h"

namespace
{
    namespace core = sg::chess::core;
    namespace fs = std::filesystem;
    using Json = nlohmann::ordered_json;
    using core::Score;

    const std::string START_FEN{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" };

    // A good analysis of a game of two moves, with a score in centipawns and one that is a mate.
    core::GameAnalysis Sample()
    {
        core::GameAnalysis analysis;
        analysis.source = "chess.com";
        analysis.id = "5a728cc3-dd4e-11f1-82c6-fd6c6a01000f";
        analysis.engine = "Stockfish 16";
        analysis.depth = 16;
        analysis.startFen = START_FEN;
        analysis.moves = { "e2e4", "e7e5" };
        analysis.createdAt = 1795651200;
        analysis.positions = { { Score{ Score::Kind::CENTIPAWNS, 23 }, "e2e4", 16 },
                               { Score{ Score::Kind::CENTIPAWNS, -30 }, "e7e5", 16 },
                               { Score{ Score::Kind::MATE, -3 }, "g1f3", 17 } };

        return analysis;
    }

    // Changes the JSON text of the sample, and says whether the result is rejected.
    bool IsRejectedAfter(const std::function<void(Json&)>& t_change)
    {
        Json document = Json::parse(core::analysis_to_json(Sample()));
        t_change(document);

        return !core::analysis_from_json(document.dump()).has_value();
    }

    void TestRoundTrip()
    {
        const core::GameAnalysis analysis{ Sample() };
        const std::string text{ core::analysis_to_json(analysis) };

        // Written for people to read, with a line break at the end. The scores are "cp" or "mate".
        CHECK(text.starts_with("{\n"));
        CHECK(text.ends_with("}\n"));
        CHECK(text.find("\"version\": 1") != std::string::npos);
        CHECK(text.find("\"cp\": 23") != std::string::npos);
        CHECK(text.find("\"mate\": -3") != std::string::npos);

        CHECK(core::analysis_from_json(text) == analysis);

        // An analysis of a game without a source, and without moves, is fine, too.
        core::GameAnalysis empty;
        empty.engine = "x";
        empty.startFen = START_FEN;
        empty.positions = { { Score{ Score::Kind::CENTIPAWNS, 0 }, "", 0 } };
        CHECK(empty.IsComplete());
        CHECK(core::analysis_from_json(core::analysis_to_json(empty)) == empty);
    }

    void TestScores()
    {
        const core::GameAnalysis analysis{ Sample() };

        CHECK(analysis.IsComplete());
        CHECK(analysis.Scores().size() == 3);
        CHECK(analysis.Scores()[0] == (Score{ Score::Kind::CENTIPAWNS, 23 }));
        CHECK(analysis.Scores()[2] == (Score{ Score::Kind::MATE, -3 }));

        core::GameAnalysis incomplete{ Sample() };
        incomplete.positions.pop_back();
        CHECK(!incomplete.IsComplete());
    }

    void TestNotAnAnalysis()
    {
        CHECK(!core::analysis_from_json(""));
        CHECK(!core::analysis_from_json("not json"));
        CHECK(!core::analysis_from_json("[1, 2]"));
        CHECK(!core::analysis_from_json("{}"));
        CHECK(!core::analysis_from_json("{\"version\": 1"));
    }

    void TestRejectedChanges()
    {
        // Every one of these changes makes a file that must not be used.
        CHECK(!IsRejectedAfter([](Json&) {}));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["version"] = 2; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["version"] = "1"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json.erase("version"); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json.erase("source"); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["id"] = 5; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["engine"] = Json::array(); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["engine"] = std::string(201, 'x'); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["depth"] = -1; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["depth"] = 300; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["depth"] = 16.5; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["createdAt"] = -1; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["createdAt"] = "today"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json.erase("createdAt"); }));

        // A start position that cannot be read, and moves that are not moves.
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["startFen"] = "this is not a position"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["startFen"] = ""; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["startFen"] = 7; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["moves"][0] = "castle"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["moves"][1] = 5; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["moves"] = "e2e4"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json.erase("moves"); }));

        // The number of evaluations must be one more than the number of moves.
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"].erase(0); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"].push_back(t_json["positions"][0]); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"] = Json::array(); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"] = 3; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][1] = 3; }));
    }

    void TestRejectedEvaluations()
    {
        // The score is "cp" or "mate", not both and not none. A mate in 0 moves has no side.
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["mate"] = 2; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0].erase("cp"); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][2]["mate"] = 0; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["cp"] = 100001; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["cp"] = -100001; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["cp"] = "high"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["cp"] = 1.5; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][2]["mate"] = 10001; }));

        // The best move and the depth.
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["best"] = "king to the moon"; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["best"] = 5; }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0].erase("best"); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0].erase("depth"); }));
        CHECK(IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["depth"] = -2; }));

        // No best move is allowed (a position where the game is over), and so are the limits.
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][2]["best"] = ""; }));
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["cp"] = 100000; }));
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["cp"] = -100000; }));
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][2]["mate"] = 10000; }));
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["depth"] = 0; }));
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["depth"] = 255; }));

        // A promotion is a move in UCI notation, too.
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["positions"][0]["best"] = "e7e8q"; }));

        // Entries that this version does not know are ignored.
        CHECK(!IsRejectedAfter([](Json& t_json) { t_json["comment"] = "later"; }));
    }

    void TestMatches()
    {
        const core::GameAnalysis analysis{ Sample() };
        const std::vector<std::string> moves{ "e2e4", "e7e5" };

        CHECK(core::analysis_matches(analysis, START_FEN, moves, 16));
        CHECK(core::analysis_matches(analysis, START_FEN, moves, 6));
        CHECK(core::analysis_matches(analysis, START_FEN, moves, 0));

        // Not deep enough: it is made again. Deeper than wanted is fine.
        CHECK(!core::analysis_matches(analysis, START_FEN, moves, 17));

        // Another game: the moves or the start position are not the same.
        CHECK(!core::analysis_matches(analysis, START_FEN, { "e2e4", "c7c5" }, 16));
        CHECK(!core::analysis_matches(analysis, START_FEN, { "e2e4" }, 16));
        CHECK(!core::analysis_matches(analysis, START_FEN, { "e2e4", "e7e5", "g1f3" }, 16));
        CHECK(!core::analysis_matches(analysis, "8/8/8/8/8/8/8/K6k w - - 0 1", moves, 16));

        // An analysis that has not all positions is never used.
        core::GameAnalysis incomplete{ Sample() };
        incomplete.positions.pop_back();
        CHECK(!core::analysis_matches(incomplete, START_FEN, moves, 0));
    }

    void TestPath()
    {
        const fs::path directory{ "/tmp/analysis-dir" };

        CHECK(core::analysis_path(directory, "chess.com", "5a728cc3-dd4e-11f1-82c6-fd6c6a01000f")
              == directory / "chess.com" / "5a728cc3-dd4e-11f1-82c6-fd6c6a01000f.json");
        CHECK(core::analysis_path(directory, "lichess.org", "Ab12_Cd-3")
              == directory / "lichess.org" / "Ab12_Cd-3.json");

        // The names come from a web server. Nothing that can leave the folder or make a hidden file is allowed.
        for (const char* id : { "", "a/b", "a\\b", "../x", "..", ".hidden", "a.b", "a b", "a\nb", "\xC3\xA4", "a:b" })
        {
            CHECK(core::analysis_path(directory, "chess.com", id).empty());
        }

        for (const char* source : { "", "../x", "a/b", "..", ".", ".hidden", "a b", "a..b", "\xC3\xA4" })
        {
            CHECK(core::analysis_path(directory, source, "abc").empty());
        }

        CHECK(core::analysis_path(directory, "chess.com", std::string(80, 'a')) != fs::path{});
        CHECK(core::analysis_path(directory, "chess.com", std::string(81, 'a')).empty());
    }

    void TestFiles()
    {
        const fs::path directory{ fs::temp_directory_path() / "sharpblunder-analysis-tests" };
        fs::remove_all(directory);

        const core::GameAnalysis analysis{ Sample() };
        const fs::path file{ core::analysis_path(directory, analysis.source, analysis.id) };

        // Saving makes the folders. Loading gives the same analysis. No temporary file stays.
        CHECK(!core::save_analysis(file, analysis).has_value());
        CHECK(fs::is_regular_file(file));
        CHECK(!fs::exists(fs::path{ file }.concat(".tmp")));
        CHECK(core::load_analysis(file) == analysis);

        // Saving again replaces the file.
        core::GameAnalysis changed{ Sample() };
        changed.depth = 20;
        CHECK(!core::save_analysis(file, changed).has_value());
        CHECK(core::load_analysis(file) == changed);

        // No file, a damaged file and a file that is not an analysis: nothing is returned, and nothing is thrown.
        CHECK(!core::load_analysis(directory / "missing.json").has_value());
        CHECK(!core::load_analysis(directory).has_value());

        {
            std::ofstream broken{ file, std::ios::trunc };
            broken << "{\"version\": 1, \"positions\": [";
        }

        CHECK(!core::load_analysis(file).has_value());

        // A file cannot be made inside a file. The error is a text.
        CHECK(core::save_analysis(file / "inside.json", analysis).has_value());

        fs::remove_all(directory);
    }
} // namespace

int main()
{
    TestRoundTrip();
    TestScores();
    TestNotAnAnalysis();
    TestRejectedChanges();
    TestRejectedEvaluations();
    TestMatches();
    TestPath();
    TestFiles();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
