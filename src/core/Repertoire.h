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
#include <unordered_map>
#include <vector>
#include "core/Piece.h"
#include "core/Position.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // Position key
    //-------------------------------------------------

    /**
     * @brief Writes the key of a position: the first three fields of its FEN (pieces, side to move, castling rights).
     *
     * The key is what makes two positions "the same" in a repertoire, so a position that is reached by another order
     * of moves (a transposition) is one position. The en passant square and the move counters are left out for the
     * same reason as in the OpeningBook: they do not change what a position is, and different programs write them
     * differently.
     *
     * @param t_position The position.
     *
     * @return The key, e.g. "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq".
     */
    [[nodiscard]] std::string position_key(const Position& t_position);

    /**
     * @brief Writes the key of the standard start position, where every repertoire starts.
     *
     * @return The key.
     */
    [[nodiscard]] std::string start_position_key();

    /**
     * @brief Finds out which side is to move in a position key.
     *
     * @param t_key A key as written by position_key().
     *
     * @return The side, or std::nullopt if the text is not a key.
     */
    [[nodiscard]] std::optional<Color> key_side_to_move(const std::string& t_key);

    //-------------------------------------------------
    // RepertoireSource / RepertoireMove / Card
    //-------------------------------------------------

    /**
     * @brief Where the moves of a repertoire come from.
     */
    enum class RepertoireSource : std::uint8_t
    {
        MANUAL, ///< The user played the moves on the board
        STUDY ///< The moves were imported from a PGN file, e.g. a study of lichess
    };

    /**
     * @brief Writes the code of a source for the file: "manual" or "study".
     *
     * @param t_source The source.
     *
     * @return The code.
     */
    [[nodiscard]] const char* repertoire_source_code(RepertoireSource t_source) noexcept;

    /**
     * @brief Reads the code of a source.
     *
     * @param t_code A code as written by repertoire_source_code().
     *
     * @return The source, or std::nullopt for any other text.
     */
    [[nodiscard]] std::optional<RepertoireSource> repertoire_source_from_code(const std::string& t_code) noexcept;

    /**
     * @brief One move of a repertoire: an edge from one position to the next.
     *
     * Whether it is a move of the user or a reply of the opponent follows from the position: it is the user's move
     * if the side to move in `from` is the colour of the repertoire.
     *
     * A move is never removed from the list, it is marked as deleted. So a later comparison of two copies of the same
     * repertoire (on two devices) can tell "deleted here" from "never there".
     */
    struct RepertoireMove
    {
        std::string id; ///< The id of this move (a UUID), it never changes
        std::string from; ///< The key of the position before the move
        std::string to; ///< The key of the position after the move
        std::string uci; ///< The move in UCI notation, e.g. "g1f3"
        std::string san; ///< The move in SAN, e.g. "Nf3". For display
        std::vector<std::size_t> chapters; ///< The chapters of a study that contain the move, as places in Chapters()
        std::int64_t updatedAt{ 0 }; ///< When the move was last changed, in seconds since 1970 (UTC)
        bool deleted{ false }; ///< True if the move was removed
        std::string extra; ///< Entries of the file that this version does not know, as JSON text. Kept, not used
    };

    /**
     * @brief A card to learn: the position and the move that the user has to find in it.
     *
     * A card has no id of its own. It is the position of a repertoire together with the move of the user in it (the
     * move belongs to the card, so a changed move is a new card).
     */
    struct Card
    {
        std::string positionKey; ///< The key of the position in which the user is to move
        std::string uci; ///< The move that is asked for
        std::string moveId; ///< The id of that move in the repertoire
    };

    //-------------------------------------------------
    // Repertoire
    //-------------------------------------------------

    /**
     * @brief A repertoire: the moves that the user wants to know, for one colour.
     *
     * The moves form a graph of positions. Every position has at most one move of the user (that is the card to
     * learn there) and any number of replies of the opponent. Because positions are identified by their key, a
     * position that two lines lead to is stored once, with its moves.
     *
     * Every change takes the current time as a parameter (seconds since 1970). The class does not look at the clock,
     * so it can be tested.
     */
    class Repertoire
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief The data of a move that is to be added, see AddMove().
         */
        struct NewMove
        {
            std::string from; ///< The key of the position before the move
            std::string to; ///< The key of the position after the move
            std::string uci; ///< The move in UCI notation
            std::string san; ///< The move in SAN
            std::string chapter; ///< The chapter of a study that has the move. Empty if there is none
        };

        /**
         * @brief What AddMove() did.
         */
        enum class AddStatus : std::uint8_t
        {
            ADDED, ///< A new move was added
            REVIVED, ///< The move had been deleted and is back (with its old id)
            EXISTS, ///< The move was already there
            CONFLICT, ///< The position has another move of the user, and nothing was changed
            REPLACED ///< The other move of the user was deleted and the new move added
        };

        /**
         * @brief The result of AddMove().
         */
        struct AddResult
        {
            AddStatus status{ AddStatus::ADDED }; ///< What happened
            std::string moveId; ///< The move: the new one, the one that was there, or (CONFLICT) the one in the way
            std::string replacedId; ///< For REPLACED: the id of the move that was deleted
        };

        /**
         * @brief What Restore() had to repair.
         */
        struct RestoreReport
        {
            std::size_t duplicates{ 0 }; ///< Moves with an id that was there already (dropped)
            std::size_t conflicts{ 0 }; ///< Moves that were deleted because a newer move says the same or the opposite
        };

        //-------------------------------------------------
        // Creation
        //-------------------------------------------------

        /**
         * @brief Makes a new, empty repertoire.
         *
         * @param t_id The id of the repertoire, see is_valid_id(). It is used as file name.
         * @param t_name The name that the user sees.
         * @param t_color The colour of the user. The board is turned for Black.
         * @param t_source Where the moves come from.
         * @param t_now The time of creation, in seconds since 1970.
         */
        Repertoire(std::string t_id, std::string t_name, Color t_color, RepertoireSource t_source,
                   std::int64_t t_now);

        /**
         * @brief Makes a repertoire from stored data, and repairs what two devices may have made inconsistent.
         *
         * Two things can be wrong after the files of two devices were put together: two moves with the same id,
         * and a position with two live moves of the user (or two live copies of the same move). The first of two
         * moves with the same id is kept. Of two competing live moves the newer one (by updatedAt) is kept and the
         * other one is marked as deleted. If both are equally new, the one that comes later in the list wins.
         *
         * @param t_id The id.
         * @param t_name The name.
         * @param t_color The colour of the user.
         * @param t_source Where the moves come from.
         * @param t_createdAt When the repertoire was made.
         * @param t_updatedAt When it was last changed.
         * @param t_extra Entries of the file that this version does not know, as JSON text.
         * @param t_chapters The names of the chapters, see Chapters().
         * @param t_moves All moves, the deleted ones included. A chapter number that is not in t_chapters, and a
         *        number that is there twice, is removed from the move.
         * @param t_report What had to be repaired. It can be null.
         *
         * @return The repertoire.
         */
        [[nodiscard]] static Repertoire Restore(std::string t_id, std::string t_name, Color t_color,
                                                RepertoireSource t_source, std::int64_t t_createdAt,
                                                std::int64_t t_updatedAt, std::string t_extra,
                                                std::vector<std::string> t_chapters,
                                                std::vector<RepertoireMove> t_moves,
                                                RestoreReport* t_report = nullptr);

        //-------------------------------------------------
        // Access
        //-------------------------------------------------

        /**
         * @brief Returns the id.
         *
         * @return The id.
         */
        [[nodiscard]] const std::string& Id() const noexcept { return m_id; }

        /**
         * @brief Returns the name.
         *
         * @return The name.
         */
        [[nodiscard]] const std::string& Name() const noexcept { return m_name; }

        /**
         * @brief Returns the colour of the user.
         *
         * @return The colour.
         */
        [[nodiscard]] Color GetColor() const noexcept { return m_color; }

        /**
         * @brief Returns where the moves come from.
         *
         * @return The source.
         */
        [[nodiscard]] RepertoireSource Source() const noexcept { return m_source; }

        /**
         * @brief Returns when the repertoire was made.
         *
         * @return Seconds since 1970.
         */
        [[nodiscard]] std::int64_t CreatedAt() const noexcept { return m_createdAt; }

        /**
         * @brief Returns when the repertoire was last changed.
         *
         * @return Seconds since 1970.
         */
        [[nodiscard]] std::int64_t UpdatedAt() const noexcept { return m_updatedAt; }

        /**
         * @brief Returns the entries of the file that this version does not know.
         *
         * @return JSON text, empty if there are none.
         */
        [[nodiscard]] const std::string& Extra() const noexcept { return m_extra; }

        /**
         * @brief Returns the names of the chapters of the studies that the moves come from.
         *
         * The list only grows: a chapter keeps its place, so a move can name its chapters by number. Names are
         * kept once, however many moves belong to the chapter.
         *
         * @return The names.
         */
        [[nodiscard]] const std::vector<std::string>& Chapters() const noexcept { return m_chapters; }

        /**
         * @brief Gives the names of the chapters that contain a move.
         *
         * @param t_move A move of this repertoire.
         *
         * @return The names, in the order of the move. A number that is not in Chapters() is left out.
         */
        [[nodiscard]] std::vector<std::string> ChapterNames(const RepertoireMove& t_move) const;

        /**
         * @brief Returns all moves in the order in which they were added, the deleted ones included.
         *
         * @return The moves.
         */
        [[nodiscard]] const std::vector<RepertoireMove>& Moves() const noexcept { return m_moves; }

        /**
         * @brief Counts the moves that are not deleted.
         *
         * @return The number of moves.
         */
        [[nodiscard]] std::size_t LiveMoveCount() const noexcept;

        //-------------------------------------------------
        // Query
        //-------------------------------------------------

        /**
         * @brief Tells whether the user is to move in a position.
         *
         * @param t_key The key of the position.
         *
         * @return True if the side to move is the colour of the repertoire.
         */
        [[nodiscard]] bool IsUsersTurn(const std::string& t_key) const;

        /**
         * @brief Finds a move by its id.
         *
         * @param t_id The id.
         *
         * @return The move (deleted ones included), or nullptr. The pointer is valid until the next change.
         */
        [[nodiscard]] const RepertoireMove* Find(const std::string& t_id) const;

        /**
         * @brief Finds the moves that are not deleted and start in a position.
         *
         * @param t_key The key of the position.
         *
         * @return The moves in the order in which they were added. The pointers are valid until the next change.
         */
        [[nodiscard]] std::vector<const RepertoireMove*> MovesFrom(const std::string& t_key) const;

        /**
         * @brief Finds the move of the user in a position.
         *
         * @param t_key The key of the position.
         *
         * @return The move, or nullptr if the user is not to move there or has no move there. The pointer is valid
         *         until the next change.
         */
        [[nodiscard]] const RepertoireMove* UsersMoveFrom(const std::string& t_key) const;

        /**
         * @brief Lists the cards: all moves of the user that can be reached from the start position.
         *
         * The order is that of a breadth-first search, so the moves near the start come first. A move that is cut off
         * from the start (its position cannot be reached by moves that are not deleted) is not a card.
         *
         * @return The cards.
         */
        [[nodiscard]] std::vector<Card> Cards() const;

        /**
         * @brief Finds the shortest way from the start position to a position.
         *
         * @param t_key The key of the position.
         *
         * @return The moves in order (empty for the start position), or std::nullopt if the position cannot be
         *         reached. If there are several shortest ways, the one that a breadth-first search finds first is
         *         taken: the moves of every position are looked at in the order in which they were added.
         */
        [[nodiscard]] std::optional<std::vector<RepertoireMove>> PathTo(const std::string& t_key) const;

        //-------------------------------------------------
        // Changes
        //-------------------------------------------------

        /**
         * @brief Changes the name.
         *
         * @param t_name The new name.
         * @param t_now The time of the change.
         */
        void Rename(std::string t_name, std::int64_t t_now);

        /**
         * @brief Adds a move.
         *
         * If the move is a move of the user and the position has another move of the user, nothing happens unless
         * t_replace is set: then the other move is deleted and the new one added.
         * If the same move was deleted before, it is revived with its old id. If it is there already, only the chapter
         * is added to it (if there is a new one).
         *
         * @param t_move The move. The keys, the UCI notation and the SAN must be filled in.
         * @param t_replace Whether the move of the user that is in the way may be replaced.
         * @param t_now The time of the change.
         *
         * @return What happened and which move it concerns.
         */
        AddResult AddMove(const NewMove& t_move, bool t_replace, std::int64_t t_now);

        /**
         * @brief Deletes one move. The moves after it stay, but may not be reachable any more.
         *
         * @param t_id The id of the move.
         * @param t_now The time of the change.
         *
         * @return True if a move was deleted, false if there is no such move or it was deleted already.
         */
        bool RemoveMove(const std::string& t_id, std::int64_t t_now);

        /**
         * @brief Deletes a move and everything that can no longer be reached without it.
         *
         * A position that another line leads to stays, with all its moves.
         *
         * @param t_id The id of the move.
         * @param t_now The time of the change.
         *
         * @return The number of moves that were deleted, the move itself included. 0 if there is no such move.
         */
        std::size_t RemoveMoveAndFollowing(const std::string& t_id, std::int64_t t_now);

        /**
         * @brief Deletes all moves that cannot be reached from the start position.
         *
         * @param t_now The time of the change.
         *
         * @return The number of moves that were deleted.
         */
        std::size_t PruneUnreachable(std::int64_t t_now);

    private:
        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Gives the place of a chapter in Chapters(). A chapter that is not there yet is added at the end.
         *
         * @param t_name The name of the chapter.
         *
         * @return The place.
         */
        [[nodiscard]] std::size_t ChapterIndex(const std::string& t_name);

        /**
         * @brief Enters a move of the list in the two indexes (by id and by position).
         *
         * @param t_position The place of the move in m_moves.
         */
        void Index(std::size_t t_position);

        /**
         * @brief Finds the positions that can be reached from the start position by moves that are not deleted.
         *
         * @return The keys in the order of a breadth-first search, the start position first.
         */
        [[nodiscard]] std::vector<std::string> ReachableKeys() const;

        /**
         * @brief Finds the place of a move in m_moves.
         *
         * @param t_id The id of the move.
         *
         * @return The place, or std::nullopt if there is no such move.
         */
        [[nodiscard]] std::optional<std::size_t> FindIndex(const std::string& t_id) const;

        /**
         * @brief Finds a move by its position and its UCI notation.
         *
         * @param t_from The key of the position.
         * @param t_uci The move.
         *
         * @return The place of the move that is not deleted. If there is none, the place of the last deleted one.
         *         std::nullopt if the move was never there.
         */
        [[nodiscard]] std::optional<std::size_t> FindByUci(const std::string& t_from, const std::string& t_uci) const;

        /**
         * @brief Finds the move of the user in a position, if it is not deleted.
         *
         * @param t_key The key of the position.
         *
         * @return The place of the move, or std::nullopt if the user is not to move there or has no move there.
         */
        [[nodiscard]] std::optional<std::size_t> LiveUsersMoveIndex(const std::string& t_key) const;

        /**
         * @brief Marks the repertoire as changed. The time never goes back.
         *
         * @param t_now The time of the change.
         */
        void Touch(std::int64_t t_now) noexcept;

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        std::string m_id; ///< The id (used as file name)
        std::string m_name; ///< The name
        Color m_color{ Color::WHITE }; ///< The colour of the user
        RepertoireSource m_source{ RepertoireSource::MANUAL }; ///< Where the moves come from
        std::int64_t m_createdAt{ 0 }; ///< When it was made
        std::int64_t m_updatedAt{ 0 }; ///< When it was last changed
        std::string m_extra; ///< The entries of the file that this version does not know, as JSON text
        std::vector<std::string> m_chapters; ///< The names of the chapters. Only grows
        std::vector<RepertoireMove> m_moves; ///< All moves, in the order in which they were added

        std::unordered_map<std::string, std::size_t> m_byId; ///< The index of a move in m_moves, by its id
        std::unordered_map<std::string, std::vector<std::size_t>> m_byFrom; ///< The moves (deleted too) by position
    };
}
