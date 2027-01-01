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
#include <chrono>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iterator>
#include <sstream>
#include <system_error>
#include "core/ChessComParser.h"
#include "core/GameImport.h"

namespace
{
    constexpr const char* FOLDER{ "imported" };
    constexpr std::uintmax_t MAX_FILE_SIZE{ 32u * 1024u * 1024u };

    std::string Lower(std::string t_text)
    {
        std::ranges::transform(t_text, t_text.begin(),
                               [](const unsigned char t_c) { return static_cast<char>(std::tolower(t_c)); });

        return t_text;
    }

    // The value of a tag, or an empty text.
    std::string Tag(const std::string& t_pgn, const std::string& t_name)
    {
        const std::string start{ "[" + t_name + " \"" };
        const std::size_t position{ t_pgn.find(start) };

        if (position == std::string::npos)
        {
            return {};
        }

        const std::size_t from{ position + start.size() };
        const std::size_t to{ t_pgn.find('"', from) };

        return to == std::string::npos ? std::string{} : t_pgn.substr(from, to - from);
    }

    // A new game starts at a tag line that follows moves.
    std::vector<std::string> SplitGames(const std::string& t_text)
    {
        std::vector<std::string> games;
        std::string game;
        bool moves{ false };
        std::istringstream lines{ t_text };

        for (std::string line; std::getline(lines, line);)
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }

            if (line.starts_with("[") && line.find(" \"") != std::string::npos)
            {
                if (moves)
                {
                    games.push_back(game);
                    game.clear();
                    moves = false;
                }
            }
            else if (!line.empty())
            {
                moves = true;
            }

            game += line + '\n';
        }

        if (moves)
        {
            games.push_back(game);
        }

        return games;
    }

    int Number(const std::string& t_text)
    {
        int value{ 0 };

        for (const char c : t_text)
        {
            if (c < '0' || c > '9' || value > 100000000)
            {
                return 0;
            }

            value = value * 10 + (c - '0');
        }

        return value;
    }

    // "2026.12.30" and "18:04:05" (UTC) as seconds since 1970. 0 if there is no date.
    std::int64_t Seconds(const std::string& t_date, const std::string& t_time)
    {
        if (t_date.size() != 10)
        {
            return 0;
        }

        const std::chrono::year_month_day day{
            std::chrono::year{ Number(t_date.substr(0, 4)) },
            std::chrono::month{ static_cast<unsigned>(Number(t_date.substr(5, 2))) },
            std::chrono::day{ static_cast<unsigned>(Number(t_date.substr(8, 2))) }
        };

        if (!day.ok())
        {
            return 0;
        }

        std::int64_t seconds{ std::chrono::sys_seconds{ std::chrono::sys_days{ day } }.time_since_epoch().count() };

        if (t_time.size() >= 8)
        {
            seconds += Number(t_time.substr(0, 2)) * 3600 + Number(t_time.substr(3, 2)) * 60
                       + Number(t_time.substr(6, 2));
        }

        return seconds;
    }

    // The classes of chess.com: the time for 40 moves decides.
    std::string TimeClass(const std::string& t_control)
    {
        if (t_control.starts_with("1/"))
        {
            return "daily";
        }

        const std::size_t plus{ t_control.find('+') };
        const int base{ Number(t_control.substr(0, plus)) };

        if (base == 0)
        {
            return {};
        }

        const int total{ base + (plus == std::string::npos ? 0 : 40 * Number(t_control.substr(plus + 1))) };

        return total < 180 ? "bullet" : total < 600 ? "blitz" : "rapid";
    }

    // "Name won by resignation" as the code of the API.
    std::string EndReason(const std::string& t_termination)
    {
        const std::string text{ Lower(t_termination) };
        const auto has = [&](const char* t_word) { return text.find(t_word) != std::string::npos; };

        if (has("timeout vs")) return "timevsinsufficient";
        if (has("checkmate")) return "checkmated";
        if (has("resignation")) return "resigned";
        if (has("on time")) return "timeout";
        if (has("abandon")) return "abandoned";
        if (has("agreement")) return "agreed";
        if (has("repetition")) return "repetition";
        if (has("stalemate")) return "stalemate";
        if (has("insufficient")) return "insufficient";
        if (has("50")) return "50move";

        return {};
    }

    // The id is used as a file name (see analysis_path()): "https://www.chess.com/game/live/123" gives "live-123".
    std::string IdFor(const std::string& t_url, const std::string& t_pgn)
    {
        const std::size_t last{ t_url.rfind('/') };

        if (last == std::string::npos || last == 0 || last + 1 == t_url.size())
        {
            return "pgn-" + std::to_string(std::hash<std::string>{}(t_pgn));
        }

        const std::size_t before{ t_url.rfind('/', last - 1) };
        std::string id{ t_url.substr(before == std::string::npos ? 0 : before + 1) };
        std::ranges::replace_if(
            id, [](const unsigned char t_c) { return t_c >= 128 || std::isalnum(t_c) == 0; }, '-');

        return id.size() <= 60 ? id : "pgn-" + std::to_string(std::hash<std::string>{}(t_pgn));
    }

    std::optional<sg::chess::core::GameSummary> FromPgn(const std::string& t_pgn, const std::string& t_user)
    {
        sg::chess::core::GameSummary game;
        game.pgn = t_pgn;
        game.white = Tag(t_pgn, "White");
        game.black = Tag(t_pgn, "Black");
        game.moves = sg::chess::core::count_moves(t_pgn);

        const std::string variant{ Lower(Tag(t_pgn, "Variant")) };

        if (game.white.empty() || game.black.empty() || game.moves == 0
            || (!variant.empty() && variant != "standard"))
        {
            return std::nullopt;
        }

        game.whiteRating = Number(Tag(t_pgn, "WhiteElo"));
        game.blackRating = Number(Tag(t_pgn, "BlackElo"));
        game.result = Tag(t_pgn, "Result");
        game.timeControl = Tag(t_pgn, "TimeControl");
        game.timeClass = TimeClass(game.timeControl);
        game.eco = Tag(t_pgn, "ECO");
        game.opening = sg::chess::core::opening_from_url(Tag(t_pgn, "ECOUrl"));
        game.endReason = EndReason(Tag(t_pgn, "Termination"));

        game.endTime = Seconds(Tag(t_pgn, "EndDate"), Tag(t_pgn, "EndTime"));

        if (game.endTime == 0)
        {
            const std::string date{ Tag(t_pgn, "UTCDate") };
            game.endTime = Seconds(date.empty() ? Tag(t_pgn, "Date") : date, Tag(t_pgn, "UTCTime"));
        }

        game.url = Tag(t_pgn, "Link");

        if (game.url.empty() && Tag(t_pgn, "Site").starts_with("https://"))
        {
            game.url = Tag(t_pgn, "Site");
        }

        game.source = "chess.com";
        game.id = IdFor(game.url, t_pgn);

        if (Lower(game.white) == Lower(t_user))
        {
            game.userColor = sg::chess::core::Color::WHITE;
        }
        else if (Lower(game.black) == Lower(t_user))
        {
            game.userColor = sg::chess::core::Color::BLACK;
        }

        if (game.userColor)
        {
            game.outcome = sg::chess::core::outcome_for(game.result, *game.userColor);
        }

        return game;
    }
} // namespace

