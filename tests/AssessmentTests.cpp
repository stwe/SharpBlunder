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
#include <vector>
#include "Check.h"
#include "core/Assessment.h"

namespace
{
    namespace core = sg::chess::core;
    using core::Color;
    using core::Judgement;
    using core::Score;

    Score Cp(const int t_value)
    {
        return Score{ Score::Kind::CENTIPAWNS, t_value };
    }

    Score Mate(const int t_moves)
    {
        return Score{ Score::Kind::MATE, t_moves };
    }

    void TestJudgeLoss()
    {
        // 5, 10 and 15 percentage points. The limit itself belongs to the worse judgement.
        CHECK(core::judge_loss(0.0) == Judgement::NORMAL);
        CHECK(core::judge_loss(0.049) == Judgement::NORMAL);
        CHECK(core::judge_loss(0.05) == Judgement::INACCURACY);
        CHECK(core::judge_loss(0.099) == Judgement::INACCURACY);
        CHECK(core::judge_loss(0.10) == Judgement::MISTAKE);
        CHECK(core::judge_loss(0.149) == Judgement::MISTAKE);
        CHECK(core::judge_loss(0.15) == Judgement::BLUNDER);
        CHECK(core::judge_loss(1.0) == Judgement::BLUNDER);

        // A loss below zero is not a loss.
        CHECK(core::judge_loss(-0.5) == Judgement::NORMAL);
    }

    void TestSymbols()
    {
        CHECK(std::string{ core::judgement_symbol(Judgement::NORMAL) }.empty());
        CHECK(std::string{ core::judgement_symbol(Judgement::INACCURACY) } == "?!");
        CHECK(std::string{ core::judgement_symbol(Judgement::MISTAKE) } == "?");
        CHECK(std::string{ core::judgement_symbol(Judgement::BLUNDER) } == "??");

        // The numbers of the NAGs in PGN: 6 is "dubious", 2 is "poor", 4 is "very poor".
        CHECK(core::judgement_nag(Judgement::NORMAL) == 0);
        CHECK(core::judgement_nag(Judgement::INACCURACY) == 6);
        CHECK(core::judgement_nag(Judgement::MISTAKE) == 2);
        CHECK(core::judgement_nag(Judgement::BLUNDER) == 4);

        // The tests run in English.
        CHECK(core::describe_judgement(Judgement::INACCURACY) == "Inaccuracy");
        CHECK(core::describe_judgement(Judgement::MISTAKE) == "Mistake");
        CHECK(core::describe_judgement(Judgement::BLUNDER) == "Blunder");
        CHECK(core::describe_judgement(Judgement::NORMAL).empty());
    }

    void TestLossOfOneMove()
    {
        // White moves from an equal position. The winning chances (reference values from the formula of lichess):
        // 0 -> -100 loses 9.1 points, 0 -> -200 loses 17.6, 0 -> -400 loses 31.4 (the first one is an inaccuracy).
        const auto inaccuracy{ core::assess_game({ Cp(0), Cp(-100) }, Color::WHITE) };
        CHECK(inaccuracy.moves.size() == 1);
        CHECK(inaccuracy.moves[0].ply == 1);
        CHECK(inaccuracy.moves[0].mover == Color::WHITE);
        CHECK(inaccuracy.moves[0].loss > 0.0909 && inaccuracy.moves[0].loss < 0.0911);
        CHECK(inaccuracy.moves[0].lossCentipawns == 100);
        CHECK(inaccuracy.moves[0].judgement == Judgement::INACCURACY);

        const auto blunder{ core::assess_game({ Cp(0), Cp(-200) }, Color::WHITE) };
        CHECK(blunder.moves[0].loss > 0.1761 && blunder.moves[0].loss < 0.1763);
        CHECK(blunder.moves[0].judgement == Judgement::BLUNDER);

        const auto mistake{ core::assess_game({ Cp(0), Cp(-140) }, Color::WHITE) };
        CHECK(mistake.moves[0].judgement == Judgement::MISTAKE);

        // The same score is a gain for White if it is higher, so there is no loss.
        const auto gain{ core::assess_game({ Cp(0), Cp(150) }, Color::WHITE) };
        CHECK(gain.moves[0].loss == 0.0);
        CHECK(gain.moves[0].lossCentipawns == 0);
        CHECK(gain.moves[0].judgement == Judgement::NORMAL);
    }

