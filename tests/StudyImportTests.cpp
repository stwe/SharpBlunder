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
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Check.h"
#include "FakeRules.h"
#include "core/Move.h"
#include "core/Position.h"
#include "core/PositionInfo.h"
#include "core/Repertoire.h"
#include "core/RulesProvider.h"
#include "core/StudyImport.h"

namespace
{
    // Position keys, written out by hand.
    constexpr const char* START{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_E4{ "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_E4_E5{ "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_D4{ "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq" };

    using sg::chess::core::ChapterProblem;
    using sg::chess::core::Color;

    sg::chess::core::Repertoire MakeRepertoire(const Color t_color)
    {
        return sg::chess::core::Repertoire{ "r1", "Study", t_color, sg::chess::core::RepertoireSource::STUDY, 1 };
    }

    // The three chapters of a small study, as lichess writes them (with comments, arrows and a clock).
    const std::string STUDY{
        "[Event \"My Repertoire: Open Game\"]\n"
        "[Site \"https://lichess.org/study/abcdefgh/AAAAAAAA\"]\n"
        "[ChapterName \"Open Game\"]\n"
        "[Orientation \"white\"]\n"
        "\n"
        "1. e4 { [%cal Ge2e4] A good move } e5 ( 1... c5 { Sicilian\n"
        "[%csl Gc5] } ) 2. Nf3 Nc6 *\n"
        "\n"
        "[Event \"My Repertoire: Queen's Pawn\"]\n"
        "[ChapterName \"Queen's Pawn\"]\n"
        "[Orientation \"white\"]\n"
        "\n"
        "1. d4 d5 ( 1... Nf6 ) *\n"
        "\n"
        "[Event \"My Repertoire: Alternatives\"]\n"
        "[ChapterName \"Alternatives\"]\n"
        "[Orientation \"white\"]\n"
        "\n"
        "1. e4 ( 1. d4 d5 ) e5 *\n"
    };

    void TestSplit()
    {
        using sg::chess::core::split_pgn_games;

        CHECK(split_pgn_games("").empty());
        CHECK(split_pgn_games("  \n\n \n").empty());

        const std::vector<std::string> games{ split_pgn_games(STUDY) };
        CHECK(games.size() == 3);

        if (games.size() == 3)
        {
            // The comment with a line that starts with "[" stays in its game.
            CHECK(games[0].find("[%csl Gc5]") != std::string::npos);
            CHECK(games[0].find("Queen's Pawn") == std::string::npos);
            CHECK(games[1].find("1. d4 d5") != std::string::npos);
            CHECK(games[2].find("Alternatives") != std::string::npos);
        }

        // No blank line between two games. Several tag lines are one game.
        const std::vector<std::string> tight{ split_pgn_games(
            "[Event \"A\"]\n[Site \"x\"]\n\n1. e4 *\n[Event \"B\"]\n1. d4 *") };
        CHECK(tight.size() == 2);
        CHECK(tight.size() == 2 && tight[0].find("[Site") != std::string::npos
              && tight[0].find("[Event \"B\"]") == std::string::npos);

        // A semicolon comment ends at the line break, a brace in it opens nothing.
        CHECK(split_pgn_games("[Event \"A\"]\n\n1. e4 ; { not a comment\n[Event \"B\"]\n\n1. d4 *\n").size() == 2);

        // A byte order mark and Windows line breaks.
        CHECK(split_pgn_games("\xEF\xBB\xBF[Event \"A\"]\r\n\r\n1. e4 *\r\n\r\n[Event \"B\"]\r\n\r\n1. d4 *\r\n")
                  .size()
              == 2);

        // Moves without any tag are one game.
        CHECK(split_pgn_games("1. e4 e5 *").size() == 1);
    }

    void TestReadStudy()
    {
        sg::chess::tests::FakeRules rules;
        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(STUDY, rules) };

        CHECK(chapters.size() == 3);
        if (chapters.size() != 3)
        {
            return;
        }

        CHECK(chapters[0].index == 0 && chapters[0].name == "Open Game");
        CHECK(chapters[1].index == 1 && chapters[1].name == "Queen's Pawn");
        CHECK(chapters[2].index == 2 && chapters[2].name == "Alternatives");

        for (const sg::chess::core::StudyChapter& chapter : chapters)
        {
            CHECK(chapter.problem == ChapterProblem::NONE);
            CHECK(chapter.game.has_value());
            CHECK(chapter.orientation == Color::WHITE);
        }

        CHECK(sg::chess::core::study_color(chapters) == Color::WHITE);
        CHECK(!sg::chess::core::study_color({}).has_value());
    }

    void TestChapterNamesAndProblems()
    {
        sg::chess::tests::FakeRules rules;

        const std::string text{
            // No ChapterName: the Event is the name. No orientation.
            "[Event \"Only Event\"]\n\n1. e4 *\n\n"
            // Neither: a number.
            "[Site \"x\"]\n\n1. e4 *\n\n"
            // Quotes in the name. Orientation in capital letters.
            "[ChapterName \"He said \\\"hi\\\"\"]\n[Orientation \"Black\"]\n\n1. e4 *\n\n"
            // Another start position.
            "[ChapterName \"From FEN\"]\n[SetUp \"1\"]\n"
            "[FEN \"rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2\"]\n\n2. Nf3 *\n\n"
            // A variant.
            "[ChapterName \"Variant\"]\n[Variant \"Crazyhouse\"]\n\n1. e4 *\n\n"
            // A move that is not legal (the fake rules have no queen move).
            "[ChapterName \"Broken\"]\n\n1. e4 e5 2. Qh5 *\n\n"
            // Standard variant written out is fine.
            "[ChapterName \"Standard\"]\n[Variant \"Standard\"]\n\n1. e4 *\n"
        };

        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(text, rules) };
        CHECK(chapters.size() == 7);
        if (chapters.size() != 7)
        {
            return;
        }

        CHECK(chapters[0].name == "Only Event" && !chapters[0].orientation.has_value());
        CHECK(chapters[1].name == "Chapter 2");
        CHECK(chapters[2].name == "He said \"hi\"" && chapters[2].orientation == Color::BLACK);
        CHECK(chapters[3].problem == ChapterProblem::OTHER_START_POSITION && !chapters[3].game.has_value());
        CHECK(chapters[4].problem == ChapterProblem::OTHER_VARIANT && !chapters[4].game.has_value());
        CHECK(chapters[5].problem == ChapterProblem::UNREADABLE && !chapters[5].game.has_value());
        CHECK(!chapters[5].detail.empty());
        CHECK(chapters[6].problem == ChapterProblem::NONE && chapters[6].game.has_value());

        // The first chapter that can be used and has an orientation decides.
        CHECK(sg::chess::core::study_color(chapters) == Color::BLACK);
    }

