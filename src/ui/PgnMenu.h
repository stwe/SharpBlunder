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

#include <utility>
#include <optional>
#include <array>
#include <filesystem>
#include <functional>
#include <string>
#include "core/GameState.h"
#include "core/Pgn.h"
#include "core/RulesProvider.h"
#include "core/Settings.h"
#include "ui/FileDialog.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // PgnMenu
    //-------------------------------------------------

    /**
     * @brief The button "PGN" with its menu: copy the game to the clipboard, paste a game from it, save it to a
     * file and open a file. The menu also copies the FEN of the position on the board and sets up a game from a FEN.
     *
     * Games are saved and opened in the PGN format, so other programs (lichess, chess.com, Scid, ...) can read them.
     * The default folder for files is "games" in the data directory of the program.
     *
     * Opening a game replaces the current one. If the current game has moves, the user is asked first.
     * Whatever goes wrong while reading or writing is shown in a window with the reason.
     */
    class PgnMenu
    {
    public:
        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the menu.
         *
         * @param t_rules The source of the rules, needed to read a game. Not owned: it must outlive this menu.
         * @param t_files The settings of the file dialog: the folder in which a file was chosen the last time. The
         *        menu writes it. Not owned: it must outlive this menu.
         * @param t_onFolderChanged Called after the folder in t_files was changed, so that the settings can be saved.
         */
        PgnMenu(core::RulesProvider& t_rules, core::Settings::Files& t_files,
                std::function<void()> t_onFolderChanged);

        PgnMenu(const PgnMenu& t_other) = delete;
        PgnMenu(PgnMenu&& t_other) noexcept = delete;
        PgnMenu& operator=(const PgnMenu& t_other) = delete;
        PgnMenu& operator=(PgnMenu&& t_other) noexcept = delete;

        ~PgnMenu() noexcept = default;

        //-------------------------------------------------
        // Frame steps
        //-------------------------------------------------

        /**
         * @brief Writes the game into a new file of the games folder, without asking for a name.
         *
         * @param t_game The moves.
         * @param t_headers The tags.
         *
         * @return What went wrong, or std::nullopt.
         */
        [[nodiscard]] std::optional<std::string> SaveToGames(const core::GameState& t_game,
                                                             const core::PgnHeaders& t_headers);

        /**
         * @brief Tells once that the user has saved the game to a file.
         *
         * @return True if the game was saved since the last call.
         */
        [[nodiscard]] bool TakeSaved() noexcept { return std::exchange(m_saved, false); }

        /**
         * @brief Builds the button, the menu and the windows with Dear ImGui. Call it while a GUI frame is being built.
         *
         * The button is placed at the current position of the cursor.
         *
         * @param t_game The game. It is written, and it is replaced if a game is opened.
         * @param t_headers The tags of the game. They are written, and replaced if a game is opened.
         *
         * @return True in the frame in which another game was opened. The caller has to update what depends on the
         *         game: the position is the start position of the new game.
         */
        [[nodiscard]] bool Draw(core::GameState& t_game, core::PgnHeaders& t_headers);

        /**
         * @brief Returns the width of the button.
         *
         * @return The width in pixels.
         */
        [[nodiscard]] static float ButtonWidth();

    private:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief What the user chose in the menu.
         */
        enum class Action
        {
            NONE,
            COPY,
            PASTE,
            SAVE,
            OPEN,
            COPY_FEN,
            SETUP_FEN
        };

        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Opens a game from PGN text, or asks first if the current game has moves.
         *
         * @param t_text The PGN text.
         * @param t_game The game.
         * @param t_headers The tags.
         *
         * @return True if the game was opened.
         */
        [[nodiscard]] bool Load(const std::string& t_text, core::GameState& t_game, core::PgnHeaders& t_headers);

        /**
         * @brief Starts a new game from the position of a FEN, or asks first if the current game has moves.
         *
         * @param t_fen The FEN.
         * @param t_game The game.
         * @param t_headers The tags.
         *
         * @return True if the game was replaced.
         */
        [[nodiscard]] bool LoadFen(const std::string& t_fen, core::GameState& t_game, core::PgnHeaders& t_headers);

        /**
         * @brief Replaces the game with a new one that starts from a FEN. An error is shown in a window: the FEN is
         * not valid, or the position cannot be played.
         *
         * @param t_fen The FEN.
         * @param t_game The game.
         * @param t_headers The tags. They are reset: it is a new game.
         *
         * @return True if the game was replaced.
         */
        [[nodiscard]] bool ReplaceWithFen(const std::string& t_fen, core::GameState& t_game,
                                          core::PgnHeaders& t_headers);

        /**
         * @brief Replaces the game with the one in a PGN text. An error is shown in a window.
         *
         * @param t_text The PGN text.
         * @param t_game The game.
         * @param t_headers The tags.
         *
         * @return True if the game was opened.
         */
        [[nodiscard]] bool Replace(const std::string& t_text, core::GameState& t_game, core::PgnHeaders& t_headers);

        /**
         * @brief Writes the game to the file in the path field. An error is shown in a window.
         *
         * @param t_game The game.
         * @param t_headers The tags.
         *
         * @return True if the file was written.
         */
        [[nodiscard]] bool SaveFile(const core::GameState& t_game, const core::PgnHeaders& t_headers);

        /**
         * @brief Reads the file in the path field and opens the game. An error is shown in a window.
         *
         * @param t_game The game.
         * @param t_headers The tags.
         *
         * @return True if the game was opened.
         */
        [[nodiscard]] bool OpenFile(core::GameState& t_game, core::PgnHeaders& t_headers);

        /**
         * @brief Writes a text into the path field.
         *
         * @param t_path The text. A text that is too long is cut off.
         */
        void SetPath(const std::string& t_path);

        /**
         * @brief Keeps the folder of a file that the user chose, so that the next dialog starts there.
         *
         * @param t_file The file.
         */
        void RememberFolder(const std::filesystem::path& t_file);

        /**
         * @brief Writes a text into the FEN field.
         *
         * @param t_fen The text. A text that is too long is cut off.
         */
        void SetFen(const std::string& t_fen);

        /**
         * @brief Remembers an error to show in a window.
         *
         * @param t_message What went wrong.
         */
        void ShowError(const std::string& t_message);

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        core::RulesProvider& m_rules;  ///< The source of the rules (not owned)

        std::array<char, 512> m_path{};  ///< The path in the windows for saving and opening
        core::Settings::Files& m_files; ///< The folder of the file dialog (not owned)
        std::function<void()> m_onFolderChanged; ///< Called after the folder was changed
        FileDialog m_fileDialog; ///< The dialog in which a file to open is chosen
        std::array<char, 128> m_fen{};   ///< The FEN in the window for the position
        std::string m_pending;           ///< PGN text or FEN that waits for the answer to "Replace the game?"
        bool m_pendingIsFen{ false };    ///< m_pending is a FEN
        std::string m_error;             ///< The text of the last error
        bool m_saved{ false };           ///< The game was written to a file, until TakeSaved()
        std::string m_notice;            ///< What the button says for a moment: "Copied", "Saved"
        double m_noticeUntil{ 0.0 };     ///< Until when (ImGui time) the button says the notice

        // A window must be opened from the place where it is built, not from inside another window that is closed
        // in the same frame. So the helpers only note that a window is wanted, and Draw() opens it.
        bool m_wantReplacePopup{ false };  ///< The question "Replace the game?" is to be opened
        bool m_wantErrorPopup{ false };    ///< The window with the error is to be opened
    };
}
