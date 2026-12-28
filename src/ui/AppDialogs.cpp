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
#include <utility>
#include "core/I18n.h"
#include "ui/AppDialogs.h"

namespace
{
    constexpr const char* QUIT_POPUP{ "###app_quit" };
    constexpr const char* ABOUT_POPUP{ "###app_about" };
    constexpr const char* ERROR_POPUP{ "###app_error" };

    constexpr ImGuiWindowFlags DIALOG_FLAGS{ ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove
                                             | ImGuiWindowFlags_NoSavedSettings };

    constexpr ImVec4 ERROR_COLOR{ 0.95f, 0.45f, 0.40f, 1.0f };
    constexpr ImVec4 DANGER_COLOR{ 0.60f, 0.16f, 0.16f, 1.0f };
    constexpr ImVec4 DANGER_HOVERED_COLOR{ 0.72f, 0.22f, 0.22f, 1.0f };

    constexpr const char* REPOSITORY{ "https://github.com/stwe/SharpBlunder" };

    // A third-party work and its license, as in the README. Names and licenses are not translated.
    struct Work
    {
        const char* name;
        const char* license;
    };

    constexpr Work WORKS[]{ { "Stockfish", "GPL 3" },
                            { "SFML", "zlib/libpng" },
                            { "Dear ImGui", "MIT" },
                            { "ImGui-SFML", "MIT" },
                            { "nlohmann/json", "MIT" },
                            { "spdlog", "MIT" },
                            { "libcurl", "curl (MIT-like)" },
                            { "cburnett pieces (Colin M. L. Burnett, via Lichess)", "GPL 2 or later" },
                            { "Roboto Medium (Christian Robertson)", "Apache License 2.0" },
                            { "Opening names (Lichess)", "CC0" } };

    void CenterNext()
    {
        const ImVec2 size{ ImGui::GetIO().DisplaySize };
        ImGui::SetNextWindowPos({ size.x * 0.5f, size.y * 0.5f }, ImGuiCond_Always, { 0.5f, 0.5f });
    }
}

//-------------------------------------------------
// Open
//-------------------------------------------------

void sg::chess::ui::AppDialogs::AskQuit(std::vector<std::string> t_unsaved, std::vector<std::string> t_running,
                                        std::string t_error)
{
    m_unsaved = std::move(t_unsaved);
    m_running = std::move(t_running);
    m_quitError = std::move(t_error);
    m_openQuit = true;
}

void sg::chess::ui::AppDialogs::ShowError(std::string t_message)
{
    m_error = std::move(t_message);
    m_openError = true;
}

//-------------------------------------------------
// Drawing
//-------------------------------------------------

sg::chess::ui::AppDialogs::Answer sg::chess::ui::AppDialogs::Draw(const std::string& t_engineName)
{
    if (m_openQuit)
    {
        ImGui::OpenPopup(QUIT_POPUP);
        m_openQuit = false;
    }

    if (m_openAbout)
    {
        ImGui::OpenPopup(ABOUT_POPUP);
        m_openAbout = false;
    }

    if (m_openError)
    {
        ImGui::OpenPopup(ERROR_POPUP);
        m_openError = false;
    }

    DrawAbout(t_engineName);
    DrawError();

    return DrawQuit();
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

sg::chess::ui::AppDialogs::Answer sg::chess::ui::AppDialogs::DrawQuit()
{
    CenterNext();

    if (!ImGui::BeginPopupModal(core::tr_id("Quit", QUIT_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return Answer::NONE;
    }

    Answer answer{ Answer::NONE };

    ImGui::TextUnformatted(m_unsaved.empty() ? core::tr("Quit SharpBlunder?") : core::tr("This is not saved yet:"));

    for (const std::string& line : m_unsaved)
    {
        ImGui::BulletText("%s", line.c_str());
    }

    for (const std::string& line : m_running)
    {
        ImGui::TextDisabled("%s", line.c_str());
    }

    if (!m_quitError.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
        ImGui::TextUnformatted(m_quitError.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();

    if (m_unsaved.empty())
    {
        if (ImGui::Button(core::tr("Quit")) || ImGui::IsKeyPressed(ImGuiKey_Enter, false))
        {
            answer = Answer::QUIT;
        }
    }
    else
    {
        if (ImGui::Button(core::tr("Save and quit")))
        {
            answer = Answer::SAVE_AND_QUIT;
        }

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, DANGER_COLOR);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, DANGER_HOVERED_COLOR);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, DANGER_HOVERED_COLOR);

        if (ImGui::Button(core::tr("Quit without saving")))
        {
            answer = Answer::QUIT;
        }

        ImGui::PopStyleColor(3);
    }

    ImGui::SameLine();

    const bool cancel{ ImGui::Button(core::tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false) };

    if (cancel || answer != Answer::NONE)
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();

    return answer;
}

void sg::chess::ui::AppDialogs::DrawAbout(const std::string& t_engineName)
{
    CenterNext();

    if (!ImGui::BeginPopupModal(core::tr_id("About SharpBlunder", ABOUT_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    ImGui::TextUnformatted("SharpBlunder");
    ImGui::TextUnformatted(core::tr("Opening training and analysis of chess games."));
    ImGui::Spacing();
    ImGui::TextUnformatted("Copyright (c) 2026 stwe");
    ImGui::TextUnformatted(core::tr("Free software under the GNU General Public License, version 3 or later."));
    ImGui::TextUnformatted(REPOSITORY);
    ImGui::SameLine();

    if (ImGui::SmallButton(core::tr("Copy")))
    {
        ImGui::SetClipboardText(REPOSITORY);
    }

    ImGui::Spacing();
    ImGui::TextUnformatted(core::tr_format("Engine: {}", t_engineName).c_str());
    ImGui::SeparatorText(core::tr("Third-party works"));

    if (ImGui::BeginTable("##works", 2, ImGuiTableFlags_SizingFixedFit))
    {
        for (const Work& work : WORKS)
        {
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(work.name);
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", work.license);
        }

        ImGui::EndTable();
    }

    ImGui::Spacing();

    if (ImGui::Button(core::tr("Close")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void sg::chess::ui::AppDialogs::DrawError() const
{
    CenterNext();

    if (!ImGui::BeginPopupModal(core::tr_id("Error", ERROR_POPUP).c_str(), nullptr, DIALOG_FLAGS))
    {
        return;
    }

    ImGui::TextUnformatted(m_error.c_str());
    ImGui::Spacing();

    if (ImGui::Button(core::tr("OK")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}
