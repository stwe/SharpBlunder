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

#include <exception>
#include <imgui.h>
#include <string>
#include <utility>
#include "core/I18n.h"
#include "core/Log.h"
#include "core/Pgn.h"
#include "core/San.h"
#include "core/Move.h"
#include "core/TutorText.h"
#include "ui/screens/GameAnalysisScreen.h"

namespace
{
    constexpr ImGuiWindowFlags PANEL_FLAGS{ ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                                            | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
                                            | ImGuiWindowFlags_NoSavedSettings };

    // Widths of the buttons in pixels. The German texts are about a third longer than the English ones.
    constexpr float FLIP_BUTTON_WIDTH{ 60.0f };
    constexpr float CONTINUE_BUTTON_WIDTH{ 150.0f };
    constexpr float NAVIGATION_BUTTON_WIDTH{ 40.0f };
    constexpr float NUMBER_COLUMN_WIDTH{ 64.0f };

    // The colors of the judgements. They are used behind the moves in the list and in the table.
    constexpr ImVec4 INACCURACY_COLOR{ 0.90f, 0.75f, 0.30f, 1.0f };
    constexpr ImVec4 MISTAKE_COLOR{ 0.93f, 0.55f, 0.25f, 1.0f };
    constexpr ImVec4 BLUNDER_COLOR{ 0.92f, 0.32f, 0.32f, 1.0f };
    constexpr ImVec4 ERROR_COLOR{ 1.0f, 0.4f, 0.4f, 1.0f };

    ImVec4 ColorOf(const sg::chess::core::Judgement t_judgement)
    {
        switch (t_judgement)
        {
        case sg::chess::core::Judgement::INACCURACY:
            return INACCURACY_COLOR;
        case sg::chess::core::Judgement::MISTAKE:
            return MISTAKE_COLOR;
        default:
            return BLUNDER_COLOR;
        }
    }

    // A move as it is written in comments: the number, one dot for White and three for Black, then the move.
    std::string LabelOf(const sg::chess::core::Position& t_before, const std::string& t_san)
    {
        const bool white{ t_before.SideToMove() == sg::chess::core::Color::WHITE };

        return std::to_string(t_before.FullmoveNumber()) + (white ? "." : "...") + t_san;
    }
} // namespace

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::GameAnalysisScreen::GameAnalysisScreen(const PieceSet& t_pieces, sg::chess::core::RulesProvider& t_rules,
                                                      sg::chess::engine::Analyzer& t_analyzer,
                                                      const sg::chess::core::OpeningBook& t_openings,
                                                      sg::chess::engine::AnalysisWorker& t_worker,
                                                      const sg::chess::core::Settings::Analysis& t_settings,
                                                      std::filesystem::path t_analysisDir, BackFunction t_back,
                                                      ContinueFunction t_continue)
    : m_worker(t_worker)
    , m_settings(t_settings)
    , m_analysisDir(std::move(t_analysisDir))
    , m_back(std::move(t_back))
    , m_continue(std::move(t_continue))
    , m_board(t_pieces, t_rules, t_analyzer, t_openings, false)
{
    // The marks behind the moves: "?!", "?" and "??" in the color of the judgement.
    m_board.Notation().SetMarker(
        [this](const sg::chess::core::GameState::NodeId t_id) -> std::optional<NotationPanel::MoveMarker>
        {
            const int ply{ PlyOf(t_id) };
            const sg::chess::core::MoveAssessment* move{ m_phase == Phase::DONE ? m_assessment.At(ply) : nullptr };

            if (move == nullptr || move->judgement == sg::chess::core::Judgement::NORMAL)
            {
                return std::nullopt;
            }

            return NotationPanel::MoveMarker{ sg::chess::core::judgement_symbol(move->judgement),
                                              ImGui::ColorConvertFloat4ToU32(ColorOf(move->judgement)) };
        });
}

//-------------------------------------------------
// The game
//-------------------------------------------------

