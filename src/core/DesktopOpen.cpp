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

#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#include <system_error>
#include <thread>
#include <unistd.h>
#include "core/DesktopOpen.h"

std::optional<std::string> sg::chess::core::open_folder(const std::filesystem::path& t_folder)
{
    std::error_code error;
    std::filesystem::create_directories(t_folder, error);

    if (error)
    {
        return error.message();
    }

    std::string program{ "xdg-open" };
    std::string folder{ t_folder.string() };
    char* const arguments[]{ program.data(), folder.data(), nullptr };

    pid_t child{ 0 };

    // No shell: the name of the folder is passed on as it is.
    if (const int result{ ::posix_spawnp(&child, program.c_str(), nullptr, nullptr, arguments, ::environ) };
        result != 0)
    {
        return program + ": " + std::strerror(result);
    }

    // The child is collected when it ends, which can take as long as the file manager is open.
    std::thread([child]() { ::waitpid(child, nullptr, 0); }).detach();

    return std::nullopt;
}
