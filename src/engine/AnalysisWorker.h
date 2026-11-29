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

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include "core/AnalysisJob.h"
#include "core/PositionEvaluator.h"

namespace sg::chess::engine
{
    //-------------------------------------------------
    // AnalysisWorker
    //-------------------------------------------------

    /**
     * @brief Runs the analysis of a game (core::run_analysis()) in a thread of its own, so that the window stays free.
     *
     * The window asks every frame: IsRunning() and Progress() for a progress bar, and TakeResult() to get the
     * analysis when it is ready. Only one analysis runs at a time. The engine is started when the work begins and
     * ended when it is over, so nothing runs while nobody analyzes a game.
     */
    class AnalysisWorker
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief Makes the evaluator. It is called in the worker thread. It may throw if the engine cannot be
         *        started: then the result has the error.
         */
        using EvaluatorFactory = std::function<std::unique_ptr<core::PositionEvaluator>()>;

        /**
         * @brief How far the work is: positions that are done, and all positions.
         */
        struct Progress
        {
            int done{ 0 }; ///< Positions that are finished
            int total{ 0 }; ///< All positions of the game
        };

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the worker.
         *
         * @param t_factory Makes a new evaluator for every analysis.
         */
        explicit AnalysisWorker(EvaluatorFactory t_factory);
        AnalysisWorker(const AnalysisWorker& t_other) = delete;
        AnalysisWorker(AnalysisWorker&& t_other) noexcept = delete;
        AnalysisWorker& operator=(const AnalysisWorker& t_other) = delete;
        AnalysisWorker& operator=(AnalysisWorker&& t_other) noexcept = delete;

        /**
         * @brief Stops a running analysis and waits for the thread to end.
         */
        ~AnalysisWorker() noexcept;

        //-------------------------------------------------
        // Control
        //-------------------------------------------------

        /**
         * @brief Starts an analysis in the background.
         *
         * @param t_job The game. The job is copied: it does not need the game any more.
         * @param t_depth How deep the engine searches in every position.
         *
         * @return False if an analysis is running already. Then nothing was started.
         */
        [[nodiscard]] bool Start(core::AnalysisJob t_job, int t_depth);

        /**
         * @brief Asks the running analysis to stop. It stops soon (after the position that is being searched).
         */
        void Cancel();

        //-------------------------------------------------
        // State
        //-------------------------------------------------

        /**
         * @brief Tells whether an analysis is running.
         *
         * @return True from Start() until the thread has put its result away.
         */
        [[nodiscard]] bool IsRunning() const noexcept;

        /**
         * @brief Gives the progress of the running analysis.
         *
         * @return A copy of the last progress. Zeros if none has started.
         */
        [[nodiscard]] Progress GetProgress() const;

        /**
         * @brief Hands over the result of the last analysis, once.
         *
         * @return The result if an analysis has ended and nobody has taken it yet, otherwise std::nullopt.
         */
        [[nodiscard]] std::optional<core::AnalysisOutcome> TakeResult();

    private:
        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        EvaluatorFactory m_factory; ///< Makes the engine for a run
        std::thread m_thread; ///< The worker. Joined before the next start and in the destructor
        std::atomic<bool> m_running{ false }; ///< True while the worker works
        std::atomic<bool> m_cancel{ false }; ///< Set by Cancel(), read by the evaluation
        mutable std::mutex m_mutex; ///< Protects m_progress and m_result
        Progress m_progress; ///< The last progress
        std::optional<core::AnalysisOutcome> m_result; ///< The result, until it is taken
    };
} // namespace sg::chess::engine
