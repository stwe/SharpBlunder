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

#include <imgui.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include "core/ChessComParser.h"
#include "core/DataFiles.h"
#include "core/I18n.h"
#include "core/Log.h"
#include "ui/Layout.h"
#include "ui/screens/SettingsScreen.h"

namespace
{
    // The same window as the other pages: everything to the right of the navigation bar, without a title bar.
    constexpr ImGuiWindowFlags WINDOW_FLAGS{ ImGuiWindowFlags_NoTitleBar |
                                             ImGuiWindowFlags_NoResize |
                                             ImGuiWindowFlags_NoMove |
                                             ImGuiWindowFlags_NoCollapse |
                                             ImGuiWindowFlags_NoSavedSettings };

    constexpr float LABEL_WIDTH{ 250.0f };
    constexpr float FIELD_WIDTH{ 280.0f };

    // The number fields for the search depth: how wide they are, and how wide the hints may be.
    constexpr float DEPTH_FIELD_WIDTH{ 140.0f };
    constexpr float HINT_WIDTH{ 520.0f };
    constexpr float MARGIN{ 24.0f };

    constexpr ImVec4 ERROR_COLOR{ 1.0f, 0.4f, 0.4f, 1.0f };
    constexpr ImVec4 OK_COLOR{ 0.45f, 0.85f, 0.5f, 1.0f };

    // The name of a theme under its small board.
    const char* ThemeName(const sg::chess::core::BoardTheme t_theme)
    {
        switch (t_theme)
        {
        case sg::chess::core::BoardTheme::BROWN:
            return sg::chess::core::tr("Brown");
        case sg::chess::core::BoardTheme::GREEN:
            return sg::chess::core::tr("Green");
        case sg::chess::core::BoardTheme::BLUE:
            return sg::chess::core::tr("Blue");
        case sg::chess::core::BoardTheme::GRAY:
            return sg::chess::core::tr("Gray");
        case sg::chess::core::BoardTheme::PURPLE:
            return sg::chess::core::tr("Purple");
        }

        return "";
    }

    // The name of a kind of data in the list.
    const char* DataName(const sg::chess::core::DataKind t_kind)
    {
        switch (t_kind)
        {
        case sg::chess::core::DataKind::CHESSCOM_CACHE:
            return sg::chess::core::tr("Chess.com data");
        case sg::chess::core::DataKind::ANALYSES:
            return sg::chess::core::tr("Game analyses");
        case sg::chess::core::DataKind::GAMES:
            return sg::chess::core::tr("Analysis board files");
        case sg::chess::core::DataKind::REPERTOIRES:
            return sg::chess::core::tr("Opening repertoires");
        case sg::chess::core::DataKind::REVIEWS:
            return sg::chess::core::tr("Learning history");
        }

        return "";
    }

    // What deleting a kind of data means, under its row.
    const char* DataHint(const sg::chess::core::DataKind t_kind)
    {
        switch (t_kind)
        {
        case sg::chess::core::DataKind::CHESSCOM_CACHE:
            return sg::chess::core::tr("The games that were fetched from chess.com. They are fetched again.");
        case sg::chess::core::DataKind::ANALYSES:
            return sg::chess::core::tr("The analyses of games. A game is analyzed again when it is opened.");
        case sg::chess::core::DataKind::GAMES:
            return sg::chess::core::tr("PGN files that you saved or opened on the analysis board. They cannot be "
                                       "restored.");
        case sg::chess::core::DataKind::REPERTOIRES:
            return sg::chess::core::tr("The repertoires of the opening training. They cannot be restored.");
        case sg::chess::core::DataKind::REVIEWS:
            return sg::chess::core::tr("What you have learned. Without it every card is new again.");
        }

        return "";
    }

    // The colours of a button that cannot be taken back: red, a little lighter under the mouse.
    constexpr ImVec4 DANGER_BUTTON_COLOR{ 0.60f, 0.16f, 0.16f, 1.0f };
    constexpr ImVec4 DANGER_BUTTON_HOVERED_COLOR{ 0.75f, 0.22f, 0.22f, 1.0f };
    constexpr ImVec4 DANGER_BUTTON_ACTIVE_COLOR{ 0.85f, 0.28f, 0.28f, 1.0f };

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

