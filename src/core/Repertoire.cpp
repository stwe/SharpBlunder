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
#include <deque>
#include <unordered_set>
#include <utility>
#include "core/Assert.h"
#include "core/Move.h"
#include "core/Repertoire.h"
#include "core/Util.h"
#include "core/Uuid.h"

namespace
{
    constexpr char FIELD_SEPARATOR{ ' ' };
    constexpr std::size_t KEY_FIELDS{ 3 }; // pieces, side to move, castling rights

    constexpr const char* SOURCE_MANUAL{ "manual" };
    constexpr const char* SOURCE_STUDY{ "study" };
} // namespace

//-------------------------------------------------
// Position key
//-------------------------------------------------

std::string sg::chess::core::position_key(const Position& t_position)
{
    const std::string fen{ t_position.ToFen() };

    std::size_t end{ 0 };
    for (std::size_t field{ 0 }; field < KEY_FIELDS && end != std::string::npos; ++field)
    {
        end = fen.find(FIELD_SEPARATOR, end == 0 ? 0 : end + 1);
    }

    return end == std::string::npos ? fen : fen.substr(0, end);
}

std::string sg::chess::core::start_position_key()
{
    return position_key(Position::FromFen(Position::START_FEN));
}

std::optional<sg::chess::core::Color> sg::chess::core::key_side_to_move(const std::string& t_key)
{
    const std::vector<std::string> fields{ split_str(t_key, FIELD_SEPARATOR) };
    if (fields.size() != KEY_FIELDS)
    {
        return std::nullopt;
    }

    if (fields[1] == "w")
    {
        return Color::WHITE;
    }

    if (fields[1] == "b")
    {
        return Color::BLACK;
    }

    return std::nullopt;
}

//-------------------------------------------------
// RepertoireSource
//-------------------------------------------------

const char* sg::chess::core::repertoire_source_code(const RepertoireSource t_source) noexcept
{
    return t_source == RepertoireSource::STUDY ? SOURCE_STUDY : SOURCE_MANUAL;
}

std::optional<sg::chess::core::RepertoireSource> sg::chess::core::repertoire_source_from_code(
    const std::string& t_code) noexcept
{
    if (t_code == SOURCE_MANUAL)
    {
        return RepertoireSource::MANUAL;
    }

    if (t_code == SOURCE_STUDY)
    {
        return RepertoireSource::STUDY;
    }

    return std::nullopt;
}

//-------------------------------------------------
// Creation
//-------------------------------------------------

sg::chess::core::Repertoire::Repertoire(std::string t_id, std::string t_name, const Color t_color,
                                        const RepertoireSource t_source, const std::int64_t t_now)
    : m_id{ std::move(t_id) }
    , m_name{ std::move(t_name) }
    , m_color{ t_color }
    , m_source{ t_source }
    , m_createdAt{ t_now }
    , m_updatedAt{ t_now }
{
    SB_ASSERT(is_valid_id(m_id), "the id of a repertoire can be used as a file name");
}

