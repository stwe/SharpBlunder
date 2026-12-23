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
#include <cctype>
#include <fstream>
#include <iterator>
#include <limits>
#include <nlohmann/json.hpp>
#include <string_view>
#include <system_error>
#include <type_traits>
#include "core/BoardTheme.h"
#include "core/Log.h"
#include "core/Period.h"
#include "core/Settings.h"
#include "core/Util.h"
#include "core/Uuid.h"

namespace
{
    // Json objects are made with "=" and not with braces: braces around a single value make an array.
    using Json = nlohmann::ordered_json;

    // The version of the format of the file. It only goes up if a change cannot be read by the older program.
    constexpr int FORMAT_VERSION{ 1 };

    constexpr const char* FILE_NAME{ "settings.json" };
    constexpr int INDENT{ 2 };

    // A language code is short and has letters and an underscore ("de", "pt_BR"). Anything else would be a mistake.
    constexpr std::size_t MAX_LANGUAGE_LENGTH{ 16 };

    bool IsLanguageCode(const std::string& t_text)
    {
        return !t_text.empty() && t_text.size() <= MAX_LANGUAGE_LENGTH
               && std::ranges::all_of(t_text, [](const char t_c)
                                      { return std::isalpha(static_cast<unsigned char>(t_c)) != 0 || t_c == '_'; });
    }

