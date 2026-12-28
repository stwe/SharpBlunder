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
#include <array>
#include <exception>
#include <imgui.h>
#include <string_view>
#include <utility>
#include "core/DrawRules.h"
#include "core/I18n.h"
#include "core/PgnTags.h"
#include "core/Util.h"
#include "ui/Layout.h"
#include "ui/screens/AnalysisScreen.h"

namespace
{
    constexpr std::array<std::string_view, 4> OPENING_TAGS{ "ECO", "Opening", "Variation", "SubVariation" };

    // True if the tags say what set_opening_tags() would write for this opening.
    bool OpeningTagsMatch(const sg::chess::core::PgnHeaders& t_headers, const sg::chess::core::Opening& t_opening)
    {
        sg::chess::core::PgnHeaders expected;
        sg::chess::core::set_opening_tags(expected, t_opening);

        return std::ranges::all_of(OPENING_TAGS, [&](const std::string_view t_name)
                                   { return expected.Get(t_name) == t_headers.Get(t_name); });
    }

    constexpr ImGuiWindowFlags PANEL_FLAGS{ ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                                            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
                                            | ImGuiWindowFlags_NoSavedSettings };

    constexpr float HEADER_BUTTON_WIDTH{ 60.0f };
    constexpr const char* NEW_GAME_POPUP{ "###new_game" };
} // namespace

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::AnalysisScreen::AnalysisScreen(const PieceSet& t_pieces, core::RulesProvider& t_rules,
                                              engine::Analyzer& t_analyzer, const core::OpeningBook& t_openings,
                                              const core::Settings::Analysis& t_settings,
                                              core::Settings::Files& t_files, std::function<void()> t_onFolderChanged)
    : m_board(t_pieces, t_rules, t_analyzer, t_openings, t_settings.engineOnAtStart)
    , m_pgnMenu(t_rules, t_files, std::move(t_onFolderChanged))
{
}

//-------------------------------------------------
// Games from the list
//-------------------------------------------------
//-------------------------------------------------
// The game
//-------------------------------------------------

void sg::chess::ui::AnalysisScreen::SetBoardTheme(const core::BoardTheme t_theme) noexcept
{
    m_board.Board().SetTheme(t_theme);
}

void sg::chess::ui::AnalysisScreen::ShowGame(core::GameState&& t_game, core::PgnHeaders&& t_headers,
                                             const bool t_flipped)
{
    // What was on the board before is gone: the user asked for this.
    m_board.Replace(std::move(t_game), std::move(t_headers));
    m_board.Board().SetFlipped(t_flipped);
    MarkSaved();
}

std::optional<std::string> sg::chess::ui::AnalysisScreen::UnsavedWork()
{
    if (!m_baseline.HasUnsavedWork(m_board.Game(), m_board.Headers()))
    {
        return std::nullopt;
    }

    return std::string{ core::tr("Moves or comments on the analysis board") };
}

std::optional<std::string> sg::chess::ui::AnalysisScreen::SaveUnsavedWork()
{
    if (!m_baseline.HasUnsavedWork(m_board.Game(), m_board.Headers()))
    {
        return std::nullopt;
    }

    // The tags are up to date, as when the user saves.
    UpdateOpeningTags();

    if (const auto problem{ m_pgnMenu.SaveToGames(m_board.Game(), m_board.Headers()) })
    {
        return problem;
    }

    MarkSaved();

    return std::nullopt;
}

void sg::chess::ui::AnalysisScreen::MarkSaved()
{
    m_baseline.Set(m_board.Game(), m_board.Headers());
}

void sg::chess::ui::AnalysisScreen::StartNewGame()
{
    // Not GameState::Reset(): it keeps the position that the game started at, which may come from a game of the
    // list or from a FEN. A new game starts at the normal position, with White at the bottom.
    m_board.Replace(core::GameState{ m_board.Rules() },
                    core::PgnHeaders::MakeDefault(core::format_local_time("%Y.%m.%d")));
    m_board.Board().SetFlipped(false);
    MarkSaved();
}

//-------------------------------------------------
// Screen
//-------------------------------------------------


std::string_view sg::chess::ui::AnalysisScreen::Title() const noexcept
{
    return core::tr("Analysis");
}

void sg::chess::ui::AnalysisScreen::OnEnter()
{
    m_board.OnEnter();
}

void sg::chess::ui::AnalysisScreen::OnExit()
{
    m_board.OnExit();
}

void sg::chess::ui::AnalysisScreen::HandleEvent(const sf::Event& t_event)
{
    m_board.HandleEvent(t_event);
}

void sg::chess::ui::AnalysisScreen::Update(const sf::Time t_dt)
{
    m_board.Update(t_dt);
}

void sg::chess::ui::AnalysisScreen::Draw(sf::RenderTarget& t_target)
{
    m_board.Draw(t_target);
}