sg::chess::core::Repertoire sg::chess::core::Repertoire::Restore(std::string t_id, std::string t_name,
                                                                 const Color t_color,
                                                                 const RepertoireSource t_source,
                                                                 const std::int64_t t_createdAt,
                                                                 const std::int64_t t_updatedAt, std::string t_extra,
                                                                 std::vector<std::string> t_chapters,
                                                                 std::vector<RepertoireMove> t_moves,
                                                                 RestoreReport* t_report)
{
    Repertoire repertoire{ std::move(t_id), std::move(t_name), t_color, t_source, t_createdAt };
    repertoire.m_updatedAt = t_updatedAt;
    repertoire.m_extra = std::move(t_extra);
    repertoire.m_chapters = std::move(t_chapters);

    RestoreReport report;

    for (RepertoireMove& move : t_moves)
    {
        // A chapter number must name a chapter of the list, and only once.
        std::vector<std::size_t> chapters;
        for (const std::size_t chapter : move.chapters)
        {
            if (chapter < repertoire.m_chapters.size() && std::ranges::find(chapters, chapter) == chapters.end())
            {
                chapters.push_back(chapter);
            }
        }

        move.chapters = std::move(chapters);

        if (repertoire.m_byId.contains(move.id))
        {
            ++report.duplicates;
            continue;
        }

        repertoire.m_moves.push_back(std::move(move));
        repertoire.Index(repertoire.m_moves.size() - 1);
    }

    // Of two live copies of the same move, and of two live moves of the user in one position, the newer one stays.
    // The later one wins a tie, so the result does not depend on the device that does the repair.
    const auto keepNewer = [&repertoire, &report](std::unordered_map<std::string, std::size_t>& t_winners,
                                                  const std::string& t_group, const std::size_t t_index)
    {
        const auto [it, inserted]{ t_winners.emplace(t_group, t_index) };
        if (inserted)
        {
            return;
        }

        std::size_t& winner{ it->second };
        const bool newcomerWins{ repertoire.m_moves[t_index].updatedAt >= repertoire.m_moves[winner].updatedAt };

        repertoire.m_moves[newcomerWins ? winner : t_index].deleted = true;
        winner = newcomerWins ? t_index : winner;
        ++report.conflicts;
    };

    std::unordered_map<std::string, std::size_t> sameMove;
    for (std::size_t i{ 0 }; i < repertoire.m_moves.size(); ++i)
    {
        if (!repertoire.m_moves[i].deleted)
        {
            keepNewer(sameMove, repertoire.m_moves[i].from + FIELD_SEPARATOR + repertoire.m_moves[i].uci, i);
        }
    }

    std::unordered_map<std::string, std::size_t> usersMove;
    for (std::size_t i{ 0 }; i < repertoire.m_moves.size(); ++i)
    {
        if (!repertoire.m_moves[i].deleted && repertoire.IsUsersTurn(repertoire.m_moves[i].from))
        {
            keepNewer(usersMove, repertoire.m_moves[i].from, i);
        }
    }

    if (t_report != nullptr)
    {
        *t_report = report;
    }

    return repertoire;
}

//-------------------------------------------------
// Access
//-------------------------------------------------

std::size_t sg::chess::core::Repertoire::LiveMoveCount() const noexcept
{
    return static_cast<std::size_t>(
        std::ranges::count_if(m_moves, [](const RepertoireMove& t_move) { return !t_move.deleted; }));
}

//-------------------------------------------------
// Query
//-------------------------------------------------

bool sg::chess::core::Repertoire::IsUsersTurn(const std::string& t_key) const
{
    const std::optional<Color> side{ key_side_to_move(t_key) };

    return side.has_value() && *side == m_color;
}

const sg::chess::core::RepertoireMove* sg::chess::core::Repertoire::Find(const std::string& t_id) const
{
    const std::optional<std::size_t> index{ FindIndex(t_id) };

    return index.has_value() ? &m_moves[*index] : nullptr;
}

std::vector<std::string> sg::chess::core::Repertoire::ChapterNames(const RepertoireMove& t_move) const
{
    std::vector<std::string> names;

    for (const std::size_t chapter : t_move.chapters)
    {
        if (chapter < m_chapters.size())
        {
            names.push_back(m_chapters[chapter]);
        }
    }

    return names;
}

std::vector<const sg::chess::core::RepertoireMove*> sg::chess::core::Repertoire::MovesFrom(
    const std::string& t_key) const
{
    std::vector<const RepertoireMove*> moves;

    if (const auto it{ m_byFrom.find(t_key) }; it != m_byFrom.end())
    {
        for (const std::size_t index : it->second)
        {
            if (!m_moves[index].deleted)
            {
                moves.push_back(&m_moves[index]);
            }
        }
    }

    return moves;
}

const sg::chess::core::RepertoireMove* sg::chess::core::Repertoire::UsersMoveFrom(const std::string& t_key) const
{
    const std::optional<std::size_t> index{ LiveUsersMoveIndex(t_key) };

    return index.has_value() ? &m_moves[*index] : nullptr;
}

std::vector<sg::chess::core::Card> sg::chess::core::Repertoire::Cards() const
{
    std::vector<Card> cards;

    for (const std::string& key : ReachableKeys())
    {
        if (const RepertoireMove* move{ UsersMoveFrom(key) })
        {
            cards.push_back(Card{ key, move->uci, move->id });
        }
    }

    return cards;
}

