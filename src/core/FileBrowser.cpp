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

#include <algorithm>
#include <cstdlib>
#include <system_error>
#include "core/FileBrowser.h"

namespace
{
    // A text in lower case. Only the letters A to Z change, so that the bytes of a UTF-8 text stay as they are.
    std::string Lower(std::string t_text)
    {
        for (char& c : t_text)
        {
            if (c >= 'A' && c <= 'Z')
            {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }

        return t_text;
    }

    // True if the name ends with one of the endings (case does not matter), or if there is no ending to match.
    bool HasEnding(const std::string& t_name, const std::vector<std::string>& t_endings)
    {
        if (t_endings.empty())
        {
            return true;
        }

        const std::string name{ Lower(t_name) };

        return std::ranges::any_of(t_endings,
                                   [&name](const std::string& t_ending)
                                   {
                                       return name.size() > t_ending.size()
                                              && name.compare(name.size() - t_ending.size(), t_ending.size(),
                                                              t_ending)
                                                     == 0;
                                   });
    }

    // The order in the dialog: folders first, then by name without regard to case; the same name in another case by
    // its bytes, so that the order is always the same.
    bool Before(const sg::chess::core::FolderEntry& t_a, const sg::chess::core::FolderEntry& t_b)
    {
        if (t_a.isFolder != t_b.isFolder)
        {
            return t_a.isFolder;
        }

        const std::string a{ Lower(t_a.name) };
        const std::string b{ Lower(t_b.name) };

        return a != b ? a < b : t_a.name < t_b.name;
    }
} // namespace

//-------------------------------------------------
// Reading a folder
//-------------------------------------------------

sg::chess::core::FolderListing sg::chess::core::list_folder(const std::filesystem::path& t_folder,
                                                            const std::vector<std::string>& t_endings)
{
    FolderListing listing;
    listing.folder = t_folder;

    std::error_code error;

    if (!std::filesystem::is_directory(t_folder, error))
    {
        listing.problem = "The folder does not exist";

        return listing;
    }

    std::filesystem::directory_iterator iterator{ t_folder, std::filesystem::directory_options::skip_permission_denied,
                                                  error };

    if (error)
    {
        listing.problem = "The folder cannot be read: " + error.message();

        return listing;
    }

    for (const std::filesystem::directory_entry& entry : iterator)
    {
        const std::string name{ entry.path().filename().string() };

        if (name.empty() || name.front() == '.')
        {
            continue;
        }

        std::error_code entryError;

        if (entry.is_directory(entryError))
        {
            listing.entries.push_back({ name, true, 0 });
        }
        else if (!entryError && entry.is_regular_file(entryError) && HasEnding(name, t_endings))
        {
            const std::uintmax_t size{ entry.file_size(entryError) };

            listing.entries.push_back({ name, false, entryError ? 0 : size });
        }
    }

    std::ranges::sort(listing.entries, Before);

    return listing;
}

//-------------------------------------------------
// Places
//-------------------------------------------------

std::filesystem::path sg::chess::core::parent_folder(const std::filesystem::path& t_folder)
{
    // "/a/b/" has an empty name at the end: it is the same folder as "/a/b".
    std::filesystem::path folder{ t_folder.lexically_normal() };

    if (!folder.has_filename() && folder.has_parent_path() && folder != folder.root_path())
    {
        folder = folder.parent_path();
    }

    const std::filesystem::path parent{ folder.parent_path() };

    return parent.empty() ? folder : parent;
}

std::filesystem::path sg::chess::core::start_folder(const std::string& t_lastFolder,
                                                    const std::filesystem::path& t_home)
{
    std::error_code error;

    if (!t_lastFolder.empty() && std::filesystem::is_directory(t_lastFolder, error))
    {
        return t_lastFolder;
    }

    if (!t_home.empty() && std::filesystem::is_directory(t_home, error))
    {
        return t_home;
    }

    return "/";
}

std::filesystem::path sg::chess::core::home_folder()
{
    const char* home{ std::getenv("HOME") };

    return home != nullptr && *home != '\0' ? std::filesystem::path{ home } : std::filesystem::path{ "/" };
}

std::optional<std::filesystem::path> sg::chess::core::home_subfolder(const std::filesystem::path& t_home,
                                                                     const std::string& t_name)
{
    std::error_code error;
    const std::filesystem::path folder{ t_home / t_name };

    if (std::filesystem::is_directory(folder, error))
    {
        return folder;
    }

    return std::nullopt;
}
