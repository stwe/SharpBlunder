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

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace sg::chess::core
{
    //-------------------------------------------------
    // FolderEntry / FolderListing
    //-------------------------------------------------

    /**
     * @brief One entry of a folder, as the file dialog shows it.
     */
    struct FolderEntry
    {
        std::string name; ///< The name of the file or folder, without the path
        bool isFolder{ false }; ///< True for a folder (or a link to a folder)
        std::uintmax_t size{ 0 }; ///< The size of a file in bytes. 0 for a folder
    };

    /**
     * @brief What is in a folder.
     */
    struct FolderListing
    {
        std::filesystem::path folder; ///< The folder that was read
        std::vector<FolderEntry> entries; ///< The folders first, then the files, each group sorted by name
        std::string problem; ///< Why the folder could not be read (English). Empty if it could
    };

    //-------------------------------------------------
    // Reading a folder
    //-------------------------------------------------

    /**
     * @brief Reads a folder for the file dialog.
     *
     * Hidden entries (names that start with a dot) are left out, and so are entries that are neither a folder nor
     * a file (sockets, broken links). A link is followed: a link to a folder is a folder. A file is listed only if
     * its ending is one of the given ones. Folders are always listed. The names are sorted without regard to the case
     * of the letters (A to Z only), the folders before the files. Nothing is changed in the folder.
     *
     * @param t_folder The folder.
     * @param t_endings The endings of the files that are shown, written in lower case with the dot, e.g. ".pgn". The
     *        case of the ending of the file does not matter. If the list is empty, all files are shown.
     *
     * @return The entries. If the folder does not exist or cannot be read, the entries are empty and the problem says
     *         why. An entry that cannot be read alone is left out.
     */
    [[nodiscard]] FolderListing list_folder(const std::filesystem::path& t_folder,
                                            const std::vector<std::string>& t_endings);

    //-------------------------------------------------
    // Places
    //-------------------------------------------------

    /**
     * @brief Gives the folder above a folder.
     *
     * @param t_folder The folder. A slash at the end is ignored.
     *
     * @return The parent folder. The root folder (and an empty path) is its own parent.
     */
    [[nodiscard]] std::filesystem::path parent_folder(const std::filesystem::path& t_folder);

    /**
     * @brief Chooses the folder in which the file dialog starts.
     *
     * @param t_lastFolder The folder in which the user chose a file the last time. It can be empty or gone.
     * @param t_home The home folder of the user.
     *
     * @return The last folder if it is a folder that exists, else the home folder if that exists, else the root.
     */
    [[nodiscard]] std::filesystem::path start_folder(const std::string& t_lastFolder,
                                                     const std::filesystem::path& t_home);

    /**
     * @brief Gives the home folder of the user.
     *
     * @return The folder in the environment variable HOME, or the root folder if there is none.
     */
    [[nodiscard]] std::filesystem::path home_folder();

    /**
     * @brief Gives a folder of the home folder, if it is there. For the shortcuts of the file dialog.
     *
     * @param t_home The home folder.
     * @param t_name The name of the folder, e.g. "Downloads".
     *
     * @return The path, or nothing if it does not exist or is not a folder.
     */
    [[nodiscard]] std::optional<std::filesystem::path> home_subfolder(const std::filesystem::path& t_home,
                                                                      const std::string& t_name);
}