void sg::chess::ui::GameAnalysisScreen::SetBoardTheme(const sg::chess::core::BoardTheme t_theme) noexcept
{
    m_board.Board().SetTheme(t_theme);
}

void sg::chess::ui::GameAnalysisScreen::Open(sg::chess::core::GameSummary t_game)
{
    // What belonged to the game before is dropped. A running analysis is asked to stop: it belongs to the old game.
    m_worker.Cancel();
    m_summary = std::move(t_game);
    m_analysis.reset();
    m_assessment = {};
    m_betterLabels.clear();
    m_error.clear();
    m_saveNote.clear();
    m_mainLine.clear();
    m_plyOfNode.clear();
    m_job = {};
    m_phase = Phase::EMPTY;
    m_board.SetReferenceScore(std::nullopt);

    try
    {
        // The game is built on its own. The one on the board is only replaced when this has worked.
        sg::chess::core::PgnGame loaded{ sg::chess::core::pgn_read(m_summary.pgn, m_board.Rules()) };
        m_board.Replace(std::move(loaded.game), std::move(loaded.headers));
    }
    catch (const std::exception& t_error)
    {
        sg::chess::core::Log::Warn("Game page: the game {}/{} cannot be read: {}", m_summary.source, m_summary.id,
                                   t_error.what());
        m_error = t_error.what();
        m_phase = Phase::FAILED;

        return;
    }

    sg::chess::core::Log::Info("Game page: opened the game {}/{}", m_summary.source, m_summary.id);

    m_board.Game().GoToStart();
    m_board.PositionChanged();

    // The user is at the bottom of the board. If the user is not in the game, the board is as White sees it.
    m_board.Board().SetFlipped(m_summary.userColor == sg::chess::core::Color::BLACK);

    // The main line: the nodes in order, and which half-move every node is.
    m_job = sg::chess::core::make_analysis_job(m_board.Game(), m_summary.source, m_summary.id);

    sg::chess::core::GameState::NodeId id{ 0 };
    m_plyOfNode.assign(1, -1);

    while (true)
    {
        const sg::chess::core::GameState::Node& node{ m_board.Game().At(id) };

        if (m_plyOfNode.size() <= id)
        {
            m_plyOfNode.resize(id + 1, -1);
        }

        m_plyOfNode[id] = static_cast<int>(m_mainLine.size());
        m_mainLine.push_back(id);

        if (node.children.empty())
        {
            break;
        }

        id = node.children.front();
    }

    StartAnalysis();
}

void sg::chess::ui::GameAnalysisScreen::StartAnalysis()
{
    // A file that was saved before is used if it is for this game and deep enough.
    const std::filesystem::path path{ sg::chess::core::analysis_path(m_analysisDir, m_job.source, m_job.id) };

    if (!path.empty())
    {
        auto saved{ sg::chess::core::load_analysis(path) };

        if (saved && sg::chess::core::analysis_matches(*saved, m_job.startFen, m_job.moves, m_settings.assessmentDepth))
        {
            UseAnalysis(std::move(*saved));

            return;
        }
    }

    // The worker may still be busy with a game that was left. The analysis starts when it is free.
    m_worker.Cancel();
    m_phase = Phase::WAITING;
}

void sg::chess::ui::GameAnalysisScreen::UseAnalysis(sg::chess::core::GameAnalysis t_analysis)
{
    m_assessment = sg::chess::core::assess_game(t_analysis.Scores(), m_job.sideToMoveAtStart);
    m_analysis = std::move(t_analysis);
    m_phase = Phase::DONE;
}

//-------------------------------------------------
// Screen
//-------------------------------------------------

std::string_view sg::chess::ui::GameAnalysisScreen::Title() const noexcept
{
    return sg::chess::core::tr("Game analysis");
}

std::optional<sg::chess::ui::ScreenId> sg::chess::ui::GameAnalysisScreen::MenuParent() const noexcept
{
    return ScreenId::GAMES;
}

