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
#include <cstddef>
#include <utility>
#include "core/TrainingSession.h"

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::core::TrainingSession::TrainingSession(const TrainingQueue& t_queue)
{
    for (const Card& card : t_queue.due)
    {
        m_items.push_back({ card, false, false, false });
    }

    for (const Card& card : t_queue.fresh)
    {
        m_items.push_back({ card, true, true, false });
    }
}

//-------------------------------------------------
// Answers
//-------------------------------------------------

sg::chess::core::TrainingSession::Answer sg::chess::core::TrainingSession::Play(const std::string& t_uci)
{
    Answer answer;

    if (IsDone())
    {
        return answer;
    }

    Item& item{ m_items.front() };
    answer.correct = t_uci == item.card.uci;

    if (item.shown)
    {
        if (answer.correct)
        {
            // Now it is asked without help, a little later.
            item.shown = false;
            Repeat();
        }

        return answer;
    }

    if (!item.logged)
    {
        item.logged = true;
        answer.log = answer.correct;
        ++(answer.correct ? m_summary.correct : m_summary.wrong);
    }

    if (!answer.correct)
    {
        item.shown = true;

        return answer;
    }

    if (item.isNew)
    {
        ++m_summary.learned;
    }

    m_items.pop_front();

    return answer;
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

void sg::chess::core::TrainingSession::Repeat()
{
    Item item{ std::move(m_items.front()) };
    m_items.pop_front();

    const auto gap{ static_cast<std::ptrdiff_t>(std::min(REPEAT_GAP, m_items.size())) };
    m_items.insert(m_items.begin() + gap, std::move(item));
}
