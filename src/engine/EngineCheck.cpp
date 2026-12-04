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

#include <chrono>
#include <exception>
#include <utility>
#include "engine/Engine.h"
#include "engine/EngineCheck.h"

//-------------------------------------------------
// EngineCheck
//-------------------------------------------------

sg::chess::engine::EngineCheck sg::chess::engine::check_engine(const std::string& t_path,
                                                               const bool t_defaultPlaces) noexcept
{
    try
    {
        const Engine engine{ t_path, t_defaultPlaces };

        return EngineCheck{ true, engine.Name() };
    }
    catch (const std::exception&)
    {
        return EngineCheck{};
    }
}

//-------------------------------------------------
// EngineCheckTask
//-------------------------------------------------

bool sg::chess::engine::EngineCheckTask::Start(const std::string& t_path, const bool t_defaultPlaces)
{
    if (IsBusy())
    {
        return false;
    }

    m_future = std::async(std::launch::async,
                          [t_path, t_defaultPlaces]() { return check_engine(t_path, t_defaultPlaces); });

    return true;
}

bool sg::chess::engine::EngineCheckTask::IsBusy() const noexcept
{
    return m_future.valid();
}

std::optional<sg::chess::engine::EngineCheck> sg::chess::engine::EngineCheckTask::Take()
{
    if (!m_future.valid() || m_future.wait_for(std::chrono::seconds{ 0 }) != std::future_status::ready)
    {
        return std::nullopt;
    }

    return m_future.get();
}
