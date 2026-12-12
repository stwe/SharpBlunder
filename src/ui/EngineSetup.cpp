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

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Clock.hpp>
#include <imgui.h>
#include <array>
#include <iostream>
#include <optional>
#include <string>
#include "core/I18n.h"
#include "core/Log.h"
#include "core/Settings.h"
#include "core/Util.h"
#include "engine/EngineCheck.h"
#include "ui/EngineSetup.h"
#include "ui/GuiLayer.h"
#include "ui/Window.h"

namespace
{
    constexpr sf::Color BACKGROUND_COLOR{ 38, 36, 33 };
    constexpr float GUI_FONT_SIZE{ 18.0f };
    constexpr unsigned int WINDOW_WIDTH{ 680 };
    constexpr unsigned int WINDOW_HEIGHT{ 340 };
    constexpr float MARGIN{ 24.0f };
    constexpr float BUTTON_WIDTH{ 190.0f };
    constexpr ImVec4 ERROR_COLOR{ 1.0f, 0.4f, 0.4f, 1.0f };

    constexpr ImGuiWindowFlags WINDOW_FLAGS{ ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                             ImGuiWindowFlags_NoSavedSettings };

    // What the dialog needs between two frames.
    struct Dialog
    {
        std::string failedPath; ///< The path that did not work
        std::array<char, sg::chess::core::Settings::MAX_ENGINE_PATH_LENGTH + 1> path{}; ///< The text field
        sg::chess::engine::EngineCheckTask task; ///< The check that runs
        std::string checkedPath; ///< The text that the running check was started with
        bool failed{ false }; ///< The last check did not work
        std::optional<std::string> chosen; ///< The path that works. Set when the dialog is done
    };

    // Saves the path in the settings file. Everything else in the file stays as it is. A problem is only reported
    // on the console: the program starts anyway, with the path that works. A file that cannot be read is not
    // written over: it may be a file of the user that has a mistake in it.
    void SavePath(const std::string& t_path)
    {
        auto loaded{ sg::chess::core::load_settings(sg::chess::core::settings_path()) };

        if (!loaded.problem.empty())
        {
            std::cerr << "Warning: the path was not saved. " << loaded.problem << '\n';
            sg::chess::core::Log::Warn("Engine setup: the path was not saved. {}", loaded.problem);

            return;
        }

        loaded.settings.engine.path = t_path;

        if (const auto problem{ sg::chess::core::save_settings(sg::chess::core::settings_path(), loaded.settings) })
        {
            std::cerr << "Warning: " << *problem << '\n';
        }
        else
        {
            sg::chess::core::Log::Info("Engine setup: the path '{}' was saved in the settings", t_path);
        }
    }

    // Builds the widgets of one frame.
    void Draw(Dialog& t_dialog, sg::chess::ui::Window& t_window)
    {
        const ImVec2 size{ ImGui::GetIO().DisplaySize };

        ImGui::SetNextWindowPos({ 0.0f, 0.0f });
        ImGui::SetNextWindowSize(size);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { MARGIN, MARGIN });
        const bool visible{ ImGui::Begin("##setup", nullptr, WINDOW_FLAGS) };
        ImGui::PopStyleVar();

