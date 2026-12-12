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

#include <sys/wait.h>
#include <unistd.h>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include "Check.h"
#include "core/Assert.h"
#include "core/Log.h"

namespace
{
    // What a condition with a side effect does. In the build without assertions it must stay 0.
    int g_evaluated{ 0 };

    bool Counted(const bool t_value)
    {
        ++g_evaluated;

        return t_value;
    }

    // Runs a function in a process of its own and tells how it ended: 0 for "exit 0", or the number of the signal.
    // A process that ended with a code other than 0 gives -code.
    template <typename Function>
    int RunInChild(const Function& t_function)
    {
        std::cout.flush();
        std::cerr.flush();

        const pid_t pid{ fork() };

        if (pid == 0)
        {
            // The text that an assertion writes to the console is not wanted in the output of the test.
            if (freopen("/dev/null", "w", stderr) == nullptr)
            {
                _exit(99);
            }

            t_function();
            _exit(0);
        }

        int status{ 0 };
        waitpid(pid, &status, 0);

        if (WIFSIGNALED(status))
        {
            return WTERMSIG(status);
        }

        return WIFEXITED(status) ? -WEXITSTATUS(status) : -1000;
    }

    void TestMessage()
    {
        // The file is cut to the part from "src/" on, so the text is the same on every computer.
        CHECK(sg::chess::core::assertion_message("x > 0", "the size", "/home/me/proj/src/core/Foo.cpp", 12, "Bar")
              == "Assertion failed: x > 0 - the size (in Bar, at src/core/Foo.cpp:12)");
        CHECK(sg::chess::core::assertion_message("a", "b", "/home/me/proj/tests/FooTests.cpp", 3, "main")
              == "Assertion failed: a - b (in main, at tests/FooTests.cpp:3)");

        // The last place counts (a project that lies in a folder with that name), and a path without it stays.
        CHECK(sg::chess::core::assertion_message("a", "b", "/src/work/proj/src/ui/App.cpp", 1, "f")
              == "Assertion failed: a - b (in f, at src/ui/App.cpp:1)");
        CHECK(sg::chess::core::assertion_message("a", "b", "Foo.cpp", 1,
                                                 "f") == "Assertion failed: a - b (in f, at Foo.cpp:1)");
    }

    void TestTrueAssertion()
    {
        // A condition that is true changes nothing in any build, and the program goes on.
        int value{ 5 };
        SB_ASSERT(value == 5, "value is five");
        SB_ASSERT(value > 0 && value < 10, std::string_view{ "a view as message" });
        CHECK(value == 5);

        // The macro is one statement: it can stand after an "if" without braces and before an "else".
        if (value == 5)
            SB_ASSERT(true, "in an if");
        else
            value = 0;

        CHECK(value == 5);
    }

#if defined(SB_DEBUG_BUILD)
    // The text of the file, or empty.
    std::string ReadAll(const std::filesystem::path& t_file)
    {
        std::ifstream file{ t_file };

        return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
    }

    void TestDebugBuild(const std::filesystem::path& t_dir)
    {
        // The condition is evaluated, once.
        g_evaluated = 0;
        SB_ASSERT(Counted(true), "counted");
        CHECK(g_evaluated == 1);

        // A false condition ends the program with SIGABRT, and the log has the line, written before the end.
        const std::filesystem::path file{ t_dir / "assert.log" };

        const int how{ RunInChild(
            [&file]()
            {
                sg::chess::core::Log::Options options;
                options.file = file;
                (void)sg::chess::core::Log::Init(options);

                SB_ASSERT(1 + 1 == 3, "arithmetic");
            }) };

        CHECK(how == SIGABRT);

        const std::string text{ ReadAll(file) };
        CHECK(text.contains("[critical]"));
        CHECK(text.contains("Assertion failed: 1 + 1 == 3 - arithmetic (in "));
        CHECK(text.contains("tests/AssertTests.cpp:"));

        // Without a log (as in the tests of other classes) the program is ended all the same.
        CHECK(RunInChild([]() { SB_ASSERT(false, "no log"); }) == SIGABRT);

        // A true condition in the child changes nothing: it ends in the usual way.
        CHECK(RunInChild([]() { SB_ASSERT(true, "fine"); }) == 0);
    }
#else
    void TestReleaseBuild()
    {
        // Nothing is evaluated, nothing happens, also for a false condition.
        g_evaluated = 0;
        SB_ASSERT(Counted(true), "counted");
        SB_ASSERT(Counted(false), "counted, too");
        CHECK(g_evaluated == 0);

        SB_ASSERT(false, "never reported");
        CHECK(RunInChild([]() { SB_ASSERT(false, "no end of the program"); }) == 0);

        // A variable that is used only here does not give a warning (the test is compiled with -Wall -Wextra).
        const int onlyInAssertion{ 3 };
        SB_ASSERT(onlyInAssertion == 3, "used");
    }
#endif
} // namespace

int main()
{
    const std::filesystem::path dir{ std::filesystem::temp_directory_path() / "sharpblunder-test-assert" };
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    TestMessage();
    TestTrueAssertion();

#if defined(SB_DEBUG_BUILD)
    TestDebugBuild(dir);
#else
    TestReleaseBuild();
#endif

    std::filesystem::remove_all(dir);

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
