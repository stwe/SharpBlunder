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
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Check.h"
#include "FakeRules.h"
#include "core/AnalysisJob.h"
#include "core/Assessment.h"

namespace
{
    namespace core = sg::chess::core;
    namespace tests = sg::chess::tests;
    using core::Color;
    using core::Move;
    using core::Position;
    using core::PositionInfo;
    using core::Score;

    // The FEN as the program writes it (a FEN of the tests may be spelled a little differently).
    std::string Norm(const std::string& t_fen)
    {
        return Position::FromFen(t_fen).ToFen();
    }

    Score Cp(const int t_value)
    {
        return Score{ Score::Kind::CENTIPAWNS, t_value };
    }

    // An evaluator without an engine: it knows the scores of some positions and gives 0 for the others.
    class FakeEvaluator final : public core::PositionEvaluator
    {
    public:
        std::map<std::string, Score> scores; ///< By FEN
        std::vector<std::string> asked; ///< The positions that were asked for, in order
        std::vector<int> depths; ///< The depths that were asked for
        int cancelAtCall{ 0 }; ///< The call (1, 2, ...) that sets the flag and answers "cancelled". 0: never
        int failAtCall{ 0 }; ///< The call that fails. 0: never
        std::string failText{ "engine is gone" };
        std::atomic<bool>* flag{ nullptr }; ///< The flag that is set at cancelAtCall

        [[nodiscard]] std::string Name() const override
        {
            return "Fake 1.0";
        }

        [[nodiscard]] core::EvaluationResult Evaluate(const std::string& t_fen, const int t_depth,
                                                      const std::atomic<bool>*) override
        {
            asked.push_back(t_fen);
            depths.push_back(t_depth);
            const int call{ static_cast<int>(asked.size()) };

            core::EvaluationResult result;

            if (call == cancelAtCall)
            {
                if (flag != nullptr)
                {
                    *flag = true;
                }

                result.cancelled = true;

                return result;
            }

            if (call == failAtCall)
            {
                result.error = failText;

                return result;
            }

            const auto known{ scores.find(t_fen) };
            result.eval = core::PositionEval{ known != scores.end() ? known->second : Cp(0), "e2e4", t_depth };

            return result;
        }
    };

    // Rules that are written down for a few positions. A position that is not written down has no moves and is not
    // in check: it is a stalemate. This is enough to make positions where the game is over.
    class ScriptedRules final : public core::RulesProvider
    {
    public:
        void Add(const std::string& t_from, const std::string& t_uci, const std::string& t_to)
        {
            m_moves[Norm(t_from)].emplace_back(t_uci, Norm(t_to));
        }

        void SetCheck(const std::string& t_fen)
        {
            m_check.push_back(Norm(t_fen));
        }

        [[nodiscard]] PositionInfo Describe(const Position& t_position) override
        {
            PositionInfo info;
            info.position = t_position;

            if (const auto it{ m_moves.find(t_position.ToFen()) }; it != m_moves.end())
            {
                for (const auto& [uci, next] : it->second)
                {
                    info.legalMoves.push_back(*Move::FromUci(uci));
                }
            }

            info.inCheck = std::ranges::find(m_check, t_position.ToFen()) != m_check.end();

            return info;
        }

        [[nodiscard]] PositionInfo Play(const Position& t_position, const Move& t_move) override
        {
            for (const auto& [uci, next] : m_moves.at(t_position.ToFen()))
            {
                if (uci == t_move.ToUci())
                {
                    return Describe(Position::FromFen(next));
                }
            }

            throw std::runtime_error("not written down");
        }

    private:
        std::map<std::string, std::vector<std::pair<std::string, std::string>>> m_moves;
        std::vector<std::string> m_check;
    };

