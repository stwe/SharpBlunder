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
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include "Check.h"
#include "core/Log.h"

namespace
{
    namespace fs = std::filesystem;

    using sg::chess::core::Log;

    // A new empty folder for one test.
    fs::path MakeDir(const std::string& t_name)
    {
        const fs::path dir{ fs::temp_directory_path() / ("sharpblunder-test-log-" + t_name) };

        fs::remove_all(dir);
        fs::create_directories(dir);

        return dir;
    }

    // The lines of a file. A file that is not there has none.
    std::vector<std::string> Lines(const fs::path& t_file)
    {
        std::vector<std::string> lines;
        std::ifstream file{ t_file };

        for (std::string line; std::getline(file, line);)
        {
            lines.push_back(line);
        }

        return lines;
    }

    // True if one of the lines contains the text.
    bool Contains(const std::vector<std::string>& t_lines, const std::string& t_text)
    {
        return std::ranges::any_of(t_lines, [&](const std::string& t_line) { return t_line.contains(t_text); });
    }

    // True if the line begins like the lines of the file do: "[2026-12-05 21:00:00.123] [info] [".
    bool HasPrefix(const std::string& t_line, const std::string& t_level)
    {
        return t_line.size() > 30 && t_line[0] == '[' && t_line[5] == '-' && t_line[8] == '-' && t_line[11] == ' '
               && t_line[14] == ':' && t_line[17] == ':' && t_line[20] == '.' && t_line[24] == ']'
               && t_line.substr(26, t_level.size() + 2) == "[" + t_level + "]";
    }

    void TestSilentWithoutInit()
    {
        Log::Shutdown();

        // Nothing is on, and calls do nothing and do not fail: this is how the other tests run.
        for (const Log::Level level : { Log::Level::TRACE, Log::Level::DEBUG, Log::Level::INFO, Log::Level::WARN,
                                        Log::Level::ERROR, Log::Level::CRITICAL })
        {
            CHECK(!Log::IsEnabled(level));
        }

        // "Off" is no level of a message: it is never on, also not when the log is off.
        CHECK(!Log::IsEnabled(Log::Level::OFF));

        Log::Info("nobody hears {}", 1);
        Log::Critical("nobody hears {} {}", "this", 2.5);
        Log::Write(Log::Level::ERROR, "nobody");
        Log::Shutdown();
    }

    void TestLevels()
    {
        const fs::path dir{ MakeDir("levels") };
        const fs::path file{ dir / "a.log" };

        Log::Options options;
        options.file = file;
        options.level = Log::Level::INFO;

        CHECK(!Log::Init(options).has_value());
        CHECK(!Log::IsEnabled(Log::Level::TRACE));
        CHECK(!Log::IsEnabled(Log::Level::DEBUG));
        CHECK(Log::IsEnabled(Log::Level::INFO));
        CHECK(Log::IsEnabled(Log::Level::WARN));
        CHECK(Log::IsEnabled(Log::Level::ERROR));
        CHECK(Log::IsEnabled(Log::Level::CRITICAL));

        Log::Trace("trace text");
        Log::Debug("debug text");
        Log::Info("info text {} {}", 42, std::string{ "chess" });
        Log::Warn("warn text");
        Log::Error("error text");
        Log::Critical("critical text");
        Log::Shutdown();

        // Four lines, in this order, with the format of the file, and none of the two below the level.
        const auto lines{ Lines(file) };
        CHECK(lines.size() == 4);

        if (lines.size() == 4)
        {
            CHECK(HasPrefix(lines[0], "info") && lines[0].ends_with("] info text 42 chess"));
            CHECK(HasPrefix(lines[1], "warning") && lines[1].ends_with("] warn text"));
            CHECK(HasPrefix(lines[2], "error") && lines[2].ends_with("] error text"));
            CHECK(HasPrefix(lines[3], "critical") && lines[3].ends_with("] critical text"));
        }

        // After Shutdown() nothing is written, and nothing is on.
        Log::Info("after the end");
        CHECK(!Log::IsEnabled(Log::Level::CRITICAL));
        CHECK(Lines(file).size() == 4);

        // The level TRACE shows everything.
        const fs::path all{ dir / "all.log" };
        options.file = all;
        options.level = Log::Level::TRACE;
        CHECK(!Log::Init(options).has_value());
        Log::Trace("t");
        Log::Debug("d");
        Log::Shutdown();
        CHECK(Lines(all).size() == 2);

        // The level OFF writes nothing.
        const fs::path off{ dir / "off.log" };
        options.file = off;
        options.level = Log::Level::OFF;
        CHECK(!Log::Init(options).has_value());
        CHECK(!Log::IsEnabled(Log::Level::CRITICAL));
        Log::Critical("nothing");
        Log::Shutdown();
        CHECK(Lines(off).empty());
    }

    void TestDefaultLevel()
    {
#if defined(SB_DEBUG_BUILD)
        CHECK(Log::DefaultLevel() == Log::Level::DEBUG);
#else
        CHECK(Log::DefaultLevel() == Log::Level::INFO);
#endif

        // A level that nobody chose is the default of the build.
        CHECK(Log::Options{}.level == Log::DefaultLevel());
    }

