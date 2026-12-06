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

#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <ranges>
#include <system_error>
#include "core/Log.h"
#include "core/Util.h"

namespace
{
    // The folder for the games and the settings of the user. It is not hidden, because the user works with the files.
    constexpr const char* DATA_DIR_NAME{ "SharpBlunder" };
} // namespace

//-------------------------------------------------
// Utils
//-------------------------------------------------

std::string sg::chess::core::stockfish_path(const int t_argc, char** t_argv, const std::string& t_configured)
{
    if (t_argc > 1 && *t_argv[1] != '\0')
    {
        return t_argv[1];
    }

    if (const char* env = std::getenv("STOCKFISH"); env && *env != '\0')
    {
        return env;
    }

    if (!t_configured.empty())
    {
        return t_configured;
    }

    return "stockfish";
}

std::filesystem::path sg::chess::core::data_dir()
{
    const char* home{ std::getenv("HOME") };

    return data_dir_in(home ? home : ".");
}

std::filesystem::path sg::chess::core::data_dir_in(const std::filesystem::path& t_home)
{
    const std::filesystem::path dir{ t_home / DATA_DIR_NAME };

    // If the directory cannot be made, the program goes on: saving a file will then report the problem.
    std::error_code ec;

    if (std::filesystem::create_directories(dir, ec))
    {
        Log::Info("Data folder {} was made", dir.string());
    }
    else if (ec)
    {
        Log::Error("Data folder {} cannot be made: {}", dir.string(), ec.message());
    }

    return dir;
}

std::string sg::chess::core::format_local_time(const std::string& t_format)
{
    const std::time_t now{ std::time(nullptr) };

    std::tm local{};
    localtime_r(&now, &local);

    char text[128];
    const std::size_t length{ std::strftime(text, sizeof text, t_format.c_str(), &local) };

    return std::string{ text, length };
}

std::vector<std::string> sg::chess::core::split_str(std::string_view t_s, char t_d)
{
    return t_s
        | std::views::split(t_d)
        | std::views::transform([](auto&& t_part) {
              return std::string(t_part.begin(), t_part.end());
          })
        | std::ranges::to<std::vector<std::string>>();
}

std::string sg::chess::core::join_moves(const std::vector<std::string>& t_moves)
{
    return t_moves
        | std::views::join_with(MOVE_SEPARATOR)
        | std::ranges::to<std::string>();
}

std::optional<std::string> sg::chess::core::write_text_file_atomic(const std::filesystem::path& t_path,
                                                                   const std::string& t_text)
{
    std::error_code ec;

    if (t_path.has_parent_path())
    {
        std::filesystem::create_directories(t_path.parent_path(), ec);
    }

    std::filesystem::path temporary{ t_path };
    temporary += ".tmp";

    {
        std::ofstream file{ temporary, std::ios::binary | std::ios::trunc };
        file << t_text;
        file.flush();

        if (!file)
        {
            std::filesystem::remove(temporary, ec);
            Log::Error("File: cannot write {}", temporary.string());

            return "The file cannot be written: " + temporary.string();
        }
    }

    std::filesystem::rename(temporary, t_path, ec);

    if (ec)
    {
        Log::Error("File: cannot replace {}: {}", t_path.string(), ec.message());
        std::filesystem::remove(temporary, ec);

        return "The file cannot be replaced: " + t_path.string();
    }

    return std::nullopt;
}

std::optional<std::string> sg::chess::core::read_text_file(const std::filesystem::path& t_path)
{
    std::error_code ec;

    if (!std::filesystem::is_regular_file(t_path, ec))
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
