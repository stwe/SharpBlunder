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
#include <utility>
#include <vector>
#include "core/I18n.h"
#include "core/Move.h"
#include "ui/BoardHelpers.h"
#include "ui/GameBoard.h"
#include "ui/PracticeView.h"

namespace
{
    constexpr ImGuiWindowFlags PANEL_FLAGS{ ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                                            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
                                            | ImGuiWindowFlags_NoSavedSettings };

    constexpr ImVec4 RIGHT_COLOR{ 0.50f, 0.85f, 0.50f, 1.0f };
    constexpr ImVec4 WRONG_COLOR{ 0.95f, 0.45f, 0.40f, 1.0f };

    // Seconds between two moves that the program plays.
    constexpr float STEP_TIME{ 0.35f };

    // Seconds for which a right move of the user stays before the next card comes.
    constexpr float ANSWER_TIME{ 0.7f };
}

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::PracticeView::PracticeView(const PieceSet& t_pieces, core::RulesProvider& t_rules,
                                          RecordFunction t_record)
    : m_record(std::move(t_record))
    , m_game(t_rules)
    , m_view(GameBoard::BOARD_ORIGIN, GameBoard::SQUARE_SIZE, t_pieces)
    , m_input(m_view)
{
}

//-------------------------------------------------
// Session
//-------------------------------------------------

void sg::chess::ui::PracticeView::Start(core::Repertoire t_repertoire, const core::TrainingQueue& t_queue)
{
    m_view.SetFlipped(t_repertoire.GetColor() == core::Color::BLACK);
    m_repertoire.emplace(std::move(t_repertoire));
    m_session.emplace(t_queue);
    m_game.Reset();
    Prepare();
}

void sg::chess::ui::PracticeView::Close() noexcept
{
    m_session.reset();
    m_repertoire.reset();
    m_way.clear();
    m_wait = 0.0f;
    m_prepare = false;
    m_input.Reset();
}

void sg::chess::ui::PracticeView::SetBoardTheme(const core::BoardTheme t_theme) noexcept
{
    m_view.SetTheme(t_theme);
}

//-------------------------------------------------
// Page
//-------------------------------------------------

void sg::chess::ui::PracticeView::HandleEvent(const sf::Event& t_event)
{
    if (!m_session)
    {
        return;
    }

    if (const auto* key{ t_event.getIf<sf::Event::KeyPressed>() }; key && key->code == sf::Keyboard::Key::F)
    {
        m_view.Flip();

        return;
    }

    if (m_session->IsDone())
    {
        return;
    }

    if (IsBusy())
    {
        const sf::FloatRect board{ GameBoard::BOARD_ORIGIN, { GameBoard::BOARD_PIXELS, GameBoard::BOARD_PIXELS } };

        if (const auto* press{ t_event.getIf<sf::Event::MouseButtonPressed>() };
            press && board.contains(sf::Vector2f(press->position)))
        {
            Skip();
        }

        return;
    }

    if (const auto move{ m_input.HandleEvent(t_event, m_game.Current().info) })
    {
        Answer(move->ToUci());
    }
}

void sg::chess::ui::PracticeView::Update(const sf::Time t_dt)
{
    if (!m_session || !IsBusy())
    {
        return;
    }

    m_wait -= t_dt.asSeconds();

    if (m_wait > 0.0f)
    {
        return;
    }

    m_wait = 0.0f;

    if (m_prepare)
    {
        Prepare();
    }
    else if (!m_way.empty())
    {
        // A move that cannot be played (a broken file) ends the way, so that the page does not hang.
        if (play_uci(m_game, m_way.front()))
        {
            m_way.pop_front();
        }
        else
        {
            m_way.clear();
        }

        m_wait = m_way.empty() ? 0.0f : STEP_TIME;
    }
}

void sg::chess::ui::PracticeView::Draw(sf::RenderTarget& t_target)
{
    if (!m_session)
    {
        return;
    }

    BoardOverlay overlay{ board_overlay(m_game, m_input) };

    // The arrow shows the move of the card, when the position of the card is on the board.
    if (!IsBusy() && m_session->ShowsAnswer())
    {
        const auto move{ core::Move::FromUci(m_session->Current().uci) };

        if (move && m_game.Current().info.IsLegal(*move))
        {
            overlay.bestMove = *move;
        }
    }

    m_view.Draw(t_target, m_game.Current().info.position, overlay);
}