sg::chess::core::ImportedGames sg::chess::core::parse_import(const std::string& t_text, const std::string& t_user)
{
    ImportedGames result;

    // A byte order mark of an editor is not a part of the games.
    const std::string text{ t_text.starts_with("\xEF\xBB\xBF") ? t_text.substr(3) : t_text };
    const std::size_t first{ text.find_first_not_of(" \t\r\n") };

    if (first == std::string::npos)
    {
        return result;
    }

    if (text[first] == '{')
    {
        if (auto month{ parse_chesscom_month(text, t_user) })
        {
            result.games = std::move(month->games);
            result.skipped = month->skippedVariants + month->skippedBroken;
        }

        return result;
    }

    for (const std::string& pgn : SplitGames(text))
    {
        if (auto game{ FromPgn(pgn, t_user) })
        {
            result.games.push_back(std::move(*game));
        }
        else
        {
            ++result.skipped;
        }
    }

    return result;
}

bool sg::chess::core::store_import(const std::filesystem::path& t_userDir, const std::string& t_text)
{
    const std::filesystem::path folder{ t_userDir / FOLDER };
    const std::filesystem::path path{ folder / (std::to_string(std::hash<std::string>{}(t_text)) + ".txt") };
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);

    std::ofstream file{ path, std::ios::binary | std::ios::trunc };
    file << t_text;
    file.flush();

    return static_cast<bool>(file);
}

std::vector<sg::chess::core::GameSummary> sg::chess::core::load_imports(const std::filesystem::path& t_userDir,
                                                                        const std::string& t_user)
{
    std::vector<GameSummary> games;
    std::error_code ec;

    for (std::filesystem::directory_iterator it{ t_userDir / FOLDER, ec };
         !ec && it != std::filesystem::directory_iterator{}; it.increment(ec))
    {
        if (it->path().extension() != ".txt")
        {
            continue;
        }

        if (const auto text{ read_import_file(it->path()) })
        {
            ImportedGames imported{ parse_import(*text, t_user) };
            std::ranges::move(imported.games, std::back_inserter(games));
        }
    }

    return games;
}

std::optional<std::string> sg::chess::core::read_import_file(const std::filesystem::path& t_path)
{
    std::error_code ec;
    const std::uintmax_t size{ std::filesystem::file_size(t_path, ec) };

    if (ec || size > MAX_FILE_SIZE)
    {
        return std::nullopt;
    }

    std::ifstream file{ t_path, std::ios::binary };

    if (!file)
    {
        return std::nullopt;
    }

    return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
}
