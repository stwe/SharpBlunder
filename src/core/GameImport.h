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

#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "core/GameSummary.h"

namespace sg::chess::core
{
    /**
     * @brief The games of a text that the user has brought: pasted or read from a file.
     */
    struct ImportedGames
    {
        std::vector<GameSummary> games; ///< The games that the program can show
        int skipped{ 0 };               ///< Variants and games that cannot be used
    };

    /**
     * @brief Reads games from a PGN text (one or more games) or from a month of the chess.com API (JSON).
     *
     * @param t_text The text.
     * @param t_user The user name, to find out which side the user played. Upper and lower case do not matter.
     *
     * @return The games. Empty if the text has none.
     */
    [[nodiscard]] ImportedGames parse_import(const std::string& t_text, const std::string& t_user);

    /**
     * @brief Keeps an imported text in the folder "imported" of a user. The same text is kept only once.
     *
     * @param t_userDir The folder of the user in the cache.
     * @param t_text The text.
     *
     * @return False if it cannot be written.
     */
    [[nodiscard]] bool store_import(const std::filesystem::path& t_userDir, const std::string& t_text);

    /**
     * @brief Reads all texts that were kept with store_import().
     *
     * @param t_userDir The folder of the user in the cache.
     * @param t_user The user name.
     *
     * @return The games of all texts. A game can occur more than once.
     */
    [[nodiscard]] std::vector<GameSummary> load_imports(const std::filesystem::path& t_userDir,
                                                        const std::string& t_user);

    /**
     * @brief Reads a file as text.
     *
     * @param t_path The file.
     *
     * @return The content, or std::nullopt if it cannot be read or is larger than 32 MB.
     */
    [[nodiscard]] std::optional<std::string> read_import_file(const std::filesystem::path& t_path);
} // namespace sg::chess::core