    void TestStudyName()
    {
        sg::chess::tests::FakeRules rules;

        // The name is in every chapter of a lichess study. A chapter that cannot be used has it too, and the
        // first one that has a name wins. Spaces around it are cut.
        const std::string text{
            "[ChapterName \"One\"]\n\n1. e4 *\n\n"
            "[ChapterName \"Two\"]\n[StudyName \"  White vs. 1...d5  \"]\n[Variant \"Crazyhouse\"]\n\n1. e4 *\n\n"
            "[ChapterName \"Three\"]\n[StudyName \"Other\"]\n\n1. e4 *\n"
        };

        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(text, rules) };
        CHECK(chapters.size() == 3);
        if (chapters.size() != 3)
        {
            return;
        }

        CHECK(chapters[0].studyName.empty());
        CHECK(chapters[1].studyName == "White vs. 1...d5");
        CHECK(chapters[2].studyName == "Other");
        CHECK(sg::chess::core::study_name(chapters) == "White vs. 1...d5");

        // No chapter has a name.
        CHECK(sg::chess::core::study_name({ chapters[0] }).empty());
        CHECK(sg::chess::core::study_name({}).empty());
    }

    void TestImportWhite()
    {
        sg::chess::tests::FakeRules rules;
        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(STUDY, rules) };

        sg::chess::core::Repertoire repertoire{ MakeRepertoire(Color::WHITE) };
        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                         { {}, 1000 }) };

        // Chapter 1: e4, Nf3 (user) and e5, c5, Nc6 (replies). Chapter 2: d4 is in the way of e4, so it is one
        // alternative that is skipped. Chapter 3: e4 and e5 are there already, d4 is skipped again.
        CHECK(report.chaptersImported == 3);
        CHECK(report.usersMoves == 2);
        CHECK(report.replies == 3);
        CHECK(report.alreadyThere == 2);
        CHECK(report.alternativesSkipped == 2);
        CHECK(report.skipped.empty());

        CHECK(repertoire.LiveMoveCount() == 5);
        CHECK(repertoire.UpdatedAt() == 1000);
        CHECK(repertoire.UsersMoveFrom(START)->uci == "e2e4");
        CHECK(repertoire.UsersMoveFrom(START)->san == "e4");
        CHECK(repertoire.UsersMoveFrom(AFTER_E4_E5)->uci == "g1f3");
        CHECK(repertoire.MovesFrom(AFTER_E4).size() == 2);
        CHECK(repertoire.MovesFrom(AFTER_E4).size() == 2 && repertoire.MovesFrom(AFTER_E4)[0]->uci == "e7e5"
              && repertoire.MovesFrom(AFTER_E4)[1]->uci == "c7c5");
        CHECK(repertoire.MovesFrom(AFTER_D4).empty());
        CHECK(repertoire.Cards().size() == 2);

        // The names of the chapters stay with the moves. e4 and e5 are in two chapters.
        const sg::chess::core::RepertoireMove* e4{ repertoire.UsersMoveFrom(START) };
        CHECK(e4 != nullptr
              && repertoire.ChapterNames(*e4) == (std::vector<std::string>{ "Open Game", "Alternatives" }));
        CHECK((repertoire.Chapters() == std::vector<std::string>{ "Open Game", "Alternatives" }));
        CHECK(repertoire.ChapterNames(*repertoire.MovesFrom(AFTER_E4)[1]) == std::vector<std::string>{ "Open Game" });

        // Importing again changes nothing: every move is there.
        const sg::chess::core::StudyImportReport again{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                        { {}, 2000 }) };
        CHECK(again.usersMoves == 0 && again.replies == 0);
        CHECK(again.alreadyThere == 2 + 3 + 2);
        CHECK(again.alternativesSkipped == 2);
        CHECK(repertoire.LiveMoveCount() == 5);
        CHECK(repertoire.UpdatedAt() == 1000);
    }

    void TestSelection()
    {
        sg::chess::tests::FakeRules rules;
        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(STUDY, rules) };

        // Only the second chapter: d4 has no e4 in its way now.
        sg::chess::core::Repertoire repertoire{ MakeRepertoire(Color::WHITE) };
        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                         { { 1 }, 5 }) };

        CHECK(report.chaptersImported == 1);
        CHECK(report.usersMoves == 1);
        CHECK(report.replies == 2);
        CHECK(report.alternativesSkipped == 0);
        CHECK(repertoire.UsersMoveFrom(START)->uci == "d2d4");
        CHECK(repertoire.MovesFrom(AFTER_D4).size() == 2);

        // An index that does not exist: nothing.
        sg::chess::core::Repertoire none{ MakeRepertoire(Color::WHITE) };
        const sg::chess::core::StudyImportReport nothing{ sg::chess::core::import_chapters(none, chapters,
                                                                                          { { 7 }, 5 }) };
        CHECK(nothing.chaptersImported == 0 && none.Moves().empty() && nothing.skipped.empty());
    }

    void TestImportBlack()
    {
        sg::chess::tests::FakeRules rules;
        const std::string text{ "[ChapterName \"Indian\"]\n[Orientation \"black\"]\n\n1. d4 Nf6 ( 1... d5 ) *\n" };
        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(text, rules) };

        CHECK(sg::chess::core::study_color(chapters) == Color::BLACK);

        sg::chess::core::Repertoire repertoire{ MakeRepertoire(Color::BLACK) };
        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                         { {}, 9 }) };

        // d4 is the move of the opponent, Nf6 the move of the user, d5 an alternative that is skipped.
        CHECK(report.usersMoves == 1 && report.replies == 1 && report.alternativesSkipped == 1);
        CHECK(repertoire.MovesFrom(START).size() == 1);
        CHECK(repertoire.UsersMoveFrom(AFTER_D4)->uci == "g8f6");
        CHECK(repertoire.Cards().size() == 1);
    }

    void TestSkippedChapters()
    {
        sg::chess::tests::FakeRules rules;
        const std::string text{
            "[ChapterName \"Good\"]\n[Orientation \"white\"]\n\n1. e4 e5 *\n\n"
            "[ChapterName \"Black one\"]\n[Orientation \"black\"]\n\n1. e4 c5 *\n\n"
            "[ChapterName \"Variant\"]\n[Variant \"Atomic\"]\n\n1. e4 *\n\n"
            "[ChapterName \"Broken\"]\n\n1. e4 e5 2. Qh5 *\n\n"
            "[ChapterName \"No orientation\"]\n\n1. e4 c5 *\n"
        };

        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(text, rules) };

        sg::chess::core::Repertoire repertoire{ MakeRepertoire(Color::WHITE) };
        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                         { {}, 5 }) };

        // The chapter without an orientation is taken for the colour of the repertoire.
        CHECK(report.chaptersImported == 2);
        CHECK(report.skipped.size() == 3);
        CHECK(repertoire.MovesFrom(AFTER_E4).size() == 2);

        if (report.skipped.size() == 3)
        {
            CHECK(report.skipped[0].index == 1 && report.skipped[0].name == "Black one"
                  && report.skipped[0].problem == ChapterProblem::OTHER_COLOR);
            CHECK(report.skipped[1].index == 2 && report.skipped[1].problem == ChapterProblem::OTHER_VARIANT);
            CHECK(report.skipped[2].index == 3 && report.skipped[2].problem == ChapterProblem::UNREADABLE);
            CHECK(!report.skipped[2].detail.empty());
        }

        // A chapter that was not chosen is not reported.
        sg::chess::core::Repertoire onlyGood{ MakeRepertoire(Color::WHITE) };
        const sg::chess::core::StudyImportReport chosen{ sg::chess::core::import_chapters(onlyGood, chapters,
                                                                                         { { 0 }, 5 }) };
        CHECK(chosen.chaptersImported == 1 && chosen.skipped.empty());
    }

    void TestExistingConflict()
    {
        sg::chess::tests::FakeRules rules;
        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(STUDY, rules) };

        // The repertoire has d4 already: the study cannot change it, e4 is skipped (and everything after it).
        sg::chess::core::Repertoire repertoire{ MakeRepertoire(Color::WHITE) };
        repertoire.AddMove({ START, AFTER_D4, "d2d4", "d4", "" }, false, 10);

        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(
            repertoire, chapters, { { 0 }, 20 }) };

        CHECK(report.usersMoves == 0 && report.replies == 0);
        CHECK(report.alternativesSkipped == 1);
        CHECK(repertoire.UsersMoveFrom(START)->uci == "d2d4");
        CHECK(repertoire.LiveMoveCount() == 1);
    }

    // Rules from a table, like FakeRules, but with positions that two lines lead to (made up for the test).
    class TableRules final : public sg::chess::core::RulesProvider
    {
    public:
        struct Entry
        {
            std::string from;
            std::string uci;
            std::string to;
        };

        explicit TableRules(const std::vector<Entry>& t_entries)
        {
            for (const Entry& entry : t_entries)
            {
                m_next[{ sg::chess::core::Position::FromFen(entry.from).ToFen(), entry.uci }] =
                    sg::chess::core::Position::FromFen(entry.to).ToFen();
            }
        }

        [[nodiscard]] sg::chess::core::PositionInfo Describe(const sg::chess::core::Position& t_position) override
        {
            sg::chess::core::PositionInfo info;
            info.position = t_position;

            for (const auto& [key, next] : m_next)
            {
                if (key.first == t_position.ToFen())
                {
                    info.legalMoves.push_back(*sg::chess::core::Move::FromUci(key.second));
                }
            }

            return info;
        }

        [[nodiscard]] sg::chess::core::PositionInfo Play(const sg::chess::core::Position& t_position,
                                                         const sg::chess::core::Move& t_move) override
        {
            return Describe(sg::chess::core::Position::FromFen(m_next.at({ t_position.ToFen(), t_move.ToUci() })));
        }

    private:
        std::map<std::pair<std::string, std::string>, std::string> m_next;
    };

    void TestMainLineFirst()
    {
        const std::string startFen{ sg::chess::core::Position::START_FEN };
        const std::string afterE4{ sg::chess::tests::AFTER_E4 };
        const std::string afterE5{ sg::chess::tests::AFTER_E4_E5 };
        const std::string afterC5{ sg::chess::tests::AFTER_E4_C5 };
        const std::string afterNf3{ sg::chess::tests::AFTER_E4_E5_NF3 };
        const std::string afterNc6{ sg::chess::tests::AFTER_E4_E5_NF3_NC6 };
        const std::string afterC5Nf3{ "rnbqkbnr/pp1ppppp/8/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2" };
        const std::string afterD4{ "r1bqkbnr/pppp1ppp/2n5/4p3/3PP3/5N2/PPP2PPP/RNBQKB1R b KQkq - 0 3" };
        const std::string afterBb5{ "r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3" };

        // Both lines lead to the position after ...Nc6 (made up: in a real game they are different). The main line
        // plays d4 there, the variation Bb5. The main line comes first, so d4 is the move and Bb5 is skipped.
        TableRules rules{ { { startFen, "e2e4", afterE4 },
                            { afterE4, "e7e5", afterE5 },
                            { afterE4, "c7c5", afterC5 },
                            { afterE5, "g1f3", afterNf3 },
                            { afterC5, "g1f3", afterC5Nf3 },
                            { afterNf3, "b8c6", afterNc6 },
                            { afterC5Nf3, "b8c6", afterNc6 },
                            { afterNc6, "d2d4", afterD4 },
                            { afterNc6, "f1b5", afterBb5 } } };

        const std::vector<sg::chess::core::StudyChapter> chapters{ sg::chess::core::read_study(
            "[ChapterName \"Transposition\"]\n\n1. e4 e5 ( 1... c5 2. Nf3 Nc6 3. Bb5 ) 2. Nf3 Nc6 3. d4 *\n", rules) };
        CHECK(chapters.size() == 1 && chapters[0].problem == ChapterProblem::NONE);

        sg::chess::core::Repertoire repertoire{ MakeRepertoire(Color::WHITE) };
        const sg::chess::core::StudyImportReport report{ sg::chess::core::import_chapters(repertoire, chapters,
                                                                                         { {}, 5 }) };

        const std::string afterNc6Key{ sg::chess::core::position_key(
            sg::chess::core::Position::FromFen(afterNc6)) };

        CHECK(repertoire.UsersMoveFrom(afterNc6Key) != nullptr);
        CHECK(repertoire.UsersMoveFrom(afterNc6Key) != nullptr && repertoire.UsersMoveFrom(afterNc6Key)->uci == "d2d4");
        CHECK(report.alternativesSkipped == 1);
        CHECK(report.usersMoves == 4); // e4, Nf3 after e5, Nf3 after c5, d4
        CHECK(report.replies == 4); // e5, c5, Nc6 after e5, Nc6 after c5
        CHECK(report.alreadyThere == 0);

        // Both ways lead to the position, so the user finds d4 there from either one.
        CHECK(repertoire.Cards().size() == 4);
    }
} // namespace

int main()
{
    TestSplit();
    TestReadStudy();
    TestChapterNamesAndProblems();
    TestStudyName();
    TestImportWhite();
    TestSelection();
    TestImportBlack();
    TestSkippedChapters();
    TestExistingConflict();
    TestMainLineFirst();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
