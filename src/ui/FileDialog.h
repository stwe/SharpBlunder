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

#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "core/FileBrowser.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // FileDialog
    //-------------------------------------------------

    /**
     * @brief A dialog in which the user chooses a file. ImGui has none of its own.
     *
     * The dialog shows the folders and the files with the wanted endings of one folder. The user goes into a
     * folder with a double click, goes up with "Up", jumps to the home folder or the downloads folder, or types a
     * path. A file is chosen with a double click, or with a click and "Open". Nothing is read, written or changed
     * in the folders.
     *
     * Usage: call Open(), and call Draw() in every frame at the place where the dialog is to appear (a popup
     * is opened there, so the call must be in the same ID scope as the call to Open()'s window, e.g. inside another
     * popup if the dialog is opened from it). Draw() returns the file once, in the frame in which it was chosen.
     */
    class FileDialog
    {
    public:
        //-------------------------------------------------
        // Using
        //-------------------------------------------------

        /**
         * @brief Opens the dialog in the next call of Draw().
         *
         * @param t_startFolder The folder to start in. A folder that cannot be read is shown with a message.
         * @param t_endings The endings of the files that are shown, in lower case with the dot, e.g. ".pgn". Empty:
         *        all files.
         * @param t_multiple True: Ctrl+click marks several files, and a button marks all. See Files().
         */
        void Open(const std::filesystem::path& t_startFolder, std::vector<std::string> t_endings,
                  bool t_multiple = false);

        /**
         * @brief Gives all files that were chosen. Valid after Draw() has returned a file.
         *
         * @return The files, ordered by name. At least the one that Draw() returned.
         */
        [[nodiscard]] const std::vector<std::filesystem::path>& Files() const noexcept { return m_files; }

        /**
         * @brief Builds the dialog if it is open.
         *
         * @return The file that the user chose, in the frame in which it was chosen. Otherwise nothing.
         */
        [[nodiscard]] std::optional<std::filesystem::path> Draw();

        /**
         * @brief Tells whether the dialog is open now.
         *
         * @return True while the window is shown.
         */
        [[nodiscard]] bool IsOpen() const;

        /**
         * @brief Gives the folder that the dialog shows, or showed last.
         *
         * @return The folder.
         */
        [[nodiscard]] const std::filesystem::path& Folder() const noexcept { return m_folder; }

    private:
        //-------------------------------------------------
        // Helpers
        //-------------------------------------------------

        /**
         * @brief Shows another folder: reads it, clears the choice and writes the path into the path field.
         *
         * @param t_folder The folder.
         */
        void Navigate(const std::filesystem::path& t_folder);

        /**
         * @brief Handles the text of the path field: a folder is entered, a file with a wanted ending is chosen.
         *
         * @return The file if one was chosen, else nothing.
         */
        [[nodiscard]] std::optional<std::filesystem::path> TakePathText();

        /**
         * @brief Builds the buttons for the home folder, the downloads folder and the folder above.
         *
         * @param t_goTo Set to the folder to show next if the user chose one, else left as it is.
         */
        void DrawShortcuts(std::optional<std::filesystem::path>& t_goTo) const;

        /**
         * @brief Builds the table of folders and files.
         *
         * @param t_goTo Set to the folder to show next if the user chose one, else left as it is.
         * @param t_chosen Set to the file if the user chose one by a double click, else left as it is.
         */
        void DrawList(std::optional<std::filesystem::path>& t_goTo, std::optional<std::filesystem::path>& t_chosen);

        /**
         * @brief Tells whether a name ends with one of the wanted endings, the case of the letters not counting.
         *
         * @param t_name The name of a file.
         *
         * @return True if the file may be chosen.
         */
        [[nodiscard]] bool HasWantedEnding(const std::string& t_name) const;

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        bool m_openRequested{ false }; ///< Open() was called: the popup is opened in the next Draw()
        std::filesystem::path m_folder; ///< The folder that is shown
        core::FolderListing m_listing; ///< What is in it
        std::vector<std::string> m_endings; ///< The endings of the files that are shown
        std::string m_selected; ///< The name of the file that is marked. Empty: none
        std::string m_message; ///< What went wrong with the path field (English). Empty: nothing
        bool m_multiple{ false }; ///< Several files can be chosen
        std::set<std::string> m_marked; ///< The names that are marked in that case
        std::vector<std::filesystem::path> m_files; ///< What was chosen
        std::array<char, 1024> m_pathText{}; ///< The path field
    };
}
