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
#include <cstring>
#include <ctime>
#include <exception>
#include <imgui.h>
#include <utility>
#include "core/FileBrowser.h"
#include "core/I18n.h"
#include "core/Log.h"
#include "core/Repertoire.h"
#include "core/RepertoireStore.h"
#include "core/ReviewLog.h"
#include "core/Util.h"
#include "core/Uuid.h"
#include "ui/BoardHelpers.h"
#include "ui/GameBoard.h"
#include "ui/Layout.h"
#include "ui/screens/TrainingScreen.h"

namespace
{
    constexpr ImGuiWindowFlags PAGE_FLAGS{ ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize
                                           | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
                                           | ImGuiWindowFlags_NoSavedSettings };

    constexpr ImGuiWindowFlags DIALOG_FLAGS{ ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove };

    // The red of the buttons that delete something, the same as on the settings page.
    constexpr ImVec4 DANGER_BUTTON_COLOR{ 0.60f, 0.16f, 0.16f, 1.0f };
    constexpr ImVec4 DANGER_BUTTON_HOVERED_COLOR{ 0.75f, 0.22f, 0.22f, 1.0f };
    constexpr ImVec4 DANGER_BUTTON_ACTIVE_COLOR{ 0.85f, 0.28f, 0.28f, 1.0f };
    constexpr ImVec4 ERROR_COLOR{ 0.95f, 0.45f, 0.40f, 1.0f };

    constexpr ImVec4 UNSAVED_COLOR{ 0.95f, 0.75f, 0.30f, 1.0f };

    constexpr float EDITOR_BUTTON_WIDTH{ 44.0f };
    constexpr float IMPORT_DIALOG_WIDTH{ 640.0f };
    constexpr float CHAPTER_LIST_HEIGHT{ 150.0f };
    // The import dialog is tall, so it hangs from the top of the window instead of being centred.
    constexpr float IMPORT_DIALOG_TOP{ 30.0f };

    // The popups. The ids after ### stay the same in every language.
    constexpr const char* NEW_POPUP{ "###training_new" };
    constexpr const char* IMPORT_POPUP{ "###training_import" };
    constexpr const char* DELETE_REPERTOIRE_POPUP{ "###training_delete_repertoire" };
    constexpr const char* DISCARD_POPUP{ "###training_discard" };
    constexpr const char* LEAVE_POPUP{ "###training_leave" };
    constexpr const char* CONFLICT_POPUP{ "###training_conflict" };
    constexpr const char* ERROR_POPUP{ "###training_error" };

    // Starts a red button. Every call is paired with PopDangerButton().
    void PushDangerButton()
    {
        ImGui::PushStyleColor(ImGuiCol_Button, DANGER_BUTTON_COLOR);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, DANGER_BUTTON_HOVERED_COLOR);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, DANGER_BUTTON_ACTIVE_COLOR);
    }

    // Ends a red button.
    void PopDangerButton()
    {
        ImGui::PopStyleColor(3);
    }

    // Puts a text into a fixed buffer for an input field. A text that is too long is cut.
    template <std::size_t Size>
    void SetText(std::array<char, Size>& t_buffer, const std::string& t_text)
    {
        const std::size_t length{ std::min(t_text.size(), Size - 1) };

        std::memcpy(t_buffer.data(), t_text.data(), length);
        t_buffer[length] = '\0';
    }

    // The text of an input field without the spaces at both ends.
    std::string Trimmed(const char* t_text)
    {
        std::string text{ t_text };
        const std::size_t first{ text.find_first_not_of(" \t") };

        if (first == std::string::npos)
        {
            return {};
        }

        return text.substr(first, text.find_last_not_of(" \t") - first + 1);
    }

    // The difference between the local time and UTC in seconds, at a time.
    std::int64_t UtcOffset(const std::time_t t_time)
    {
        std::tm local{};
        localtime_r(&t_time, &local);

        return static_cast<std::int64_t>(local.tm_gmtoff);
    }

    // Why a chapter of a study cannot be imported, for the list and the report.
    std::string ProblemText(const sg::chess::core::ChapterProblem t_problem, const std::string& t_detail)
    {
        switch (t_problem)
        {
        case sg::chess::core::ChapterProblem::UNREADABLE:
            return sg::chess::core::tr_format("cannot be read: {}", t_detail);
        case sg::chess::core::ChapterProblem::OTHER_START_POSITION:
            return sg::chess::core::tr("starts from another position");
        case sg::chess::core::ChapterProblem::OTHER_VARIANT:
            return sg::chess::core::tr("is a variant of chess");
        case sg::chess::core::ChapterProblem::OTHER_COLOR:
            return sg::chess::core::tr("is for the other colour");
        case sg::chess::core::ChapterProblem::NONE:
            break;
        }

        return {};
    }

    const char* ColorName(const sg::chess::core::Color t_color)
    {
        return t_color == sg::chess::core::Color::WHITE ? sg::chess::core::tr("White") : sg::chess::core::tr("Black");
    }

    // The width of a button with a text, as ImGui makes it. The texts are longer in German, so no width is fixed.
    float ButtonWidth(const char* t_text)
    {
        return ImGui::CalcTextSize(t_text).x + 2.0f * ImGui::GetStyle().FramePadding.x;
    }

    // Opens a dialog in the middle of the window.
    void CenterNextDialog()
    {
        const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };
        ImGui::SetNextWindowPos(ImVec2(displaySize.x / 2.0f, displaySize.y / 2.0f), ImGuiCond_Appearing,
                                ImVec2(0.5f, 0.5f));
    }
} // namespace

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::TrainingScreen::TrainingScreen(const PieceSet& t_pieces, core::RulesProvider& t_rules,
                                              core::Settings& t_settings, const std::filesystem::path& t_dataDir,
                                              ApplyFunction t_apply)
    : m_rules(t_rules)
    , m_settings(t_settings)
    , m_apply(std::move(t_apply))
    , m_folder(core::repertoire_folder(t_dataDir))
    , m_view(GameBoard::BOARD_ORIGIN, GameBoard::SQUARE_SIZE, t_pieces)
    , m_input(m_view)
    , m_game(t_rules)
    , m_practice(t_pieces, t_rules,
                 [this](const std::string& t_repertoireId, const core::Card& t_card, const bool t_correct)
                 { Record(t_repertoireId, t_card, t_correct); })
{
}