std::optional<std::vector<sg::chess::core::RepertoireMove>> sg::chess::core::Repertoire::PathTo(
    const std::string& t_key) const
{
    const std::string start{ start_position_key() };

    // For every position that was found: the position before it and the move that led there.
    std::unordered_map<std::string, std::pair<std::string, std::size_t>> origin;
    std::unordered_set<std::string> seen{ start };
    std::deque<std::string> queue{ start };

    while (!queue.empty() && !seen.contains(t_key))
    {
        const std::string key{ std::move(queue.front()) };
        queue.pop_front();

        const auto it{ m_byFrom.find(key) };
        if (it == m_byFrom.end())
        {
            continue;
        }

        for (const std::size_t index : it->second)
        {
            const RepertoireMove& move{ m_moves[index] };
            if (!move.deleted && seen.insert(move.to).second)
            {
                origin.emplace(move.to, std::pair{ key, index });
                queue.push_back(move.to);
            }
        }
    }

    if (!seen.contains(t_key))
    {
        return std::nullopt;
    }

    std::vector<RepertoireMove> path;
    for (std::string key{ t_key }; key != start;)
    {
        const auto& [before, index]{ origin.at(key) };
        path.push_back(m_moves[index]);
        key = before;
    }

    std::ranges::reverse(path);

    return path;
}

//-------------------------------------------------
// Changes
//-------------------------------------------------

void sg::chess::core::Repertoire::Rename(std::string t_name, const std::int64_t t_now)
{
    m_name = std::move(t_name);
    Touch(t_now);
}

sg::chess::core::Repertoire::AddResult sg::chess::core::Repertoire::AddMove(const NewMove& t_move,
                                                                            const bool t_replace,
                                                                            const std::int64_t t_now)
{
    SB_ASSERT(key_side_to_move(t_move.from).has_value() && key_side_to_move(t_move.to).has_value(),
              "the keys of a move are position keys");
    SB_ASSERT(Move::FromUci(t_move.uci).has_value(), "the move is written in UCI notation");

    const std::optional<std::size_t> same{ FindByUci(t_move.from, t_move.uci) };

    // The move is there already: it may only get a new chapter.
    if (same.has_value() && !m_moves[*same].deleted)
    {
        RepertoireMove& move{ m_moves[*same] };

        if (!t_move.chapter.empty())
        {
            const std::size_t chapter{ ChapterIndex(t_move.chapter) };

            if (std::ranges::find(move.chapters, chapter) == move.chapters.end())
            {
                move.chapters.push_back(chapter);
                move.updatedAt = t_now;
                Touch(t_now);
            }
        }

        return { AddStatus::EXISTS, move.id, {} };
    }

    // Another move of the user in the same position is in the way.
    std::string replacedId;
    if (const std::optional<std::size_t> other{ LiveUsersMoveIndex(t_move.from) }; other.has_value())
    {
        if (!t_replace)
        {
            return { AddStatus::CONFLICT, m_moves[*other].id, {} };
        }

        m_moves[*other].deleted = true;
        m_moves[*other].updatedAt = t_now;
        replacedId = m_moves[*other].id;
    }

    AddResult result;
    result.replacedId = replacedId;

    if (same.has_value())
    {
        RepertoireMove& move{ m_moves[*same] };
        move.deleted = false;
        move.to = t_move.to;
        move.san = t_move.san;
        move.chapters.clear();
        move.updatedAt = t_now;

        if (!t_move.chapter.empty())
        {
            move.chapters.push_back(ChapterIndex(t_move.chapter));
        }

        result.status = replacedId.empty() ? AddStatus::REVIVED : AddStatus::REPLACED;
        result.moveId = move.id;
    }
    else
    {
        RepertoireMove move;
        move.id = make_uuid();
        move.from = t_move.from;
        move.to = t_move.to;
        move.uci = t_move.uci;
        move.san = t_move.san;
        move.updatedAt = t_now;

        if (!t_move.chapter.empty())
        {
            move.chapters.push_back(ChapterIndex(t_move.chapter));
        }

        result.status = replacedId.empty() ? AddStatus::ADDED : AddStatus::REPLACED;
        result.moveId = move.id;

        m_moves.push_back(std::move(move));
        Index(m_moves.size() - 1);
    }

    Touch(t_now);

    return result;
}

