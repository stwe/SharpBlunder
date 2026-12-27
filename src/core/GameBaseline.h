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
#include "core/GameState.h"
#include "core/Pgn.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // GameBaseline
    //-------------------------------------------------

    /**
     * @brief Remembers a game as it was saved or taken over, to tell later whether the user has work on the board
     *        that would be lost.
     *
     * The moves, the comments and the tags count. The tags of the opening do not: the program writes them itself.
     */
    class GameBaseline
    {
    public:
        /**
         * @brief Takes the game as it is now as saved.
         *
         * @param t_game The moves.
         * @param t_headers The tags.
         */
        void Set(const GameState& t_game, const PgnHeaders& t_headers);

        /**
         * @brief Tells whether something would be lost.
         *
         * A board without a move and without a comment on the game has nothing to lose, whatever its tags say.
         *
         * @param t_game The moves.
         * @param t_headers The tags.
         *
         * @return True if the game has content that differs from the one of Set().
         */
        [[nodiscard]] bool HasUnsavedWork(const GameState& t_game, const PgnHeaders& t_headers) const;

    private:
        std::string m_saved; ///< The text of the saved game. Empty before the first Set()
    };
}