    // How many files and how much room, for the list and for the question: "1 file, 10 B" or "3 files, 2.0 KB".
    std::string UsageText(const sg::chess::core::DataUsage& t_usage)
    {
        const std::string size{ sg::chess::core::format_bytes(t_usage.bytes) };

        return t_usage.files == 1 ? sg::chess::core::tr_format("{} file, {}", t_usage.files, size)
                                  : sg::chess::core::tr_format("{} files, {}", t_usage.files, size);
    }

    // The path of the engine is longer than a name, and the button to try it stands next to it.
    // The small boards of the choice of the colours: 2 x 2 squares.
    constexpr float SWATCH_SIZE{ 56.0f };
    constexpr float SWATCH_GAP{ 24.0f };
    constexpr float SWATCH_FRAME{ 2.0f };

    // The tab "Data": where the button stands, how wide it is, and how wide the text of the question is.
    constexpr float DELETE_BUTTON_X{ 250.0f };
    constexpr float DELETE_BUTTON_WIDTH{ 170.0f };
    constexpr float RESET_BUTTON_WIDTH{ 240.0f };
    constexpr float QUESTION_WIDTH{ 440.0f };

    constexpr float PATH_FIELD_WIDTH{ 380.0f };
    constexpr float TEST_BUTTON_WIDTH{ 80.0f };

    // The label of a row: the text on the left, and the field starts at LABEL_WIDTH.
    void Label(const char* t_text)
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(t_text);
        ImGui::SameLine(LABEL_WIDTH);
    }
} // namespace

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::SettingsScreen::SettingsScreen(core::Settings& t_settings, std::vector<core::Language> t_languages,
                                              std::string t_engineName, std::filesystem::path t_dataDir,
                                              ApplyFunction t_apply, ResetFunction t_onReset,
                                              TrainingDeletedFunction t_onTrainingDeleted)
    : m_settings(t_settings)
    , m_languages(std::move(t_languages))
    , m_engineName(std::move(t_engineName))
    , m_dataDir(std::move(t_dataDir))
    , m_apply(std::move(t_apply))
    , m_onReset(std::move(t_onReset))
    , m_onTrainingDeleted(std::move(t_onTrainingDeleted))
{
}

//-------------------------------------------------
// Screen
//-------------------------------------------------

std::string_view sg::chess::ui::SettingsScreen::Title() const noexcept
{
    return core::tr("Settings");
}

void sg::chess::ui::SettingsScreen::OnEnter()
{
    LoadFields();

    m_dataTabShown = false;
    m_pending = Action::NONE;
    m_dataMessage.clear();
    m_dataMessageIsError = false;
}

void sg::chess::ui::SettingsScreen::LoadFields()
{
    m_liveDepthText = m_settings.analysis.maxDepth;
    m_assessmentDepthText = m_settings.analysis.assessmentDepth;
    m_newCardsText = m_settings.training.newCardsPerDay;

    std::ranges::fill(m_enginePath, '\0');
    std::strncpy(m_enginePath.data(), m_settings.engine.path.c_str(), m_enginePath.size() - 1);
    m_checkResult.reset();
    m_checkedPath.clear();

    std::ranges::fill(m_chesscomUsername, '\0');
    std::strncpy(m_chesscomUsername.data(), m_settings.accounts.chesscom.username.c_str(),
                 m_chesscomUsername.size() - 1);
}

