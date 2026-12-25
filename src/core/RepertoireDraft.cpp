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

#include <utility>
#include "core/RepertoireDraft.h"

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::core::RepertoireDraft::RepertoireDraft(Repertoire t_repertoire, const bool t_isNew)
    : m_repertoire(std::move(t_repertoire))
    , m_isNew(t_isNew)
{
}

//-------------------------------------------------
// Changes
//-------------------------------------------------

sg::chess::core::Repertoire::AddResult sg::chess::core::RepertoireDraft::AddMove(
    const Repertoire::NewMove& t_move, const bool t_replace, const std::int64_t t_now, Line t_line)
{
    // The change is made on a copy, so that a move that is there already leaves no trace (not even a chapter).
    Repertoire changed{ m_repertoire };
    Repertoire::AddResult result{ changed.AddMove(t_move, t_replace, t_now) };

    if (result.status != Repertoire::AddStatus::EXISTS && result.status != Repertoire::AddStatus::CONFLICT)
    {
        m_steps.push_back({ std::move(m_repertoire), std::move(t_line) });
        m_repertoire = std::move(changed);
    }

    return result;
}

std::size_t sg::chess::core::RepertoireDraft::RemoveMoveAndFollowing(const std::string& t_id,
                                                                     const std::int64_t t_now, Line t_line)
{
    Repertoire changed{ m_repertoire };
    const std::size_t removed{ changed.RemoveMoveAndFollowing(t_id, t_now) };

    if (removed > 0)
    {
        m_steps.push_back({ std::move(m_repertoire), std::move(t_line) });
        m_repertoire = std::move(changed);
    }

    return removed;
}

std::optional<sg::chess::core::RepertoireDraft::Line> sg::chess::core::RepertoireDraft::Undo()
{
    if (m_steps.empty())
    {
        return std::nullopt;
    }

    m_repertoire = std::move(m_steps.back().before);
    Line line{ std::move(m_steps.back().line) };
    m_steps.pop_back();

    return line;
}

void sg::chess::core::RepertoireDraft::Discard()
{
    if (m_steps.empty())
    {
        return;
    }

    m_repertoire = std::move(m_steps.front().before);
    m_steps.clear();
}

void sg::chess::core::RepertoireDraft::MarkSaved() noexcept
{
    m_steps.clear();
    m_isNew = false;
}
