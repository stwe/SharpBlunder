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
#include <cctype>
#include <exception>
#include <limits>
#include <nlohmann/json.hpp>
#include <utility>
#include "core/GameAnalysis.h"
#include "core/Log.h"
#include "core/Move.h"
#include "core/Position.h"
#include "core/Util.h"

namespace
{
    // Json objects are made with "=" and not with braces: braces around a single value make an array.
    using Json = nlohmann::ordered_json;

    // Limits for what is read from a file. A real value is far inside of them.
    constexpr int MAX_CENTIPAWNS{ 100000 };
    constexpr int MAX_MATE_MOVES{ 10000 };
    constexpr int MAX_DEPTH{ 255 };
    constexpr std::size_t MAX_TEXT_LENGTH{ 200 };
    constexpr std::size_t MAX_MOVES{ 5000 };
    constexpr std::size_t MAX_NAME_LENGTH{ 80 };

    constexpr int JSON_INDENT{ 1 };

    // The folder name and the file name come from outside. Letters, digits, "-" and "_" are allowed, and "." only
    // in the source ("chess.com"), but not at the start: that would be "." or a hidden folder. ".." never.
    bool IsSafeName(const std::string& t_name, const bool t_allowDot)
    {
        return !t_name.empty() && t_name.size() <= MAX_NAME_LENGTH && t_name.front() != '.'
               && t_name.find("..") == std::string::npos
               && std::ranges::all_of(t_name,
                                      [&](const unsigned char t_c)
                                      {
                                          return (std::isalnum(t_c) != 0 && t_c < 128) || t_c == '-' || t_c == '_'
                                                 || (t_allowDot && t_c == '.');
                                      });
    }

    Json ToJson(const sg::chess::core::PositionEval& t_eval)
    {
        Json json = Json::object();

        if (t_eval.score.kind == sg::chess::core::Score::Kind::MATE)
        {
            json["mate"] = t_eval.score.value;
        }
        else
        {
            json["cp"] = t_eval.score.value;
        }

        json["best"] = t_eval.best;
        json["depth"] = t_eval.depth;

        return json;
    }

    // An integer entry in a range, or nothing.
    std::optional<int> IntegerIn(const Json& t_object, const char* t_key, const int t_min, const int t_max)
    {
        const auto it{ t_object.find(t_key) };

        if (it == t_object.end() || !it->is_number_integer())
        {
            return std::nullopt;
        }

        const long long value{ it->get<long long>() };

        return value >= t_min && value <= t_max ? std::optional<int>{ static_cast<int>(value) } : std::nullopt;
    }

    // A text entry of limited length, or nothing.
    std::optional<std::string> TextIn(const Json& t_object, const char* t_key, const std::size_t t_maxLength)
    {
        const auto it{ t_object.find(t_key) };

        if (it == t_object.end() || !it->is_string() || it->get_ref<const std::string&>().size() > t_maxLength)
        {
            return std::nullopt;
        }

        return it->get<std::string>();
    }

    std::optional<sg::chess::core::PositionEval> EvalFromJson(const Json& t_json)
    {
        if (!t_json.is_object())
        {
            return std::nullopt;
        }

        sg::chess::core::PositionEval eval;
        const auto centipawns{ IntegerIn(t_json, "cp", -MAX_CENTIPAWNS, MAX_CENTIPAWNS) };
        const auto mate{ IntegerIn(t_json, "mate", -MAX_MATE_MOVES, MAX_MATE_MOVES) };

        // Exactly one of them, and a mate is never "in 0 moves": the sign tells who gives it.
        if (centipawns.has_value() == mate.has_value() || (mate && *mate == 0))
        {
            return std::nullopt;
        }

        eval.score = centipawns ? sg::chess::core::Score{ sg::chess::core::Score::Kind::CENTIPAWNS, *centipawns }
                                : sg::chess::core::Score{ sg::chess::core::Score::Kind::MATE, *mate };

        const auto best{ TextIn(t_json, "best", MAX_TEXT_LENGTH) };
        const auto depth{ IntegerIn(t_json, "depth", 0, MAX_DEPTH) };

        if (!best || !depth || (!best->empty() && !sg::chess::core::Move::FromUci(*best)))
        {
            return std::nullopt;
        }

        eval.best = *best;
        eval.depth = *depth;

        return eval;
    }
} // namespace

//-------------------------------------------------
// GameAnalysis
//-------------------------------------------------

std::vector<sg::chess::core::Score> sg::chess::core::GameAnalysis::Scores() const
{
    std::vector<Score> scores;
    scores.reserve(positions.size());

    for (const PositionEval& position : positions)
    {
        scores.push_back(position.score);
    }

    return scores;
}

//-------------------------------------------------
// Text
//-------------------------------------------------

