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

#include <sys/stat.h>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include "Check.h"
#include "engine/Engine.h"
#include "engine/EngineCheck.h"

namespace
{
    // A program of the test folder. It is a shell script, so the test needs no Stockfish.
    std::filesystem::path MakeScript(const std::filesystem::path& t_dir, const std::string& t_name,
                                     const std::string& t_body)
    {
        const std::filesystem::path path{ t_dir / t_name };

        {
            std::ofstream file{ path };
            file << "#!/bin/sh\n" << t_body;
        }

        chmod(path.c_str(), 0755);

        return path;
    }

    // True if the engine cannot be started and the constructor throws.
    bool Fails(const std::string& t_executable, const bool t_defaultPlaces, const std::chrono::milliseconds t_timeout)
    {
        try
        {
            const sg::chess::engine::Engine engine{ t_executable, t_defaultPlaces, t_timeout };
        }
        catch (const std::runtime_error&)
        {
            return true;
        }

        return false;
    }

    void TestMockEngine(const std::filesystem::path& t_dir)
    {
        // Says who it is when asked. The name is read from the line "id name".
        const std::filesystem::path mock{ MakeScript(t_dir, "mock-engine",
                                                     "while read line; do\n"
                                                     "  case \"$line\" in\n"
                                                     "    uci) echo \"id name Mock 7\"; echo \"id author nobody\"; "
                                                     "echo uciok;;\n"
                                                     "    quit) exit 0;;\n"
                                                     "  esac\n"
                                                     "done\n") };

        const sg::chess::engine::Engine engine{ mock.string(), false, std::chrono::milliseconds{ 3000 } };
        CHECK(engine.Name() == "Mock 7");
    }

    void TestWrongPrograms(const std::filesystem::path& t_dir)
    {
        // A path that is not there. With false the other place is not tried, so this fails on every system.
        CHECK(Fails((t_dir / "does-not-exist").string(), false, std::chrono::milliseconds{ 3000 }));

        // A file that is no program (no right to run it).
        const std::filesystem::path text{ t_dir / "text.txt" };
        std::ofstream{ text } << "hello\n";
        CHECK(Fails(text.string(), false, std::chrono::milliseconds{ 3000 }));

        // A program that ends at once, and one that answers something else.
        CHECK(Fails("/bin/true", false, std::chrono::milliseconds{ 3000 }));
        const std::filesystem::path chatty{ MakeScript(t_dir, "chatty", "echo hello\necho world\n") };
        CHECK(Fails(chatty.string(), false, std::chrono::milliseconds{ 3000 }));
    }

    void TestHang(const std::filesystem::path& t_dir)
    {
        // A program that waits for input and never says "uciok" must not make the constructor wait for ever.
        const std::filesystem::path silent{ MakeScript(t_dir, "silent", "sleep 30\n") };

        const auto start{ std::chrono::steady_clock::now() };
        CHECK(Fails(silent.string(), false, std::chrono::milliseconds{ 300 }));
        const auto took{ std::chrono::steady_clock::now() - start };

        CHECK(took >= std::chrono::milliseconds{ 250 });
        CHECK(took < std::chrono::milliseconds{ 4000 });

        // cat sends the line "uci" back, which is no "uciok": the same.
        CHECK(Fails("/bin/cat", false, std::chrono::milliseconds{ 300 }));
    }

    void TestSlowButInTime(const std::filesystem::path& t_dir)
    {
        // An engine that needs a moment is fine if it answers before the time is up. The watch must not kill it.
        const std::filesystem::path slow{ MakeScript(t_dir, "slow-engine",
                                                     "while read line; do\n"
                                                     "  case \"$line\" in\n"
                                                     "    uci) sleep 0.3; echo \"id name Slow 1\"; echo uciok;;\n"
                                                     "    quit) exit 0;;\n"
                                                     "  esac\n"
                                                     "done\n") };

        const sg::chess::engine::Engine engine{ slow.string(), false, std::chrono::milliseconds{ 3000 } };
        CHECK(engine.Name() == "Slow 1");

        // The same engine is too slow for a short time.
        CHECK(Fails(slow.string(), false, std::chrono::milliseconds{ 100 }));
    }

    void TestCheck(const std::filesystem::path& t_dir)
    {
        // The result says what the engine called itself, and a path that does not work is not ok.
        const auto good{ sg::chess::engine::check_engine((t_dir / "mock-engine").string(), false) };
        CHECK(good.ok);
        CHECK(good.name == "Mock 7");

        const auto bad{ sg::chess::engine::check_engine((t_dir / "does-not-exist").string(), false) };
        CHECK(!bad.ok);
        CHECK(bad.name.empty());

        // In the background: nothing to take before it was started, then busy until the result is taken.
        sg::chess::engine::EngineCheckTask task;
        CHECK(!task.IsBusy());
        CHECK(!task.Take().has_value());

        CHECK(task.Start((t_dir / "slow-engine").string(), false));
        CHECK(task.IsBusy());

        // A second start while the first has not been taken is refused.
        CHECK(!task.Start((t_dir / "mock-engine").string(), false));

        // The engine needs 0.3 s: right after the start there is no result.
        CHECK(!task.Take().has_value());

        std::optional<sg::chess::engine::EngineCheck> result;

        for (int i{ 0 }; i < 200 && !result; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
            result = task.Take();
        }

        CHECK(result.has_value());
        CHECK(result && result->ok && result->name == "Slow 1");
        CHECK(!task.IsBusy());
        CHECK(!task.Take().has_value());

        // And it can be used again, also for a path that fails.
        CHECK(task.Start((t_dir / "does-not-exist").string(), false));

        result.reset();

        for (int i{ 0 }; i < 200 && !result; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
            result = task.Take();
        }

        CHECK(result.has_value());
        CHECK(result && !result->ok);
    }

    void TestDefaultPlaceIsOptIn()
    {
        // With the other place allowed, a name that does not exist is looked for in /usr/games. Without Stockfish
        // there, it fails, too. With it, the engine starts: either way the path that was asked for was wrong.
        if (std::filesystem::exists("/usr/games/stockfish"))
        {
            const sg::chess::engine::Engine engine{ "no-such-engine-name", true, std::chrono::milliseconds{ 3000 } };
            CHECK(engine.Name().starts_with("Stockfish"));
        }

        // The check of a typed path never uses it.
        CHECK(Fails("no-such-engine-name", false, std::chrono::milliseconds{ 3000 }));
    }
} // namespace

int main()
{
    // As in main(): a write to an engine that has gone must not end the program.
    std::signal(SIGPIPE, SIG_IGN);

    const std::filesystem::path dir{ std::filesystem::temp_directory_path() / "sharpblunder-test-engine" };
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    TestMockEngine(dir);
    TestWrongPrograms(dir);
    TestHang(dir);
    TestSlowButInTime(dir);
    TestCheck(dir);
    TestDefaultPlaceIsOptIn();

    std::filesystem::remove_all(dir);

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