    // Reads a value of a type if the entry is there and has that type. If not, the value stays as it is.
    template <typename T>
    void Read(const Json& t_object, const char* t_key, T& t_value)
    {
        if (const auto it{ t_object.find(t_key) }; it != t_object.end())
        {
            if constexpr (std::is_same_v<T, bool>)
            {
                if (it->is_boolean())
                {
                    t_value = it->get<bool>();
                }
            }
            else if constexpr (std::is_same_v<T, int>)
            {
                // Numbers outside of the range of int are nonsense, too: they are cut to the range.
                if (it->is_number_integer())
                {
                    t_value = static_cast<int>(std::clamp<long long>(
                        it->get<long long>(), std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
                }
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                if (it->is_string())
                {
                    t_value = it->get<std::string>();
                }
            }
        }
    }

    // Puts the entries of t_extra into t_out if t_out does not have them. Objects are merged one level down.
    void Merge(Json& t_out, const Json& t_extra)
    {
        for (const auto& [key, value] : t_extra.items())
        {
            if (!t_out.contains(key))
            {
                t_out[key] = value;
            }
            else if (t_out[key].is_object() && value.is_object())
            {
                Merge(t_out[key], value);
            }
        }
    }

    // The entries that this version knows. An object stands for a group of entries, null for a single entry.
    Json KnownEntries()
    {
        Json known = Json::object();
        known["version"] = nullptr;
        known["language"] = nullptr;
        known["appearance"]["boardTheme"] = nullptr;
        known["engine"]["path"] = nullptr;
        known["analysis"]["engineOnAtStart"] = nullptr;
        known["analysis"]["maxDepth"] = nullptr;
        known["analysis"]["assessmentDepth"] = nullptr;
        known["accounts"]["chesscom"]["username"] = nullptr;
        known["accounts"]["chesscom"]["period"] = nullptr;
        known["training"]["deviceId"] = nullptr;
        known["training"]["newCardsPerDay"] = nullptr;
        known["files"]["pgnFolder"] = nullptr;

        return known;
    }

    // The entries of a group that t_known does not have, as an object (empty if there are none). In a group that
    // this version knows, only the entries that it does not know are taken. A known entry with a wrong type is not
    // kept: it is replaced by its default.
    Json UnknownEntries(const Json& t_document, const Json& t_known)
    {
        Json extra = Json::object();

        for (const auto& [key, value] : t_document.items())
        {
            const auto known{ t_known.find(key) };

            if (known == t_known.end())
            {
                extra[key] = value;
            }
            else if (known->is_object() && value.is_object())
            {
                if (const Json inner = UnknownEntries(value, *known); !inner.empty())
                {
                    extra[key] = inner;
                }
            }
        }

        return extra;
    }

    // A text of one line: not longer than t_maxLength and without control characters. White space at the start and at
    // the end is not part of it. A text that is not fine gives an empty one.
    std::string CleanLine(const std::string& t_text, const std::size_t t_maxLength)
    {
        std::size_t first{ 0 };
        std::size_t last{ t_text.size() };

        while (first < last && std::isspace(static_cast<unsigned char>(t_text[first])) != 0)
        {
            ++first;
        }

        while (last > first && std::isspace(static_cast<unsigned char>(t_text[last - 1])) != 0)
        {
            --last;
        }

        const std::string name{ t_text.substr(first, last - first) };
        const bool hasControl{ std::ranges::any_of(
            name, [](const char t_c) { return std::iscntrl(static_cast<unsigned char>(t_c)) != 0; }) };

        return hasControl || name.size() > t_maxLength ? std::string{} : name;
    }

    // The name of an account.
    std::string CleanUsername(const std::string& t_text)
    {
        return CleanLine(t_text, sg::chess::core::Settings::MAX_USERNAME_LENGTH);
    }

    // The path of a folder.
    std::string CleanFolderPath(const std::string& t_text)
    {
        return CleanLine(t_text, sg::chess::core::Settings::MAX_FOLDER_PATH_LENGTH);
    }

    // The path of the engine.
    std::string CleanEnginePath(const std::string& t_text)
    {
        return CleanLine(t_text, sg::chess::core::Settings::MAX_ENGINE_PATH_LENGTH);
    }
} // namespace

//-------------------------------------------------
// File
//-------------------------------------------------

std::filesystem::path sg::chess::core::settings_path()
{
    return data_dir() / FILE_NAME;
}

sg::chess::core::LoadedSettings sg::chess::core::load_settings(const std::filesystem::path& t_path)
{
    std::error_code ec;

    if (!std::filesystem::exists(t_path, ec))
    {
        Log::Info("Settings: {} does not exist, the defaults are used", t_path.string());

        return {};
    }

    std::string text;

    try
    {
        std::ifstream file{ t_path, std::ios::binary };
        if (!std::filesystem::is_regular_file(t_path, ec) || !file)
        {
            Log::Error("Settings: {} cannot be read, the defaults are used", t_path.string());

            return { {}, "The settings file cannot be read: " + t_path.string() };
        }

        text.assign(std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{});
    }
    catch (const std::ios_base::failure&)
    {
        Log::Error("Settings: {} cannot be read, the defaults are used", t_path.string());

        return { {}, "The settings file cannot be read: " + t_path.string() };
    }

    if (auto settings{ settings_from_json(text) })
    {
        Log::Debug("Settings: read {} ({} bytes)", t_path.string(), text.size());

        return { std::move(*settings), "" };
    }

    // Not JSON: keep the file for the user to look at, and start with the defaults.
    std::filesystem::path backup{ t_path };
    backup += ".bak";
    std::filesystem::rename(t_path, backup, ec);

    Log::Warn("Settings: {} is not valid JSON. {}. The defaults are used", t_path.string(),
              ec ? "It could not be renamed to " + backup.filename().string() + ": " + ec.message()
                 : "It was renamed to " + backup.filename().string());

    return { {}, "The settings file is not valid JSON. It was renamed to " + backup.filename().string() };
}

std::optional<std::string> sg::chess::core::save_settings(const std::filesystem::path& t_path,
                                                          const Settings& t_settings)
{
    std::error_code ec;

    if (t_path.has_parent_path())
    {
        std::filesystem::create_directories(t_path.parent_path(), ec);
    }

    std::filesystem::path temporary{ t_path };
    temporary += ".tmp";

    {
        std::ofstream file{ temporary, std::ios::binary | std::ios::trunc };
        file << settings_to_json(t_settings);
        file.flush();

        if (!file)
        {
            std::filesystem::remove(temporary, ec);
            Log::Error("Settings: cannot write {}", temporary.string());

            return "The settings cannot be written: " + temporary.string();
        }
    }

    std::filesystem::rename(temporary, t_path, ec);
    if (ec)
    {
        Log::Error("Settings: cannot replace {}: {}", t_path.string(), ec.message());
        std::filesystem::remove(temporary, ec);

        return "The settings file cannot be replaced: " + t_path.string();
    }

    Log::Debug("Settings: saved {}", t_path.string());

    return std::nullopt;
}

//-------------------------------------------------
// Text
//-------------------------------------------------

std::optional<sg::chess::core::Settings> sg::chess::core::settings_from_json(const std::string& t_text)
{
    const Json document = Json::parse(t_text, nullptr, false);

    if (!document.is_object())
    {
        return std::nullopt;
    }

    Settings settings;

    std::string language;
    Read(document, "language", language);

    if (IsLanguageCode(language))
    {
        settings.language = language;
    }

    if (const auto it{ document.find("appearance") }; it != document.end() && it->is_object())
    {
        // A text that is none of the themes (an old or a changed file) gives the default.
        std::string theme;
        Read(*it, "boardTheme", theme);
        settings.appearance.boardTheme = board_theme_from_code(theme).value_or(DEFAULT_BOARD_THEME);
    }

    if (const auto it{ document.find("engine") }; it != document.end() && it->is_object())
    {
        std::string path;
        Read(*it, "path", path);
        settings.engine.path = CleanEnginePath(path);
    }

    if (const auto it{ document.find("analysis") }; it != document.end() && it->is_object())
    {
        Read(*it, "engineOnAtStart", settings.analysis.engineOnAtStart);
        Read(*it, "maxDepth", settings.analysis.maxDepth);
        Read(*it, "assessmentDepth", settings.analysis.assessmentDepth);

        settings.analysis.maxDepth = Settings::Analysis::ClampLiveDepth(settings.analysis.maxDepth);
        settings.analysis.assessmentDepth = Settings::Analysis::ClampAssessmentDepth(settings.analysis.assessmentDepth);
    }

    if (const auto accounts{ document.find("accounts") }; accounts != document.end() && accounts->is_object())
    {
        if (const auto chesscom{ accounts->find("chesscom") }; chesscom != accounts->end() && chesscom->is_object())
        {
            std::string username;
            Read(*chesscom, "username", username);
            settings.accounts.chesscom.username = CleanUsername(username);

            // A text that is none of the periods (an old or a changed file) gives the default.
            std::string period;
            Read(*chesscom, "period", period);
            settings.accounts.chesscom.period = period_from_code(period).value_or(DEFAULT_PERIOD);
        }
    }

    if (const auto it{ document.find("training") }; it != document.end() && it->is_object())
    {
        // A text that cannot be a file name is no id: a new one is made when it is needed.
        std::string deviceId;
        Read(*it, "deviceId", deviceId);
        settings.training.deviceId = is_valid_id(deviceId) ? deviceId : std::string{};

        Read(*it, "newCardsPerDay", settings.training.newCardsPerDay);
        settings.training.newCardsPerDay = Settings::Training::ClampNewCards(settings.training.newCardsPerDay);
    }

    if (const auto it{ document.find("files") }; it != document.end() && it->is_object())
    {
        std::string pgnFolder;
        Read(*it, "pgnFolder", pgnFolder);
        settings.files.pgnFolder = CleanFolderPath(pgnFolder);
    }

    if (const Json extra = UnknownEntries(document, KnownEntries()); !extra.empty())
    {
        // With sorted keys, the same entries are always the same text, whatever the order in the file was.
        settings.extra = nlohmann::json::parse(extra.dump()).dump();
    }

    return settings;
}

std::string sg::chess::core::settings_to_json(const Settings& t_settings)
{
    Json document = Json::object();

    document["version"] = FORMAT_VERSION;
    document["language"] = IsLanguageCode(t_settings.language) ? t_settings.language : Settings::AUTO_LANGUAGE;
    document["appearance"]["boardTheme"] = std::string{ board_theme_code(t_settings.appearance.boardTheme) };
    document["engine"]["path"] = CleanEnginePath(t_settings.engine.path);
    document["analysis"]["engineOnAtStart"] = t_settings.analysis.engineOnAtStart;
    document["analysis"]["maxDepth"] = Settings::Analysis::ClampLiveDepth(t_settings.analysis.maxDepth);
    document["analysis"]["assessmentDepth"] =
        Settings::Analysis::ClampAssessmentDepth(t_settings.analysis.assessmentDepth);
    document["accounts"]["chesscom"]["username"] = CleanUsername(t_settings.accounts.chesscom.username);
    document["accounts"]["chesscom"]["period"] = std::string{ period_code(t_settings.accounts.chesscom.period) };
    document["training"]["deviceId"] = is_valid_id(t_settings.training.deviceId) ? t_settings.training.deviceId : "";
    document["training"]["newCardsPerDay"] = Settings::Training::ClampNewCards(t_settings.training.newCardsPerDay);
    document["files"]["pgnFolder"] = CleanFolderPath(t_settings.files.pgnFolder);

    if (!t_settings.extra.empty())
    {
        if (const Json extra = Json::parse(t_settings.extra, nullptr, false); extra.is_object())
        {
            Merge(document, extra);
        }
    }

    return document.dump(INDENT) + "\n";
}

bool sg::chess::core::ensure_device_id(Settings& t_settings)
{
    if (is_valid_id(t_settings.training.deviceId))
    {
        return false;
    }

    t_settings.training.deviceId = make_uuid();

    return true;
}