void sg::chess::ui::SettingsScreen::DrawGui()
{
    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };

    // The page stands a little off the edges of the window, like the side panel of the analysis page.
    ImGui::SetNextWindowPos({ NAVIGATION_WIDTH + PAGE_MARGIN_SIDE, PAGE_MARGIN_TOP });
    ImGui::SetNextWindowSize({ displaySize.x - NAVIGATION_WIDTH - 2.0f * PAGE_MARGIN_SIDE,
                               displaySize.y - PAGE_MARGIN_TOP - PAGE_MARGIN_BOTTOM });

    // The padding is read when the window begins. It is taken back at once, or the popup of the list has it, too.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { MARGIN, MARGIN });
    const bool visible{ ImGui::Begin("##content", nullptr, WINDOW_FLAGS) };
    ImGui::PopStyleVar();

    if (visible)
    {
        ImGui::SeparatorText(core::tr("Settings"));
        ImGui::Spacing();

        if (ImGui::BeginTabBar("##tabs"))
        {
            // The identity after "###" keeps the tab when the language changes.
            if (ImGui::BeginTabItem(core::tr_id("General", "###general").c_str()))
            {
                ImGui::Spacing();
                DrawLanguage();

                ImGui::Spacing();
                ImGui::SeparatorText(core::tr("Appearance"));
                DrawBoardTheme();

                ImGui::Spacing();
                ImGui::SeparatorText(core::tr("Training"));
                DrawDepth(core::tr("New cards per day"), "##newCards",
                          core::tr("How many new cards practising brings on its own each day, over all repertoires. "
                                   "After that you can ask for more."),
                          m_settings.training.newCardsPerDay, &core::Settings::Training::ClampNewCards,
                          m_newCardsText);

                ImGui::Spacing();
                ImGui::SeparatorText(core::tr("Accounts"));
                DrawAccounts();

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(core::tr_id("Engine", "###engine").c_str()))
            {
                ImGui::Spacing();
                DrawEngine();

                ImGui::Spacing();
                ImGui::SeparatorText(core::tr("Analysis"));

                Label(core::tr("Live analysis"));
                if (ImGui::Checkbox(core::tr("Switch the engine on when the program starts"),
                                    &m_settings.analysis.engineOnAtStart))
                {
                    Changed();
                }

                ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);
                ImGui::TextDisabled("%s", core::tr("This takes effect the next time the program starts."));

                DrawDepth(core::tr("Search depth (analysis board)"), "##liveDepth",
                          core::tr("How deep the engine searches on the analysis board. It stops there. 0 means no "
                                   "limit: it calculates until you leave the position."),
                          m_settings.analysis.maxDepth, &core::Settings::Analysis::ClampLiveDepth, m_liveDepthText);
                DrawDepth(core::tr("Search depth (game analysis)"), "##assessmentDepth",
                          core::tr("How deep the engine looks at each position when a game is analyzed. Higher is "
                                   "slower and a little more exact."),
                          m_settings.analysis.assessmentDepth, &core::Settings::Analysis::ClampAssessmentDepth,
                          m_assessmentDepthText);

                ImGui::EndTabItem();
            }

            // The files are counted when the tab is opened, not in every frame.
            const bool wasShown{ m_dataTabShown };
            m_dataTabShown = false;

            if (ImGui::BeginTabItem(core::tr_id("Data", "###data").c_str()))
            {
                m_dataTabShown = true;

                if (!wasShown)
                {
                    RefreshUsage();
                }

                ImGui::Spacing();
                DrawData();

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        if (!m_error.empty())
        {
            ImGui::Spacing();
            ImGui::TextColored(ERROR_COLOR, "%s",
                               core::tr_format("The settings could not be saved: {}", m_error).c_str());
        }
    }
    ImGui::End();
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

void sg::chess::ui::SettingsScreen::DrawDepth(const char* t_label, const char* t_id, const char* t_hint,
                                              int& t_field, int (*t_clamp)(const int), int& t_buffer)
{
    Label(t_label);
    ImGui::PushID(t_id);

    // The number is only put into the settings when the user has finished: while typing "30", the "3" would be
    // moved into the range at once. So the field has no buttons of its own (their state would hide the end of the
    // typing), and the buttons next to it are made here.
    bool commit{ false };
    ImGui::SetNextItemWidth(DEPTH_FIELD_WIDTH);
    ImGui::InputInt("##number", &t_buffer, 0, 0);
    commit = ImGui::IsItemDeactivatedAfterEdit();

    ImGui::SameLine();

    if (ImGui::Button("-"))
    {
        t_buffer = t_clamp(t_buffer - 1);
        commit = true;
    }

    ImGui::SameLine();

    if (ImGui::Button("+"))
    {
        t_buffer = t_clamp(t_buffer + 1);
        commit = true;
    }

    if (commit)
    {
        t_buffer = t_clamp(t_buffer);

        if (t_buffer != t_field)
        {
            t_field = t_buffer;
            Changed();
        }
    }

    ImGui::PopID();

    ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + HINT_WIDTH);
    ImGui::TextDisabled("%s", t_hint);
    ImGui::PopTextWrapPos();
}

