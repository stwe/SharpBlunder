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
    namespace fs = std::filesystem;
    namespace core = sg::chess::core;

    // A file with this many bytes in it. Folders on the way are made.
    void Write(const fs::path& t_path, const std::size_t t_bytes)
    {
        fs::create_directories(t_path.parent_path());
        std::ofstream file{ t_path, std::ios::binary };
        file << std::string(t_bytes, 'x');
    }

    // A data folder with everything that the program makes, and files that it does not make.
    // The sizes are chosen so that every sum is easy to check by hand.
    fs::path MakeData(const std::string& t_name)
    {
        const fs::path home{ fs::temp_directory_path() / ("sharpblunder-test-" + t_name) };
        fs::remove_all(home);

        const fs::path data{ home / "SharpBlunder" };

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
        const fs::path data{ MakeData("data-find") };

        const auto cache{ core::data_files(data, core::DataKind::CHESSCOM_CACHE) };
        CHECK(cache.size() == 6);
        CHECK(core::data_usage(data, core::DataKind::CHESSCOM_CACHE).files == 6);
        CHECK(core::data_usage(data, core::DataKind::CHESSCOM_CACHE).bytes == 1165);

        CHECK(core::data_usage(data, core::DataKind::ANALYSES).files == 3);
        CHECK(core::data_usage(data, core::DataKind::ANALYSES).bytes == 603);

        CHECK(core::data_usage(data, core::DataKind::GAMES).files == 2);
        CHECK(core::data_usage(data, core::DataKind::GAMES).bytes == 110);

        // The list is sorted, and nothing is in it twice.
        const auto games{ core::data_files(data, core::DataKind::GAMES) };
        CHECK(games.size() == 2 && games[0].filename() == "a.pgn" && games[1].filename() == "b.pgn");
    }

    void TestNothingThere()
    {
        const fs::path empty{ fs::temp_directory_path() / "sharpblunder-test-data-empty" };
        fs::remove_all(empty);

        // No folder at all, and an empty one: nothing is found and nothing fails.
        for (const core::DataKind kind : core::ALL_DATA_KINDS)
        {
            CHECK(core::data_files(empty, kind).empty());
            CHECK(core::data_usage(empty, kind).files == 0);
            CHECK(core::clear_data(empty, kind).removed == 0);
            CHECK(core::clear_data(empty, kind).failed == 0);
        }

        fs::create_directories(empty / "chesscom");
        CHECK(core::data_files(empty, core::DataKind::CHESSCOM_CACHE).empty());
    }

    void TestClearCache()
    {
        const fs::path data{ MakeData("data-clear-cache") };
        const auto result{ core::clear_data(data, core::DataKind::CHESSCOM_CACHE) };

        CHECK(result.removed == 6);
        CHECK(result.failed == 0);
        CHECK(core::data_usage(data, core::DataKind::CHESSCOM_CACHE).files == 0);

        // The folder of the user without other files is gone. The one that holds other files stays, with them.
        CHECK(!fs::exists(data / "chesscom/other"));
        CHECK(fs::exists(data / "chesscom/steffengo/notes.txt"));
        CHECK(fs::exists(data / "chesscom/steffengo/2026-1.json"));
        CHECK(fs::exists(data / "chesscom/steffengo/2026-11.json.bak"));
        CHECK(fs::exists(data / "chesscom/steffengo/abcd-ef.json"));
        CHECK(fs::exists(data / "chesscom/steffengo/sub/2026-11.json"));
        CHECK(fs::exists(data / "chesscom/stray.json"));
        CHECK(fs::exists(data / "chesscom"));

        // The other kinds and the settings are as they were.
        CHECK(core::data_usage(data, core::DataKind::ANALYSES).files == 3);
        CHECK(core::data_usage(data, core::DataKind::GAMES).files == 2);
        CHECK(fs::exists(data / "settings.json"));

        // A second time there is nothing to do.
        CHECK(core::clear_data(data, core::DataKind::CHESSCOM_CACHE).removed == 0);
    }

    void TestClearAnalyses()
    {
        const fs::path data{ MakeData("data-clear-analyses") };
        const auto result{ core::clear_data(data, core::DataKind::ANALYSES) };

        CHECK(result.removed == 3);
        CHECK(result.failed == 0);
        CHECK(!fs::exists(data / "analysis/lichess"));
        CHECK(fs::exists(data / "analysis/chesscom/readme.md"));
        CHECK(fs::exists(data / "analysis"));

        CHECK(core::data_usage(data, core::DataKind::CHESSCOM_CACHE).files == 6);
        CHECK(core::data_usage(data, core::DataKind::GAMES).files == 2);
    }

    void TestClearGames()
    {
        const fs::path data{ MakeData("data-clear-games") };
        const auto result{ core::clear_data(data, core::DataKind::GAMES) };

        CHECK(result.removed == 2);
        CHECK(result.failed == 0);
        CHECK(!fs::exists(data / "games/a.pgn"));
        CHECK(!fs::exists(data / "games/b.pgn"));

        // Other endings and files in a folder below are not games of the program.
        CHECK(fs::exists(data / "games/c.PGN"));
        CHECK(fs::exists(data / "games/notes.txt"));
        CHECK(fs::exists(data / "games/xpgn"));
        CHECK(fs::exists(data / "games/sub/d.pgn"));
        CHECK(fs::exists(data / "games"));

        CHECK(core::data_usage(data, core::DataKind::CHESSCOM_CACHE).files == 6);
        CHECK(core::data_usage(data, core::DataKind::ANALYSES).files == 3);
    }

    void TestLinksAreNotFollowed()
    {
        const fs::path data{ MakeData("data-links") };
        const fs::path outside{ data.parent_path() / "outside" };
        Write(outside / "2026-12.json", 77);
        Write(outside / "precious.pgn", 88);

        // A link to a file with a name of the cache, and a link to a folder of games and of a user.
        std::error_code ec;
        fs::create_symlink(outside / "2026-12.json", data / "chesscom/steffengo/2026-12.json", ec);
        CHECK(!ec);
        fs::create_symlink(outside, data / "chesscom/linked-user", ec);
        CHECK(!ec);
        fs::create_symlink(outside / "precious.pgn", data / "games/precious.pgn", ec);
        CHECK(!ec);

        CHECK(core::data_files(data, core::DataKind::CHESSCOM_CACHE).size() == 6);
        CHECK(core::data_files(data, core::DataKind::GAMES).size() == 2);

        (void)core::clear_data(data, core::DataKind::CHESSCOM_CACHE);
        (void)core::clear_data(data, core::DataKind::GAMES);

        // What the links point to is untouched, and so are the links.
        CHECK(fs::exists(outside / "2026-12.json"));
        CHECK(fs::exists(outside / "precious.pgn"));
        CHECK(fs::is_symlink(data / "chesscom/steffengo/2026-12.json"));
        CHECK(fs::is_symlink(data / "games/precious.pgn"));
        CHECK(fs::is_symlink(data / "chesscom/linked-user"));
    }

    void TestFormatBytes()
    {
        CHECK(core::format_bytes(0) == "0 B");
        CHECK(core::format_bytes(1) == "1 B");
        CHECK(core::format_bytes(1023) == "1023 B");
        CHECK(core::format_bytes(1024) == "1.0 KB");
        CHECK(core::format_bytes(1536) == "1.5 KB");
        CHECK(core::format_bytes(1000000) == "976.6 KB");
        CHECK(core::format_bytes(1048575) == "1024.0 KB");
        CHECK(core::format_bytes(1048576) == "1.0 MB");
        CHECK(core::format_bytes(2411724) == "2.3 MB");
        CHECK(core::format_bytes(1073741824ULL) == "1.0 GB");
        CHECK(core::format_bytes(5497558138880ULL) == "5120.0 GB");
    }
} // namespace

int main()
{
    TestFind();
    TestNothingThere();
    TestClearCache();
    TestClearAnalyses();
    TestClearGames();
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
