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

#include <filesystem>
#include <iostream>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>
#include "core/DesktopOpen.h"
#include "core/I18n.h"
#include "core/Log.h"
#include "core/Settings.h"
#include "core/Util.h"
#include "engine/StockfishEvaluator.h"
#include "ui/App.h"
#include "ui/screens/AnalysisScreen.h"
#include "ui/screens/GameAnalysisScreen.h"
#include "ui/screens/MyGamesScreen.h"
#include "ui/screens/SettingsScreen.h"
#include "ui/screens/TrainingScreen.h"

namespace
{
    constexpr sf::Color BACKGROUND_COLOR{ 38, 36, 33 };

    constexpr float GUI_FONT_SIZE{ 18.0f };

    // The number of lines the analysis calculates (MultiPV).
    constexpr int ANALYSIS_LINES{ 3 };

    // Set by CMake: absolute path of the assets directory in the source tree.
    constexpr std::string_view ASSET_DIR{ SHARPBLUNDER_ASSET_DIR };
    constexpr std::string_view GUI_FONT{ "Roboto-Medium.ttf" };
    constexpr std::string_view PIECE_SET{ "cburnett" };
    constexpr std::string_view OPENING_FILE{ "openings.tsv" };
    constexpr std::string_view TRANSLATIONS_DIR{ "i18n" };

    // chess.com asks every program to say who it is, with a way to get in touch with the author.
    constexpr const char* USER_AGENT{ "SharpBlunder (+https://github.com/stwe/SharpBlunder)" };

    // The folder for the answers of chess.com that are kept, so that old months are fetched only once.
    constexpr std::string_view CHESSCOM_CACHE_DIR{ "chesscom" };

    // The folder for the analyses of games, so that a game that was analyzed once opens at once.
    constexpr std::string_view ANALYSIS_DIR{ "analysis" };

    sg::chess::net::ClientOptions MakeClientOptions()
    {
        sg::chess::net::ClientOptions options;
        options.userAgent = USER_AGENT;

        return options;
    }

    // Reads the settings. Whatever is wrong with the file, the program starts: the user is told on the console.
    sg::chess::core::Settings LoadSettings()
    {
        auto loaded{ sg::chess::core::load_settings(sg::chess::core::settings_path()) };

        if (!loaded.problem.empty())
        {
            std::cerr << "Warning: " << loaded.problem << '\n';
        }

        sg::chess::core::Log::Debug("Settings: language '{}', analysis depths {} and {}, board colours '{}', chess.com "
                                    "period '{}'",
                                    loaded.settings.language, loaded.settings.analysis.maxDepth,
                                    loaded.settings.analysis.assessmentDepth,
                                    sg::chess::core::board_theme_code(loaded.settings.appearance.boardTheme),
                                    sg::chess::core::period_code(loaded.settings.accounts.chesscom.period));

        return std::move(loaded.settings);
    }
}

//-------------------------------------------------
// Ctors. / Dtor.
//-------------------------------------------------

