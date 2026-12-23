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

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "Check.h"
#include "core/FileBrowser.h"

namespace
{
    // A file with this many bytes in it. Folders on the way are made.
    void Write(const std::filesystem::path& t_path, const std::size_t t_bytes)
    {
        std::filesystem::create_directories(t_path.parent_path());
        std::ofstream file{ t_path, std::ios::binary };
        file << std::string(t_bytes, 'x');
    }

    // A fresh folder in the temporary folder of the system.
    std::filesystem::path MakeFolder(const std::string& t_name)
    {
        const std::filesystem::path folder{ std::filesystem::temp_directory_path() / ("sharpblunder-test-" + t_name) };
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);

        return folder;
    }

    // The names of the entries, a folder with a slash at the end.
    std::vector<std::string> Names(const sg::chess::core::FolderListing& t_listing)
    {
        std::vector<std::string> names;

        for (const sg::chess::core::FolderEntry& entry : t_listing.entries)
        {
            names.push_back(entry.isFolder ? entry.name + "/" : entry.name);
        }

        return names;
    }

    void TestListing()
    {
        const std::filesystem::path folder{ MakeFolder("browser-list") };

        Write(folder / "b.pgn", 7);
        Write(folder / "A.pgn", 1);
        Write(folder / "c.PGN", 30);
        Write(folder / "Zeta.Pgn", 2);
        Write(folder / "notes.txt", 5);
        Write(folder / "pgn", 5); // a name that is only the ending, without a dot
        Write(folder / ".hidden.pgn", 5);
        Write(folder / "a.pgn", 3); // the same name as A.pgn in another case
        Write(folder / "study.pgn.bak", 5);
        Write(folder / "sub/inner.pgn", 5);
        std::filesystem::create_directories(folder / "Zed");
        std::filesystem::create_directories(folder / "alpha");
        std::filesystem::create_directories(folder / ".hiddenfolder");

        const sg::chess::core::FolderListing listing{ sg::chess::core::list_folder(folder, { ".pgn" }) };
        CHECK(listing.problem.empty());
        CHECK(listing.folder == folder);

        // Folders first, without regard to case; then the files. The same name in two cases: by the bytes ("A" < "a").
        const std::vector<std::string> expected{ "alpha/", "sub/", "Zed/", "A.pgn", "a.pgn", "b.pgn", "c.PGN",
                                                 "Zeta.Pgn" };
        CHECK(Names(listing) == expected);

        // The size of a file, and 0 for a folder.
        for (const sg::chess::core::FolderEntry& entry : listing.entries)
        {
            if (entry.name == "c.PGN")
            {
                CHECK(entry.size == 30);
            }

            if (entry.name == "b.pgn")
            {
                CHECK(entry.size == 7);
            }

            if (entry.isFolder)
            {
                CHECK(entry.size == 0);
            }
        }

        // No ending asked for: every file, still without the hidden ones.
        const std::vector<std::string> all{ "alpha/", "sub/", "Zed/", "A.pgn", "a.pgn", "b.pgn", "c.PGN",
                                            "notes.txt", "pgn", "study.pgn.bak", "Zeta.Pgn" };
        CHECK(Names(sg::chess::core::list_folder(folder, {})) == all);

        // Two endings.
        CHECK(Names(sg::chess::core::list_folder(folder, { ".txt", ".bak" }))
              == (std::vector<std::string>{ "alpha/", "sub/", "Zed/", "notes.txt", "study.pgn.bak" }));
    }

    void TestLinks()
    {
        const std::filesystem::path folder{ MakeFolder("browser-links") };

        Write(folder / "real.pgn", 4);
        std::filesystem::create_directories(folder / "realdir");

        std::error_code error;
        std::filesystem::create_symlink(folder / "real.pgn", folder / "link.pgn", error);
        std::filesystem::create_directory_symlink(folder / "realdir", folder / "linkdir", error);
        std::filesystem::create_symlink(folder / "gone.pgn", folder / "broken.pgn", error);

        if (error)
        {
            std::cout << "No links here: the link test is skipped\n";

            return;
        }

        // A link is followed, a broken link is not listed.
        CHECK(Names(sg::chess::core::list_folder(folder, { ".pgn" }))
              == (std::vector<std::string>{ "linkdir/", "realdir/", "link.pgn", "real.pgn" }));

        for (const sg::chess::core::FolderEntry& entry : sg::chess::core::list_folder(folder, { ".pgn" }).entries)
        {
            if (entry.name == "link.pgn")
            {
                CHECK(entry.size == 4);
            }
        }
    }

    void TestProblems()
    {
        const std::filesystem::path folder{ MakeFolder("browser-problems") };
        Write(folder / "file.pgn", 1);

        // A folder that is not there, and a file instead of a folder: no entries, and a reason.
        const sg::chess::core::FolderListing missing{ sg::chess::core::list_folder(folder / "nope", { ".pgn" }) };
        CHECK(!missing.problem.empty() && missing.entries.empty());
        CHECK(missing.folder == folder / "nope");

        const sg::chess::core::FolderListing file{ sg::chess::core::list_folder(folder / "file.pgn", { ".pgn" }) };
        CHECK(!file.problem.empty() && file.entries.empty());

        // An empty folder is no problem.
        std::filesystem::create_directories(folder / "empty");
        const sg::chess::core::FolderListing empty{ sg::chess::core::list_folder(folder / "empty", { ".pgn" }) };
        CHECK(empty.problem.empty() && empty.entries.empty());
    }

    void TestParent()
    {
        CHECK(sg::chess::core::parent_folder("/a/b") == "/a");
        CHECK(sg::chess::core::parent_folder("/a/b/") == "/a");
        CHECK(sg::chess::core::parent_folder("/a/b/c/") == "/a/b");
        CHECK(sg::chess::core::parent_folder("/a") == "/");
        CHECK(sg::chess::core::parent_folder("/a/") == "/");
        CHECK(sg::chess::core::parent_folder("/") == "/");
        CHECK(sg::chess::core::parent_folder("/a/./b/../c") == "/a");
        CHECK(sg::chess::core::parent_folder("a/b") == "a");
        CHECK(sg::chess::core::parent_folder("a") == "a");
        CHECK(sg::chess::core::parent_folder("").empty());
    }

    void TestStartFolder()
    {
        const std::filesystem::path root{ MakeFolder("browser-start") };
        const std::filesystem::path home{ root / "home" };
        const std::filesystem::path last{ root / "last" };
        std::filesystem::create_directories(home);
        std::filesystem::create_directories(last);
        Write(root / "file.txt", 1);

        // The last folder wins, if it is a folder. Else the home folder. Else the root.
        CHECK(sg::chess::core::start_folder(last.string(), home) == last);
        CHECK(sg::chess::core::start_folder("", home) == home);
        CHECK(sg::chess::core::start_folder((root / "gone").string(), home) == home);
        CHECK(sg::chess::core::start_folder((root / "file.txt").string(), home) == home);
        CHECK(sg::chess::core::start_folder("", root / "gone") == "/");
        CHECK(sg::chess::core::start_folder("", "") == "/");
        CHECK(sg::chess::core::start_folder((root / "gone").string(), root / "file.txt") == "/");
    }

    void TestHomeSubfolder()
    {
        const std::filesystem::path home{ MakeFolder("browser-home") };
        std::filesystem::create_directories(home / "Downloads");
        Write(home / "Documents", 1); // a file with the name of a shortcut

        CHECK(sg::chess::core::home_subfolder(home, "Downloads") == home / "Downloads");
        CHECK(!sg::chess::core::home_subfolder(home, "Documents").has_value());
        CHECK(!sg::chess::core::home_subfolder(home, "Desktop").has_value());
        CHECK(!sg::chess::core::home_folder().empty());
    }
} // namespace

int main()
{
    TestListing();
    TestLinks();
    TestProblems();
    TestParent();
    TestStartFolder();
    TestHomeSubfolder();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";

        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
