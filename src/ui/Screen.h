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
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/System/Time.hpp>
#include <SFML/Window/Event.hpp>
#include <optional>
#include <string_view>
#include "ui/ScreenId.h"

namespace sg::chess::ui
{
    //-------------------------------------------------
    // Screen
    //-------------------------------------------------

    /**
     * @brief Base class of all pages of the application.
     *
     * Only one screen is active at a time. Every frame the active screen receives, in this order:
     * HandleEvent() for each pending event, Update(), Draw() and DrawGui().
     *
     * All functions except Title() have an empty default implementation, so a screen
     * overrides only what it needs.
     */
    class Screen
    {
    public:
        //-------------------------------------------------
        // Ctors. / Dtor.
        //-------------------------------------------------

        Screen() = default;

        Screen(const Screen& t_other) = delete;
        Screen(Screen&& t_other) noexcept = delete;
        Screen& operator=(const Screen& t_other) = delete;
        Screen& operator=(Screen&& t_other) noexcept = delete;

        /**
         * @brief Virtual, because screens are deleted through a pointer to this base class.
         */
        virtual ~Screen() noexcept = default;

        //-------------------------------------------------
        // Identity
        //-------------------------------------------------

        /**
         * @brief Returns the name of the screen, shown in the navigation bar.
         *
         * @return The title.
         */
        [[nodiscard]] virtual std::string_view Title() const noexcept = 0;

        //-------------------------------------------------
        // Lifecycle
        //-------------------------------------------------

        /**
         * @brief Tells whether the page belongs to another page in the menu.
         *
         * A page of this kind has no entry in the navigation bar. While it is shown, the entry of the page that it
         * belongs to is marked. Example: the analysis of a game belongs to "My Games".
         *
         * @return The id of the page in the menu, or std::nullopt for a page that has its own entry.
         */
        [[nodiscard]] virtual std::optional<ScreenId> MenuParent() const noexcept
        {
            return std::nullopt;
        }

        /**
         * @brief Called when the screen becomes the active one.
         */
        virtual void OnEnter() {}

        /**
         * @brief Called when another screen takes over.
         */
        virtual void OnExit() {}

        /**
         * @brief Says what the page holds that would be lost if the program ended now.
         *
         * @return A line for the question before the program ends, or std::nullopt.
         */
        [[nodiscard]] virtual std::optional<std::string> UnsavedWork() { return std::nullopt; }

        /**
         * @brief Saves what UnsavedWork() has named.
         *
         * @return What went wrong, or std::nullopt.
         */
        [[nodiscard]] virtual std::optional<std::string> SaveUnsavedWork() { return std::nullopt; }

        //-------------------------------------------------
        // Frame steps
        //-------------------------------------------------

        /**
         * @brief Handles one input event.
         *
         * Events that Dear ImGui wants for itself (e.g. a click on a button) are not passed on.
         *
         * @param t_event The event.
         */
        virtual void HandleEvent(const sf::Event& t_event) { static_cast<void>(t_event); }

        /**
         * @brief Advances the state of the screen by one frame.
         *
         * @param t_dt The time since the previous frame.
         */
        virtual void Update(sf::Time t_dt) { static_cast<void>(t_dt); }

        /**
         * @brief Draws with SFML (board, pieces, ...). Runs before DrawGui(), so the GUI appears on top.
         *
         * @param t_target The surface to draw on.
         */
        virtual void Draw(sf::RenderTarget& t_target) { static_cast<void>(t_target); }

        /**
         * @brief Builds the Dear ImGui widgets of the screen (panels, lists, buttons, ...).
         */
        virtual void DrawGui() {}
    };
}