//-------------------------------------------------
// Screen
//-------------------------------------------------

std::string_view sg::chess::ui::TrainingScreen::Title() const noexcept
{
    return core::tr("Training");
}

void sg::chess::ui::TrainingScreen::Forget(const bool t_repertoires)
{
    m_practice.Close();

    if (t_repertoires)
    {
        m_draft.reset();
        m_conflict.reset();
        m_deleteMoveId.clear();
        m_input.Reset();
        m_openDiscard = false;
        m_openLeave = false;
    }

    Reload();
}

void sg::chess::ui::TrainingScreen::OnEnter()
{
    if (!m_draft && !m_practice.IsOpen())
    {
        Reload();
    }
}

void sg::chess::ui::TrainingScreen::HandleEvent(const sf::Event& t_event)
{
    if (m_practice.IsOpen())
    {
        // Nothing moves on the board while a dialog is open.
        if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
        {
            m_practice.HandleEvent(t_event);
        }

        return;
    }

    if (!m_draft || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
    {
        return;
    }

    if (const auto move{ m_input.HandleEvent(t_event, m_game.Current().info) })
    {
        OnBoardMove(*move);

        return;
    }

    if (const auto* key = t_event.getIf<sf::Event::KeyPressed>())
    {
        switch (key->code)
        {
        case sf::Keyboard::Key::Left:
            m_game.GoBack();
            m_input.Reset();
            break;
        case sf::Keyboard::Key::Right:
            m_game.GoForward();
            m_input.Reset();
            break;
        case sf::Keyboard::Key::Home:
            m_game.GoToStart();
            m_input.Reset();
            break;
        case sf::Keyboard::Key::End:
            m_game.GoToEnd();
            m_input.Reset();
            break;
        case sf::Keyboard::Key::F:
            m_view.Flip();
            break;
        default:
            break;
        }
    }
}

void sg::chess::ui::TrainingScreen::Update(const sf::Time t_dt)
{
    m_practice.Update(t_dt);
}

void sg::chess::ui::TrainingScreen::Draw(sf::RenderTarget& t_target)
{
    m_practice.Draw(t_target);

    if (!m_draft)
    {
        return;
    }

    m_view.Draw(t_target, m_game.Current().info.position, board_overlay(m_game, m_input));
}

void sg::chess::ui::TrainingScreen::DrawGui()
{
    if (m_practice.IsOpen())
    {
        // At the end of a session, the next portion of new cards is offered, if there is one.
        const auto repertoire{ m_practice.IsFinished()
                                   ? std::ranges::find(m_repertoires, m_practice.RepertoireId(), &core::Repertoire::Id)
                                   : m_repertoires.end() };
        const std::size_t more{ repertoire != m_repertoires.end() ? PracticeQueue(*repertoire).fresh.size() : 0 };

        if (m_practice.DrawGui(more) && repertoire != m_repertoires.end())
        {
            StartPractice(*repertoire);
        }

        // The session has changed what is new, due and learned.
        if (!m_practice.IsOpen())
        {
            RefreshCounts();
        }
    }
    else if (!m_draft)
    {
        DrawOverview();
    }
    else
    {
        DrawEditor();
        m_view.DrawCoordinates();
    }

    DrawPopups();
}

void sg::chess::ui::TrainingScreen::SetBoardTheme(const core::BoardTheme t_theme) noexcept
{
    m_view.SetTheme(t_theme);
    m_practice.SetBoardTheme(t_theme);
}

//-------------------------------------------------
// Data
//-------------------------------------------------

void sg::chess::ui::TrainingScreen::Reload()
{
    core::RepertoireList list{ core::load_all_repertoires(m_folder) };
    m_repertoires = std::move(list.repertoires);
    m_problems = std::move(list.problems);

    const core::ReviewHistory history{ core::read_review_history(core::review_files_folder(m_folder)) };
    m_utcOffset = UtcOffset(std::time(nullptr));
    m_state = core::ReviewState::FromEvents(history.events, m_utcOffset);

    core::Log::Info("Training: {} repertoires and {} answers read ({} problems)", m_repertoires.size(),
                    history.events.size(), m_problems.size());

    RefreshCounts();
}

sg::chess::core::TrainingQueue sg::chess::ui::TrainingScreen::PracticeQueue(
    const core::Repertoire& t_repertoire) const
{
    const std::int64_t now{ std::time(nullptr) };

    return core::build_practice_queue(t_repertoire, m_state, core::day_number(now, m_utcOffset),
                                      core::Settings::Training::ClampNewCards(m_settings.training.newCardsPerDay));
}

void sg::chess::ui::TrainingScreen::StartPractice(const core::Repertoire& t_repertoire)
{
    const core::TrainingQueue queue{ PracticeQueue(t_repertoire) };

    core::Log::Info("Training: practice of the repertoire {} with {} due and {} new cards", t_repertoire.Id(),
                    queue.due.size(), queue.fresh.size());
    m_practice.Start(t_repertoire, queue);
}

void sg::chess::ui::TrainingScreen::Record(const std::string& t_repertoireId, const core::Card& t_card,
                                           const bool t_correct)
{
    // The protocol has one file per device, so the device needs its id first.
    if (core::ensure_device_id(m_settings))
    {
        if (const auto problem{ m_apply() })
        {
            core::Log::Error("Training: the id of the device was not saved: {}", *problem);
        }
    }

    const core::ReviewEvent event{ std::time(nullptr), t_repertoireId, t_card.positionKey, t_card.uci,
                                   t_correct, m_settings.training.deviceId };

    if (const auto problem{ core::append_review_event(core::review_files_folder(m_folder), event) })
    {
        core::Log::Error("Training: an answer was not saved: {}", *problem);
        ShowError(core::tr_format("The answer could not be saved: {}", *problem));
    }

    m_state.Add(event, m_utcOffset);
}

void sg::chess::ui::TrainingScreen::RefreshCounts()
{
    // White first, then by name. The editor finds its repertoire by the id, so the order may change.
    std::ranges::stable_sort(m_repertoires,
                             [](const core::Repertoire& t_a, const core::Repertoire& t_b)
                             {
                                 if (t_a.GetColor() != t_b.GetColor())
                                 {
                                     return t_a.GetColor() == core::Color::WHITE;
                                 }

                                 return t_a.Name() < t_b.Name();
                             });

    const std::time_t now{ std::time(nullptr) };
    m_utcOffset = UtcOffset(now);
    const std::int64_t day{ core::day_number(now, m_utcOffset) };

    m_counts.clear();

    for (const core::Repertoire& repertoire : m_repertoires)
    {
        m_counts.push_back(core::count_cards(repertoire, m_state, day));
    }

    m_newLeft = core::new_cards_left(m_state, day,
                                     core::Settings::Training::ClampNewCards(m_settings.training.newCardsPerDay));
}

bool sg::chess::ui::TrainingScreen::Save(const core::Repertoire& t_repertoire)
{
    if (const auto problem{ core::save_repertoire(m_folder, t_repertoire) })
    {
        core::Log::Error("Training: the repertoire {} was not saved: {}", t_repertoire.Id(), *problem);
        ShowError(core::tr_format("The repertoire could not be saved: {}", *problem));

        return false;
    }

    return true;
}

bool sg::chess::ui::TrainingScreen::SaveDraft()
{
    if (!m_draft || !Save(m_draft->Get()))
    {
        return false;
    }

    m_draft->MarkSaved();

    // The list of the overview holds what is in the files.
    const auto found{ std::ranges::find_if(m_repertoires, [this](const core::Repertoire& t_repertoire)
                                           { return t_repertoire.Id() == m_draft->Get().Id(); }) };

    if (found == m_repertoires.end())
    {
        m_repertoires.push_back(m_draft->Get());
    }
    else
    {
        *found = m_draft->Get();
    }

    RefreshCounts();

    return true;
}

void sg::chess::ui::TrainingScreen::ShowError(std::string t_message)
{
    m_error = std::move(t_message);
    m_openError = true;
}

//-------------------------------------------------
// Editor
//-------------------------------------------------

void sg::chess::ui::TrainingScreen::OpenEditor(core::Repertoire t_repertoire, const bool t_isNew)
{
    m_view.SetFlipped(t_repertoire.GetColor() == core::Color::BLACK);
    m_draft.emplace(std::move(t_repertoire), t_isNew);
    m_game.Reset();
    m_input.Reset();
}

void sg::chess::ui::TrainingScreen::CloseEditor()
{
    m_draft.reset();
    m_input.Reset();
    m_conflict.reset();
    RefreshCounts();
}

void sg::chess::ui::TrainingScreen::Undo()
{
    if (!m_draft)
    {
        return;
    }

    if (const auto line{ m_draft->Undo() })
    {
        // The board goes to the position in which the change was made.
        m_game.GoToStart();

        for (const std::string& uci : *line)
        {
            PlayOnBoard(uci);
        }

        m_input.Reset();
    }
}

void sg::chess::ui::TrainingScreen::Discard()
{
    if (!m_draft)
    {
        return;
    }

    if (m_draft->IsNew())
    {
        CloseEditor();

        return;
    }

    m_draft->Discard();
    m_game.Reset();
    m_input.Reset();
}

std::optional<std::string> sg::chess::ui::TrainingScreen::UnsavedWork()
{
    if (!m_draft || !m_draft->HasChanges())
    {
        return std::nullopt;
    }

    return core::tr_format("The repertoire \"{}\" in the editor", m_draft->Get().Name());
}

std::optional<std::string> sg::chess::ui::TrainingScreen::SaveUnsavedWork()
{
    if (m_draft && m_draft->HasChanges() && !SaveDraft())
    {
        return core::tr_format("The repertoire \"{}\" could not be saved.", m_draft->Get().Name());
    }

    return std::nullopt;
}

void sg::chess::ui::TrainingScreen::OnBoardMove(const core::Move& t_move)
{
    if (!m_draft)
    {
        return;
    }

    const std::vector<std::string> line{ board_line(m_game) };
    const std::string fromKey{ core::position_key(m_game.Current().info.position) };

    if (!m_game.Play(t_move))
    {
        return;
    }

    const auto& node{ m_game.Current() };
    const core::Repertoire::NewMove move{ fromKey, core::position_key(node.info.position), t_move.ToUci(), node.san,
                                          {} };

    const core::Repertoire::AddResult result{ AddToRepertoire(move, false, line) };

    if (result.status == core::Repertoire::AddStatus::CONFLICT)
    {
        // The board goes back, and the user decides what happens to the move that is in the repertoire.
        const core::RepertoireMove* existing{ m_draft->Get().Find(result.moveId) };

        m_conflict = Conflict{ move, existing != nullptr ? existing->san : std::string{} };
        m_game.GoBack();
        m_input.Reset();
        m_openConflict = true;
    }
}

sg::chess::core::Repertoire::AddResult sg::chess::ui::TrainingScreen::AddToRepertoire(
    const core::Repertoire::NewMove& t_move, const bool t_replace, std::vector<std::string> t_line)
{
    if (!m_draft)
    {
        return {};
    }

    return m_draft->AddMove(t_move, t_replace, std::time(nullptr), std::move(t_line));
}

void sg::chess::ui::TrainingScreen::PlayOnBoard(const std::string& t_uci)
{
    if (play_uci(m_game, t_uci))
    {
        m_input.Reset();
    }
}

//-------------------------------------------------
// Drawing
//-------------------------------------------------

void sg::chess::ui::TrainingScreen::DrawOverview()
{
    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };

    ImGui::SetNextWindowPos({ NAVIGATION_WIDTH + PAGE_MARGIN_SIDE, PAGE_MARGIN_TOP });
    ImGui::SetNextWindowSize({ displaySize.x - NAVIGATION_WIDTH - 2.0f * PAGE_MARGIN_SIDE,
                               displaySize.y - PAGE_MARGIN_TOP - PAGE_MARGIN_BOTTOM });

    if (ImGui::Begin("##training", nullptr, PAGE_FLAGS))
    {
        ImGui::SeparatorText(core::tr("Training"));

        if (ImGui::Button(core::tr("New repertoire")))
        {
            SetText(m_newName, std::string{});
            m_newColor = core::Color::WHITE;
            m_openNew = true;
        }

        ImGui::SameLine();

        if (ImGui::Button(core::tr("Import from PGN")))
        {
            m_import = ImportState{};
            m_openImport = true;
        }

        ImGui::Spacing();

        // "Bearbeiten" is longer than "Edit": both buttons are as wide as the longer text.
        const float actionWidth{ std::max({ ButtonWidth(core::tr("Practice")), ButtonWidth(core::tr("Learn more")),
                                            ButtonWidth(core::tr("Edit")),
                                            ButtonWidth(core::tr("Delete")) }) };

        if (m_repertoires.empty())
        {
            ImGui::TextWrapped("%s", core::tr("There is no repertoire yet. Make a new one or import a study."));
        }
        else if (ImGui::BeginTable("##repertoires", 7,
                                   ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH
                                       | ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn(core::tr("Name"), ImGuiTableColumnFlags_WidthStretch, 3.0f);
            ImGui::TableSetupColumn(core::tr("Colour"));
            ImGui::TableSetupColumn(core::tr("Cards"));
            ImGui::TableSetupColumn(core::tr("New"));
            ImGui::TableSetupColumn(core::tr("Due"));
            ImGui::TableSetupColumn(core::tr("Learned"));
            ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed,
                                    actionWidth * 3.0f + 2.0f * ImGui::GetStyle().ItemSpacing.x
                                        + 2.0f * ImGui::GetStyle().CellPadding.x);
            ImGui::TableHeadersRow();

            for (std::size_t i{ 0 }; i < m_repertoires.size(); ++i)
            {
                const core::Repertoire& repertoire{ m_repertoires[i] };
                const core::CardCounts& counts{ m_counts[i] };

                ImGui::PushID(static_cast<int>(i));
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(repertoire.Name().c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(ColorName(repertoire.GetColor()));
                ImGui::TableNextColumn();
                ImGui::Text("%zu", counts.fresh + counts.due + counts.learned);
                ImGui::TableNextColumn();

                // The limit per day may hold back new cards: "10 of 104".
                const std::size_t newToday{ std::min(counts.fresh, m_newLeft) };
                ImGui::TextUnformatted(newToday == counts.fresh
                                           ? std::to_string(newToday).c_str()
                                           : core::tr_format("{} of {}", newToday, counts.fresh).c_str());
                ImGui::TableNextColumn();
                ImGui::Text("%zu", counts.due);
                ImGui::TableNextColumn();
                ImGui::Text("%zu", counts.learned);
                ImGui::TableNextColumn();

                // With the work of today done, new cards can still be asked for.
                const bool nothing{ counts.fresh == 0 && counts.due == 0 };
                const bool more{ newToday == 0 && counts.due == 0 && counts.fresh > 0 };

                ImGui::BeginDisabled(nothing);

                if (ImGui::Button(more ? core::tr("Learn more") : core::tr("Practice"), { actionWidth, 0.0f }))
                {
                    StartPractice(repertoire);
                }

                ImGui::EndDisabled();

                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && (nothing || more))
                {
                    ImGui::SetTooltip("%s", nothing ? core::tr("Nothing to practise today.")
                                                    : core::tr("The new cards for today are done. This brings further "
                                                               "new cards."));
                }

                ImGui::SameLine();

                if (ImGui::Button(core::tr("Edit"), { actionWidth, 0.0f }))
                {
                    OpenEditor(repertoire, false);
                }

                ImGui::SameLine();
                PushDangerButton();

                if (ImGui::Button(core::tr("Delete"), { actionWidth, 0.0f }))
                {
                    m_deleteRepertoireId = repertoire.Id();
                    m_openDeleteRepertoire = true;
                }

                PopDangerButton();
                ImGui::PopID();
            }

            ImGui::EndTable();
        }

        ImGui::Spacing();
        ImGui::TextDisabled("%s", core::tr_format("New cards that may still be started today: {} (limit {} per day)",
                                                  m_newLeft,
                                                  core::Settings::Training::ClampNewCards(
                                                      m_settings.training.newCardsPerDay))
                                      .c_str());

        for (const std::string& problem : m_problems)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
            ImGui::TextWrapped("%s", problem.c_str());
            ImGui::PopStyleColor();
        }
    }

    ImGui::End();
}

