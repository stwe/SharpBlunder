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
#include "core/DataFiles.h"

namespace
{
    // A file with this many bytes in it. Folders on the way are made.
    void Write(const std::filesystem::path& t_path, const std::size_t t_bytes)
    {
        std::filesystem::create_directories(t_path.parent_path());
        std::ofstream file{ t_path, std::ios::binary };
        file << std::string(t_bytes, 'x');
    }

    // A data folder with everything that the program makes, and files that it does not make.
    // The sizes are chosen so that every sum is easy to check by hand.
    std::filesystem::path MakeData(const std::string& t_name)
    {
        const std::filesystem::path home{ std::filesystem::temp_directory_path() / ("sharpblunder-test-" + t_name) };
        std::filesystem::remove_all(home);

        const std::filesystem::path data{ home / "SharpBlunder" };

        // chess.com: the five names of one user, and one file of another user (6 files, 1165 bytes).
        Write(data / "chesscom/steffengo/archives.json", 10);
        Write(data / "chesscom/steffengo/archives.meta.json", 20);
        Write(data / "chesscom/steffengo/2026-11.json", 1000);
        Write(data / "chesscom/steffengo/2026-11.meta.json", 30);
        Write(data / "chesscom/steffengo/2026-11.json.tmp", 5);
        Write(data / "chesscom/other/2026-10.json", 100);

        // ... and what is not the cache: other names, a month that is not one, the wrong depth.
        Write(data / "chesscom/steffengo/notes.txt", 7);
        Write(data / "chesscom/steffengo/2026-1.json", 7);
        Write(data / "chesscom/steffengo/2026-11.json.bak", 7);
        Write(data / "chesscom/steffengo/abcd-ef.json", 7);
        Write(data / "chesscom/stray.json", 7);
        Write(data / "chesscom/steffengo/sub/2026-11.json", 7);

        // Analyses: 3 files, 603 bytes, and a file that is none.
        Write(data / "analysis/chesscom/123.json", 200);
        Write(data / "analysis/chesscom/124.json.tmp", 3);
        Write(data / "analysis/lichess/abc.json", 400);
        Write(data / "analysis/chesscom/readme.md", 11);

        // Games: 2 files, 110 bytes, and files that are none (the ending must be exactly ".pgn").
        Write(data / "games/a.pgn", 50);
        Write(data / "games/b.pgn", 60);
        Write(data / "games/c.PGN", 5);
        Write(data / "games/notes.txt", 5);
        Write(data / "games/xpgn", 5);
        Write(data / "games/sub/d.pgn", 9);

        // The settings are not data of a kind.
        Write(data / "settings.json", 40);

        return data;
    }