void sg::chess::ui::AnalysisScreen::DrawGui()
{
    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };

    m_board.DrawPlayers();

    ImGui::SetNextWindowPos({ GameBoard::PANEL_LEFT, GameBoard::PANEL_TOP });
    ImGui::SetNextWindowSize(GameBoard::PanelSize(displaySize));

    if (ImGui::Begin("##analysis", nullptr, PANEL_FLAGS))
    {
        // Three zones from the top: the game (name, status), the engine, and the moves with the navigation.
        DrawHeader();
        ImGui::Separator();

        m_board.DrawEngine();

        ImGui::Separator();

        // Above the list: the check box for the comments at the left, the PGN button at the right end.
        const bool toggleDrawn{ m_board.Notation().DrawCommentToggle(m_board.Game()) };
        const float pgnX{ ImGui::GetContentRegionMax().x - PgnMenu::ButtonWidth() };
        if (toggleDrawn)
        {
            ImGui::SameLine(pgnX);
        }
        else
        {
            ImGui::SetCursorPosX(pgnX);
        }

        // The tags are up to date before the game is copied or saved.
        UpdateOpeningTags();

        bool changed{ m_pgnMenu.Draw(m_board.Game(), m_board.Headers()) };
        if (changed)
        {
            // Another game has been opened: everything that belonged to the old one is dropped.
            m_board.Notation().Reset();
            MarkSaved();
        }

        if (m_pgnMenu.TakeSaved())
        {
            MarkSaved();
        }

        changed = m_board.Notation().DrawMoveList(m_board.Game(), m_board.Headers()) || changed;

        // The pencil in the header of the list opens the window for the details of the game.
        if (m_board.Notation().TakeDetailsRequest())
        {
            m_details.Open(m_board.Headers());
        }

        static_cast<void>(m_details.Draw(m_board.Headers()));

        ImGui::Separator();
        changed = m_board.Notation().DrawNavigation(m_board.Game()) || changed;

        if (changed)
        {
            m_board.PositionChanged();
        }
    }
    ImGui::End();

    m_board.DrawLabels();
}

//-------------------------------------------------
// Helper
//-------------------------------------------------


void sg::chess::ui::AnalysisScreen::UpdateOpeningTags()
{
    // Along the main line from the start: the last position with a name.
    std::optional<core::Opening> found;
    core::GameState::NodeId id{ m_board.Game().At(0).children.empty() ? 0 : m_board.Game().At(0).children.front() };

    while (id != 0)
    {
        const core::GameState::Node& node{ m_board.Game().At(id) };

        if (const auto opening{ m_board.Openings().Find(node.info.position) })
        {
            found = opening;
        }

        id = node.children.empty() ? 0 : node.children.front();
    }

    if (found)
    {
        if (!OpeningTagsMatch(m_board.Headers(), *found))
        {
            core::set_opening_tags(m_board.Headers(), *found);
        }

        m_taggedOpening = found;
    }
    else
    {
        // Only tags that we wrote ourselves go away. Tags from a file stay.
        if (m_taggedOpening && OpeningTagsMatch(m_board.Headers(), *m_taggedOpening))
        {
            core::clear_opening_tags(m_board.Headers());
        }

        m_taggedOpening.reset();
    }
}

void sg::chess::ui::AnalysisScreen::DrawHeader()
{
    m_board.DrawTitle(core::tr("Analysis board"));

    // The status on the left, the buttons at the right end of the same line.
    const float spacing{ ImGui::GetStyle().ItemSpacing.x };
    const auto draw{ m_board.DrawStatus(2.0f * HEADER_BUTTON_WIDTH + spacing) };

    if (ImGui::Button(core::tr("Flip"), ImVec2(HEADER_BUTTON_WIDTH, 0.0f)))
    {
        m_board.Board().Flip();
    }

    ImGui::SameLine();

    // A game with moves is not thrown away by one click.
    if (ImGui::Button(core::tr("New"), ImVec2(HEADER_BUTTON_WIDTH, 0.0f)))
    {
        if (!m_board.Game().HasMoves())
        {
            StartNewGame();
        }
        else
        {
            ImGui::OpenPopup(NEW_GAME_POPUP);
        }
    }

    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };
    ImGui::SetNextWindowPos(ImVec2(displaySize.x / 2.0f, displaySize.y / 2.0f), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal(core::tr_id("New game", NEW_GAME_POPUP).c_str(), nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::TextUnformatted(core::tr("Throw away the moves and start a new game?"));
        ImGui::Spacing();

        if (ImGui::Button(core::tr("Start new game")))
        {
            StartNewGame();
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        // The Escape key cancels, like the button.
        if (ImGui::Button(core::tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    m_board.DrawDrawHint(draw);
}