void sg::chess::ui::TrainingScreen::DrawEditor()
{
    if (!m_draft)
    {
        return;
    }

    ImGui::SetNextWindowPos({ GameBoard::PANEL_LEFT, GameBoard::PANEL_TOP });
    ImGui::SetNextWindowSize(GameBoard::PanelSize(ImGui::GetIO().DisplaySize));

    bool close{ false };
    bool save{ false };
    bool undo{ false };

    if (ImGui::Begin("##training_editor", nullptr, PAGE_FLAGS))
    {
        if (ImGui::Button(core::tr("Back to the list")))
        {
            close = true;
        }

        ImGui::SameLine();

        if (ImGui::Button(core::tr("Flip")))
        {
            m_view.Flip();
        }

        const bool dirty{ m_draft->IsNew() || m_draft->HasChanges() };
        // The shortcuts do nothing while a dialog is open.
        const bool shortcuts{ !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) };

        ImGui::BeginDisabled(!dirty);
        save = ImGui::Button(core::tr("Save"));
        save = save || (dirty && shortcuts && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S));
        ImGui::SameLine();

        if (ImGui::Button(core::tr("Discard")))
        {
            m_openDiscard = true;
        }

        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_draft->HasChanges());
        undo = ImGui::Button(core::tr("Undo"));
        undo = undo || (shortcuts && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z));
        ImGui::EndDisabled();

        if (dirty)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, UNSAVED_COLOR);
            ImGui::TextUnformatted(core::tr("Not saved"));
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::TextDisabled("%s", core::tr("Saved"));
        }

        const core::Repertoire& repertoire{ m_draft->Get() };

        ImGui::SeparatorText(repertoire.Name().c_str());
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
        ImGui::TextWrapped("%s", core::tr_format("{} - {} cards (your moves), {} moves in all",
                                                 ColorName(repertoire.GetColor()), repertoire.Cards().size(),
                                                 repertoire.LiveMoveCount())
                                     .c_str());
        ImGui::PopStyleColor();

        ImGui::Spacing();
        ImGui::TextUnformatted(m_game.Current().info.position.SideToMove() == core::Color::WHITE
                                   ? core::tr("White to move")
                                   : core::tr("Black to move"));

        if (ImGui::Button("|<", { EDITOR_BUTTON_WIDTH, 0.0f }))
        {
            m_game.GoToStart();
            m_input.Reset();
        }

        ImGui::SameLine();

        if (ImGui::Button("<", { EDITOR_BUTTON_WIDTH, 0.0f }))
        {
            m_game.GoBack();
            m_input.Reset();
        }

        ImGui::SameLine();

        if (ImGui::Button(">", { EDITOR_BUTTON_WIDTH, 0.0f }))
        {
            m_game.GoForward();
            m_input.Reset();
        }

        ImGui::SameLine();

        if (ImGui::Button(">|", { EDITOR_BUTTON_WIDTH, 0.0f }))
        {
            m_game.GoToEnd();
            m_input.Reset();
        }

        ImGui::Spacing();
        ImGui::TextWrapped("%s", board_line_text(m_game).c_str());
        ImGui::Separator();

        DrawMoveList();
    }

    ImGui::End();

    // The repertoire changes only after it has been drawn.
    if (save)
    {
        static_cast<void>(SaveDraft());
    }

    if (undo)
    {
        Undo();
    }

    if (!m_deleteMoveId.empty())
    {
        static_cast<void>(m_draft->RemoveMoveAndFollowing(m_deleteMoveId, std::time(nullptr), board_line(m_game)));
        m_deleteMoveId.clear();
    }

    if (close)
    {
        if (m_draft->HasChanges())
        {
            m_openLeave = true;
        }
        else
        {
            CloseEditor();
        }
    }
}

