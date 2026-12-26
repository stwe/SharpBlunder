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
#include <string>
#include <unordered_map>
#include <vector>
#include "core/Repertoire.h"
#include "core/ReviewLog.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // Constants
    //-------------------------------------------------

    /**
     * @brief The seconds of a day. Days are counted without leap seconds and without daylight saving time.
     */
    inline constexpr std::int64_t SECONDS_PER_DAY{ 86400 };

    /**
     * @brief The number of stages of the Leitner system.
     */
    inline constexpr std::size_t LEITNER_STAGES{ 6 };

    /**
     * @brief The days until a card is asked again, for the stages 1 to 6.
     *
     * After a correct answer a card goes up one stage (up to the last one). After a wrong answer it goes back to the
     * first stage.
     */
    inline constexpr std::array<int, LEITNER_STAGES> LEITNER_DAYS{ 1, 3, 7, 14, 30, 90 };

    //-------------------------------------------------
    // Days
    //-------------------------------------------------

    /**
     * @brief Counts the days from 1 January 1970 to a point in time, in the time zone of the user.
     *
     * A card is due on a day, not at a time of the day: a card that was answered in the evening is due again in the
     * morning of the next day. The time zone is given as its difference to UTC, so the function does not depend on
     * the computer it runs on.
     *
     * @param t_time The time, in seconds since 1970 (UTC).
     * @param t_utcOffset The seconds that the local time is ahead of UTC (3600 for the winter in Germany).
     *
     * @return The number of the day. Times before 1970 give negative numbers (the day before is -1).
     */
    [[nodiscard]] std::int64_t day_number(std::int64_t t_time, std::int64_t t_utcOffset) noexcept;

    //-------------------------------------------------
    // CardState / ReviewState
    //-------------------------------------------------

    /**
     * @brief What is known about a card from the answers of the user.
     */
    struct CardState
    {
        bool isNew{ true }; ///< True if the card was never answered. The other members are empty then
        int stage{ 0 }; ///< The Leitner stage, 1 to LEITNER_STAGES (0 for a new card)
        int reviews{ 0 }; ///< The number of answers
        int lapses{ 0 }; ///< The number of wrong answers
        std::int64_t firstReview{ 0 }; ///< The time of the first answer (seconds since 1970)
        std::int64_t firstDay{ 0 }; ///< The day of the first answer, see day_number(). It limits the new cards per day
        std::int64_t lastReview{ 0 }; ///< The time of the last answer (seconds since 1970)
        std::int64_t dueDay{ 0 }; ///< The day on which the card is due, see day_number()

        /**
         * @brief Tells whether the card is to be asked on a day.
         *
         * @param t_day The day, see day_number().
         *
         * @return True if the card was answered before and its day has come. A new card is never due: it is not
         *         asked again, it is asked for the first time.
         */
        [[nodiscard]] bool IsDue(const std::int64_t t_day) const noexcept { return !isNew && t_day >= dueDay; }
    };

    /**
     * @brief The state of all cards, worked out from the events of the learning protocol.
     *
     * A card is a repertoire, a position and the move that is asked for. The events of an earlier move in the same
     * position do not count for the card with another move: if the user changes the move, the card starts anew.
     */
    class ReviewState
    {
    public:
        /**
         * @brief Works out the state of the cards.
         *
         * @param t_events The events of all devices, sorted by time, see read_review_history().
         * @param t_utcOffset The seconds that the local time is ahead of UTC, see day_number().
         *
         * @return The state.
         */
        [[nodiscard]] static ReviewState FromEvents(const std::vector<ReviewEvent>& t_events,
                                                    std::int64_t t_utcOffset);

        /**
         * @brief Finds the state of a card.
         *
         * @param t_repertoireId The id of the repertoire.
         * @param t_positionKey The position of the card.
         * @param t_uci The move that is asked for.
         *
         * @return The state. It is the state of a new card if there is no answer.
         */
        [[nodiscard]] CardState Get(const std::string& t_repertoireId, const std::string& t_positionKey,
                                    const std::string& t_uci) const;

        /**
         * @brief Counts the cards, of all repertoires, whose first answer was given on a day.
         *
         * Cards that are not in a repertoire any more (the repertoire or the move was deleted) are counted as well:
         * the user did learn them on that day.
         *
         * @param t_day The day, see day_number().
         *
         * @return The number of cards.
         */
        [[nodiscard]] std::size_t StartedOn(std::int64_t t_day) const noexcept;

        /**
         * @brief Changes the state of a card by one more answer, as if the event had been in the protocol.
         *
         * It is used while the user trains, so the next card can be chosen without reading the files again.
         *
         * @param t_event The answer. Its time must not be before the other answers of the card.
         * @param t_utcOffset The seconds that the local time is ahead of UTC, see day_number().
         */
        void Add(const ReviewEvent& t_event, std::int64_t t_utcOffset);

    private:
        std::unordered_map<std::string, CardState> m_cards; ///< By repertoire, position and move
    };

    //-------------------------------------------------
    // Queue
    //-------------------------------------------------

    /**
     * @brief The numbers that the overview of the repertoires shows.
     */
    struct CardCounts
    {
        std::size_t fresh{ 0 }; ///< New cards: never answered
        std::size_t due{ 0 }; ///< Cards that are to be asked again today (or are late)
        std::size_t learned{ 0 }; ///< Cards that were answered and are not due yet
    };

    /**
     * @brief Counts the cards of a repertoire by their state.
     *
     * @param t_repertoire The repertoire.
     * @param t_state The state of the cards.
     * @param t_day Today, see day_number().
     *
     * @return The numbers. They add up to the number of cards of the repertoire.
     */
    [[nodiscard]] CardCounts count_cards(const Repertoire& t_repertoire, const ReviewState& t_state,
                                         std::int64_t t_day);

    /**
     * @brief Tells how many new cards the user may still start today.
     *
     * The limit is for all repertoires together: a card that was started today in any repertoire counts.
     *
     * @param t_state The state of the cards.
     * @param t_day Today, see day_number().
     * @param t_newPerDay The most new cards in one day. 0 or less: no new cards.
     *
     * @return The number of new cards that are left for today. It is never negative.
     */
    [[nodiscard]] std::size_t new_cards_left(const ReviewState& t_state, std::int64_t t_day, int t_newPerDay) noexcept;

    /**
     * @brief The cards that the user is to train today.
     */
    struct TrainingQueue
    {
        std::vector<Card> due; ///< The cards that are due: the ones that have waited longest first
        std::vector<Card> fresh; ///< The new cards for today, near the start position first
    };

    /**
     * @brief Chooses the cards for today.
     *
     * The due cards are all of them. Of the new cards only so many are chosen as new_cards_left() allows: the limit
     * is for all repertoires together, so cards that were started today in another repertoire count as well. The
     * user can train more if the program lets him ask for further cards later.
     *
     * @param t_repertoire The repertoire.
     * @param t_state The state of the cards.
     * @param t_day Today, see day_number().
     * @param t_newPerDay The most new cards in one day. 0 or less: no new cards.
     *
     * @return The queue.
     */
    [[nodiscard]] TrainingQueue build_queue(const Repertoire& t_repertoire, const ReviewState& t_state,
                                            std::int64_t t_day, int t_newPerDay);
    /**
     * @brief Gives the cards of a practice that the user starts himself.
     *
     * These are the cards of build_queue(). If there are none, the work of today is done, and the user who wants to
     * go on gets another portion of new cards, as large as the daily one, although the limit is reached.
     *
     * @param t_repertoire The repertoire.
     * @param t_state The state of the cards.
     * @param t_day Today, see day_number().
     * @param t_newPerDay The daily limit of new cards.
     *
     * @return The cards. Empty only if nothing is due and no card is new (or the limit is not positive).
     */
    [[nodiscard]] TrainingQueue build_practice_queue(const Repertoire& t_repertoire, const ReviewState& t_state,
                                                     std::int64_t t_day, int t_newPerDay);

}
