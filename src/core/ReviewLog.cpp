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
#include <fstream>
#include <nlohmann/json.hpp>
#include <system_error>
#include "core/Log.h"
#include "core/Move.h"
#include "core/Repertoire.h"
#include "core/ReviewLog.h"
#include "core/Util.h"
#include "core/Uuid.h"

namespace
{
    // Json objects are made with "=" and not with braces: braces around a single value make an array.
    using Json = nlohmann::ordered_json;

    constexpr const char* FILE_ENDING{ ".jsonl" };

    // A position key is short, see RepertoireStore.cpp.
    constexpr std::size_t MAX_KEY_LENGTH{ 100 };

    std::optional<std::string> GetString(const Json& t_object, const char* t_key)
    {
        if (const auto it{ t_object.find(t_key) }; it != t_object.end() && it->is_string())
        {
            return it->get<std::string>();
        }

        return std::nullopt;
    }
} // namespace

//-------------------------------------------------
// Line
//-------------------------------------------------

std::string sg::chess::core::review_event_to_line(const ReviewEvent& t_event)
{
    Json json = Json::object();
    json["time"] = t_event.time;
    json["repertoire"] = t_event.repertoireId;
    json["position"] = t_event.positionKey;
    json["move"] = t_event.uci;
    json["correct"] = t_event.correct;
    json["device"] = t_event.device;

    return json.dump();
}

std::optional<sg::chess::core::ReviewEvent> sg::chess::core::review_event_from_line(
    const std::string_view t_line, const std::string_view t_fallbackDevice)
{
    const Json json = Json::parse(t_line, nullptr, false);
    if (!json.is_object())
    {
        return std::nullopt;
    }

    const auto time{ json.find("time") };
    const auto correct{ json.find("correct") };
    const std::optional<std::string> repertoire{ GetString(json, "repertoire") };
    const std::optional<std::string> position{ GetString(json, "position") };
    const std::optional<std::string> move{ GetString(json, "move") };

    if (time == json.end() || !time->is_number_integer() || time->get<long long>() < 0 || correct == json.end()
        || !correct->is_boolean() || !repertoire || !position || !move)
    {
        return std::nullopt;
    }

    // The device is in the line. If it is not, the name of the file says it.
    const std::string device{ GetString(json, "device").value_or(std::string{ t_fallbackDevice }) };

    const std::optional<Move> parsedMove{ Move::FromUci(*move) };

    if (!is_valid_id(*repertoire) || !is_valid_id(device) || position->size() > MAX_KEY_LENGTH
        || !key_side_to_move(*position).has_value() || !parsedMove.has_value() || parsedMove->ToUci() != *move)
    {
        return std::nullopt;
    }

    return ReviewEvent{ time->get<std::int64_t>(), *repertoire, *position, *move, correct->get<bool>(), device };
}

//-------------------------------------------------
// Files
//-------------------------------------------------

std::filesystem::path sg::chess::core::review_file(const std::filesystem::path& t_folder, const std::string& t_device)
{
    return t_folder / (t_device + FILE_ENDING);
}

std::optional<std::string> sg::chess::core::append_review_event(const std::filesystem::path& t_folder,
                                                                const ReviewEvent& t_event)
{
    if (!is_valid_id(t_event.device) || !is_valid_id(t_event.repertoireId))
    {
        Log::Error("Review: the id of the device or of the repertoire cannot be used, the answer is not saved");

        return "The answer cannot be saved: the id of the device or of the repertoire is not valid";
    }

    std::error_code ec;
    std::filesystem::create_directories(t_folder, ec);

    const std::filesystem::path path{ review_file(t_folder, t_event.device) };

    // A file that ends in the middle of a line gets a line break first.
    bool needsBreak{ false };
    {
        std::ifstream existing{ path, std::ios::binary | std::ios::ate };
        if (existing && existing.tellg() > 0)
        {
            existing.seekg(-1, std::ios::end);
            needsBreak = existing.get() != '\n';
        }
    }

    std::ofstream file{ path, std::ios::binary | std::ios::app };
    file << (needsBreak ? "\n" : "") << review_event_to_line(t_event) << '\n';
    file.flush();

    if (!file)
    {
        Log::Error("Review: cannot write {}", path.string());

        return "The answer cannot be saved: " + path.string();
    }

    return std::nullopt;
}

sg::chess::core::ReviewHistory sg::chess::core::read_review_history(const std::filesystem::path& t_folder)
{
    ReviewHistory history;

    std::error_code ec;
    std::vector<std::filesystem::path> files;

    for (std::filesystem::directory_iterator it{ t_folder, ec }, end; !ec && it != end; it.increment(ec))
    {
        const std::filesystem::file_status status{ it->symlink_status(ec) };
        if (!ec && std::filesystem::is_regular_file(status) && it->path().extension() == FILE_ENDING)
        {
            files.push_back(it->path());
        }
    }

    std::ranges::sort(files);

    for (const std::filesystem::path& path : files)
    {
        const std::optional<std::string> text{ read_text_file(path) };
        if (!text)
        {
            Log::Error("Review: {} cannot be read", path.string());
            continue;
        }

        ++history.files;

        const std::string device{ path.stem().string() };
        for (std::string line : split_str(*text, '\n'))
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }

            if (line.empty())
            {
                continue;
            }

            if (std::optional<ReviewEvent> event{ review_event_from_line(line, device) })
            {
                history.events.push_back(std::move(*event));
            }
            else
            {
                ++history.skippedLines;
            }
        }
    }

    if (history.skippedLines > 0)
    {
        Log::Warn("Review: {} lines in {} files are not valid and were left out", history.skippedLines,
                  history.files);
    }

    std::ranges::stable_sort(history.events,
                             [](const ReviewEvent& t_a, const ReviewEvent& t_b) { return t_a.time < t_b.time; });

    return history;
}
