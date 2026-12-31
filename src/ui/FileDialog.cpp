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
#include <imgui.h>
#include <system_error>
#include <utility>
#include "core/DataFiles.h"
#include "core/I18n.h"
#include "ui/FileDialog.h"

namespace
{
    // The id of the popup. The text before ### is the title.
    constexpr const char* POPUP_ID{ "###file_dialog" };

    constexpr float DIALOG_WIDTH{ 640.0f };
    constexpr float DIALOG_HEIGHT{ 460.0f };
    constexpr float SIZE_COLUMN_WIDTH{ 90.0f };
    constexpr ImVec4 FOLDER_COLOR{ 0.92f, 0.80f, 0.40f, 1.0f };
    constexpr ImVec4 ERROR_COLOR{ 0.95f, 0.45f, 0.40f, 1.0f };

    // Puts a path into the path field. A path that is too long is cut off.
    void SetPathText(std::array<char, 1024>& t_field, const std::string& t_text)
    {
        const std::size_t length{ std::min(t_text.size(), t_field.size() - 1) };

        std::memcpy(t_field.data(), t_text.data(), length);
        t_field[length] = '\0';
    }

    // The endings for the line "Shown: ...", e.g. ".pgn".
    std::string Joined(const std::vector<std::string>& t_endings)
    {
        std::string text;

        for (const std::string& ending : t_endings)
        {
            text += (text.empty() ? "" : " ") + ending;
        }

        return text;
    }
} // namespace

//-------------------------------------------------
// Using
//-------------------------------------------------

void sg::chess::ui::FileDialog::Open(const std::filesystem::path& t_startFolder, std::vector<std::string> t_endings,
                                   const bool t_multiple)
{
    m_endings = std::move(t_endings);
    m_multiple = t_multiple;
    m_message.clear();
    Navigate(t_startFolder);
    m_openRequested = true;
}

bool sg::chess::ui::FileDialog::IsOpen() const
{
    return m_openRequested || ImGui::IsPopupOpen(POPUP_ID);
}