void sg::chess::ui::TrainingScreen::DrawMoveList()
{
    const core::Repertoire& repertoire{ m_draft->Get() };
    const std::string key{ core::position_key(m_game.Current().info.position) };
    const std::vector<const core::RepertoireMove*> moves{ repertoire.MovesFrom(key) };

    ImGui::TextUnformatted(repertoire.IsUsersTurn(key) ? core::tr("Your move in the repertoire")
                                                        : core::tr("Replies of the opponent"));

    if (moves.empty())
    {
        // TextDisabled() does not wrap, and the German text is wider than the panel.
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
        ImGui::TextWrapped("%s", core::tr("No move yet. Play one on the board."));
        ImGui::PopStyleColor();

        return;
    }

    std::optional<std::string> clicked;
    const float deleteWidth{ ButtonWidth(core::tr("Delete")) };
    const float rowWidth{ ImGui::GetContentRegionAvail().x - deleteWidth - ImGui::GetStyle().ItemSpacing.x };

    for (std::size_t i{ 0 }; i < moves.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));

        if (ImGui::Selectable(moves[i]->san.c_str(), false, 0, { rowWidth, 0.0f }))
        {
            clicked = moves[i]->uci;
        }

        ImGui::SameLine();

        PushDangerButton();

        if (ImGui::SmallButton(core::tr("Delete")))
        {
            m_deleteMoveId = moves[i]->id;
        }

        PopDangerButton();

        ImGui::PopID();
    }

    // The board changes only after the list is drawn.
    if (clicked)
    {
        PlayOnBoard(*clicked);
    }
}

