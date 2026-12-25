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
#include <deque>
#include <optional>
#include <string>
#include "core/Scheduler.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // TrainingSession
    //-------------------------------------------------

    /**
     * @brief The course of one practice session: which card comes next, whether the answer is shown, and what
     *        belongs into the learning protocol.
     *
     * The due cards come first, then the new ones. A new card is shown, the user plays it, and a few cards later it
     * is asked without help. A wrong answer shows the right move, the user plays it, and the card is asked again a
     * few cards later, until it is found.
     *
     * Only the first answer without help to a card goes into the protocol: finding a move again shortly after it was
     * shown says nothing about whether it is remembered.
     *
     * The class reads no clock and writes no file.
     */
    class TrainingSession
    {
    public:
        //-------------------------------------------------
        // Constants
        //-------------------------------------------------

        /**
         * @brief The number of other cards that come before a card is asked again.
         */
        static constexpr std::size_t REPEAT_GAP{ 2 };

        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief What came of a move of the user.
         */
        struct Answer
        {
            bool correct{ false }; ///< Whether it was the move of the card
            std::optional<bool> log; ///< Set if an event is to be written, with its value of "correct"
        };

        /**
         * @brief The numbers for the end of the session.
         */
        struct Summary
        {
            std::size_t correct{ 0 }; ///< First answers without help that were right
            std::size_t wrong{ 0 }; ///< First answers without help that were wrong
            std::size_t learned{ 0 }; ///< New cards that were found without help
        };

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Starts a session.
         *
         * @param t_queue The cards for today, see build_queue().
         */
        explicit TrainingSession(const TrainingQueue& t_queue);

        //-------------------------------------------------
        // Access
        //-------------------------------------------------

        /**
         * @brief Tells whether there is no card left.
         *
         * @return True at the end of the session.
         */
        [[nodiscard]] bool IsDone() const noexcept { return m_items.empty(); }

        /**
         * @brief Gives the card that is on turn. There must be one.
         *
         * @return The card. The reference is valid until the next answer.
         */
        [[nodiscard]] const Card& Current() const { return m_items.front().card; }

        /**
         * @brief Tells whether the move of the current card is shown to the user.
         *
         * @return True if the user only has to play what he sees.
         */
        [[nodiscard]] bool ShowsAnswer() const noexcept { return !IsDone() && m_items.front().shown; }

        /**
         * @brief Tells whether the current card is new and was not yet found without help.
         *
         * @return True for a new card.
         */
        [[nodiscard]] bool IsNewCard() const noexcept { return !IsDone() && m_items.front().isNew; }

        /**
         * @brief Gives the number of cards that are still to be done, the current one included.
         *
         * @return The number.
         */
        [[nodiscard]] std::size_t Remaining() const noexcept { return m_items.size(); }

        /**
         * @brief Gives the numbers so far.
         *
         * @return The numbers.
         */
        [[nodiscard]] const Summary& GetSummary() const noexcept { return m_summary; }

        //-------------------------------------------------
        // Answers
        //-------------------------------------------------

        /**
         * @brief Takes a move that the user played in the position of the current card.
         *
         * A wrong move while the answer is shown changes nothing. After the end of the session nothing happens.
         *
         * @param t_uci The move in UCI notation.
         *
         * @return Whether it was right, and what to write into the protocol.
         */
        Answer Play(const std::string& t_uci);

    private:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief A card of the session.
         */
        struct Item
        {
            Card card; ///< The card
            bool isNew{ false }; ///< It was never answered before the session
            bool shown{ false }; ///< The move is shown now
            bool logged{ false }; ///< Its answer is in the protocol
        };

        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Moves the current card behind the next ones, at most REPEAT_GAP of them.
         */
        void Repeat();

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        std::deque<Item> m_items; ///< The cards that are left, the current one first
        Summary m_summary; ///< The numbers so far
    };
}
