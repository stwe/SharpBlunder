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

#include <string>
#include <vector>

namespace sg::chess::ui
{
    //-------------------------------------------------
    // AppDialogs
    //-------------------------------------------------

    /**
     * @brief The windows that belong to the program as a whole: the question before it ends, "About" and a message.
     */
    class AppDialogs
    {
    public:
        //-------------------------------------------------
        // Types
        //-------------------------------------------------

        /**
         * @brief What the user has answered to the question before the program ends.
         */
        enum class Answer
        {
            NONE, ///< Nothing yet, or "Cancel"
            QUIT, ///< End without saving (or there is nothing to save)
            SAVE_AND_QUIT ///< Save what is not saved, then end
        };

        //-------------------------------------------------
        // Open
        //-------------------------------------------------

        /**
         * @brief Asks whether the program may end.
         *
         * @param t_unsaved What would be lost, one line each. Empty: nothing.
         * @param t_running What is stopped by ending, one line each.
         * @param t_error Why saving did not work the last time. Empty: no error.
         */
        void AskQuit(std::vector<std::string> t_unsaved, std::vector<std::string> t_running,
                     std::string t_error = {});

        /**
         * @brief Shows what the program is and what it uses.
         */
        void ShowAbout() noexcept { m_openAbout = true; }

        /**
         * @brief Shows a message.
         *
         * @param t_message The translated message.
         */
        void ShowError(std::string t_message);

        //-------------------------------------------------
        // Drawing
        //-------------------------------------------------

        /**
         * @brief Builds the windows that are open. Call it once per frame.
         *
         * @param t_engineName The name of the running engine.
         *
         * @return The answer to the question before the program ends.
         */
        [[nodiscard]] Answer Draw(const std::string& t_engineName);

    private:
        //-------------------------------------------------
        // Helper
        //-------------------------------------------------

        /**
         * @brief Builds the question before the program ends.
         *
         * @return The answer.
         */
        [[nodiscard]] Answer DrawQuit();

        /**
         * @brief Builds the "About" window.
         *
         * @param t_engineName The name of the running engine.
         */
        static void DrawAbout(const std::string& t_engineName);

        /**
         * @brief Builds the message window.
         */
        void DrawError() const;

        //-------------------------------------------------
        // Member
        //-------------------------------------------------

        std::vector<std::string> m_unsaved; ///< What would be lost
        std::vector<std::string> m_running; ///< What is stopped
        std::string m_quitError; ///< Why saving did not work
        std::string m_error; ///< The message
        bool m_openQuit{ false }; ///< The question is to be opened
        bool m_openAbout{ false }; ///< "About" is to be opened
        bool m_openError{ false }; ///< The message is to be opened
    };
}