    void TestLevelNames()
    {
        CHECK(Log::LevelFromText("trace") == Log::Level::TRACE);
        CHECK(Log::LevelFromText("debug") == Log::Level::DEBUG);
        CHECK(Log::LevelFromText("info") == Log::Level::INFO);
        CHECK(Log::LevelFromText("warn") == Log::Level::WARN);
        CHECK(Log::LevelFromText("warning") == Log::Level::WARN);
        CHECK(Log::LevelFromText("error") == Log::Level::ERROR);
        CHECK(Log::LevelFromText("critical") == Log::Level::CRITICAL);
        CHECK(Log::LevelFromText("off") == Log::Level::OFF);
        CHECK(Log::LevelFromText("DEBUG") == Log::Level::DEBUG);
        CHECK(Log::LevelFromText("Warning") == Log::Level::WARN);

        CHECK(!Log::LevelFromText("").has_value());
        CHECK(!Log::LevelFromText("verbose").has_value());
        CHECK(!Log::LevelFromText(" info").has_value());
        CHECK(!Log::LevelFromText("info ").has_value());
        CHECK(!Log::LevelFromText("3").has_value());

        CHECK(Log::LevelName(Log::Level::WARN) == "warning");
        CHECK(Log::LevelName(Log::Level::INFO) == "info");
    }

    void TestEnvironment()
    {
        unsetenv("SHARPBLUNDER_LOG");
        CHECK(Log::LevelFromEnvironment(Log::Level::INFO) == Log::Level::INFO);

        setenv("SHARPBLUNDER_LOG", "trace", 1);
        CHECK(Log::LevelFromEnvironment(Log::Level::INFO) == Log::Level::TRACE);

        setenv("SHARPBLUNDER_LOG", "Error", 1);
        CHECK(Log::LevelFromEnvironment(Log::Level::DEBUG) == Log::Level::ERROR);

        // A name that is none of the levels, and an empty one: the fallback.
        setenv("SHARPBLUNDER_LOG", "loud", 1);
        CHECK(Log::LevelFromEnvironment(Log::Level::WARN) == Log::Level::WARN);
        setenv("SHARPBLUNDER_LOG", "", 1);
        CHECK(Log::LevelFromEnvironment(Log::Level::WARN) == Log::Level::WARN);

        unsetenv("SHARPBLUNDER_LOG");
    }

    void TestClean()
    {
        CHECK(Log::Clean("plain text") == "plain text");
        CHECK(Log::Clean("").empty());

        // Control characters, so that a text cannot make a line of its own. A tab stays.
        CHECK(Log::Clean("a\nb\rc\td\x01" "e\x7f") == "a?b?c\td?e?");

        // The limit: 2000 bytes pass, one more is cut and marked.
        CHECK(Log::Clean(std::string(2000, 'a')) == std::string(2000, 'a'));
        CHECK(Log::Clean(std::string(2001, 'a')) == std::string(2000, 'a') + "...");
        CHECK(Log::Clean(std::string(100000, 'a')).size() == 2003);

        // The cut is never in the middle of a character: "\xC3\xA9" is one letter with two bytes, "\xE2\x82\xAC" one
        // with three. Both cross the limit here.
        CHECK(Log::Clean(std::string(1999, 'a') + "\xC3\xA9") == std::string(1999, 'a') + "...");
        CHECK(Log::Clean(std::string(1998, 'a') + "\xE2\x82\xAC") == std::string(1998, 'a') + "...");

        // A character that ends exactly at the limit stays.
        CHECK(Log::Clean(std::string(1998, 'a') + "\xC3\xA9") == std::string(1998, 'a') + "\xC3\xA9");
    }

    void TestNoFakeLines()
    {
        const fs::path dir{ MakeDir("fake") };
        const fs::path file{ dir / "a.log" };

        Log::Options options;
        options.file = file;
        CHECK(!Log::Init(options).has_value());

        // A name that a user typed, with a line break in it, is one line in the file.
        Log::Info("Fetch for '{}'", "evil\n[2026-01-01 00:00:00.000] [critical] [1] fake line");
        Log::Shutdown();

        CHECK(Lines(file).size() == 1);
        CHECK(Lines(file).size() == 1 && Lines(file)[0].contains("evil?[2026"));
    }

