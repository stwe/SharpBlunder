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
#include <iterator>
#include <string>
#include "Check.h"
#include "core/ReviewLog.h"

namespace
{
    constexpr const char* START{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq" };

    // A new empty folder for the files of a test.
    std::filesystem::path MakeFolder(const std::string& t_name)
    {
        const std::filesystem::path folder{ std::filesystem::temp_directory_path() / ("sharpblunder-review-"
                                                                                      + t_name) };

        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);

        return folder;
    }

    void WriteFile(const std::filesystem::path& t_path, const std::string& t_text)
    {
        std::ofstream{ t_path, std::ios::binary } << t_text;
    }

    std::string ReadFile(const std::filesystem::path& t_path)
    {
        std::ifstream file{ t_path, std::ios::binary };

        return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
    }

    sg::chess::core::ReviewEvent MakeEvent(const std::int64_t t_time, const std::string& t_device,
                                           const bool t_correct = true)
    {
        return { t_time, "r1", START, "e2e4", t_correct, t_device };
    }

    std::string Line(const std::string& t_time, const std::string& t_repertoire, const std::string& t_position,
                     const std::string& t_move, const std::string& t_correct, const std::string& t_device = "\"d1\"")
    {
        return "{\"time\":" + t_time + ",\"repertoire\":" + t_repertoire + ",\"position\":" + t_position
               + ",\"move\":" + t_move + ",\"correct\":" + t_correct + ",\"device\":" + t_device + "}";
    }

    void TestLine()
    {
        const std::string expected{ std::string{ "{\"time\":1700000000,\"repertoire\":\"r1\",\"position\":\"" }
                                    + START + "\",\"move\":\"e2e4\",\"correct\":true,\"device\":\"phone\"}" };

        CHECK(sg::chess::core::review_event_to_line(MakeEvent(1700000000, "phone")) == expected);

        const auto event{ sg::chess::core::review_event_from_line(expected) };
        CHECK(event.has_value());
        if (event)
        {
            CHECK(event->time == 1700000000);
            CHECK(event->repertoireId == "r1");
            CHECK(event->positionKey == START);
            CHECK(event->uci == "e2e4");
            CHECK(event->correct);
            CHECK(event->device == "phone");
        }

        // A line break at the end does not matter. A wrong answer is read as well.
        const auto wrong{ sg::chess::core::review_event_from_line(
            sg::chess::core::review_event_to_line(MakeEvent(5, "phone", false)) + "\n") };
        CHECK(wrong.has_value() && !wrong->correct && wrong->time == 5);
    }

    void TestWrongLines()
    {
        const auto ok = [](const std::string& t_line)
        { return sg::chess::core::review_event_from_line(t_line).has_value(); };
        const std::string key{ std::string{ "\"" } + START + "\"" };

        CHECK(ok(Line("5", "\"r1\"", key, "\"e2e4\"", "true")));

        CHECK(!ok(""));
        CHECK(!ok("not json"));
        CHECK(!ok("[]"));
        CHECK(!ok("{}"));
        CHECK(!ok("{\"time\":5"));
        CHECK(!ok(Line("-5", "\"r1\"", key, "\"e2e4\"", "true")));
        CHECK(!ok(Line("\"5\"", "\"r1\"", key, "\"e2e4\"", "true")));
        CHECK(!ok(Line("5.5", "\"r1\"", key, "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "7", key, "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "\"../r1\"", key, "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "\"\"", key, "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "\"r1\"", "\"garbage\"", "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "\"r1\"", "\"\"", "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "\"r1\"", "\"" + std::string(200, 'a') + " w KQkq\"", "\"e2e4\"", "true")));
        CHECK(!ok(Line("5", "\"r1\"", key, "\"e2e9\"", "true")));
        CHECK(!ok(Line("5", "\"r1\"", key, "\"E2E4\"", "true")));
        CHECK(!ok(Line("5", "\"r1\"", key, "5", "true")));
        CHECK(!ok(Line("5", "\"r1\"", key, "\"e2e4\"", "1")));
        CHECK(!ok(Line("5", "\"r1\"", key, "\"e2e4\"", "\"true\"")));
        CHECK(!ok(Line("5", "\"r1\"", key, "\"e2e4\"", "true", "\"a/b\"")));
        CHECK(!ok(Line("5", "\"r1\"", key, "\"e2e4\"", "true", "5")));

        // Without a device in the line the name of the file is used. If that is no id either, the line is lost.
        const std::string noDevice{ "{\"time\":5,\"repertoire\":\"r1\",\"position\":" + key
                                    + ",\"move\":\"e2e4\",\"correct\":true}" };
        CHECK(!sg::chess::core::review_event_from_line(noDevice).has_value());
        CHECK(sg::chess::core::review_event_from_line(noDevice, "tablet").has_value());
        CHECK(sg::chess::core::review_event_from_line(noDevice, "tablet")->device == "tablet");
        CHECK(!sg::chess::core::review_event_from_line(noDevice, "bad name").has_value());
    }