        if (visible)
        {
            ImGui::SeparatorText(sg::chess::core::tr("Stockfish was not found"));
            ImGui::Spacing();

            ImGui::PushTextWrapPos(size.x - MARGIN);
            ImGui::TextUnformatted(sg::chess::core::tr("SharpBlunder needs the chess engine Stockfish."));
            ImGui::TextUnformatted(
                sg::chess::core::tr_format("It could not be started with \"{}\".", t_dialog.failedPath).c_str());
            ImGui::Spacing();
            ImGui::TextDisabled("%s",
                                sg::chess::core::tr("Install it (Arch/CachyOS: sudo pacman -S stockfish, "
                                                    "Debian/Ubuntu: sudo apt install stockfish) or type "
                                                    "the path of the program below. Without a path, the "
                                                    "program is searched for again."));
            ImGui::PopTextWrapPos();

            ImGui::Spacing();
            ImGui::Spacing();

            const bool busy{ t_dialog.task.IsBusy() };

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(sg::chess::core::tr("Path of Stockfish"));
            ImGui::SetNextItemWidth(size.x - 2.0f * MARGIN);

            ImGui::BeginDisabled(busy);
            const bool entered{ ImGui::InputTextWithHint("##path",
                                                         sg::chess::core::tr("Empty: search for \"stockfish\""),
                                                         t_dialog.path.data(), t_dialog.path.size(),
                                                         ImGuiInputTextFlags_EnterReturnsTrue) };
            ImGui::Spacing();

            // A path that was typed must work as it is. Without one, the usual places are searched.
            if ((ImGui::Button(sg::chess::core::tr("Use this path"), { BUTTON_WIDTH, 0.0f }) || entered) && !busy)
            {
                t_dialog.checkedPath = t_dialog.path.data();
                t_dialog.failed = false;
                t_dialog.task.Start(t_dialog.checkedPath.empty() ? "stockfish" : t_dialog.checkedPath,
                                    t_dialog.checkedPath.empty());
            }

            ImGui::EndDisabled();

            ImGui::SameLine();

            if (ImGui::Button(sg::chess::core::tr("Quit"), { BUTTON_WIDTH, 0.0f }))
            {
                t_window.Close();
            }

            ImGui::Spacing();

            if (busy)
            {
                ImGui::TextDisabled("%s", sg::chess::core::tr("Trying ..."));
            }
            else if (t_dialog.failed)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ERROR_COLOR);
                ImGui::PushTextWrapPos(size.x - MARGIN);
                ImGui::TextUnformatted(sg::chess::core::tr("This did not work. The program was not found, it may not "
                                                           "be run, or it is not a chess engine."));
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            }
        }

        ImGui::End();

        // The result of the check, when it is there.
        if (const auto result{ t_dialog.task.Take() })
        {
            if (result->ok)
            {
                SavePath(t_dialog.checkedPath);
                t_dialog.chosen = t_dialog.checkedPath.empty() ? "stockfish" : t_dialog.checkedPath;
                t_window.Close();
            }
            else
            {
                sg::chess::core::Log::Warn("Engine setup: '{}' does not work as a chess engine",
                                           t_dialog.checkedPath.empty() ? "stockfish" : t_dialog.checkedPath);
                t_dialog.failed = true;
            }
        }
    }
} // namespace

//-------------------------------------------------
// Dialog
//-------------------------------------------------

std::optional<std::string> sg::chess::ui::run_engine_setup(const std::string& t_failedPath,
                                                           const std::filesystem::path& t_assetDir)
{
    // The language comes from the settings, as in the main window.
    const auto loaded{ sg::chess::core::load_settings(sg::chess::core::settings_path()) };

    if (const auto problem{ sg::chess::core::apply_language(loaded.settings.language, t_assetDir / "i18n") })
    {
        std::cerr << "Warning: " << *problem << '\n';
    }

    WindowConfig config;
    config.size = { WINDOW_WIDTH, WINDOW_HEIGHT };
    Window window{ config };
    GuiLayer gui{ window, t_assetDir / "fonts" / "Roboto-Medium.ttf", GUI_FONT_SIZE };

    Dialog dialog;
    dialog.failedPath = t_failedPath;

    sf::Clock clock;

    while (window.IsOpen())
    {
        const sf::Time dt{ clock.restart() };

        while (const auto event = window.PollEvent())
        {
            gui.ProcessEvent(*event);

            if (event->is<sf::Event::Closed>())
            {
                window.Close();
            }
        }

        gui.BeginFrame(dt);
        Draw(dialog, window);

        window.Clear(BACKGROUND_COLOR);
        gui.Render();
        window.Display();
    }

    return dialog.chosen;
}