    void TestFind()
    {
        const std::filesystem::path data{ MakeData("data-find") };

        const auto cache{ sg::chess::core::data_files(data, sg::chess::core::DataKind::CHESSCOM_CACHE) };
        CHECK(cache.size() == 6);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::CHESSCOM_CACHE).files == 6);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::CHESSCOM_CACHE).bytes == 1165);

        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::ANALYSES).files == 3);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::ANALYSES).bytes == 603);

        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::GAMES).files == 2);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::GAMES).bytes == 110);

        // The list is sorted, and nothing is in it twice.
        const auto games{ sg::chess::core::data_files(data, sg::chess::core::DataKind::GAMES) };
        CHECK(games.size() == 2 && games[0].filename() == "a.pgn" && games[1].filename() == "b.pgn");
    }

    void TestNothingThere()
    {
        const std::filesystem::path empty{ std::filesystem::temp_directory_path() / "sharpblunder-test-data-empty" };
        std::filesystem::remove_all(empty);

        // No folder at all, and an empty one: nothing is found and nothing fails.
        for (const sg::chess::core::DataKind kind : sg::chess::core::ALL_DATA_KINDS)
        {
            CHECK(sg::chess::core::data_files(empty, kind).empty());
            CHECK(sg::chess::core::data_usage(empty, kind).files == 0);
            CHECK(sg::chess::core::clear_data(empty, kind).removed == 0);
            CHECK(sg::chess::core::clear_data(empty, kind).failed == 0);
        }

        std::filesystem::create_directories(empty / "chesscom");
        CHECK(sg::chess::core::data_files(empty, sg::chess::core::DataKind::CHESSCOM_CACHE).empty());
    }

    void TestClearCache()
    {
        const std::filesystem::path data{ MakeData("data-clear-cache") };
        const auto result{ sg::chess::core::clear_data(data, sg::chess::core::DataKind::CHESSCOM_CACHE) };

        CHECK(result.removed == 6);
        CHECK(result.failed == 0);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::CHESSCOM_CACHE).files == 0);

        // The folder of the user without other files is gone. The one that holds other files stays, with them.
        CHECK(!std::filesystem::exists(data / "chesscom/other"));
        CHECK(std::filesystem::exists(data / "chesscom/steffengo/notes.txt"));
        CHECK(std::filesystem::exists(data / "chesscom/steffengo/2026-1.json"));
        CHECK(std::filesystem::exists(data / "chesscom/steffengo/2026-11.json.bak"));
        CHECK(std::filesystem::exists(data / "chesscom/steffengo/abcd-ef.json"));
        CHECK(std::filesystem::exists(data / "chesscom/steffengo/sub/2026-11.json"));
        CHECK(std::filesystem::exists(data / "chesscom/stray.json"));
        CHECK(std::filesystem::exists(data / "chesscom"));

        // The other kinds and the settings are as they were.
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::ANALYSES).files == 3);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::GAMES).files == 2);
        CHECK(std::filesystem::exists(data / "settings.json"));

        // A second time there is nothing to do.
        CHECK(sg::chess::core::clear_data(data, sg::chess::core::DataKind::CHESSCOM_CACHE).removed == 0);
    }

    void TestClearAnalyses()
    {
        const std::filesystem::path data{ MakeData("data-clear-analyses") };
        const auto result{ sg::chess::core::clear_data(data, sg::chess::core::DataKind::ANALYSES) };

        CHECK(result.removed == 3);
        CHECK(result.failed == 0);
        CHECK(!std::filesystem::exists(data / "analysis/lichess"));
        CHECK(std::filesystem::exists(data / "analysis/chesscom/readme.md"));
        CHECK(std::filesystem::exists(data / "analysis"));

        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::CHESSCOM_CACHE).files == 6);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::GAMES).files == 2);
    }

    void TestClearGames()
    {
        const std::filesystem::path data{ MakeData("data-clear-games") };
        const auto result{ sg::chess::core::clear_data(data, sg::chess::core::DataKind::GAMES) };

        CHECK(result.removed == 2);
        CHECK(result.failed == 0);
        CHECK(!std::filesystem::exists(data / "games/a.pgn"));
        CHECK(!std::filesystem::exists(data / "games/b.pgn"));

        // Other endings and files in a folder below are not games of the program.
        CHECK(std::filesystem::exists(data / "games/c.PGN"));
        CHECK(std::filesystem::exists(data / "games/notes.txt"));
        CHECK(std::filesystem::exists(data / "games/xpgn"));
        CHECK(std::filesystem::exists(data / "games/sub/d.pgn"));
        CHECK(std::filesystem::exists(data / "games"));

        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::CHESSCOM_CACHE).files == 6);
        CHECK(sg::chess::core::data_usage(data, sg::chess::core::DataKind::ANALYSES).files == 3);
    }

    void TestClearAll()
    {
        const std::filesystem::path data{ MakeData("data-clear-all") };
        const auto result{ sg::chess::core::clear_all_data(data) };

        // 6 files of chess.com, 3 analyses and 2 PGN files of the analysis board.
        CHECK(result.removed == 11);
        CHECK(result.failed == 0);

        for (const sg::chess::core::DataKind kind : sg::chess::core::ALL_DATA_KINDS)
        {
            CHECK(sg::chess::core::data_usage(data, kind).files == 0);
        }

        // The settings and the files that are none of the program's stay.
        CHECK(std::filesystem::exists(data / "settings.json"));
        CHECK(std::filesystem::exists(data / "games/c.PGN"));
        CHECK(std::filesystem::exists(data / "games/sub/d.pgn"));
        CHECK(std::filesystem::exists(data / "analysis/chesscom/readme.md"));
        CHECK(std::filesystem::exists(data / "chesscom/stray.json"));

        // A second time there is nothing to do, and a folder that is not there is no error.
        CHECK(sg::chess::core::clear_all_data(data).removed == 0);

        const std::filesystem::path empty{ std::filesystem::temp_directory_path() / "sharpblunder-test-data-none" };
        std::filesystem::remove_all(empty);
        CHECK(sg::chess::core::clear_all_data(empty).removed == 0);
        CHECK(sg::chess::core::clear_all_data(empty).failed == 0);
    }

    void TestClearTraining()
    {
        using sg::chess::core::DataKind;

        const std::filesystem::path data{ MakeData("data-training") };
        Write(data / "repertoire/repertoires/abc-1.json", 10);
        Write(data / "repertoire/repertoires/def_2.json.tmp", 20);
        Write(data / "repertoire/repertoires/my notes.json", 30);
        Write(data / "repertoire/repertoires/abc-1.json.bak", 30);
        Write(data / "repertoire/reviews/device-1.jsonl", 40);
        Write(data / "repertoire/reviews/device-1.json", 50);
        Write(data / "repertoire/reviews/old list.jsonl", 50);

        CHECK(sg::chess::core::data_usage(data, DataKind::REPERTOIRES).files == 2);
        CHECK(sg::chess::core::data_usage(data, DataKind::REPERTOIRES).bytes == 30);
        CHECK(sg::chess::core::data_usage(data, DataKind::REVIEWS).files == 1);
        CHECK(sg::chess::core::data_usage(data, DataKind::REVIEWS).bytes == 40);

        // Each kind leaves the other one alone, and empty folders of analyses are none of its business.
        std::filesystem::create_directories(data / "analysis/empty");
        CHECK(sg::chess::core::clear_data(data, DataKind::REPERTOIRES).removed == 2);
        CHECK(sg::chess::core::data_usage(data, DataKind::REVIEWS).files == 1);
        CHECK(std::filesystem::exists(data / "analysis/empty"));
        CHECK(std::filesystem::exists(data / "repertoire/repertoires/my notes.json"));
        CHECK(std::filesystem::exists(data / "repertoire/repertoires/abc-1.json.bak"));

        // Everything takes the history too.
        CHECK(sg::chess::core::clear_all_data(data).removed == 12);
        CHECK(!std::filesystem::exists(data / "repertoire/reviews/device-1.jsonl"));
        CHECK(std::filesystem::exists(data / "repertoire/reviews/device-1.json"));
        CHECK(std::filesystem::exists(data / "repertoire/reviews/old list.jsonl"));
    }

    void TestLinksAreNotFollowed()
    {
        const std::filesystem::path data{ MakeData("data-links") };
        const std::filesystem::path outside{ data.parent_path() / "outside" };
        Write(outside / "2026-12.json", 77);
        Write(outside / "precious.pgn", 88);

        // A link to a file with a name of the cache, and a link to a folder of games and of a user.
        std::error_code ec;
        std::filesystem::create_symlink(outside / "2026-12.json", data / "chesscom/steffengo/2026-12.json", ec);
        CHECK(!ec);
        std::filesystem::create_symlink(outside, data / "chesscom/linked-user", ec);
        CHECK(!ec);
        std::filesystem::create_symlink(outside / "precious.pgn", data / "games/precious.pgn", ec);
        CHECK(!ec);

        CHECK(sg::chess::core::data_files(data, sg::chess::core::DataKind::CHESSCOM_CACHE).size() == 6);
        CHECK(sg::chess::core::data_files(data, sg::chess::core::DataKind::GAMES).size() == 2);

        (void)sg::chess::core::clear_data(data, sg::chess::core::DataKind::CHESSCOM_CACHE);
        (void)sg::chess::core::clear_data(data, sg::chess::core::DataKind::GAMES);

        // What the links point to is untouched, and so are the links.
        CHECK(std::filesystem::exists(outside / "2026-12.json"));
        CHECK(std::filesystem::exists(outside / "precious.pgn"));
        CHECK(std::filesystem::is_symlink(data / "chesscom/steffengo/2026-12.json"));
        CHECK(std::filesystem::is_symlink(data / "games/precious.pgn"));
        CHECK(std::filesystem::is_symlink(data / "chesscom/linked-user"));
    }

    void TestFormatBytes()
    {
        CHECK(sg::chess::core::format_bytes(0) == "0 B");
        CHECK(sg::chess::core::format_bytes(1) == "1 B");
        CHECK(sg::chess::core::format_bytes(1023) == "1023 B");
        CHECK(sg::chess::core::format_bytes(1024) == "1.0 KB");
        CHECK(sg::chess::core::format_bytes(1536) == "1.5 KB");
        CHECK(sg::chess::core::format_bytes(1000000) == "976.6 KB");
        CHECK(sg::chess::core::format_bytes(1048575) == "1024.0 KB");
        CHECK(sg::chess::core::format_bytes(1048576) == "1.0 MB");
        CHECK(sg::chess::core::format_bytes(2411724) == "2.3 MB");
        CHECK(sg::chess::core::format_bytes(1073741824ULL) == "1.0 GB");
        CHECK(sg::chess::core::format_bytes(5497558138880ULL) == "5120.0 GB");
    }
} // namespace

int main()
{
    TestFind();
    TestNothingThere();
    TestClearCache();
    TestClearAnalyses();
    TestClearGames();
    TestClearAll();
    TestClearTraining();
    TestLinksAreNotFollowed();
    TestFormatBytes();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
