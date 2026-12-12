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
#include <iostream>
#include <string>
#include <vector>
#include "Check.h"
#include "core/TutorText.h"

namespace
{
    sg::chess::core::Score Cp(const int t_value)
    {
        return sg::chess::core::Score{ sg::chess::core::Score::Kind::CENTIPAWNS, t_value };
    }

    sg::chess::core::Score Mate(const int t_moves)
    {
        return sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, t_moves };
    }

    // An analysis of a game with the given scores of the positions (the first one is the start position), the moves
    // that were played, and the best move of every position.
    sg::chess::core::GameAnalysis Make(const std::vector<sg::chess::core::Score>& t_scores,
                                       const std::vector<std::string>& t_moves,
                                       const std::vector<std::string>& t_best)
    {
        sg::chess::core::GameAnalysis analysis;
        analysis.startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
        analysis.moves = t_moves;

        for (std::size_t i{ 0 }; i < t_scores.size(); ++i)
        {
            analysis.positions.push_back({ t_scores[i], t_best[i], 16 });
        }

        return analysis;
    }

    std::string Comment(const sg::chess::core::GameAnalysis& t_analysis, const int t_ply,
                        const std::string& t_better = "")
    {
        const auto assessment{ sg::chess::core::assess_game(t_analysis.Scores(), sg::chess::core::Color::WHITE) };

        return sg::chess::core::tutor_comment(t_analysis, assessment, t_ply, "1.e4", t_better);
    }

    void TestGoodMoves()
    {
        // The move is the best one of the engine, or a good one that is not the first choice.
        const auto analysis{ Make({ Cp(0), Cp(20), Cp(20) }, { "e2e4", "e7e5" }, { "e2e4", "c7c5", "g1f3" }) };

        CHECK(Comment(analysis, 1) == "1.e4 is the best move.");
        CHECK(Comment(analysis, 2) == "1.e4 is a good move.");

        // A good move has no "better" move in the text, even if one is given.
        CHECK(Comment(analysis, 2, "1...c5") == "1.e4 is a good move.");
        CHECK(sg::chess::core::has_better_move(analysis, 2));
        CHECK(!sg::chess::core::has_better_move(analysis, 1));
    }

    void TestJudgedMoves()
    {
        // The losses are 9.1, 12.6 and 17.6 percentage points (reference values from the formula).
        const auto inaccuracy{ Make({ Cp(0), Cp(-100) }, { "e2e4" }, { "d2d4", "e7e5" }) };
        CHECK(Comment(inaccuracy, 1, "1.d4") == "Inaccuracy: 1.e4 is a little weaker than 1.d4 (about 9% of the "
                                                "winning chances).");
        CHECK(Comment(inaccuracy, 1) == "Inaccuracy: 1.e4 gives away about 9% of the winning chances.");

        const auto mistake{ Make({ Cp(0), Cp(-140) }, { "e2e4" }, { "d2d4", "e7e5" }) };
        CHECK(Comment(mistake, 1, "1.d4") == "Mistake: 1.e4 loses about 13% of the winning chances. Better was 1.d4.");
        CHECK(Comment(mistake, 1) == "Mistake: 1.e4 loses about 13% of the winning chances.");

        const auto blunder{ Make({ Cp(0), Cp(-200) }, { "e2e4" }, { "d2d4", "e7e5" }) };
        CHECK(Comment(blunder, 1, "1.d4")
              == "Blunder! 1.e4 gives away about 18% of the winning chances. Better was 1.d4.");
        CHECK(Comment(blunder, 1) == "Blunder! 1.e4 gives away about 18% of the winning chances.");
    }

    void TestMates()
    {
        // Into a mate against White: from 0 to "mate in 2 for Black".
        const auto into{ Make({ Cp(0), Mate(-2) }, { "g2g4" }, { "e2e4", "d8h4" }) };
        CHECK(Comment(into, 1, "1.e4") == "Blunder! 1.e4 allows mate in 2. Better was 1.e4.");
        CHECK(Comment(into, 1) == "Blunder! 1.e4 allows mate in 2.");

        // A mate that is missed: from "mate in 3 for White" to a score that is just better.
        const auto missed{ Make({ Mate(3), Cp(200) }, { "e2e4" }, { "d1h5", "e7e5" }) };
        CHECK(Comment(missed, 1, "1.Qh5") == "Blunder! 1.e4 misses a mate in 3. Better was 1.Qh5.");
        CHECK(Comment(missed, 1) == "Blunder! 1.e4 misses a mate in 3.");

        // The same for Black (half-move 2): the score of White's view is a mate for Black before, and not after.
        const auto black{ Make({ Cp(0), Mate(-3), Cp(-200) }, { "e2e4", "e7e5" }, { "e2e4", "d8h4", "g1f3" }) };
        CHECK(Comment(black, 2, "1...Qh4") == "Blunder! 1.e4 misses a mate in 3. Better was 1...Qh4.");
        CHECK(Comment(black, 1) == "Blunder! 1.e4 allows mate in 3.");

        // A mate for the mover that stays a mate is not a loss.
        const auto kept{ Make({ Mate(4), Mate(3) }, { "e2e4" }, { "e2e4", "e7e5" }) };
        CHECK(Comment(kept, 1) == "1.e4 is the best move.");
    }

    void TestOutOfRange()
    {
        const auto analysis{ Make({ Cp(0), Cp(20) }, { "e2e4" }, { "e2e4", "e7e5" }) };

        // The start position: a hint for the user. Half-moves that do not exist: nothing.
        CHECK(Comment(analysis, 0) == "Go through the game with the arrow keys. The tutor writes about every move.");
        CHECK(Comment(analysis, 2).empty());
        CHECK(Comment(analysis, -1).empty());
        CHECK(Comment(analysis, 100).empty());

        CHECK(!sg::chess::core::has_better_move(analysis, 0));
        CHECK(!sg::chess::core::has_better_move(analysis, 2));

        // No best move of the engine for the position: nothing better is known.
        const auto none{ Make({ Cp(0), Cp(20) }, { "e2e4" }, { "", "" }) };
        CHECK(!sg::chess::core::has_better_move(none, 1));
    }
} // namespace

int main()
{
    TestGoodMoves();
    TestJudgedMoves();
    TestMates();
    TestOutOfRange();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
