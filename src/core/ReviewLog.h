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
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sg::chess::core
{
    //-------------------------------------------------
    // ReviewEvent
    //-------------------------------------------------

    /**
     * @brief One answer of the user to a card.
     *
     * The learning state of a card is not stored. It is worked out from these events (see ReviewState), so the way
     * the next date is chosen can change later without losing what the user has learned.
     */
    struct ReviewEvent
    {
        std::int64_t time{ 0 }; ///< When the answer was given, in seconds since 1970 (UTC)
        std::string repertoireId; ///< The repertoire of the card
        std::string positionKey; ///< The position of the card, see position_key()
        std::string uci; ///< The move that was asked for. A card with another move is another card
        bool correct{ false }; ///< Whether the user found the move
        std::string device; ///< The id of the device that wrote the event, see is_valid_id()
    };

    //-------------------------------------------------
    // Line
    //-------------------------------------------------

    /**
     * @brief Writes an event as one line of JSON, without a line break.
     *
     * The line is an object with "time", "repertoire", "position", "move", "correct" and "device".
     *
     * @param t_event The event.
     *
     * @return The line.
     */
    [[nodiscard]] std::string review_event_to_line(const ReviewEvent& t_event);

    /**
     * @brief Reads an event from a line.
     *
     * @param t_line The line, with or without a line break at the end.
     * @param t_fallbackDevice The device to use if the line has none. It is the name of the file the line is in.
     *
     * @return The event, or std::nullopt if the line is not a valid event: not JSON, an entry is missing or has the
     *         wrong type, or the id, the position key or the move cannot be used.
     */
    [[nodiscard]] std::optional<ReviewEvent> review_event_from_line(std::string_view t_line,
                                                                    std::string_view t_fallbackDevice = {});

    //-------------------------------------------------
    // Files
    //-------------------------------------------------

    /**
     * @brief Finds the protocol file of a device: "<device>.jsonl" in the folder of the protocols.
     *
     * Every device writes only to its own file. So two devices that synchronize the folder can never change the same
     * file, and there are no conflicts.
     *
     * @param t_folder The folder of the protocols, see review_files_folder().
     * @param t_device The id of the device. It must be valid, see is_valid_id().
     *
     * @return The path.
     */
    [[nodiscard]] std::filesystem::path review_file(const std::filesystem::path& t_folder,
                                                    const std::string& t_device);

    /**
     * @brief Adds an event to the protocol file of its device.
     *
     * The line is added at the end of the file. If the last line of the file is not finished (the program was ended in
     * the middle of writing it), a line break is written first, so the new line is not glued to the broken one.
     *
     * @param t_folder The folder of the protocols, see review_files_folder(). It is made if it is not there.
     * @param t_event The event. Its device and its other ids must be valid.
     *
     * @return The text of the error, or std::nullopt if the line was written.
     */
    [[nodiscard]] std::optional<std::string> append_review_event(const std::filesystem::path& t_folder,
                                                                 const ReviewEvent& t_event);

    /**
     * @brief The result of read_review_history().
     */
    struct ReviewHistory
    {
        std::vector<ReviewEvent> events; ///< All events of all devices, sorted by time (equal times keep their order)
        std::size_t skippedLines{ 0 }; ///< The lines that are not valid events and were left out
        std::size_t files{ 0 }; ///< The number of protocol files that were read
    };

    /**
     * @brief Reads the protocol files of all devices.
     *
     * Only regular files with the ending ".jsonl" are read, links are not followed. Empty lines are ignored. A folder
     * that is not there gives an empty history. Files are read in the order of their names, so the result is the
     * same on every device.
     *
     * @param t_folder The folder of the protocols, see review_files_folder().
     *
     * @return The history.
     */
    [[nodiscard]] ReviewHistory read_review_history(const std::filesystem::path& t_folder);
}
