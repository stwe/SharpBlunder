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
#include <optional>
#include <string>
#include <vector>
#include "core/Piece.h"
#include "core/Score.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // Judgement
    //-------------------------------------------------

    /**
     * @brief How much a move has cost the player who made it.
     *
     * The values are ordered: a bigger value is a worse move.
     */
    enum class Judgement : std::uint8_t
    {
        NORMAL, ///< No or a very small loss
        INACCURACY, ///< A small loss: "?!"
        MISTAKE, ///< A big loss: "?"
        BLUNDER ///< A very big loss: "??"
    };

    /**
     * @brief Tells how bad a loss of winning chances is.
     *
     * The limits are 5, 10 and 15 percentage points of the chance to win. They are the same as the limits that
     * lichess.org uses on its scale from -1 to +1 (0.1, 0.2 and 0.3), which is twice as wide. Because they are
     * taken from the winning chances and not from centipawns, the same loss in centipawns counts for more in an
     * equal position than in a position that is decided anyway.
     *
     * @param t_loss The part of the winning chances that was lost, from 0.0 to 1.0.
     *
     * @return The judgement.
     */
    [[nodiscard]] Judgement judge_loss(double t_loss) noexcept;

    /**
     * @brief Gives the symbol of a judgement as it is written in chess notation.
     *
     * @param t_judgement The judgement.
     *
     * @return "?!", "?" or "??". An empty text for a normal move.
     */
    [[nodiscard]] const char* judgement_symbol(Judgement t_judgement) noexcept;

    /**
     * @brief Gives the number of the numeric annotation glyph (NAG) of a judgement, as PGN has them.
     *
     * @param t_judgement The judgement.
     *
     * @return 6 for "?!", 2 for "?" and 4 for "??". 0 for a normal move.
     */
    [[nodiscard]] int judgement_nag(Judgement t_judgement) noexcept;

    /**
     * @brief Names a judgement in the language of the user.
     *
     * @param t_judgement The judgement.
     *
     * @return "Inaccuracy", "Mistake" or "Blunder". An empty text for a normal move.
     */
    [[nodiscard]] std::string describe_judgement(Judgement t_judgement);

    //-------------------------------------------------
    // Scores
    //-------------------------------------------------

    /**
     * @brief Makes the score of a position in which the game has been decided: the side to move is checkmated.
     *
     * The engine gives no line for such a position, so the caller has to say what it is worth.
     *
     * @param t_winner The side that has given the checkmate.
     *
     * @return A mate score from the point of view of White.
     */
    [[nodiscard]] Score checkmate_score(Color t_winner) noexcept;

    //-------------------------------------------------
    // Assessment of a game
    //-------------------------------------------------

    /**
     * @brief What one move of a game has cost.
     */
    struct MoveAssessment
    {
        int ply{ 0 }; ///< The number of the half-move: 1 is the first move of the game
        Color mover{ Color::WHITE }; ///< The side that made the move
        double loss{ 0.0 }; ///< The winning chances lost, from 0.0 to 1.0. Never negative
        int lossCentipawns{ 0 }; ///< The loss in centipawns, kept within a limit so that a mate does not distort it
        Judgement judgement{ Judgement::NORMAL }; ///< How bad the loss is
    };

    /**
     * @brief The numbers of one side in a game.
     */
    struct SideAssessment
    {
        int moves{ 0 }; ///< The number of moves that the side made
        int inaccuracies{ 0 }; ///< How many of them were inaccuracies
        int mistakes{ 0 }; ///< ... mistakes
        int blunders{ 0 }; ///< ... blunders
        double averageCentipawnLoss{ 0.0 }; ///< The mean loss per move in centipawns. 0 if there are no moves

        /**
         * @brief How close the side played to the engine, from 0 to 100. Empty if there are no moves.
         *
         * Each move gets a value from the winning chances that it lost, with the formula that lichess.org publishes.
         * The value of the game is the mean of the arithmetic and the harmonic mean of the moves, so that a few bad
         * moves count. That is simpler than what lichess.org and chess.com do: their numbers differ.
         */
        std::optional<double> accuracy;
    };

    /**
     * @brief The result of assessing a whole game.
     */
    struct GameAssessment
    {
        std::vector<MoveAssessment> moves; ///< One entry for every half-move, in order. moves[0] is half-move 1
        SideAssessment white; ///< The numbers of White
        SideAssessment black; ///< The numbers of Black

        /**
         * @brief Gives the numbers of one side.
         *
         * @param t_color The side.
         *
         * @return The numbers.
         */
        [[nodiscard]] const SideAssessment& Side(Color t_color) const noexcept
        {
            return t_color == Color::WHITE ? white : black;
        }

        /**
         * @brief Finds the assessment of a half-move.
         *
         * @param t_ply The number of the half-move, 1 is the first.
         *
         * @return The assessment, or nullptr if the game has no such half-move.
         */
        [[nodiscard]] const MoveAssessment* At(int t_ply) const noexcept
        {
            return t_ply >= 1 && static_cast<std::size_t>(t_ply) <= moves.size()
                       ? &moves[static_cast<std::size_t>(t_ply) - 1]
                       : nullptr;
        }
    };

    /**
     * @brief Assesses the moves of a game from the scores of its positions.
     *
     * The score of a position says how good it is when both sides play their best. The loss of a move is the
     * difference between the score before and the score after it, from the point of view of the side that moved.
     * A move that is as good as the best one loses nothing. A loss is never negative: a move cannot make the
     * position better than it was with the best play.
     *
     * @param t_scores The scores of the positions, from the point of view of White: t_scores[0] is the position
     *        before the first move, t_scores[n] the position after half-move n. A position in which the game has
     *        ended needs a score from the caller (see checkmate_score(), or 0 centipawns for a draw).
     * @param t_sideToMoveAtStart The side that makes the first move. White, unless the game starts from a position.
     *
     * @return The assessment. Without at least two scores there are no moves in it.
     */
    [[nodiscard]] GameAssessment assess_game(const std::vector<Score>& t_scores, Color t_sideToMoveAtStart);

    /**
     * @brief Finds the next or the previous move that is at least as bad as a judgement.
     *
     * @param t_game The assessment.
     * @param t_fromPly The half-move to start at. This move itself is not looked at.
     * @param t_forward True: look for a later move. False: look for an earlier one.
     * @param t_atLeast How bad the move has to be.
     * @param t_side If it has a value, only moves of this side count.
     *
     * @return The number of the half-move, or std::nullopt if there is none.
     */
    [[nodiscard]] std::optional<int> find_error(const GameAssessment& t_game, int t_fromPly, bool t_forward,
                                                Judgement t_atLeast, std::optional<Color> t_side = std::nullopt);
} // namespace sg::chess::core
