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

#include <cstdio>
#include <cstdlib>
#include <format>
#include "core/Assert.h"
#include "core/Log.h"

namespace
{
    // The part of a path that begins with "src/" or "tests/" (the last such place), or the whole path.
    std::string_view ShortPath(const std::string_view t_path)
    {
        std::size_t best{ std::string_view::npos };

        for (const std::string_view marker : { std::string_view{ "/src/" }, std::string_view{ "/tests/" } })
        {
            const std::size_t at{ t_path.rfind(marker) };

            if (at != std::string_view::npos && (best == std::string_view::npos || at > best))
            {
                best = at;
            }
        }

        return best == std::string_view::npos ? t_path : t_path.substr(best + 1);
    }
} // namespace

std::string sg::chess::core::assertion_message(const std::string_view t_condition, const std::string_view t_message,
                                               const std::string_view t_file, const int t_line,
                                               const std::string_view t_function)
{
    return std::format("Assertion failed: {} - {} (in {}, at {}:{})", t_condition, t_message, t_function,
                       ShortPath(t_file), t_line);
}

void sg::chess::core::assertion_failed(const std::string_view t_condition, const std::string_view t_message,
                                       const std::string_view t_file, const int t_line,
                                       const std::string_view t_function) noexcept
{
    try
    {
        const std::string text{ assertion_message(t_condition, t_message, t_file, t_line, t_function) };

        // To the log (written at once, CRITICAL) and to the console: the log may be off, or the file not made.
        Log::Write(Log::Level::CRITICAL, text);
        Log::Shutdown();
        std::fprintf(stderr, "%s\n", text.c_str());
    }
    catch (...)
    {
        std::fprintf(stderr, "Assertion failed (and its text could not be made)\n");
    }

    std::abort();
}