sg::chess::ui::App::App(const std::string& t_stockfish)
    : m_engine(t_stockfish)
    , m_rules(m_engine)
    , m_analyzer(t_stockfish, ANALYSIS_LINES)
    , m_window(WindowConfig{})
    , m_gui(m_window, std::filesystem::path{ ASSET_DIR } / "fonts" / GUI_FONT, GUI_FONT_SIZE)
    , m_pieces(std::filesystem::path{ ASSET_DIR } / "pieces" / PIECE_SET)
    , m_openings(core::OpeningBook::FromFile(std::filesystem::path{ ASSET_DIR } / "openings" / OPENING_FILE))
    , m_settings(LoadSettings())
    , m_chessCom(m_http, core::data_dir() / CHESSCOM_CACHE_DIR, MakeClientOptions())
    , m_syncer(m_chessCom)
    , m_analysisWorker(
          [stockfish = t_stockfish]() -> std::unique_ptr<core::PositionEvaluator>
          { return std::make_unique<engine::StockfishEvaluator>(stockfish); })
{
    // The language is set before a screen is made: the texts are translated when they are shown.
    ApplyLanguage();
    m_analyzer.SetMaxDepth(m_settings.analysis.maxDepth);

    auto analysis{ std::make_unique<AnalysisScreen>(
        m_pieces, m_rules, m_analyzer, m_openings, m_settings.analysis, m_settings.files,
        [this]()
        {
            if (const auto problem{ ApplySettings() })
            {
                core::Log::Warn("The settings were not saved: {}", *problem);
            }
        }) };
    AnalysisScreen* analysisScreen{ analysis.get() };
    m_analysisScreen = analysisScreen;
    m_screens.Add(ScreenId::ANALYSIS, std::move(analysis));

    // The analysis of a game from the list has its own page. It is not in the menu: "My Games" stays marked, and a
    // button leads back to the list. Another button takes a position to the analysis board.
    auto gameAnalysis{ std::make_unique<GameAnalysisScreen>(
        m_pieces, m_rules, m_analyzer, m_openings, m_analysisWorker, m_settings.analysis,
        core::data_dir() / ANALYSIS_DIR, [this]() { m_screens.SwitchTo(ScreenId::GAMES); },
        [this, analysisScreen](core::GameState&& t_game, core::PgnHeaders&& t_headers, const bool t_flipped)
        {
            analysisScreen->ShowGame(std::move(t_game), std::move(t_headers), t_flipped);
            m_screens.SwitchTo(ScreenId::ANALYSIS);
        }) };
    GameAnalysisScreen* gameAnalysisScreen{ gameAnalysis.get() };
    m_gameAnalysisScreen = gameAnalysisScreen;
    m_screens.Add(ScreenId::GAME_ANALYSIS, std::move(gameAnalysis));

    auto myGames{ std::make_unique<MyGamesScreen>(
        m_settings, m_syncer,
        [this, gameAnalysisScreen](const core::GameSummary& t_game)
        {
            gameAnalysisScreen->Open(t_game);
            m_screens.SwitchTo(ScreenId::GAME_ANALYSIS);
        },
        [this]() { return ApplySettings(); }, core::data_dir() / ANALYSIS_DIR) };
    MyGamesScreen* myGamesScreen{ myGames.get() };
    m_screens.Add(ScreenId::GAMES, std::move(myGames));
    auto training{ std::make_unique<TrainingScreen>(m_pieces, m_rules, m_settings, core::data_dir(),
                                                       [this]() { return ApplySettings(); }) };
    m_trainingScreen = training.get();
    m_screens.Add(ScreenId::TRAINING, std::move(training));
    m_screens.Add(ScreenId::SETTINGS, std::make_unique<SettingsScreen>(
        m_settings, core::available_languages(std::filesystem::path{ ASSET_DIR } / TRANSLATIONS_DIR),
        m_engine.Name(), core::data_dir(), [this]() { return ApplySettings(); },
        [myGamesScreen]() { myGamesScreen->Forget(); },
        [this](const bool t_repertoires) { m_trainingScreen->Forget(t_repertoires); }));

    ApplyBoardTheme();

    m_screens.SwitchTo(ScreenId::ANALYSIS);

    core::Log::Info("App: ready (engine '{}', assets in {})", m_engine.Name(), ASSET_DIR);
}

//-------------------------------------------------
// Language
//-------------------------------------------------

void sg::chess::ui::App::ApplyLanguage()
{
    const std::filesystem::path directory{ std::filesystem::path{ ASSET_DIR } / TRANSLATIONS_DIR };

    if (const auto problem{ core::apply_language(m_settings.language, directory) })
    {
        std::cerr << "Warning: " << *problem << '\n';
        core::Log::Warn("Language: {}", *problem);
    }
    else
    {
        core::Log::Info("Language: '{}' (setting '{}')", core::current_language(), m_settings.language);
    }
}

void sg::chess::ui::App::ApplyBoardTheme()
{
    m_analysisScreen->SetBoardTheme(m_settings.appearance.boardTheme);
    m_gameAnalysisScreen->SetBoardTheme(m_settings.appearance.boardTheme);
    m_trainingScreen->SetBoardTheme(m_settings.appearance.boardTheme);
}

std::optional<std::string> sg::chess::ui::App::ApplySettings()
{
    ApplyLanguage();
    ApplyBoardTheme();
    m_analyzer.SetMaxDepth(m_settings.analysis.maxDepth);

    return core::save_settings(core::settings_path(), m_settings);
}