//-------------------------------------------------
// Dialogs
//-------------------------------------------------

void sg::chess::ui::TrainingScreen::DrawPopups()
{
    if (m_openNew)
    {
        ImGui::OpenPopup(NEW_POPUP);
        m_openNew = false;
    }

    if (m_openImport)
    {
        ImGui::OpenPopup(IMPORT_POPUP);
        m_openImport = false;
    }

    if (m_openDeleteRepertoire)
    {
        ImGui::OpenPopup(DELETE_REPERTOIRE_POPUP);
        m_openDeleteRepertoire = false;
    }

    if (m_openDiscard)
    {
        ImGui::OpenPopup(DISCARD_POPUP);
        m_openDiscard = false;
    }

    if (m_openLeave)
    {
        ImGui::OpenPopup(LEAVE_POPUP);
        m_openLeave = false;
    }

    if (m_openConflict)
    {
        ImGui::OpenPopup(CONFLICT_POPUP);
        m_openConflict = false;
    }

    if (m_openError)
    {
        ImGui::OpenPopup(ERROR_POPUP);
        m_openError = false;
    }

    DrawNewPopup();
    DrawImportPopup();
    DrawDeleteRepertoirePopup();
    DrawDiscardPopup();
    DrawLeavePopup();
    DrawConflictPopup();
    DrawErrorPopup();
}