    void TestRotation()
    {
        const fs::path dir{ MakeDir("rotation") };
        const fs::path file{ dir / "r.log" };

        Log::Options options;
        options.file = file;
        options.maxFileBytes = 400;
        options.maxFiles = 2;
        CHECK(!Log::Init(options).has_value());

        for (int i{ 0 }; i < 60; ++i)
        {
            Log::Info("line number {} with some text to fill up the file", i);
        }

        Log::Shutdown();

        // The file and one older file. No more are kept, and each stays below the limit.
        CHECK(fs::exists(file));
        CHECK(fs::exists(dir / "r.1.log"));
        CHECK(!fs::exists(dir / "r.2.log"));
        CHECK(fs::file_size(file) <= 400);
        CHECK(fs::file_size(dir / "r.1.log") <= 400);

        // The newest line is in the file, and the oldest are gone.
        CHECK(Contains(Lines(file), "line number 59 "));
        CHECK(!Contains(Lines(file), "line number 0 "));
        CHECK(!Contains(Lines(dir / "r.1.log"), "line number 0 "));

        // One file only: it is begun again when it is full, and no older one is kept.
        const fs::path single{ dir / "s.log" };
        options.file = single;
        options.maxFiles = 1;
        CHECK(!Log::Init(options).has_value());

        for (int i{ 0 }; i < 30; ++i)
        {
            Log::Info("line number {} with some text to fill up the file", i);
        }

        Log::Shutdown();
        CHECK(fs::exists(single));
        CHECK(!fs::exists(dir / "s.1.log"));
        CHECK(fs::file_size(single) <= 400);
        CHECK(Contains(Lines(single), "line number 29 "));
    }

    void TestFolderIsMade()
    {
        const fs::path dir{ MakeDir("folder") };
        const fs::path file{ Log::FilePath(dir / "SharpBlunder") };

        CHECK(file == dir / "SharpBlunder" / "logs" / "sharpblunder.log");

        Log::Options options;
        options.file = file;
        CHECK(!Log::Init(options).has_value());
        Log::Info("hello");
        Log::Shutdown();

        CHECK(fs::exists(file));
        CHECK(Lines(file).size() == 1);

        // Started again: the lines are added to the file.
        CHECK(!Log::Init(options).has_value());
        Log::Info("again");
        Log::Shutdown();
        CHECK(Lines(file).size() == 2);
    }

    void TestFileCannotBeMade()
    {
        const fs::path dir{ MakeDir("blocked") };

        // A file where a folder should be: the log file cannot be made.
        std::ofstream{ dir / "blocker" } << "x";

        Log::Options options;
        options.file = dir / "blocker" / "sub" / "a.log";

        // The program starts anyway. The problem is given back, and the log is off.
        const auto problem{ Log::Init(options) };
        CHECK(problem.has_value());
        CHECK(problem && problem->contains("cannot be written"));
        CHECK(problem && problem->contains("blocker"));
        CHECK(!Log::IsEnabled(Log::Level::CRITICAL));
        Log::Error("nowhere to go");
        Log::Shutdown();

        // With the console, the log works anyway, without the file.
        options.console = true;
        CHECK(Log::Init(options).has_value());
        CHECK(Log::IsEnabled(Log::Level::ERROR));
        Log::Shutdown();
        CHECK(!Log::IsEnabled(Log::Level::ERROR));

        // And it can be started again, with a file that works.
        options.file = dir / "ok.log";
        options.console = false;
        CHECK(!Log::Init(options).has_value());
        Log::Info("works");
        Log::Shutdown();
        CHECK(Lines(dir / "ok.log").size() == 1);
    }

    void TestThreads()
    {
        const fs::path dir{ MakeDir("threads") };
        const fs::path file{ dir / "t.log" };

        Log::Options options;
        options.file = file;
        options.maxFileBytes = 50 * 1024 * 1024;
        CHECK(!Log::Init(options).has_value());

        constexpr int THREADS{ 4 };
        constexpr int PER_THREAD{ 250 };

        std::vector<std::thread> threads;

        for (int id{ 0 }; id < THREADS; ++id)
        {
            threads.emplace_back(
                [id]()
                {
                    for (int n{ 0 }; n < PER_THREAD; ++n)
                    {
                        Log::Info("worker {} message {} with a text that is a little longer", id, n);
                    }
                });
        }

        for (std::thread& thread : threads)
        {
            thread.join();
        }

        Log::Shutdown();

        // Every message is there once and as a whole line, and the order inside a thread is kept.
        const auto lines{ Lines(file) };
        CHECK(lines.size() == THREADS * PER_THREAD);

        std::map<int, int> next;

        for (const std::string& line : lines)
        {
            CHECK(HasPrefix(line, "info"));

            const auto at{ line.find("worker ") };
            CHECK(at != std::string::npos);

            if (at == std::string::npos)
            {
                continue;
            }

            std::istringstream in{ line.substr(at + 7) };
            int id{ -1 };
            std::string word;
            int n{ -1 };
            in >> id >> word >> n;

            CHECK(word == "message");
            CHECK(n == next[id]);
            ++next[id];
        }

        CHECK(next.size() == THREADS);

        for (const auto& [id, count] : next)
        {
            CHECK(count == PER_THREAD);
        }
    }
} // namespace

int main()
{
    TestSilentWithoutInit();
    TestLevels();
    TestDefaultLevel();
    TestLevelNames();
    TestEnvironment();
    TestClean();
    TestNoFakeLines();
    TestRotation();
    TestFolderIsMade();
    TestFileCannotBeMade();
    TestThreads();

    Log::Shutdown();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
