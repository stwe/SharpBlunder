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

#include <algorithm>
#include <limits>
#include <cstddef>
#include <utility>
#include "core/Scheduler.h"

namespace
{
    // The text that stands for a card in the map. A line break cannot be in a key, so the parts cannot be mixed up.
    std::string CardKey(const std::string& t_repertoireId, const std::string& t_positionKey, const std::string& t_uci)
    {
        return t_repertoireId + '\n' + t_positionKey + '\n' + t_uci;
    }
} // namespace

//-------------------------------------------------
// Days
//-------------------------------------------------

std::int64_t sg::chess::core::day_number(const std::int64_t t_time, const std::int64_t t_utcOffset) noexcept
{
    const std::int64_t local{ t_time + t_utcOffset };

    // The division of C++ rounds towards zero. The day of a time before 1970 has to round down.
    return local >= 0 ? local / SECONDS_PER_DAY : -((-local + SECONDS_PER_DAY - 1) / SECONDS_PER_DAY);
}

//-------------------------------------------------
// ReviewState
//-------------------------------------------------

sg::chess::core::ReviewState sg::chess::core::ReviewState::FromEvents(const std::vector<ReviewEvent>& t_events,
                                                                      const std::int64_t t_utcOffset)
{
    ReviewState state;

    for (const ReviewEvent& event : t_events)
    {
        state.Add(event, t_utcOffset);
    }

    return state;
}

sg::chess::core::CardState sg::chess::core::ReviewState::Get(const std::string& t_repertoireId,
                                                             const std::string& t_positionKey,
                                                             const std::string& t_uci) const
{
    const auto it{ m_cards.find(CardKey(t_repertoireId, t_positionKey, t_uci)) };

    return it != m_cards.end() ? it->second : CardState{};
}

std::size_t sg::chess::core::ReviewState::StartedOn(const std::int64_t t_day) const noexcept
{
    return static_cast<std::size_t>(std::ranges::count_if(
        m_cards, [t_day](const auto& t_entry) { return !t_entry.second.isNew && t_entry.second.firstDay == t_day; }));
}

void sg::chess::core::ReviewState::Add(const ReviewEvent& t_event, const std::int64_t t_utcOffset)
{
    CardState& card{ m_cards[CardKey(t_event.repertoireId, t_event.positionKey, t_event.uci)] };

    if (card.isNew)
    {
        card.isNew = false;
        card.firstReview = t_event.time;
        card.firstDay = day_number(t_event.time, t_utcOffset);
    }

    ++card.reviews;
    card.lastReview = t_event.time;

    if (t_event.correct)
    {
        card.stage = std::min(card.stage + 1, static_cast<int>(LEITNER_STAGES));
    }
    else
    {
        card.stage = 1;
        ++card.lapses;
    }

    card.dueDay = day_number(t_event.time, t_utcOffset) + LEITNER_DAYS[static_cast<std::size_t>(card.stage) - 1];
}

//-------------------------------------------------
// Queue
//-------------------------------------------------

sg::chess::core::CardCounts sg::chess::core::count_cards(const Repertoire& t_repertoire, const ReviewState& t_state,
                                                         const std::int64_t t_day)
{
    CardCounts counts;

    for (const Card& card : t_repertoire.Cards())
    {
        const CardState state{ t_state.Get(t_repertoire.Id(), card.positionKey, card.uci) };

        if (state.isNew)
        {
            ++counts.fresh;
        }
        else if (state.IsDue(t_day))
        {
            ++counts.due;
        }
        else
        {
            ++counts.learned;
        }
    }

    return counts;
}

std::size_t sg::chess::core::new_cards_left(const ReviewState& t_state, const std::int64_t t_day,
                                            const int t_newPerDay) noexcept
{
    if (t_newPerDay <= 0)
    {
        return 0;
    }

    const std::size_t limit{ static_cast<std::size_t>(t_newPerDay) };
    const std::size_t started{ t_state.StartedOn(t_day) };

    return started >= limit ? 0 : limit - started;
}

sg::chess::core::TrainingQueue sg::chess::core::build_queue(const Repertoire& t_repertoire,
                                                            const ReviewState& t_state, const std::int64_t t_day,
                                                            const int t_newPerDay)
{
    // The cards are in the order of the search from the start position. Their state is looked up once.
    struct DueCard
    {
        Card card;
        std::int64_t dueDay;
    };

    std::vector<DueCard> due;
    std::vector<Card> fresh;

    for (const Card& card : t_repertoire.Cards())
    {
        const CardState state{ t_state.Get(t_repertoire.Id(), card.positionKey, card.uci) };

        if (state.isNew)
        {
            fresh.push_back(card);
            continue;
        }

        if (state.IsDue(t_day))
        {
            due.push_back({ card, state.dueDay });
        }
    }

    // The cards that have waited longest come first. Cards that are due on the same day stay in their order.
    std::ranges::stable_sort(due, [](const DueCard& t_a, const DueCard& t_b) { return t_a.dueDay < t_b.dueDay; });

    TrainingQueue queue;
    for (DueCard& entry : due)
    {
        queue.due.push_back(std::move(entry.card));
    }

    const std::size_t count{ std::min(fresh.size(), new_cards_left(t_state, t_day, t_newPerDay)) };
    queue.fresh.assign(fresh.begin(), fresh.begin() + static_cast<std::ptrdiff_t>(count));

    return queue;
}

sg::chess::core::TrainingQueue sg::chess::core::build_practice_queue(const Repertoire& t_repertoire,
                                                                     const ReviewState& t_state,
                                                                     const std::int64_t t_day, const int t_newPerDay)
{
    TrainingQueue queue{ build_queue(t_repertoire, t_state, t_day, t_newPerDay) };

    if (!queue.due.empty() || !queue.fresh.empty() || t_newPerDay <= 0)
    {
        return queue;
    }

    // Without a limit all new cards come, of which one portion is taken.
    queue = build_queue(t_repertoire, t_state, t_day, std::numeric_limits<int>::max());

    if (queue.fresh.size() > static_cast<std::size_t>(t_newPerDay))
    {
        queue.fresh.resize(static_cast<std::size_t>(t_newPerDay));
    }

    return queue;
}
