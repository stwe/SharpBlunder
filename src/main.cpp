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

#include <csignal>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include "core/Log.h"
#include "core/Settings.h"
#include "core/Util.h"
#include "engine/EngineCheck.h"
#include "ui/App.h"
#include "ui/EngineSetup.h"

namespace
{
    // The kind of build, for the first line of the log.
#if defined(SB_DEBUG_BUILD)
    constexpr const char* BUILD_NAME{ "debug" };
#else
    constexpr const char* BUILD_NAME{ "release" };
#endif

    // Starts the log: the file in the data folder, and the console if a terminal is there. The level is the one of the
    // build (debug in a debug build, else info), and the environment variable SHARPBLUNDER_LOG can change it. If the
    // file cannot be made, the program goes on and says so on the console.
    void StartLog(const std::filesystem::path& t_dataDir)
    {
        sg::chess::core::Log::Options options;
        options.file = sg::chess::core::Log::FilePath(t_dataDir);
        options.level = sg::chess::core::Log::LevelFromEnvironment(sg::chess::core::Log::DefaultLevel());
        options.console = sg::chess::core::Log::ConsoleIsTerminal();

        if (const auto problem{ sg::chess::core::Log::Init(options) })
        {
            std::cerr << "Warning: " << *problem << '\n';
        }

        sg::chess::core::Log::Info("SharpBlunder starts ({} build, log level {}, log file {})", BUILD_NAME,
                                   sg::chess::core::Log::LevelName(options.level), options.file.string());
        sg::chess::core::Log::Info("Data folder: {}", t_dataDir.string());
    }
} // namespace

int main(const int argc, char** argv)
{
    // Writing to a pipe whose reader has gone must not kill the program (e.g. Stockfish crashed).
    // The write then fails with an error, which the engine class reports as an exception.
    std::signal(SIGPIPE, SIG_IGN);

    int result{ EXIT_SUCCESS };

    try
    {
        StartLog(sg::chess::core::data_dir());

        // The path from the command line, the environment or the settings. If Stockfish cannot be started with it,
        // a small window asks for the path, and the answer is saved. Without a window the program could only end.
        const auto loaded{ sg::chess::core::load_settings(sg::chess::core::settings_path()) };

        if (!loaded.problem.empty())
        {
            std::cerr << "Warning: " << loaded.problem << '\n';
        }

        std::string stockfish{ sg::chess::core::stockfish_path(argc, argv, loaded.settings.engine.path) };
        sg::chess::core::Log::Info("Engine: Stockfish is looked for as '{}'", stockfish);

        if (!sg::chess::engine::check_engine(stockfish, true).ok)
        {
            sg::chess::core::Log::Warn("Engine: Stockfish cannot be started with '{}', the user is asked for a path",
                                       stockfish);

            const auto chosen{ sg::chess::ui::run_engine_setup(stockfish, SHARPBLUNDER_ASSET_DIR) };

            if (!chosen)
            {
                sg::chess::core::Log::Info("Engine: the user closed the window without a path, the program ends");
                sg::chess::core::Log::Shutdown();

                return EXIT_FAILURE;
            }

            sg::chess::core::Log::Info("Engine: the user chose '{}'", *chosen);
            stockfish = *chosen;
        }

        sg::chess::ui::App app(stockfish);
        app.Run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal error: " << e.what() << '\n';
        sg::chess::core::Log::Critical("Fatal error: {}", e.what());
        result = EXIT_FAILURE;
    }

    sg::chess::core::Log::Info("SharpBlunder ends (exit code {})", result);
    sg::chess::core::Log::Shutdown();

    return result;
}