void sg::chess::ui::SettingsScreen::DrawEngine()
{
    // The result of a test that has finished.
    if (auto result{ m_check.Take() })
    {
        m_checkResult = std::move(result);
    }

    const bool busy{ m_check.IsBusy() };
    const std::string text{ m_enginePath.data() };

    Label(core::tr("Path of Stockfish"));
    ImGui::SetNextItemWidth(PATH_FIELD_WIDTH);
    ImGui::InputTextWithHint("##enginePath", core::tr("Empty: search for \"stockfish\""), m_enginePath.data(),
                             m_enginePath.size());

    // Saved when the field is left, not after every letter.
    if (ImGui::IsItemDeactivatedAfterEdit())
    {
        m_settings.engine.path = m_enginePath.data();
        Changed();
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(busy);

    // A path that was typed must work as it is. Without one, the usual places are searched, as at the start.
    if (ImGui::Button(core::tr("Test"), { TEST_BUTTON_WIDTH, 0.0f }))
    {
        m_checkedPath = text;
        m_checkResult.reset();
        m_check.Start(text.empty() ? "stockfish" : text, text.empty());
    }

    ImGui::EndDisabled();

    ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);

    if (busy)
    {
        ImGui::TextDisabled("%s", core::tr("Trying ..."));
    }
    else if (m_checkResult && m_checkedPath == text)
    {
        if (m_checkResult->ok)
        {
            ImGui::TextColored(OK_COLOR, "%s", core::tr_format("This works: {}", m_checkResult->name).c_str());
        }
        else
        {
            ImGui::TextColored(ERROR_COLOR, "%s",
                               core::tr("This did not work. The program was not found, it may not be run, or it is "
                                        "not a chess engine."));
        }
    }
    else
    {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + HINT_WIDTH);
        ImGui::TextDisabled("%s", core::tr("The path is used the next time the program starts. The command line "
                                           "and the environment variable STOCKFISH come first."));
        ImGui::PopTextWrapPos();
    }

    Label(core::tr("In use"));
    ImGui::TextUnformatted(m_engineName.empty() ? "-" : m_engineName.c_str());
}

void sg::chess::ui::SettingsScreen::DrawAccounts()
{
    Label(core::tr("Chess.com username"));
    ImGui::SetNextItemWidth(FIELD_WIDTH);
    ImGui::InputText("##chesscomUsername", m_chesscomUsername.data(), m_chesscomUsername.size(),
                     ImGuiInputTextFlags_AutoSelectAll);

    // Saved when the field is left, not after every letter.
    if (ImGui::IsItemDeactivatedAfterEdit())
    {
        m_settings.accounts.chesscom.username = m_chesscomUsername.data();
        Changed();
    }

    ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);

    if (const std::string name{ m_chesscomUsername.data() }; !name.empty() && !core::is_valid_chesscom_username(name))
    {
        ImGui::TextColored(ERROR_COLOR, "%s", core::tr("This is not a possible user name on chess.com."));
    }
    else
    {
        ImGui::TextDisabled("%s", core::tr("The page My Games starts with this name. You can change it there."));
    }
}

void sg::chess::ui::SettingsScreen::DrawLanguage()
{
    // What "auto" comes to on this system, so that the user sees what the choice means.
    const std::string resolved{ core::resolve_language(core::Settings::AUTO_LANGUAGE, core::system_language(),
                                                       m_languages) };
    const auto nameOf = [&](const std::string& t_code)
    {
        const auto it{ std::ranges::find(m_languages, t_code, &core::Language::code) };
        return it == m_languages.end() ? t_code : it->nativeName;
    };

    const std::string automatic{ core::tr_format("Automatic ({})", nameOf(resolved)) };
    const bool isAutomatic{ m_settings.language == core::Settings::AUTO_LANGUAGE };

    Label(core::tr("Language"));
    ImGui::SetNextItemWidth(FIELD_WIDTH);

    if (ImGui::BeginCombo("##language", isAutomatic ? automatic.c_str() : nameOf(m_settings.language).c_str()))
    {
        if (ImGui::Selectable(automatic.c_str(), isAutomatic))
        {
            m_settings.language = core::Settings::AUTO_LANGUAGE;
            Changed();
        }

        for (const core::Language& language : m_languages)
        {
            if (ImGui::Selectable(language.nativeName.c_str(), m_settings.language == language.code))
            {
                m_settings.language = language.code;
                Changed();
            }
        }

        ImGui::EndCombo();
    }
}

void sg::chess::ui::SettingsScreen::RefreshUsage()
{
    for (std::size_t i{ 0 }; i < core::ALL_DATA_KINDS.size(); ++i)
    {
        m_usage[i] = core::data_usage(m_dataDir, core::ALL_DATA_KINDS[i]);
    }
}

