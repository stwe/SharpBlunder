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
#include <cstdint>
#include <nlohmann/json.hpp>
#include <sstream>
#include <system_error>
#include <utility>
#include "core/Log.h"
#include "core/Move.h"
#include "core/Position.h"
#include "core/RepertoireStore.h"
#include "core/Util.h"
#include "core/Uuid.h"

namespace
{
    // Json objects are made with "=" and not with braces: braces around a single value make an array.
    using Json = nlohmann::ordered_json;

    // The version of the format of the file. It only goes up if a change cannot be read by the older program.
    constexpr int FORMAT_VERSION{ 2 };

    constexpr const char* FOLDER_NAME{ "repertoire" };
    constexpr const char* FILES_FOLDER_NAME{ "repertoires" };
    constexpr const char* REVIEWS_FOLDER_NAME{ "reviews" };
    constexpr const char* FILE_ENDING{ ".json" };

    constexpr const char* COLOR_WHITE{ "white" };
    constexpr const char* COLOR_BLACK{ "black" };

    // A position key is short: at most 32 pieces, 8 ranks, the side and the castling rights.
    constexpr std::size_t MAX_KEY_LENGTH{ 100 };

    // The entries of the file that this version knows.
    const std::vector<std::string> KNOWN_ENTRIES{ "version", "id", "name", "color", "source", "createdAt", "updatedAt",
                                                  "chapters", "moves" };
    const std::vector<std::string> KNOWN_MOVE_ENTRIES{ "id", "from", "to", "uci", "san", "chapters", "updatedAt",
                                                       "deleted" };

    bool IsKnown(const std::vector<std::string>& t_known, const std::string& t_key)
    {
        return std::ranges::find(t_known, t_key) != t_known.end();
    }

    // The entries of an object that are not in the list, as JSON text. Empty if there are none.
    std::string UnknownEntries(const Json& t_object, const std::vector<std::string>& t_known)
    {
        Json extra = Json::object();

        for (const auto& [key, value] : t_object.items())
        {
            if (!IsKnown(t_known, key))
            {
                extra[key] = value;
            }
        }

        return extra.empty() ? std::string{} : extra.dump();
    }

    // The entries of the text (JSON text of an object) that the list does not know. Entries of the text that have
    // the name of a known entry are ignored, so unknown entries can never replace known ones.
    std::vector<std::pair<std::string, Json>> ExtraEntries(const std::string& t_extra,
                                                           const std::vector<std::string>& t_known)
    {
        std::vector<std::pair<std::string, Json>> entries;
        if (t_extra.empty())
        {
            return entries;
        }

        const Json extra = Json::parse(t_extra, nullptr, false);
        if (!extra.is_object())
        {
            return entries;
        }

        for (const auto& [key, value] : extra.items())
        {
            if (!IsKnown(t_known, key))
            {
                entries.emplace_back(key, value);
            }
        }

        return entries;
    }

    Json MoveToJson(const sg::chess::core::RepertoireMove& t_move)
    {
        Json json = Json::object();
        json["id"] = t_move.id;
        json["from"] = t_move.from;
        json["to"] = t_move.to;
        json["uci"] = t_move.uci;
        json["san"] = t_move.san;
        json["chapters"] = t_move.chapters;
        json["updatedAt"] = t_move.updatedAt;
        json["deleted"] = t_move.deleted;

        for (const auto& [key, value] : ExtraEntries(t_move.extra, KNOWN_MOVE_ENTRIES))
        {
            json[key] = value;
        }

        return json;
    }

    // A string entry, if it is there and is a string.
    std::optional<std::string> GetString(const Json& t_object, const char* t_key)
    {
        if (const auto it{ t_object.find(t_key) }; it != t_object.end() && it->is_string())
        {
            return it->get<std::string>();
        }

        return std::nullopt;
    }

    // A whole number, if it is there and is one. A negative number is nonsense for a time and gives 0.
    std::int64_t GetTime(const Json& t_object, const char* t_key)
    {
        if (const auto it{ t_object.find(t_key) }; it != t_object.end() && it->is_number_integer())
        {
            return std::max<std::int64_t>(it->get<std::int64_t>(), 0);
        }

        return 0;
    }