void sg::chess::ui::GameAnalysisScreen::OnEnter()
{
    m_board.OnEnter();

    // The analysis was stopped when the page was left: it goes on now.
    if (m_phase == Phase::STOPPED)
    {
        StartAnalysis();
    }
}

void sg::chess::ui::GameAnalysisScreen::OnExit()
{
    m_board.OnExit();

    if (m_phase == Phase::WAITING || m_phase == Phase::RUNNING)
    {
        m_worker.Cancel();
        m_phase = Phase::STOPPED;
    }
}

void sg::chess::ui::GameAnalysisScreen::HandleEvent(const sf::Event& t_event)
{
    m_board.HandleEvent(t_event);
}

void sg::chess::ui::GameAnalysisScreen::Update(const sf::Time t_dt)
{
    // The analysis starts when the worker is free. What it left behind (the result of a game that was left) is
    // thrown away.
    if (m_phase == Phase::WAITING && !m_worker.IsRunning())
    {
        static_cast<void>(m_worker.TakeResult());

        if (m_worker.Start(m_job, m_settings.assessmentDepth))
        {
            m_phase = Phase::RUNNING;
        }
    }
    else if (m_phase == Phase::RUNNING && !m_worker.IsRunning())
    {
        if (auto result{ m_worker.TakeResult() })
        {
            if (result->analysis)
            {
                // The analysis is kept, so that the game opens at once the next time.
                const std::filesystem::path path{ sg::chess::core::analysis_path(m_analysisDir, m_job.source,
                                                                                 m_job.id) };

                if (!path.empty())
                {
                    if (const auto problem{ sg::chess::core::save_analysis(path, *result->analysis) })
                    {
                        m_saveNote = *problem;
                    }
                }

                UseAnalysis(std::move(*result->analysis));
            }
            else if (result->cancelled)
            {
                m_phase = Phase::STOPPED;
            }
            else
            {
                m_error = result->error;
                m_phase = Phase::FAILED;
            }
        }
    }

    // The evaluation bar and the arrow show what the engine said about the position that is on the board: after a
    // bad move, the arrow is the answer that punishes it. Only the positions of the main line have this.
    const int ply{ PlyOf(m_board.Game().CurrentId()) };

    if (m_phase == Phase::DONE && m_analysis && ply >= 0
        && static_cast<std::size_t>(ply) < m_analysis->positions.size())
    {
        const sg::chess::core::PositionEval& eval{ m_analysis->positions[static_cast<std::size_t>(ply)] };

        m_board.SetReferenceScore(eval.score);
        m_board.SetArrow(sg::chess::core::Move::FromUci(eval.best));
    }
    else
    {
        m_board.SetReferenceScore(std::nullopt);
        m_board.SetArrow(std::nullopt);
    }

    m_board.Update(t_dt);

    // The buttons are taken here and not in DrawGui(): switching pages while this page is being drawn is not safe.
    if (m_wantBack)
    {
        m_wantBack = false;

        if (m_back)
        {
            m_back();
        }
    }
    else if (m_wantContinue)
    {
        m_wantContinue = false;

        if (m_continue)
        {
            // The moves up to the position on the board go along, with the players and seen from the same side.
            const core::GameState& game{ m_board.Game() };
            core::PgnHeaders headers{ m_board.Headers() };

            // A game that is cut off has no result.
            if (game.CanGoForward() || !game.IsMainLine(game.CurrentId()))
            {
                headers.Set("Result", "*");
            }

            m_continue(game.LineToCurrent(), std::move(headers), m_board.Board().IsFlipped());
        }
    }
}

void sg::chess::ui::GameAnalysisScreen::Draw(sf::RenderTarget& t_target)
{
    m_board.Draw(t_target);
}

