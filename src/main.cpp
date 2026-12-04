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
#include <iostream>
#include <string>
#include "core/Settings.h"
#include "core/Util.h"
#include "engine/EngineCheck.h"
#include "ui/App.h"
#include "ui/EngineSetup.h"

int main(const int argc, char** argv)
{
    // Writing to a pipe whose reader has gone must not kill the program (e.g. Stockfish crashed).
    // The write then fails with an error, which the engine class reports as an exception.
    std::signal(SIGPIPE, SIG_IGN);

    try
    {
        // The path from the command line, the environment or the settings. If Stockfish cannot be started with it,
        // a small window asks for the path, and the answer is saved. Without a window the program could only end.
        const auto loaded{ sg::chess::core::load_settings(sg::chess::core::settings_path()) };

        if (!loaded.problem.empty())
        {
            std::cerr << "Warning: " << loaded.problem << '\n';
        }

        std::string stockfish{ sg::chess::core::stockfish_path(argc, argv, loaded.settings.engine.path) };

        if (!sg::chess::engine::check_engine(stockfish, true).ok)
        {
            const auto chosen{ sg::chess::ui::run_engine_setup(stockfish, SHARPBLUNDER_ASSET_DIR) };

            if (!chosen)
            {
                return EXIT_FAILURE;
            }

            stockfish = *chosen;
        }

        sg::chess::ui::App app(stockfish);
        app.Run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