    // True if the text is a position key as the program writes it.
    bool IsPositionKey(const std::string& t_key)
    {
        if (t_key.empty() || t_key.size() > MAX_KEY_LENGTH)
        {
            return false;
        }

        // A position without both kings is no chess position, and an engine could fail on it.
        const std::string placement{ t_key.substr(0, t_key.find(' ')) };
        if (std::ranges::count(placement, 'K') != 1 || std::ranges::count(placement, 'k') != 1)
        {
            return false;
        }

        try
        {
            return sg::chess::core::position_key(sg::chess::core::Position::FromFen(t_key)) == t_key;
        }
        catch (const std::invalid_argument&)
        {
            return false;
        }
    }

    // True if the text is a move as the program writes it.
    bool IsUci(const std::string& t_uci)
    {
        const std::optional<sg::chess::core::Move> move{ sg::chess::core::Move::FromUci(t_uci) };

        return move.has_value() && move->ToUci() == t_uci;
    }

    // Reads a move. It is std::nullopt if something that the program needs is missing or wrong.
    std::optional<sg::chess::core::RepertoireMove> MoveFromJson(const Json& t_json)
    {
        if (!t_json.is_object())
        {
            return std::nullopt;
        }

        sg::chess::core::RepertoireMove move;

        const std::optional<std::string> id{ GetString(t_json, "id") };
        const std::optional<std::string> from{ GetString(t_json, "from") };
        const std::optional<std::string> to{ GetString(t_json, "to") };
        const std::optional<std::string> uci{ GetString(t_json, "uci") };

        if (!id || !from || !to || !uci || !sg::chess::core::is_valid_id(*id) || !IsPositionKey(*from)
            || !IsPositionKey(*to) || !IsUci(*uci))
        {
            return std::nullopt;
        }

        move.id = *id;
        move.from = *from;
        move.to = *to;
        move.uci = *uci;
        move.san = GetString(t_json, "san").value_or("");
        move.updatedAt = GetTime(t_json, "updatedAt");

        if (const auto it{ t_json.find("deleted") }; it != t_json.end() && it->is_boolean())
        {
            move.deleted = it->get<bool>();
        }

        if (const auto it{ t_json.find("chapters") }; it != t_json.end() && it->is_array())
        {
            // A number that is not a place in the list of chapters is removed when the repertoire is made.
            for (const Json& chapter : *it)
            {
                if (chapter.is_number_unsigned())
                {
                    move.chapters.push_back(chapter.get<std::size_t>());
                }
            }
        }

        move.extra = UnknownEntries(t_json, KNOWN_MOVE_ENTRIES);

        return move;
    }
} // namespace

//-------------------------------------------------
// Folders
//-------------------------------------------------

std::filesystem::path sg::chess::core::repertoire_folder(const std::filesystem::path& t_dataDir)
{
    return t_dataDir / FOLDER_NAME;
}

std::filesystem::path sg::chess::core::repertoire_files_folder(const std::filesystem::path& t_folder)
{
    return t_folder / FILES_FOLDER_NAME;
}

std::filesystem::path sg::chess::core::review_files_folder(const std::filesystem::path& t_folder)
{
    return t_folder / REVIEWS_FOLDER_NAME;
}

//-------------------------------------------------
// Text
//-------------------------------------------------