void sg::chess::ui::GameAnalysisScreen::DrawGui()
{
    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };

    m_board.DrawPlayers();

    ImGui::SetNextWindowPos({ GameBoard::PANEL_LEFT, GameBoard::PANEL_TOP });
    ImGui::SetNextWindowSize(GameBoard::PanelSize(displaySize));

    if (ImGui::Begin("##gameanalysis", nullptr, PANEL_FLAGS))
    {
        DrawHeader();
        ImGui::Separator();
        DrawAssessment();
        ImGui::Separator();
        DrawTutor();
        ImGui::Spacing();

        bool changed{ false };

        if (m_board.Notation().DrawCommentToggle(m_board.Game()))
        {
            ImGui::Spacing();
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

int sg::chess::ui::GameAnalysisScreen::PlyOf(const sg::chess::core::GameState::NodeId t_id) const noexcept
{
    return t_id < m_plyOfNode.size() ? m_plyOfNode[t_id] : -1;
}

int sg::chess::ui::GameAnalysisScreen::CurrentPly() const
{
    // In a variation, the half-move is the one where the variation started.
    std::optional<sg::chess::core::GameState::NodeId> id{ m_board.Game().CurrentId() };

    while (id)
    {
        if (const int ply{ PlyOf(*id) }; ply >= 0)
        {
            return ply;
        }

        id = m_board.Game().At(*id).parent;
    }

    return 0;
}

std::string sg::chess::ui::GameAnalysisScreen::PlayedLabel(const int t_ply) const
{
    const sg::chess::core::GameState::Node& node{ m_board.Game().At(m_mainLine[static_cast<std::size_t>(t_ply)]) };

    return LabelOf(m_board.Game().At(*node.parent).info.position, node.san);
}

std::string sg::chess::ui::GameAnalysisScreen::BetterLabel(const int t_ply)
{
    if (!m_analysis || !sg::chess::core::has_better_move(*m_analysis, t_ply))
    {
        return {};
    }

    if (const auto known{ m_betterLabels.find(t_ply) }; known != m_betterLabels.end())
    {
        return known->second;
    }

    // The move of the engine is written in the notation of the position before the move that was played.
    std::string label;
    const sg::chess::core::GameState::Node& node{ m_board.Game().At(m_mainLine[static_cast<std::size_t>(t_ply)]) };
    const sg::chess::core::PositionInfo& before{ m_board.Game().At(*node.parent).info };
    const auto move{ sg::chess::core::Move::FromUci(m_analysis->positions[static_cast<std::size_t>(t_ply) - 1].best) };

    if (move && before.IsLegal(*move))
    {
        const sg::chess::core::PositionInfo after{ m_board.Rules().Play(before.position, *move) };
        label = LabelOf(before.position, sg::chess::core::to_san(before, *move, after));
    }

    m_betterLabels[t_ply] = label;

    return label;
}

void sg::chess::ui::GameAnalysisScreen::JumpToError(const bool t_forward)
{
    // Mistakes and blunders of both sides count. Inaccuracies are too many to be useful as stops.
    const auto ply{ sg::chess::core::find_error(m_assessment, CurrentPly(), t_forward,
                                                sg::chess::core::Judgement::MISTAKE) };

    if (ply && static_cast<std::size_t>(*ply) < m_mainLine.size())
    {
        m_board.Game().GoTo(m_mainLine[static_cast<std::size_t>(*ply)]);
        m_board.PositionChanged();
    }
}

void sg::chess::ui::GameAnalysisScreen::PlayBetterMove()
{
    const int ply{ PlyOf(m_board.Game().CurrentId()) };

    if (!m_analysis || ply < 1 || !sg::chess::core::has_better_move(*m_analysis, ply))
    {
        return;
    }

    // Back to the position before the move, and the better move from there: it becomes a variation.
    if (const auto move{
            sg::chess::core::Move::FromUci(m_analysis->positions[static_cast<std::size_t>(ply) - 1].best) })
    {
        m_board.Game().GoBack();

        if (m_board.Game().Play(*move))
        {
            m_board.PositionChanged();
        }
    }
}

//-------------------------------------------------
// Drawing
//-------------------------------------------------

void sg::chess::ui::GameAnalysisScreen::DrawHeader()
{
    ImGui::AlignTextToFramePadding();

    if (ImGui::Button(sg::chess::core::tr("< My Games")))
    {
        m_wantBack = true;
    }

    // The board can be turned, like on the analysis board.
    ImGui::SameLine(ImGui::GetContentRegionMax().x - FLIP_BUTTON_WIDTH);

    if (ImGui::Button(sg::chess::core::tr("Flip"), ImVec2(FLIP_BUTTON_WIDTH, 0.0f)))
    {
        m_board.Board().Flip();
    }

    m_board.DrawTitle(sg::chess::core::tr("Game analysis"));

    // The state of the game on the left, the button for the analysis board at the right end of the same line.
    const auto draw{ m_board.DrawStatus(CONTINUE_BUTTON_WIDTH) };

    if (ImGui::Button(sg::chess::core::tr("Continue on board"), ImVec2(CONTINUE_BUTTON_WIDTH, 0.0f)))
    {
        m_wantContinue = true;
    }

    m_board.DrawDrawHint(draw);
}

void sg::chess::ui::GameAnalysisScreen::DrawAssessment()
{
    switch (m_phase)
    {
    case Phase::EMPTY:
        break;
    case Phase::WAITING:
    case Phase::RUNNING:
    {
        // The engine looks at the positions one after the other. The progress is the number of positions.
        const sg::chess::engine::AnalysisWorker::Progress progress{ m_worker.GetProgress() };
        const int total{ m_phase == Phase::RUNNING ? progress.total : static_cast<int>(m_job.steps.size()) };
        const int done{ m_phase == Phase::RUNNING ? progress.done : 0 };
        const float fraction{ total > 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.0f };

        ImGui::TextUnformatted(sg::chess::core::tr("Analyzing the game ..."));
        ImGui::ProgressBar(fraction, ImVec2(-1.0f, 0.0f), sg::chess::core::tr_format("{} / {}", done, total).c_str());

        if (ImGui::Button(sg::chess::core::tr("Cancel")))
        {
            m_worker.Cancel();
            m_phase = Phase::STOPPED;
        }

        break;
    }
    case Phase::DONE:
        DrawSummary();

        break;
    case Phase::FAILED:
        ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
        ImGui::TextWrapped("%s", sg::chess::core::tr("The game could not be analyzed:"));
        ImGui::TextWrapped("%s", m_error.c_str());
        ImGui::PopStyleColor();

        // A game that cannot be read cannot be analyzed again. An engine that has failed may work the next time.
        if (!m_job.steps.empty() && ImGui::Button(sg::chess::core::tr("Try again")))
        {
            m_error.clear();
            StartAnalysis();
        }

        break;
    case Phase::STOPPED:
        ImGui::TextWrapped("%s", sg::chess::core::tr("The analysis was stopped."));

        if (ImGui::Button(sg::chess::core::tr("Analyze the game")))
        {
            StartAnalysis();
        }

        break;
    }
}

void sg::chess::ui::GameAnalysisScreen::DrawSummary()
{
    constexpr ImGuiTableFlags flags{ ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg };

    if (ImGui::BeginTable("##summary", 3, flags))
    {
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(sg::chess::core::tr("White"), ImGuiTableColumnFlags_WidthFixed, NUMBER_COLUMN_WIDTH);
        ImGui::TableSetupColumn(sg::chess::core::tr("Black"), ImGuiTableColumnFlags_WidthFixed, NUMBER_COLUMN_WIDTH);
        ImGui::TableHeadersRow();

        // A row of the table: the name, and the number of each side. A number that is 0 is written quietly.
        const auto row = [this](const char* t_name, const int t_white, const int t_black, const ImVec4* t_color)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();

            if (t_color != nullptr)
            {
                ImGui::TextColored(*t_color, "%s", t_name);
            }
            else
            {
                ImGui::TextUnformatted(t_name);
            }

            for (const int value : { t_white, t_black })
            {
                ImGui::TableNextColumn();

                if (value == 0 && t_color != nullptr)
                {
                    ImGui::TextDisabled("%d", value);
                }
                else
                {
                    ImGui::Text("%d", value);
                }
            }
        };

        const sg::chess::core::SideAssessment& white{ m_assessment.white };
        const sg::chess::core::SideAssessment& black{ m_assessment.black };

        row(sg::chess::core::tr("Inaccuracies"), white.inaccuracies, black.inaccuracies, &INACCURACY_COLOR);
        row(sg::chess::core::tr("Mistakes"), white.mistakes, black.mistakes, &MISTAKE_COLOR);
        row(sg::chess::core::tr("Blunders"), white.blunders, black.blunders, &BLUNDER_COLOR);
        row(sg::chess::core::tr("Average loss (cp)"), static_cast<int>(white.averageCentipawnLoss + 0.5),
            static_cast<int>(black.averageCentipawnLoss + 0.5), nullptr);

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(sg::chess::core::tr("Accuracy"));

        for (const auto& value : { white.accuracy, black.accuracy })
        {
            ImGui::TableNextColumn();

            if (value)
            {
                ImGui::Text("%.1f", *value);
            }
            else
            {
                ImGui::TextUnformatted("-");
            }
        }

        ImGui::EndTable();
    }

    // The buttons go from one mistake or blunder to the next. The text is between them.
    if (ImGui::Button("<##previousError", ImVec2(NAVIGATION_BUTTON_WIDTH, 0.0f)))
    {
        JumpToError(false);
    }

    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(sg::chess::core::tr("Mistakes and blunders"));
    ImGui::SameLine(ImGui::GetContentRegionMax().x - NAVIGATION_BUTTON_WIDTH);

    if (ImGui::Button(">##nextError", ImVec2(NAVIGATION_BUTTON_WIDTH, 0.0f)))
    {
        JumpToError(true);
    }

    // Where the numbers come from, and a problem with the file, if there was one.
    if (m_analysis)
    {
        ImGui::TextDisabled("%s", sg::chess::core::tr_format("{}, depth {}", m_analysis->engine,
                                                             m_analysis->depth).c_str());
    }

    if (!m_saveNote.empty())
    {
        ImGui::TextDisabled("%s", sg::chess::core::tr_format("The analysis could not be saved: {}",
                                                             m_saveNote).c_str());
    }
}

void sg::chess::ui::GameAnalysisScreen::DrawTutor()
{
    const int ply{ PlyOf(m_board.Game().CurrentId()) };
    const bool analyzed{ m_phase == Phase::DONE && m_analysis };

    if (!analyzed)
    {
        m_tutor.SetText({});
    }
    else if (ply >= 0)
    {
        const std::string played{ ply > 0 ? PlayedLabel(ply) : std::string{} };
        const sg::chess::core::MoveAssessment* move{ m_assessment.At(ply) };

        // A better move is only named for a move that was judged: a good move needs no other one.
        const std::string better{ move != nullptr && move->judgement != sg::chess::core::Judgement::NORMAL
                                  ? BetterLabel(ply)
                                                                                                 : std::string{} };

        m_tutor.SetText(sg::chess::core::tutor_comment(*m_analysis, m_assessment, ply, played, better));
    }
    else
    {
        m_tutor.SetText(sg::chess::core::tr("This is a variation. The tutor only writes about the moves of the game."));
    }

    m_tutor.Draw();

    // The better move is tried as a variation: back one move, and the move of the engine from there.
    const sg::chess::core::MoveAssessment* judged{ analyzed && ply > 0 ? m_assessment.At(ply) : nullptr };

    if (judged != nullptr && judged->judgement != sg::chess::core::Judgement::NORMAL
        && sg::chess::core::has_better_move(*m_analysis, ply)
        && ImGui::Button(sg::chess::core::tr("Try the better move")))
    {
        PlayBetterMove();
    }
}