void sg::chess::ui::SettingsScreen::DrawData()
{
    Label(core::tr("Folder"));
    ImGui::TextUnformatted(m_dataDir.string().c_str());

    ImGui::Spacing();
    ImGui::SeparatorText(core::tr("Stored data"));

    // One row for each kind: what is there, and the button. The question is asked when a button is pressed.
    for (std::size_t i{ 0 }; i < core::ALL_DATA_KINDS.size(); ++i)
    {
        const core::DataKind kind{ core::ALL_DATA_KINDS[i] };
        const core::DataUsage& usage{ m_usage[i] };

        ImGui::PushID(static_cast<int>(i));
        Label(DataName(kind));

        ImGui::TextUnformatted(UsageText(usage).c_str());

        ImGui::SameLine(LABEL_WIDTH + DELETE_BUTTON_X);
        ImGui::BeginDisabled(usage.files == 0);

        PushDangerButton();

        if (ImGui::Button(core::tr("Delete"), { DELETE_BUTTON_WIDTH, 0.0f }))
        {
            m_pending = ClearAction(kind);
            m_openConfirmation = true;
        }

        PopDangerButton();
        ImGui::EndDisabled();

        ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);
        ImGui::TextDisabled("%s", DataHint(kind));
        ImGui::PopID();
    }

    ImGui::Spacing();
    ImGui::SeparatorText(core::tr("Reset and delete"));

    Label(core::tr("Settings"));

    if (ImGui::Button(core::tr("Reset settings"), { RESET_BUTTON_WIDTH, 0.0f }))
    {
        m_pending = Action::RESET_SETTINGS;
        m_openConfirmation = true;
    }

    ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);
    ImGui::TextDisabled("%s", core::tr("All settings go back to their defaults. No files are deleted."));

    Label(core::tr("Everything"));

    PushDangerButton();

    if (ImGui::Button(core::tr("Delete everything"), { RESET_BUTTON_WIDTH, 0.0f }))
    {
        // The question names the files, so the numbers must be those of now.
        RefreshUsage();
        m_pending = Action::DELETE_ALL;
        m_openConfirmation = true;
    }

    PopDangerButton();

    ImGui::SetCursorPosX(LABEL_WIDTH + MARGIN);
    ImGui::TextDisabled("%s",
                        core::tr("Deletes the settings and all the data above."));

    if (!m_dataMessage.empty())
    {
        ImGui::Spacing();
        ImGui::TextColored(m_dataMessageIsError ? ERROR_COLOR : OK_COLOR, "%s", m_dataMessage.c_str());
    }

    DrawConfirmation();
}

sg::chess::ui::SettingsScreen::Action sg::chess::ui::SettingsScreen::ClearAction(const core::DataKind t_kind) noexcept
{
    switch (t_kind)
    {
    case core::DataKind::CHESSCOM_CACHE:
        return Action::CLEAR_CACHE;
    case core::DataKind::ANALYSES:
        return Action::CLEAR_ANALYSES;
    case core::DataKind::GAMES:
        return Action::CLEAR_GAMES;
    case core::DataKind::REPERTOIRES:
        return Action::CLEAR_REPERTOIRES;
    case core::DataKind::REVIEWS:
        return Action::CLEAR_REVIEWS;
    }

    return Action::NONE;
}

//-------------------------------------------------
// Confirmation
//-------------------------------------------------