std::string sg::chess::core::repertoire_to_json(const Repertoire& t_repertoire)
{
    std::vector<std::pair<std::string, Json>> head;
    head.emplace_back("version", FORMAT_VERSION);
    head.emplace_back("id", t_repertoire.Id());
    head.emplace_back("name", t_repertoire.Name());
    head.emplace_back("color", t_repertoire.GetColor() == Color::WHITE ? COLOR_WHITE : COLOR_BLACK);
    head.emplace_back("source", repertoire_source_code(t_repertoire.Source()));
    head.emplace_back("createdAt", t_repertoire.CreatedAt());
    head.emplace_back("updatedAt", t_repertoire.UpdatedAt());

    for (auto& entry : ExtraEntries(t_repertoire.Extra(), KNOWN_ENTRIES))
    {
        head.push_back(std::move(entry));
    }

    // Every move has a line of its own.
    std::ostringstream text;
    text << "{\n";

    for (const auto& [key, value] : head)
    {
        text << "  " << Json(key).dump() << ": " << value.dump() << ",\n";
    }

    // The names of the chapters are kept once. A move names its chapters by the place in this list.
    const std::vector<std::string>& chapters{ t_repertoire.Chapters() };
    text << "  \"chapters\": [";

    for (std::size_t i{ 0 }; i < chapters.size(); ++i)
    {
        text << (i == 0 ? "\n    " : ",\n    ") << Json(chapters[i]).dump();
    }

    text << (chapters.empty() ? "],\n" : "\n  ],\n");

    text << "  \"moves\": [";

    const std::vector<RepertoireMove>& moves{ t_repertoire.Moves() };
    for (std::size_t i{ 0 }; i < moves.size(); ++i)
    {
        text << (i == 0 ? "\n    " : ",\n    ") << MoveToJson(moves[i]).dump();
    }

    text << (moves.empty() ? "]\n}\n" : "\n  ]\n}\n");

    return text.str();
}

sg::chess::core::ParsedRepertoire sg::chess::core::repertoire_from_json(const std::string& t_text)
{
    ParsedRepertoire parsed;

    const Json document = Json::parse(t_text, nullptr, false);
    if (!document.is_object())
    {
        parsed.problem = "The text is not a repertoire (no JSON object)";

        return parsed;
    }

    const auto version{ document.find("version") };
    if (version == document.end() || !version->is_number_integer())
    {
        parsed.problem = "The repertoire has no version";

        return parsed;
    }

    if (version->get<long long>() != FORMAT_VERSION)
    {
        parsed.problem = "The repertoire has the version " + std::to_string(version->get<long long>())
                         + ", this program reads version " + std::to_string(FORMAT_VERSION);

        return parsed;
    }

    const std::optional<std::string> id{ GetString(document, "id") };
    if (!id || !is_valid_id(*id))
    {
        parsed.problem = "The repertoire has no usable id";

        return parsed;
    }

    const std::optional<std::string> colorText{ GetString(document, "color") };
    if (!colorText || (*colorText != COLOR_WHITE && *colorText != COLOR_BLACK))
    {
        parsed.problem = "The repertoire has no colour (white or black)";

        return parsed;
    }

    const RepertoireSource source{ repertoire_source_from_code(GetString(document, "source").value_or(""))
                                       .value_or(RepertoireSource::MANUAL) };

    std::vector<std::string> chapters;
    if (const auto it{ document.find("chapters") }; it != document.end())
    {
        const bool isList{ it->is_array()
                           && std::ranges::all_of(*it, [](const Json& t_name) { return t_name.is_string(); }) };

        if (!isList)
        {
            parsed.problem = "The chapters of the repertoire are not a list of names";

            return parsed;
        }

        chapters = it->get<std::vector<std::string>>();
    }

    std::vector<RepertoireMove> moves;
    if (const auto it{ document.find("moves") }; it != document.end() && it->is_array())
    {
        for (const Json& json : *it)
        {
            if (std::optional<RepertoireMove> move{ MoveFromJson(json) })
            {
                moves.push_back(std::move(*move));
            }
            else
            {
                ++parsed.skippedMoves;
            }
        }
    }

    parsed.repertoire = Repertoire::Restore(*id, GetString(document, "name").value_or(""),
                                            *colorText == COLOR_WHITE ? Color::WHITE : Color::BLACK, source,
                                            GetTime(document, "createdAt"), GetTime(document, "updatedAt"),
                                            UnknownEntries(document, KNOWN_ENTRIES), std::move(chapters),
                                            std::move(moves),
                                            &parsed.repaired);

    return parsed;
}

//-------------------------------------------------
// Files
//-------------------------------------------------

std::filesystem::path sg::chess::core::repertoire_file(const std::filesystem::path& t_folder,
                                                       const std::string& t_id)
{
    return repertoire_files_folder(t_folder) / (t_id + FILE_ENDING);
}

