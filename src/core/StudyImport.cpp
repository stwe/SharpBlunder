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
#include <cctype>
#include <exception>
#include <utility>
#include "core/GameState.h"
#include "core/StudyImport.h"
#include "core/Util.h"

namespace
{
    // A game of the file that is being collected.
    struct GameText
    {
        std::string text;
        bool hasMoves{ false }; // true once a line that is no tag line has come
    };

    std::string_view Trim(std::string_view t_text)
    {
        while (!t_text.empty() && std::isspace(static_cast<unsigned char>(t_text.front())) != 0)
        {
            t_text.remove_prefix(1);
        }

        while (!t_text.empty() && std::isspace(static_cast<unsigned char>(t_text.back())) != 0)
        {
            t_text.remove_suffix(1);
        }

        return t_text;
    }

    // Follows the braces of a line. A comment in braces can go over several lines. A semicolon starts a comment
    // up to the end of the line.
    void FollowComments(const std::string_view t_line, bool& t_inComment)
    {
        for (const char c : t_line)
        {
            if (t_inComment)
            {
                t_inComment = c != '}';
            }
            else if (c == '{')
            {
                t_inComment = true;
            }
            else if (c == ';')
            {
                return;
            }
        }
    }

    // The value of a tag in the tag lines at the start of a game, or an empty text. A tag line looks like
    // [Name "Value"], a quote or a backslash in the value has a backslash in front.
    std::string TagValue(const std::string_view t_game, const std::string_view t_name)
    {
        for (const std::string& rawLine : sg::chess::core::split_str(t_game, '\n'))
        {
            const std::string_view line{ Trim(rawLine) };
            if (line.empty())
            {
                continue;
            }

            if (line.front() != '[')
            {
                return {};
            }

            const std::size_t space{ line.find(' ') };
            const std::size_t open{ line.find('"') };
            const std::size_t close{ line.rfind('"') };

            if (space == std::string_view::npos || open == std::string_view::npos || close <= open
                || Trim(line.substr(1, space - 1)) != t_name)
            {
                continue;
            }

            std::string value;
            for (std::size_t i{ open + 1 }; i < close; ++i)
            {
                if (line[i] == '\\' && i + 1 < close)
                {
                    ++i;
                }

                value.push_back(line[i]);
            }

            return value;
        }

        return {};
    }

    bool EqualsIgnoreCase(const std::string_view t_a, const std::string_view t_b)
    {
        return std::ranges::equal(t_a, t_b, [](const char t_x, const char t_y)
                                  { return std::tolower(static_cast<unsigned char>(t_x))
                                           == std::tolower(static_cast<unsigned char>(t_y)); });
    }

    std::optional<sg::chess::core::Color> ReadOrientation(const std::string_view t_value)
    {
        if (EqualsIgnoreCase(Trim(t_value), "white"))
        {
            return sg::chess::core::Color::WHITE;
        }

        if (EqualsIgnoreCase(Trim(t_value), "black"))
        {
            return sg::chess::core::Color::BLACK;
        }

        return std::nullopt;
    }

    // Standard chess has no Variant tag, or "Standard" (lichess), or "Chess" (some programs).
    bool IsStandardVariant(const std::string_view t_value)
    {
        const std::string_view value{ Trim(t_value) };

        return value.empty() || EqualsIgnoreCase(value, "standard") || EqualsIgnoreCase(value, "chess");
    }

    // The moves of one chapter, put in the repertoire. The report gets the numbers.
    void ImportChapter(sg::chess::core::Repertoire& t_repertoire, const sg::chess::core::StudyChapter& t_chapter,
                       const std::int64_t t_now, sg::chess::core::StudyImportReport& t_report)
    {
        using sg::chess::core::GameState;
        using AddStatus = sg::chess::core::Repertoire::AddStatus;

        const GameState& game{ t_chapter.game->game };
        const sg::chess::core::Color color{ t_repertoire.GetColor() };

        std::vector<GameState::NodeId> stack{ 0 };
        while (!stack.empty())
        {
            const GameState::NodeId id{ stack.back() };
            stack.pop_back();

            const GameState::Node& node{ game.At(id) };
            if (node.children.empty())
            {
                continue;
            }

            const std::string from{ sg::chess::core::position_key(node.info.position) };
            const bool usersTurn{ node.info.position.SideToMove() == color };

            // The user has one move: the main line. The variations are alternatives and are not followed.
            const std::size_t count{ usersTurn ? 1 : node.children.size() };
            if (usersTurn)
            {
                t_report.alternativesSkipped += node.children.size() - 1;
            }

            std::vector<GameState::NodeId> next;
            for (std::size_t i{ 0 }; i < count; ++i)
            {
                const GameState::Node& child{ game.At(node.children[i]) };

                const sg::chess::core::Repertoire::AddResult result{ t_repertoire.AddMove(
                    { from, sg::chess::core::position_key(child.info.position), child.move->ToUci(), child.san,
                      t_chapter.name },
                    false, t_now) };

                switch (result.status)
                {
                case AddStatus::ADDED:
                case AddStatus::REVIVED:
                case AddStatus::REPLACED:
                    ++(usersTurn ? t_report.usersMoves : t_report.replies);
                    next.push_back(node.children[i]);
                    break;
                case AddStatus::EXISTS:
                    ++t_report.alreadyThere;
                    next.push_back(node.children[i]);
                    break;
                case AddStatus::CONFLICT:
                    ++t_report.alternativesSkipped;
                    break;
                }
            }

            // The main line is taken first.
            stack.insert(stack.end(), next.rbegin(), next.rend());
        }
    }
} // namespace