bool sg::chess::core::Repertoire::RemoveMove(const std::string& t_id, const std::int64_t t_now)
{
    const std::optional<std::size_t> index{ FindIndex(t_id) };
    if (!index.has_value() || m_moves[*index].deleted)
    {
        return false;
    }

    m_moves[*index].deleted = true;
    m_moves[*index].updatedAt = t_now;
    Touch(t_now);

    return true;
}

std::size_t sg::chess::core::Repertoire::RemoveMoveAndFollowing(const std::string& t_id, const std::int64_t t_now)
{
    if (!RemoveMove(t_id, t_now))
    {
        return 0;
    }

    return 1 + PruneUnreachable(t_now);
}

std::size_t sg::chess::core::Repertoire::PruneUnreachable(const std::int64_t t_now)
{
    const std::vector<std::string> keys{ ReachableKeys() };
    const std::unordered_set<std::string> reachable{ keys.begin(), keys.end() };

    std::size_t count{ 0 };
    for (RepertoireMove& move : m_moves)
    {
        if (!move.deleted && !reachable.contains(move.from))
        {
            move.deleted = true;
            move.updatedAt = t_now;
            ++count;
        }
    }

    if (count > 0)
    {
        Touch(t_now);
    }

    return count;
}

//-------------------------------------------------
// Helper
//-------------------------------------------------

void sg::chess::core::Repertoire::Index(const std::size_t t_position)
{
    m_byId[m_moves[t_position].id] = t_position;
    m_byFrom[m_moves[t_position].from].push_back(t_position);
}

std::vector<std::string> sg::chess::core::Repertoire::ReachableKeys() const
{
    std::vector<std::string> order{ start_position_key() };
    std::unordered_set<std::string> seen{ order.front() };

    // The vector is the queue of the breadth-first search and the result at the same time.
    for (std::size_t next{ 0 }; next < order.size(); ++next)
    {
        const auto it{ m_byFrom.find(order[next]) };
        if (it == m_byFrom.end())
        {
            continue;
        }

        for (const std::size_t index : it->second)
        {
            const RepertoireMove& move{ m_moves[index] };
            if (!move.deleted && seen.insert(move.to).second)
            {
                order.push_back(move.to);
            }
        }
    }

    return order;
}

std::optional<std::size_t> sg::chess::core::Repertoire::FindIndex(const std::string& t_id) const
{
    const auto it{ m_byId.find(t_id) };

    return it != m_byId.end() ? std::optional<std::size_t>{ it->second } : std::nullopt;
}

std::optional<std::size_t> sg::chess::core::Repertoire::FindByUci(const std::string& t_from,
                                                                  const std::string& t_uci) const
{
    const auto it{ m_byFrom.find(t_from) };
    if (it == m_byFrom.end())
    {
        return std::nullopt;
    }

    // A live move is better than a deleted one. Of the deleted ones the last is taken.
    std::optional<std::size_t> found;
    for (const std::size_t index : it->second)
    {
        if (m_moves[index].uci != t_uci)
        {
            continue;
        }

        if (!m_moves[index].deleted)
        {
            return index;
        }

        found = index;
    }

    return found;
}

std::optional<std::size_t> sg::chess::core::Repertoire::LiveUsersMoveIndex(const std::string& t_key) const
{
    if (!IsUsersTurn(t_key))
    {
        return std::nullopt;
    }

    if (const auto it{ m_byFrom.find(t_key) }; it != m_byFrom.end())
    {
        for (const std::size_t index : it->second)
        {
            if (!m_moves[index].deleted)
            {
                return index;
            }
        }
    }

    return std::nullopt;
}

std::size_t sg::chess::core::Repertoire::ChapterIndex(const std::string& t_name)
{
    const auto found{ std::ranges::find(m_chapters, t_name) };

    if (found != m_chapters.end())
    {
        return static_cast<std::size_t>(found - m_chapters.begin());
    }

    m_chapters.push_back(t_name);

    return m_chapters.size() - 1;
}

void sg::chess::core::Repertoire::Touch(const std::int64_t t_now) noexcept
{
    m_updatedAt = std::max(m_updatedAt, t_now);
}
