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

#include "core/Period.h"

namespace
{
    constexpr std::int64_t SECONDS_PER_DAY{ 86400 };

    // The length of the periods in days.
    constexpr int DAYS_OF_WEEK{ 7 };
    constexpr int DAYS_OF_MONTH{ 30 };
    constexpr int DAYS_OF_QUARTER{ 90 };
    constexpr int DAYS_OF_YEAR{ 365 };
} // namespace

std::int64_t sg::chess::core::period_start(const Period t_period, const std::int64_t t_now) noexcept
{
    int days{ 0 };

    switch (t_period)
    {
    case Period::DAYS_7:
        days = DAYS_OF_WEEK;
        break;
    case Period::DAYS_30:
        days = DAYS_OF_MONTH;
        break;
    case Period::DAYS_90:
        days = DAYS_OF_QUARTER;
        break;
    case Period::YEAR:
        days = DAYS_OF_YEAR;
        break;
    case Period::ALL:
        return 0;
    }

    // A clock that is wrong (before 1970 plus the period) must not give a start below 1: 0 would mean "everything".
    const std::int64_t start{ t_now - days * SECONDS_PER_DAY };

    return start > 0 ? start : 1;
}

std::string_view sg::chess::core::period_code(const Period t_period) noexcept
{
    switch (t_period)
    {
    case Period::DAYS_7:
        return "7d";
    case Period::DAYS_30:
        return "30d";
    case Period::DAYS_90:
        return "90d";
    case Period::YEAR:
        return "1y";
    case Period::ALL:
        return "all";
    }

    return "90d";
}

std::optional<sg::chess::core::Period> sg::chess::core::period_from_code(const std::string_view t_code) noexcept
{
    for (const Period period : ALL_PERIODS)
    {
        if (period_code(period) == t_code)
        {
            return period;
        }
    }

    return std::nullopt;
}
