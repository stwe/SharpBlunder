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

#include <utility>
#include "core/I18n.h"
#include "core/Material.h"
#include "core/Util.h"
#include "ui/GameBoard.h"

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::GameBoard::GameBoard(const PieceSet& t_pieces, core::RulesProvider& t_rules,
                                    engine::Analyzer& t_analyzer, const core::OpeningBook& t_openings,
                                    const bool t_engineOn)
    : m_rules(t_rules)
    , m_game(t_rules)
    , m_boardView(BOARD_ORIGIN, SQUARE_SIZE, t_pieces)
    , m_input(m_boardView)
    , m_openings(t_openings)
    , m_evalBar(EVAL_BAR_ORIGIN, EVAL_BAR_SIZE)
    , m_enginePanel(t_pieces, t_rules, t_analyzer, t_engineOn)
    , m_playerStrip(t_pieces)
    , m_headers(core::PgnHeaders::MakeDefault(core::format_local_time("%Y.%m.%d")))
{
    m_enginePanel.PositionChanged(m_game.Current().info);
    UpdateOpening();
}

//-------------------------------------------------
// Life of a page
//-------------------------------------------------

void sg::chess::ui::GameBoard::OnEnter()
{
    m_enginePanel.OnEnter();
}

void sg::chess::ui::GameBoard::OnExit()
{
    m_enginePanel.OnExit();
}

void sg::chess::ui::GameBoard::HandleEvent(const sf::Event& t_event)
{
    if (const auto move{ m_input.HandleEvent(t_event, m_game.Current().info) })
    {
        if (m_game.Play(*move))
        {
            PositionChanged();
        }

        return;
    }

    if (const auto* key = t_event.getIf<sf::Event::KeyPressed>())
    {
        switch (key->code)
        {
        case sf::Keyboard::Key::Left:
            m_game.GoBack();
            PositionChanged();
            break;
        case sf::Keyboard::Key::Right:
            m_game.GoForward();
            PositionChanged();
            break;
        case sf::Keyboard::Key::Home:
            m_game.GoToStart();
            PositionChanged();
            break;
        case sf::Keyboard::Key::End:
            m_game.GoToEnd();
            PositionChanged();
            break;
        case sf::Keyboard::Key::F:
            m_boardView.Flip();
            break;
        default:
            break;
        }
    }
}

void sg::chess::ui::GameBoard::Update(const sf::Time t_dt)
{
    const auto& info{ m_game.Current().info };
    const bool whiteToMove{ info.position.SideToMove() == core::Color::WHITE };

    // A finished game needs no engine: the result is known.
    if (info.IsCheckmate())
    {
        m_evalBar.SetTarget(whiteToMove ? 0.0 : 1.0, whiteToMove ? "0-1" : "1-0");
    }
    else if (info.IsStalemate())
    {
        m_evalBar.SetTarget(0.5, "1/2");
    }
    else if (!m_enginePanel.IsActive())
    {
        // Without the live engine: a score that the page has been given, or the middle.
        if (m_referenceScore)
        {
            m_evalBar.SetTarget(m_referenceScore->WhiteShare(), m_referenceScore->ToString());
        }
        else
        {
            m_evalBar.SetTarget(0.5, "");
        }
    }
    else
    {
        m_enginePanel.Update(t_dt, info);

        // The scores of the analyzer are already seen from White, like the bar.
        if (const auto& score{ m_enginePanel.BestScore() })
        {
            m_evalBar.SetTarget(score->WhiteShare(), score->ToString());
        }
    }

    m_evalBar.Update(t_dt);
}

void sg::chess::ui::GameBoard::Draw(sf::RenderTarget& t_target)
{
    m_evalBar.Draw(t_target, m_boardView.IsFlipped());
    m_boardView.Draw(t_target, m_game.Current().info.position, BuildOverlay());
}

//-------------------------------------------------
// Parts of the side panel
//-------------------------------------------------

void sg::chess::ui::GameBoard::DrawPlayers()
{
    const core::Material material{ core::captured_material(m_game) };

    // The side that is at the bottom of the board has the lower strip.
    const auto strip = [this, &material](const core::Color t_color, const float t_y)
    {
        const bool white{ t_color == core::Color::WHITE };

        m_playerStrip.Draw(ImVec2(BOARD_ORIGIN.x, t_y), STRIP_HEIGHT, t_color, m_headers.PlayerName(t_color),
                           m_headers.PlayerRating(t_color), white ? material.byWhite : material.byBlack,
                           white ? material.Balance() : -material.Balance());
    };

    const bool flipped{ m_boardView.IsFlipped() };
    strip(flipped ? core::Color::WHITE : core::Color::BLACK, PAGE_MARGIN_TOP);
    strip(flipped ? core::Color::BLACK : core::Color::WHITE, LOWER_STRIP_TOP);
}

void sg::chess::ui::GameBoard::DrawLabels()
{
    m_evalBar.DrawLabel(m_boardView.IsFlipped());
    m_boardView.DrawCoordinates();
}

