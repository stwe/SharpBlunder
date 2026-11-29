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
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "core/GameAnalysis.h"
#include "core/GameState.h"
#include "core/Piece.h"
#include "core/PositionEvaluator.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // AnalysisJob
    //-------------------------------------------------

    /**
     * @brief One position of the main line, and what is known about it without an engine.
     */
    struct AnalysisStep
    {
        std::string fen; ///< The position
        std::optional<PositionEval> fixed; ///< The evaluation, if the game is over in this position (no engine needed)
    };

    /**
     * @brief Everything that is needed to analyze the main line of a game. It does not refer to the game any more,
     *        so it can be given to another thread.
     */
    struct AnalysisJob
    {
        std::string source; ///< Where the game comes from. May be empty
        std::string id; ///< The id of the game at its source. May be empty
        std::string startFen; ///< The position before the first move
        Color sideToMoveAtStart{ Color::WHITE }; ///< The side that makes the first move
        std::vector<std::string> moves; ///< The moves of the main line in UCI notation
        std::vector<AnalysisStep> steps; ///< One step for each position: steps[0] is the start position
    };

    /**
     * @brief Makes the job for the main line of a game.
     *
     * A position in which the game is over (checkmate, stalemate, too little material) gets its evaluation here, so
     * the engine is never asked about it: it has no moves to search.
     *
     * @param t_game The game. Variations are not part of the job.
     * @param t_source Where the game comes from, e.g. "chess.com". May be empty.
     * @param t_id The id of the game at its source. May be empty.
     *
     * @return The job.
     */
    [[nodiscard]] AnalysisJob make_analysis_job(const GameState& t_game, const std::string& t_source,
                                                const std::string& t_id);

    //-------------------------------------------------
    // Running
    //-------------------------------------------------

    /**
     * @brief What came out of an analysis.
     */
    struct AnalysisOutcome
    {
        std::optional<GameAnalysis> analysis; ///< The analysis. Empty if it was stopped or failed
        bool cancelled{ false }; ///< The cancel flag was set
        std::string error; ///< Why it failed (the engine has failed). Empty if it worked or was stopped
    };

    /**
     * @brief The progress of an analysis: positions that are done, and all positions.
     */
    using AnalysisProgress = std::function<void(int, int)>;

    /**
     * @brief Evaluates all positions of a job, one after the other. This blocks, so call it from a worker thread.
     *
     * A position that came before in the same game (the same pieces, the same side to move, the same rights) is not
     * evaluated again.
     *
     * @param t_job The job.
     * @param t_evaluator Says how good a position is.
     * @param t_depth How deep to search.
     * @param t_progress Called at the start (0 done) and after every position. May be empty.
     * @param t_cancel If it becomes true, the work stops after the position that is being evaluated. May be null.
     *
     * @return The analysis, or the reason why there is none.
     */
    [[nodiscard]] AnalysisOutcome run_analysis(const AnalysisJob& t_job, PositionEvaluator& t_evaluator, int t_depth,
                                               const AnalysisProgress& t_progress, const std::atomic<bool>* t_cancel);
} // namespace sg::chess::core
