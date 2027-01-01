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
    sg::chess::core::Score Cp(const int t_value)
    {
        return sg::chess::core::Score{ sg::chess::core::Score::Kind::CENTIPAWNS, t_value };
    }

    sg::chess::core::Score Mate(const int t_moves)
    {
        return sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, t_moves };
    }

    void TestJudgeLoss()
    {
        // 5, 10 and 15 percentage points. The limit itself belongs to the worse judgement.
        CHECK(sg::chess::core::judge_loss(0.0) == sg::chess::core::Judgement::NORMAL);
        CHECK(sg::chess::core::judge_loss(0.049) == sg::chess::core::Judgement::NORMAL);
        CHECK(sg::chess::core::judge_loss(0.05) == sg::chess::core::Judgement::INACCURACY);
        CHECK(sg::chess::core::judge_loss(0.099) == sg::chess::core::Judgement::INACCURACY);
        CHECK(sg::chess::core::judge_loss(0.10) == sg::chess::core::Judgement::MISTAKE);
        CHECK(sg::chess::core::judge_loss(0.149) == sg::chess::core::Judgement::MISTAKE);
        CHECK(sg::chess::core::judge_loss(0.15) == sg::chess::core::Judgement::BLUNDER);
        CHECK(sg::chess::core::judge_loss(1.0) == sg::chess::core::Judgement::BLUNDER);

        // A loss below zero is not a loss.
        CHECK(sg::chess::core::judge_loss(-0.5) == sg::chess::core::Judgement::NORMAL);
    }

    void TestSymbols()
    {
        CHECK(std::string{ sg::chess::core::judgement_symbol(sg::chess::core::Judgement::NORMAL) }.empty());
        CHECK(std::string{ sg::chess::core::judgement_symbol(sg::chess::core::Judgement::INACCURACY) } == "?!");
        CHECK(std::string{ sg::chess::core::judgement_symbol(sg::chess::core::Judgement::MISTAKE) } == "?");
        CHECK(std::string{ sg::chess::core::judgement_symbol(sg::chess::core::Judgement::BLUNDER) } == "??");

        // The numbers of the NAGs in PGN: 6 is "dubious", 2 is "poor", 4 is "very poor".
        CHECK(sg::chess::core::judgement_nag(sg::chess::core::Judgement::NORMAL) == 0);
        CHECK(sg::chess::core::judgement_nag(sg::chess::core::Judgement::INACCURACY) == 6);
        CHECK(sg::chess::core::judgement_nag(sg::chess::core::Judgement::MISTAKE) == 2);
        CHECK(sg::chess::core::judgement_nag(sg::chess::core::Judgement::BLUNDER) == 4);

        // The tests run in English.
        CHECK(sg::chess::core::describe_judgement(sg::chess::core::Judgement::INACCURACY) == "Inaccuracy");
        CHECK(sg::chess::core::describe_judgement(sg::chess::core::Judgement::MISTAKE) == "Mistake");
        CHECK(sg::chess::core::describe_judgement(sg::chess::core::Judgement::BLUNDER) == "Blunder");
        CHECK(sg::chess::core::describe_judgement(sg::chess::core::Judgement::NORMAL).empty());
    }

    void TestLossOfOneMove()
    {
        // White moves from an equal position. The winning chances (reference values from the formula of lichess):
        // 0 -> -100 loses 9.1 points, 0 -> -200 loses 17.6, 0 -> -400 loses 31.4 (the first one is an inaccuracy).
        const auto inaccuracy{ sg::chess::core::assess_game({ Cp(0), Cp(-100) }, sg::chess::core::Color::WHITE) };
        CHECK(inaccuracy.moves.size() == 1);
        CHECK(inaccuracy.moves[0].ply == 1);
        CHECK(inaccuracy.moves[0].mover == sg::chess::core::Color::WHITE);
        CHECK(inaccuracy.moves[0].loss > 0.0909 && inaccuracy.moves[0].loss < 0.0911);
        CHECK(inaccuracy.moves[0].lossCentipawns == 100);
        CHECK(inaccuracy.moves[0].judgement == sg::chess::core::Judgement::INACCURACY);

        const auto blunder{ sg::chess::core::assess_game({ Cp(0), Cp(-200) }, sg::chess::core::Color::WHITE) };
        CHECK(blunder.moves[0].loss > 0.1761 && blunder.moves[0].loss < 0.1763);
        CHECK(blunder.moves[0].judgement == sg::chess::core::Judgement::BLUNDER);

        const auto mistake{ sg::chess::core::assess_game({ Cp(0), Cp(-140) }, sg::chess::core::Color::WHITE) };
        CHECK(mistake.moves[0].judgement == sg::chess::core::Judgement::MISTAKE);

        // The same score is a gain for White if it is higher, so there is no loss.
        const auto gain{ sg::chess::core::assess_game({ Cp(0), Cp(150) }, sg::chess::core::Color::WHITE) };
        CHECK(gain.moves[0].loss == 0.0);
        CHECK(gain.moves[0].lossCentipawns == 0);
        CHECK(gain.moves[0].judgement == sg::chess::core::Judgement::NORMAL);
    }

    void TestBlackMoves()
    {
        // Black moves first: the scores are from the point of view of White, so a rising score is bad for Black.
        const auto game{ sg::chess::core::assess_game({ Cp(0), Cp(200), Cp(180) }, sg::chess::core::Color::BLACK) };
        CHECK(game.moves.size() == 2);
        CHECK(game.moves[0].mover == sg::chess::core::Color::BLACK);
        CHECK(game.moves[0].judgement == sg::chess::core::Judgement::BLUNDER);
        CHECK(game.moves[0].lossCentipawns == 200);
        CHECK(game.moves[1].mover == sg::chess::core::Color::WHITE);
        CHECK(game.moves[1].judgement == sg::chess::core::Judgement::NORMAL);

        // And a falling score is bad for White.
        const auto normal{ sg::chess::core::assess_game({ Cp(0), Cp(-200) }, sg::chess::core::Color::BLACK) };
        CHECK(normal.moves[0].loss == 0.0);
    }

    void TestDecidedPositions()
    {
        // A loss in centipawns is a small thing when the game is decided anyway: +1000 -> +900 is almost nothing.
        const auto decided{ sg::chess::core::assess_game({ Cp(1000), Cp(900) }, sg::chess::core::Color::WHITE) };
        CHECK(decided.moves[0].lossCentipawns == 100);
        CHECK(decided.moves[0].loss < 0.02);
        CHECK(decided.moves[0].judgement == sg::chess::core::Judgement::NORMAL);

        // The same 100 centipawns in an equal position cost an inaccuracy.
        CHECK(sg::chess::core::assess_game({ Cp(0), Cp(-100) }, sg::chess::core::Color::WHITE).moves[0].judgement
              == sg::chess::core::Judgement::INACCURACY);
    }

    void TestMates()
    {
        // From +300 into a mate for Black: the whole chance is gone. The loss in centipawns has a limit.
        const auto into{ sg::chess::core::assess_game({ Cp(300), Mate(-2) }, sg::chess::core::Color::WHITE) };
        CHECK(into.moves[0].loss > 0.74 && into.moves[0].loss < 0.76);
        CHECK(into.moves[0].lossCentipawns == 1000);
        CHECK(into.moves[0].judgement == sg::chess::core::Judgement::BLUNDER);

        // Missing a mate: from mate in 3 to +200 is a loss of the win, but not a gain for anybody.
        const auto missed{ sg::chess::core::assess_game({ Mate(3), Cp(200) }, sg::chess::core::Color::WHITE) };
        CHECK(missed.moves[0].loss > 0.3);
        CHECK(missed.moves[0].judgement == sg::chess::core::Judgement::BLUNDER);

        // A mate that stays a mate is no loss, even when it gets longer.
        CHECK(sg::chess::core::assess_game({ Mate(2), Mate(4) }, sg::chess::core::Color::WHITE).moves[0].judgement
              == sg::chess::core::Judgement::NORMAL);

        // A checkmate that is given: the last position of a game has no engine line, the caller says what it is.
        CHECK(sg::chess::core::checkmate_score(sg::chess::core::Color::WHITE).WhiteShare() == 1.0);
        CHECK(sg::chess::core::checkmate_score(sg::chess::core::Color::BLACK).WhiteShare() == 0.0);

        // White gives the checkmate with half-move 3. The move is the best one, so it costs nothing.
        const auto mate{ sg::chess::core::assess_game(
            { Cp(0), Cp(50), Cp(100), sg::chess::core::checkmate_score(sg::chess::core::Color::WHITE) },
            sg::chess::core::Color::WHITE) };
        CHECK(mate.moves[2].mover == sg::chess::core::Color::WHITE);
        CHECK(mate.moves[2].judgement == sg::chess::core::Judgement::NORMAL);
    }

    void TestSides()
    {
        // Half-moves 1 to 5. White: 0 -> +20 (fine), +20 -> -100 (loses 10.9 points: a mistake),
        // -450 -> -1000 (loses 13.6 points: a mistake, and 550 centipawns). Black plays well.
        const auto game{ sg::chess::core::assess_game({ Cp(0), Cp(20), Cp(20), Cp(-100), Cp(-450), Cp(-1000) },
                                                      sg::chess::core::Color::WHITE) };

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
        CHECK(game.Side(sg::chess::core::Color::WHITE).moves == 3);
        CHECK(game.Side(sg::chess::core::Color::BLACK).moves == 2);

        CHECK(game.At(0) == nullptr);
        CHECK(game.At(6) == nullptr);
        CHECK(game.At(4) != nullptr && game.At(4)->mover == sg::chess::core::Color::BLACK);
        CHECK(game.At(3) != nullptr && game.At(3)->ply == 3);
    }

    void TestCounts()
    {
        // The reference values are from the formula: White loses 9.1, 12.6 and 31.4 points in half-moves 1, 3 and 5
        // (an inaccuracy, a mistake and a blunder). Black loses 9.1 and 12.6 in half-moves 2 and 4 by moving the
        // score back to 0, and nothing in half-move 6.
        const auto game{ sg::chess::core::assess_game({ Cp(0), Cp(-100), Cp(0), Cp(-140), Cp(0), Cp(-400), Cp(-450) },
                                                      sg::chess::core::Color::WHITE) };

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
        CHECK(sg::chess::core::assess_game({}, sg::chess::core::Color::WHITE).moves.empty());
        CHECK(sg::chess::core::assess_game({ Cp(0) }, sg::chess::core::Color::WHITE).moves.empty());
        CHECK(sg::chess::core::assess_game({ Cp(0) }, sg::chess::core::Color::WHITE).white.averageCentipawnLoss == 0.0);
    }

    void TestFindError()
    {
        // Half-moves: 3 is a blunder of White, 4 an inaccuracy of Black, 6 a mistake of Black, 7 a blunder of White.
        const std::vector<sg::chess::core::Score> scores{ Cp(0), Cp(10), Cp(10), Cp(-400), Cp(-300), Cp(-300), Cp(-150),
                                                          Cp(-900) };
        const auto game{ sg::chess::core::assess_game(scores, sg::chess::core::Color::WHITE) };

        CHECK(game.moves[2].judgement == sg::chess::core::Judgement::BLUNDER);
        CHECK(game.moves[3].judgement == sg::chess::core::Judgement::INACCURACY);
        CHECK(game.moves[5].judgement == sg::chess::core::Judgement::MISTAKE);
        CHECK(game.moves[6].judgement == sg::chess::core::Judgement::BLUNDER);

        // Forward and backward. The half-move to start at is not looked at.
        CHECK(sg::chess::core::find_error(game, 0, true, sg::chess::core::Judgement::MISTAKE) == 3);
        CHECK(sg::chess::core::find_error(game, 3, true, sg::chess::core::Judgement::MISTAKE) == 6);
        CHECK(sg::chess::core::find_error(game, 3, true, sg::chess::core::Judgement::INACCURACY) == 4);
        CHECK(sg::chess::core::find_error(game, 6, true, sg::chess::core::Judgement::MISTAKE) == 7);
        CHECK(sg::chess::core::find_error(game, 7, false, sg::chess::core::Judgement::BLUNDER) == 3);
        CHECK(sg::chess::core::find_error(game, 7, false, sg::chess::core::Judgement::MISTAKE) == 6);

        // The ends of the game.
        CHECK(!sg::chess::core::find_error(game, 7, true, sg::chess::core::Judgement::INACCURACY).has_value());
        CHECK(!sg::chess::core::find_error(game, 3, false, sg::chess::core::Judgement::BLUNDER).has_value());
        CHECK(!sg::chess::core::find_error(game, 1, false, sg::chess::core::Judgement::INACCURACY).has_value());

        // A start outside of the game is moved to its edge.
        CHECK(sg::chess::core::find_error(game, 100, false, sg::chess::core::Judgement::BLUNDER) == 7);
        CHECK(sg::chess::core::find_error(game, -5, true, sg::chess::core::Judgement::BLUNDER) == 3);

        // Only the moves of one side.
        CHECK(!sg::chess::core::find_error(game, 0, true, sg::chess::core::Judgement::BLUNDER,
                                           sg::chess::core::Color::BLACK).has_value());
        CHECK(sg::chess::core::find_error(game, 0, true, sg::chess::core::Judgement::MISTAKE,
                                          sg::chess::core::Color::BLACK) == 6);
        CHECK(sg::chess::core::find_error(game, 0, true, sg::chess::core::Judgement::INACCURACY,
                                          sg::chess::core::Color::BLACK) == 4);
        CHECK(sg::chess::core::find_error(game, 3, true, sg::chess::core::Judgement::BLUNDER,
                                          sg::chess::core::Color::WHITE) == 7);

        // A game without errors, and without moves.
        CHECK(!sg::chess::core::find_error(sg::chess::core::assess_game({ Cp(0), Cp(10), Cp(10) },
                                                                        sg::chess::core::Color::WHITE), 0, true,
                                           sg::chess::core::Judgement::INACCURACY).has_value());
        CHECK(!sg::chess::core::find_error(sg::chess::core::GameAssessment{}, 0, true,
                                           sg::chess::core::Judgement::INACCURACY).has_value());
    }

    void TestAccuracy()
    {
        using sg::chess::core::Score;
        const Score equal{ Score::Kind::CENTIPAWNS, 0 };
        const Score lost{ Score::Kind::CENTIPAWNS, -800 };

        // One move without a loss: 100. Black has not moved.
        const auto good{ sg::chess::core::assess_game({ equal, equal }, sg::chess::core::Color::WHITE) };
        CHECK(good.white.accuracy && *good.white.accuracy > 99.9);
        CHECK(!good.black.accuracy);

        const auto bad{ sg::chess::core::assess_game({ equal, lost }, sg::chess::core::Color::WHITE) };
        CHECK(bad.white.accuracy && *bad.white.accuracy < 20.0);
    }
} // namespace

int main()
{
    TestAccuracy();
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
