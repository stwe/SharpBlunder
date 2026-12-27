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

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/System/Time.hpp>
#include <SFML/Window/Event.hpp>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "core/AnalysisJob.h"
#include "core/Assessment.h"
#include "core/GameAnalysis.h"
#include "core/GameSummary.h"
#include "core/OpeningBook.h"
#include "core/Position.h"
#include "core/RulesProvider.h"
#include "core/Settings.h"
#include "engine/AnalysisWorker.h"
#include "engine/Analyzer.h"
#include "ui/GameBoard.h"
#include "ui/GameDetails.h"
#include "ui/PieceSet.h"
#include "ui/Screen.h"
#include "ui/TutorPanel.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // GameAnalysisScreen
    //-------------------------------------------------

    /**
     * @brief The analysis of one game from the list of games.
     *
     * The page shows the game on a board. The engine looks at every position of the game (in the background, or
     * from a file that was saved before), and the page shows what it found: how many inaccuracies, mistakes and
     * blunders each side made, the marks behind the moves, the evaluation of every position, and a comment of the
     * tutor on the move that is on the board. It is not for free analysis: the analysis board is for that, and a
     * button takes the position there.
     */
    class GameAnalysisScreen final : public Screen
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief What the button "My Games" does: shows the list of games again.
         */
        using BackFunction = std::function<void()>;

        /**
         * @brief What the button "Continue on board" does: shows the game up to here on the analysis board.
         */
        using ContinueFunction =
            std::function<void(core::GameState&& t_game, core::PgnHeaders&& t_headers, bool t_flipped)>;

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the page.
         *
         * @param t_pieces The images of the pieces. Not owned.
         * @param t_rules The source of the rules. Not owned.
         * @param t_analyzer The live analysis, used by the board. Not owned.
         * @param t_openings The names of the openings. Not owned.
         * @param t_worker Analyzes a whole game in the background. Not owned.
         * @param t_settings The depth of the analysis of a game. Not owned.
         * @param t_analysisDir The folder where the analyses are saved. It is made when a file is written.
         * @param t_back Called when the user wants to go back to the list.
         * @param t_continue Called when the user wants to go on at a position on the analysis board.
         */
        GameAnalysisScreen(const PieceSet& t_pieces, core::RulesProvider& t_rules, engine::Analyzer& t_analyzer,
                           const core::OpeningBook& t_openings, engine::AnalysisWorker& t_worker,
                           const core::Settings::Analysis& t_settings, std::filesystem::path t_analysisDir,
                           BackFunction t_back, ContinueFunction t_continue);
        GameAnalysisScreen(const GameAnalysisScreen& t_other) = delete;
        GameAnalysisScreen(GameAnalysisScreen&& t_other) noexcept = delete;
        GameAnalysisScreen& operator=(const GameAnalysisScreen& t_other) = delete;
        GameAnalysisScreen& operator=(GameAnalysisScreen&& t_other) noexcept = delete;
        ~GameAnalysisScreen() noexcept override = default;

        //-------------------------------------------------
        // The game
        //-------------------------------------------------

        /**
         * @brief Shows a game and starts its analysis: from a saved file if there is a good one, else in the
         *        background. The user is at the bottom of the board. A game that cannot be read is reported on the
         *        page.
         *
         * @param t_game The game. It carries the PGN text.
         */
        void Open(core::GameSummary t_game);

        /**
         * @brief Chooses the colours of the squares of the board.
         *
         * @param t_theme The theme.
         */
        void SetBoardTheme(core::BoardTheme t_theme) noexcept;

        //-------------------------------------------------
        // Screen
        //-------------------------------------------------

        /**
         * @brief Gives the title of the page.
         *
         * @return "Game analysis" in the language of the user.
         */
        [[nodiscard]] std::string_view Title() const noexcept override;

        /**
         * @brief Tells that the page belongs to "My Games": it has no entry of its own in the menu.
         *
         * @return The id of the list of games.
         */
        [[nodiscard]] std::optional<ScreenId> MenuParent() const noexcept override;

        /**
         * @brief Starts again with an analysis that was stopped when the page was left.
         */
        void OnEnter() override;

        /**
         * @brief Stops the analysis that is running: nobody watches it.
         */
        void OnExit() override;

        /**
         * @brief Passes mouse and keys to the board.
         *
         * @param t_event The event.
         */
        void HandleEvent(const sf::Event& t_event) override;

        /**
         * @brief Takes care of the background work, and updates the board.
         *
         * @param t_dt The time since the last frame.
         */
        void Update(sf::Time t_dt) override;

        /**
         * @brief Draws the board.
         *
         * @param t_target Where to draw.
         */
        void Draw(sf::RenderTarget& t_target) override;

        /**
         * @brief Draws the side panel.
         */
        void DrawGui() override;

    private:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief What the page is doing about the analysis.
         */
        enum class Phase : std::uint8_t
        {
            EMPTY, ///< No game
            WAITING, ///< The analysis is to be started as soon as the worker is free
            RUNNING, ///< The engine is looking at the game
            DONE, ///< The analysis is there
            FAILED, ///< The game or the engine did not work: see m_error
            STOPPED ///< The analysis was stopped (page left, or the user stopped it)
        };

        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Looks for a saved analysis, or asks the worker to make one.
         */
        void StartAnalysis();

        /**
         * @brief Takes an analysis as the result: assesses the moves.
         *
         * @param t_analysis The analysis.
         */
        void UseAnalysis(core::GameAnalysis t_analysis);

        /**
         * @brief Finds the half-move of a position on the main line.
         *
         * @param t_id The node.
         *
         * @return The number of the half-move (0 is the start position), or -1 if the node is not on the main line.
         */
        [[nodiscard]] int PlyOf(core::GameState::NodeId t_id) const noexcept;

        /**
         * @brief Finds the half-move of the main line that the board is at: the one of the position itself, or of the
         *        last position of the main line before a variation.
         *
         * @return The number of the half-move.
         */
        [[nodiscard]] int CurrentPly() const;

        /**
         * @brief Writes a move of the main line as it is written in a comment, e.g. "14...Qxf2".
         *
         * @param t_ply The half-move, 1 is the first.
         *
         * @return The text.
         */
        [[nodiscard]] std::string PlayedLabel(int t_ply) const;

        /**
         * @brief Writes the move that the engine liked better than the move of a half-move, or nothing.
         *
         * @param t_ply The half-move, 1 is the first.
         *
         * @return The text, e.g. "14...Nf6". Empty if there is no better move. The answer is kept: the rules are asked
         *         only once for a half-move.
         */
        [[nodiscard]] std::string BetterLabel(int t_ply);

        /**
         * @brief Goes to the next or the previous mistake or blunder.
         *
         * @param t_forward True: later in the game. False: earlier.
         */
        void JumpToError(bool t_forward);

        /**
         * @brief Takes the move that the engine liked better, from the position before the move on the board, as a
         *        variation.
         */
        void PlayBetterMove();

        /**
         * @brief Draws the line with the buttons: the way back, flip, and continue on the board.
         */
        void DrawHeader();

        /**
         * @brief Draws what belongs to the state of the analysis: progress, error, or the numbers.
         */
        void DrawAssessment();

        /**
         * @brief Draws the table with the numbers of both sides, and the buttons for the next mistake.
         */
        void DrawSummary();

        /**
         * @brief Draws the box with the comment of the tutor, and the button for the better move.
         */
        void DrawTutor();

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        engine::AnalysisWorker& m_worker; ///< Analyzes a whole game in the background (not owned)
        const core::Settings::Analysis& m_settings; ///< The depth of the analysis (not owned)
        std::filesystem::path m_analysisDir; ///< The folder of the saved analyses
        BackFunction m_back; ///< Goes back to the list
        ContinueFunction m_continue; ///< Goes on at the analysis board
        GameBoard m_board; ///< The board, and the list of moves
        GameDetails m_details; ///< The window with the tags of the game
        TutorPanel m_tutor; ///< The box for the comment of the tutor

        core::GameSummary m_summary; ///< The game that is shown
        core::AnalysisJob m_job; ///< The main line of the game
        std::vector<core::GameState::NodeId> m_mainLine; ///< The nodes of the main line: m_mainLine[ply]
        std::vector<int> m_plyOfNode; ///< For every node of the game when it was opened: its half-move, or -1
        Phase m_phase{ Phase::EMPTY }; ///< What the page is doing
        std::string m_error; ///< Why the game or the analysis failed
        std::string m_saveNote; ///< Why the analysis could not be saved, if so
        std::optional<core::GameAnalysis> m_analysis; ///< The evaluations of the positions
        core::GameAssessment m_assessment; ///< The judgements of the moves
        std::map<int, std::string> m_betterLabels; ///< The better moves that were written, by half-move
        bool m_wantBack{ false }; ///< The user pressed the button: the page is left at the next Update()
        bool m_wantContinue{ false }; ///< The same for "Continue on board"
    };
} // namespace sg::chess::ui
