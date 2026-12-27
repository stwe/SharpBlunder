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

#include "core/GameBaseline.h"

namespace
{
    // The game as text, without what the program writes on its own.
    std::string Content(const sg::chess::core::GameState& t_game, sg::chess::core::PgnHeaders t_headers)
    {
        for (const char* name : { "ECO", "Opening", "Variation", "SubVariation" })
        {
            t_headers.Remove(name);
        }

        return sg::chess::core::pgn_write(t_game, t_headers);
    }
}

//-------------------------------------------------
// GameBaseline
//-------------------------------------------------

void sg::chess::core::GameBaseline::Set(const GameState& t_game, const PgnHeaders& t_headers)
{
    m_saved = Content(t_game, t_headers);
}

bool sg::chess::core::GameBaseline::HasUnsavedWork(const GameState& t_game, const PgnHeaders& t_headers) const
{
    if (!t_game.HasMoves() && t_game.At(0).note.IsEmpty())
    {
        return false;
    }

    return Content(t_game, t_headers) != m_saved;
}
