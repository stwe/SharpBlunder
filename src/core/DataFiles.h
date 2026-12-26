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
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace sg::chess::core
{
    //-------------------------------------------------
    // DataKind
    //-------------------------------------------------

    /**
     * @brief The kinds of files that the program keeps in its data folder and that the user may delete.
     *
     * The settings are not one of them: the settings page resets them in memory and writes the file anew.
     * The log file is not one either.
     */
    enum class DataKind : std::uint8_t
    {
        CHESSCOM_CACHE, ///< The answers of chess.com: "chesscom/<user>/archives.json", "2026-11.json", ...
        ANALYSES, ///< The analyses of games: "analysis/<source>/<id>.json"
        GAMES, ///< The PGN files of the analysis board (saved or opened): "games/*.pgn". They exist only here
        REPERTOIRES, ///< The opening repertoires: "repertoire/repertoires/<id>.json". They exist only here
        REVIEWS ///< The learning history: "repertoire/reviews/<device>.jsonl". It exists only here
    };

    /**
     * @brief All kinds, in the order in which the settings page shows them.
     */
    inline constexpr std::array<DataKind, 5> ALL_DATA_KINDS{ DataKind::CHESSCOM_CACHE, DataKind::ANALYSES,
                                                             DataKind::GAMES,
                                                             DataKind::REPERTOIRES, DataKind::REVIEWS };

    //-------------------------------------------------
    // Files
    //-------------------------------------------------

    /**
     * @brief Finds the files of one kind.
     *
     * Only files that the program makes are found: a file with another name, a file in another folder and a folder
     * are left alone, and so are links (they are not followed). A folder that is not there gives an empty list.
     *
     * @param t_dataDir The data folder, see data_dir().
     * @param t_kind The kind.
     *
     * @return The paths of the files, sorted.
     */
    [[nodiscard]] std::vector<std::filesystem::path> data_files(const std::filesystem::path& t_dataDir,
                                                                DataKind t_kind);

    /**
     * @brief How much room the files of one kind use.
     */
    struct DataUsage
    {
        std::size_t files{ 0 }; ///< The number of files
        std::uintmax_t bytes{ 0 }; ///< Their size together
    };

    /**
     * @brief Counts the files of one kind and adds up their sizes.
     *
     * @param t_dataDir The data folder.
     * @param t_kind The kind.
     *
     * @return The number and the size. A file whose size cannot be read counts with 0 bytes.
     */
    [[nodiscard]] DataUsage data_usage(const std::filesystem::path& t_dataDir, DataKind t_kind);

    /**
     * @brief What clear_data() did.
     */
    struct ClearResult
    {
        std::size_t removed{ 0 }; ///< Files that were deleted
        std::size_t failed{ 0 }; ///< Files that could not be deleted
    };

    /**
     * @brief Deletes the files of one kind. Folders that are empty afterwards, inside the folder of the kind, are
     *        removed. The folder of the kind itself ("chesscom", "analysis", "games") stays.
     *
     * @param t_dataDir The data folder.
     * @param t_kind The kind.
     *
     * @return How many files were deleted and how many could not be.
     */
    ClearResult clear_data(const std::filesystem::path& t_dataDir, DataKind t_kind);

    /**
     * @brief Deletes the files of all kinds (see ALL_DATA_KINDS), the PGN files of the analysis board included.
     *
     * The settings and the log file are not touched.
     *
     * @param t_dataDir The data folder.
     *
     * @return How many files were deleted and how many could not be, over all kinds.
     */
    ClearResult clear_all_data(const std::filesystem::path& t_dataDir);

    //-------------------------------------------------
    // Text
    //-------------------------------------------------

    /**
     * @brief Writes a size for people: "0 B", "512 B", "1.0 KB", "2.3 MB". The base is 1024.
     *
     * @param t_bytes The size.
     *
     * @return The text. The units are not translated.
     */
    [[nodiscard]] std::string format_bytes(std::uintmax_t t_bytes);
} // namespace sg::chess::core
