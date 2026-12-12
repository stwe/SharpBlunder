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

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include "Check.h"
#include "core/AnalysisJob.h"
#include "core/Assessment.h"
#include "core/Util.h"
#include "engine/AnalysisWorker.h"
#include "engine/StockfishEvaluator.h"

namespace
{
    // The exit code that CTest counts as "skipped".
    constexpr int SKIPPED{ 77 };

    // Depths that are low enough to be quick, and high enough to find a mate in one.
    constexpr int QUICK_DEPTH{ 10 };

    std::string g_executable;

    // The fool's mate: 1. f3 e5 2. g4 Qh4#. Black gives the checkmate.
    const char* const FOOL_FENS[]{
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "rnbqkbnr/pppppppp/8/8/8/5P2/PPPPP1PP/RNBQKBNR b KQkq - 0 1",
        "rnbqkbnr/pppp1ppp/8/4p3/8/5P2/PPPPP1PP/RNBQKBNR w KQkq e6 0 2",
        "rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq g3 0 2",
        "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3",
    };

    void TestNameAndStartPosition()
    {
        sg::chess::engine::StockfishEvaluator evaluator{ g_executable };

        CHECK(evaluator.Name().starts_with("Stockfish"));

        const auto result{ evaluator.Evaluate(FOOL_FENS[0], QUICK_DEPTH, nullptr) };

        // The start position is about equal, a little better for White. The best move is a move in UCI notation.
        CHECK(result.eval.has_value());
        CHECK(!result.cancelled);
        CHECK(result.error.empty());
        CHECK(result.eval->score.kind == sg::chess::core::Score::Kind::CENTIPAWNS);
        CHECK(result.eval->score.value > -100 && result.eval->score.value < 150);
        CHECK(result.eval->depth >= QUICK_DEPTH);
        CHECK(sg::chess::core::Move::FromUci(result.eval->best).has_value());
    }

    void TestPointOfView()
    {
        sg::chess::engine::StockfishEvaluator evaluator{ g_executable };

        // White mates in one with Ra8. The score is a mate for White: positive. The best move is a1a8.
        const auto white{ evaluator.Evaluate("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1", QUICK_DEPTH, nullptr) };
        CHECK(white.eval.has_value());
        CHECK(white.eval->score == (sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, 1 }));
        CHECK(white.eval->best == "a1a8");

