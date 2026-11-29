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
#include "core/Score.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // PositionEval
    //-------------------------------------------------

    /**
     * @brief What the engine says about one position.
     */
    struct PositionEval
    {
        Score score; ///< How good the position is, from the point of view of White
        std::string best; ///< The best move in UCI notation, e.g. "e2e4". Empty if there is none (game over)
        int depth{ 0 }; ///< The depth that the engine reached. 0 if the score was not made by the engine

        /**
         * @brief Compares two evaluations.
         *
         * @return True if everything is the same.
         */
        [[nodiscard]] bool operator==(const PositionEval&) const = default;
    };

    //-------------------------------------------------
    // GameAnalysis
    //-------------------------------------------------

    /**
     * @brief The engine's view of every position of a game, ready to be saved.
     *
     * The file is self-contained: it has the start position and the moves, so that it can be checked that it
     * belongs to the game that is shown. The scores are the input of assess_game().
     */
    struct GameAnalysis
    {
        /**
         * @brief The version of the file format. A file with another version is not read.
         */
        static constexpr int FORMAT_VERSION{ 1 };

        std::string source; ///< Where the game comes from, e.g. "chess.com". Empty for a game without a source
        std::string id; ///< The id of the game at the source. Empty for a game without a source
        std::string engine; ///< The name of the engine, e.g. "Stockfish 16"
        int depth{ 0 }; ///< The depth that was asked for
        std::string startFen; ///< The position before the first move
        std::vector<std::string> moves; ///< The moves of the main line in UCI notation
        std::vector<PositionEval> positions; ///< One entry for each position: positions[0] is the start position
        std::int64_t createdAt{ 0 }; ///< When the analysis was made, in seconds since 1970 (UTC)

        /**
         * @brief Compares two analyses.
         *
         * @return True if everything is the same.
         */
        [[nodiscard]] bool operator==(const GameAnalysis&) const = default;

        /**
         * @brief Tells whether every position has an evaluation.
         *
         * @return True if there is one more evaluation than moves.
         */
        [[nodiscard]] bool IsComplete() const noexcept
        {
            return positions.size() == moves.size() + 1;
        }

        /**
         * @brief Gives the scores of the positions, for assess_game().
         *
         * @return The scores in the order of the positions.
         */
        [[nodiscard]] std::vector<Score> Scores() const;
    };

    //-------------------------------------------------
    // Text
    //-------------------------------------------------

    /**
     * @brief Writes an analysis as JSON text.
     *
     * @param t_analysis The analysis.
     *
     * @return The text, indented so that people can read it.
     */
    [[nodiscard]] std::string analysis_to_json(const GameAnalysis& t_analysis);

    /**
     * @brief Reads an analysis from JSON text, and checks it.
     *
     * Nothing is taken on trust: the version, the types, the start position, every move, and the number of
     * evaluations are checked. The program works with a file from outside, which may be damaged or edited.
     *
     * @param t_text The JSON text.
     *
     * @return The analysis, or std::nullopt if the text is not a good analysis. This function does not throw.
     */
    [[nodiscard]] std::optional<GameAnalysis> analysis_from_json(const std::string& t_text);

    /**
     * @brief Tells whether a saved analysis can be used for a game.
     *
     * @param t_analysis The saved analysis.
     * @param t_startFen The start position of the game.
     * @param t_moves The moves of the main line in UCI notation.
     * @param t_minDepth The depth that is wanted at least. A deeper analysis is fine.
     *
     * @return True if the analysis is complete, is for the same start position and the same moves, and is deep enough.
     */
    [[nodiscard]] bool analysis_matches(const GameAnalysis& t_analysis, const std::string& t_startFen,
                                        const std::vector<std::string>& t_moves, int t_minDepth);

    //-------------------------------------------------
    // Files
    //-------------------------------------------------

    /**
     * @brief Makes the path of the file for the analysis of a game: <t_directory>/<source>/<id>.json.
     *
     * The source and the id come from a web server, and they are used as a file name. So only letters, digits, "-"
     * and "_" are allowed in the id (the source may have "." too), and nothing that leads out of the folder.
     *
     * @param t_directory The folder for all analyses.
     * @param t_source The source, e.g. "chess.com".
     * @param t_id The id of the game.
     *
     * @return The path, or an empty path if the source or the id cannot be used.
     */
    [[nodiscard]] std::filesystem::path analysis_path(const std::filesystem::path& t_directory,
                                                      const std::string& t_source, const std::string& t_id);

    /**
     * @brief Reads an analysis from a file.
     *
     * @param t_path The file.
     *
     * @return The analysis, or std::nullopt if there is no such file or it is not a good analysis.
     */
    [[nodiscard]] std::optional<GameAnalysis> load_analysis(const std::filesystem::path& t_path);

    /**
     * @brief Writes an analysis to a file. A crash does not leave half a file.
     *
     * @param t_path The file. Its folders are made.
     * @param t_analysis The analysis.
     *
     * @return The text of the error, or std::nullopt if it worked.
     */
    [[nodiscard]] std::optional<std::string> save_analysis(const std::filesystem::path& t_path,
                                                           const GameAnalysis& t_analysis);
} // namespace sg::chess::core