std::optional<std::filesystem::path> sg::chess::ui::FileDialog::Draw()
{
    if (m_openRequested)
    {
        ImGui::OpenPopup(POPUP_ID);
        m_openRequested = false;
    }

    const ImVec2 displaySize{ ImGui::GetIO().DisplaySize };
    ImGui::SetNextWindowPos(ImVec2(displaySize.x / 2.0f, displaySize.y / 2.0f), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(DIALOG_WIDTH, DIALOG_HEIGHT), ImGuiCond_Appearing);

    if (!ImGui::BeginPopupModal(core::tr_id("Choose a file", POPUP_ID).c_str(), nullptr,
                                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        return std::nullopt;
    }

    std::optional<std::filesystem::path> goTo;
    std::optional<std::filesystem::path> chosen;

    DrawShortcuts(goTo);

    if (m_multiple)
    {
        ImGui::SameLine();

        if (ImGui::Button(core::tr("Mark all")))
        {
            for (const core::FolderEntry& entry : m_listing.entries)
            {
                if (!entry.isFolder)
                {
                    m_marked.insert(entry.name);
                }
            }
        }

        ImGui::SetItemTooltip("%s", core::tr("Ctrl+click marks single files."));
    }

    ImGui::SetNextItemWidth(-1.0f);

    if (ImGui::InputText("##path", m_pathText.data(), m_pathText.size(), ImGuiInputTextFlags_EnterReturnsTrue))
    {
        chosen = TakePathText();
    }

    if (!m_message.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
        ImGui::TextUnformatted(core::tr(m_message.c_str()));
        ImGui::PopStyleColor();
    }

    DrawList(goTo, chosen);

    ImGui::TextDisabled("%s", core::tr_format("Shown: {}", m_endings.empty() ? std::string{ "*" } : Joined(m_endings))
                                  .c_str());
    ImGui::SameLine();

    // The buttons are on the right of the line.
    const float buttonsWidth{ ImGui::CalcTextSize(core::tr("Open")).x + ImGui::CalcTextSize(core::tr("Cancel")).x
                              + 4.0f * ImGui::GetStyle().FramePadding.x + ImGui::GetStyle().ItemSpacing.x };
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - buttonsWidth - ImGui::GetStyle().WindowPadding.x);

    ImGui::BeginDisabled(m_multiple ? m_marked.empty() : m_selected.empty());

    if (ImGui::Button(core::tr("Open")))
    {
        chosen = m_folder / (m_multiple ? *m_marked.begin() : m_selected);
    }

    ImGui::EndDisabled();
    ImGui::SameLine();

    if (ImGui::Button(core::tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape))
    {
        ImGui::CloseCurrentPopup();
    }

    // The folder changes only now, after the list is drawn.
    if (goTo && !chosen)
    {
        Navigate(*goTo);
    }

    if (chosen)
    {
        m_files.clear();

        // A marked file was opened: all marked files are meant. Otherwise only the one.
        if (m_multiple && chosen->parent_path() == m_folder && m_marked.contains(chosen->filename().string()))
        {
            for (const std::string& name : m_marked)
            {
                m_files.push_back(m_folder / name);
            }

            chosen = m_files.front();
        }
        else
        {
            m_files.push_back(*chosen);
        }

        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();

    return chosen;
}

//-------------------------------------------------
// Helpers
//-------------------------------------------------

void sg::chess::ui::FileDialog::Navigate(const std::filesystem::path& t_folder)
{
    // A path with ".." or a slash at the end is shown in its plain form.
    std::error_code error;
    const std::filesystem::path plain{ std::filesystem::weakly_canonical(t_folder, error) };

    m_folder = error ? t_folder.lexically_normal() : plain;
    m_listing = core::list_folder(m_folder, m_endings);
    m_selected.clear();
    m_marked.clear();
    SetPathText(m_pathText, m_folder.string());
}

std::optional<std::filesystem::path> sg::chess::ui::FileDialog::TakePathText()
{
    m_message.clear();

    const std::filesystem::path path{ m_pathText.data() };
    std::error_code error;

    if (std::filesystem::is_directory(path, error))
    {
        Navigate(path);

        return std::nullopt;
    }

    if (std::filesystem::is_regular_file(path, error) && HasWantedEnding(path.filename().string()))
    {
        return path;
    }

    m_message = core::tr_noop("This is neither a folder nor a suitable file.");

    return std::nullopt;
}

void sg::chess::ui::FileDialog::DrawShortcuts(std::optional<std::filesystem::path>& t_goTo) const
{
    if (ImGui::Button(core::tr("Up")))
    {
        t_goTo = core::parent_folder(m_folder);
    }

    const std::filesystem::path home{ core::home_folder() };
    ImGui::SameLine();

    if (ImGui::Button(core::tr("Home")))
    {
        t_goTo = home;
    }

    if (const auto downloads{ core::home_subfolder(home, "Downloads") })
    {
        ImGui::SameLine();

        if (ImGui::Button(core::tr("Downloads")))
        {
            t_goTo = *downloads;
        }
    }

    if (const auto documents{ core::home_subfolder(home, "Documents") })
    {
        ImGui::SameLine();

        if (ImGui::Button(core::tr("Documents")))
        {
            t_goTo = *documents;
        }
    }
}

void sg::chess::ui::FileDialog::DrawList(std::optional<std::filesystem::path>& t_goTo,
                                         std::optional<std::filesystem::path>& t_chosen)
{
    const float footer{ ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y };

    if (ImGui::BeginChild("##entries", ImVec2(0.0f, -footer), ImGuiChildFlags_Borders))
    {
        if (!m_listing.problem.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
            ImGui::TextUnformatted(core::tr("The folder cannot be read."));
            ImGui::PopStyleColor();
            ImGui::TextDisabled("%s", m_listing.problem.c_str());
        }
        else if (m_listing.entries.empty())
        {
            ImGui::TextDisabled("%s", core::tr("There is nothing to show in this folder."));
        }
        else if (ImGui::BeginTable("##table", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
        {
            ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("##size", ImGuiTableColumnFlags_WidthFixed, SIZE_COLUMN_WIDTH);

            for (const core::FolderEntry& entry : m_listing.entries)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(entry.name.c_str());

                const bool selected{ !entry.isFolder
                                     && (m_multiple ? m_marked.contains(entry.name) : entry.name == m_selected) };
                const std::string label{ entry.isFolder ? entry.name + "/" : entry.name };

                if (entry.isFolder)
                {
                    ImGui::PushStyleColor(ImGuiCol_Text, FOLDER_COLOR);
                }

                const bool clicked{ ImGui::Selectable(label.c_str(), selected,
                                                      ImGuiSelectableFlags_SpanAllColumns
                                                          | ImGuiSelectableFlags_AllowDoubleClick) };

                if (entry.isFolder)
                {
                    ImGui::PopStyleColor();
                }

                if (clicked && !entry.isFolder)
                {
                    m_selected = entry.name;

                    if (m_multiple)
                    {
                        // The second click of a double click leaves the marks as they are.
                        if (!ImGui::GetIO().KeyCtrl && !ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        {
                            m_marked = { entry.name };
                        }
                        else if (!m_marked.erase(entry.name))
                        {
                            m_marked.insert(entry.name);
                        }
                    }
                }

                if (clicked && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                {
                    if (entry.isFolder)
                    {
                        t_goTo = m_folder / entry.name;
                    }
                    else
                    {
                        t_chosen = m_folder / entry.name;
                    }
                }

                ImGui::TableNextColumn();

                if (!entry.isFolder)
                {
                    ImGui::TextDisabled("%s", core::format_bytes(entry.size).c_str());
                }

                ImGui::PopID();
            }

            ImGui::EndTable();
        }
    }

    ImGui::EndChild();
}

bool sg::chess::ui::FileDialog::HasWantedEnding(const std::string& t_name) const
{
    if (m_endings.empty())
    {
        return true;
    }

    std::string name{ t_name };
    std::ranges::transform(name, name.begin(),
                           [](const char t_c) { return t_c >= 'A' && t_c <= 'Z' ? static_cast<char>(t_c + 32) : t_c; });

    return std::ranges::any_of(m_endings,
                               [&name](const std::string& t_ending)
                               {
                                   return name.size() > t_ending.size()
                                          && name.compare(name.size() - t_ending.size(), t_ending.size(), t_ending)
                                                 == 0;
                               });
}
