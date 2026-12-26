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

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "core/DataFiles.h"
#include "core/I18n.h"
#include "core/Settings.h"
#include "engine/EngineCheck.h"
#include "ui/Screen.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // SettingsScreen
    //-------------------------------------------------

    /**
     * @brief The page where the user changes the settings of the program.
     *
     * Every change is applied and saved at once: there is no button to confirm. The page does not know how: it changes
     * the settings and calls the function that it was given.
     */
    class SettingsScreen final : public Screen
    {
    public:
        /**
         * @brief What the page calls after a change: applies the settings and saves them.
         *
         * @return std::nullopt if it worked, or what went wrong (it is shown on the page).
         */
        using ApplyFunction = std::function<std::optional<std::string>()>;

        /**
         * @brief Called after the chess.com data was deleted or the settings were reset, so that the pages that show
         *        them can let go of what they have.
         */
        using ResetFunction = std::function<void()>;

        /**
         * @brief Tells the training page that its data was deleted.
         *
         * @param t_repertoires True if the repertoires are gone, false if only the learning history is.
         */
        using TrainingDeletedFunction = std::function<void(bool t_repertoires)>;

        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        /**
         * @brief Creates the settings page.
         *
         * @param t_settings The settings that the page changes. Not owned: they must outlive this page.
         * @param t_languages The languages that the user can choose from, see core::available_languages().
         * @param t_engineName The name of the engine that is running, to show it next to the path.
         * @param t_dataDir The data folder of the program, see core::data_dir(). The page shows what is in it and
         *        deletes on request.
         * @param t_apply Called after every change.
         * @param t_onReset Called after the chess.com data was deleted or the settings were reset.
         * @param t_onTrainingDeleted Called after repertoires or the learning history were deleted.
         */
        SettingsScreen(core::Settings& t_settings, std::vector<core::Language> t_languages, std::string t_engineName,
                       std::filesystem::path t_dataDir, ApplyFunction t_apply, ResetFunction t_onReset,
                       TrainingDeletedFunction t_onTrainingDeleted);

        SettingsScreen(const SettingsScreen& t_other) = delete;
        SettingsScreen(SettingsScreen&& t_other) noexcept = delete;
        SettingsScreen& operator=(const SettingsScreen& t_other) = delete;
        SettingsScreen& operator=(SettingsScreen&& t_other) noexcept = delete;

        ~SettingsScreen() noexcept override = default;

        //-------------------------------------------------
        // Screen
        //-------------------------------------------------

        /**
         * @brief Returns the name shown in the navigation bar.
         *
         * @return The title, in the language that is in use.
         */
        [[nodiscard]] std::string_view Title() const noexcept override;

        /**
         * @brief Copies the user name from the settings into the text field: it may have been changed on another page.
         */
        void OnEnter() override;

        /**
         * @brief Shows the settings on a page that fills the area to the right of the navigation bar.
         */
        void DrawGui() override;

    private:
        /**
         * @brief What the user has asked for and has to confirm.
         */
        enum class Action : std::uint8_t
        {
            NONE, ///< Nothing
            CLEAR_CACHE, ///< Delete the chess.com data
            CLEAR_ANALYSES, ///< Delete the game analyses
            CLEAR_GAMES, ///< Delete the files of the analysis board
            CLEAR_REPERTOIRES, ///< Delete the opening repertoires
            CLEAR_REVIEWS, ///< Delete the learning history
            RESET_SETTINGS, ///< Set the settings back to the defaults
            DELETE_ALL ///< The settings and every kind of data
        };

        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Draws a row with a number field for a search depth, and the text below it.
         *
         * The value is kept in range and saved when the user has finished typing, or has used the buttons.
         *
         * @param t_label The text at the left.
         * @param t_id The ID of the field. It must be different for every field.
         * @param t_hint The explanation below the field.
         * @param t_field The number in the settings.
         * @param t_clamp Brings a number into the allowed range.
         * @param t_buffer What the field shows while the user types.
         */
        void DrawDepth(const char* t_label, const char* t_id, const char* t_hint, int& t_field,
                       int (*t_clamp)(int), int& t_buffer);

        /**
         * @brief Draws the section "Accounts": the user name on chess.com.
         */
        void DrawAccounts();

        /**
         * @brief Draws the path of Stockfish with its test, and the engine that is in use.
         */
        void DrawEngine();

        /**
         * @brief Draws the list for the language.
         */
        void DrawLanguage();

        /**
         * @brief Draws the tab with the stored data: what there is, the buttons that delete it and the resets.
         */
        void DrawData();

        /**
         * @brief Gives the action that deletes a kind of data.
         *
         * @param t_kind The kind.
         *
         * @return The action.
         */
        [[nodiscard]] static Action ClearAction(core::DataKind t_kind) noexcept;

        /**
         * @brief Draws the question before something is deleted. It is a popup that is opened by DrawData().
         */
        void DrawConfirmation();

        /**
         * @brief Draws the list in the question of "Delete everything": the settings and every kind of data with the
         *        number of files and their size. The files of the analysis board are red.
         */
        void DrawDeleteAllList();

        /**
         * @brief Does what the user has confirmed, and writes the message that the page shows.
         *
         * @param t_action What to do.
         */
        void Perform(Action t_action);

        /**
         * @brief Counts the files of every kind again.
         */
        void RefreshUsage();

        /**
         * @brief Puts the settings into the fields of the page (depths, engine path, user name).
         */
        void LoadFields();

        /**
         * @brief Draws the choice of the colours of the board: a small board for each theme, the chosen one framed.
         */
        void DrawBoardTheme();

        /**
         * @brief Applies and saves the settings after a change, and keeps the error if there is one.
         */
        void Changed();

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        core::Settings& m_settings; ///< What the page changes
        std::vector<core::Language> m_languages; ///< The languages that there are, English first
        std::string m_engineName; ///< The name of the engine that is running, e.g. "Stockfish 17"
        std::filesystem::path m_dataDir; ///< The data folder of the program
        ApplyFunction m_apply; ///< Applies and saves the settings
        ResetFunction m_onReset; ///< Tells the other pages that the data or the settings were reset
        TrainingDeletedFunction m_onTrainingDeleted; ///< Tells the training page that its data was deleted
        std::array<char, core::Settings::MAX_USERNAME_LENGTH + 1> m_chesscomUsername{}; ///< The text field
        std::array<char, core::Settings::MAX_ENGINE_PATH_LENGTH + 1> m_enginePath{}; ///< The text field
        engine::EngineCheckTask m_check; ///< The test of the path, while it runs
        std::string m_checkedPath; ///< The text that the last test was started with
        std::optional<engine::EngineCheck> m_checkResult; ///< The result of the last test
        int m_liveDepthText{ 0 }; ///< The number field for the depth of the live analysis
        int m_assessmentDepthText{ 0 }; ///< The number field for the depth of the analysis of a game
        int m_newCardsText{ 0 }; ///< The number field for the new cards per day
        std::string m_error; ///< What went wrong when the settings were saved, or empty
        std::array<core::DataUsage, core::ALL_DATA_KINDS.size()> m_usage{}; ///< What is stored, by kind
        bool m_dataTabShown{ false }; ///< The tab "Data" was drawn in the last frame
        Action m_pending{ Action::NONE }; ///< What waits for the answer of the question
        bool m_openConfirmation{ false }; ///< The popup with the question has to be opened in this frame
        std::string m_dataMessage; ///< What the last deleting did, or empty
        bool m_dataMessageIsError{ false }; ///< Some files could not be deleted
    };
}
