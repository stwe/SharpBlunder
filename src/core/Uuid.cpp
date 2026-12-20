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

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include "core/Uuid.h"

namespace
{
    // The number of random numbers that seed the generator. A single number would give only 32 bits of variety.
    constexpr std::size_t SEED_WORDS{ 8 };

    constexpr std::size_t UUID_LENGTH{ 36 };
    constexpr std::array<std::size_t, 4> UUID_HYPHENS{ 8, 13, 18, 23 };

    // One generator for each thread, so no lock is needed.
    std::mt19937_64& Generator()
    {
        thread_local std::mt19937_64 generator{ []
                                                {
                                                    std::random_device device;
                                                    std::array<std::uint32_t, SEED_WORDS> words{};
                                                    for (std::uint32_t& word : words)
                                                    {
                                                        word = device();
                                                    }

                                                    std::seed_seq seed(words.begin(), words.end());

                                                    return std::mt19937_64{ seed };
                                                }() };

        return generator;
    }

    bool IsLowerHex(const char t_c) noexcept
    {
        return (t_c >= '0' && t_c <= '9') || (t_c >= 'a' && t_c <= 'f');
    }
} // namespace

//-------------------------------------------------
// Ids
//-------------------------------------------------

std::string sg::chess::core::make_uuid()
{
    constexpr std::uint64_t VERSION_MASK{ 0xFFFFFFFFFFFF0FFFULL };
    constexpr std::uint64_t VERSION_4{ 0x0000000000004000ULL };
    constexpr std::uint64_t VARIANT_MASK{ 0x3FFFFFFFFFFFFFFFULL };
    constexpr std::uint64_t VARIANT_RFC{ 0x8000000000000000ULL };

    std::uint64_t high{ Generator()() };
    std::uint64_t low{ Generator()() };

    high = (high & VERSION_MASK) | VERSION_4;
    low = (low & VARIANT_MASK) | VARIANT_RFC;

    constexpr const char* DIGITS{ "0123456789abcdef" };

    std::string text;
    text.reserve(UUID_LENGTH);

    // The 32 digits are the 16 nibbles of "high" followed by those of "low". The hyphens go in between.
    for (std::size_t i{ 0 }; i < 32; ++i)
    {
        if (i == 8 || i == 12 || i == 16 || i == 20)
        {
            text.push_back('-');
        }

        const std::uint64_t word{ i < 16 ? high : low };
        const unsigned shift{ static_cast<unsigned>(60 - 4 * (i % 16)) };

        text.push_back(DIGITS[(word >> shift) & 0xF]);
    }

    return text;
}

bool sg::chess::core::is_valid_id(const std::string_view t_id) noexcept
{
    if (t_id.empty() || t_id.size() > MAX_ID_LENGTH)
    {
        return false;
    }

    return std::ranges::all_of(t_id, [](const char t_c)
                               { return (t_c >= '0' && t_c <= '9') || (t_c >= 'a' && t_c <= 'z')
                                        || (t_c >= 'A' && t_c <= 'Z') || t_c == '-' || t_c == '_'; });
}

bool sg::chess::core::is_uuid(const std::string_view t_text) noexcept
{
    if (t_text.size() != UUID_LENGTH)
    {
        return false;
    }

    for (std::size_t i{ 0 }; i < UUID_LENGTH; ++i)
    {
        const bool hyphen{ std::ranges::find(UUID_HYPHENS, i) != UUID_HYPHENS.end() };

        if (hyphen ? t_text[i] != '-' : !IsLowerHex(t_text[i]))
        {
            return false;
        }
    }

    return true;
}
