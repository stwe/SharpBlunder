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

#include <cstddef>
#include <string>
#include <string_view>

namespace sg::chess::core
{
    //-------------------------------------------------
    // Constants
    //-------------------------------------------------

    /**
     * @brief The longest id that is accepted. A UUID has 36 characters, so there is room for other kinds of ids.
     */
    inline constexpr std::size_t MAX_ID_LENGTH{ 64 };

    //-------------------------------------------------
    // Ids
    //-------------------------------------------------

    /**
     * @brief Makes a new random UUID (version 4), written in lower case: "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx".
     *
     * It names repertoires, moves and devices. The numbers come from a random generator that is seeded by the system.
     * They are unique for all practical purposes, but not secret: they must not be used as a key or a password.
     *
     * @return The UUID.
     */
    [[nodiscard]] std::string make_uuid();

    /**
     * @brief Tells whether a text may be used as an id, in a file name as well.
     *
     * An id has 1 to MAX_ID_LENGTH letters, digits, hyphens and underscores. There is no dot and no slash, so an id
     * from a file can never lead out of the folder it is used in.
     *
     * @param t_id The text.
     *
     * @return True if the text is a valid id.
     */
    [[nodiscard]] bool is_valid_id(std::string_view t_id) noexcept;

    /**
     * @brief Tells whether a text is a UUID as make_uuid() writes it (36 characters, lower case hexadecimal).
     *
     * @param t_text The text.
     *
     * @return True if the text has that form.
     */
    [[nodiscard]] bool is_uuid(std::string_view t_text) noexcept;
}
