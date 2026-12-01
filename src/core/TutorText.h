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

#include <string>
#include "core/Assessment.h"
#include "core/GameAnalysis.h"

namespace sg::chess::core
{
    /**
     * @brief Writes the comment of the tutor for one move of a game, from fixed templates.
     *
     * The text only uses what the engine has found: how much the move cost, the mate that is allowed or missed,
     * and the move that was better. It states no reasons that the engine did not give. A language model can write
     * more later, behind the same place on the screen.
     *
     * @param t_analysis The analysis of the game: scores and best moves of the positions.
     * @param t_assessment The assessment made from the scores.
     * @param t_ply The half-move to comment on. 0 is the position before the first move: a general hint is written.
     * @param t_playedLabel The move that was played as it is written in the list, e.g. "14...Qxf2".
     * @param t_betterLabel The better move as it is written in the list, e.g. "14...Nf6". Empty if there is no better
     *        move (the move played was the best one, or the engine has none). It is only used for a move that cost
     *        something.
     *
     * @return The text in the language of the user, or an empty text if there is no such half-move.
     */
    [[nodiscard]] std::string tutor_comment(const GameAnalysis& t_analysis, const GameAssessment& t_assessment,
                                            int t_ply, const std::string& t_playedLabel,
                                            const std::string& t_betterLabel);

    /**
     * @brief Tells whether the engine had a better move than the one that was played.
     *
     * @param t_analysis The analysis.
     * @param t_ply The half-move, 1 is the first.
     *
     * @return True if the engine's best move for the position before the half-move is another move than the one that
     *         was played.
     */
    [[nodiscard]] bool has_better_move(const GameAnalysis& t_analysis, int t_ply);
} // namespace sg::chess::core
