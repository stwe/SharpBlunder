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

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include "core/BoardTheme.h"
#include "core/Period.h"

namespace sg::chess::core
{
    //-------------------------------------------------
    // Settings
    //-------------------------------------------------

    /**
     * @brief The settings of the program, which the user changes on the settings page.
     *
     * They are kept in the file settings.json in the data directory (see load_settings() and save_settings()). Every
     * member has a default, so a missing file or a missing entry is not a problem. What a later version of the program
     * has added to the file is kept when this version saves it again.
     */
    struct Settings
    {
        /**
         * @brief The settings of the analysis page.
         */
        struct Analysis
        {
            /**
             * @brief The smallest search depth that is allowed (except 0, "no limit", for the live analysis).
             */
            static constexpr int MIN_DEPTH{ 6 };

            /**
             * @brief The largest search depth of the live analysis.
             */
            static constexpr int MAX_LIVE_DEPTH{ 60 };

            /**
             * @brief The largest search depth when a whole game is analyzed.
             */
            static constexpr int MAX_ASSESSMENT_DEPTH{ 40 };

            /**
             * @brief The depth of the live analysis if nothing is set: the engine stops after a few seconds.
             */
            static constexpr int DEFAULT_LIVE_DEPTH{ 22 };

            /**
             * @brief The depth for the analysis of a whole game if nothing is set. It is far above the strength of
             *        people, and fast enough for a game of 50 moves to take less than a minute.
             */
            static constexpr int DEFAULT_ASSESSMENT_DEPTH{ 16 };

            bool engineOnAtStart{ true }; ///< Whether the engine is running when the analysis page is first shown
            int maxDepth{ DEFAULT_LIVE_DEPTH }; ///< The depth at which the live analysis stops. 0: it never stops
            int assessmentDepth{ DEFAULT_ASSESSMENT_DEPTH }; ///< The depth for the analysis of a whole game

            /**
             * @brief Brings a depth for the live analysis into the allowed range.
             *
             * @param t_depth Any number. 0 means "no limit" and stays 0. A negative number is nonsense and gives the
             *        default. The others are kept between MIN_DEPTH and MAX_LIVE_DEPTH.
             *
             * @return The depth to use.
             */
            [[nodiscard]] static constexpr int ClampLiveDepth(const int t_depth) noexcept
            {
                if (t_depth < 0)
                {
                    return DEFAULT_LIVE_DEPTH;
                }

                return t_depth == 0 ? 0 : std::clamp(t_depth, MIN_DEPTH, MAX_LIVE_DEPTH);
            }

            /**
             * @brief Brings a depth for the analysis of a game into the allowed range.
             *
             * @param t_depth Any number. 0 or less is nonsense and gives the default. The others are kept between
             *        MIN_DEPTH and MAX_ASSESSMENT_DEPTH.
             *
             * @return The depth to use.
             */
            [[nodiscard]] static constexpr int ClampAssessmentDepth(const int t_depth) noexcept
            {
                return t_depth <= 0 ? DEFAULT_ASSESSMENT_DEPTH : std::clamp(t_depth, MIN_DEPTH, MAX_ASSESSMENT_DEPTH);
            }

            /**
             * @brief Compares the settings of the analysis page.
             *
             * @return True if everything is the same.
             */
            [[nodiscard]] bool operator==(const Analysis&) const = default;
        };

        /**
         * @brief The accounts of the user on the websites that the games come from.
         */
        struct Accounts
        {
            /**
             * @brief The account on chess.com.
             */
            struct ChessCom
            {
                std::string username; ///< The name on chess.com. Empty if the user has not set one
                Period period{ DEFAULT_PERIOD }; ///< How far back the list of games reaches

                /**
                 * @brief Compares the account.
                 *
                 * @return True if everything is the same.
                 */
                [[nodiscard]] bool operator==(const ChessCom&) const = default;
            };

            ChessCom chesscom; ///< chess.com

            /**
             * @brief Compares the accounts.
             *
             * @return True if everything is the same.
             */
            [[nodiscard]] bool operator==(const Accounts&) const = default;
        };

        /**
         * @brief The chess engine.
         */
        struct Engine
        {
            std::string path; ///< The path of Stockfish. Empty: look for "stockfish" (see stockfish_path())

            /**
             * @brief Compares the engine settings.
             *
             * @return True if everything is the same.
             */
            [[nodiscard]] bool operator==(const Engine&) const = default;
        };

        /**
         * @brief How the program looks.
         */
        struct Appearance
        {
            BoardTheme boardTheme{ DEFAULT_BOARD_THEME }; ///< The colours of the squares of the board

            /**
             * @brief Compares the appearance.
             *
             * @return True if everything is the same.
             */
            [[nodiscard]] bool operator==(const Appearance&) const = default;
        };

        /**
         * @brief The opening training.
         */
        struct Training
        {
            /**
             * @brief The smallest number of new cards per day.
             */
            static constexpr int MIN_NEW_CARDS{ 1 };

            /**
             * @brief The largest number of new cards per day.
             */
            static constexpr int MAX_NEW_CARDS{ 200 };

            /**
             * @brief The number of new cards per day if the user did not choose one.
             */
            static constexpr int DEFAULT_NEW_CARDS{ 10 };

