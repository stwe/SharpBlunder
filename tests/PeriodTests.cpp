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

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include "Check.h"
#include "core/Period.h"

namespace
{
    constexpr std::int64_t DAY{ 86400 };
    constexpr std::int64_t NOW{ 1800000000 };

    void TestStart()
    {
        // The start is a whole number of days before now.
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::DAYS_7, NOW) == NOW - 7 * DAY);
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::DAYS_30, NOW) == NOW - 30 * DAY);
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::DAYS_90, NOW) == NOW - 90 * DAY);
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::YEAR, NOW) == NOW - 365 * DAY);

        // "All" has no start. A clock that is far too early never gives 0 (that would be "all") or less.
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::ALL, NOW) == 0);
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::DAYS_7, 0) == 1);
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::YEAR, 100 * DAY) == 1);
        CHECK(sg::chess::core::period_start(sg::chess::core::Period::ALL, 0) == 0);
    }

    void TestCodes()
    {
        CHECK(sg::chess::core::period_code(sg::chess::core::Period::DAYS_7) == "7d");
        CHECK(sg::chess::core::period_code(sg::chess::core::Period::DAYS_30) == "30d");
        CHECK(sg::chess::core::period_code(sg::chess::core::Period::DAYS_90) == "90d");
        CHECK(sg::chess::core::period_code(sg::chess::core::Period::YEAR) == "1y");
        CHECK(sg::chess::core::period_code(sg::chess::core::Period::ALL) == "all");

        // Every period can be read back from its code, and nothing else is read.
        for (const sg::chess::core::Period period : sg::chess::core::ALL_PERIODS)
        {
            CHECK(sg::chess::core::period_from_code(sg::chess::core::period_code(period)) == period);
        }

        CHECK(!sg::chess::core::period_from_code("").has_value());
        CHECK(!sg::chess::core::period_from_code("2y").has_value());
        CHECK(!sg::chess::core::period_from_code("ALL").has_value());
        CHECK(!sg::chess::core::period_from_code("7d ").has_value());
    }

    void TestOrder()
    {
        // The list of choices goes from short to long: the starts never get later.
        for (std::size_t i{ 1 }; i + 1 < sg::chess::core::ALL_PERIODS.size(); ++i)
        {
            CHECK(sg::chess::core::period_start(sg::chess::core::ALL_PERIODS[i - 1],
                                                NOW) > sg::chess::core::period_start(sg::chess::core::ALL_PERIODS[i],
                                                                                     NOW));
        }

        CHECK(sg::chess::core::ALL_PERIODS.back() == sg::chess::core::Period::ALL);
        CHECK(sg::chess::core::DEFAULT_PERIOD == sg::chess::core::Period::DAYS_90);
    }
} // namespace

int main()
{
    TestStart();
    TestCodes();
    TestOrder();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
