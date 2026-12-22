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

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>
#include "Check.h"
#include "core/Repertoire.h"
#include "core/RepertoireStore.h"

namespace
{
    // Position keys, written out by hand.
    constexpr const char* START{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_E4{ "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_D4{ "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_E4_E5{ "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq" };

    // A new empty folder for the files of a test.
    std::filesystem::path MakeFolder(const std::string& t_name)
    {
        const std::filesystem::path folder{ std::filesystem::temp_directory_path() / ("sharpblunder-repstore-"
                                                                                      + t_name) };

        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);

        return folder;
    }

    void WriteFile(const std::filesystem::path& t_path, const std::string& t_text)
    {
        std::filesystem::create_directories(t_path.parent_path());
        std::ofstream{ t_path, std::ios::binary } << t_text;
    }

    std::string ReadFile(const std::filesystem::path& t_path)
    {
        std::ifstream file{ t_path, std::ios::binary };

        return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
    }

    sg::chess::core::RepertoireMove MakeMove(const std::string& t_id, const std::string& t_from,
                                             const std::string& t_to, const std::string& t_uci,
                                             const std::string& t_san, const std::int64_t t_updatedAt)
    {
        sg::chess::core::RepertoireMove move;
        move.id = t_id;
        move.from = t_from;
        move.to = t_to;
        move.uci = t_uci;
        move.san = t_san;
        move.updatedAt = t_updatedAt;

        return move;
    }

    sg::chess::core::Repertoire MakeRepertoire(const std::string& t_id, const std::int64_t t_updatedAt = 7)
    {
        std::vector<sg::chess::core::RepertoireMove> moves;
        moves.push_back(MakeMove("m1", START, AFTER_E4, "e2e4", "e4", 7));
        moves.back().chapters = { 0, 1 };
        moves.push_back(MakeMove("m2", AFTER_E4, AFTER_E4_E5, "e7e5", "e5", 6));
        moves.back().deleted = true;

        return sg::chess::core::Repertoire::Restore(t_id, "Test", sg::chess::core::Color::WHITE,
                                                    sg::chess::core::RepertoireSource::MANUAL, 5, t_updatedAt, "",
                                                    { "A", "B \"quoted\"" }, std::move(moves));
    }

    // A text of a repertoire file with one entry that is put in: it can be a move or a changed value.
    std::string Document(const std::string& t_head, const std::string& t_moves)
    {
        return "{\"version\":2,\"id\":\"r1\",\"color\":\"white\"" + t_head + ",\"moves\":[" + t_moves + "]}";
    }

    std::string ValidMove(const std::string& t_id = "m1")
    {
        return "{\"id\":\"" + t_id + "\",\"from\":\"" + START + "\",\"to\":\"" + AFTER_E4
               + "\",\"uci\":\"e2e4\",\"san\":\"e4\"}";
    }

    void TestFolders()
    {
        const std::filesystem::path data{ "/x/SharpBlunder" };

        CHECK(sg::chess::core::repertoire_folder(data) == "/x/SharpBlunder/repertoire");
        CHECK(sg::chess::core::repertoire_files_folder("/r") == "/r/repertoires");
        CHECK(sg::chess::core::review_files_folder("/r") == "/r/reviews");
        CHECK(sg::chess::core::repertoire_file("/r", "abc") == "/r/repertoires/abc.json");
    }

    void TestExactText()
    {
        std::vector<sg::chess::core::RepertoireMove> moves;
        moves.push_back(MakeMove("m1", START, AFTER_E4, "e2e4", "e4", 7));
        moves.back().chapters = { 1 };

        const sg::chess::core::Repertoire repertoire{ sg::chess::core::Repertoire::Restore(
            "abc", "Test \"q\"", sg::chess::core::Color::BLACK, sg::chess::core::RepertoireSource::STUDY, 5, 7, "",
            { "A", "B" }, std::move(moves)) };

        const std::string expected{
            std::string{ "{\n"
                         "  \"version\": 2,\n"
                         "  \"id\": \"abc\",\n"
                         "  \"name\": \"Test \\\"q\\\"\",\n"
                         "  \"color\": \"black\",\n"
                         "  \"source\": \"study\",\n"
                         "  \"createdAt\": 5,\n"
                         "  \"updatedAt\": 7,\n"
                         "  \"chapters\": [\n"
                         "    \"A\",\n"
                         "    \"B\"\n"
                         "  ],\n"
                         "  \"moves\": [\n"
                         "    {\"id\":\"m1\",\"from\":\"" }
            + START + "\",\"to\":\"" + AFTER_E4
            + "\",\"uci\":\"e2e4\",\"san\":\"e4\",\"chapters\":[1],\"updatedAt\":7,\"deleted\":false}\n"
              "  ]\n"
              "}\n"
        };

        CHECK(sg::chess::core::repertoire_to_json(repertoire) == expected);

        // No moves: an empty list.
        const sg::chess::core::Repertoire empty{ "e1", "", sg::chess::core::Color::WHITE,
                                                 sg::chess::core::RepertoireSource::MANUAL, 1 };
        CHECK(sg::chess::core::repertoire_to_json(empty).find("  \"moves\": []\n}\n") != std::string::npos);
    }

    void TestRoundTrip()
    {
        const sg::chess::core::Repertoire original{ MakeRepertoire("r1") };
        const std::string text{ sg::chess::core::repertoire_to_json(original) };

        const sg::chess::core::ParsedRepertoire parsed{ sg::chess::core::repertoire_from_json(text) };
        CHECK(parsed.problem.empty());
        CHECK(parsed.skippedMoves == 0);
        CHECK(parsed.repertoire.has_value());

        if (!parsed.repertoire)
        {
            return;
        }

        const sg::chess::core::Repertoire& loaded{ *parsed.repertoire };
        CHECK(loaded.Id() == "r1");
        CHECK(loaded.Name() == "Test");
        CHECK(loaded.GetColor() == sg::chess::core::Color::WHITE);
        CHECK(loaded.Source() == sg::chess::core::RepertoireSource::MANUAL);
        CHECK(loaded.CreatedAt() == 5);
        CHECK(loaded.UpdatedAt() == 7);
        CHECK(loaded.Moves().size() == 2);
        CHECK(loaded.Chapters() == (std::vector<std::string>{ "A", "B \"quoted\"" }));
        CHECK(loaded.Moves()[0].chapters == (std::vector<std::size_t>{ 0, 1 }));
        CHECK(loaded.ChapterNames(loaded.Moves()[0]) == (std::vector<std::string>{ "A", "B \"quoted\"" }));
        CHECK(!loaded.Moves()[0].deleted);
        CHECK(loaded.Moves()[1].deleted);
        CHECK(loaded.Moves()[1].uci == "e7e5");
        CHECK(loaded.Moves()[1].updatedAt == 6);

        // Writing it again gives the same text.
        CHECK(sg::chess::core::repertoire_to_json(loaded) == text);
    }

    void TestUnknownEntries()
    {
        const std::string text{ "{\"version\":2,\"id\":\"r1\",\"color\":\"white\",\"future\":{\"a\":[1,2]},"
                                "\"moves\":[{\"id\":\"m1\",\"from\":\"" + std::string{ START } + "\",\"to\":\""
                                + AFTER_E4 + "\",\"uci\":\"e2e4\",\"san\":\"e4\",\"note\":\"hi\"}]}" };

        const sg::chess::core::ParsedRepertoire parsed{ sg::chess::core::repertoire_from_json(text) };
        CHECK(parsed.repertoire.has_value());

        if (!parsed.repertoire)
        {
            return;
        }

        CHECK(parsed.repertoire->Extra() == "{\"future\":{\"a\":[1,2]}}");
        CHECK(parsed.repertoire->Moves()[0].extra == "{\"note\":\"hi\"}");

        const std::string written{ sg::chess::core::repertoire_to_json(*parsed.repertoire) };
        CHECK(written.find("  \"future\": {\"a\":[1,2]},\n") != std::string::npos);
        CHECK(written.find("\"deleted\":false,\"note\":\"hi\"}") != std::string::npos);

        // What was kept is read again.
        const sg::chess::core::ParsedRepertoire again{ sg::chess::core::repertoire_from_json(written) };
        CHECK(again.repertoire.has_value() && again.repertoire->Extra() == parsed.repertoire->Extra());
        CHECK(again.repertoire.has_value() && sg::chess::core::repertoire_to_json(*again.repertoire) == written);

        // A "known" name in the unknown part cannot replace a value: it is not written.
        const sg::chess::core::Repertoire changed{ sg::chess::core::Repertoire::Restore(
            "r1", "n", sg::chess::core::Color::WHITE, sg::chess::core::RepertoireSource::MANUAL, 1, 2,
            "{\"id\":\"evil\",\"x\":1}", {}, {}) };
        const std::string safe{ sg::chess::core::repertoire_to_json(changed) };
        CHECK(safe.find("evil") == std::string::npos);
        CHECK(safe.find("\"x\": 1") != std::string::npos);
    }

    void TestWrongTexts()
    {
        const auto problem = [](const std::string& t_text)
        { return sg::chess::core::repertoire_from_json(t_text).problem; };

        CHECK(!problem("").empty());
        CHECK(!problem("not json").empty());
        CHECK(!problem("[]").empty());
        CHECK(!problem("{}").empty());
        CHECK(!problem("{\"id\":\"r1\",\"color\":\"white\"}").empty()); // no version
        CHECK(!problem("{\"version\":\"1\",\"id\":\"r1\",\"color\":\"white\"}").empty());
        CHECK(!problem("{\"version\":3,\"id\":\"r1\",\"color\":\"white\"}").empty()); // a newer program
        CHECK(problem("{\"version\":1,\"id\":\"r1\",\"color\":\"white\"}").find("version 1") != std::string::npos);
        CHECK(!problem("{\"version\":2,\"id\":\"r1\",\"color\":\"white\",\"chapters\":\"A\"}").empty());
        CHECK(!problem("{\"version\":2,\"id\":\"r1\",\"color\":\"white\",\"chapters\":[\"A\",5]}").empty());
        CHECK(!problem("{\"version\":0,\"id\":\"r1\",\"color\":\"white\"}").empty());
        CHECK(!problem("{\"version\":2,\"color\":\"white\"}").empty()); // no id
        CHECK(!problem("{\"version\":2,\"id\":\"../r1\",\"color\":\"white\"}").empty());
        CHECK(!problem("{\"version\":2,\"id\":\"a/b\",\"color\":\"white\"}").empty());
        CHECK(!problem("{\"version\":2,\"id\":\"\",\"color\":\"white\"}").empty());
        CHECK(!problem("{\"version\":2,\"id\":5,\"color\":\"white\"}").empty());
        CHECK(!problem("{\"version\":2,\"id\":\"r1\"}").empty()); // no colour
        CHECK(!problem("{\"version\":2,\"id\":\"r1\",\"color\":\"green\"}").empty());
        CHECK(!problem("{\"version\":2,\"id\":\"r1\",\"color\":\"White\"}").empty());

        CHECK(sg::chess::core::repertoire_from_json("{\"version\":2,\"id\":\"r1\",\"color\":\"white\"}")
                  .problem.empty());
        CHECK(!sg::chess::core::repertoire_from_json("{\"version\":3,\"id\":\"r1\",\"color\":\"white\"}")
                   .repertoire.has_value());
    }

    void TestWrongValues()
    {
        // Defaults for what is missing or has the wrong type.
        const sg::chess::core::ParsedRepertoire parsed{ sg::chess::core::repertoire_from_json(
            "{\"version\":2,\"id\":\"r1\",\"color\":\"black\",\"name\":5,\"source\":\"other\",\"createdAt\":-3,"
            "\"updatedAt\":\"x\"}") };

        CHECK(parsed.repertoire.has_value());
        if (parsed.repertoire)
        {
            CHECK(parsed.repertoire->Name().empty());
            CHECK(parsed.repertoire->Source() == sg::chess::core::RepertoireSource::MANUAL);
            CHECK(parsed.repertoire->CreatedAt() == 0);
            CHECK(parsed.repertoire->UpdatedAt() == 0);
            CHECK(parsed.repertoire->GetColor() == sg::chess::core::Color::BLACK);
            CHECK(parsed.repertoire->Moves().empty());
        }

        // "moves" of the wrong type: no moves.
        const auto noMoves{ sg::chess::core::repertoire_from_json(
            "{\"version\":2,\"id\":\"r1\",\"color\":\"white\",\"moves\":5}") };
        CHECK(noMoves.repertoire.has_value() && noMoves.repertoire->Moves().empty() && noMoves.skippedMoves == 0);

        // A move with only the required entries: defaults for the rest.
        const auto simple{ sg::chess::core::repertoire_from_json(Document("", ValidMove())) };
        CHECK(simple.repertoire.has_value() && simple.repertoire->Moves().size() == 1);
        if (simple.repertoire && simple.repertoire->Moves().size() == 1)
        {
            const sg::chess::core::RepertoireMove& move{ simple.repertoire->Moves()[0] };
            CHECK(!move.deleted && move.chapters.empty() && move.updatedAt == 0 && move.extra.empty());
        }

        // Chapters of a move: only whole numbers that are places of the list are kept, each once (a number that is
        // negative, a text, a fraction, a place that is not there or a repeated one is dropped).
        // "deleted" of the wrong type is false.
        const auto chapters{ sg::chess::core::repertoire_from_json(Document(
            ",\"chapters\":[\"A\",\"B\"]",
            "{\"id\":\"m1\",\"from\":\"" + std::string{ START } + "\",\"to\":\"" + AFTER_E4
                + "\",\"uci\":\"e2e4\",\"chapters\":[1,\"A\",-1,0.5,null,5,1],\"deleted\":\"yes\"}")) };
        CHECK(chapters.repertoire.has_value() && chapters.repertoire->Moves().size() == 1);
        if (chapters.repertoire && chapters.repertoire->Moves().size() == 1)
        {
            CHECK(chapters.repertoire->Moves()[0].chapters == (std::vector<std::size_t>{ 1 }));
            CHECK(!chapters.repertoire->Moves()[0].deleted);
            CHECK(chapters.repertoire->Moves()[0].san.empty());
        }
    }

    void TestInvalidMoves()
    {
        const std::string start{ START };
        const std::string e4{ AFTER_E4 };

        const std::vector<std::string> bad{
            "5",
            "[]",
            "{}",
            "{\"from\":\"" + start + "\",\"to\":\"" + e4 + "\",\"uci\":\"e2e4\"}", // no id
            "{\"id\":\"a/b\",\"from\":\"" + start + "\",\"to\":\"" + e4 + "\",\"uci\":\"e2e4\"}",
            "{\"id\":\"x\",\"to\":\"" + e4 + "\",\"uci\":\"e2e4\"}", // no from
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"uci\":\"e2e4\"}", // no to
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"" + e4 + "\"}", // no uci
            "{\"id\":\"x\",\"from\":\"garbage\",\"to\":\"" + e4 + "\",\"uci\":\"e2e4\"}",
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"8/8/8/8/8/8/8/8 w -\",\"uci\":\"e2e4\"}",
            // No kings, or two white kings.
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"8/8/8/8/8/8/8/K7 b -\",\"uci\":\"e2e4\"}",
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"k7/8/8/8/8/8/8/KK6 b -\",\"uci\":\"e2e4\"}",
            // A full FEN is not a key: the counters and the en passant square are not part of it.
            "{\"id\":\"x\",\"from\":\"" + start + " - 0 1\",\"to\":\"" + e4 + "\",\"uci\":\"e2e4\"}",
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"" + e4 + "\",\"uci\":\"e2e9\"}",
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"" + e4 + "\",\"uci\":\"E2E4\"}",
            "{\"id\":\"x\",\"from\":\"" + start + "\",\"to\":\"" + e4 + "\",\"uci\":5}",
            "{\"id\":\"x\",\"from\":\"" + std::string(200, 'a') + "\",\"to\":\"" + e4 + "\",\"uci\":\"e2e4\"}"
        };

        for (const std::string& move : bad)
        {
            const auto parsed{ sg::chess::core::repertoire_from_json(Document("", move + "," + ValidMove())) };

            CHECK(parsed.repertoire.has_value());
            CHECK(parsed.skippedMoves == 1);
            CHECK(parsed.repertoire.has_value() && parsed.repertoire->Moves().size() == 1);
        }

        // Promotion moves are valid.
        const auto promotion{ sg::chess::core::repertoire_from_json(Document(
            "", "{\"id\":\"p\",\"from\":\"" + start + "\",\"to\":\"" + e4 + "\",\"uci\":\"a7a8q\"}")) };
        CHECK(promotion.skippedMoves == 0);
    }

    void TestRepairOnLoad()
    {
        // Two devices chose different moves for the start position.
        const std::string text{ Document(
            "", "{\"id\":\"a\",\"from\":\"" + std::string{ START } + "\",\"to\":\"" + AFTER_E4
                    + "\",\"uci\":\"e2e4\",\"updatedAt\":10},{\"id\":\"b\",\"from\":\"" + START + "\",\"to\":\""
                    + AFTER_D4 + "\",\"uci\":\"d2d4\",\"updatedAt\":20},{\"id\":\"a\",\"from\":\"" + START
                    + "\",\"to\":\"" + AFTER_D4 + "\",\"uci\":\"d2d4\"}") };

        const auto parsed{ sg::chess::core::repertoire_from_json(text) };
        CHECK(parsed.repertoire.has_value());
        CHECK(parsed.repaired.conflicts == 1);
        CHECK(parsed.repaired.duplicates == 1);
        CHECK(parsed.repertoire.has_value() && parsed.repertoire->UsersMoveFrom(START)->id == "b");
        CHECK(parsed.repertoire.has_value() && parsed.repertoire->Moves().size() == 2);
    }

    void TestFiles()
    {
        const std::filesystem::path folder{ MakeFolder("files") };

        const sg::chess::core::Repertoire repertoire{ MakeRepertoire("0b1d6a4e-aaaa-4bbb-8ccc-123456789abc") };

        CHECK(!sg::chess::core::save_repertoire(folder, repertoire).has_value());

        const std::filesystem::path file{ sg::chess::core::repertoire_file(folder, repertoire.Id()) };
        CHECK(std::filesystem::is_regular_file(file));
        CHECK(!std::filesystem::exists(file.string() + ".tmp"));
        CHECK(ReadFile(file) == sg::chess::core::repertoire_to_json(repertoire));

        const auto loaded{ sg::chess::core::load_repertoire(file) };
        CHECK(loaded.repertoire.has_value() && loaded.problem.empty());
        CHECK(loaded.repertoire.has_value() && sg::chess::core::repertoire_to_json(*loaded.repertoire)
                                                   == sg::chess::core::repertoire_to_json(repertoire));

        // Saving again replaces the file.
        sg::chess::core::Repertoire changed{ MakeRepertoire(repertoire.Id()) };
        changed.Rename("Changed", 99);
        CHECK(!sg::chess::core::save_repertoire(folder, changed).has_value());
        CHECK(sg::chess::core::load_repertoire(file).repertoire->Name() == "Changed");

        // A file that is not there.
        const auto missing{ sg::chess::core::load_repertoire(folder / "repertoires" / "nothing.json") };
        CHECK(!missing.repertoire.has_value() && !missing.problem.empty());

        // Delete: the file is gone. Again: still fine.
        CHECK(!sg::chess::core::delete_repertoire(folder, repertoire.Id()).has_value());
        CHECK(!std::filesystem::exists(file));
        CHECK(!sg::chess::core::delete_repertoire(folder, repertoire.Id()).has_value());
        CHECK(sg::chess::core::delete_repertoire(folder, "../evil").has_value());
        CHECK(sg::chess::core::delete_repertoire(folder, "").has_value());
    }

    void TestLoadAll()
    {
        const std::filesystem::path folder{ MakeFolder("all") };
        const std::filesystem::path files{ sg::chess::core::repertoire_files_folder(folder) };

        // Nothing there: nothing found, and no error.
        CHECK(sg::chess::core::load_all_repertoires(folder).repertoires.empty());
        CHECK(sg::chess::core::load_all_repertoires(folder).problems.empty());

        CHECK(!sg::chess::core::save_repertoire(folder, MakeRepertoire("b-second")).has_value());
        CHECK(!sg::chess::core::save_repertoire(folder, MakeRepertoire("a-first")).has_value());

        // Things that are not repertoires: another ending, a folder, a link.
        WriteFile(files / "notes.txt", "hello");
        std::filesystem::create_directories(files / "folder.json");
        std::filesystem::create_symlink(files / "a-first.json", files / "link.json");

        // A broken file stays as it is.
        WriteFile(files / "c-broken.json", "{ this is not json");

        const sg::chess::core::RepertoireList list{ sg::chess::core::load_all_repertoires(folder) };
        CHECK(list.repertoires.size() == 2);
        CHECK(list.repertoires.size() == 2 && list.repertoires[0].Id() == "a-first");
        CHECK(list.repertoires.size() == 2 && list.repertoires[1].Id() == "b-second");
        CHECK(list.problems.size() == 1);
        CHECK(list.problems.size() == 1 && list.problems[0].find("c-broken.json") != std::string::npos);
        CHECK(ReadFile(files / "c-broken.json") == "{ this is not json");
        CHECK(std::filesystem::exists(files / "c-broken.json"));

        // Moves that are not valid are reported, the repertoire is still there.
        std::string text{ Document(",\"name\":\"D\"", "5," + ValidMove()) };
        text.replace(text.find("\"r1\""), 4, "\"d-partly\"");
        WriteFile(files / "d-partly.json", text);
        const sg::chess::core::RepertoireList partly{ sg::chess::core::load_all_repertoires(folder) };
        CHECK(partly.repertoires.size() == 3);
        CHECK(partly.problems.size() == 2);
    }

    void TestSameIdTwice()
    {
        const std::filesystem::path folder{ MakeFolder("twice") };
        const std::filesystem::path files{ sg::chess::core::repertoire_files_folder(folder) };

        // A synchronization program makes a copy when two devices changed one file.
        WriteFile(files / "r1.json", sg::chess::core::repertoire_to_json(MakeRepertoire("r1", 10)));
        WriteFile(files / "r1 (conflicted copy).json", sg::chess::core::repertoire_to_json(MakeRepertoire("r1", 30)));

        const sg::chess::core::RepertoireList list{ sg::chess::core::load_all_repertoires(folder) };
        CHECK(list.repertoires.size() == 1);
        CHECK(list.repertoires.size() == 1 && list.repertoires[0].UpdatedAt() == 30);
        CHECK(list.problems.size() == 1);

        // The other way round: the file that is read first is the newer one.
        WriteFile(files / "r1 (conflicted copy).json", sg::chess::core::repertoire_to_json(MakeRepertoire("r1", 5)));
        const sg::chess::core::RepertoireList other{ sg::chess::core::load_all_repertoires(folder) };
        CHECK(other.repertoires.size() == 1 && other.repertoires[0].UpdatedAt() == 10);
    }
} // namespace

int main()
{
    TestFolders();
    TestExactText();
    TestRoundTrip();
    TestUnknownEntries();
    TestWrongTexts();
    TestWrongValues();
    TestInvalidMoves();
    TestRepairOnLoad();
    TestFiles();
    TestLoadAll();
    TestSameIdTwice();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
