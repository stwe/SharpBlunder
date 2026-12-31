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
#include <cstdio>
#include <string_view>
#include "core/DataFiles.h"
#include "core/Uuid.h"

namespace
{
    // The folders of the kinds, directly in the data folder.
    constexpr std::string_view CHESSCOM_DIR{ "chesscom" };
    constexpr std::string_view ANALYSIS_DIR{ "analysis" };
    constexpr std::string_view GAMES_DIR{ "games" };
    constexpr std::string_view REPERTOIRE_DIR{ "repertoire" };

    // True if the name ends with the ending.
    bool EndsWith(const std::string& t_name, const std::string_view t_ending)
    {
        return t_name.size() >= t_ending.size()
               && std::string_view{ t_name }.substr(t_name.size() - t_ending.size()) == t_ending;
    }

    // True for the name of a month, "2026-11": four digits, a dash and two digits.
    bool IsMonth(const std::string_view t_text)
    {
        if (t_text.size() != 7 || t_text[4] != '-')
        {
            return false;
        }

        for (std::size_t i{ 0 }; i < t_text.size(); ++i)
        {
            if (i != 4 && (t_text[i] < '0' || t_text[i] > '9'))
            {
                return false;
            }
        }

        return true;
    }

    // The names that the cache of chess.com uses: archives and the months, each with ".json" and ".meta.json", and the
    // ".tmp" that exists while a file is written.
    bool IsChessComCacheName(std::string t_name)
    {
        if (EndsWith(t_name, ".tmp"))
        {
            t_name.resize(t_name.size() - 4);
        }

        if (!EndsWith(t_name, ".json"))
        {
            return false;
        }

        t_name.resize(t_name.size() - 5);

        if (EndsWith(t_name, ".meta"))
        {
            t_name.resize(t_name.size() - 5);
        }

        return t_name == "archives" || IsMonth(t_name);
    }

    // The names of the analyses: "<id>.json" and its ".tmp".
    bool IsAnalysisName(const std::string& t_name)
    {
        return (EndsWith(t_name, ".json") && t_name.size() > 5) || (EndsWith(t_name, ".json.tmp") && t_name.size() > 9);
    }

    bool IsGameName(const std::string& t_name)
    {
        return EndsWith(t_name, ".pgn") && t_name.size() > 4;
    }

    // The names of the repertoires: "<id>.json" and its ".tmp".
    bool IsRepertoireName(const std::string& t_name)
    {
        const std::filesystem::path path{ EndsWith(t_name, ".tmp") ? t_name.substr(0, t_name.size() - 4) : t_name };

        return path.extension() == ".json" && sg::chess::core::is_valid_id(path.stem().string());
    }

    // The names of the learning history: "<device>.jsonl".
    bool IsReviewName(const std::string& t_name)
    {
        const std::filesystem::path path{ t_name };

        return path.extension() == ".jsonl" && sg::chess::core::is_valid_id(path.stem().string());
    }

    // True for a real file. A link is not one: it is not followed, so what it points to is never touched.
    bool IsFile(const std::filesystem::directory_entry& t_entry)
    {
        std::error_code ec;

        return t_entry.symlink_status(ec).type() == std::filesystem::file_type::regular;
    }

    // True for a real folder (and not for a link to one).
    bool IsFolder(const std::filesystem::directory_entry& t_entry)
    {
        std::error_code ec;

        return t_entry.symlink_status(ec).type() == std::filesystem::file_type::directory;
    }

    // The folders one level below a folder, sorted.
    std::vector<std::filesystem::path> SubFolders(const std::filesystem::path& t_folder)
    {
        std::vector<std::filesystem::path> folders;
        std::error_code ec;

        for (std::filesystem::directory_iterator it{ t_folder, ec };
             !ec && it != std::filesystem::directory_iterator{}; it.increment(ec))
        {
            if (IsFolder(*it))
            {
                folders.push_back(it->path());
            }
        }

        std::ranges::sort(folders);

        return folders;
    }

    // The files directly in a folder whose names are accepted.
    template <typename Accept>
    void AddFiles(const std::filesystem::path& t_folder, const Accept& t_accept,
                  std::vector<std::filesystem::path>& t_out)
    {
        std::error_code ec;

        for (std::filesystem::directory_iterator it{ t_folder, ec };
             !ec && it != std::filesystem::directory_iterator{}; it.increment(ec))
        {
            if (IsFile(*it) && t_accept(it->path().filename().string()))
            {
                t_out.push_back(it->path());
            }
        }
    }
} // namespace

