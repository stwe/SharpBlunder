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

#include "core/BoardTheme.h"

sg::chess::core::BoardColors sg::chess::core::board_colors(const BoardTheme t_theme) noexcept
{
    switch (t_theme)
    {
    case BoardTheme::BROWN:
        return { { 240, 217, 181 }, { 181, 136, 99 } };
    case BoardTheme::GREEN:
        return { { 234, 236, 214 }, { 110, 143, 86 } };
    case BoardTheme::BLUE:
        return { { 226, 232, 238 }, { 120, 150, 180 } };
    case BoardTheme::GRAY:
        return { { 224, 224, 224 }, { 140, 140, 140 } };
    case BoardTheme::PURPLE:
        return { { 236, 228, 240 }, { 148, 124, 170 } };
    }

    return board_colors(DEFAULT_BOARD_THEME);
}

std::string_view sg::chess::core::board_theme_code(const BoardTheme t_theme) noexcept
{
    switch (t_theme)
    {
    case BoardTheme::BROWN:
        return "brown";
    case BoardTheme::GREEN:
        return "green";
    case BoardTheme::BLUE:
        return "blue";
    case BoardTheme::GRAY:
        return "gray";
    case BoardTheme::PURPLE:
        return "purple";
    }

    return "brown";
}

std::optional<sg::chess::core::BoardTheme> sg::chess::core::board_theme_from_code(
    const std::string_view t_code) noexcept
{
    for (const BoardTheme theme : ALL_BOARD_THEMES)
    {
        if (board_theme_code(theme) == t_code)
        {
            return theme;
        }
    }

    return std::nullopt;
}
