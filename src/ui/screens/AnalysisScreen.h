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

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include "core/GameBaseline.h"
#include "core/DrawRules.h"
#include "core/GameState.h"
#include "core/OpeningBook.h"
#include "core/Pgn.h"
#include "core/Position.h"
#include "core/RulesProvider.h"
#include "core/Settings.h"
#include "engine/Analyzer.h"
#include "ui/GameBoard.h"
#include "ui/GameDetails.h"
#include "ui/PgnMenu.h"
#include "ui/PieceSet.h"
#include "ui/Screen.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // AnalysisScreen
    //-------------------------------------------------

    /**
     * @brief The start page: a free board for analysis. There is nothing to learn here.
     *
     * Pieces are moved with the mouse. The played moves are listed on the right, and the user can
     * step through them with the buttons or the arrow keys.
     *
     * An engine analyzes the position while the page is shown: the evaluation bar left of the board,
     * the recommendations in the side panel (see EnginePanel) and an arrow for the best move on the board.
     *
     * The name of the opening is shown above the buttons. It belongs to the last position of the game
     * (up to the current one) that is in the opening book, so it stays when the game leaves the book.
     */
    class AnalysisScreen final : public Screen
    {
    public:
        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the page with the board in the start position.
         *
         * @param t_pieces The piece images. Not owned: they must outlive this screen.
         * @param t_rules The source of the rules. Not owned: it must outlive this screen.
         * @param t_analyzer The live analysis. Not owned: it must outlive this screen.
         * @param t_openings The names of the openings. Not owned: it must outlive this screen.
         * @param t_settings The settings of the analysis, read once here.
         * @param t_files The settings of the file dialog. The folder of a file that was opened is kept in them. Not
         *        owned: they must outlive this screen.
         * @param t_onFolderChanged Called after that folder was changed, so that the settings can be saved.
         *
         * @throws std::runtime_error If the rules cannot be queried.
         */
        AnalysisScreen(const PieceSet& t_pieces, core::RulesProvider& t_rules, engine::Analyzer& t_analyzer,
                       const core::OpeningBook& t_openings, const core::Settings::Analysis& t_settings,
                       core::Settings::Files& t_files, std::function<void()> t_onFolderChanged);

        AnalysisScreen(const AnalysisScreen& t_other) = delete;
        AnalysisScreen(AnalysisScreen&& t_other) noexcept = delete;
        AnalysisScreen& operator=(const AnalysisScreen& t_other) = delete;
        AnalysisScreen& operator=(AnalysisScreen&& t_other) noexcept = delete;

        ~AnalysisScreen() noexcept override = default;

        //-------------------------------------------------
        // The game
        //-------------------------------------------------

        /**
         * @brief Takes over a game, for example one from the list. What is on the board is replaced.
         *
         * @param t_game The moves. Its current position is shown.
         * @param t_headers The tags of the game.
         * @param t_flipped True to see the board from Black's side.
         */
        void ShowGame(core::GameState&& t_game, core::PgnHeaders&& t_headers, bool t_flipped);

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
         * @brief Returns the name shown in the navigation bar.
         *
         * @return The title, "Analysis".
         */
        [[nodiscard]] std::string_view Title() const noexcept override;

        /**
         * @brief Names the board if it has moves or comments that are not saved.
         *
         * @return The line, or std::nullopt.
         */
        [[nodiscard]] std::optional<std::string> UnsavedWork() override;

        /**
         * @brief Writes the game on the board into the games folder.
         *
         * @return What went wrong, or std::nullopt.
         */
        [[nodiscard]] std::optional<std::string> SaveUnsavedWork() override;

        /**
         * @brief Called when the page is shown: starts the analysis again if it is switched on.
         */
        void OnEnter() override;

        /**
         * @brief Called when another page takes over: stops the analysis, so the engine does not use the processor
         * for a page that is not shown.
         */
        void OnExit() override;

        /**
         * @brief Handles the mouse input on the board and the keys: arrow keys, Home and End step through the game, F
         * flips the board.
         *
         * @param t_event The event.
         */
        void HandleEvent(const sf::Event& t_event) override;

        /**
         * @brief Moves the evaluation bar and, a few times per second, takes over the lines of the analysis.
         *
         * @param t_dt The time since the previous frame.
         */
        void Update(sf::Time t_dt) override;

        /**
         * @brief Draws the evaluation bar, the board with the pieces and the highlights.
         *
         * @param t_target The surface to draw on.
         */
        void Draw(sf::RenderTarget& t_target) override;

        /**
         * @brief Builds the side panel with Dear ImGui: the status line, the buttons, the analysis and the list of
         * moves. Also writes the score on the evaluation bar and the labels around the board.
         */
        void DrawGui() override;

    private:
        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Writes the opening of the game into its tags (ECO, Opening, Variation, SubVariation).
         *
         * The opening of the game is the last named position of the main line. It does not depend on the position
         * that is shown on the board. Tags that were read from a file are only replaced if the book has a name for the
         * game, and tags that this method wrote are removed again if the game no longer has one.
         */
        void UpdateOpeningTags();

        /**
         * @brief Takes the game on the board as saved: it was just saved, opened or taken over.
         */
        void MarkSaved();

        /**
         * @brief Throws away the game on the board and starts at the normal start position, with White at the bottom.
         */
        void StartNewGame();

        /**
         * @brief Builds the top of the side panel: the name of the opening, the status of the game, and the buttons
         * that flip the board and start a new game. A new game asks first if moves have been played.
         */
        void DrawHeader();

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        GameBoard m_board; ///< The board, the engine and the list of moves
        core::GameBaseline m_baseline; ///< The game as it was saved or taken over
        PgnMenu m_pgnMenu; ///< Copy, paste, save and open a game as PGN
        GameDetails m_details; ///< The window for the details of the game: players, result, event, ...

        std::optional<core::Opening> m_taggedOpening; ///< The opening that UpdateOpeningTags() wrote into the tags
    };
}
