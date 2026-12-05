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

#include <string>
#include <string_view>

namespace sg::chess::core
{
    //-------------------------------------------------
    // Assertion
    //-------------------------------------------------

    /**
     * @brief Builds the text for a failed assertion: "Assertion failed: <condition> - <message> (in <function>, at
     *        <file>:<line>)". The file is shortened to the part that begins with "src/" or "tests/", so the text does
     *        not depend on where the program was built.
     *
     * @param t_condition The condition as text.
     * @param t_message What the programmer says about it.
     * @param t_file The path of the source file.
     * @param t_line The line.
     * @param t_function The function.
     *
     * @return The text.
     */
    [[nodiscard]] std::string assertion_message(std::string_view t_condition, std::string_view t_message,
                                                std::string_view t_file, int t_line, std::string_view t_function);

    /**
     * @brief Reports a failed assertion and ends the program. It is called by SB_ASSERT and by nothing else.
     *
     * The text goes to the log (level CRITICAL, written to the file at once) and to stderr, because the log may be off.
     * Then the program is ended with std::abort(), so a debugger stops here and a core file is made.
     *
     * @param t_condition The condition as text.
     * @param t_message What the programmer says about it.
     * @param t_file The path of the source file.
     * @param t_line The line.
     * @param t_function The function.
     */
    [[noreturn]] void assertion_failed(std::string_view t_condition, std::string_view t_message,
                                       std::string_view t_file, int t_line, std::string_view t_function) noexcept;
} // namespace sg::chess::core

//-------------------------------------------------
// SB_ASSERT
//-------------------------------------------------

/**
 * @def SB_ASSERT(t_condition, t_message)
 *
 * @brief Checks something that must be true in a correct program, in a debug build only.
 *
 * In a debug build (SB_DEBUG_BUILD, see CMakeLists.txt) a condition that is false reports the place and ends the
 * program (see sg::chess::core::assertion_failed()). In every other build the macro is empty: the condition is NOT
 * evaluated, so it must have no side effect (no ++i, no function that changes something), and it costs nothing. It is
 * still compiled, so a variable that is only used in an assertion does not give a warning, and a mistake in it is
 * found in every build.
 *
 * It is for mistakes of the programmer: an index that cannot be outside the board, a pointer that the owner has to
 * keep valid. It is not for what can happen in a working program: no network, a file that is missing, a name that a
 * user typed. That is handled, and written to the log.
 *
 * @code
 * SB_ASSERT(index < m_squares.size(), "index of the square");
 * @endcode
 *
 * @param t_condition What must be true.
 * @param t_message A few words on what it is about. A string literal or a std::string_view.
 */
#if defined(SB_DEBUG_BUILD)
#define SB_ASSERT(t_condition, t_message)                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!static_cast<bool>(t_condition)) [[unlikely]]                                                              \
        {                                                                                                              \
            ::sg::chess::core::assertion_failed(#t_condition, (t_message), __FILE__, __LINE__, __func__);              \
        }                                                                                                              \
    } while (false)
#else
#define SB_ASSERT(t_condition, t_message)                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        static_cast<void>(sizeof(static_cast<bool>(t_condition)));                                                     \
        static_cast<void>(sizeof(t_message));                                                                          \
    } while (false)
#endif
