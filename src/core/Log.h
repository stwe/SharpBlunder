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

#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace sg::chess::core
{
    //-------------------------------------------------
    // Log
    //-------------------------------------------------

    /**
     * @brief The log of the program: a file, and the console if there is one.
     *
     * The library behind it (spdlog) is used in Log.cpp only, no other file knows it. A message is written like this:
     *
     * @code
     * Log::Info("Fetched {} games of {} in {} ms", count, user, milliseconds);
     * @endcode
     *
     * The format is the one of std::format and is checked when the program is compiled. A message that is below the
     * level is not even formatted, so a call costs next to nothing when it is off. Before Init() every call does
     * nothing: the tests, which never call Init(), write no files.
     *
     * What belongs in the log: what the program does with the outside (the network, files and folders, the engine
     * process), and every error that was handled. What does not: moves, positions, the content of PGN files and
     * answers of servers, and never anything in a loop that runs for every frame or every position.
     *
     * A message is cut to a line: control characters (a new line in a name that a user typed, say) are replaced, and a
     * very long text is shortened, so that nobody can write fake lines into the file.
     *
     * Calls are thread safe. Init() and Shutdown() are for the start and the end of the program, when no other thread
     * is running.
     */
    class Log
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief How important a message is. A message is written if its level is at least the level that is set.
         */
        enum class Level : int
        {
            TRACE, ///< Every detail, e.g. the lines of the engine. Only for a look at a problem
            DEBUG, ///< What a developer wants to know: every request to a server, every folder
            INFO, ///< What happened: the program started, the games were fetched
            WARN, ///< Something is wrong, but the program went on: a file was broken, a server was slow
            ERROR, ///< Something failed
            CRITICAL, ///< The program cannot go on
            OFF ///< Nothing is written
        };

        /**
         * @brief What Init() needs to know.
         */
        struct Options
        {
            std::filesystem::path file; ///< The log file. Empty: no file. Folders on the way are made
            Level level{ DefaultLevel() }; ///< Messages below this level are dropped
            bool console{ false }; ///< Also write to the console (stderr), in colours
            std::size_t maxFileBytes{ 1024 * 1024 }; ///< The size at which the file is renamed and a new one is begun
            std::size_t maxFiles{ 3 }; ///< Files kept, the log file and the older ones together (at least 1)
        };

        //-------------------------------------------------
        // Start and end
        //-------------------------------------------------

        /**
         * @brief Starts the log.
         *
         * If the file cannot be made (a folder that may not be written to, a full disk), the log goes on without it,
         * with the console if that was asked for. The program must start anyway.
         *
         * @param t_options What to write where.
         *
         * @return std::nullopt if everything works, or what went wrong, in English. It is not written to the log
         *         itself, so the caller says it (e.g. on the console).
         */
        static std::optional<std::string> Init(const Options& t_options);

        /**
         * @brief Writes what is still in the buffers and stops the log. Calls after it do nothing. It can be started
         *        again with Init().
         */
        static void Shutdown() noexcept;

        //-------------------------------------------------
        // Levels
        //-------------------------------------------------

        /**
         * @brief Gives the level of this build: DEBUG in a debug build (SB_DEBUG_BUILD), otherwise INFO.
         *
         * @return The level.
         */
        [[nodiscard]] static constexpr Level DefaultLevel() noexcept
        {
#if defined(SB_DEBUG_BUILD)
            return Level::DEBUG;
#else
            return Level::INFO;
#endif
        }

        /**
         * @brief Reads the name of a level.
         *
         * @param t_text "trace", "debug", "info", "warn" (or "warning"), "error", "critical" or "off", in lower or
         *        upper case.
         *
         * @return The level, or std::nullopt if the text is none of them.
         */
        [[nodiscard]] static std::optional<Level> LevelFromText(std::string_view t_text) noexcept;

        /**
         * @brief Gives the name of a level, as it stands in the file: "info", "warning" and so on.
         *
         * @param t_level The level.
         *
         * @return The name.
         */
        [[nodiscard]] static std::string_view LevelName(Level t_level) noexcept;

        /**
         * @brief Reads the environment variable SHARPBLUNDER_LOG, so that a user can ask for a more talkative log
         *        without another build.
         *
         * @param t_fallback The level for the case that the variable is not set or is none of the names.
         *
         * @return The level from the variable, or t_fallback.
         */
        [[nodiscard]] static Level LevelFromEnvironment(Level t_fallback) noexcept;

        /**
         * @brief Tells whether a message of a level would be written.
         *
         * @param t_level The level.
         *
         * @return True after Init(), if t_level is at least the level that is set.
         */
        [[nodiscard]] static bool IsEnabled(Level t_level) noexcept;

        /**
         * @brief Tells whether the console (stderr) is a terminal, i.e. whether somebody can read what goes to it.
         *
         * @return True if it is.
         */
        [[nodiscard]] static bool ConsoleIsTerminal() noexcept;

        //-------------------------------------------------
        // Messages
        //-------------------------------------------------

        /**
         * @brief Writes a message of the level TRACE.
         *
         * @param t_format The format, as for std::format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Trace(std::format_string<Args...> t_format, Args&&... t_args)
        {
            Message(Level::TRACE, t_format, std::forward<Args>(t_args)...);
        }

        /**
         * @brief Writes a message of the level DEBUG. See Trace() for the parameters.
         *
         * @param t_format The format, as for std::format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Debug(std::format_string<Args...> t_format, Args&&... t_args)
        {
            Message(Level::DEBUG, t_format, std::forward<Args>(t_args)...);
        }

        /**
         * @brief Writes a message of the level INFO. See Trace() for the parameters.
         *
         * @param t_format The format, as for std::format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Info(std::format_string<Args...> t_format, Args&&... t_args)
        {
            Message(Level::INFO, t_format, std::forward<Args>(t_args)...);
        }

        /**
         * @brief Writes a message of the level WARN. See Trace() for the parameters.
         *
         * @param t_format The format, as for std::format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Warn(std::format_string<Args...> t_format, Args&&... t_args)
        {
            Message(Level::WARN, t_format, std::forward<Args>(t_args)...);
        }

        /**
         * @brief Writes a message of the level ERROR. See Trace() for the parameters.
         *
         * @param t_format The format, as for std::format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Error(std::format_string<Args...> t_format, Args&&... t_args)
        {
            Message(Level::ERROR, t_format, std::forward<Args>(t_args)...);
        }

        /**
         * @brief Writes a message of the level CRITICAL. See Trace() for the parameters.
         *
         * @param t_format The format, as for std::format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Critical(std::format_string<Args...> t_format, Args&&... t_args)
        {
            Message(Level::CRITICAL, t_format, std::forward<Args>(t_args)...);
        }

        /**
         * @brief Writes a text as it is (after it was made safe, see Clean()). The level is checked here, too.
         *
         * @param t_level The level.
         * @param t_text The text.
         */
        static void Write(Level t_level, std::string_view t_text) noexcept;

        /**
         * @brief Makes a text safe for one line of the file: control characters become '?' (a tab stays), and a text
         *        longer than MAX_MESSAGE_BYTES is cut (at the border of a character) and ends with "...".
         *
         * @param t_text The text.
         *
         * @return The text for the file.
         */
        [[nodiscard]] static std::string Clean(std::string_view t_text);

        /**
         * @brief The longest message that is written, in bytes.
         */
        static constexpr std::size_t MAX_MESSAGE_BYTES{ 2000 };

        //-------------------------------------------------
        // Where
        //-------------------------------------------------

        /**
         * @brief Gives the path of the log file in the data folder: "logs/sharpblunder.log".
         *
         * @param t_dataDir The data folder, see data_dir().
         *
         * @return The path. The folder "logs" is made by Init().
         */
        [[nodiscard]] static std::filesystem::path FilePath(const std::filesystem::path& t_dataDir);

    private:
        /**
         * @brief Formats and writes a message if its level is on. It never throws: a log must not stop the program.
         *
         * @param t_level The level.
         * @param t_format The format.
         * @param t_args The values.
         */
        template <typename... Args>
        static void Message(const Level t_level, std::format_string<Args...> t_format, Args&&... t_args)
        {
            if (!IsEnabled(t_level))
            {
                return;
            }

            try
            {
                Write(t_level, std::format(t_format, std::forward<Args>(t_args)...));
            }
            catch (...)
            {
                // A value that cannot be formatted or no memory: the message is lost, the program goes on.
            }
        }
    };
} // namespace sg::chess::core