void sg::chess::ui::GameBoard::DrawTitle(const char* t_fallback) const
{
    // The name of the opening, or a neutral title if the game has none (yet).
    if (m_opening)
    {
        ImGui::TextDisabled("%s", m_opening->eco.c_str());
        ImGui::SameLine();
        ImGui::TextWrapped("%s", m_opening->name.c_str());
    }
    else
    {
        ImGui::TextUnformatted(t_fallback);
    }
}

std::optional<sg::chess::core::DrawReason> sg::chess::ui::GameBoard::DrawStatus(const float t_reservedWidth)
{
    // The repetitions are counted along the moves that lead to the position, so the whole game is needed.
    const int repetitions{ core::repetition_count(m_game, m_game.CurrentId()) };
    const std::optional<core::DrawReason> draw{ core::find_draw(m_game.Current().info, repetitions) };
    const std::string status{ StatusText(draw) };

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(status.c_str());
    ImGui::SameLine(ImGui::GetContentRegionMax().x - t_reservedWidth);

    return draw;
}

void sg::chess::ui::GameBoard::DrawDrawHint(const std::optional<core::DrawReason>& t_draw) const
{
    // Threefold repetition and the 50-move rule: a player may claim a draw.
    if (t_draw && !core::is_automatic_draw(*t_draw))
    {
        ImGui::TextDisabled("%s", core::tr_format("A draw can be claimed: {}", core::describe_draw(*t_draw)).c_str());
    }
}

void sg::chess::ui::GameBoard::DrawEngine()
{
    if (const auto clicked{ m_enginePanel.Draw(m_game.Current().info) })
    {
        // Playing a move changes the position, so it is done after the panel has been drawn.
        if (m_game.Play(*clicked))
        {
            PositionChanged();
        }
    }
}

//-------------------------------------------------
// The game
//-------------------------------------------------

void sg::chess::ui::GameBoard::PositionChanged()
{
    m_input.Reset();
    m_notationPanel.ScrollToCurrent();
    m_enginePanel.PositionChanged(m_game.Current().info);
    UpdateOpening();
}

void sg::chess::ui::GameBoard::Replace(core::GameState&& t_game, core::PgnHeaders&& t_headers)
{
    m_game.ReplaceWith(std::move(t_game));
    m_headers = std::move(t_headers);
    m_notationPanel.Reset();
    PositionChanged();
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

sg::chess::ui::BoardOverlay sg::chess::ui::GameBoard::BuildOverlay() const
{
    const auto& entry{ m_game.Current() };
    const auto& position{ entry.info.position };

    BoardOverlay overlay;
    overlay.lastMove = entry.move;

    if (entry.info.inCheck)
    {
        overlay.checkedSquare = position.KingSquare(position.SideToMove());
    }

    overlay.selectedSquare = m_input.SelectedSquare();
    overlay.targetSquares = m_input.TargetSquares(entry.info);

    if (m_input.IsDragging() && overlay.selectedSquare)
    {
        if (const auto piece{ position.At(*overlay.selectedSquare) })
        {
            overlay.dragged = BoardOverlay::DraggedPiece{ *piece, m_input.CursorPosition() };
        }
    }

    if (m_input.IsPromotionPending())
    {
        overlay.promotionColor = position.SideToMove();
    }

    // The arrow shows the move of the row under the mouse, or else the best move.
    const std::optional<core::Move> arrow{ m_enginePanel.IsActive() ? m_enginePanel.ArrowMove() : m_arrow };

    if (arrow && entry.info.IsLegal(*arrow))
    {
        overlay.bestMove = arrow;
    }

    return overlay;
}

std::string sg::chess::ui::GameBoard::StatusText(const std::optional<core::DrawReason>& t_draw) const
{
    const auto& info{ m_game.Current().info };
    const bool whiteToMove{ info.position.SideToMove() == core::Color::WHITE };

    if (info.IsCheckmate())
    {
        return core::tr_format("Checkmate - {} wins", whiteToMove ? core::tr("Black") : core::tr("White"));
    }

    if (info.IsStalemate())
    {
        return core::tr("Stalemate - draw");
    }

    // A draw that a player has to claim does not end the game: it is a hint, written below.
    if (t_draw && core::is_automatic_draw(*t_draw))
    {
        return core::tr_format("Draw - {}", core::describe_draw(*t_draw));
    }

    std::string text{ whiteToMove ? core::tr("White to move") : core::tr("Black to move") };

    if (info.inCheck)
    {
        text += core::tr(" (check)");
    }

    return text;
}

void sg::chess::ui::GameBoard::UpdateOpening()
{
    m_opening.reset();

    // Walk back along the moves that led here until a position has a name. A game that has left the book
    // keeps the last name, and a variation finds the name of the line it belongs to.
    std::optional<core::GameState::NodeId> id{ m_game.CurrentId() };

    while (id)
    {
        const core::GameState::Node& node{ m_game.At(*id) };

        if (const auto opening{ m_openings.Find(node.info.position) })
        {
            m_opening = opening;

            return;
        }

        id = node.parent;
    }
}
