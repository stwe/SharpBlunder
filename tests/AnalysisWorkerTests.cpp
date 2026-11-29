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
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include "Check.h"
#include "engine/AnalysisWorker.h"

namespace
{
    namespace core = sg::chess::core;
    namespace engine = sg::chess::engine;
    using core::Score;

    // What the evaluators of a test share: how many were made and ended, how many positions were asked for, and
    // whether the evaluation waits.
    struct Shared
    {
        std::atomic<int> made{ 0 };
        std::atomic<int> ended{ 0 };
        std::atomic<int> calls{ 0 };
        std::mutex mutex;
        std::condition_variable condition;
        bool open{ false };

        void Open()
        {
            {
                const std::lock_guard lock{ mutex };
                open = true;
            }

            condition.notify_all();
        }
    };

    // An evaluator that does not answer until the test opens the gate. It stops if the cancel flag is set.
    class GatedEvaluator final : public core::PositionEvaluator
    {
    public:
        explicit GatedEvaluator(Shared& t_shared, const bool t_gated)
            : m_shared(t_shared)
            , m_gated(t_gated)
        {
            ++m_shared.made;
        }

        ~GatedEvaluator() noexcept override
        {
            ++m_shared.ended;
        }

        [[nodiscard]] std::string Name() const override
        {
            return "Gated 1.0";
        }

        [[nodiscard]] core::EvaluationResult Evaluate(const std::string&, const int t_depth,
                                                      const std::atomic<bool>* t_cancel) override
        {
            ++m_shared.calls;

            std::unique_lock lock{ m_shared.mutex };

            while (m_gated && !m_shared.open)
            {
                if (t_cancel != nullptr && t_cancel->load())
                {
                    core::EvaluationResult result;
                    result.cancelled = true;

                    return result;
                }

                m_shared.condition.wait_for(lock, std::chrono::milliseconds{ 5 });
            }

            core::EvaluationResult result;
            result.eval = core::PositionEval{ Score{ Score::Kind::CENTIPAWNS, 10 }, "e2e4", t_depth };

            return result;
        }

    private:
        Shared& m_shared;
        bool m_gated;
    };

    // A game of two moves.
    core::AnalysisJob Job()
    {
        core::AnalysisJob job;
        job.source = "chess.com";
        job.id = "abc";
        job.startFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
        job.moves = { "e2e4", "e7e5" };
        job.steps = { { job.startFen, std::nullopt },
                      { "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1", std::nullopt },
                      { "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq e6 0 2", std::nullopt } };

        return job;
    }

    // Waits for a condition, but not for ever: a test that hangs is worse than one that fails.
    template <typename F>
    bool WaitFor(F t_condition)
    {
        const auto end{ std::chrono::steady_clock::now() + std::chrono::seconds{ 10 } };

        while (std::chrono::steady_clock::now() < end)
        {
            if (t_condition())
            {
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds{ 5 });
        }

        return false;
    }

    engine::AnalysisWorker::EvaluatorFactory Gated(Shared& t_shared, const bool t_gated = true)
    {
        return [&t_shared, t_gated]() -> std::unique_ptr<core::PositionEvaluator>
        { return std::make_unique<GatedEvaluator>(t_shared, t_gated); };
    }