std::string sg::chess::core::analysis_to_json(const GameAnalysis& t_analysis)
{
    Json document = Json::object();

    document["version"] = GameAnalysis::FORMAT_VERSION;
    document["source"] = t_analysis.source;
    document["id"] = t_analysis.id;
    document["engine"] = t_analysis.engine;
    document["depth"] = t_analysis.depth;
    document["createdAt"] = t_analysis.createdAt;
    document["startFen"] = t_analysis.startFen;
    document["moves"] = t_analysis.moves;
    document["positions"] = Json::array();

    for (const PositionEval& position : t_analysis.positions)
    {
        document["positions"].push_back(ToJson(position));
    }

    return document.dump(JSON_INDENT) + "\n";
}

std::optional<sg::chess::core::GameAnalysis> sg::chess::core::analysis_from_json(const std::string& t_text)
{
    try
    {
        const Json document = Json::parse(t_text, nullptr, false);

        if (!document.is_object() || IntegerIn(document, "version", 0, MAX_DEPTH) != GameAnalysis::FORMAT_VERSION)
        {
            return std::nullopt;
        }

        GameAnalysis analysis;
        const auto source{ TextIn(document, "source", MAX_NAME_LENGTH) };
        const auto id{ TextIn(document, "id", MAX_NAME_LENGTH) };
        const auto engine{ TextIn(document, "engine", MAX_TEXT_LENGTH) };
        const auto depth{ IntegerIn(document, "depth", 0, MAX_DEPTH) };
        const auto startFen{ TextIn(document, "startFen", MAX_TEXT_LENGTH) };

        if (!source || !id || !engine || !depth || !startFen)
        {
            return std::nullopt;
        }

        analysis.source = *source;
        analysis.id = *id;
        analysis.engine = *engine;
        analysis.depth = *depth;
        analysis.startFen = *startFen;

        if (const auto it{ document.find("createdAt") }; it != document.end() && it->is_number_integer()
                                                          && it->get<long long>() >= 0)
        {
            analysis.createdAt = it->get<std::int64_t>();
        }
        else
        {
            return std::nullopt;
        }

        // The start position must be one that the program can read.
        static_cast<void>(Position::FromFen(analysis.startFen));

        const auto moves{ document.find("moves") };
        const auto positions{ document.find("positions") };

        if (moves == document.end() || !moves->is_array() || moves->size() > MAX_MOVES || positions == document.end()
            || !positions->is_array() || positions->size() != moves->size() + 1)
        {
            return std::nullopt;
        }

        for (const Json& move : *moves)
        {
            if (!move.is_string() || !Move::FromUci(move.get<std::string>()))
            {
                return std::nullopt;
            }

            analysis.moves.push_back(move.get<std::string>());
        }

        for (const Json& position : *positions)
        {
            auto eval{ EvalFromJson(position) };

            if (!eval)
            {
                return std::nullopt;
            }

            analysis.positions.push_back(std::move(*eval));
        }

        return analysis;
    }
    catch (const std::exception&)
    {
        // Position::FromFen() throws for a position that cannot be read. Nothing else should, but a file that is
        // not good is never a reason to stop the program.
        return std::nullopt;
    }
}

bool sg::chess::core::analysis_matches(const GameAnalysis& t_analysis, const std::string& t_startFen,
                                       const std::vector<std::string>& t_moves, const int t_minDepth)
{
    return t_analysis.IsComplete() && t_analysis.startFen == t_startFen && t_analysis.moves == t_moves
           && t_analysis.depth >= t_minDepth;
}

//-------------------------------------------------
// Files
//-------------------------------------------------

std::filesystem::path sg::chess::core::analysis_path(const std::filesystem::path& t_directory,
                                                     const std::string& t_source, const std::string& t_id)
{
    if (!IsSafeName(t_source, true) || !IsSafeName(t_id, false))
    {
        return {};
    }

    return t_directory / t_source / (t_id + ".json");
}

std::optional<sg::chess::core::GameAnalysis> sg::chess::core::load_analysis(const std::filesystem::path& t_path)
{
    const auto text{ read_text_file(t_path) };

    if (!text)
    {
        Log::Debug("Analysis: there is no saved analysis at {}", t_path.string());

        return std::nullopt;
    }

    auto analysis{ analysis_from_json(*text) };

    if (analysis)
    {
        Log::Debug("Analysis: loaded {} (depth {}, {} positions)", t_path.string(), analysis->depth,
                   analysis->positions.size());
    }
    else
    {
        Log::Warn("Analysis: {} is not a valid analysis and is not used", t_path.string());
    }

    return analysis;
}

std::optional<std::string> sg::chess::core::save_analysis(const std::filesystem::path& t_path,
                                                          const GameAnalysis& t_analysis)
{
    auto problem{ write_text_file_atomic(t_path, analysis_to_json(t_analysis)) };

    if (!problem)
    {
        Log::Debug("Analysis: saved {} (depth {}, {} positions)", t_path.string(), t_analysis.depth,
                   t_analysis.positions.size());
    }

    return problem;
}