    void TestAppend()
    {
        const std::filesystem::path folder{ MakeFolder("append") / "reviews" };

        CHECK(sg::chess::core::review_file(folder, "phone") == folder / "phone.jsonl");

        // The folder is made.
        CHECK(!sg::chess::core::append_review_event(folder, MakeEvent(10, "phone")).has_value());
        CHECK(!sg::chess::core::append_review_event(folder, MakeEvent(20, "phone", false)).has_value());
        CHECK(!sg::chess::core::append_review_event(folder, MakeEvent(15, "laptop")).has_value());

        CHECK(ReadFile(folder / "phone.jsonl")
              == sg::chess::core::review_event_to_line(MakeEvent(10, "phone")) + "\n"
                     + sg::chess::core::review_event_to_line(MakeEvent(20, "phone", false)) + "\n");
        CHECK(ReadFile(folder / "laptop.jsonl")
              == sg::chess::core::review_event_to_line(MakeEvent(15, "laptop")) + "\n");

        // Ids that cannot be used: nothing is written, and nothing leaves the folder.
        CHECK(sg::chess::core::append_review_event(folder, MakeEvent(1, "../evil")).has_value());
        CHECK(sg::chess::core::append_review_event(folder, MakeEvent(1, "")).has_value());
        sg::chess::core::ReviewEvent badRepertoire{ MakeEvent(1, "phone") };
        badRepertoire.repertoireId = "a/b";
        CHECK(sg::chess::core::append_review_event(folder, badRepertoire).has_value());
        CHECK(!std::filesystem::exists(folder.parent_path() / "evil.jsonl"));
        CHECK(!std::filesystem::exists(folder / ".." / "evil.jsonl"));

        // A folder that cannot be written: an error, not a crash.
        const std::filesystem::path blocked{ MakeFolder("append-blocked") / "file" };
        WriteFile(blocked, "x");
        CHECK(sg::chess::core::append_review_event(blocked / "sub", MakeEvent(1, "phone")).has_value());
    }

    void TestBrokenLastLine()
    {
        const std::filesystem::path folder{ MakeFolder("broken") };

        // The program was ended in the middle of a line.
        WriteFile(folder / "phone.jsonl",
                  sg::chess::core::review_event_to_line(MakeEvent(1, "phone")) + "\n{\"time\":2,\"rep");

        CHECK(!sg::chess::core::append_review_event(folder, MakeEvent(3, "phone")).has_value());

        const sg::chess::core::ReviewHistory history{ sg::chess::core::read_review_history(folder) };
        CHECK(history.events.size() == 2);
        CHECK(history.skippedLines == 1);
        CHECK(history.events.size() == 2 && history.events[0].time == 1 && history.events[1].time == 3);

        // A file that ends with a line break gets no extra one.
        CHECK(!sg::chess::core::append_review_event(folder, MakeEvent(4, "phone")).has_value());
        CHECK(ReadFile(folder / "phone.jsonl").find("\n\n") == std::string::npos);
    }

    void TestHistory()
    {
        const std::filesystem::path folder{ MakeFolder("history") };

        // Missing folder: nothing.
        CHECK(sg::chess::core::read_review_history(folder / "nothing").events.empty());
        CHECK(sg::chess::core::read_review_history(folder / "nothing").files == 0);

        // Two devices, times mixed up. The files are read in the order of their names (a before b).
        WriteFile(folder / "b.jsonl", sg::chess::core::review_event_to_line(MakeEvent(30, "b")) + "\n"
                                          + sg::chess::core::review_event_to_line(MakeEvent(10, "b")) + "\n"
                                          + sg::chess::core::review_event_to_line(MakeEvent(20, "b", false)) + "\n");
        WriteFile(folder / "a.jsonl", "\r\n" + sg::chess::core::review_event_to_line(MakeEvent(20, "a")) + "\r\n\r\n"
                                          + "garbage\r\n" + sg::chess::core::review_event_to_line(MakeEvent(5, "a")));

        // Not protocols: another ending, a folder, a link.
        WriteFile(folder / "c.txt", sg::chess::core::review_event_to_line(MakeEvent(1, "c")) + "\n");
        std::filesystem::create_directories(folder / "d.jsonl");
        std::filesystem::create_symlink(folder / "a.jsonl", folder / "e.jsonl");

        const sg::chess::core::ReviewHistory history{ sg::chess::core::read_review_history(folder) };
        CHECK(history.files == 2);
        CHECK(history.skippedLines == 1);
        CHECK(history.events.size() == 5);

        if (history.events.size() == 5)
        {
            // Sorted by time. The two events at 20 stay in the order of the files: a first.
            CHECK(history.events[0].time == 5 && history.events[0].device == "a");
            CHECK(history.events[1].time == 10 && history.events[1].device == "b");
            CHECK(history.events[2].time == 20 && history.events[2].device == "a");
            CHECK(history.events[3].time == 20 && history.events[3].device == "b" && !history.events[3].correct);
            CHECK(history.events[4].time == 30 && history.events[4].device == "b");
        }
    }

    void TestEqualTimes()
    {
        const std::filesystem::path folder{ MakeFolder("equal") };

        // Many answers in the same second: they stay in the order of the files and of the lines.
        std::string a;
        std::string b;
        for (int i{ 0 }; i < 100; ++i)
        {
            sg::chess::core::ReviewEvent event{ MakeEvent(5, "a") };
            event.repertoireId = "ra" + std::to_string(i);
            a += sg::chess::core::review_event_to_line(event) + "\n";

            event.device = "b";
            event.repertoireId = "rb" + std::to_string(i);
            b += sg::chess::core::review_event_to_line(event) + "\n";
        }

        WriteFile(folder / "b.jsonl", b);
        WriteFile(folder / "a.jsonl", a);

        const sg::chess::core::ReviewHistory history{ sg::chess::core::read_review_history(folder) };
        CHECK(history.events.size() == 200);

        bool inOrder{ history.events.size() == 200 };
        for (std::size_t i{ 0 }; inOrder && i < 200; ++i)
        {
            const std::string expected{ (i < 100 ? "ra" : "rb") + std::to_string(i % 100) };
            inOrder = history.events[i].repertoireId == expected;
        }

        CHECK(inOrder);
    }
} // namespace

int main()
{
    TestLine();
    TestWrongLines();
    TestAppend();
    TestBrokenLastLine();
    TestHistory();
    TestEqualTimes();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
