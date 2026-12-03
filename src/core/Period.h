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
    // Period
    //-------------------------------------------------

    /**
     * @brief How far back the list of games reaches.
     */
    enum class Period : std::uint8_t
    {
        DAYS_7, ///< The last 7 days
        DAYS_30, ///< The last 30 days
        DAYS_90, ///< The last 90 days
        YEAR, ///< The last 365 days
        ALL ///< Everything that there is
    };

    /**
     * @brief All periods, from the shortest to the longest. The list of choices of the page is made from it.
     */
    inline constexpr std::array<Period, 5> ALL_PERIODS{ Period::DAYS_7, Period::DAYS_30, Period::DAYS_90,
                                                        Period::YEAR, Period::ALL };

    /**
     * @brief The period that is chosen if the user has not chosen one.
     */
    inline constexpr Period DEFAULT_PERIOD{ Period::DAYS_90 };

    /**
     * @brief Finds the moment that a period starts at.
     *
     * @param t_period The period.
     * @param t_now The current time in seconds since 1970.
     *
     * @return Seconds since 1970. A game that ended at this moment or later is inside the period. 0 for Period::ALL.
     */
    [[nodiscard]] std::int64_t period_start(Period t_period, std::int64_t t_now) noexcept;

    /**
     * @brief Gives the name of a period for the file of the settings.
     *
     * @param t_period The period.
     *
     * @return "7d", "30d", "90d", "1y" or "all". It does not change with the language.
     */
    [[nodiscard]] std::string_view period_code(Period t_period) noexcept;

    /**
     * @brief Reads the name of a period.
     *
     * @param t_code A text as period_code() gives it.
     *
     * @return The period, or std::nullopt if the text is none of them.
     */
    [[nodiscard]] std::optional<Period> period_from_code(std::string_view t_code) noexcept;
} // namespace sg::chess::core