    void TestBlackMoves()
    {
        // Black moves first: the scores are from the point of view of White, so a rising score is bad for Black.
        const auto game{ core::assess_game({ Cp(0), Cp(200), Cp(180) }, Color::BLACK) };
        CHECK(game.moves.size() == 2);
        CHECK(game.moves[0].mover == Color::BLACK);
        CHECK(game.moves[0].judgement == Judgement::BLUNDER);
        CHECK(game.moves[0].lossCentipawns == 200);
        CHECK(game.moves[1].mover == Color::WHITE);
        CHECK(game.moves[1].judgement == Judgement::NORMAL);

        // And a falling score is bad for White.
        const auto normal{ core::assess_game({ Cp(0), Cp(-200) }, Color::BLACK) };
        CHECK(normal.moves[0].loss == 0.0);
    }

    void TestDecidedPositions()
    {
        // A loss in centipawns is a small thing when the game is decided anyway: +1000 -> +900 is almost nothing.
        const auto decided{ core::assess_game({ Cp(1000), Cp(900) }, Color::WHITE) };
        CHECK(decided.moves[0].lossCentipawns == 100);
        CHECK(decided.moves[0].loss < 0.02);
        CHECK(decided.moves[0].judgement == Judgement::NORMAL);

        // The same 100 centipawns in an equal position cost an inaccuracy.
        CHECK(core::assess_game({ Cp(0), Cp(-100) }, Color::WHITE).moves[0].judgement == Judgement::INACCURACY);
    }

    void TestMates()
    {
        // From +300 into a mate for Black: the whole chance is gone. The loss in centipawns has a limit.
        const auto into{ core::assess_game({ Cp(300), Mate(-2) }, Color::WHITE) };
        CHECK(into.moves[0].loss > 0.74 && into.moves[0].loss < 0.76);
        CHECK(into.moves[0].lossCentipawns == 1000);
        CHECK(into.moves[0].judgement == Judgement::BLUNDER);

        // Missing a mate: from mate in 3 to +200 is a loss of the win, but not a gain for anybody.
        const auto missed{ core::assess_game({ Mate(3), Cp(200) }, Color::WHITE) };
        CHECK(missed.moves[0].loss > 0.3);
        CHECK(missed.moves[0].judgement == Judgement::BLUNDER);

        // A mate that stays a mate is no loss, even when it gets longer.
        CHECK(core::assess_game({ Mate(2), Mate(4) }, Color::WHITE).moves[0].judgement == Judgement::NORMAL);

        // A checkmate that is given: the last position of a game has no engine line, the caller says what it is.
        CHECK(core::checkmate_score(Color::WHITE).WhiteShare() == 1.0);
        CHECK(core::checkmate_score(Color::BLACK).WhiteShare() == 0.0);

        // White gives the checkmate with half-move 3. The move is the best one, so it costs nothing.
        const auto mate{
            core::assess_game({ Cp(0), Cp(50), Cp(100), core::checkmate_score(Color::WHITE) }, Color::WHITE)
        };
        CHECK(mate.moves[2].mover == Color::WHITE);
        CHECK(mate.moves[2].judgement == Judgement::NORMAL);
    }

    void TestSides()
    {
        // Half-moves 1 to 5. White: 0 -> +20 (fine), +20 -> -100 (loses 10.9 points: a mistake),
        // -450 -> -1000 (loses 13.6 points: a mistake, and 550 centipawns). Black plays well.
        const auto game{ core::assess_game({ Cp(0), Cp(20), Cp(20), Cp(-100), Cp(-450), Cp(-1000) }, Color::WHITE) };

        CHECK(game.moves.size() == 5);
        CHECK(game.white.moves == 3);
        CHECK(game.black.moves == 2);
        CHECK(game.white.inaccuracies == 0);
        CHECK(game.white.mistakes == 2);
        CHECK(game.white.blunders == 0);
        CHECK(game.black.inaccuracies == 0 && game.black.mistakes == 0 && game.black.blunders == 0);
        CHECK(game.black.averageCentipawnLoss == 0.0);

        // White lost 0, 120 and 550 centipawns: the average is 223.33...
        CHECK(game.white.averageCentipawnLoss > 223.3 && game.white.averageCentipawnLoss < 223.4);
        CHECK(game.Side(Color::WHITE).moves == 3);
        CHECK(game.Side(Color::BLACK).moves == 2);

        CHECK(game.At(0) == nullptr);
        CHECK(game.At(6) == nullptr);
        CHECK(game.At(4) != nullptr && game.At(4)->mover == Color::BLACK);
        CHECK(game.At(3) != nullptr && game.At(3)->ply == 3);
    }