void sg::chess::ui::SettingsScreen::DrawConfirmation()
{
    // The popup belongs to the same place in the window as the button that opens it.
    if (m_openConfirmation)
    {
        ImGui::OpenPopup("###confirm");
        m_openConfirmation = false;
    }

    const ImVec2 center{ ImGui::GetMainViewport()->GetCenter() };
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, { 0.5f, 0.5f });

    if (!ImGui::BeginPopupModal(core::tr_id("Are you sure?", "###confirm").c_str(), nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }

    const char* question{ "" };
    const char* answer{ core::tr("Delete") };

    switch (m_pending)
    {
    case Action::CLEAR_CACHE:
        question = core::tr("The games that were fetched from chess.com are deleted from this computer. They are "
                            "fetched again when you reload the list.");
        break;
    case Action::CLEAR_ANALYSES:
        question = core::tr("The game analyses are deleted. A game is analyzed again when it is opened, which takes "
                            "a while.");
        break;
    case Action::CLEAR_GAMES:
        question = core::tr("All files of the analysis board (PGN files in the folder \"games\") are deleted. This "
                            "cannot be undone.");
        break;
    case Action::CLEAR_REPERTOIRES:
        question = core::tr("All opening repertoires are deleted. An open editor is closed, and its changes are lost. "
                            "If the folder is synchronized (e.g. with Nextcloud), they are deleted on the other "
                            "devices too. This cannot be undone.");
        break;
    case Action::CLEAR_REVIEWS:
        question = core::tr("The learning history is deleted: every card is new again. The repertoires stay. If the "
                            "folder is synchronized (e.g. with Nextcloud), it is deleted on the other devices too. "
                            "This cannot be undone.");
        break;
    case Action::RESET_SETTINGS:
        question = core::tr("All settings go back to their defaults. No files are deleted.");
        answer = core::tr("Reset");
        break;
    case Action::DELETE_ALL:
        question = core::tr("This deletes everything that the program has stored. It cannot be undone:");
        answer = core::tr("Delete everything");
        break;
    case Action::NONE:
        break;
    }

    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + QUESTION_WIDTH);
    ImGui::TextUnformatted(question);
    ImGui::PopTextWrapPos();

    if (m_pending == Action::DELETE_ALL)
    {
        DrawDeleteAllList();
    }

    ImGui::Spacing();

    // The action is done here, after the answer. The page is not changed while rows of it are being drawn.
    // What deletes something is red.
    const bool isDanger{ m_pending != Action::RESET_SETTINGS };

    if (isDanger)
    {
        PushDangerButton();
    }

    const bool answered{ ImGui::Button(answer, { DELETE_BUTTON_WIDTH, 0.0f }) };

    if (isDanger)
    {
        PopDangerButton();
    }

    if (answered)
    {
        const Action action{ m_pending };
        m_pending = Action::NONE;
        ImGui::CloseCurrentPopup();
        Perform(action);
    }

    ImGui::SameLine();

    if (ImGui::Button(core::tr("Cancel"), { DELETE_BUTTON_WIDTH, 0.0f }))
    {
        m_pending = Action::NONE;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::SettingsScreen::DrawDeleteAllList()
{
    ImGui::Spacing();
    ImGui::BulletText("%s", core::tr("Settings"));

    for (std::size_t i{ 0 }; i < core::ALL_DATA_KINDS.size(); ++i)
    {
        const core::DataKind kind{ core::ALL_DATA_KINDS[i] };
        const std::string text{ core::tr_format("{}: {}", DataName(kind), UsageText(m_usage[i])) };

        // What you made yourself and cannot get back stands out.
        if (kind == core::DataKind::GAMES || kind == core::DataKind::REPERTOIRES || kind == core::DataKind::REVIEWS)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
            ImGui::BulletText("%s", text.c_str());
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::BulletText("%s", text.c_str());
        }
    }
}