//-------------------------------------------------
// Main loop
//-------------------------------------------------

void sg::chess::ui::App::Run()
{
    while (m_window.IsOpen())
    {
        const sf::Time dt{ m_clock.restart() };

        ProcessEvents();
        Update(dt);
        Render();

        // The user has answered while the frame was built, so the window closes after it.
        if (m_quit)
        {
            m_window.Close();
        }
    }
}

//-------------------------------------------------
// Frame steps
//-------------------------------------------------

void sg::chess::ui::App::ProcessEvents()
{
    while (const auto event = m_window.PollEvent())
    {
        // ImGui must see every event, otherwise it loses track of the mouse and the keys.
        m_gui.ProcessEvent(*event);

        if (event->is<sf::Event::Closed>())
        {
            RequestQuit();
            continue;
        }

        // Ctrl+Q works everywhere, also while a text is typed. Escape only closes windows.
        if (const auto* key = event->getIf<sf::Event::KeyPressed>();
            key && key->control && key->code == sf::Keyboard::Key::Q)
        {
            RequestQuit();
            continue;
        }

        // A click on a GUI panel or typing into a text field must not reach the board.
        if (m_gui.WantsEvent(*event))
        {
            continue;
        }

        m_screens.HandleEvent(*event);
    }
}

void sg::chess::ui::App::RequestQuit(std::string t_error)
{
    std::vector<std::string> unsaved;

    for (const auto& [id, screen] : m_screens.Entries())
    {
        if (auto line{ screen->UnsavedWork() })
        {
            unsaved.push_back(std::move(*line));
        }
    }

    std::vector<std::string> running;

    if (m_analysisWorker.IsRunning())
    {
        running.emplace_back(core::tr("The analysis of a game is running and will be stopped."));
    }

    if (m_syncer.IsRunning())
    {
        running.emplace_back(core::tr("Games are being downloaded. The download will be stopped."));
    }

    m_dialogs.AskQuit(std::move(unsaved), std::move(running), std::move(t_error));
}

void sg::chess::ui::App::SaveAndQuit()
{
    for (const auto& [id, screen] : m_screens.Entries())
    {
        if (const auto problem{ screen->SaveUnsavedWork() })
        {
            // Nothing is lost: the program stays, and the user is asked again.
            core::Log::Error("App: not ended, saving failed: {}", *problem);
            RequestQuit(*problem);

            return;
        }
    }

    m_quit = true;
}

void sg::chess::ui::App::HandleDialogs(const NavigationBar::Command t_command)
{
    switch (t_command)
    {
    case NavigationBar::Command::ABOUT:
        m_dialogs.ShowAbout();
        break;
    case NavigationBar::Command::OPEN_DATA_FOLDER:
        if (const auto problem{ core::open_folder(core::data_dir()) })
        {
            core::Log::Warn("App: the data folder was not opened: {}", *problem);
            m_dialogs.ShowError(core::tr_format("The folder could not be opened: {}", *problem));
        }
        break;
    case NavigationBar::Command::QUIT:
        RequestQuit();
        break;
    case NavigationBar::Command::NONE:
        break;
    }

    switch (m_dialogs.Draw(m_engine.Name()))
    {
    case AppDialogs::Answer::QUIT:
        m_quit = true;
        break;
    case AppDialogs::Answer::SAVE_AND_QUIT:
        SaveAndQuit();
        break;
    case AppDialogs::Answer::NONE:
        break;
    }
}

void sg::chess::ui::App::Update(const sf::Time t_dt)
{
    // From here on until Render(), the GUI widgets of this frame are built.
    m_gui.BeginFrame(t_dt);

    m_screens.Update(t_dt);
}

void sg::chess::ui::App::Render()
{
    m_window.Clear(BACKGROUND_COLOR);

    // First everything drawn by SFML (board, pieces), then the GUI on top of it.
    m_screens.Draw(m_window.GetRenderTarget());

    const NavigationBar::Command command{ m_navigation.DrawGui(m_screens) };
    m_screens.DrawGui();
    HandleDialogs(command);
    m_gui.Render();

    m_window.Display();
}
