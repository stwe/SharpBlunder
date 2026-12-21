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
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "core/Pgn.h"
#include "core/Piece.h"
#include "core/Repertoire.h"
#include "core/RulesProvider.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // Reading
    //-------------------------------------------------

    /**
     * @brief Cuts a PGN text into its games.
     *
     * A game begins with a tag line (a line that starts with "[") that follows the moves of the game before. A line
     * that starts with "[" inside a comment in braces does not begin a game.
     *
     * @param t_text The text. It may be the download of a whole study of lichess: every chapter is a game.
     *
     * @return The text of every game, in the order of the file. Empty if the text has no game.
     */
    [[nodiscard]] std::vector<std::string> split_pgn_games(std::string_view t_text);

    /**
     * @brief Why a chapter cannot be put in a repertoire.
     */
    enum class ChapterProblem : std::uint8_t
    {
        NONE, ///< Nothing is wrong
        UNREADABLE, ///< The text is not valid PGN or has an illegal move
        OTHER_START_POSITION, ///< The chapter does not start from the standard position (it has a FEN)
        OTHER_VARIANT, ///< The chapter is of a variant of chess (Crazyhouse, Chess960, ...)
        OTHER_COLOR ///< The chapter is for the other colour than the repertoire
    };

    /**
     * @brief One chapter of a study: one game of the PGN file.
     */
    struct StudyChapter
    {
        std::size_t index{ 0 }; ///< The place in the file, counted from 0
        std::string name; ///< The tag ChapterName, or Event, or "Chapter <n>"
        std::string studyName; ///< The name of the whole study (tag StudyName). Empty if the chapter has none
        std::optional<Color> orientation; ///< The side at the bottom of the board (tag Orientation), if it is given
        std::optional<PgnGame> game; ///< The moves. Empty if the chapter cannot be read (see problem)
        ChapterProblem problem{ ChapterProblem::NONE }; ///< Why the chapter cannot be used. NONE if it can
        std::string detail; ///< For UNREADABLE: what the PGN reader says (English)
    };

    /**
     * @brief Reads the chapters of a study.
     *
     * Every game of the text is checked: a chapter that is of a variant, starts from another position or cannot be
     * read gets a problem, but the others are read. The moves are played with the given rules, so they are checked.
     * Comments, arrows and circles of the study are not used.
     *
     * @param t_text The PGN text, see split_pgn_games().
     * @param t_rules The source of the rules. It must outlive the chapters.
     *
     * @return The chapters.
     */
    [[nodiscard]] std::vector<StudyChapter> read_study(std::string_view t_text, RulesProvider& t_rules);

    /**
     * @brief Finds the colour of a study: the orientation of the first chapter that can be used and has one.
     *
     * @param t_chapters The chapters, see read_study().
     *
     * @return The colour, or std::nullopt if no chapter says it. The user has to say then.
     */
    [[nodiscard]] std::optional<Color> study_color(const std::vector<StudyChapter>& t_chapters);

    /**
     * @brief Finds the name of a study: the tag StudyName of the first chapter that has one. Chapters that cannot be
     *        used count too, because every chapter of a lichess study carries the name.
     *
     * @param t_chapters The chapters, see read_study().
     *
     * @return The name, or an empty text if no chapter has one.
     */
    [[nodiscard]] std::string study_name(const std::vector<StudyChapter>& t_chapters);

    //-------------------------------------------------
    // Importing
    //-------------------------------------------------

    /**
     * @brief A chapter that was not imported although the user wanted it.
     */
    struct SkippedChapter
    {
        std::size_t index{ 0 }; ///< The place in the file, counted from 0
        std::string name; ///< The name of the chapter
        ChapterProblem problem{ ChapterProblem::NONE }; ///< Why
        std::string detail; ///< For UNREADABLE: what the PGN reader says (English)
    };

    /**
     * @brief What an import did.
     */
    struct StudyImportReport
    {
        std::size_t chaptersImported{ 0 }; ///< The chapters whose moves were put in the repertoire
        std::size_t usersMoves{ 0 }; ///< New moves of the user
        std::size_t replies{ 0 }; ///< New moves of the opponent
        std::size_t alreadyThere{ 0 }; ///< Moves that the repertoire had already
        std::size_t alternativesSkipped{ 0 }; ///< Other moves of the user in a position that has a move already
        std::vector<SkippedChapter> skipped; ///< The chapters that were not imported
    };

    /**
     * @brief What the user chose for an import.
     */
    struct StudyImportOptions
    {
        std::vector<std::size_t> chapters; ///< The chapters to import, by their index. Empty: all of them
        std::int64_t now{ 0 }; ///< The time of the import, in seconds since 1970
    };

    /**
     * @brief Puts the moves of chapters in a repertoire.
     *
     * The user has one move in a position. If a chapter has several moves of the user there, the first one counts
     * (the main line before the variations) and the others are skipped, with the lines that follow them. If the
     * repertoire has another move of the user in that position already, the move of the repertoire stays and the
     * move of the chapter is skipped. The moves of the opponent are all taken, the variations as well. The name of
     * the chapter is kept with every move.
     *
     * A chapter that is for the other colour or has a problem is skipped and reported.
     *
     * @param t_repertoire The repertoire that gets the moves.
     * @param t_chapters The chapters, see read_study().
     * @param t_options What to import.
     *
     * @return What was done.
     */
    StudyImportReport import_chapters(Repertoire& t_repertoire, const std::vector<StudyChapter>& t_chapters,
                                      const StudyImportOptions& t_options);
}