void sg::chess::ui::TrainingScreen::DrawNewPopup()
{
    CenterNextDialog();

    if (!ImGui::BeginPopupModal(core::tr_id("New repertoire", NEW_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    ImGui::TextUnformatted(core::tr("Name"));
    ImGui::SetNextItemWidth(360.0f);
    ImGui::InputText("##name", m_newName.data(), m_newName.size());

    ImGui::Spacing();
    ImGui::TextUnformatted(core::tr("You play"));

    if (ImGui::RadioButton(core::tr("White"), m_newColor == core::Color::WHITE))
    {
        m_newColor = core::Color::WHITE;
    }

    ImGui::SameLine();

    if (ImGui::RadioButton(core::tr("Black"), m_newColor == core::Color::BLACK))
    {
        m_newColor = core::Color::BLACK;
    }

    ImGui::Spacing();

    const std::string name{ Trimmed(m_newName.data()) };

    ImGui::BeginDisabled(name.empty());

    if (ImGui::Button(core::tr("Create")))
    {
        core::Repertoire repertoire{ core::make_uuid(), name, m_newColor, core::RepertoireSource::MANUAL,
                                     std::time(nullptr) };

        OpenEditor(std::move(repertoire), true);
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndDisabled();
    ImGui::SameLine();

    if (ImGui::Button(core::tr("Cancel")))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::TrainingScreen::DrawDeleteRepertoirePopup()
{
    CenterNextDialog();

    if (!ImGui::BeginPopupModal(core::tr_id("Delete repertoire", DELETE_REPERTOIRE_POPUP).c_str(), nullptr,
                                DIALOG_FLAGS))
    {
        return;
    }

    const auto found{ std::ranges::find_if(m_repertoires, [this](const core::Repertoire& t_repertoire)
                                           { return t_repertoire.Id() == m_deleteRepertoireId; }) };

    if (found != m_repertoires.end())
    {
        ImGui::TextUnformatted(core::tr_format("Delete the repertoire \"{}\" with {} moves?", found->Name(),
                                               found->LiveMoveCount())
                                   .c_str());
    }

    ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
    ImGui::TextUnformatted(core::tr("This cannot be undone."));
    ImGui::PopStyleColor();
    ImGui::TextDisabled("%s",
                        core::tr("If the folder is synchronised (e.g. with Nextcloud), the file goes there too."));
    ImGui::Spacing();

    PushDangerButton();
    const bool confirmed{ ImGui::Button(core::tr("Delete")) };
    PopDangerButton();

    if (confirmed)
    {
        if (const auto problem{ core::delete_repertoire(m_folder, m_deleteRepertoireId) })
        {
            core::Log::Error("Training: the repertoire {} was not deleted: {}", m_deleteRepertoireId, *problem);
            ShowError(core::tr_format("The repertoire could not be deleted: {}", *problem));
        }
        else
        {
            std::erase_if(m_repertoires, [this](const core::Repertoire& t_repertoire)
                          { return t_repertoire.Id() == m_deleteRepertoireId; });
            RefreshCounts();
        }

        ImGui::CloseCurrentPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button(core::tr("Cancel")))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::TrainingScreen::DrawDiscardPopup()
{
    CenterNextDialog();

    if (!ImGui::BeginPopupModal(core::tr_id("Discard changes", DISCARD_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    ImGui::TextUnformatted(m_draft && m_draft->IsNew()
                               ? core::tr("The repertoire has never been saved. Discard it?")
                               : core::tr("Discard all changes since the last save?"));
    ImGui::Spacing();

    PushDangerButton();
    const bool confirmed{ ImGui::Button(core::tr("Discard")) };
    PopDangerButton();

    if (confirmed)
    {
        Discard();
        ImGui::CloseCurrentPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button(core::tr("Cancel")))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::TrainingScreen::DrawLeavePopup()
{
    CenterNextDialog();

    if (!ImGui::BeginPopupModal(core::tr_id("Unsaved changes", LEAVE_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    if (m_draft)
    {
        ImGui::TextUnformatted(
            core::tr_format("The repertoire \"{}\" has changes that are not saved.", m_draft->Get().Name()).c_str());
    }

    ImGui::Spacing();

    bool leave{ false };

    if (ImGui::Button(core::tr("Save")))
    {
        // If saving fails, the editor stays open and the error dialog comes.
        leave = SaveDraft();
        ImGui::CloseCurrentPopup();
    }

    ImGui::SameLine();

    PushDangerButton();
    const bool discard{ ImGui::Button(core::tr("Discard")) };
    PopDangerButton();

    if (discard)
    {
        leave = true;
        ImGui::CloseCurrentPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button(core::tr("Cancel")))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();

    if (leave)
    {
        CloseEditor();
    }
}

void sg::chess::ui::TrainingScreen::DrawConflictPopup()
{
    CenterNextDialog();

    if (!ImGui::BeginPopupModal(core::tr_id("Replace the move?", CONFLICT_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    if (m_conflict)
    {
        ImGui::TextUnformatted(core::tr_format("In this position the repertoire has the move {} for you.",
                                               m_conflict->existingSan)
                                   .c_str());
        ImGui::TextUnformatted(core::tr_format("Replace it with {}?", m_conflict->move.san).c_str());
        ImGui::TextDisabled("%s", core::tr("The learning progress of the old move is lost."));
    }

    ImGui::Spacing();

    if (ImGui::Button(core::tr("Replace")) && m_conflict)
    {
        const Conflict conflict{ *m_conflict };

        std::vector<std::string> line{ board_line(m_game) };

        PlayOnBoard(conflict.move.uci);
        static_cast<void>(AddToRepertoire(conflict.move, true, std::move(line)));
        m_conflict.reset();
        ImGui::CloseCurrentPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button(core::tr("Keep the old move")))
    {
        m_conflict.reset();
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::TrainingScreen::DrawErrorPopup()
{
    CenterNextDialog();

    if (!ImGui::BeginPopupModal(core::tr_id("Error", ERROR_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    ImGui::PushTextWrapPos(480.0f);
    ImGui::TextWrapped("%s", m_error.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();

    if (ImGui::Button(core::tr("Close")))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::TrainingScreen::DrawImportPopup()
{
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x / 2.0f, IMPORT_DIALOG_TOP), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSizeConstraints({ IMPORT_DIALOG_WIDTH, 0.0f }, { IMPORT_DIALOG_WIDTH, 1000.0f });

    if (!ImGui::BeginPopupModal(core::tr_id("Import from PGN", IMPORT_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    if (m_import.stage == ImportStage::SOURCE)
    {
        ImGui::TextWrapped("%s", core::tr("Choose a PGN file, for example the download of a lichess study, or paste "
                                          "its text. Comments, arrows and circles are ignored."));
        ImGui::Spacing();

        if (ImGui::Button(core::tr("Choose file...")))
        {
            m_fileDialog.Open(core::start_folder(m_settings.files.pgnFolder, core::home_folder()), { ".pgn" });
        }

        ImGui::SameLine();

        if (ImGui::Button(core::tr("Paste from clipboard")))
        {
            const char* text{ ImGui::GetClipboardText() };

            ReadStudy(text != nullptr ? text : "");
        }
    }
    else if (m_import.stage == ImportStage::CHAPTERS)
    {
        ImGui::TextUnformatted(core::tr("Name"));
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##importname", m_import.name.data(), m_import.name.size());

        ImGui::Spacing();
        ImGui::TextUnformatted(core::tr("You play"));

        if (ImGui::RadioButton(core::tr("White"), m_import.color == core::Color::WHITE))
        {
            m_import.color = core::Color::WHITE;
        }

        ImGui::SameLine();

        if (ImGui::RadioButton(core::tr("Black"), m_import.color == core::Color::BLACK))
        {
            m_import.color = core::Color::BLACK;
        }

        ImGui::Spacing();
        ImGui::TextUnformatted(core::tr("Chapters"));

        if (ImGui::BeginChild("##chapters", { 0.0f, CHAPTER_LIST_HEIGHT }, ImGuiChildFlags_Borders))
        {
            for (std::size_t i{ 0 }; i < m_import.chapters.size(); ++i)
            {
                const core::StudyChapter& chapter{ m_import.chapters[i] };
                const bool usable{ chapter.problem == core::ChapterProblem::NONE };
                bool checked{ usable && m_import.selected[i] };

                ImGui::PushID(static_cast<int>(i));
                ImGui::BeginDisabled(!usable);

                if (ImGui::Checkbox(chapter.name.c_str(), &checked))
                {
                    m_import.selected[i] = checked;
                }

                ImGui::EndDisabled();

                if (!usable)
                {
                    ImGui::SameLine();
                    ImGui::TextDisabled("(%s)", ProblemText(chapter.problem, chapter.detail).c_str());
                }

                ImGui::PopID();
            }
        }

        ImGui::EndChild();

        if (ImGui::Button(core::tr("Select all")))
        {
            for (std::size_t i{ 0 }; i < m_import.chapters.size(); ++i)
            {
                m_import.selected[i] = m_import.chapters[i].problem == core::ChapterProblem::NONE;
            }
        }

        ImGui::SameLine();

        if (ImGui::Button(core::tr("Select none")))
        {
            m_import.selected.assign(m_import.selected.size(), false);
        }

        ImGui::Spacing();

        const bool anySelected{ std::ranges::find(m_import.selected, true) != m_import.selected.end() };
        ImGui::BeginDisabled(!anySelected || !m_import.color || Trimmed(m_import.name.data()).empty());

        if (ImGui::Button(core::tr("Import")))
        {
            RunImport();
        }

        ImGui::EndDisabled();

        if (!m_import.color)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", core::tr("The study does not say the colour: choose it."));
        }
    }
    else
    {
        ImGui::TextWrapped("%s", m_import.report.c_str());
    }

    // The file dialog lies above the import dialog, so it is built inside it.
    if (const auto file{ m_fileDialog.Draw() })
    {
        ReadStudyFile(*file);
    }

    if (!m_import.error.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
        ImGui::TextWrapped("%s", m_import.error.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();

    if (ImGui::Button(m_import.stage == ImportStage::REPORT ? core::tr("Close") : core::tr("Cancel")))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

//-------------------------------------------------
// Import
//-------------------------------------------------

void sg::chess::ui::TrainingScreen::ReadStudyFile(const std::filesystem::path& t_path)
{
    // The next dialog starts where this file was.
    const std::string folder{ t_path.parent_path().string() };

    if (folder != m_settings.files.pgnFolder)
    {
        m_settings.files.pgnFolder = folder;

        if (const auto problem{ m_apply() })
        {
            core::Log::Warn("Training: the settings were not saved: {}", *problem);
        }
    }

    const auto text{ core::read_text_file(t_path) };

    if (!text)
    {
        core::Log::Warn("Training: the file {} cannot be read", t_path.string());
        m_import.error = core::tr_format("The file cannot be read: {}", t_path.string());

        return;
    }

    SetText(m_import.path, t_path.string());
    ReadStudy(*text);
}

void sg::chess::ui::TrainingScreen::ReadStudy(const std::string& t_text)
{
    m_import.error.clear();

    try
    {
        m_import.chapters = core::read_study(t_text, m_rules);
    }
    catch (const std::exception& t_exception)
    {
        core::Log::Error("Training: a study could not be read: {}", t_exception.what());
        m_import.error = core::tr_format("The text could not be read: {}", t_exception.what());

        return;
    }

    if (m_import.chapters.empty())
    {
        m_import.error = core::tr("There is no game in this text.");

        return;
    }

    m_import.selected.clear();

    for (const core::StudyChapter& chapter : m_import.chapters)
    {
        m_import.selected.push_back(chapter.problem == core::ChapterProblem::NONE);
    }

    m_import.color = core::study_color(m_import.chapters);

    // The name of the study is a fair name for the repertoire, else the name of the file.
    std::string name{ core::study_name(m_import.chapters) };

    if (name.empty())
    {
        name = std::filesystem::path{ Trimmed(m_import.path.data()) }.stem().string();
    }

    SetText(m_import.name, name);
    m_import.stage = ImportStage::CHAPTERS;

    core::Log::Info("Training: a study with {} chapters was read", m_import.chapters.size());
}

void sg::chess::ui::TrainingScreen::RunImport()
{
    m_import.error.clear();

    const std::int64_t now{ std::time(nullptr) };
    core::Repertoire repertoire{ core::make_uuid(), Trimmed(m_import.name.data()), *m_import.color,
                                 core::RepertoireSource::STUDY, now };

    core::StudyImportOptions options;
    options.now = now;

    for (std::size_t i{ 0 }; i < m_import.chapters.size(); ++i)
    {
        if (m_import.selected[i])
        {
            options.chapters.push_back(m_import.chapters[i].index);
        }
    }

    const core::StudyImportReport report{ core::import_chapters(repertoire, m_import.chapters, options) };

    std::string text{ core::tr_format("{} chapters imported.", report.chaptersImported) };
    text += "\n" + core::tr_format("{} moves of yours and {} replies were added.", report.usersMoves, report.replies);

    if (report.alreadyThere > 0)
    {
        text += "\n"
                + core::tr_format("{} moves are in several chapters and were stored only once.", report.alreadyThere);
    }

    if (report.alternativesSkipped > 0)
    {
        text += "\n" + core::tr_format("{} alternative moves of yours were skipped (one move per position).",
                                       report.alternativesSkipped);
    }

    for (const core::SkippedChapter& skipped : report.skipped)
    {
        text += "\n" + core::tr_format("Skipped: {} ({})", skipped.name, ProblemText(skipped.problem, skipped.detail));
    }

    if (report.chaptersImported > 0)
    {
        const std::string id{ repertoire.Id() };

        Save(repertoire);
        m_repertoires.push_back(std::move(repertoire));
        RefreshCounts();
        core::Log::Info("Training: repertoire {} imported from a study ({} chapters)", id, report.chaptersImported);
    }
    else
    {
        text += std::string{ "\n" } + core::tr("Nothing was imported, so no repertoire was made.");
    }

    m_import.report = std::move(text);
    m_import.stage = ImportStage::REPORT;
}