        // Black mates in one with Ra1. From White's point of view it is a mate against White: negative.
        const auto black{ evaluator.Evaluate("r5k1/5ppp/8/8/8/8/5PPP/6K1 b - - 0 1", QUICK_DEPTH, nullptr) };
        CHECK(black.eval.has_value());
        CHECK(black.eval->score == (sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, -1 }));
        CHECK(black.eval->best == "a8a1");

        // Black has a queen against nothing. It is bad for White, whoever is to move.
        for (const char* fen : { "4k3/8/8/8/8/8/8/q3K3 w - - 0 1", "4k3/8/8/8/8/8/8/q3K3 b - - 0 1" })
        {
            const auto result{ evaluator.Evaluate(fen, QUICK_DEPTH, nullptr) };
            CHECK(result.eval.has_value());
            CHECK(result.eval->score.WhiteShare() < 0.1);
        }

        // The same for White: a queen against nothing is good for White.
        const auto queen{ evaluator.Evaluate("4k3/8/8/8/8/8/8/Q3K3 w - - 0 1", QUICK_DEPTH, nullptr) };
        CHECK(queen.eval.has_value());
        CHECK(queen.eval->score.WhiteShare() > 0.9);
    }

    void TestCancel()
    {
        sg::chess::engine::StockfishEvaluator evaluator{ g_executable };

        // A flag that is set before the start: nothing is sent.
        std::atomic<bool> already{ true };
        const auto skipped{ evaluator.Evaluate(FOOL_FENS[0], 60, &already) };
        CHECK(skipped.cancelled);
        CHECK(!skipped.eval.has_value());

        // A search to depth 60 would take for ever. The flag is set after a moment, and the search stops quickly.
        std::atomic<bool> cancel{ false };
        std::thread stopper{ [&]()
                             {
                                 std::this_thread::sleep_for(std::chrono::milliseconds{ 300 });
                                 cancel = true;
                             } };

        const auto start{ std::chrono::steady_clock::now() };
        const auto stopped{ evaluator.Evaluate(FOOL_FENS[0], 60, &cancel) };
        const auto elapsed{ std::chrono::steady_clock::now() - start };
        stopper.join();

        CHECK(stopped.cancelled);
        CHECK(!stopped.eval.has_value());
        CHECK(elapsed < std::chrono::seconds{ 5 });

        // The engine is still in step with the program: the next answer is the answer to the next question, not the
        // "bestmove" of the stopped search. A mate in one is a good test for that.
        const auto next{ evaluator.Evaluate("6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1", QUICK_DEPTH, nullptr) };
        CHECK(next.eval.has_value());
        CHECK(next.eval->score == (sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, 1 }));
    }

    void TestWholeGame()
    {
        // The fool's mate through the real chain: job, worker, engine, assessment.
        sg::chess::core::AnalysisJob job;
        job.startFen = FOOL_FENS[0];
        job.moves = { "f2f3", "e7e5", "g2g4", "d8h4" };

        for (int i{ 0 }; i < 4; ++i)
        {
            job.steps.push_back({ FOOL_FENS[i], std::nullopt });
        }

        const sg::chess::core::PositionEval matedBlack{
            sg::chess::core::checkmate_score(sg::chess::core::Color::BLACK), "", 0
        };
        job.steps.push_back({ FOOL_FENS[4], matedBlack });

        sg::chess::engine::AnalysisWorker worker{
            []() -> std::unique_ptr<sg::chess::core::PositionEvaluator>
            { return std::make_unique<sg::chess::engine::StockfishEvaluator>(g_executable); }
        };
        CHECK(worker.Start(job, QUICK_DEPTH));

        const auto end{ std::chrono::steady_clock::now() + std::chrono::seconds{ 60 } };

        while (worker.IsRunning() && std::chrono::steady_clock::now() < end)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds{ 10 });
        }

        const auto outcome{ worker.TakeResult() };
        CHECK(outcome.has_value());
        CHECK(outcome->error.empty());
        CHECK(outcome->analysis.has_value());

        if (!outcome || !outcome->analysis)
        {
            return;
        }

        const sg::chess::core::GameAnalysis& analysis{ *outcome->analysis };
        CHECK(analysis.IsComplete());
        CHECK(analysis.engine.starts_with("Stockfish"));
        CHECK(analysis.positions.size() == 5);

        // After 2. g4, Black mates in one. From White's point of view this is a mate against White.
        CHECK(analysis.positions[3].score == (sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, -1 }));
        CHECK(analysis.positions[3].best == "d8h4");
        CHECK(analysis.positions[4].score == sg::chess::core::checkmate_score(sg::chess::core::Color::BLACK));

        // 2. g4 is the blunder of the game: the position was about equal, and White has walked into a mate.
        const auto assessment{ sg::chess::core::assess_game(analysis.Scores(), job.sideToMoveAtStart) };
        CHECK(assessment.moves.size() == 4);
        CHECK(assessment.moves[2].mover == sg::chess::core::Color::WHITE);
        CHECK(assessment.moves[2].judgement == sg::chess::core::Judgement::BLUNDER);
        CHECK(assessment.moves[3].judgement == sg::chess::core::Judgement::NORMAL);
        CHECK(assessment.white.blunders >= 1);
        CHECK(assessment.black.blunders == 0);
    }
} // namespace

int main(const int t_argc, char** t_argv)
{
    // Like main() of the program: writing to an engine that is gone must give an exception, not end the process.
    std::signal(SIGPIPE, SIG_IGN);

    g_executable = sg::chess::core::stockfish_path(t_argc, t_argv);

    // Without Stockfish there is nothing to test. CTest shows "skipped" for the exit code 77.
    try
    {
        const sg::chess::engine::StockfishEvaluator probe{ g_executable };
    }
    catch (const std::exception& t_error)
    {
        std::cout << "Stockfish is not available (" << t_error.what() << "): skipped\n";

        return SKIPPED;
    }

    TestNameAndStartPosition();
    TestPointOfView();
    TestCancel();
    TestWholeGame();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
