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
#include "core/Util.h"

namespace
{
    // A new empty folder that takes the place of a home folder.
    std::filesystem::path MakeHome(const std::string& t_name)
    {
        const std::filesystem::path home{ std::filesystem::temp_directory_path() / ("sharpblunder-test-" + t_name) };

        std::filesystem::remove_all(home);
        std::filesystem::create_directories(home);

        return home;
    }

    void MakeFile(const std::filesystem::path& t_path, const std::string& t_text)
    {
        std::filesystem::create_directories(t_path.parent_path());
        std::ofstream{ t_path } << t_text;
    }

    std::string ReadFile(const std::filesystem::path& t_path)
    {
        std::string text;
        std::ifstream{ t_path } >> text;

        return text;
    }

    void TestNewHome()
    {
        const std::filesystem::path home{ MakeHome("new") };

        const std::filesystem::path dir{ sg::chess::core::data_dir_in(home) };

        // The folder is named SharpBlunder, it is made, and it is not hidden.
        CHECK(dir == home / "SharpBlunder");
        CHECK(std::filesystem::is_directory(dir));
        CHECK(dir.filename().string().front() != '.');
        CHECK(!std::filesystem::exists(home / ".chess"));

        // A second call finds the same folder and keeps what is in it.
        MakeFile(dir / "games" / "a.pgn", "first");
        CHECK(sg::chess::core::data_dir_in(home) == dir);
        CHECK(ReadFile(dir / "games" / "a.pgn") == "first");

        std::filesystem::remove_all(home);
    }

    void TestOtherFoldersAreLeftAlone()
    {
        const std::filesystem::path home{ MakeHome("other") };
        MakeFile(home / ".chess" / "games" / "other.pgn", "other");

        const std::filesystem::path dir{ sg::chess::core::data_dir_in(home) };

        // A folder of another program with the name of an earlier version is not touched: nothing is moved or read.
        CHECK(dir == home / "SharpBlunder");
        CHECK(std::filesystem::is_directory(dir));
        CHECK(std::filesystem::is_empty(dir));
        CHECK(ReadFile(home / ".chess" / "games" / "other.pgn") == "other");

        std::filesystem::remove_all(home);
    }

    void TestTextFiles()
    {
        const std::filesystem::path home{ MakeHome("files") };
        const std::filesystem::path file{ home / "a" / "b" / "text.txt" };

        // The folders are made. The file has what was written, also line breaks and zero bytes.
        const std::string text{ std::string{ "line 1\r\nline 2\n" } + '\0' + "end" };
        CHECK(!sg::chess::core::write_text_file_atomic(file, text).has_value());
        CHECK(sg::chess::core::read_text_file(file) == text);
        CHECK(!std::filesystem::exists(std::filesystem::path{ file }.concat(".tmp")));

        // Writing again replaces the file.
        CHECK(!sg::chess::core::write_text_file_atomic(file, "new").has_value());
        CHECK(sg::chess::core::read_text_file(file) == "new");

        // An empty text is a file, too.
        CHECK(!sg::chess::core::write_text_file_atomic(file, "").has_value());
        CHECK(sg::chess::core::read_text_file(file) == "");

        // Nothing there, or a folder: nothing to read.
        CHECK(!sg::chess::core::read_text_file(home / "missing.txt").has_value());
        CHECK(!sg::chess::core::read_text_file(home).has_value());

        // A file cannot be made where a folder is needed. The error is a text, not an exception.
        CHECK(sg::chess::core::write_text_file_atomic(file / "inside.txt", "x").has_value());
        CHECK(sg::chess::core::write_text_file_atomic(home, "x").has_value());
        CHECK(std::filesystem::is_directory(home));

        std::filesystem::remove_all(home);
    }
} // namespace

void TestStockfishPath()
{
    char program[]{ "SharpBlunder" };
    char arg[]{ "/from/argument" };
    char empty[]{ "" };
    char* withArgument[]{ program, arg };
    char* withEmptyArgument[]{ program, empty };
    char* withoutArgument[]{ program };

    unsetenv("STOCKFISH");

    // Nothing said: the name, which is looked up in the PATH.
    CHECK(sg::chess::core::stockfish_path(1, withoutArgument) == "stockfish");
    CHECK(sg::chess::core::stockfish_path(0, nullptr) == "stockfish");

    // The path of the settings is the next choice.
    CHECK(sg::chess::core::stockfish_path(1, withoutArgument, "/from/settings") == "/from/settings");
    CHECK(sg::chess::core::stockfish_path(2, withEmptyArgument, "/from/settings") == "/from/settings");
    CHECK(sg::chess::core::stockfish_path(1, withoutArgument, "") == "stockfish");

    // The environment is before the settings.
    setenv("STOCKFISH", "/from/environment", 1);
    CHECK(sg::chess::core::stockfish_path(1, withoutArgument, "/from/settings") == "/from/environment");
    setenv("STOCKFISH", "", 1);
    CHECK(sg::chess::core::stockfish_path(1, withoutArgument, "/from/settings") == "/from/settings");
    setenv("STOCKFISH", "/from/environment", 1);

    // The command line is before everything.
    CHECK(sg::chess::core::stockfish_path(2, withArgument, "/from/settings") == "/from/argument");

    unsetenv("STOCKFISH");
}

int main()
{
    TestStockfishPath();
    TestNewHome();
    TestOtherFoldersAreLeftAlone();
    TestTextFiles();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