void sg::chess::ui::SettingsScreen::Perform(const Action t_action)
{
    core::ClearResult total;

    const auto clear = [&](const core::DataKind t_kind)
    {
        const core::ClearResult result{ core::clear_data(m_dataDir, t_kind) };
        total.removed += result.removed;
        total.failed += result.failed;
    };

    switch (t_action)
    {
    case Action::CLEAR_CACHE:
        clear(core::DataKind::CHESSCOM_CACHE);
        break;
    case Action::CLEAR_ANALYSES:
        clear(core::DataKind::ANALYSES);
        break;
    case Action::CLEAR_GAMES:
        clear(core::DataKind::GAMES);
        break;
    case Action::CLEAR_REPERTOIRES:
        clear(core::DataKind::REPERTOIRES);
        break;
    case Action::CLEAR_REVIEWS:
        clear(core::DataKind::REVIEWS);
        break;
    case Action::RESET_SETTINGS:
    case Action::DELETE_ALL:
        if (t_action == Action::DELETE_ALL)
        {
            const core::ClearResult result{ core::clear_all_data(m_dataDir) };
            total.removed += result.removed;
            total.failed += result.failed;
        }

        // The settings are put back in memory and the file is written anew. Language, depths and the colours of the
        // board follow at once (Changed() applies them).
        m_settings = core::Settings{};
        Changed();
        LoadFields();
        break;
    case Action::NONE:
        return;
    }

    const char* what{ "" };

    switch (t_action)
    {
    case Action::CLEAR_CACHE:
        what = "chess.com data deleted";
        break;
    case Action::CLEAR_ANALYSES:
        what = "game analyses deleted";
        break;
    case Action::CLEAR_GAMES:
        what = "analysis board files deleted";
        break;
    case Action::CLEAR_REPERTOIRES:
        what = "opening repertoires deleted";
        break;
    case Action::CLEAR_REVIEWS:
        what = "learning history deleted";
        break;
    case Action::RESET_SETTINGS:
        what = "settings reset";
        break;
    case Action::DELETE_ALL:
        what = "everything deleted";
        break;
    case Action::NONE:
        break;
    }

    core::Log::Info("Data: {}: {} files deleted, {} could not be deleted", what, total.removed, total.failed);

    // The pages that show the chess.com games or the settings let go of them.
    if ((t_action == Action::CLEAR_CACHE || t_action == Action::RESET_SETTINGS || t_action == Action::DELETE_ALL)
        && m_onReset)
    {
        m_onReset();
    }

    // The training page must not keep, and save again, what is gone.
    const bool repertoiresGone{ t_action == Action::CLEAR_REPERTOIRES || t_action == Action::DELETE_ALL };

    if ((repertoiresGone || t_action == Action::CLEAR_REVIEWS) && m_onTrainingDeleted)
    {
        m_onTrainingDeleted(repertoiresGone);
    }

    if (t_action == Action::RESET_SETTINGS)
    {
        m_dataMessage = core::tr("The settings were reset.");
    }
    else if (t_action == Action::DELETE_ALL)
    {
        m_dataMessage = core::tr_format("Everything was deleted. Files deleted: {}", total.removed);
    }
    else
    {
        m_dataMessage = core::tr_format("Files deleted: {}", total.removed);
    }

    m_dataMessageIsError = total.failed > 0;

    if (total.failed > 0)
    {
        m_dataMessage += " " + core::tr_format("Files that could not be deleted: {}", total.failed);
    }

    RefreshUsage();
}

void sg::chess::ui::SettingsScreen::DrawBoardTheme()
{
    Label(core::tr("Board colors"));

    int index{ 0 };

    for (const core::BoardTheme theme : core::ALL_BOARD_THEMES)
    {
        if (index > 0)
        {
            ImGui::SameLine(0.0f, SWATCH_GAP);
        }

        ImGui::PushID(index);
        ImGui::BeginGroup();

        const ImVec2 position{ ImGui::GetCursorScreenPos() };
        const bool selected{ theme == m_settings.appearance.boardTheme };

        if (ImGui::InvisibleButton("##theme", { SWATCH_SIZE, SWATCH_SIZE }))
        {
            m_settings.appearance.boardTheme = theme;
            Changed();
        }

        // The squares as on the board: a1 (bottom left) is dark.
        const core::BoardColors colors{ core::board_colors(theme) };
        const ImU32 light{ IM_COL32(colors.light.r, colors.light.g, colors.light.b, 255) };
        const ImU32 dark{ IM_COL32(colors.dark.r, colors.dark.g, colors.dark.b, 255) };
        const float half{ SWATCH_SIZE / 2.0f };
        ImDrawList* draw{ ImGui::GetWindowDrawList() };

        for (int row{ 0 }; row < 2; ++row)
        {
            for (int column{ 0 }; column < 2; ++column)
            {
                const ImVec2 corner{ position.x + static_cast<float>(column) * half,
                                     position.y + static_cast<float>(row) * half };

                draw->AddRectFilled(corner, { corner.x + half, corner.y + half },
                                    (row + column) % 2 == 1 ? dark : light);
            }
        }

        if (selected)
        {
            draw->AddRect({ position.x - SWATCH_FRAME, position.y - SWATCH_FRAME },
                          { position.x + SWATCH_SIZE + SWATCH_FRAME, position.y + SWATCH_SIZE + SWATCH_FRAME },
                          IM_COL32(255, 255, 255, 255), 0.0f, 0, SWATCH_FRAME);
        }
        else if (ImGui::IsItemHovered())
        {
            draw->AddRect(position, { position.x + SWATCH_SIZE, position.y + SWATCH_SIZE },
                          IM_COL32(180, 180, 180, 255), 0.0f, 0, 1.0f);
        }

        ImGui::TextUnformatted(ThemeName(theme));
        ImGui::EndGroup();
        ImGui::PopID();

        ++index;
    }
}

void sg::chess::ui::SettingsScreen::Changed()
{
    m_error = m_apply ? m_apply().value_or("") : "";
}
