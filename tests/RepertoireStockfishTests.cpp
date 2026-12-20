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

#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>
#include "Check.h"
#include "core/Repertoire.h"
#include "core/StudyImport.h"
#include "core/Util.h"
#include "engine/Engine.h"
#include "engine/StockfishRules.h"

namespace
{
    // The exit code that CTest counts as "skipped".
    constexpr int SKIPPED{ 77 };

    std::string g_executable;

    void TestTranspositionWithTheEngine()
    {
        sg::chess::engine::Engine engine{ g_executable };
        sg::chess::engine::StockfishRules rules{ engine };

        // The same position, reached in two orders. The last move is a double step of a pawn in the one and a
        // single step in the other: the FENs of the engine differ in the en passant square, the keys must not.
        const std::string text{
            "[ChapterName \"Sicilian\"]\n[Orientation \"black\"]\n\n1. e4 c5 2. Nf3 d6 3. d4 cxd4 *\n\n"
            "[ChapterName \"Reversed\"]\n[Orientation \"black\"]\n\n1. Nf3 d6 2. e4 c5 3. d4 cxd4 *\n"
        };

        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(text, rules) };
        CHECK(chapters.size() == 2);
        CHECK(sg::chess::core::study_color(chapters) == sg::chess::core::Color::BLACK);

        sg::chess::core::Repertoire repertoire{ "r1", "Sicilian", sg::chess::core::Color::BLACK,
                                                sg::chess::core::RepertoireSource::STUDY, 1 };
        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                         { {}, 2 }) };

        CHECK(report.chaptersImported == 2);
        CHECK(report.skipped.empty());
        CHECK(report.alternativesSkipped == 0);

        // Chapter 1 has six moves: e4, c5, Nf3, d6, d4 and cxd4. Chapter 2 has the same moves in another order.
        // The positions after 4 moves are the same, so d4 and cxd4 are there already. New are the four moves
        // before: Nf3 and d6 from the start position, and e4 and c5 after them.
        CHECK(repertoire.LiveMoveCount() == 10);
        CHECK(report.alreadyThere == 2);

        // After 1.e4 c5 2.Nf3 d6 and after 1.Nf3 d6 2.e4 c5 it is one position, with one move of the user.
        std::size_t intoSamePosition{ 0 };
        std::string key;
        for (const sg::chess::core::RepertoireMove& move : repertoire.Moves())
        {
            if (move.uci == "d7d6" || move.uci == "c7c5")
            {
                // Moves after which White is to move and the position has the pawns of both lines.
                if (move.to.starts_with("rnbqkbnr/pp2pppp/3p4/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq"))
                {
                    ++intoSamePosition;
                    key = move.to;
                }
            }
        }

        CHECK(intoSamePosition == 2);

        // The key of the engine for the start position and after 1.e4 are the ones written by hand.
        CHECK(repertoire.MovesFrom("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq").size() == 2);
        CHECK(repertoire.UsersMoveFrom("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq") != nullptr);

        // The user has to find d4's answer cxd4 after the position: one card for it, not two.
        std::size_t cxd4{ 0 };
        for (const sg::chess::core::Card& card : repertoire.Cards())
        {
            cxd4 += card.uci == "c5d4" ? 1 : 0;
        }

        CHECK(cxd4 == 1);
        CHECK(repertoire.Cards().size() == 5); // c5, d6 (after e4 / after Nf3) and c5/d6 after both, and cxd4
    }
} // namespace

int main(const int t_argc, char** t_argv)
{
    std::signal(SIGPIPE, SIG_IGN);

    g_executable = sg::chess::core::stockfish_path(t_argc, t_argv);

    // Without Stockfish there is nothing to test. CTest shows "skipped" for the exit code 77.
    try
    {
        const sg::chess::engine::Engine probe{ g_executable };
    }
    catch (const std::exception& t_error)
    {
        std::cout << "Stockfish is not available (" << t_error.what() << "): skipped\n";

        return SKIPPED;
    }

    TestTranspositionWithTheEngine();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