std::vector<std::filesystem::path> sg::chess::core::data_files(const std::filesystem::path& t_dataDir,
                                                               const sg::chess::core::DataKind t_kind)
{
    std::vector<std::filesystem::path> files;

    switch (t_kind)
    {
    case sg::chess::core::DataKind::CHESSCOM_CACHE:
        // chesscom/<user>/<file>
        for (const std::filesystem::path& user : SubFolders(t_dataDir / CHESSCOM_DIR))
        {
            AddFiles(user, IsChessComCacheName, files);

            // Imported games: chesscom/<user>/imported/<number>.txt
            if (IsFolder(std::filesystem::directory_entry{ user / "imported" }))
            {
                AddFiles(user / "imported", [](const std::string& t_name) { return EndsWith(t_name, ".txt"); }, files);
            }
        }

        break;
    case sg::chess::core::DataKind::ANALYSES:
        // analysis/<source>/<id>.json
        for (const std::filesystem::path& source : SubFolders(t_dataDir / ANALYSIS_DIR))
        {
            AddFiles(source, IsAnalysisName, files);
        }

        break;
    case sg::chess::core::DataKind::GAMES:
        // games/<name>.pgn
        AddFiles(t_dataDir / GAMES_DIR, IsGameName, files);
        break;
    case sg::chess::core::DataKind::REPERTOIRES:
        AddFiles(t_dataDir / REPERTOIRE_DIR / "repertoires", IsRepertoireName, files);
        break;
    case sg::chess::core::DataKind::REVIEWS:
        AddFiles(t_dataDir / REPERTOIRE_DIR / "reviews", IsReviewName, files);
        break;
    }

    std::ranges::sort(files);

    return files;
}

sg::chess::core::DataUsage sg::chess::core::data_usage(const std::filesystem::path& t_dataDir,
                                                       const sg::chess::core::DataKind t_kind)
{
    DataUsage usage;

    for (const std::filesystem::path& file : data_files(t_dataDir, t_kind))
    {
        std::error_code ec;
        const std::uintmax_t size{ std::filesystem::file_size(file, ec) };

        ++usage.files;
        usage.bytes += ec ? 0 : size;
    }

    return usage;
}

sg::chess::core::ClearResult sg::chess::core::clear_data(const std::filesystem::path& t_dataDir,
                                                         const sg::chess::core::DataKind t_kind)
{
    ClearResult result;

    for (const std::filesystem::path& file : data_files(t_dataDir, t_kind))
    {
        std::error_code ec;

        if (std::filesystem::remove(file, ec) && !ec)
        {
            ++result.removed;
        }
        else
        {
            ++result.failed;
        }
    }

    // A folder of a user or of a source that has nothing left is removed. One that holds something else stays.
    const std::filesystem::path top{ t_kind == sg::chess::core::DataKind::CHESSCOM_CACHE ? CHESSCOM_DIR
                                     : ANALYSIS_DIR };

    if (t_kind == sg::chess::core::DataKind::CHESSCOM_CACHE || t_kind == sg::chess::core::DataKind::ANALYSES)
    {
        for (const std::filesystem::path& folder : SubFolders(t_dataDir / top))
        {
            std::error_code ec;
            std::filesystem::remove(folder / "imported", ec);
            std::filesystem::remove(folder, ec); // fails for a folder that is not empty, which is what is wanted
        }
    }

    return result;
}

sg::chess::core::ClearResult sg::chess::core::clear_all_data(const std::filesystem::path& t_dataDir)
{
    ClearResult total;

    for (const DataKind kind : ALL_DATA_KINDS)
    {
        const ClearResult result{ clear_data(t_dataDir, kind) };
        total.removed += result.removed;
        total.failed += result.failed;
    }

    return total;
}

std::string sg::chess::core::format_bytes(const std::uintmax_t t_bytes)
{
    constexpr std::array<const char*, 4> UNITS{ "B", "KB", "MB", "GB" };
    constexpr double BASE{ 1024.0 };

    if (t_bytes < 1024)
    {
        return std::to_string(t_bytes) + " B";
    }

    double value{ static_cast<double>(t_bytes) };
    std::size_t unit{ 0 };

    while (value >= BASE && unit + 1 < UNITS.size())
    {
        value /= BASE;
        ++unit;
    }

    char text[32];
    std::snprintf(text, sizeof(text), "%.1f %s", value, UNITS[unit]);

    return text;
}
