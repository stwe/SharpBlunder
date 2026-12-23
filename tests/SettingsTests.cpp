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

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include "Check.h"
#include "core/Settings.h"
#include "core/Uuid.h"

namespace
{
    // A new empty folder for the files of a test.
    std::filesystem::path MakeFolder(const std::string& t_name)
    {
        const std::filesystem::path folder{ std::filesystem::temp_directory_path() / ("sharpblunder-settings-"
                                                                                      + t_name) };

        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);

        return folder;
    }

    void WriteFile(const std::filesystem::path& t_path, const std::string& t_text)
    {
        std::ofstream{ t_path, std::ios::binary } << t_text;
    }

    std::string ReadFile(const std::filesystem::path& t_path)
    {
        std::ifstream file{ t_path, std::ios::binary };

        return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
    }

    void TestDefaults()
    {
        const sg::chess::core::Settings settings;

        CHECK(settings.language == "auto");
        CHECK(settings.analysis.engineOnAtStart);
        CHECK(settings.extra.empty());

        // An empty object is a file without settings: all defaults.
        const auto parsed{ sg::chess::core::settings_from_json("{}") };
        CHECK(parsed.has_value());
        CHECK(parsed == settings);
    }

    void TestText()
    {
        sg::chess::core::Settings settings;
        settings.language = "de";
        settings.analysis.engineOnAtStart = false;
        settings.accounts.chesscom.username = "SteffenGo";
        settings.accounts.chesscom.period = sg::chess::core::Period::YEAR;
        settings.engine.path = "/opt/stockfish/stockfish";
        settings.appearance.boardTheme = sg::chess::core::BoardTheme::GREEN;

        const std::string text{ sg::chess::core::settings_to_json(settings) };

        // The file is for people, too: indented, with the version first.
        CHECK(text == "{\n  \"version\": 1,\n  \"language\": \"de\",\n  \"appearance\": {\n"
                      "    \"boardTheme\": \"green\"\n  },\n  \"engine\": {\n"
                      "    \"path\": \"/opt/stockfish/stockfish\"\n  },\n  \"analysis\": {\n"
                      "    \"engineOnAtStart\": false,\n    \"maxDepth\": 22,\n    \"assessmentDepth\": 16\n  },\n"
                      "  \"accounts\": {\n    \"chesscom\": {\n"
                      "      \"username\": \"SteffenGo\",\n      \"period\": \"1y\"\n    }\n  },\n"
                      "  \"training\": {\n    \"deviceId\": \"\",\n    \"newCardsPerDay\": 10\n  },\n"
                             "  \"files\": {\n    \"pgnFolder\": \"\"\n  }\n}\n");
        CHECK(sg::chess::core::settings_from_json(text) == settings);
    }

    void TestWrongValues()
    {
        // Entries with a wrong type or a nonsense value fall back to their defaults, the others are read.
        auto settings{ sg::chess::core::settings_from_json(
                R"({"language": 5, "analysis": {"engineOnAtStart": "yes"}})") };
        CHECK(settings.has_value());
        CHECK(settings->language == "auto");
        CHECK(settings->analysis.engineOnAtStart);

        settings = sg::chess::core::settings_from_json(R"({"language": "de", "analysis": {"engineOnAtStart": false}})");
        CHECK(settings->language == "de");
        CHECK(!settings->analysis.engineOnAtStart);

        CHECK(sg::chess::core::settings_from_json(R"({"language": "../etc"})")->language == "auto");
        CHECK(sg::chess::core::settings_from_json(R"({"language": ""})")->language == "auto");
        CHECK(sg::chess::core::settings_from_json(R"({"language": "pt_BR"})")->language == "pt_BR");
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": 7})")->analysis.engineOnAtStart);
        CHECK(sg::chess::core::settings_from_json(
                R"({"analysis": {"engineOnAtStart": false}, "language": null})")->language == "auto");

        // Settings that are wrong in memory are not written.
        sg::chess::core::Settings broken;
        broken.language = "no way";
        CHECK(sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(broken))->language == "auto");
    }

    void TestNotJson()
    {
        CHECK(!sg::chess::core::settings_from_json(""));
        CHECK(!sg::chess::core::settings_from_json("language = de"));
        CHECK(!sg::chess::core::settings_from_json("[1, 2]"));
        CHECK(!sg::chess::core::settings_from_json("\"de\""));
        CHECK(!sg::chess::core::settings_from_json("{\"language\": "));
    }

    void TestUnknownEntries()
    {
        // A later version has added entries. This version keeps them, in the file, when it saves.
        const auto settings{ sg::chess::core::settings_from_json(R"({
            "version": 2,
            "language": "de",
            "theme": "dark",
            "analysis": {"engineOnAtStart": false, "maxDepth": 30},
            "engine": {"threads": 4}
        })") };

        CHECK(settings.has_value());
        CHECK(settings->language == "de");
        CHECK(!settings->extra.empty());

        const std::string text{ sg::chess::core::settings_to_json(*settings) };
        CHECK(text.find("\"theme\": \"dark\"") != std::string::npos);
        CHECK(text.find("\"maxDepth\": 30") != std::string::npos);
        CHECK(text.find("\"threads\": 4") != std::string::npos);

        // The known entries are written once, with the values of the settings and not with the old ones.
        sg::chess::core::Settings changed{ *settings };
        changed.language = "en";
        const std::string changedText{ sg::chess::core::settings_to_json(changed) };
        CHECK(changedText.find("\"language\": \"en\"") != std::string::npos);
        CHECK(changedText.find("\"language\": \"de\"") == std::string::npos);
        CHECK(sg::chess::core::settings_from_json(changedText) == changed);

        // The version of this program is written.
        CHECK(changedText.find("\"version\": 1") != std::string::npos);
    }

    void TestDepths()
    {
        // The defaults: the live analysis stops at depth 22, a game is analyzed at depth 16.
        CHECK(sg::chess::core::Settings{}.analysis.maxDepth == 22);
        CHECK(sg::chess::core::Settings{}.analysis.assessmentDepth == 16);
        CHECK(sg::chess::core::settings_from_json("{}")->analysis.maxDepth == 22);
        CHECK(sg::chess::core::settings_from_json("{}")->analysis.assessmentDepth == 16);

        // Values are read and written again.
        auto settings{ sg::chess::core::settings_from_json(
                R"({"analysis": {"maxDepth": 30, "assessmentDepth": 20}})") };
        CHECK(settings->analysis.maxDepth == 30);
        CHECK(settings->analysis.assessmentDepth == 20);
        CHECK(sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(*settings)) == settings);

        // 0 means "no limit" for the live analysis, and it is kept.
        settings = sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": 0}})");
        CHECK(settings->analysis.maxDepth == 0);
        CHECK(sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(*settings))->analysis.maxDepth
              == 0);

        // Too small and too large values are moved into the range. Nonsense gets the default.
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": 3}})")->analysis.maxDepth == 6);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": 500}})")->analysis.maxDepth == 60);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": -4}})")->analysis.maxDepth == 22);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": 99999999999999}})")->analysis.maxDepth
              == 60);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"assessmentDepth": 0}})")->analysis.assessmentDepth
              == 16);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"assessmentDepth": -1}})")->analysis.assessmentDepth
              == 16);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"assessmentDepth": 2}})")->analysis.assessmentDepth
              == 6);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"assessmentDepth": 100}})")->analysis.assessmentDepth
              == 40);

        // Another type is nonsense, too, and so is a number with a fraction.
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": "deep"}})")->analysis.maxDepth == 22);
        CHECK(sg::chess::core::settings_from_json(R"({"analysis": {"maxDepth": 20.5}})")->analysis.maxDepth == 22);
        CHECK(sg::chess::core::settings_from_json(
                R"({"analysis": {"assessmentDepth": null}})")->analysis.assessmentDepth == 16);

        // Settings that are wrong in memory are not written.
        sg::chess::core::Settings broken;
        broken.analysis.maxDepth = 1000;
        broken.analysis.assessmentDepth = -3;
        const auto written{ sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(broken)) };
        CHECK(written->analysis.maxDepth == 60);
        CHECK(written->analysis.assessmentDepth == 16);

        // The clamp functions can be used for the input field.
        CHECK(sg::chess::core::Settings::Analysis::ClampLiveDepth(0) == 0);
        CHECK(sg::chess::core::Settings::Analysis::ClampLiveDepth(1) == 6);
        CHECK(sg::chess::core::Settings::Analysis::ClampLiveDepth(60) == 60);
        CHECK(sg::chess::core::Settings::Analysis::ClampLiveDepth(61) == 60);
        CHECK(sg::chess::core::Settings::Analysis::ClampAssessmentDepth(40) == 40);
        CHECK(sg::chess::core::Settings::Analysis::ClampAssessmentDepth(41) == 40);
    }

    void TestAccounts()
    {
        // The default: no name.
        CHECK(sg::chess::core::Settings{}.accounts.chesscom.username.empty());
        CHECK(sg::chess::core::settings_from_json("{}")->accounts.chesscom.username.empty());

        // A name is read, and written again.
        auto settings{ sg::chess::core::settings_from_json(
                R"({"accounts": {"chesscom": {"username": "SteffenGo"}}})") };
        CHECK(settings.has_value());
        CHECK(settings->accounts.chesscom.username == "SteffenGo");
        CHECK(settings->extra.empty());
        CHECK(sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(*settings)) == settings);

        // White space around the name is not part of it. A name that cannot be one is not kept.
        CHECK(sg::chess::core::settings_from_json(R"({"accounts": {"chesscom": {"username": "  Me \t"}}})")
                  ->accounts.chesscom.username == "Me");
        CHECK(sg::chess::core::settings_from_json(R"({"accounts": {"chesscom": {"username": "a\nb"}}})")
                  ->accounts.chesscom.username.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"accounts": {"chesscom": {"username": 42}}})")
                  ->accounts.chesscom.username.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"accounts": {"chesscom": "SteffenGo"}})")
                  ->accounts.chesscom.username.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"accounts": []})")->accounts.chesscom.username.empty());
        CHECK(sg::chess::core::settings_from_json("{\"accounts\": {\"chesscom\": {\"username\": \""
                                                  + std::string(51, 'x') + "\"}}}")
                  ->accounts.chesscom.username.empty());

        // Accounts of other sites and other entries of this account belong to a later version: they are kept.
        settings = sg::chess::core::settings_from_json(R"({"accounts": {"chesscom": {"username": "Me", "token": "t"},
                                                       "lichess": {"username": "Other"}}})");
        CHECK(settings->accounts.chesscom.username == "Me");
        CHECK(!settings->extra.empty());

        sg::chess::core::Settings changed{ *settings };
        changed.accounts.chesscom.username = "You";
        const std::string text{ sg::chess::core::settings_to_json(changed) };
        CHECK(text.find("\"lichess\"") != std::string::npos);
        CHECK(text.find("\"Other\"") != std::string::npos);
        CHECK(text.find("\"token\": \"t\"") != std::string::npos);
        CHECK(text.find("\"You\"") != std::string::npos);
        CHECK(text.find("\"Me\"") == std::string::npos);
        CHECK(sg::chess::core::settings_from_json(text) == changed);

        // The colours of the board: brown if there is nothing, and also if the text is none of the themes.
        CHECK(sg::chess::core::Settings{}.appearance.boardTheme == sg::chess::core::BoardTheme::BROWN);
        CHECK(sg::chess::core::settings_from_json("{}")->appearance.boardTheme == sg::chess::core::BoardTheme::BROWN);
        CHECK(sg::chess::core::settings_from_json(R"({"appearance": {"boardTheme": "blue"}})")->appearance.boardTheme
              == sg::chess::core::BoardTheme::BLUE);
        CHECK(sg::chess::core::settings_from_json(R"({"appearance": {"boardTheme": "pink"}})")->appearance.boardTheme
              == sg::chess::core::BoardTheme::BROWN);
        CHECK(sg::chess::core::settings_from_json(R"({"appearance": {"boardTheme": 3}})")->appearance.boardTheme
              == sg::chess::core::BoardTheme::BROWN);
        CHECK(sg::chess::core::settings_from_json(R"({"appearance": "green"})")->appearance.boardTheme
              == sg::chess::core::BoardTheme::BROWN);
        CHECK(sg::chess::core::settings_from_json(R"({"appearance": {"boardTheme": "gray"}})")->extra.empty());

        // The path of the engine: nothing if there is none, and a text that is no path is not kept.
        CHECK(sg::chess::core::Settings{}.engine.path.empty());
        CHECK(sg::chess::core::settings_from_json("{}")->engine.path.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"engine": {"path": "/usr/bin/stockfish"}})")->engine.path
              == "/usr/bin/stockfish");
        CHECK(sg::chess::core::settings_from_json(R"({"engine": {"path": "  /opt/sf  "}})")->engine.path == "/opt/sf");
        CHECK(sg::chess::core::settings_from_json(R"({"engine": {"path": "/opt/\nsf"}})")->engine.path.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"engine": {"path": 7}})")->engine.path.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"engine": 7})")->engine.path.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"engine": {"path": "/a"}})")->extra.empty());
        CHECK(sg::chess::core::settings_from_json("{\"engine\": {\"path\": \"" + std::string(1025, 'a')
                                                  + "\"}}")->engine.path.empty());
        CHECK(sg::chess::core::settings_from_json("{\"engine\": {\"path\": \"/" + std::string(1023, 'a')
                                                  + "\"}}")->engine.path.size()
              == 1024);

        // The period of the list of games: 90 days if there is none, and also if it is not one of the known ones.
        CHECK(sg::chess::core::Settings{}.accounts.chesscom.period == sg::chess::core::Period::DAYS_90);
        CHECK(sg::chess::core::settings_from_json("{}")->accounts.chesscom.period == sg::chess::core::Period::DAYS_90);
        CHECK(sg::chess::core::settings_from_json(
                R"({"accounts": {"chesscom": {"period": "7d"}}})")->accounts.chesscom.period
              == sg::chess::core::Period::DAYS_7);
        CHECK(sg::chess::core::settings_from_json(
                R"({"accounts": {"chesscom": {"period": "all"}}})")->accounts.chesscom.period
              == sg::chess::core::Period::ALL);
        CHECK(sg::chess::core::settings_from_json(
                R"({"accounts": {"chesscom": {"period": "2y"}}})")->accounts.chesscom.period
              == sg::chess::core::Period::DAYS_90);
        CHECK(sg::chess::core::settings_from_json(
                R"({"accounts": {"chesscom": {"period": 30}}})")->accounts.chesscom.period
              == sg::chess::core::Period::DAYS_90);

        // The entry is known: it does not end up in the unknown entries.
        CHECK(sg::chess::core::settings_from_json(R"({"accounts": {"chesscom": {"period": "30d"}}})")->extra.empty());

        // A file of an older version, without accounts, is fine.
        CHECK(sg::chess::core::settings_from_json(
                R"({"version": 1, "language": "de"})")->accounts.chesscom.username.empty());
    }

    void TestFiles()
    {
        const std::filesystem::path folder{ MakeFolder("files") };
        const std::filesystem::path path{ folder / "sub" / "settings.json" };

        // No file: the defaults, and no problem.
        auto loaded{ sg::chess::core::load_settings(path) };
        CHECK(loaded.settings == sg::chess::core::Settings{});
        CHECK(loaded.problem.empty());

        // Saving makes the folder, and leaves no temporary file.
        sg::chess::core::Settings settings;
        settings.language = "de";
        settings.analysis.engineOnAtStart = false;
        CHECK(!sg::chess::core::save_settings(path, settings));
        CHECK(std::filesystem::exists(path));
        CHECK(!std::filesystem::exists(folder / "sub" / "settings.json.tmp"));

        loaded = sg::chess::core::load_settings(path);
        CHECK(loaded.settings == settings);
        CHECK(loaded.problem.empty());

        // Saving again replaces the file.
        settings.language = "en";
        CHECK(!sg::chess::core::save_settings(path, settings));
        CHECK(sg::chess::core::load_settings(path).settings.language == "en");

        std::filesystem::remove_all(folder);
    }

    void TestBrokenFile()
    {
        const std::filesystem::path folder{ MakeFolder("broken") };
        const std::filesystem::path path{ folder / "settings.json" };

        // A file that is not JSON is kept as .bak, and the program starts with the defaults.
        WriteFile(path, "this is { not json");
        auto loaded{ sg::chess::core::load_settings(path) };
        CHECK(loaded.settings == sg::chess::core::Settings{});
        CHECK(!loaded.problem.empty());
        CHECK(!std::filesystem::exists(path));
        CHECK(ReadFile(folder / "settings.json.bak") == "this is { not json");

        // The next broken file replaces the old backup. Nothing throws.
        WriteFile(path, "[]");
        loaded = sg::chess::core::load_settings(path);
        CHECK(!loaded.problem.empty());
        CHECK(ReadFile(folder / "settings.json.bak") == "[]");

        // A folder where the file should be: reading fails, but nothing throws.
        std::filesystem::create_directories(folder / "dir.json");
        CHECK(sg::chess::core::load_settings(folder / "dir.json").settings == sg::chess::core::Settings{});

        std::filesystem::remove_all(folder);
    }

    void TestUnwritable()
    {
        const std::filesystem::path folder{ MakeFolder("unwritable") };

        // The place of the file is a folder: the error is reported, and nothing throws.
        std::filesystem::create_directories(folder / "settings.json");
        CHECK(sg::chess::core::save_settings(folder / "settings.json", sg::chess::core::Settings{}).has_value());
        CHECK(!std::filesystem::exists(folder / "settings.json.tmp"));

        std::filesystem::remove_all(folder);
    }

    void TestFileDialogFolder()
    {
        // Default: no folder yet.
        CHECK(sg::chess::core::Settings{}.files.pgnFolder.empty());
        CHECK(sg::chess::core::settings_from_json("{}")->files.pgnFolder.empty());

        // Read and write, with spaces at the ends cut off.
        const auto read{ sg::chess::core::settings_from_json(R"({"files": {"pgnFolder": "  /home/me/Downloads "}})") };
        CHECK(read.has_value() && read->files.pgnFolder == "/home/me/Downloads");
        CHECK(read.has_value()
              && sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(*read)) == read);

        // A value of the wrong type, a text with a control character and a text that is too long give no folder.
        CHECK(sg::chess::core::settings_from_json(R"({"files": {"pgnFolder": 5}})")->files.pgnFolder.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"files": {"pgnFolder": "/a\nb"}})")->files.pgnFolder.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"files": "x"})")->files.pgnFolder.empty());

        sg::chess::core::Settings wild;
        wild.files.pgnFolder = "/" + std::string(sg::chess::core::Settings::MAX_FOLDER_PATH_LENGTH, 'a');
        CHECK(sg::chess::core::settings_to_json(wild).find("\"pgnFolder\": \"\"") != std::string::npos);
        CHECK(sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(wild))->files.pgnFolder.empty());

        wild.files.pgnFolder = std::string(sg::chess::core::Settings::MAX_FOLDER_PATH_LENGTH, 'a');
        CHECK(sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(wild))->files.pgnFolder
              == wild.files.pgnFolder);

        // Entries of the group that this version does not know are kept.
        const auto future{ sg::chess::core::settings_from_json(R"({"files": {"pgnFolder": "/x", "future": 1}})") };
        CHECK(future.has_value()
              && sg::chess::core::settings_to_json(*future).find("\"future\"") != std::string::npos);
    }

    void TestTraining()
    {
        // Defaults: no device id yet, ten new cards a day.
        const sg::chess::core::Settings defaults;
        CHECK(defaults.training.deviceId.empty());
        CHECK(defaults.training.newCardsPerDay == 10);

        // Read and write.
        const auto read{ sg::chess::core::settings_from_json(
            R"({"training": {"deviceId": "laptop-1", "newCardsPerDay": 25}})") };
        CHECK(read.has_value() && read->training.deviceId == "laptop-1" && read->training.newCardsPerDay == 25);
        CHECK(read.has_value()
              && sg::chess::core::settings_from_json(sg::chess::core::settings_to_json(*read)) == read);

        // An id that cannot be a file name is dropped. So is a value of the wrong type.
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"deviceId": "../evil"}})")
                  ->training.deviceId.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"deviceId": "a/b"}})")->training.deviceId.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"deviceId": 5}})")->training.deviceId.empty());
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"newCardsPerDay": "many"}})")
                  ->training.newCardsPerDay
              == 10);

        // The number of new cards stays in its range, when it is read and when it is written.
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"newCardsPerDay": 0}})")->training.newCardsPerDay
              == 1);
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"newCardsPerDay": -4}})")->training.newCardsPerDay
              == 1);
        CHECK(sg::chess::core::settings_from_json(R"({"training": {"newCardsPerDay": 500}})")->training.newCardsPerDay
              == 200);

        sg::chess::core::Settings wild;
        wild.training.newCardsPerDay = 9999;
        wild.training.deviceId = "bad id";
        const std::string text{ sg::chess::core::settings_to_json(wild) };
        CHECK(text.find("\"newCardsPerDay\": 200") != std::string::npos);
        CHECK(text.find("\"deviceId\": \"\"") != std::string::npos);

        // Entries of the group that this version does not know are kept.
        const auto future{ sg::chess::core::settings_from_json(
            R"({"training": {"deviceId": "d1", "future": [1, 2]}})") };
        CHECK(future.has_value()
              && sg::chess::core::settings_to_json(*future).find("\"future\"") != std::string::npos);
    }

    void TestDeviceId()
    {
        sg::chess::core::Settings settings;

        // No id: one is made, and the caller is told to save.
        CHECK(sg::chess::core::ensure_device_id(settings));
        CHECK(sg::chess::core::is_uuid(settings.training.deviceId));

        // An id that is there stays.
        const std::string id{ settings.training.deviceId };
        CHECK(!sg::chess::core::ensure_device_id(settings));
        CHECK(settings.training.deviceId == id);

        sg::chess::core::Settings named;
        named.training.deviceId = "my-phone";
        CHECK(!sg::chess::core::ensure_device_id(named));
        CHECK(named.training.deviceId == "my-phone");

        // An id that cannot be used is replaced.
        sg::chess::core::Settings broken;
        broken.training.deviceId = "../x";
        CHECK(sg::chess::core::ensure_device_id(broken));
        CHECK(sg::chess::core::is_uuid(broken.training.deviceId));

        // Two devices get different ids.
        sg::chess::core::Settings other;
        CHECK(sg::chess::core::ensure_device_id(other));
        CHECK(other.training.deviceId != id);
    }
} // namespace

int main()
{
    TestDefaults();
    TestText();
    TestWrongValues();
    TestNotJson();
    TestUnknownEntries();
    TestDepths();
    TestAccounts();
    TestTraining();
    TestFileDialogFolder();
    TestDeviceId();
    TestFiles();
    TestBrokenFile();
    TestUnwritable();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
