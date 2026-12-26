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
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "core/GameState.h"
#include "core/Piece.h"
#include "core/Repertoire.h"
#include "core/RepertoireDraft.h"
#include "core/RulesProvider.h"
#include "core/Scheduler.h"
#include "core/Settings.h"
#include "core/StudyImport.h"
#include "ui/BoardView.h"
#include "ui/FileDialog.h"
#include "ui/MoveInput.h"
#include "ui/PracticeView.h"
#include "ui/PieceSet.h"
#include "ui/Screen.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // TrainingScreen
    //-------------------------------------------------

    /**
     * @brief The page for the opening repertoires.
     *
     * The page has two views. The overview lists the repertoires of White and of Black with the number of new, due
     * and learned cards, and offers "New", "Import" and "Delete". The editor shows a board: the user plays the moves
     * of the repertoire, and every move that is played is put into the repertoire and saved at once. The list to
     * the right of the board shows the moves of the repertoire in the position on the board.
     *
     * Learning and reviewing the cards is not part of this page yet.
     */
    class TrainingScreen final : public Screen
    {
    public:
        /**
         * @brief Applies and saves the settings. Returns the reason if saving failed, else nothing.
         */
        using ApplyFunction = std::function<std::optional<std::string>()>;

        /**
         * @brief Ends the program.
         */
        using QuitFunction = std::function<void()>;

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the page. The repertoires are read when the page is shown.
         *
         * @param t_pieces The piece images. Not owned: they must outlive this screen.
         * @param t_rules The source of the rules. Not owned: it must outlive this screen.
         * @param t_settings The settings. The number of new cards per day is read from them, and the folder of the
         *        file dialog is kept in them. Not owned.
         * @param t_dataDir The data folder of the program. The repertoires are in a folder below it.
         * @param t_apply Applies and saves the settings. It is called when the folder of the file dialog changed.
         * @param t_quit Ends the program. Used when the user was asked about changes that are not saved.
         */
        TrainingScreen(const PieceSet& t_pieces, core::RulesProvider& t_rules, core::Settings& t_settings,
                       const std::filesystem::path& t_dataDir, ApplyFunction t_apply, QuitFunction t_quit);

        TrainingScreen(const TrainingScreen& t_other) = delete;
        TrainingScreen(TrainingScreen&& t_other) noexcept = delete;
        TrainingScreen& operator=(const TrainingScreen& t_other) = delete;
        TrainingScreen& operator=(TrainingScreen&& t_other) noexcept = delete;

        ~TrainingScreen() noexcept override = default;

        //-------------------------------------------------
        // Screen
        //-------------------------------------------------

        /**
         * @brief Returns the name shown in the navigation bar.
         *
         * @return The title, "Training".
         */
        [[nodiscard]] std::string_view Title() const noexcept override;

        /**
         * @brief Called when the page is shown: reads the repertoires and the learning history again if the
         *        overview is shown.
         */
        void OnEnter() override;

        /**
         * @brief Lets go of what the settings page has deleted and reads the files again.
         *
         * @param t_repertoires True if the repertoires are gone: an open editor is closed, too.
         */
        void Forget(bool t_repertoires);

        /**
         * @brief Asks the user first if the editor has changes that are not saved.
         *
         * @return True if the program may end at once.
         */
        [[nodiscard]] bool RequestClose() override;

        /**
         * @brief Handles the mouse on the board and the keys (arrow keys, Home, End, F) of the editor.
         *
         * @param t_event The event.
         */
        void HandleEvent(const sf::Event& t_event) override;

        /**
         * @brief Lets the program play its moves in a practice session.
         *
         * @param t_dt The time since the last call.
         */
        void Update(sf::Time t_dt) override;

        /**
         * @brief Draws the board of the editor.
         *
         * @param t_target The surface to draw on.
         */
        void Draw(sf::RenderTarget& t_target) override;

        /**
         * @brief Builds the overview or the editor, and the dialogs.
         */
        void DrawGui() override;

        /**
         * @brief Chooses the colours of the squares of the board.
         *
         * @param t_theme The theme.
         */
        void SetBoardTheme(core::BoardTheme t_theme) noexcept;

    private:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief The steps of the import dialog.
         */
        enum class ImportStage : std::uint8_t
        {
            SOURCE, ///< The file or the text is chosen
            CHAPTERS, ///< The chapters, the name and the colour are chosen
            REPORT ///< What was imported
        };

        /**
         * @brief What the import dialog holds.
         */
        struct ImportState
        {
            ImportStage stage{ ImportStage::SOURCE }; ///< The step
            std::array<char, 1024> path{}; ///< The path of the PGN file that was chosen, for the name of the repertoire
            std::array<char, 256> name{}; ///< The name of the new repertoire
            std::vector<core::StudyChapter> chapters; ///< The chapters of the study
            std::vector<bool> selected; ///< Which chapters are to be imported
            std::optional<core::Color> color; ///< The colour of the repertoire, if it is known
            std::string error; ///< What went wrong, shown in the dialog. Empty if nothing did
            std::string report; ///< The result, shown in the last step
        };

        /**
         * @brief A move of the user that the repertoire does not take without a question.
         */
        struct Conflict
        {
            core::Repertoire::NewMove move; ///< The move the user played
            std::string existingSan; ///< The move that is in the repertoire in this position
        };

        //-------------------------------------------------
        // Data
        //-------------------------------------------------

        /**
         * @brief Reads all repertoires and the learning history, and counts the cards.
         */
        void Reload();

        /**
         * @brief Starts to practise what is due and new today.
         *
         * @param t_repertoire The repertoire.
         */
        void StartPractice(const core::Repertoire& t_repertoire);

        /**
         * @brief Gives the cards that practising a repertoire would ask now.
         *
         * @param t_repertoire The repertoire.
         *
         * @return The cards, see core::build_practice_queue().
         */
        [[nodiscard]] core::TrainingQueue PracticeQueue(const core::Repertoire& t_repertoire) const;

        /**
         * @brief Writes an answer into the learning protocol.
         *
         * @param t_repertoireId The id of the repertoire.
         * @param t_card The card.
         * @param t_correct Whether the answer was right.
         */
        void Record(const std::string& t_repertoireId, const core::Card& t_card, bool t_correct);

        /**
         * @brief Counts the new, due and learned cards of every repertoire again.
         */
        void RefreshCounts();

        /**
         * @brief Saves a repertoire. A failure is shown in the error dialog.
         *
         * @param t_repertoire The repertoire.
         *
         * @return True if the file was written.
         */
        bool Save(const core::Repertoire& t_repertoire);

        /**
         * @brief Saves the working copy of the editor and takes it into the list of the overview.
         *
         * @return True if the file was written.
         */
        bool SaveDraft();

        /**
         * @brief Shows a message in the error dialog.
         *
         * @param t_message The text.
         */
        void ShowError(std::string t_message);

        //-------------------------------------------------
        // Editor
        //-------------------------------------------------

        /**
         * @brief Opens a repertoire in the editor: the board shows the start position, from the side of the user.
         *
         * @param t_repertoire The repertoire. The editor works on a copy of it until the user saves.
         * @param t_isNew True if it has no file yet.
         */
        void OpenEditor(core::Repertoire t_repertoire, bool t_isNew);

        /**
         * @brief Goes back to the overview. Changes that are not saved are lost.
         */
        void CloseEditor();

        /**
         * @brief Takes back the last change and shows the position in which it was made.
         */
        void Undo();

        /**
         * @brief Goes back to the last saved state. A repertoire that was never saved is closed.
         */
        void Discard();

        /**
         * @brief Takes a move that the user played on the board into the repertoire.
         *
         * @param t_move The move. It is legal in the position on the board.
         */
        void OnBoardMove(const core::Move& t_move);

        /**
         * @brief Puts a move into the working copy.
         *
         * @param t_move The move.
         * @param t_replace True: an other move of the user in the position is replaced.
         * @param t_line The moves that lead to the position before the move, for Undo().
         *
         * @return What happened.
         */
        core::Repertoire::AddResult AddToRepertoire(const core::Repertoire::NewMove& t_move, bool t_replace,
                                                    std::vector<std::string> t_line);

        /**
         * @brief Plays a move on the board without changing the repertoire.
         *
         * @param t_uci The move in UCI notation.
         */
        void PlayOnBoard(const std::string& t_uci);

        //-------------------------------------------------
        // Drawing
        //-------------------------------------------------

        /**
         * @brief Builds the list of repertoires.
         */
        void DrawOverview();

        /**
         * @brief Builds the panel of the editor: the buttons, the line and the moves of the position.
         */
        void DrawEditor();

        /**
         * @brief Builds the list of the moves that the repertoire has in the position on the board.
         */
        void DrawMoveList();

        /**
         * @brief Builds all dialogs. A dialog is opened by a flag, because the buttons are drawn in another window.
         */
        void DrawPopups();

        /**
         * @brief Builds the dialog for a new repertoire.
         */
        void DrawNewPopup();

        /**
         * @brief Builds the dialog that asks before a repertoire is deleted.
         */
        void DrawDeleteRepertoirePopup();

        /**
         * @brief Builds the dialog that asks before the changes are discarded.
         */
        void DrawDiscardPopup();

        /**
         * @brief Builds the dialog for leaving the editor with changes: save, discard or stay.
         */
        void DrawLeavePopup();

        /**
         * @brief Builds the dialog that asks whether the move of the user is replaced.
         */
        void DrawConflictPopup();

        /**
         * @brief Builds the dialog with an error message.
         */
        void DrawErrorPopup();

        /**
         * @brief Builds the import dialog.
         */
        void DrawImportPopup();

        //-------------------------------------------------
        // Import
        //-------------------------------------------------

        /**
         * @brief Reads a PGN file that the user chose, and goes to the next step of the import dialog. A file that
         *        cannot be read is reported in the dialog. The folder of the file is kept for the next time.
         *
         * @param t_path The file.
         */
        void ReadStudyFile(const std::filesystem::path& t_path);

        /**
         * @brief Reads the chapters from a text and goes to the next step of the import dialog.
         *
         * @param t_text The PGN text.
         */
        void ReadStudy(const std::string& t_text);

        /**
         * @brief Imports the chosen chapters into a new repertoire, saves it and writes the report.
         */
        void RunImport();

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        core::RulesProvider& m_rules; ///< The source of the rules (not owned)
        core::Settings& m_settings; ///< The settings (not owned)
        ApplyFunction m_apply; ///< Applies and saves the settings
        QuitFunction m_quit; ///< Ends the program
        std::filesystem::path m_folder; ///< The folder of the repertoires and of the learning history

        std::vector<core::Repertoire> m_repertoires; ///< All repertoires, White first, then by name
        std::vector<core::CardCounts> m_counts; ///< The cards of each repertoire, in the same order
        std::vector<std::string> m_problems; ///< What was wrong with files when they were read (English)
        core::ReviewState m_state; ///< The learning state, from the history of all devices
        std::int64_t m_utcOffset{ 0 }; ///< The offset of the local time to UTC in seconds
        std::size_t m_newLeft{ 0 }; ///< The new cards that may still be started today

        BoardView m_view; ///< The board of the editor
        MoveInput m_input; ///< The mouse input on the board
        core::GameState m_game; ///< What was played on the board
        PracticeView m_practice; ///< The practice session, if one is open
        std::optional<core::RepertoireDraft> m_draft; ///< The repertoire in the editor. Empty: the overview is shown

        std::array<char, 256> m_newName{}; ///< The name in the dialog for a new repertoire
        core::Color m_newColor{ core::Color::WHITE }; ///< The colour in that dialog
        std::string m_deleteRepertoireId; ///< The repertoire that the user wants to delete
        std::string m_deleteMoveId; ///< The move whose line is deleted after the list is drawn
        std::optional<Conflict> m_conflict; ///< The move that waits for the answer
        std::string m_error; ///< The text of the error dialog
        ImportState m_import; ///< The import dialog
        FileDialog m_fileDialog; ///< The dialog in which the PGN file is chosen

        std::optional<std::string> m_clickedMove; ///< A move of the list to be played, after the list is drawn

        bool m_openNew{ false }; ///< The dialog for a new repertoire is to be opened
        bool m_openImport{ false }; ///< The import dialog is to be opened
        bool m_openDeleteRepertoire{ false }; ///< The question for deleting a repertoire is to be opened
        bool m_openDiscard{ false }; ///< The question for discarding the changes is to be opened
        bool m_openLeave{ false }; ///< The question for leaving the editor is to be opened
        bool m_quitAfterLeave{ false }; ///< The program ends when the editor was left
        bool m_openConflict{ false }; ///< The question for replacing a move is to be opened
        bool m_openError{ false }; ///< The error dialog is to be opened
    };
}
