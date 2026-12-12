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

#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <vector>
#include "core/Log.h"

namespace
{
    // The logger lives from Init() to Shutdown(). The pointer is what the threads use, the owner keeps it alive.
    std::shared_ptr<spdlog::logger> g_owner;
    std::atomic<spdlog::logger*> g_logger{ nullptr };
    std::atomic<int> g_level{ static_cast<int>(sg::chess::core::Log::Level::OFF) };

    // One line: time with milliseconds, level, thread, text.
    constexpr const char* PATTERN{ "[%Y-%m-%d %H:%M:%S.%e] [%l] [%t] %v" };

    spdlog::level::level_enum ToSpdlog(const sg::chess::core::Log::Level t_level)
    {
        switch (t_level)
        {
        case sg::chess::core::Log::Level::TRACE:
            return spdlog::level::trace;
        case sg::chess::core::Log::Level::DEBUG:
            return spdlog::level::debug;
        case sg::chess::core::Log::Level::INFO:
            return spdlog::level::info;
        case sg::chess::core::Log::Level::WARN:
            return spdlog::level::warn;
        case sg::chess::core::Log::Level::ERROR:
            return spdlog::level::err;
        case sg::chess::core::Log::Level::CRITICAL:
            return spdlog::level::critical;
        case sg::chess::core::Log::Level::OFF:
            return spdlog::level::off;
        }

        return spdlog::level::off;
    }

    std::string Lower(const std::string_view t_text)
    {
        std::string text{ t_text };
        std::ranges::transform(text, text.begin(), [](const unsigned char t_c) { return std::tolower(t_c); });

        return text;
    }
} // namespace

//-------------------------------------------------
// Start and end
//-------------------------------------------------

std::optional<std::string> sg::chess::core::Log::Init(const Options& t_options)
{
    Shutdown();

    std::optional<std::string> problem;
    std::vector<spdlog::sink_ptr> sinks;

    if (!t_options.file.empty())
    {
        // spdlog counts the older files only, so one is taken off: maxFiles is the number with the current one.
        try
        {
            sinks.push_back(std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                t_options.file.string(), t_options.maxFileBytes, std::max<std::size_t>(1, t_options.maxFiles) - 1));
        }
        catch (const std::exception& e)
        {
            problem = "The log file '" + t_options.file.string() + "' cannot be written: " + e.what();
        }
    }

    if (t_options.console)
    {
        sinks.push_back(std::make_shared<spdlog::sinks::stderr_color_sink_mt>());
    }

    if (sinks.empty() || t_options.level == Level::OFF)
    {
        return problem;
    }

    try
    {
        g_owner = std::make_shared<spdlog::logger>("sharpblunder", sinks.begin(), sinks.end());
        g_owner->set_level(spdlog::level::trace); // the level is checked in IsEnabled(), before the text is made
        g_owner->set_pattern(PATTERN);

        // A developer who asked for details wants every line to be in the file after a crash. At the usual levels
        // INFO and above are written at once, and the lines of lower levels (there are none) are not waited for.
        g_owner->flush_on(t_options.level <= Level::DEBUG ? ToSpdlog(t_options.level) : spdlog::level::info);
    }
    catch (const std::exception& e)
    {
        g_owner.reset();

        return "The log cannot be started: " + std::string{ e.what() };
    }

    g_level = static_cast<int>(t_options.level);
    g_logger = g_owner.get();

    return problem;
}

void sg::chess::core::Log::Shutdown() noexcept
{
    g_logger = nullptr;
    g_level = static_cast<int>(Level::OFF);

    try
    {
        if (g_owner)
        {
            g_owner->flush();
        }
    }
    catch (...)
    {
        // Nothing can be done about it, and it is the end of the log anyway.
    }

    g_owner.reset();
}

//-------------------------------------------------
// Levels
//-------------------------------------------------

std::optional<sg::chess::core::Log::Level> sg::chess::core::Log::LevelFromText(const std::string_view t_text) noexcept
{
    try
    {
        const std::string text{ Lower(t_text) };

        if (text == "trace")
        {
            return Level::TRACE;
        }

        if (text == "debug")
        {
            return Level::DEBUG;
        }

        if (text == "info")
        {
            return Level::INFO;
        }

        if (text == "warn" || text == "warning")
        {
            return Level::WARN;
        }

        if (text == "error")
        {
            return Level::ERROR;
        }

        if (text == "critical")
        {
            return Level::CRITICAL;
        }

        if (text == "off")
        {
            return Level::OFF;
        }
    }
    catch (...)
    {
        // No memory: the text is not read.
    }

    return std::nullopt;
}

std::string_view sg::chess::core::Log::LevelName(const Level t_level) noexcept
{
    switch (t_level)
    {
    case Level::TRACE:
        return "trace";
    case Level::DEBUG:
        return "debug";
    case Level::INFO:
        return "info";
    case Level::WARN:
        return "warning";
    case Level::ERROR:
        return "error";
    case Level::CRITICAL:
        return "critical";
    case Level::OFF:
        return "off";
    }

    return "off";
}

sg::chess::core::Log::Level sg::chess::core::Log::LevelFromEnvironment(const Level t_fallback) noexcept
{
    const char* value{ std::getenv("SHARPBLUNDER_LOG") };

    if (value == nullptr)
    {
        return t_fallback;
    }

    return LevelFromText(value).value_or(t_fallback);
}

bool sg::chess::core::Log::IsEnabled(const Level t_level) noexcept
{
    const int level{ g_level.load(std::memory_order_relaxed) };

    return level < static_cast<int>(Level::OFF) && static_cast<int>(t_level) >= level;
}

bool sg::chess::core::Log::ConsoleIsTerminal() noexcept
{
    return isatty(STDERR_FILENO) != 0;
}

//-------------------------------------------------
// Messages
//-------------------------------------------------

void sg::chess::core::Log::Write(const Level t_level, const std::string_view t_text) noexcept
{
    if (!IsEnabled(t_level))
    {
        return;
    }

    spdlog::logger* logger{ g_logger.load() };

    if (logger == nullptr)
    {
        return;
    }

    try
    {
        logger->log(ToSpdlog(t_level), std::string_view{ Clean(t_text) });
    }
    catch (...)
    {
        // A log that fails must not stop the program.
    }
}

std::string sg::chess::core::Log::Clean(const std::string_view t_text)
{
    constexpr std::string_view ELLIPSIS{ "..." };

    std::string text;
    text.reserve(std::min(t_text.size(), MAX_MESSAGE_BYTES + ELLIPSIS.size()));

    for (const char c : t_text)
    {
        const auto byte{ static_cast<unsigned char>(c) };
        text += (byte < 0x20 && c != '\t') || byte == 0x7F ? '?' : c;
    }

    if (text.size() > MAX_MESSAGE_BYTES)
    {
        // Not in the middle of a character: a byte 10xxxxxx continues one that began before.
        std::size_t end{ MAX_MESSAGE_BYTES };

        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
        {
            --end;
        }

        text.resize(end);
        text += ELLIPSIS;
    }

    return text;
}

//-------------------------------------------------
// Where
//-------------------------------------------------

std::filesystem::path sg::chess::core::Log::FilePath(const std::filesystem::path& t_dataDir)
{
    return t_dataDir / "logs" / "sharpblunder.log";
}
