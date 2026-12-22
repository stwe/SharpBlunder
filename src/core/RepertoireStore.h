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

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include "core/Repertoire.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // Folders
    //-------------------------------------------------

    /**
     * @brief Finds the folder of the repertoires and of the learning protocol: "repertoire" in the data folder.
     *
     * The folder is meant to be synchronized between devices (for example with a Nextcloud client), so it holds
     * only files that two devices cannot overwrite each other's work in: one file for each repertoire, and one
     * protocol for each device.
     *
     * @param t_dataDir The data folder, see data_dir().
     *
     * @return The path. The folder is not made.
     */
    [[nodiscard]] std::filesystem::path repertoire_folder(const std::filesystem::path& t_dataDir);

    /**
     * @brief Finds the folder with the files of the repertoires: "repertoires" in the repertoire folder.
     *
     * @param t_folder The repertoire folder, see repertoire_folder().
     *
     * @return The path. The folder is not made.
     */
    [[nodiscard]] std::filesystem::path repertoire_files_folder(const std::filesystem::path& t_folder);

    /**
     * @brief Finds the folder with the learning protocols: "reviews" in the repertoire folder.
     *
     * @param t_folder The repertoire folder, see repertoire_folder().
     *
     * @return The path. The folder is not made.
     */
    [[nodiscard]] std::filesystem::path review_files_folder(const std::filesystem::path& t_folder);

    //-------------------------------------------------
    // Text
    //-------------------------------------------------

    /**
     * @brief The result of repertoire_from_json().
     */
    struct ParsedRepertoire
    {
        std::optional<Repertoire> repertoire; ///< The repertoire, or std::nullopt if the text cannot be used
        std::string problem; ///< What is wrong with the text, in English. Empty if the text is fine
        std::size_t skippedMoves{ 0 }; ///< The moves in the text that are not valid and were left out
        Repertoire::RestoreReport repaired; ///< What had to be repaired because of two devices (see Repertoire)
    };

    /**
     * @brief Writes a repertoire as JSON text (format version 2).
     *
     * The text is an object with "version", "id", "name", "color" ("white" or "black"), "source", "createdAt",
     * "updatedAt" (seconds since 1970), "chapters" (the names of the chapters, each once) and "moves": a list of
     * objects with "id", "from", "to" (position keys), "uci", "san", "chapters" (numbers: places in the list of
     * chapter names), "updatedAt" and "deleted". Each move is on a line of its own, so the file works
     * with tools that compare text. Entries that this version does not know, and that were in the file that was read,
     * are written again.
     *
     * @param t_repertoire The repertoire.
     *
     * @return The text, ending with a line break.
     */
    [[nodiscard]] std::string repertoire_to_json(const Repertoire& t_repertoire);

    /**
     * @brief Reads a repertoire from JSON text.
     *
     * A text that is not JSON, that is not a repertoire, that has no usable id or colour, whose list of chapters is
     * not a list of names, or that was made by another version of the program (an older one too) cannot be used.
     * A move that is not valid (a missing field, a position key or a move that is not written the way the program
     * writes it, an id that is not usable) is left out and counted. Entries that this version does not know are
     * kept.
     *
     * @param t_text The text.
     *
     * @return The repertoire, or the reason why there is none.
     */
    [[nodiscard]] ParsedRepertoire repertoire_from_json(const std::string& t_text);

    //-------------------------------------------------
    // Files
    //-------------------------------------------------

    /**
     * @brief Finds the file of a repertoire.
     *
     * @param t_folder The repertoire folder, see repertoire_folder().
     * @param t_id The id of the repertoire. It must be valid, see is_valid_id().
     *
     * @return The path "<folder>/repertoires/<id>.json".
     */
    [[nodiscard]] std::filesystem::path repertoire_file(const std::filesystem::path& t_folder,
                                                        const std::string& t_id);

    /**
     * @brief Saves a repertoire in its file. The file is replaced in one step, so a crash cannot leave half of it.
     *
     * @param t_folder The repertoire folder, see repertoire_folder().
     * @param t_repertoire The repertoire.
     *
     * @return The text of the error, or std::nullopt if the file was written.
     */
    [[nodiscard]] std::optional<std::string> save_repertoire(const std::filesystem::path& t_folder,
                                                             const Repertoire& t_repertoire);

    /**
     * @brief Reads one repertoire file.
     *
     * A file that cannot be used is not changed or renamed: it is the only copy of the work of the user.
     *
     * @param t_path The file.
     *
     * @return The repertoire, or the reason why there is none.
     */
    [[nodiscard]] ParsedRepertoire load_repertoire(const std::filesystem::path& t_path);

    /**
     * @brief The result of load_all_repertoires().
     */
    struct RepertoireList
    {
        std::vector<Repertoire> repertoires; ///< All repertoires that could be read, sorted by file name
        std::vector<std::string> problems; ///< What was wrong with files and moves, in English, one text for each
    };

    /**
     * @brief Reads all repertoire files.
     *
     * Only regular files with the ending ".json" in the folder of the repertoires are read, links are not followed.
     * A folder that is not there gives an empty list. If two files have the same id (a synchronization program makes
     * a copy of a file when two devices changed it), the repertoire that was changed last is used.
     *
     * @param t_folder The repertoire folder, see repertoire_folder().
     *
     * @return The repertoires and the problems.
     */
    [[nodiscard]] RepertoireList load_all_repertoires(const std::filesystem::path& t_folder);

    /**
     * @brief Deletes the file of a repertoire. The learning protocols stay: they are ignored without the repertoire.
     *
     * @param t_folder The repertoire folder, see repertoire_folder().
     * @param t_id The id of the repertoire.
     *
     * @return The text of the error, or std::nullopt if the file is gone (or was not there).
     */
    [[nodiscard]] std::optional<std::string> delete_repertoire(const std::filesystem::path& t_folder,
                                                               const std::string& t_id);
}
