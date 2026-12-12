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

#include <ctime>
#include <map>
#include <utility>
#include "core/AnalysisJob.h"
#include "core/Assessment.h"
#include "core/DrawRules.h"

namespace
{
    // The first four fields of a FEN say what a position is: pieces, side to move, castling rights, en passant. The
    // two counters are not part of it, so a position that comes again is the same.
    constexpr int KEY_FIELDS{ 4 };

    std::string KeyOf(const std::string& t_fen)
    {
        std::size_t end{ 0 };

        for (int field{ 0 }; field < KEY_FIELDS; ++field)
        {
            end = t_fen.find(' ', end);

            if (end == std::string::npos)
            {
                return t_fen;
            }

            ++end;
        }

        return t_fen.substr(0, end - 1);
    }

    // What is known about a position without asking the engine.
    std::optional<sg::chess::core::PositionEval> FixedEvaluation(const sg::chess::core::PositionInfo& t_info)
    {
        if (t_info.IsCheckmate())
        {
            // The side to move is mated: the other side has won.
            const sg::chess::core::Color winner{ t_info.position.SideToMove() == sg::chess::core::Color::WHITE
                                                 ? sg::chess::core::Color::BLACK : sg::chess::core::Color::WHITE };

            return sg::chess::core::PositionEval{ sg::chess::core::checkmate_score(winner), "", 0 };
        }

        if (t_info.IsStalemate() || sg::chess::core::is_insufficient_material(t_info.position))
        {
            return sg::chess::core::PositionEval{ sg::chess::core::Score{ sg::chess::core::Score::Kind::CENTIPAWNS, 0 },
                                                  "", 0 };
        }

        return std::nullopt;
    }
} // namespace

//-------------------------------------------------
// AnalysisJob
//-------------------------------------------------

sg::chess::core::AnalysisJob sg::chess::core::make_analysis_job(const GameState& t_game, const std::string& t_source,
                                                                const std::string& t_id)
{
    AnalysisJob job;
    job.source = t_source;
    job.id = t_id;

    GameState::NodeId id{ 0 };

    // The first child is the main line. Every node on the way is one position.
    while (true)
    {
        const GameState::Node& node{ t_game.At(id) };

        job.steps.push_back({ node.info.position.ToFen(), FixedEvaluation(node.info) });

        if (node.move)
        {
            job.moves.push_back(node.move->ToUci());
        }

        if (node.children.empty())
        {
            break;
        }

        id = node.children.front();
    }

    job.startFen = job.steps.front().fen;
    job.sideToMoveAtStart = t_game.At(0).info.position.SideToMove();

    return job;
}

//-------------------------------------------------
// Running
//-------------------------------------------------

sg::chess::core::AnalysisOutcome sg::chess::core::run_analysis(const AnalysisJob& t_job,
                                                               PositionEvaluator& t_evaluator, const int t_depth,
                                                               const AnalysisProgress& t_progress,
                                                               const std::atomic<bool>* t_cancel)
{
    AnalysisOutcome outcome;
    GameAnalysis analysis;
    analysis.source = t_job.source;
    analysis.id = t_job.id;
    analysis.engine = t_evaluator.Name();
    analysis.depth = t_depth;
    analysis.startFen = t_job.startFen;
    analysis.moves = t_job.moves;
    analysis.createdAt = static_cast<std::int64_t>(std::time(nullptr));

    const int total{ static_cast<int>(t_job.steps.size()) };
    std::map<std::string, sg::chess::core::PositionEval> seen;

    if (t_progress)
    {
        t_progress(0, total);
    }

    for (int i{ 0 }; i < total; ++i)
    {
        if (t_cancel != nullptr && t_cancel->load())
        {
            outcome.cancelled = true;

            return outcome;
        }

        const AnalysisStep& step{ t_job.steps[static_cast<std::size_t>(i)] };
        const std::string key{ KeyOf(step.fen) };

        if (step.fixed)
        {
            analysis.positions.push_back(*step.fixed);
        }
        else if (const auto same{ seen.find(key) }; same != seen.end())
        {
            analysis.positions.push_back(same->second);
        }
        else
        {
            EvaluationResult result{ t_evaluator.Evaluate(step.fen, t_depth, t_cancel) };

            if (result.cancelled)
            {
                outcome.cancelled = true;

                return outcome;
            }

            if (!result.eval)
            {
                outcome.error = result.error.empty() ? "The engine gave no evaluation" : result.error;

                return outcome;
            }

            seen[key] = *result.eval;
            analysis.positions.push_back(std::move(*result.eval));
        }

        if (t_progress)
        {
            t_progress(i + 1, total);
        }
    }

    outcome.analysis = std::move(analysis);

    return outcome;
}
