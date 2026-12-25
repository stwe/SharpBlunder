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
#include <vector>
#include "core/GameState.h"
#include "ui/BoardOverlay.h"
#include "ui/MoveInput.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // Helpers for the boards of the training page
    //-------------------------------------------------

    /**
     * @brief Plays a move on the board, if it is legal there.
     *
     * @param t_game The board.
     * @param t_uci The move in UCI notation.
     *
     * @return True if the move was played.
     */
    bool play_uci(core::GameState& t_game, const std::string& t_uci);

    /**
     * @brief Gives the moves that lead to the position on the board.
     *
     * @param t_game The board.
     *
     * @return The moves in UCI notation, the first move first.
     */
    [[nodiscard]] std::vector<std::string> board_line(const core::GameState& t_game);

    /**
     * @brief Builds the text of the moves that lead to the position on the board, e.g. "1. e4 e5 2. Nf3".
     *
     * @param t_game The board.
     *
     * @return The text. Empty at the start position.
     */
    [[nodiscard]] std::string board_line_text(const core::GameState& t_game);

    /**
     * @brief Says what is highlighted on the board: the last move, a check and what the user does with the mouse.
     *
     * @param t_game The board.
     * @param t_input The mouse input on that board.
     *
     * @return The overlay, without an arrow.
     */
    [[nodiscard]] BoardOverlay board_overlay(const core::GameState& t_game, const MoveInput& t_input);
}