//-------------------------------------------------
// Reading
//-------------------------------------------------

std::vector<std::string> sg::chess::core::split_pgn_games(std::string_view t_text)
{
    // A byte order mark at the start of a file is not part of the text.
    constexpr std::string_view BYTE_ORDER_MARK{ "\xEF\xBB\xBF" };
    if (t_text.starts_with(BYTE_ORDER_MARK))
    {
        t_text.remove_prefix(BYTE_ORDER_MARK.size());
    }

    std::vector<std::string> games;
    GameText current;
    bool inComment{ false };

    const auto finish = [&games, &current]
    {
        if (!Trim(current.text).empty())
        {
            games.push_back(std::move(current.text));
        }

        current = GameText{};
    };

    for (const std::string& line : split_str(t_text, '\n'))
    {
        const std::string_view trimmed{ Trim(line) };
        const bool isTag{ !inComment && !trimmed.empty() && trimmed.front() == '[' };

        if (isTag && current.hasMoves)
        {
            finish();
        }

        if (!isTag && !trimmed.empty())
        {
            current.hasMoves = true;
        }

        current.text += line;
        current.text += '\n';

        FollowComments(line, inComment);
    }

    finish();

    return games;
}

std::vector<sg::chess::core::StudyChapter> sg::chess::core::read_study(const std::string_view t_text,
                                                                       RulesProvider& t_rules)
{
    std::vector<StudyChapter> chapters;

    const std::string startKey{ start_position_key() };

    for (const std::string& text : split_pgn_games(t_text))
    {
        StudyChapter chapter;
        chapter.index = chapters.size();

        chapter.name = std::string{ Trim(TagValue(text, "ChapterName")) };
        if (chapter.name.empty())
        {
            chapter.name = std::string{ Trim(TagValue(text, "Event")) };
        }

        if (chapter.name.empty())
        {
            chapter.name = "Chapter " + std::to_string(chapter.index + 1);
        }

        chapter.studyName = std::string{ Trim(TagValue(text, "StudyName")) };
        chapter.orientation = ReadOrientation(TagValue(text, "Orientation"));

        if (!IsStandardVariant(TagValue(text, "Variant")))
        {
            chapter.problem = ChapterProblem::OTHER_VARIANT;
        }
        else
        {
            try
            {
                chapter.game.emplace(pgn_read(text, t_rules));

                if (position_key(chapter.game->game.At(0).info.position) != startKey)
                {
                    chapter.game.reset();
                    chapter.problem = ChapterProblem::OTHER_START_POSITION;
                }
            }
            catch (const std::exception& error)
            {
                chapter.game.reset();
                chapter.problem = ChapterProblem::UNREADABLE;
                chapter.detail = error.what();
            }
        }

        chapters.push_back(std::move(chapter));
    }

    return chapters;
}

std::optional<sg::chess::core::Color> sg::chess::core::study_color(const std::vector<StudyChapter>& t_chapters)
{
    for (const StudyChapter& chapter : t_chapters)
    {
        if (chapter.game.has_value() && chapter.orientation.has_value())
        {
            return chapter.orientation;
        }
    }

    return std::nullopt;
}

std::string sg::chess::core::study_name(const std::vector<StudyChapter>& t_chapters)
{
    for (const StudyChapter& chapter : t_chapters)
    {
        if (!chapter.studyName.empty())
        {
            return chapter.studyName;
        }
    }

    return {};
}

//-------------------------------------------------
// Importing
//-------------------------------------------------

sg::chess::core::StudyImportReport sg::chess::core::import_chapters(Repertoire& t_repertoire,
                                                                    const std::vector<StudyChapter>& t_chapters,
                                                                    const StudyImportOptions& t_options)
{
    StudyImportReport report;

    for (const StudyChapter& chapter : t_chapters)
    {
        if (!t_options.chapters.empty() && std::ranges::find(t_options.chapters, chapter.index)
                                               == t_options.chapters.end())
        {
            continue;
        }

        // A chapter with a problem. A chapter that is turned for the other colour is for another repertoire.
        ChapterProblem problem{ chapter.problem };
        if (problem == ChapterProblem::NONE && chapter.orientation.has_value()
            && *chapter.orientation != t_repertoire.GetColor())
        {
            problem = ChapterProblem::OTHER_COLOR;
        }

        if (problem != ChapterProblem::NONE || !chapter.game.has_value())
        {
            report.skipped.push_back({ chapter.index, chapter.name, problem, chapter.detail });
            continue;
        }

        ImportChapter(t_repertoire, chapter, t_options.now, report);
        ++report.chaptersImported;
    }

    return report;
}