bool sg::chess::ui::PracticeView::DrawGui(const std::size_t t_more)
{
    if (!m_session)
    {
        return false;
    }

    ImGui::SetNextWindowPos({ GameBoard::PANEL_LEFT, GameBoard::PANEL_TOP });
    ImGui::SetNextWindowSize(GameBoard::PanelSize(ImGui::GetIO().DisplaySize));

    bool close{ false };
    bool more{ false };

    if (ImGui::Begin("##training_practice", nullptr, PANEL_FLAGS))
    {
        const bool done{ m_session->IsDone() && !IsBusy() };

        close = ImGui::Button(done ? core::tr("Back to the list") : core::tr("End practice"));
        ImGui::SeparatorText(m_repertoire->Name().c_str());

        if (done)
        {
            const core::TrainingSession::Summary& summary{ m_session->GetSummary() };

            ImGui::TextUnformatted(core::tr("Practice finished."));
            ImGui::Spacing();
            ImGui::TextUnformatted(core::tr_format("Right: {}", summary.correct).c_str());
            ImGui::TextUnformatted(core::tr_format("Wrong: {}", summary.wrong).c_str());
            ImGui::TextUnformatted(core::tr_format("Newly learned: {}", summary.learned).c_str());

            if (t_more > 0)
            {
                ImGui::Spacing();
                more = ImGui::Button(core::tr_format("Learn more new cards: {}", t_more).c_str());
            }
        }
        else
        {
            ImGui::TextDisabled("%s", core::tr_format("Cards left: {}", m_session->Remaining()).c_str());
            ImGui::TextWrapped("%s", board_line_text(m_game).c_str());
            ImGui::Separator();
            DrawMessage();
        }
    }

    ImGui::End();
    m_view.DrawCoordinates();

    if (close)
    {
        Close();
    }

    return more;
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

void sg::chess::ui::PracticeView::Prepare()
{
    m_prepare = false;
    m_wrong = false;
    m_wait = 0.0f;
    m_way.clear();
    m_input.Reset();

    if (m_session->IsDone())
    {
        return;
    }

    const auto path{ m_repertoire->PathTo(m_session->Current().positionKey) };

    if (!path)
    {
        return;
    }

    const std::vector<std::string> line{ board_line(m_game) };
    std::size_t common{ 0 };

    while (common < line.size() && common < path->size() && line[common] == (*path)[common].uci)
    {
        ++common;
    }

    // If the board went another way, it goes back to where the two part.
    if (common < line.size())
    {
        m_game.GoToStart();

        for (std::size_t i{ 0 }; i < common; ++i)
        {
            play_uci(m_game, line[i]);
        }
    }

    for (std::size_t i{ common }; i < path->size(); ++i)
    {
        m_way.push_back((*path)[i].uci);
    }

    if (!m_way.empty())
    {
        m_wait = STEP_TIME;
    }
}

void sg::chess::ui::PracticeView::Skip()
{
    if (m_prepare)
    {
        Prepare();
    }

    while (!m_way.empty() && play_uci(m_game, m_way.front()))
    {
        m_way.pop_front();
    }

    m_way.clear();
    m_wait = 0.0f;
}

void sg::chess::ui::PracticeView::Answer(const std::string& t_uci)
{
    // The card is copied, because the answer can put another one on turn.
    const core::Card card{ m_session->Current() };
    const core::TrainingSession::Answer answer{ m_session->Play(t_uci) };

    if (answer.log)
    {
        m_record(m_repertoire->Id(), card, *answer.log);
    }

    m_input.Reset();

    if (!answer.correct)
    {
        // A wrong move is not played: the position stays, and the arrow comes.
        m_wrong = true;

        return;
    }

    play_uci(m_game, t_uci);
    m_prepare = true;
    m_wait = ANSWER_TIME;
}

std::string sg::chess::ui::PracticeView::CardSan() const
{
    const core::RepertoireMove* move{ m_repertoire->Find(m_session->Current().moveId) };

    return move != nullptr ? move->san : m_session->Current().uci;
}

void sg::chess::ui::PracticeView::DrawMessage() const
{
    // Right after a right move the next card is already on turn, but its position is not on the board yet.
    if (m_prepare)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, RIGHT_COLOR);
        ImGui::TextUnformatted(core::tr("Right."));
        ImGui::PopStyleColor();

        return;
    }

    if (IsBusy())
    {
        return;
    }

    if (m_session->ShowsAnswer())
    {
        if (m_wrong)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, WRONG_COLOR);
            ImGui::TextWrapped("%s", core::tr_format("Not right. The move is {}.", CardSan()).c_str());
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::TextWrapped("%s", core::tr_format("New move: play {}.", CardSan()).c_str());
        }

        return;
    }

    ImGui::TextUnformatted(core::tr("Your move."));
}