std::optional<std::string> sg::chess::core::save_repertoire(const std::filesystem::path& t_folder,
                                                            const Repertoire& t_repertoire)
{
    if (!is_valid_id(t_repertoire.Id()))
    {
        Log::Error("Repertoire: the id of a repertoire cannot be used as a file name, not saved");

        return "The repertoire has an id that cannot be used as a file name";
    }

    const std::filesystem::path path{ repertoire_file(t_folder, t_repertoire.Id()) };

    if (const std::optional<std::string> error{ write_text_file_atomic(path, repertoire_to_json(t_repertoire)) })
    {
        Log::Error("Repertoire: cannot write {}", path.string());

        return error;
    }

    Log::Debug("Repertoire: saved {}", path.string());

    return std::nullopt;
}

sg::chess::core::ParsedRepertoire sg::chess::core::load_repertoire(const std::filesystem::path& t_path)
{
    const std::optional<std::string> text{ read_text_file(t_path) };
    if (!text)
    {
        Log::Error("Repertoire: {} cannot be read", t_path.string());

        ParsedRepertoire parsed;
        parsed.problem = "The repertoire file cannot be read: " + t_path.string();

        return parsed;
    }

    ParsedRepertoire parsed{ repertoire_from_json(*text) };

    if (!parsed.repertoire)
    {
        Log::Error("Repertoire: {} cannot be used: {}", t_path.string(), parsed.problem);
        parsed.problem = t_path.filename().string() + ": " + parsed.problem;
    }
    else if (parsed.skippedMoves > 0 || parsed.repaired.conflicts > 0 || parsed.repaired.duplicates > 0)
    {
        Log::Warn("Repertoire: {}: {} moves left out, {} repaired", t_path.string(), parsed.skippedMoves,
                  parsed.repaired.conflicts + parsed.repaired.duplicates);
    }
    else
    {
        Log::Debug("Repertoire: read {}", t_path.string());
    }

    return parsed;
}

sg::chess::core::RepertoireList sg::chess::core::load_all_repertoires(const std::filesystem::path& t_folder)
{
    RepertoireList list;

    std::error_code ec;
    std::vector<std::filesystem::path> files;

    for (std::filesystem::directory_iterator it{ repertoire_files_folder(t_folder), ec }, end; !ec && it != end;
         it.increment(ec))
    {
        const std::filesystem::file_status status{ it->symlink_status(ec) };
        if (!ec && std::filesystem::is_regular_file(status) && it->path().extension() == FILE_ENDING)
        {
            files.push_back(it->path());
        }
    }

    std::ranges::sort(files);

    for (const std::filesystem::path& file : files)
    {
        ParsedRepertoire parsed{ load_repertoire(file) };

        if (!parsed.repertoire)
        {
            list.problems.push_back(parsed.problem);
            continue;
        }

        if (parsed.skippedMoves > 0)
        {
            list.problems.push_back(file.filename().string() + ": " + std::to_string(parsed.skippedMoves)
                                    + " moves are not valid and were left out");
        }

        // Two files with one id: keep the one that was changed last. The first of two equal ones stays.
        const auto same{ std::ranges::find_if(list.repertoires, [&parsed](const Repertoire& t_other)
                                              { return t_other.Id() == parsed.repertoire->Id(); }) };

        if (same == list.repertoires.end())
        {
            list.repertoires.push_back(std::move(*parsed.repertoire));
            continue;
        }

        list.problems.push_back(file.filename().string() + ": the repertoire " + same->Id()
                                + " is in another file as well");

        if (parsed.repertoire->UpdatedAt() > same->UpdatedAt())
        {
            *same = std::move(*parsed.repertoire);
        }
    }

    return list;
}

std::optional<std::string> sg::chess::core::delete_repertoire(const std::filesystem::path& t_folder,
                                                              const std::string& t_id)
{
    if (!is_valid_id(t_id))
    {
        return "The id cannot be used as a file name";
    }

    const std::filesystem::path path{ repertoire_file(t_folder, t_id) };

    std::error_code ec;
    std::filesystem::remove(path, ec);

    if (ec)
    {
        Log::Error("Repertoire: cannot delete {}: {}", path.string(), ec.message());

        return "The repertoire file cannot be deleted: " + path.string();
    }

    Log::Info("Repertoire: deleted {}", path.string());

    return std::nullopt;
}
