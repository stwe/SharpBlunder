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
#include <optional>
#include <string>
#include "core/GameAnalysis.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // EvaluationResult
    //-------------------------------------------------

    /**
     * @brief The answer of an evaluator for one position.
     */
    struct EvaluationResult
    {
        std::optional<PositionEval> eval; ///< The evaluation. Empty if there is none
        bool cancelled{ false }; ///< True if the work was stopped because the cancel flag was set
        std::string error; ///< Why there is no evaluation (the engine failed). Empty if there is one or it was stopped
    };

    //-------------------------------------------------
    // PositionEvaluator
    //-------------------------------------------------

    /**
     * @brief Something that can say how good a position is: in the program it is the engine.
     *
     * The tests have a fake one with fixed answers, so that nothing in the analysis of a game needs a chess engine.
     */
    class PositionEvaluator
    {
    public:
        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        PositionEvaluator() = default;
        PositionEvaluator(const PositionEvaluator& t_other) = delete;
        PositionEvaluator(PositionEvaluator&& t_other) noexcept = delete;
        PositionEvaluator& operator=(const PositionEvaluator& t_other) = delete;
        PositionEvaluator& operator=(PositionEvaluator&& t_other) noexcept = delete;
        virtual ~PositionEvaluator() noexcept = default;

        //-------------------------------------------------
        // Evaluation
        //-------------------------------------------------

        /**
         * @brief Gives the name of the engine, e.g. "Stockfish 16".
         *
         * @return The name.
         */
        [[nodiscard]] virtual std::string Name() const = 0;

        /**
         * @brief Evaluates a position. This blocks until the evaluation is ready.
         *
         * @param t_fen The position as FEN. It is not a position where the game is over.
         * @param t_depth How deep to search.
         * @param t_cancel If it becomes true while this runs, the work stops. May be null.
         *
         * @return The evaluation with the score from the point of view of White, or the reason why there is none.
         */
        [[nodiscard]] virtual EvaluationResult Evaluate(const std::string& t_fen, int t_depth,
                                                        const std::atomic<bool>* t_cancel) = 0;
    };
} // namespace sg::chess::core
