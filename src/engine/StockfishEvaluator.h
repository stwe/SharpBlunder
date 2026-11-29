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
#include <string>
#include "core/PositionEvaluator.h"
#include "engine/Engine.h"

namespace sg::chess::engine
{
    //-------------------------------------------------
    // StockfishEvaluator
    //-------------------------------------------------

    /**
     * @brief Evaluates positions with a Stockfish process of its own.
     *
     * It is made for the analysis of a whole game: one position after the other, each searched to a depth, then the
     * score is final. It does not share a process with the live analysis, so the two do not disturb each other (but
     * they share the processor).
     */
    class StockfishEvaluator final : public core::PositionEvaluator
    {
    public:
        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Starts the engine.
         *
         * @param t_executable The name or the path of Stockfish.
         *
         * @throws std::runtime_error If the engine cannot be started.
         */
        explicit StockfishEvaluator(const std::string& t_executable);

        /**
         * @brief Ends the engine.
         */
        ~StockfishEvaluator() noexcept override = default;

        //-------------------------------------------------
        // PositionEvaluator
        //-------------------------------------------------

        /**
         * @brief Gives the name that the engine reported.
         *
         * @return The name, e.g. "Stockfish 16".
         */
        [[nodiscard]] std::string Name() const override;

        /**
         * @brief Searches a position to a depth.
         *
         * If the cancel flag is set during the search, the engine is told to stop, and the answer is "cancelled".
         * The engine stays usable.
         *
         * @param t_fen The position. It must have at least one legal move.
         * @param t_depth The depth in plies.
         * @param t_cancel The cancel flag. May be null.
         *
         * @return The evaluation from the point of view of White, or the reason why there is none.
         */
        [[nodiscard]] core::EvaluationResult Evaluate(const std::string& t_fen, int t_depth,
                                                      const std::atomic<bool>* t_cancel) override;

    private:
        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        Engine m_engine; ///< The process
        bool m_failed{ false }; ///< The process has stopped or the pipe is broken: nothing works any more
    };
} // namespace sg::chess::engine
