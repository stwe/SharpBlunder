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
    // A new empty folder for one test.
    std::filesystem::path MakeDir(const std::string& t_name)
    {
        const std::filesystem::path dir{ std::filesystem::temp_directory_path() / ("sharpblunder-test-log-" + t_name) };

        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);

        return dir;
    }

    // The lines of a file. A file that is not there has none.
    std::vector<std::string> Lines(const std::filesystem::path& t_file)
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
        sg::chess::core::Log::Shutdown();

        // Nothing is on, and calls do nothing and do not fail: this is how the other tests run.
        for (const sg::chess::core::Log::Level level :
             { sg::chess::core::Log::Level::TRACE, sg::chess::core::Log::Level::DEBUG,
               sg::chess::core::Log::Level::INFO, sg::chess::core::Log::Level::WARN,
               sg::chess::core::Log::Level::ERROR, sg::chess::core::Log::Level::CRITICAL })
        {
            CHECK(!sg::chess::core::Log::IsEnabled(level));
        }

        // "Off" is no level of a message: it is never on, also not when the log is off.
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::OFF));

        sg::chess::core::Log::Info("nobody hears {}", 1);
        sg::chess::core::Log::Critical("nobody hears {} {}", "this", 2.5);
        sg::chess::core::Log::Write(sg::chess::core::Log::Level::ERROR, "nobody");
        sg::chess::core::Log::Shutdown();
    }

    void TestLevels()
    {
        const std::filesystem::path dir{ MakeDir("levels") };
        const std::filesystem::path file{ dir / "a.log" };

        sg::chess::core::Log::Options options;
        options.file = file;
        options.level = sg::chess::core::Log::Level::INFO;

        CHECK(!sg::chess::core::Log::Init(options).has_value());
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::TRACE));
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::DEBUG));
        CHECK(sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::INFO));
        CHECK(sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::WARN));
        CHECK(sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::ERROR));
        CHECK(sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::CRITICAL));

        sg::chess::core::Log::Trace("trace text");
        sg::chess::core::Log::Debug("debug text");
        sg::chess::core::Log::Info("info text {} {}", 42, std::string{ "chess" });
        sg::chess::core::Log::Warn("warn text");
        sg::chess::core::Log::Error("error text");
        sg::chess::core::Log::Critical("critical text");
        sg::chess::core::Log::Shutdown();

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
        sg::chess::core::Log::Info("after the end");
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::CRITICAL));
        CHECK(Lines(file).size() == 4);

        // The level TRACE shows everything.
        const std::filesystem::path all{ dir / "all.log" };
        options.file = all;
        options.level = sg::chess::core::Log::Level::TRACE;
        CHECK(!sg::chess::core::Log::Init(options).has_value());
        sg::chess::core::Log::Trace("t");
        sg::chess::core::Log::Debug("d");
        sg::chess::core::Log::Shutdown();
        CHECK(Lines(all).size() == 2);

        // The level OFF writes nothing.
        const std::filesystem::path off{ dir / "off.log" };
        options.file = off;
        options.level = sg::chess::core::Log::Level::OFF;
        CHECK(!sg::chess::core::Log::Init(options).has_value());
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::CRITICAL));
        sg::chess::core::Log::Critical("nothing");
        sg::chess::core::Log::Shutdown();
        CHECK(Lines(off).empty());
    }

    void TestDefaultLevel()
    {
#if defined(SB_DEBUG_BUILD)
        CHECK(sg::chess::core::Log::DefaultLevel() == sg::chess::core::Log::Level::DEBUG);
#else
        CHECK(sg::chess::core::Log::DefaultLevel() == sg::chess::core::Log::Level::INFO);
#endif

        // A level that nobody chose is the default of the build.
        CHECK(sg::chess::core::Log::Options{}.level == sg::chess::core::Log::DefaultLevel());
    }

    void TestLevelNames()
    {
        CHECK(sg::chess::core::Log::LevelFromText("trace") == sg::chess::core::Log::Level::TRACE);
        CHECK(sg::chess::core::Log::LevelFromText("debug") == sg::chess::core::Log::Level::DEBUG);
        CHECK(sg::chess::core::Log::LevelFromText("info") == sg::chess::core::Log::Level::INFO);
        CHECK(sg::chess::core::Log::LevelFromText("warn") == sg::chess::core::Log::Level::WARN);
        CHECK(sg::chess::core::Log::LevelFromText("warning") == sg::chess::core::Log::Level::WARN);
        CHECK(sg::chess::core::Log::LevelFromText("error") == sg::chess::core::Log::Level::ERROR);
        CHECK(sg::chess::core::Log::LevelFromText("critical") == sg::chess::core::Log::Level::CRITICAL);
        CHECK(sg::chess::core::Log::LevelFromText("off") == sg::chess::core::Log::Level::OFF);
        CHECK(sg::chess::core::Log::LevelFromText("DEBUG") == sg::chess::core::Log::Level::DEBUG);
        CHECK(sg::chess::core::Log::LevelFromText("Warning") == sg::chess::core::Log::Level::WARN);

        CHECK(!sg::chess::core::Log::LevelFromText("").has_value());
        CHECK(!sg::chess::core::Log::LevelFromText("verbose").has_value());
        CHECK(!sg::chess::core::Log::LevelFromText(" info").has_value());
        CHECK(!sg::chess::core::Log::LevelFromText("info ").has_value());
        CHECK(!sg::chess::core::Log::LevelFromText("3").has_value());

        CHECK(sg::chess::core::Log::LevelName(sg::chess::core::Log::Level::WARN) == "warning");
        CHECK(sg::chess::core::Log::LevelName(sg::chess::core::Log::Level::INFO) == "info");
    }

    void TestEnvironment()
    {
        unsetenv("SHARPBLUNDER_LOG");
        CHECK(sg::chess::core::Log::LevelFromEnvironment(sg::chess::core::Log::Level::INFO)
              == sg::chess::core::Log::Level::INFO);

        setenv("SHARPBLUNDER_LOG", "trace", 1);
        CHECK(sg::chess::core::Log::LevelFromEnvironment(sg::chess::core::Log::Level::INFO)
              == sg::chess::core::Log::Level::TRACE);

        setenv("SHARPBLUNDER_LOG", "Error", 1);
        CHECK(sg::chess::core::Log::LevelFromEnvironment(sg::chess::core::Log::Level::DEBUG)
              == sg::chess::core::Log::Level::ERROR);

        // A name that is none of the levels, and an empty one: the fallback.
        setenv("SHARPBLUNDER_LOG", "loud", 1);
        CHECK(sg::chess::core::Log::LevelFromEnvironment(sg::chess::core::Log::Level::WARN)
              == sg::chess::core::Log::Level::WARN);
        setenv("SHARPBLUNDER_LOG", "", 1);
        CHECK(sg::chess::core::Log::LevelFromEnvironment(sg::chess::core::Log::Level::WARN)
              == sg::chess::core::Log::Level::WARN);

        unsetenv("SHARPBLUNDER_LOG");
    }

    void TestClean()
    {
        CHECK(sg::chess::core::Log::Clean("plain text") == "plain text");
        CHECK(sg::chess::core::Log::Clean("").empty());

        // Control characters, so that a text cannot make a line of its own. A tab stays.
        CHECK(sg::chess::core::Log::Clean("a\nb\rc\td\x01" "e\x7f") == "a?b?c\td?e?");

        // The limit: 2000 bytes pass, one more is cut and marked.
        CHECK(sg::chess::core::Log::Clean(std::string(2000, 'a')) == std::string(2000, 'a'));
        CHECK(sg::chess::core::Log::Clean(std::string(2001, 'a')) == std::string(2000, 'a') + "...");
        CHECK(sg::chess::core::Log::Clean(std::string(100000, 'a')).size() == 2003);

        // The cut is never in the middle of a character: "\xC3\xA9" is one letter with two bytes, "\xE2\x82\xAC" one
        // with three. Both cross the limit here.
        CHECK(sg::chess::core::Log::Clean(std::string(1999, 'a') + "\xC3\xA9") == std::string(1999, 'a') + "...");
        CHECK(sg::chess::core::Log::Clean(std::string(1998, 'a') + "\xE2\x82\xAC") == std::string(1998, 'a') + "...");

        // A character that ends exactly at the limit stays.
        CHECK(sg::chess::core::Log::Clean(std::string(1998, 'a') + "\xC3\xA9") == std::string(1998, 'a') + "\xC3\xA9");
    }

    void TestNoFakeLines()
    {
        const std::filesystem::path dir{ MakeDir("fake") };
        const std::filesystem::path file{ dir / "a.log" };

        sg::chess::core::Log::Options options;
        options.file = file;
        CHECK(!sg::chess::core::Log::Init(options).has_value());

        // A name that a user typed, with a line break in it, is one line in the file.
        sg::chess::core::Log::Info("Fetch for '{}'", "evil\n[2026-01-01 00:00:00.000] [critical] [1] fake line");
        sg::chess::core::Log::Shutdown();

        CHECK(Lines(file).size() == 1);
        CHECK(Lines(file).size() == 1 && Lines(file)[0].contains("evil?[2026"));
    }

    void TestRotation()
    {
        const std::filesystem::path dir{ MakeDir("rotation") };
        const std::filesystem::path file{ dir / "r.log" };

        sg::chess::core::Log::Options options;
        options.file = file;
        options.maxFileBytes = 400;
        options.maxFiles = 2;
        CHECK(!sg::chess::core::Log::Init(options).has_value());

        for (int i{ 0 }; i < 60; ++i)
        {
            sg::chess::core::Log::Info("line number {} with some text to fill up the file", i);
        }

        sg::chess::core::Log::Shutdown();

        // The file and one older file. No more are kept, and each stays below the limit.
        CHECK(std::filesystem::exists(file));
        CHECK(std::filesystem::exists(dir / "r.1.log"));
        CHECK(!std::filesystem::exists(dir / "r.2.log"));
        CHECK(std::filesystem::file_size(file) <= 400);
        CHECK(std::filesystem::file_size(dir / "r.1.log") <= 400);

        // The newest line is in the file, and the oldest are gone.
        CHECK(Contains(Lines(file), "line number 59 "));
        CHECK(!Contains(Lines(file), "line number 0 "));
        CHECK(!Contains(Lines(dir / "r.1.log"), "line number 0 "));

        // One file only: it is begun again when it is full, and no older one is kept.
        const std::filesystem::path single{ dir / "s.log" };
        options.file = single;
        options.maxFiles = 1;
        CHECK(!sg::chess::core::Log::Init(options).has_value());

        for (int i{ 0 }; i < 30; ++i)
        {
            sg::chess::core::Log::Info("line number {} with some text to fill up the file", i);
        }

        sg::chess::core::Log::Shutdown();
        CHECK(std::filesystem::exists(single));
        CHECK(!std::filesystem::exists(dir / "s.1.log"));
        CHECK(std::filesystem::file_size(single) <= 400);
        CHECK(Contains(Lines(single), "line number 29 "));
    }

    void TestFolderIsMade()
    {
        const std::filesystem::path dir{ MakeDir("folder") };
        const std::filesystem::path file{ sg::chess::core::Log::FilePath(dir / "SharpBlunder") };

        CHECK(file == dir / "SharpBlunder" / "logs" / "sharpblunder.log");

        sg::chess::core::Log::Options options;
        options.file = file;
        CHECK(!sg::chess::core::Log::Init(options).has_value());
        sg::chess::core::Log::Info("hello");
        sg::chess::core::Log::Shutdown();

        CHECK(std::filesystem::exists(file));
        CHECK(Lines(file).size() == 1);

        // Started again: the lines are added to the file.
        CHECK(!sg::chess::core::Log::Init(options).has_value());
        sg::chess::core::Log::Info("again");
        sg::chess::core::Log::Shutdown();
        CHECK(Lines(file).size() == 2);
    }

    void TestFileCannotBeMade()
    {
        const std::filesystem::path dir{ MakeDir("blocked") };

        // A file where a folder should be: the log file cannot be made.
        std::ofstream{ dir / "blocker" } << "x";

        sg::chess::core::Log::Options options;
        options.file = dir / "blocker" / "sub" / "a.log";

        // The program starts anyway. The problem is given back, and the log is off.
        const auto problem{ sg::chess::core::Log::Init(options) };
        CHECK(problem.has_value());
        CHECK(problem && problem->contains("cannot be written"));
        CHECK(problem && problem->contains("blocker"));
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::CRITICAL));
        sg::chess::core::Log::Error("nowhere to go");
        sg::chess::core::Log::Shutdown();

        // With the console, the log works anyway, without the file.
        options.console = true;
        CHECK(sg::chess::core::Log::Init(options).has_value());
        CHECK(sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::ERROR));
        sg::chess::core::Log::Shutdown();
        CHECK(!sg::chess::core::Log::IsEnabled(sg::chess::core::Log::Level::ERROR));

        // And it can be started again, with a file that works.
        options.file = dir / "ok.log";
        options.console = false;
        CHECK(!sg::chess::core::Log::Init(options).has_value());
        sg::chess::core::Log::Info("works");
        sg::chess::core::Log::Shutdown();
        CHECK(Lines(dir / "ok.log").size() == 1);
    }

    void TestThreads()
    {
        const std::filesystem::path dir{ MakeDir("threads") };
        const std::filesystem::path file{ dir / "t.log" };

        sg::chess::core::Log::Options options;
        options.file = file;
        options.maxFileBytes = 50 * 1024 * 1024;
        CHECK(!sg::chess::core::Log::Init(options).has_value());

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
                        sg::chess::core::Log::Info("worker {} message {} with a text that is a little longer", id, n);
                    }
                });
        }

        for (std::thread& thread : threads)
        {
            thread.join();
        }

        sg::chess::core::Log::Shutdown();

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

    sg::chess::core::Log::Shutdown();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
