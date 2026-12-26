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

#include <SFML/Graphics.hpp>
#include <cstddef>
#include <deque>
#include <functional>
#include <imgui.h>
#include <optional>
#include <string>
#include <vector>
#include "core/BoardTheme.h"
#include "core/GameState.h"
#include "core/Repertoire.h"
#include "core/RulesProvider.h"
#include "core/TrainingSession.h"
#include "ui/BoardView.h"
#include "ui/MoveInput.h"

namespace sg::chess::ui
{
    class PieceSet;

    //-------------------------------------------------
    // PracticeView
    //-------------------------------------------------

    /**
     * @brief The board and the panel of a practice session: the program plays the way to the position of a card,
     *        the user plays his move.
     *
     * The course of the session is in core::TrainingSession. The view writes nothing: it hands every answer that
     * belongs into the learning protocol to the caller.
     */
    class PracticeView
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief Takes an answer that belongs into the learning protocol.
         */
        using RecordFunction = std::function<void(const std::string& t_repertoireId, const core::Card& t_card,
                                                  bool t_correct)>;

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the view without a session.
         *
         * @param t_pieces The piece images.
         * @param t_rules The chess rules.
         * @param t_record Takes the answers.
         */
        PracticeView(const PieceSet& t_pieces, core::RulesProvider& t_rules, RecordFunction t_record);

        //-------------------------------------------------
        // Session
        //-------------------------------------------------

        /**
         * @brief Starts a session.
         *
         * @param t_repertoire The repertoire. The view has its own copy.
         * @param t_queue The cards, see core::build_queue().
         */
        void Start(core::Repertoire t_repertoire, const core::TrainingQueue& t_queue);

        /**
         * @brief Tells whether there is a session, a finished one included.
         *
         * @return True from Start() until the user leaves.
         */
        [[nodiscard]] bool IsOpen() const noexcept { return m_session.has_value(); }

        /**
         * @brief Ends the session, if there is one.
         */
        void Close() noexcept;

        /**
         * @brief Tells whether the last card of the session is done.
         *
         * @return True at the end of a session that is still open.
         */
        [[nodiscard]] bool IsFinished() const noexcept { return m_session && m_session->IsDone() && !IsBusy(); }

        /**
         * @brief Gives the id of the repertoire that is practised.
         *
         * @return The id, or an empty string without a session.
         */
        [[nodiscard]] std::string RepertoireId() const { return m_repertoire ? m_repertoire->Id() : std::string{}; }

        /**
         * @brief Sets the colors of the board.
         *
         * @param t_theme The colors.
         */
        void SetBoardTheme(core::BoardTheme t_theme) noexcept;

        //-------------------------------------------------
        // Page
        //-------------------------------------------------

        /**
         * @brief Takes the mouse on the board and the key that turns it.
         *
         * A click while the program plays moves skips to the position that is asked.
         *
         * @param t_event The event.
         */
        void HandleEvent(const sf::Event& t_event);

        /**
         * @brief Plays the next move of the way when its time has come.
         *
         * @param t_dt The time since the last call.
         */
        void Update(sf::Time t_dt);

        /**
         * @brief Draws the board.
         *
         * @param t_target The window.
         */
        void Draw(sf::RenderTarget& t_target);

        /**
         * @brief Builds the panel next to the board. The session is closed here when the user leaves.
         *
         * @param t_more The number of further new cards that can be offered at the end of a session. 0: none.
         *
         * @return True if the user asks for them.
         */
        [[nodiscard]] bool DrawGui(std::size_t t_more);

    private:
        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Brings the board on the way to the current card. What is common with the line on the board stays.
         */
        void Prepare();

        /**
         * @brief Plays the rest of the way at once.
         */
        void Skip();

        /**
         * @brief Tells whether the program is still busy and the user has to wait.
         *
         * @return True while moves are played or the last move is shown.
         */
        [[nodiscard]] bool IsBusy() const noexcept { return !m_way.empty() || m_wait > 0.0f; }

        /**
         * @brief Handles a move of the user in the position of the current card.
         *
         * @param t_uci The move.
         */
        void Answer(const std::string& t_uci);

        /**
         * @brief Gives the move of the current card in SAN.
         *
         * @return The move.
         */
        [[nodiscard]] std::string CardSan() const;

        /**
         * @brief Builds the text that says what to do now.
         */
        void DrawMessage() const;

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        RecordFunction m_record; ///< Takes the answers
        core::GameState m_game; ///< The board
        BoardView m_view; ///< Draws the board
        MoveInput m_input; ///< The mouse on the board
        std::optional<core::Repertoire> m_repertoire; ///< The repertoire that is practised
        std::optional<core::TrainingSession> m_session; ///< The session. Empty: the view is closed
        std::deque<std::string> m_way; ///< The moves that are still to be played to reach the card
        float m_wait{ 0.0f }; ///< Seconds until the next move is played or the next card comes
        bool m_prepare{ false }; ///< The next card is to be prepared when the waiting is over
        bool m_wrong{ false }; ///< The user has missed the current card just now
    };
}