    // The fool's mate: 1. f3 e5 2. g4 Qh4#. Black gives the checkmate.
    const char* const FOOL_0{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" };
    const char* const FOOL_1{ "rnbqkbnr/pppppppp/8/8/8/5P2/PPPPP1PP/RNBQKBNR b KQkq - 0 1" };
    const char* const FOOL_2{ "rnbqkbnr/pppp1ppp/8/4p3/8/5P2/PPPPP1PP/RNBQKBNR w KQkq e6 0 2" };
    const char* const FOOL_3{ "rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq g3 0 2" };
    const char* const FOOL_4{ "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3" };

    void TestJobOfAGame()
    {
        tests::FakeRules rules;
        core::GameState game{ rules };
        CHECK(game.Play(*Move::FromUci("e2e4")));
        CHECK(game.Play(*Move::FromUci("e7e5")));
        CHECK(game.Play(*Move::FromUci("g1f3")));

        const core::AnalysisJob job{ core::make_analysis_job(game, "chess.com", "abc-123") };

        CHECK(job.source == "chess.com");
        CHECK(job.id == "abc-123");
        CHECK(job.startFen == Norm(Position::START_FEN.data()));
        CHECK(job.sideToMoveAtStart == Color::WHITE);
        CHECK(job.moves == (std::vector<std::string>{ "e2e4", "e7e5", "g1f3" }));
        CHECK(job.steps.size() == 4);
        CHECK(job.steps[0].fen == job.startFen);
        CHECK(job.steps[1].fen == Norm(tests::AFTER_E4));
        CHECK(job.steps[3].fen == Norm(tests::AFTER_E4_E5_NF3));

        // Nothing is over, so every position needs the engine.
        for (const core::AnalysisStep& step : job.steps)
        {
            CHECK(!step.fixed.has_value());
        }
    }

    void TestJobFollowsTheMainLine()
    {
        tests::FakeRules rules;
        core::GameState game{ rules };
        CHECK(game.Play(*Move::FromUci("e2e4")));
        CHECK(game.Play(*Move::FromUci("e7e5")));

        // A variation (1... c5) is not part of the job, and neither is where the game is looking now.
        game.GoToStart();
        CHECK(game.Play(*Move::FromUci("e2e4")));
        CHECK(game.Play(*Move::FromUci("c7c5")));

        const core::AnalysisJob job{ core::make_analysis_job(game, "", "") };
        CHECK(job.moves == (std::vector<std::string>{ "e2e4", "e7e5" }));
        CHECK(job.steps.size() == 3);
        CHECK(job.steps[2].fen == Norm(tests::AFTER_E4_E5));

        // A game without moves has one position.
        tests::FakeRules other;
        const core::GameState empty{ other };
        const core::AnalysisJob single{ core::make_analysis_job(empty, "", "") };
        CHECK(single.steps.size() == 1);
        CHECK(single.moves.empty());
    }

    void TestJobWithCheckmate()
    {
        ScriptedRules rules;
        rules.Add(FOOL_0, "f2f3", FOOL_1);
        rules.Add(FOOL_1, "e7e5", FOOL_2);
        rules.Add(FOOL_2, "g2g4", FOOL_3);
        rules.Add(FOOL_3, "d8h4", FOOL_4);
        rules.SetCheck(FOOL_4);

        core::GameState game{ rules, Position::FromFen(FOOL_0) };

        for (const char* uci : { "f2f3", "e7e5", "g2g4", "d8h4" })
        {
            CHECK(game.Play(*Move::FromUci(uci)));
        }

        const core::AnalysisJob job{ core::make_analysis_job(game, "", "") };
        CHECK(job.steps.size() == 5);

        // The last position is a checkmate by Black: the engine is not asked, the score is known.
        for (std::size_t i{ 0 }; i < 4; ++i)
        {
            CHECK(!job.steps[i].fixed.has_value());
        }

        CHECK(job.steps[4].fixed.has_value());
        CHECK(job.steps[4].fixed->score == core::checkmate_score(Color::BLACK));
        CHECK(job.steps[4].fixed->best.empty());
        CHECK(job.steps[4].fixed->depth == 0);

        FakeEvaluator evaluator;
        const auto outcome{ core::run_analysis(job, evaluator, 12, {}, nullptr) };

        CHECK(outcome.analysis.has_value());
        CHECK(evaluator.asked.size() == 4);
        CHECK(outcome.analysis->positions[4].score == core::checkmate_score(Color::BLACK));

        // White's moves were all bad in the end, and the whole thing is a loss for White at the last move.
        const auto assessment{ core::assess_game(outcome.analysis->Scores(), job.sideToMoveAtStart) };
        CHECK(assessment.moves.size() == 4);
        CHECK(assessment.moves[3].mover == Color::BLACK);
        CHECK(assessment.moves[3].judgement == core::Judgement::NORMAL);
    }

    void TestJobWithOtherEndings()
    {
        // Stalemate: Black to move, no moves, not in check.
        ScriptedRules rules;
        const core::GameState stalemate{ rules, Position::FromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1") };
        const core::AnalysisJob job{ core::make_analysis_job(stalemate, "", "") };
        CHECK(job.steps.size() == 1);
        CHECK(job.steps[0].fixed.has_value());
        CHECK(job.steps[0].fixed->score == Cp(0));
        CHECK(job.sideToMoveAtStart == Color::BLACK);

        // Two kings: nobody can win, so the evaluation is known even if there are moves.
        ScriptedRules kings;
        kings.Add("8/8/8/8/8/8/8/K6k w - - 0 1", "a1a2", "8/8/8/8/8/8/K7/7k b - - 1 1");
        const core::GameState draw{ kings, Position::FromFen("8/8/8/8/8/8/8/K6k w - - 0 1") };
        const core::AnalysisJob drawJob{ core::make_analysis_job(draw, "", "") };
        CHECK(drawJob.steps[0].fixed.has_value());
        CHECK(drawJob.steps[0].fixed->score == Cp(0));
    }

    core::AnalysisJob ThreePositions()
    {
        tests::FakeRules rules;
        core::GameState game{ rules };
        static_cast<void>(game.Play(*Move::FromUci("e2e4")));
        static_cast<void>(game.Play(*Move::FromUci("e7e5")));
        static_cast<void>(game.Play(*Move::FromUci("g1f3")));

        return core::make_analysis_job(game, "chess.com", "id1");
    }

    void TestRun()
    {
        const core::AnalysisJob job{ ThreePositions() };
        FakeEvaluator evaluator;
        evaluator.scores[job.steps[1].fen] = Cp(25);
        evaluator.scores[job.steps[3].fen] = Cp(-300);

        std::vector<std::pair<int, int>> progress;
        const auto outcome{ core::run_analysis(
            job, evaluator, 14, [&](const int t_done, const int t_total) { progress.emplace_back(t_done, t_total); },
            nullptr) };

        CHECK(outcome.analysis.has_value());
        CHECK(!outcome.cancelled);
        CHECK(outcome.error.empty());

        const core::GameAnalysis& analysis{ *outcome.analysis };
        CHECK(analysis.IsComplete());
        CHECK(analysis.source == "chess.com");
        CHECK(analysis.id == "id1");
        CHECK(analysis.engine == "Fake 1.0");
        CHECK(analysis.depth == 14);
        CHECK(analysis.startFen == job.startFen);
        CHECK(analysis.moves == job.moves);
        CHECK(analysis.createdAt > 0);
        CHECK(analysis.positions.size() == 4);
        CHECK(analysis.positions[0].score == Cp(0));
        CHECK(analysis.positions[1].score == Cp(25));
        CHECK(analysis.positions[3].score == Cp(-300));
        CHECK(analysis.positions[3].depth == 14);

        // Every position was asked for once, with the depth that was wanted.
        CHECK(evaluator.asked.size() == 4);
        CHECK(evaluator.asked[0] == job.steps[0].fen);
        CHECK(evaluator.depths == (std::vector<int>{ 14, 14, 14, 14 }));

        // The progress: before the start, and after each position.
        CHECK(progress == (std::vector<std::pair<int, int>>{ { 0, 4 }, { 1, 4 }, { 2, 4 }, { 3, 4 }, { 4, 4 } }));

        // The result fits the game, so it can be found again for it. And it is the input of the assessment: half-move
        // 3 is White's 2. Nf3, and the score falls from 0 to -300 there: that is a blunder of White.
        CHECK(core::analysis_matches(analysis, job.startFen, job.moves, 14));
        const auto assessment{ core::assess_game(analysis.Scores(), job.sideToMoveAtStart) };
        CHECK(assessment.moves.size() == 3);
        CHECK(assessment.moves[0].judgement == core::Judgement::NORMAL);
        CHECK(assessment.moves[1].mover == Color::BLACK);
        CHECK(assessment.moves[1].judgement == core::Judgement::NORMAL);
        CHECK(assessment.moves[2].mover == Color::WHITE);
        CHECK(assessment.moves[2].judgement == core::Judgement::BLUNDER);

        // Without a function for the progress, it works, too.
        FakeEvaluator quiet;
        CHECK(core::run_analysis(job, quiet, 10, {}, nullptr).analysis.has_value());
    }

    void TestRepeatedPositions()
    {
        // The same position twice (only the counters differ): the engine is asked once.
        core::AnalysisJob job;
        job.startFen = Norm(Position::START_FEN.data());
        job.steps = { { "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", std::nullopt },
                      { "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1", std::nullopt },
                      { "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 4 3", std::nullopt },
                      { "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w Qkq - 4 3", std::nullopt } };
        job.moves = { "e2e4", "e4e2", "a1a1" };

        FakeEvaluator evaluator;
        evaluator.scores[job.steps[0].fen] = Cp(17);
        const auto outcome{ core::run_analysis(job, evaluator, 10, {}, nullptr) };

        CHECK(outcome.analysis.has_value());

        // Position 2 is the same as position 0 (same pieces, side to move, rights, en passant). Position 3 has other
        // castling rights, so it is another position.
        CHECK(evaluator.asked.size() == 3);
        CHECK(outcome.analysis->positions[2].score == Cp(17));
    }

    void TestCancel()
    {
        const core::AnalysisJob job{ ThreePositions() };

        // The flag is set before the start: nothing is done.
        FakeEvaluator first;
        std::atomic<bool> already{ true };
        const auto stopped{ core::run_analysis(job, first, 12, {}, &already) };
        CHECK(stopped.cancelled);
        CHECK(!stopped.analysis.has_value());
        CHECK(first.asked.empty());

        // The flag is set while the second position is evaluated: the evaluator says "cancelled".
        FakeEvaluator second;
        std::atomic<bool> flag{ false };
        second.flag = &flag;
        second.cancelAtCall = 2;
        int lastDone{ -1 };
        const auto cut{ core::run_analysis(job, second, 12, [&](const int t_done, int) { lastDone = t_done; }, &flag) };
        CHECK(cut.cancelled);
        CHECK(!cut.analysis.has_value());
        CHECK(cut.error.empty());
        CHECK(second.asked.size() == 2);
        CHECK(lastDone == 1);

        // The flag is set by somebody else between two positions: the work stops before the next one.
        FakeEvaluator third;
        std::atomic<bool> other{ false };
        const auto between{ core::run_analysis(
            job, third, 12, [&](const int t_done, int) { other = t_done == 2; }, &other) };
        CHECK(between.cancelled);
        CHECK(third.asked.size() == 2);
    }

    void TestFailure()
    {
        const core::AnalysisJob job{ ThreePositions() };

        FakeEvaluator broken;
        broken.failAtCall = 3;
        const auto outcome{ core::run_analysis(job, broken, 12, {}, nullptr) };
        CHECK(!outcome.analysis.has_value());
        CHECK(!outcome.cancelled);
        CHECK(outcome.error == "engine is gone");
        CHECK(broken.asked.size() == 3);

        // An evaluator that does not say why gets a text anyway.
        FakeEvaluator silent;
        silent.failAtCall = 1;
        silent.failText = "";
        const auto unknown{ core::run_analysis(job, silent, 12, {}, nullptr) };
        CHECK(!unknown.analysis.has_value());
        CHECK(!unknown.error.empty());
    }
} // namespace

int main()
{
    TestJobOfAGame();
    TestJobFollowsTheMainLine();
    TestJobWithCheckmate();
    TestJobWithOtherEndings();
    TestRun();
    TestRepeatedPositions();
    TestCancel();
    TestFailure();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