    void TestCounts()
    {
        // The reference values are from the formula: White loses 9.1, 12.6 and 31.4 points in half-moves 1, 3 and 5
        // (an inaccuracy, a mistake and a blunder). Black loses 9.1 and 12.6 in half-moves 2 and 4 by moving the
        // score back to 0, and nothing in half-move 6.
        const auto game{ core::assess_game({ Cp(0), Cp(-100), Cp(0), Cp(-140), Cp(0), Cp(-400), Cp(-450) },
                                           Color::WHITE) };

        CHECK(game.white.moves == 3);
        CHECK(game.white.inaccuracies == 1);
        CHECK(game.white.mistakes == 1);
        CHECK(game.white.blunders == 1);
        CHECK(game.black.moves == 3);
        CHECK(game.black.inaccuracies == 1);
        CHECK(game.black.mistakes == 1);
        CHECK(game.black.blunders == 0);
    }

    void TestShortGames()
    {
        CHECK(core::assess_game({}, Color::WHITE).moves.empty());
        CHECK(core::assess_game({ Cp(0) }, Color::WHITE).moves.empty());
        CHECK(core::assess_game({ Cp(0) }, Color::WHITE).white.averageCentipawnLoss == 0.0);
    }

    void TestFindError()
    {
        // Half-moves: 3 is a blunder of White, 4 an inaccuracy of Black, 6 a mistake of Black, 7 a blunder of White.
        const std::vector<Score> scores{ Cp(0), Cp(10), Cp(10), Cp(-400), Cp(-300), Cp(-300), Cp(-150), Cp(-900) };
        const auto game{ core::assess_game(scores, Color::WHITE) };

        CHECK(game.moves[2].judgement == Judgement::BLUNDER);
        CHECK(game.moves[3].judgement == Judgement::INACCURACY);
        CHECK(game.moves[5].judgement == Judgement::MISTAKE);
        CHECK(game.moves[6].judgement == Judgement::BLUNDER);

        // Forward and backward. The half-move to start at is not looked at.
        CHECK(core::find_error(game, 0, true, Judgement::MISTAKE) == 3);
        CHECK(core::find_error(game, 3, true, Judgement::MISTAKE) == 6);
        CHECK(core::find_error(game, 3, true, Judgement::INACCURACY) == 4);
        CHECK(core::find_error(game, 6, true, Judgement::MISTAKE) == 7);
        CHECK(core::find_error(game, 7, false, Judgement::BLUNDER) == 3);
        CHECK(core::find_error(game, 7, false, Judgement::MISTAKE) == 6);

        // The ends of the game.
        CHECK(!core::find_error(game, 7, true, Judgement::INACCURACY).has_value());
        CHECK(!core::find_error(game, 3, false, Judgement::BLUNDER).has_value());
        CHECK(!core::find_error(game, 1, false, Judgement::INACCURACY).has_value());

        // A start outside of the game is moved to its edge.
        CHECK(core::find_error(game, 100, false, Judgement::BLUNDER) == 7);
        CHECK(core::find_error(game, -5, true, Judgement::BLUNDER) == 3);

        // Only the moves of one side.
        CHECK(!core::find_error(game, 0, true, Judgement::BLUNDER, Color::BLACK).has_value());
        CHECK(core::find_error(game, 0, true, Judgement::MISTAKE, Color::BLACK) == 6);
        CHECK(core::find_error(game, 0, true, Judgement::INACCURACY, Color::BLACK) == 4);
        CHECK(core::find_error(game, 3, true, Judgement::BLUNDER, Color::WHITE) == 7);

        // A game without errors, and without moves.
        CHECK(!core::find_error(core::assess_game({ Cp(0), Cp(10), Cp(10) }, Color::WHITE), 0, true,
                                Judgement::INACCURACY).has_value());
        CHECK(!core::find_error(core::GameAssessment{}, 0, true, Judgement::INACCURACY).has_value());
    }
} // namespace

int main()
{
    TestJudgeLoss();
    TestSymbols();
    TestLossOfOneMove();
    TestBlackMoves();
    TestDecidedPositions();
    TestMates();
    TestSides();
    TestCounts();
    TestShortGames();
    TestFindError();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
