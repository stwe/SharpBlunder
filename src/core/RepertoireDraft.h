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
#include <vector>
#include "core/Repertoire.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // RepertoireDraft
    //-------------------------------------------------

    /**
     * @brief The working copy of a repertoire: changes are made here and reach the file only when the user saves.
     *
     * Before every change the repertoire is remembered as a whole, so each change can be taken back, step by step,
     * down to the last saved state. Saving forgets the steps: a move that is in the file must not vanish without the
     * mark of a deleted move, or a later comparison with another device could not tell what happened.
     *
     * The class writes no file. The caller saves Get() and then calls MarkSaved().
     */
    class RepertoireDraft
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief A way on the board: the moves in UCI notation, from the start position.
         */
        using Line = std::vector<std::string>;

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Starts to work on a repertoire.
         *
         * @param t_repertoire The repertoire. The draft has its own copy.
         * @param t_isNew True if the repertoire has no file yet.
         */
        RepertoireDraft(Repertoire t_repertoire, bool t_isNew);

        //-------------------------------------------------
        // Access
        //-------------------------------------------------

        /**
         * @brief Returns the repertoire with all changes.
         *
         * @return The repertoire. References into it are valid until the next change.
         */
        [[nodiscard]] const Repertoire& Get() const noexcept { return m_repertoire; }

        /**
         * @brief Tells whether the repertoire has never been saved.
         *
         * @return True if there is no file yet.
         */
        [[nodiscard]] bool IsNew() const noexcept { return m_isNew; }

        /**
         * @brief Tells whether there are changes that would be lost. They are also what Undo() can take back.
         *
         * A new repertoire without any change has none, although it is not saved.
         *
         * @return True if there are changes since the last save.
         */
        [[nodiscard]] bool HasChanges() const noexcept { return !m_steps.empty(); }

        //-------------------------------------------------
        // Changes
        //-------------------------------------------------

        /**
         * @brief Adds a move, see Repertoire::AddMove().
         *
         * A conflict and a move that is there already change nothing and are no step.
         *
         * @param t_move The move.
         * @param t_replace Whether the move of the user that is in the way may be replaced.
         * @param t_now The time of the change.
         * @param t_line The way to the position before the move, given back by Undo().
         *
         * @return What happened and which move it concerns.
         */
        Repertoire::AddResult AddMove(const Repertoire::NewMove& t_move, bool t_replace, std::int64_t t_now,
                                      Line t_line);

        /**
         * @brief Deletes a move and what follows it, see Repertoire::RemoveMoveAndFollowing().
         *
         * @param t_id The id of the move.
         * @param t_now The time of the change.
         * @param t_line The way to the position before the move, given back by Undo().
         *
         * @return The number of moves that were deleted. 0 is no step.
         */
        std::size_t RemoveMoveAndFollowing(const std::string& t_id, std::int64_t t_now, Line t_line);

        /**
         * @brief Takes back the last change.
         *
         * @return The way that was given with that change, or std::nullopt if there is nothing to take back.
         */
        std::optional<Line> Undo();

        /**
         * @brief Takes back all changes since the last save.
         */
        void Discard();

        /**
         * @brief Tells the draft that Get() was written to the file.
         */
        void MarkSaved() noexcept;

    private:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief What is needed to take back one change.
         */
        struct Step
        {
            Repertoire before; ///< The repertoire before the change
            Line line; ///< Where on the board the change was made
        };

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        Repertoire m_repertoire; ///< The repertoire with all changes
        std::vector<Step> m_steps; ///< The changes since the last save, the oldest first
        bool m_isNew{ false }; ///< True as long as there is no file
    };
}
