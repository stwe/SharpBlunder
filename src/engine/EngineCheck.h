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

#include <future>
#include <optional>
#include <string>

namespace sg::chess::engine
{
    //-------------------------------------------------
    // EngineCheck
    //-------------------------------------------------

    /**
     * @brief The result of check_engine().
     */
    struct EngineCheck
    {
        bool ok{ false }; ///< The program started and spoke UCI
        std::string name; ///< The name that the engine gave, e.g. "Stockfish 17". Empty if not ok
    };

    /**
     * @brief Starts a program as a chess engine, asks it who it is and ends it again.
     *
     * It takes a moment if the program does not answer: it is ended after Engine::DEFAULT_HANDSHAKE_TIMEOUT.
     *
     * @param t_path The path or the name of the program.
     * @param t_defaultPlaces Whether the other place for Stockfish may be tried (see Engine). False for a path that
     *        the user typed: it must work as it is.
     *
     * @return ok and the name if it worked, otherwise a result that is not ok. This function does not throw.
     */
    [[nodiscard]] EngineCheck check_engine(const std::string& t_path, bool t_defaultPlaces) noexcept;

    //-------------------------------------------------
    // EngineCheckTask
    //-------------------------------------------------

    /**
     * @brief Runs check_engine() in the background, so that a window does not stand still while it waits.
     *
     * Use it from one thread: start, ask each frame, take the result.
     */
    class EngineCheckTask
    {
    public:
        /**
         * @brief Starts a check, unless one is running.
         *
         * @param t_path The path or the name of the program.
         * @param t_defaultPlaces See check_engine().
         *
         * @return True if the check was started.
         */
        bool Start(const std::string& t_path, bool t_defaultPlaces);

        /**
         * @brief Tells whether a check has been started and its result has not been taken.
         *
         * @return True while it is running and after it has finished, until Take().
         */
        [[nodiscard]] bool IsBusy() const noexcept;

        /**
         * @brief Takes the result if the check is done.
         *
         * @return The result, or std::nullopt if it is still running or there is none.
         */
        [[nodiscard]] std::optional<EngineCheck> Take();

    private:
        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        std::future<EngineCheck> m_future; ///< The check that is running. Not valid if there is none
    };
} // namespace sg::chess::engine
