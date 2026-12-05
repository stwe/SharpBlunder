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
#include <utility>
#include "core/ChessComParser.h"
#include "core/I18n.h"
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

    constexpr float LABEL_WIDTH{ 210.0f };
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

    // The path of the engine is longer than a name, and the button to try it stands next to it.
    // The small boards of the choice of the colours: 2 x 2 squares.
    constexpr float SWATCH_SIZE{ 56.0f };
    constexpr float SWATCH_GAP{ 24.0f };
    constexpr float SWATCH_FRAME{ 2.0f };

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
                                              std::string t_engineName, ApplyFunction t_apply)
    : m_settings(t_settings)
    , m_languages(std::move(t_languages))
    , m_engineName(std::move(t_engineName))
    , m_apply(std::move(t_apply))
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
    m_liveDepthText = m_settings.analysis.maxDepth;
    m_assessmentDepthText = m_settings.analysis.assessmentDepth;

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

                DrawDepth(core::tr("Search depth"), "##liveDepth",
                          core::tr("How deep the engine searches on the analysis board. It stops there. 0 means no "
                                   "limit: it calculates until you leave the position."),
                          m_settings.analysis.maxDepth, &core::Settings::Analysis::ClampLiveDepth, m_liveDepthText);
                DrawDepth(core::tr("Game analysis depth"), "##assessmentDepth",
                          core::tr("How deep the engine looks at each position when a game is analyzed. Higher is "
                                   "slower and a little more exact."),
                          m_settings.analysis.assessmentDepth, &core::Settings::Analysis::ClampAssessmentDepth,
                          m_assessmentDepthText);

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
