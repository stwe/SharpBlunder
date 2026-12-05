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

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace sg::chess::core
{
    //-------------------------------------------------
    // Rgb
    //-------------------------------------------------

    /**
     * @brief A colour without opacity.
     */
    struct Rgb
    {
        std::uint8_t r{ 0 }; ///< Red
        std::uint8_t g{ 0 }; ///< Green
        std::uint8_t b{ 0 }; ///< Blue

        /**
         * @brief Compares two colours.
         *
         * @return True if all three parts are the same.
         */
        [[nodiscard]] bool operator==(const Rgb&) const = default;
    };

    //-------------------------------------------------
    // BoardTheme
    //-------------------------------------------------

    /**
     * @brief The colours of the squares of the board.
     */
    enum class BoardTheme : std::uint8_t
    {
        BROWN, ///< Brown and cream. The look of the program from the start
        GREEN, ///< Green and white
        BLUE, ///< Blue and white
        GRAY, ///< Gray
        PURPLE ///< Purple and white
    };

    /**
     * @brief All themes, in the order in which the settings page shows them.
     */
    inline constexpr std::array<BoardTheme, 5> ALL_BOARD_THEMES{ BoardTheme::BROWN, BoardTheme::GREEN,
                                                                 BoardTheme::BLUE, BoardTheme::GRAY,
                                                                 BoardTheme::PURPLE };

    /**
     * @brief The theme that is chosen if the user has not chosen one.
     */
    inline constexpr BoardTheme DEFAULT_BOARD_THEME{ BoardTheme::BROWN };

    /**
     * @brief The two colours of the squares of a theme.
     */
    struct BoardColors
    {
        Rgb light; ///< The light squares
        Rgb dark; ///< The dark squares (a1 is one of them)
    };

    /**
     * @brief Gives the colours of a theme.
     *
     * @param t_theme The theme.
     *
     * @return The colours of the light and of the dark squares.
     */
    [[nodiscard]] BoardColors board_colors(BoardTheme t_theme) noexcept;

    /**
     * @brief Gives the name of a theme for the file of the settings.
     *
     * @param t_theme The theme.
     *
     * @return "brown", "green", "blue", "gray" or "purple". It does not change with the language.
     */
    [[nodiscard]] std::string_view board_theme_code(BoardTheme t_theme) noexcept;

    /**
     * @brief Reads the name of a theme.
     *
     * @param t_code A text as board_theme_code() gives it.
     *
     * @return The theme, or std::nullopt if the text is none of them.
     */
    [[nodiscard]] std::optional<BoardTheme> board_theme_from_code(std::string_view t_code) noexcept;
} // namespace sg::chess::core