            std::string deviceId; ///< The id of this device (see is_valid_id()). Empty until it is made, see below
            int newCardsPerDay{ DEFAULT_NEW_CARDS }; ///< How many new cards are started in one day

            /**
             * @brief Brings a number of new cards per day into the allowed range.
             *
             * @param t_count The number.
             *
             * @return The number, at least MIN_NEW_CARDS and at most MAX_NEW_CARDS.
             */
            [[nodiscard]] static constexpr int ClampNewCards(const int t_count) noexcept
            {
                return t_count < MIN_NEW_CARDS ? MIN_NEW_CARDS : (t_count > MAX_NEW_CARDS ? MAX_NEW_CARDS : t_count);
            }

            /**
             * @brief Compares the training settings.
             *
             * @return True if everything is the same.
             */
            [[nodiscard]] bool operator==(const Training&) const = default;
        };

        /**
         * @brief Where the program looks for files.
         */
        struct Files
        {
            std::string pgnFolder; ///< The folder in which the user chose a PGN file the last time. Empty: none yet

            /**
             * @brief Compares the file settings.
             *
             * @return True if everything is the same.
             */
            [[nodiscard]] bool operator==(const Files&) const = default;
        };

        /**
         * @brief The longest user name that is kept. Names on chess.com are shorter. A longer text is a mistake.
         */
        static constexpr std::size_t MAX_USERNAME_LENGTH{ 50 };

        /**
         * @brief The longest path of the engine that is kept. A longer text is a mistake.
         */
        static constexpr std::size_t MAX_ENGINE_PATH_LENGTH{ 1024 };

        /**
         * @brief The longest path of a folder that is kept. A longer text is a mistake.
         */
        static constexpr std::size_t MAX_FOLDER_PATH_LENGTH{ 4096 };

        /**
         * @brief The value of language that means: use the language of the system.
         */
        static constexpr const char* AUTO_LANGUAGE{ "auto" };

        std::string language{ AUTO_LANGUAGE };  ///< "auto" or the code of a language, e.g. "en" or "de"
        Appearance appearance;                  ///< How the program looks
        Engine engine;                          ///< The chess engine
        Analysis analysis;                      ///< The analysis page
        Accounts accounts;                      ///< The accounts on websites
        Training training;                      ///< The opening training
        Files files;                            ///< The folders of the file dialog

        std::string extra;  ///< Entries of the file that this version does not know, as JSON text. Kept, not used

        /**
         * @brief Compares all settings, the unknown entries included.
         *
         * @return True if everything is the same.
         */
        [[nodiscard]] bool operator==(const Settings&) const = default;
    };

    /**
     * @brief The result of load_settings().
     */
    struct LoadedSettings
    {
        Settings settings;    ///< The settings: what was read, and the defaults for what was not in the file
        std::string problem;  ///< What went wrong, in English. Empty if the file was fine or did not exist
    };

    //-------------------------------------------------
    // File
    //-------------------------------------------------

    /**
     * @brief Returns the path of the settings file: settings.json in the data directory.
     *
     * @return The path. The file may not exist.
     */
    [[nodiscard]] std::filesystem::path settings_path();

    /**
     * @brief Reads the settings from a file.
     *
     * A file that does not exist is not an error: the defaults are used. Entries with a wrong type or a value that
     * makes no sense are replaced by their defaults. A file that is not JSON at all is renamed to "<name>.bak" (an
     * older backup is replaced), so that the user can look at it, and the defaults are used. This function does not
     * throw.
     *
     * @param t_path The path of the file.
     *
     * @return The settings, and the problem if there was one.
     */
    [[nodiscard]] LoadedSettings load_settings(const std::filesystem::path& t_path);

    /**
     * @brief Writes the settings to a file.
     *
     * The text is written to "<name>.tmp" first and then renamed, so a crash cannot leave a half-written file. The
     * directory is made if it does not exist. This function does not throw.
     *
     * @param t_path The path of the file.
     * @param t_settings The settings.
     *
     * @return std::nullopt if it worked, or what went wrong, in English.
     */
    [[nodiscard]] std::optional<std::string> save_settings(const std::filesystem::path& t_path,
                                                           const Settings& t_settings);

    //-------------------------------------------------
    // Text
    //-------------------------------------------------

    /**
     * @brief Parses the text of a settings file.
     *
     * @param t_text The JSON text.
     *
     * @return The settings, or std::nullopt if the text is not a JSON object.
     */
    [[nodiscard]] std::optional<Settings> settings_from_json(const std::string& t_text);

    /**
     * @brief Writes settings as the text of a settings file: JSON with indentation and a line feed at the end.
     *
     * @param t_settings The settings.
     *
     * @return The text.
     */
    [[nodiscard]] std::string settings_to_json(const Settings& t_settings);

    /**
     * @brief Makes sure that the settings have an id for this device.
     *
     * The id names the file of the learning protocol of this device. It belongs to the device and so it is kept in the
     * settings and not in the folder of the repertoires, which can be synchronized with other devices: two devices
     * would get the same id then, and write to the same file.
     *
     * @param t_settings The settings. If they have no valid id, a new one is made.
     *
     * @return True if an id was made. The settings have to be saved then.
     */
    [[nodiscard]] bool ensure_device_id(Settings& t_settings);
} // namespace sg::chess::core
