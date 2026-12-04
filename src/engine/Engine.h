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

#include <chrono>
#include <cstdio>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <vector>

namespace sg::chess::engine
{
    //-------------------------------------------------
    // Engine
    //-------------------------------------------------

    /**
     * @brief A chess engine (Stockfish) running as a child process, spoken to via the UCI protocol.
     *
     * UCI is a text protocol: we write command lines to the engine's standard input
     * and read answer lines from its standard output.
     *
     * Reading blocks until the engine has answered. That is fine for short questions
     * (legal moves take a few milliseconds). A long running analysis reads in a thread of its own,
     * see Analyzer. Writing and reading may happen in different threads, but two threads must not
     * write or read at the same time.
     */
    class Engine
    {
    public:
        /**
         * @brief How long the engine may take to answer "uci". Stockfish needs a few milliseconds.
         */
        static constexpr std::chrono::milliseconds DEFAULT_HANDSHAKE_TIMEOUT{ 5000 };

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Starts the engine and performs the UCI handshake.
         *
         * The name is looked up in the PATH first. That finds Stockfish on Arch/CachyOS, where the package installs
         * it to /usr/bin. If the name cannot be found, "/usr/games/stockfish" is tried as well. That is where the
         * Debian/Ubuntu package installs it, and /usr/games is not in the PATH of every user.
         *
         * A program that starts but is no UCI engine (it waits for input and never says "uciok") is ended after
         * t_handshakeTimeout, so a wrong path cannot make the program hang.
         *
         * @param t_executable Name or path of the engine, e.g. "stockfish".
         * @param t_tryDefaultPlaces False: only t_executable is tried. This is for checking a path that the user
         *        typed: the other place must not hide a mistake.
         * @param t_handshakeTimeout How long to wait for the answer of the engine to "uci".
         *
         * @throws std::runtime_error If the engine cannot be started or does not answer.
         */
        explicit Engine(const std::string& t_executable, bool t_tryDefaultPlaces = true,
                        std::chrono::milliseconds t_handshakeTimeout = DEFAULT_HANDSHAKE_TIMEOUT);

        Engine(const Engine& t_other) = delete;
        Engine(Engine&& t_other) noexcept = delete;
        Engine& operator=(const Engine& t_other) = delete;
        Engine& operator=(Engine&& t_other) noexcept = delete;

        ~Engine() noexcept;

        //-------------------------------------------------
        // Communication
        //-------------------------------------------------

        /**
         * @brief Sends one command line to the engine.
         *
         * @param t_command The command without a line break, e.g. "isready".
         *
         * @throws std::runtime_error If the engine is no longer there.
         */
        void Send(std::string_view t_command) const;

        /**
         * @brief Reads lines from the engine until one starts with the given text.
         *
         * @param t_prefix The beginning of the line to wait for, e.g. "readyok".
         *
         * @return All lines read, including the last one that starts with the prefix.
         *
         * @throws std::runtime_error If the engine ends before such a line arrives.
         */
        [[nodiscard]] std::vector<std::string> ReadUntil(std::string_view t_prefix);

        /**
         * @brief Reads one line, without the line break. Blocks until a whole line has arrived.
         *
         * This is meant for a thread that does nothing else than reading, e.g. the one of the Analyzer.
         * Do not mix it with ReadUntil() on the same engine.
         *
         * @param t_line Receives the line.
         *
         * @return False if the engine's output has ended, e.g. after Terminate().
         */
        [[nodiscard]] bool ReadLine(std::string& t_line) const;

        //-------------------------------------------------
        // Shutdown
        //-------------------------------------------------

        /**
         * @brief Stops the engine process. A thread blocked in ReadLine() then gets the end of the output.
         *
         * The pipes stay open until the destructor, so the reading thread can be joined first. Safe to call more
         * than once.
         */
        void Terminate() noexcept;

        /**
         * @brief Gives the name that the engine reported when it started, e.g. "Stockfish 16".
         *
         * @return The name, or an empty text if the engine did not say one.
         */
        [[nodiscard]] const std::string& Name() const noexcept
        {
            return m_name;
        }

    private:
        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Stops the process and closes the pipes. Safe to call more than once.
         */
        void Shutdown() noexcept;

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        pid_t m_pid{ -1 };          ///< Process id of the engine
        std::string m_name; ///< The name of the engine from "id name"
        int m_writeFd{ -1 };        ///< Pipe to the engine's standard input
        FILE* m_reader{ nullptr };  ///< Pipe from the engine's standard output
    };
}
