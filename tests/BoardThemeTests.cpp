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

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <tuple>
#include "Check.h"
#include "core/BoardTheme.h"

namespace
{
    // The relative luminance of a colour as WCAG defines it (sRGB, 0 = black, 1 = white).
    double Luminance(const sg::chess::core::Rgb& t_color)
    {
        const auto channel = [](const unsigned char t_value)
        {
            const double c{ t_value / 255.0 };

            return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        };

        return 0.2126 * channel(t_color.r) + 0.7152 * channel(t_color.g) + 0.0722 * channel(t_color.b);
    }

    void TestDefault()
    {
        // The look of the program from the start must not change.
        CHECK(sg::chess::core::DEFAULT_BOARD_THEME == sg::chess::core::BoardTheme::BROWN);
        CHECK(sg::chess::core::board_colors(sg::chess::core::BoardTheme::BROWN).light
              == (sg::chess::core::Rgb{ 240, 217, 181 }));
        CHECK(sg::chess::core::board_colors(sg::chess::core::BoardTheme::BROWN).dark
              == (sg::chess::core::Rgb{ 181, 136, 99 }));
        CHECK(sg::chess::core::ALL_BOARD_THEMES.front() == sg::chess::core::DEFAULT_BOARD_THEME);
    }

    void TestColors()
    {
        std::set<std::tuple<int, int, int>> seen;

        for (const sg::chess::core::BoardTheme theme : sg::chess::core::ALL_BOARD_THEMES)
        {
            const sg::chess::core::BoardColors colors{ sg::chess::core::board_colors(theme) };
            const double light{ Luminance(colors.light) };
            const double dark{ Luminance(colors.dark) };

            // The light squares are lighter, and the contrast is as good as the one of the brown board (2.29).
            CHECK(light > dark);
            CHECK((light + 0.05) / (dark + 0.05) > 2.2);

            // No two themes share a colour: the choice would show the same square twice.
            CHECK(seen.insert({ colors.light.r, colors.light.g, colors.light.b }).second);
            CHECK(seen.insert({ colors.dark.r, colors.dark.g, colors.dark.b }).second);
        }

        CHECK(seen.size() == sg::chess::core::ALL_BOARD_THEMES.size() * 2);

        // The green and the blue board have a green and a blue dark square: the name says what it looks like.
        const sg::chess::core::Rgb green{ sg::chess::core::board_colors(sg::chess::core::BoardTheme::GREEN).dark };
        CHECK(green.g > green.r && green.g > green.b);
        const sg::chess::core::Rgb blue{ sg::chess::core::board_colors(sg::chess::core::BoardTheme::BLUE).dark };
        CHECK(blue.b > blue.r && blue.b > blue.g);
        const sg::chess::core::Rgb gray{ sg::chess::core::board_colors(sg::chess::core::BoardTheme::GRAY).dark };
        CHECK(gray.r == gray.g && gray.g == gray.b);
        const sg::chess::core::Rgb purple{ sg::chess::core::board_colors(sg::chess::core::BoardTheme::PURPLE).dark };
        CHECK(purple.b > purple.g && purple.r > purple.g);
    }

    void TestCodes()
    {
        CHECK(sg::chess::core::board_theme_code(sg::chess::core::BoardTheme::BROWN) == "brown");
        CHECK(sg::chess::core::board_theme_code(sg::chess::core::BoardTheme::GREEN) == "green");
        CHECK(sg::chess::core::board_theme_code(sg::chess::core::BoardTheme::BLUE) == "blue");
        CHECK(sg::chess::core::board_theme_code(sg::chess::core::BoardTheme::GRAY) == "gray");
        CHECK(sg::chess::core::board_theme_code(sg::chess::core::BoardTheme::PURPLE) == "purple");

        // Every theme is read back from its code, and nothing else is read.
        for (const sg::chess::core::BoardTheme theme : sg::chess::core::ALL_BOARD_THEMES)
        {
            CHECK(sg::chess::core::board_theme_from_code(sg::chess::core::board_theme_code(theme)) == theme);
        }

        CHECK(!sg::chess::core::board_theme_from_code("").has_value());
        CHECK(!sg::chess::core::board_theme_from_code("Green").has_value());
        CHECK(!sg::chess::core::board_theme_from_code("grey").has_value());
        CHECK(!sg::chess::core::board_theme_from_code("green ").has_value());
    }
} // namespace

int main()
{
    TestDefault();
    TestColors();
    TestCodes();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
