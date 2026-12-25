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

#include <algorithm>
#include <cstddef>
#include "core/Move.h"
#include "ui/BoardHelpers.h"

namespace
{
    // The positions of the board that lead to the one shown, the first move first, without the start position.
    std::vector<const sg::chess::core::GameState::Node*> Chain(const sg::chess::core::GameState& t_game)
    {
        std::vector<const sg::chess::core::GameState::Node*> chain;
        sg::chess::core::GameState::NodeId id{ t_game.CurrentId() };

        while (true)
        {
            const sg::chess::core::GameState::Node& node{ t_game.At(id) };

            if (!node.parent)
            {
                break;
            }

            chain.push_back(&node);
            id = *node.parent;
        }

        std::ranges::reverse(chain);

        return chain;
    }
}

//-------------------------------------------------
// Helpers
//-------------------------------------------------

bool sg::chess::ui::play_uci(core::GameState& t_game, const std::string& t_uci)
{
    const auto move{ core::Move::FromUci(t_uci) };

    return move && t_game.Current().info.IsLegal(*move) && t_game.Play(*move);
}

std::vector<std::string> sg::chess::ui::board_line(const core::GameState& t_game)
{
    std::vector<std::string> line;

    for (const core::GameState::Node* node : Chain(t_game))
    {
        if (node->move)
        {
            line.push_back(node->move->ToUci());
        }
    }

    return line;
}

std::string sg::chess::ui::board_line_text(const core::GameState& t_game)
{
    const auto chain{ Chain(t_game) };
    std::string text;

    for (std::size_t ply{ 0 }; ply < chain.size(); ++ply)
    {
        if (ply % 2 == 0)
        {
            text += std::to_string(ply / 2 + 1) + ". ";
        }

        text += chain[ply]->san + " ";
    }

    return text;
}

sg::chess::ui::BoardOverlay sg::chess::ui::board_overlay(const core::GameState& t_game, const MoveInput& t_input)
{
    const auto& entry{ t_game.Current() };
    const auto& position{ entry.info.position };

    BoardOverlay overlay;
    overlay.lastMove = entry.move;

    if (entry.info.inCheck)
    {
        overlay.checkedSquare = position.KingSquare(position.SideToMove());
    }

    overlay.selectedSquare = t_input.SelectedSquare();
    overlay.targetSquares = t_input.TargetSquares(entry.info);

    if (t_input.IsDragging() && overlay.selectedSquare)
    {
        if (const auto piece{ position.At(*overlay.selectedSquare) })
        {
            overlay.dragged = BoardOverlay::DraggedPiece{ *piece, t_input.CursorPosition() };
        }
    }

    if (t_input.IsPromotionPending())
    {
        overlay.promotionColor = position.SideToMove();
    }

    return overlay;
}
