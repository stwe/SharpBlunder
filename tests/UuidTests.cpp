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

#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include "Check.h"
#include "core/Uuid.h"

namespace
{
    void TestMake()
    {
        const std::string uuid{ sg::chess::core::make_uuid() };

        CHECK(uuid.size() == 36);
        CHECK(sg::chess::core::is_uuid(uuid));
        CHECK(sg::chess::core::is_valid_id(uuid));

        // Version 4: the first digit of the third group is 4. Variant: the first digit of the fourth is 8, 9, a or b.
        CHECK(uuid[14] == '4');
        CHECK(std::string{ "89ab" }.find(uuid[19]) != std::string::npos);

        // The hyphens are where they belong.
        CHECK(uuid[8] == '-' && uuid[13] == '-' && uuid[18] == '-' && uuid[23] == '-');
    }

    void TestUnique()
    {
        std::set<std::string> seen;
        for (int i{ 0 }; i < 2000; ++i)
        {
            const std::string uuid{ sg::chess::core::make_uuid() };
            CHECK(sg::chess::core::is_uuid(uuid));
            seen.insert(uuid);
        }

        CHECK(seen.size() == 2000);

        // All digits are used: a generator that always gives the same digit would be a mistake.
        std::set<char> digits;
        for (const std::string& uuid : seen)
        {
            digits.insert(uuid.begin(), uuid.end());
        }

        CHECK(digits.size() == 17); // 0-9, a-f and the hyphen
    }

    void TestIsUuid()
    {
        CHECK(sg::chess::core::is_uuid("123e4567-e89b-42d3-a456-426614174000"));
        CHECK(!sg::chess::core::is_uuid("123E4567-E89B-42D3-A456-426614174000")); // upper case
        CHECK(!sg::chess::core::is_uuid("123e4567e89b42d3a456426614174000")); // no hyphens
        CHECK(!sg::chess::core::is_uuid("123e4567-e89b-42d3-a456-42661417400")); // too short
        CHECK(!sg::chess::core::is_uuid("123e4567-e89b-42d3-a456-42661417400g")); // not hexadecimal
        CHECK(!sg::chess::core::is_uuid("123e4567-e89b-42d3-a456-4266141740000")); // too long
        CHECK(!sg::chess::core::is_uuid(""));
    }

    void TestValidId()
    {
        CHECK(sg::chess::core::is_valid_id("a"));
        CHECK(sg::chess::core::is_valid_id("Phone_2-B"));
        CHECK(sg::chess::core::is_valid_id(std::string(64, 'x')));

        CHECK(!sg::chess::core::is_valid_id(""));
        CHECK(!sg::chess::core::is_valid_id(std::string(65, 'x')));
        CHECK(!sg::chess::core::is_valid_id("../x"));
        CHECK(!sg::chess::core::is_valid_id("a/b"));
        CHECK(!sg::chess::core::is_valid_id("a\\b"));
        CHECK(!sg::chess::core::is_valid_id("a.json"));
        CHECK(!sg::chess::core::is_valid_id("a b"));
        CHECK(!sg::chess::core::is_valid_id(std::string{ "a\0b", 3 }));
    }
} // namespace

int main()
{
    TestMake();
    TestUnique();
    TestIsUuid();
    TestValidId();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
