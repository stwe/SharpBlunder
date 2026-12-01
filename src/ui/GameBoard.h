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
#include <SFML/System/Vector2.hpp>
#include <SFML/Window/Event.hpp>
#include <imgui.h>
#include <optional>
#include <string>
#include "core/DrawRules.h"
#include "core/GameState.h"
#include "core/OpeningBook.h"
#include "core/Pgn.h"
#include "core/RulesProvider.h"
#include "core/Score.h"
#include "engine/Analyzer.h"
#include "ui/BoardOverlay.h"
#include "ui/BoardView.h"
#include "ui/EnginePanel.h"
#include "ui/EvalBar.h"
#include "ui/Layout.h"
#include "ui/MoveInput.h"
#include "ui/NotationPanel.h"
#include "ui/PieceSet.h"
#include "ui/PlayerStrip.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // GameBoard
    //-------------------------------------------------

    /**
     * @brief Everything that the pages with a game on a board have in common: the board with the evaluation bar and
     *        the players, the moves that are played on it, the engine and the list of moves.
     *
     * A page owns a GameBoard and puts its own side panel next to it. The board takes care of the mouse and the
     * keys, the engine and the drawing of the board. The page decides what is in the side panel and what the
     * buttons do. Two pages use it: the analysis board (a free board) and the analysis of a game from a list.
     */
    class GameBoard
    {
    public:
        //-------------------------------------------------
        // Layout
        //-------------------------------------------------

        // The board is a little smaller than it could be: a strip with a player fits above and below it.
        static constexpr float SQUARE_SIZE{ 72.0f };

        // The space to the left of the evaluation bar and to the right of the side panel.
        static constexpr float MARGIN{ PAGE_MARGIN_SIDE };

        // The strips with a player above and below the board, and the gap between a strip and the board.
        static constexpr float STRIP_HEIGHT{ 46.0f };
        static constexpr float STRIP_GAP{ 4.0f };

        // The files are written between the board and the lower strip.
        static constexpr float COORDINATE_ROW{ 22.0f };
        static constexpr float BOARD_TOP{ PAGE_MARGIN_TOP + STRIP_HEIGHT + STRIP_GAP };
        static constexpr float BOARD_PIXELS{ static_cast<float>(core::BOARD_SIZE) * SQUARE_SIZE };

        // The evaluation bar starts to the right of the navigation bar and is as tall as the board. The gap also
        // holds the numbers of the ranks. The files are written below the board, where there is room.
        static constexpr float EVAL_BAR_WIDTH{ 36.0f };
        static constexpr float EVAL_BAR_GAP{ 26.0f };
        static constexpr sf::Vector2f EVAL_BAR_ORIGIN{ NAVIGATION_WIDTH + MARGIN, BOARD_TOP };
        static constexpr sf::Vector2f EVAL_BAR_SIZE{ EVAL_BAR_WIDTH, BOARD_PIXELS };

        // The board starts to the right of the evaluation bar. The strip with the lower player is below the files.
        static constexpr sf::Vector2f BOARD_ORIGIN{ EVAL_BAR_ORIGIN.x + EVAL_BAR_WIDTH + EVAL_BAR_GAP, BOARD_TOP };
        static constexpr float LOWER_STRIP_TOP{ BOARD_TOP + BOARD_PIXELS + COORDINATE_ROW };

        // The side panel is to the right of the board and as tall as the board with the two strips. The gap to the
        // board is smaller than the margin, so that the panel stays wide enough for its buttons.
        static constexpr float PANEL_GAP{ 18.0f };
        static constexpr float PANEL_LEFT{ BOARD_ORIGIN.x + BOARD_PIXELS + PANEL_GAP };
        static constexpr float PANEL_TOP{ PAGE_MARGIN_TOP };
        static constexpr float PANEL_HEIGHT{ LOWER_STRIP_TOP + STRIP_HEIGHT - PANEL_TOP };

        /**
         * @brief Gives the size of the side panel for a window.
         *
         * @param t_displaySize The size of the window.
         *
         * @return The width is what is left to the right of the board, the height is fixed.
         */
        [[nodiscard]] static ImVec2 PanelSize(const ImVec2& t_displaySize) noexcept
        {
            return { t_displaySize.x - PANEL_LEFT - MARGIN, PANEL_HEIGHT };
        }

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the board with an empty game.
         *
         * @param t_pieces The images of the pieces. Not owned.
         * @param t_rules The source of the rules. Not owned.
         * @param t_analyzer The live analysis. Not owned.
         * @param t_openings The names of the openings. Not owned.
         * @param t_engineOn Whether the engine is switched on when the page is shown for the first time.
         */
        GameBoard(const PieceSet& t_pieces, core::RulesProvider& t_rules, engine::Analyzer& t_analyzer,
                  const core::OpeningBook& t_openings, bool t_engineOn);
        GameBoard(const GameBoard& t_other) = delete;
        GameBoard(GameBoard&& t_other) noexcept = delete;
        GameBoard& operator=(const GameBoard& t_other) = delete;
        GameBoard& operator=(GameBoard&& t_other) noexcept = delete;
        ~GameBoard() noexcept = default;

        //-------------------------------------------------
        // Life of a page
        //-------------------------------------------------

        /**
         * @brief Starts the live analysis if it is switched on. Call it when the page is shown.
         */
        void OnEnter();

        /**
         * @brief Stops the live analysis. Call it when the page is left.
         */
        void OnExit();

        /**
         * @brief Takes the mouse and the keys: moves on the board, the arrow keys, Home, End and F (flip).
         *
         * @param t_event The event.
         */
        void HandleEvent(const sf::Event& t_event);

        /**
         * @brief Moves the evaluation bar and takes over the lines of the engine.
         *
         * @param t_dt The time since the last frame.
         */
        void Update(sf::Time t_dt);

        /**
         * @brief Draws the evaluation bar and the board. It is drawn before the windows of the side panel.
         *
         * @param t_target Where to draw.
         */
        void Draw(sf::RenderTarget& t_target);

        //-------------------------------------------------
        // Parts of the side panel
        //-------------------------------------------------

        /**
         * @brief Draws the strips with the players above and below the board.
         */
        void DrawPlayers();

        /**
         * @brief Draws the label of the evaluation bar and the coordinates. Call it after the side panel is done.
         */
        void DrawLabels();

        /**
         * @brief Writes the name of the opening of the game, or a text if the game has none (yet).
         *
         * @param t_fallback The text for a game without an opening name, in the language of the user.
         */
        void DrawTitle(const char* t_fallback) const;

        /**
         * @brief Writes the state of the game (whose move it is, check, checkmate, draw), and moves the cursor so that
         *        buttons can follow on the same line at the right end.
         *
         * @param t_reservedWidth The width that the buttons need.
         *
         * @return The reason why a draw can be claimed or has happened, if there is one: see DrawDrawHint().
         */
        [[nodiscard]] std::optional<core::DrawReason> DrawStatus(float t_reservedWidth);

        /**
         * @brief Writes the hint that a draw can be claimed (threefold repetition, 50-move rule).
         *
         * @param t_draw What DrawStatus() has returned.
         */
        void DrawDrawHint(const std::optional<core::DrawReason>& t_draw) const;

        /**
         * @brief Draws the engine with its recommended moves. A click on a move plays it.
         */
        void DrawEngine();

        //-------------------------------------------------
        // The game
        //-------------------------------------------------

        /**
         * @brief Must be called after the position has changed: forgets a move that is half made, shows the current
         *        move in the list, restarts the engine and looks for the name of the opening.
         */
        void PositionChanged();

        /**
         * @brief Puts another game on the board. The list of moves starts afresh and the board shows the position
         *        that the game has as its current one.
         *
         * @param t_game The new game.
         * @param t_headers The tags of the new game.
         */
        void Replace(core::GameState&& t_game, core::PgnHeaders&& t_headers);

        /**
         * @brief Sets a score that the evaluation bar shows while the live engine is switched off.
         *
         * A page that has the evaluations of a game from before uses this: the bar shows what the engine said about
         * the position that is on the board, and no engine has to run.
         *
         * @param t_score The score from the point of view of White, or std::nullopt for no score (the bar is in the
         *        middle).
         */
        void SetReferenceScore(std::optional<core::Score> t_score) noexcept
        {
            m_referenceScore = t_score;
        }

        /**
         * @brief Sets an arrow on the board that is shown while the live engine is switched off.
         *
         * @param t_move The move that the arrow shows, or std::nullopt for no arrow. A move that is not legal in the
         *        position that is on the board is not shown.
         */
        void SetArrow(std::optional<core::Move> t_move) noexcept
        {
            m_arrow = t_move;
        }

        /**
         * @brief Gives the game on the board.
         *
         * @return The game.
         */
        [[nodiscard]] core::GameState& Game() noexcept
        {
            return m_game;
        }

        /**
         * @brief Gives the game on the board.
         *
         * @return The game.
         */
        [[nodiscard]] const core::GameState& Game() const noexcept
        {
            return m_game;
        }

        /**
         * @brief Gives the tags of the game (players, result, ...).
         *
         * @return The tags.
         */
        [[nodiscard]] core::PgnHeaders& Headers() noexcept
        {
            return m_headers;
        }

        /**
         * @brief Gives the tags of the game (players, result, ...).
         *
         * @return The tags.
         */
        [[nodiscard]] const core::PgnHeaders& Headers() const noexcept
        {
            return m_headers;
        }

        /**
         * @brief Gives the list of moves with the buttons below it.
         *
         * @return The panel.
         */
        [[nodiscard]] NotationPanel& Notation() noexcept
        {
            return m_notationPanel;
        }

        /**
         * @brief Gives the board.
         *
         * @return The board.
         */
        [[nodiscard]] BoardView& Board() noexcept
        {
            return m_boardView;
        }

        /**
         * @brief Gives the names of the openings.
         *
         * @return The book.
         */
        [[nodiscard]] const core::OpeningBook& Openings() const noexcept
        {
            return m_openings;
        }

        /**
         * @brief Gives the rules.
         *
         * @return The source of the rules.
         */
        [[nodiscard]] core::RulesProvider& Rules() noexcept
        {
            return m_rules;
        }

    private:
        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Collects what is drawn on top of the board: the last move, check, the selection, the arrow.
         *
         * @return The overlay.
         */
        [[nodiscard]] BoardOverlay BuildOverlay() const;

        /**
         * @brief Writes the state of the game as text.
         *
         * @param t_draw The draw that applies to the position, if there is one.
         *
         * @return The text.
         */
        [[nodiscard]] std::string StatusText(const std::optional<core::DrawReason>& t_draw) const;

        /**
         * @brief Looks for the name of the opening of the game so far.
         */
        void UpdateOpening();

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        // m_input refers to m_boardView, so m_boardView must be declared first.
        core::RulesProvider& m_rules; ///< The source of the rules (not owned)
        core::GameState m_game; ///< The moves played on the board
        BoardView m_boardView; ///< Draws the board
        MoveInput m_input; ///< Turns mouse input into moves
        const core::OpeningBook& m_openings; ///< The names of the openings (not owned)
        EvalBar m_evalBar; ///< The evaluation bar left of the board
        EnginePanel m_enginePanel; ///< The recommended moves
        NotationPanel m_notationPanel; ///< The list of moves and the navigation buttons
        PlayerStrip m_playerStrip; ///< The players above and below the board
        core::PgnHeaders m_headers; ///< The tags of the game: the players are written in the strips
        std::optional<core::Opening> m_opening; ///< The opening of the game so far, if it has a name
        std::optional<core::Score> m_referenceScore; ///< What the bar shows without the live engine
        std::optional<core::Move> m_arrow; ///< The arrow without the live engine
    };
} // namespace sg::chess::ui
