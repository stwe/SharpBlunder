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

#include <chrono>
#include <exception>
#include "core/Log.h"
#include "engine/AnalysisWorker.h"

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::engine::AnalysisWorker::AnalysisWorker(EvaluatorFactory t_factory)
    : m_factory(std::move(t_factory))
{
}

sg::chess::engine::AnalysisWorker::~AnalysisWorker() noexcept
{
    m_cancel = true;

    if (m_thread.joinable())
    {
        m_thread.join();
    }
}

//-------------------------------------------------
// Control
//-------------------------------------------------

bool sg::chess::engine::AnalysisWorker::Start(core::AnalysisJob t_job, const int t_depth)
{
    if (m_running)
    {
        return false;
    }

    // The last worker has finished its work (m_running is false), so this does not wait.
    if (m_thread.joinable())
    {
        m_thread.join();
    }

    {
        const std::lock_guard lock{ m_mutex };
        m_progress = { 0, static_cast<int>(t_job.steps.size()) };
        m_result.reset();
    }

    m_cancel = false;
    m_running = true;

    core::Log::Info("Analysis: started ({} positions, depth {})", t_job.steps.size(), t_depth);

    m_thread = std::thread{
        [this, job = std::move(t_job), t_depth]()
        {
            const auto start{ std::chrono::steady_clock::now() };
            core::AnalysisOutcome outcome;

            try
            {
                // The engine lives only as long as this work. It is made here: starting it takes a moment.
                const std::unique_ptr<core::PositionEvaluator> evaluator{ m_factory() };

                if (!evaluator)
                {
                    outcome.error = "The engine could not be started";
                }
                else
                {
                    outcome = core::run_analysis(
                        job, *evaluator, t_depth,
                        [this](const int t_done, const int t_total)
                        {
                            const std::lock_guard lock{ m_mutex };
                            m_progress = { t_done, t_total };
                        },
                        &m_cancel);
                }
            }
            catch (const std::exception& t_error)
            {
                outcome.analysis.reset();
                outcome.error = t_error.what();
            }
            catch (...)
            {
                outcome.analysis.reset();
                outcome.error = "The analysis failed";
            }

            const auto milliseconds{ std::chrono::duration_cast<std::chrono::milliseconds>(
                                         std::chrono::steady_clock::now() - start)
                                         .count() };

            if (!outcome.error.empty())
            {
                core::Log::Error("Analysis: failed after {} ms: {}", milliseconds, outcome.error);
            }
            else if (outcome.cancelled)
            {
                core::Log::Info("Analysis: cancelled after {} ms", milliseconds);
            }
            else
            {
                core::Log::Info("Analysis: finished in {} ms ({} positions, depth {})", milliseconds,
                                outcome.analysis ? outcome.analysis->positions.size() : 0, t_depth);
            }

            {
                const std::lock_guard lock{ m_mutex };
                m_result = std::move(outcome);
            }

            // After the result is there: whoever sees "not running" can take it.
            m_running = false;
        }
    };

    return true;
}

void sg::chess::engine::AnalysisWorker::Cancel()
{
    m_cancel = true;
}

//-------------------------------------------------
// State
//-------------------------------------------------

bool sg::chess::engine::AnalysisWorker::IsRunning() const noexcept
{
    return m_running;
}

sg::chess::engine::AnalysisWorker::Progress sg::chess::engine::AnalysisWorker::GetProgress() const
{
    const std::lock_guard lock{ m_mutex };

    return m_progress;
}

std::optional<sg::chess::core::AnalysisOutcome> sg::chess::engine::AnalysisWorker::TakeResult()
{
    const std::lock_guard lock{ m_mutex };
    std::optional<core::AnalysisOutcome> result;
    result.swap(m_result);

    return result;
}
