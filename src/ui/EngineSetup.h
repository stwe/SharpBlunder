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

#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace sg::chess::ui
{
    /**
     * @brief Shows a small window that asks for the path of Stockfish. It is for the case that the engine cannot be
     *        started when the program starts.
     *
     * The user types a path (empty means: look for "stockfish" again, e.g. after installing it) and presses the
     * button. The program is started once to see that it is a chess engine. If that works, the path is saved in the
     * settings and given back. The window is shown in the language from the settings.
     *
     * @param t_failedPath The path that did not work. It is shown to the user.
     * @param t_assetDir The folder with the fonts and the translations.
     *
     * @return The path to start the engine with, or std::nullopt if the user closed the window.
     *
     * @throws std::runtime_error If the window or the font cannot be made.
     */
    [[nodiscard]] std::optional<std::string> run_engine_setup(const std::string& t_failedPath,
                                                              const std::filesystem::path& t_assetDir);
} // namespace sg::chess::ui