    void TestRun()
    {
        Shared shared;
        engine::AnalysisWorker worker{ Gated(shared) };

        CHECK(!worker.IsRunning());
        CHECK(!worker.TakeResult().has_value());
        CHECK(worker.GetProgress().total == 0);

        // The first position waits: the worker runs and the progress is known. The window is free.
        CHECK(worker.Start(Job(), 18));
        CHECK(worker.IsRunning());
        CHECK(WaitFor([&]() { return shared.calls == 1; }));
        CHECK(worker.GetProgress().total == 3);
        CHECK(worker.GetProgress().done == 0);

        // A second start while it runs does nothing, and there is no result yet.
        CHECK(!worker.Start(Job(), 18));
        CHECK(!worker.TakeResult().has_value());

        shared.Open();
        CHECK(WaitFor([&]() { return !worker.IsRunning(); }));

        // The result comes once. The engine of the run has ended with it.
        auto result{ worker.TakeResult() };
        CHECK(result.has_value());
        CHECK(result->analysis.has_value());
        CHECK(result->analysis->IsComplete());
        CHECK(result->analysis->positions.size() == 3);
        CHECK(result->analysis->engine == "Gated 1.0");
        CHECK(result->analysis->depth == 18);
        CHECK(result->analysis->id == "abc");
        CHECK(worker.GetProgress().done == 3);
        CHECK(!worker.TakeResult().has_value());
        CHECK(shared.made == 1);
        CHECK(shared.ended == 1);

        // After the end, a new analysis can start, with a new engine.
        CHECK(worker.Start(Job(), 12));
        CHECK(WaitFor([&]() { return !worker.IsRunning(); }));
        CHECK(worker.TakeResult()->analysis->depth == 12);
        CHECK(shared.made == 2);
        CHECK(shared.ended == 2);
    }

    void TestCancel()
    {
        Shared shared;
        engine::AnalysisWorker worker{ Gated(shared) };

        CHECK(worker.Start(Job(), 18));
        CHECK(WaitFor([&]() { return shared.calls == 1; }));

        // The position that waits is stopped. The result says "cancelled", and the engine has ended.
        worker.Cancel();
        CHECK(WaitFor([&]() { return !worker.IsRunning(); }));
        const auto result{ worker.TakeResult() };
        CHECK(result.has_value());
        CHECK(result->cancelled);
        CHECK(!result->analysis.has_value());
        CHECK(result->error.empty());
        CHECK(shared.ended == 1);

        // Cancel without a running analysis is fine, and a stopped analysis does not stop the next one.
        worker.Cancel();
        shared.Open();
        CHECK(worker.Start(Job(), 18));
        CHECK(WaitFor([&]() { return !worker.IsRunning(); }));
        CHECK(worker.TakeResult()->analysis.has_value());
    }

    void TestDestructorStopsTheWorker()
    {
        Shared shared;

        {
            engine::AnalysisWorker worker{ Gated(shared) };
            CHECK(worker.Start(Job(), 18));
            CHECK(WaitFor([&]() { return shared.calls == 1; }));

            // The worker goes away while the engine waits: it must neither hang nor crash.
        }

        CHECK(shared.ended == 1);
    }

    void TestEngineThatCannotStart()
    {
        // The factory throws, e.g. because Stockfish is not installed: the result has the text. Nothing is thrown.
        int calls{ 0 };
        Shared shared;
        engine::AnalysisWorker worker{ [&]() -> std::unique_ptr<core::PositionEvaluator>
                                       {
                                           if (++calls == 1)
                                           {
                                               throw std::runtime_error("Cannot start Stockfish");
                                           }

                                           return std::make_unique<GatedEvaluator>(shared, false);
                                       } };

        CHECK(worker.Start(Job(), 12));
        CHECK(WaitFor([&]() { return !worker.IsRunning(); }));
        const auto failed{ worker.TakeResult() };
        CHECK(failed.has_value());
        CHECK(!failed->analysis.has_value());
        CHECK(!failed->cancelled);
        CHECK(failed->error == "Cannot start Stockfish");

        // The next try works.
        CHECK(worker.Start(Job(), 12));
        CHECK(WaitFor([&]() { return !worker.IsRunning(); }));
        CHECK(worker.TakeResult()->analysis.has_value());

        // A factory that gives nothing is a failure, too.
        engine::AnalysisWorker nothing{ []() -> std::unique_ptr<core::PositionEvaluator> { return nullptr; } };
        CHECK(nothing.Start(Job(), 12));
        CHECK(WaitFor([&]() { return !nothing.IsRunning(); }));
        CHECK(!nothing.TakeResult()->error.empty());
    }
} // namespace

int main()
{
    TestRun();
    TestCancel();
    TestDestructorStopsTheWorker();
    TestEngineThatCannotStart();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
