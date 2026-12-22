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
#include <iostream>
#include <string>
#include <utility>
#include <vector>
#include "Check.h"
#include "core/Repertoire.h"
#include "core/Uuid.h"

namespace
{
    // Position keys: the first three fields of the FEN, written out by hand (not taken from the code under test).
    constexpr const char* START{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_E4{ "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_E4_E5{ "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_E4_C5{ "rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_D4{ "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_E4_E5_NF3{ "rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq" };

    // Made-up keys for graphs with transpositions. The repertoire only needs the side to move in them.
    constexpr const char* D_BLACK{ "d b KQkq" };
    constexpr const char* E_WHITE{ "e w KQkq" };
    constexpr const char* F_BLACK{ "f b KQkq" };

    using Repertoire = sg::chess::core::Repertoire;
    using AddStatus = sg::chess::core::Repertoire::AddStatus;

    Repertoire MakeWhite()
    {
        return Repertoire{ sg::chess::core::make_uuid(), "Italian", sg::chess::core::Color::WHITE,
                           sg::chess::core::RepertoireSource::MANUAL, 100 };
    }

    Repertoire::AddResult Add(Repertoire& t_repertoire, const std::string& t_from, const std::string& t_to,
                              const std::string& t_uci, const std::string& t_san, const std::int64_t t_now,
                              const bool t_replace = false, const std::string& t_chapter = {})
    {
        return t_repertoire.AddMove({ t_from, t_to, t_uci, t_san, t_chapter }, t_replace, t_now);
    }

    // The graph of the tests: two ways lead to the position D, so it is a transposition.
    //   START -e2e4-> AFTER_E4 -e7e5-> AFTER_E4_E5 -g1f3-> D -b8c6-> E -f1b5-> F
    //                          -c7c5-> AFTER_E4_C5 -g1f3-> D
    struct Graph
    {
        Repertoire repertoire{ MakeWhite() };
        std::string e4, e5, c5, nf3FromE5, nf3FromC5, nc6, bb5;

        Graph()
        {
            e4 = Add(repertoire, START, AFTER_E4, "e2e4", "e4", 200).moveId;
            e5 = Add(repertoire, AFTER_E4, AFTER_E4_E5, "e7e5", "e5", 201).moveId;
            c5 = Add(repertoire, AFTER_E4, AFTER_E4_C5, "c7c5", "c5", 202).moveId;
            nf3FromE5 = Add(repertoire, AFTER_E4_E5, D_BLACK, "g1f3", "Nf3", 203).moveId;
            nf3FromC5 = Add(repertoire, AFTER_E4_C5, D_BLACK, "g1f3", "Nf3", 204).moveId;
            nc6 = Add(repertoire, D_BLACK, E_WHITE, "b8c6", "Nc6", 205).moveId;
            bb5 = Add(repertoire, E_WHITE, F_BLACK, "f1b5", "Bb5", 206).moveId;
        }
    };

    void TestKeys()
    {
        using sg::chess::core::Color;

        CHECK(sg::chess::core::position_key(sg::chess::core::Position::FromFen(
                  "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1")) == START);
        CHECK(sg::chess::core::start_position_key() == START);

        // The en passant square and the counters are not part of the key.
        CHECK(sg::chess::core::position_key(sg::chess::core::Position::FromFen(
                  "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1")) == AFTER_E4);
        CHECK(sg::chess::core::position_key(sg::chess::core::Position::FromFen(
                  "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 17 40")) == AFTER_E4);

        // The side to move and the castling rights are part of it.
        CHECK(sg::chess::core::position_key(sg::chess::core::Position::FromFen(
                  "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 1")) != AFTER_E4);
        CHECK(sg::chess::core::position_key(sg::chess::core::Position::FromFen(
                  "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b Kkq - 0 1")) != AFTER_E4);

        CHECK(sg::chess::core::key_side_to_move(START) == Color::WHITE);
        CHECK(sg::chess::core::key_side_to_move(AFTER_E4) == Color::BLACK);
        CHECK(!sg::chess::core::key_side_to_move("").has_value());
        CHECK(!sg::chess::core::key_side_to_move("abc").has_value());
        CHECK(!sg::chess::core::key_side_to_move("x y z").has_value());
        CHECK(!sg::chess::core::key_side_to_move("8/8 w").has_value());
    }

    void TestSourceCodes()
    {
        using sg::chess::core::RepertoireSource;

        CHECK(std::string{ sg::chess::core::repertoire_source_code(RepertoireSource::MANUAL) } == "manual");
        CHECK(std::string{ sg::chess::core::repertoire_source_code(RepertoireSource::STUDY) } == "study");
        CHECK(sg::chess::core::repertoire_source_from_code("study") == RepertoireSource::STUDY);
        CHECK(sg::chess::core::repertoire_source_from_code("manual") == RepertoireSource::MANUAL);
        CHECK(!sg::chess::core::repertoire_source_from_code("Study").has_value());
        CHECK(!sg::chess::core::repertoire_source_from_code("").has_value());
    }

    void TestAddAndQuery()
    {
        Repertoire repertoire{ MakeWhite() };

        CHECK(repertoire.Name() == "Italian");
        CHECK(repertoire.CreatedAt() == 100);
        CHECK(repertoire.UpdatedAt() == 100);
        CHECK(repertoire.Moves().empty());
        CHECK(repertoire.Cards().empty());

        const Repertoire::AddResult e4{ Add(repertoire, START, AFTER_E4, "e2e4", "e4", 150) };
        CHECK(e4.status == AddStatus::ADDED);
        CHECK(sg::chess::core::is_uuid(e4.moveId));
        CHECK(repertoire.UpdatedAt() == 150);
        CHECK(repertoire.CreatedAt() == 100);

        Add(repertoire, AFTER_E4, AFTER_E4_E5, "e7e5", "e5", 151);
        Add(repertoire, AFTER_E4, AFTER_E4_C5, "c7c5", "c5", 152);

        CHECK(repertoire.LiveMoveCount() == 3);
        CHECK(repertoire.IsUsersTurn(START));
        CHECK(!repertoire.IsUsersTurn(AFTER_E4));
        CHECK(!repertoire.IsUsersTurn("garbage"));

        // The moves of the opponent: all of them, in the order in which they were added.
        const std::vector<const sg::chess::core::RepertoireMove*> replies{ repertoire.MovesFrom(AFTER_E4) };
        CHECK(replies.size() == 2);
        CHECK(replies.size() == 2 && replies[0]->uci == "e7e5" && replies[1]->uci == "c7c5");
        CHECK(repertoire.MovesFrom(AFTER_D4).empty());

        // The move of the user: only where the user is to move.
        const sg::chess::core::RepertoireMove* mine{ repertoire.UsersMoveFrom(START) };
        CHECK(mine != nullptr && mine->uci == "e2e4" && mine->san == "e4" && mine->to == AFTER_E4);
        CHECK(repertoire.UsersMoveFrom(AFTER_E4) == nullptr);
        CHECK(repertoire.UsersMoveFrom(AFTER_E4_E5) == nullptr);

        CHECK(repertoire.Find(e4.moveId) == mine);
        CHECK(repertoire.Find("nonsense") == nullptr);

        // Adding the same move again changes nothing.
        const Repertoire::AddResult again{ Add(repertoire, START, AFTER_E4, "e2e4", "e4", 900) };
        CHECK(again.status == AddStatus::EXISTS);
        CHECK(again.moveId == e4.moveId);
        CHECK(repertoire.LiveMoveCount() == 3);
        CHECK(repertoire.UpdatedAt() == 152);
        CHECK(repertoire.Find(e4.moveId)->updatedAt == 150);
    }

    void TestOneMovePerPosition()
    {
        Graph graph;
        Repertoire& repertoire{ graph.repertoire };

        // d4 is in the way of e4: nothing happens without permission.
        const std::int64_t before{ repertoire.UpdatedAt() };
        const Repertoire::AddResult refused{ Add(repertoire, START, AFTER_D4, "d2d4", "d4", 300) };
        CHECK(refused.status == AddStatus::CONFLICT);
        CHECK(refused.moveId == graph.e4);
        CHECK(refused.replacedId.empty());
        CHECK(repertoire.LiveMoveCount() == 7);
        CHECK(repertoire.UpdatedAt() == before);
        CHECK(repertoire.UsersMoveFrom(START)->uci == "e2e4");

        // With permission e4 is replaced. Its moves are cut off, so they are no cards.
        const Repertoire::AddResult replaced{ Add(repertoire, START, AFTER_D4, "d2d4", "d4", 301, true) };
        CHECK(replaced.status == AddStatus::REPLACED);
        CHECK(replaced.replacedId == graph.e4);
        CHECK(replaced.moveId != graph.e4);
        CHECK(repertoire.UsersMoveFrom(START)->uci == "d2d4");
        CHECK(repertoire.Find(graph.e4)->deleted);
        CHECK(repertoire.Find(graph.e4)->updatedAt == 301);
        CHECK(repertoire.Cards().size() == 1);
        CHECK(!repertoire.PathTo(AFTER_E4_E5).has_value());

        // e4 comes back with its old id, and its moves are reachable again.
        const Repertoire::AddResult back{ Add(repertoire, START, AFTER_E4, "e2e4", "e4", 302, true) };
        CHECK(back.status == AddStatus::REPLACED);
        CHECK(back.moveId == graph.e4);
        CHECK(back.replacedId == replaced.moveId);
        CHECK(!repertoire.Find(graph.e4)->deleted);
        CHECK(repertoire.Cards().size() == 4);

        // Two moves of the opponent in one position are fine.
        CHECK(repertoire.MovesFrom(AFTER_E4).size() == 2);
    }

    void TestRevive()
    {
        Graph graph;
        Repertoire& repertoire{ graph.repertoire };

        // The move belongs to an old chapter, which does not count after it was deleted and added again.
        CHECK(Add(repertoire, AFTER_E4, AFTER_E4_C5, "c7c5", "c5", 399, false, "Old").status == AddStatus::EXISTS);
        CHECK(repertoire.ChapterNames(*repertoire.Find(graph.c5)) == std::vector<std::string>{ "Old" });
        CHECK(repertoire.RemoveMove(graph.c5, 400));
        CHECK(repertoire.Find(graph.c5)->deleted);
        CHECK(!repertoire.RemoveMove(graph.c5, 401)); // already deleted
        CHECK(!repertoire.RemoveMove("nonsense", 401));
        CHECK(repertoire.MovesFrom(AFTER_E4).size() == 1);

        const Repertoire::AddResult revived{ Add(repertoire, AFTER_E4, AFTER_E4_C5, "c7c5", "c5!?", 410, false,
                                                 "Sicilian") };
        CHECK(revived.status == AddStatus::REVIVED);
        CHECK(revived.moveId == graph.c5);
        CHECK(!repertoire.Find(graph.c5)->deleted);
        CHECK(repertoire.Find(graph.c5)->san == "c5!?");
        CHECK(repertoire.Find(graph.c5)->updatedAt == 410);
        CHECK(repertoire.ChapterNames(*repertoire.Find(graph.c5)) == std::vector<std::string>{ "Sicilian" });
        CHECK(repertoire.LiveMoveCount() == 7);
        CHECK(repertoire.Moves().size() == 7); // no second copy
    }

    void TestChapters()
    {
        Repertoire repertoire{ MakeWhite() };

        const std::string id{ Add(repertoire, START, AFTER_E4, "e2e4", "e4", 500, false, "Chapter 1").moveId };
        CHECK(repertoire.ChapterNames(*repertoire.Find(id)) == std::vector<std::string>{ "Chapter 1" });

        // The same move in another chapter: both chapters are kept, the move is not added twice.
        CHECK(Add(repertoire, START, AFTER_E4, "e2e4", "e4", 501, false, "Chapter 2").status == AddStatus::EXISTS);
        CHECK((repertoire.ChapterNames(*repertoire.Find(id)) == std::vector<std::string>{ "Chapter 1", "Chapter 2" }));
        CHECK((repertoire.Find(id)->chapters == std::vector<std::size_t>{ 0, 1 }));
        CHECK(repertoire.Find(id)->updatedAt == 501);

        // The same chapter again, or no chapter: nothing changes.
        CHECK(Add(repertoire, START, AFTER_E4, "e2e4", "e4", 502, false, "Chapter 2").status == AddStatus::EXISTS);
        CHECK(Add(repertoire, START, AFTER_E4, "e2e4", "e4", 503).status == AddStatus::EXISTS);
        CHECK(repertoire.Find(id)->chapters.size() == 2);
        CHECK(repertoire.Find(id)->updatedAt == 501);
        CHECK(repertoire.UpdatedAt() == 501);

        // The names are kept once, however many moves are in a chapter. The list only grows.
        const std::string second{
            Add(repertoire, AFTER_E4, AFTER_E4_C5, "c7c5", "c5", 504, false, "Chapter 2").moveId
        };
        CHECK((repertoire.Chapters() == std::vector<std::string>{ "Chapter 1", "Chapter 2" }));
        CHECK((repertoire.Find(second)->chapters == std::vector<std::size_t>{ 1 }));
        CHECK(repertoire.RemoveMove(second, 505));
        CHECK(repertoire.Chapters().size() == 2);

        // A chapter that is not in the list gives no name.
        sg::chess::core::RepertoireMove stray;
        stray.chapters = { 1, 9 };
        CHECK((repertoire.ChapterNames(stray) == std::vector<std::string>{ "Chapter 2" }));

        // A move that is not added (another move of the user is in the way) leaves no chapter behind.
        Repertoire conflict{ MakeWhite() };
        static_cast<void>(Add(conflict, START, AFTER_E4, "e2e4", "e4", 600));
        CHECK(Add(conflict, START, AFTER_D4, "d2d4", "d4", 601, false, "Unused").status == AddStatus::CONFLICT);
        CHECK(conflict.Chapters().empty());
    }

    void TestBlack()
    {
        Repertoire repertoire{ sg::chess::core::make_uuid(), "Sicilian", sg::chess::core::Color::BLACK,
                               sg::chess::core::RepertoireSource::STUDY, 1 };

        CHECK(repertoire.Source() == sg::chess::core::RepertoireSource::STUDY);
        CHECK(repertoire.GetColor() == sg::chess::core::Color::BLACK);

        // White's first move is the opponent's. Two of them: no conflict. Black has one answer to each.
        Add(repertoire, START, AFTER_E4, "e2e4", "e4", 2);
        Add(repertoire, START, AFTER_D4, "d2d4", "d4", 3);
        Add(repertoire, AFTER_E4, AFTER_E4_C5, "c7c5", "c5", 4);
        const Repertoire::AddResult d5{ Add(repertoire, AFTER_D4, "g w KQkq", "d7d5", "d5", 5) };

        CHECK(d5.status == AddStatus::ADDED);
        CHECK(repertoire.MovesFrom(START).size() == 2);
        CHECK(!repertoire.IsUsersTurn(START));
        CHECK(repertoire.IsUsersTurn(AFTER_E4));
        CHECK(repertoire.UsersMoveFrom(START) == nullptr);
        CHECK(repertoire.UsersMoveFrom(AFTER_E4)->uci == "c7c5");

        // Another answer to 1.e4 is in the way of c5.
        CHECK(Add(repertoire, AFTER_E4, AFTER_E4_E5, "e7e5", "e5", 6).status == AddStatus::CONFLICT);

        // The cards come in the order of the search: 1.e4 before 1.d4 because it was added first.
        const std::vector<sg::chess::core::Card> cards{ repertoire.Cards() };
        CHECK(cards.size() == 2);
        CHECK(cards.size() == 2 && cards[0].positionKey == AFTER_E4 && cards[0].uci == "c7c5");
        CHECK(cards.size() == 2 && cards[1].positionKey == AFTER_D4 && cards[1].uci == "d7d5");
        CHECK(cards.size() == 2 && cards[1].moveId == d5.moveId);
    }

    void TestCardsAndPaths()
    {
        const Graph graph;
        const Repertoire& repertoire{ graph.repertoire };

        // Positions in the order of the search: START, E4, E5, C5, D, E, F. The user moves in START, E5, C5, E.
        const std::vector<sg::chess::core::Card> cards{ repertoire.Cards() };
        CHECK(cards.size() == 4);
        if (cards.size() == 4)
        {
            CHECK(cards[0].positionKey == START && cards[0].uci == "e2e4" && cards[0].moveId == graph.e4);
            CHECK(cards[1].positionKey == AFTER_E4_E5 && cards[1].uci == "g1f3");
            CHECK(cards[1].moveId == graph.nf3FromE5);
            CHECK(cards[2].positionKey == AFTER_E4_C5 && cards[2].moveId == graph.nf3FromC5);
            CHECK(cards[3].positionKey == E_WHITE && cards[3].uci == "f1b5" && cards[3].moveId == graph.bb5);
        }

        // The start position is reached with no move.
        const auto start{ repertoire.PathTo(START) };
        CHECK(start.has_value() && start->empty());

        // D can be reached in three moves, over E5 (added first) or over C5. The first one that is found counts.
        const auto toD{ repertoire.PathTo(D_BLACK) };
        CHECK(toD.has_value() && toD->size() == 3);
        if (toD && toD->size() == 3)
        {
            CHECK((*toD)[0].id == graph.e4 && (*toD)[1].id == graph.e5 && (*toD)[2].id == graph.nf3FromE5);
        }

        const auto toF{ repertoire.PathTo(F_BLACK) };
        CHECK(toF.has_value() && toF->size() == 5);
        CHECK(toF.has_value() && toF->back().id == graph.bb5);

        CHECK(!repertoire.PathTo("nowhere w KQkq").has_value());
    }

    void TestCycle()
    {
        Graph graph;
        Repertoire& repertoire{ graph.repertoire };

        // F leads back to the start: the search must end, and nothing is counted twice.
        Add(repertoire, F_BLACK, START, "g8f6", "Nf6", 600);

        CHECK(repertoire.Cards().size() == 4);
        CHECK(repertoire.PathTo(START)->empty());
        CHECK(repertoire.PathTo(F_BLACK)->size() == 5);
        CHECK(repertoire.PruneUnreachable(601) == 0);
    }

    void TestRemoveFollowing()
    {
        Graph graph;
        Repertoire& repertoire{ graph.repertoire };

        // Without e5 the position E5 is cut off, and so is its move Nf3. D stays: C5 leads there as well.
        CHECK(repertoire.RemoveMoveAndFollowing(graph.e5, 700) == 2);
        CHECK(repertoire.Find(graph.e5)->deleted);
        CHECK(repertoire.Find(graph.nf3FromE5)->deleted);
        CHECK(repertoire.Find(graph.nf3FromE5)->updatedAt == 700);
        CHECK(!repertoire.Find(graph.nf3FromC5)->deleted);
        CHECK(!repertoire.Find(graph.nc6)->deleted);
        CHECK(!repertoire.Find(graph.bb5)->deleted);
        CHECK(repertoire.Cards().size() == 3);
        CHECK(repertoire.UpdatedAt() == 700);

        const auto toD{ repertoire.PathTo(D_BLACK) };
        CHECK(toD.has_value() && toD->size() == 3 && (*toD)[1].id == graph.c5);

        // Without c5 as well, everything after it is cut off.
        CHECK(repertoire.RemoveMoveAndFollowing(graph.c5, 710) == 4);
        CHECK(repertoire.LiveMoveCount() == 1);
        CHECK(repertoire.Cards().size() == 1);

        // Nothing to remove.
        CHECK(repertoire.RemoveMoveAndFollowing(graph.c5, 720) == 0);
        CHECK(repertoire.RemoveMoveAndFollowing("nonsense", 720) == 0);
        CHECK(repertoire.UpdatedAt() == 710);
    }

    void TestPrune()
    {
        Graph graph;
        Repertoire& repertoire{ graph.repertoire };

        // Delete a single move: what follows stays on the list, but cannot be reached.
        CHECK(repertoire.RemoveMove(graph.e4, 800));
        CHECK(repertoire.Cards().empty());
        CHECK(repertoire.LiveMoveCount() == 6);
        CHECK(repertoire.PruneUnreachable(801) == 6);
        CHECK(repertoire.LiveMoveCount() == 0);
        CHECK(repertoire.PruneUnreachable(802) == 0);
        CHECK(repertoire.UpdatedAt() == 801);
        CHECK(repertoire.Moves().size() == 7); // nothing is thrown away
    }

    void TestRename()
    {
        Repertoire repertoire{ MakeWhite() };

        repertoire.Rename("Ruy Lopez", 900);
        CHECK(repertoire.Name() == "Ruy Lopez");
        CHECK(repertoire.UpdatedAt() == 900);
        CHECK(repertoire.CreatedAt() == 100);

        // A clock that goes back does not make the repertoire older.
        repertoire.Rename("Ruy", 50);
        CHECK(repertoire.UpdatedAt() == 900);
    }

    sg::chess::core::RepertoireMove MakeMove(const std::string& t_id, const std::string& t_from,
                                             const std::string& t_uci, const std::int64_t t_updatedAt,
                                             const bool t_deleted = false)
    {
        sg::chess::core::RepertoireMove move;
        move.id = t_id;
        move.from = t_from;
        move.to = "x b KQkq";
        move.uci = t_uci;
        move.san = t_uci;
        move.updatedAt = t_updatedAt;
        move.deleted = t_deleted;

        return move;
    }

    Repertoire Restore(std::vector<sg::chess::core::RepertoireMove> t_moves, Repertoire::RestoreReport& t_report)
    {
        return Repertoire::Restore("id1", "Name", sg::chess::core::Color::WHITE,
                                   sg::chess::core::RepertoireSource::MANUAL, 10, 20, "{\"x\":1}", {},
                                   std::move(t_moves), &t_report);
    }

    void TestRestoreChapters()
    {
        sg::chess::core::RepertoireMove move{ MakeMove("a", START, "e2e4", 5) };
        move.chapters = { 1, 7, 1, 0 };

        // A number that is not a place of the list, and a repeated one, is removed. The order stays.
        const Repertoire repertoire{ Repertoire::Restore("id1", "Name", sg::chess::core::Color::WHITE,
                                                         sg::chess::core::RepertoireSource::STUDY, 1, 2, "",
                                                         { "A", "B" }, { move }) };
        CHECK((repertoire.Chapters() == std::vector<std::string>{ "A", "B" }));
        CHECK(repertoire.Moves().size() == 1);
        CHECK((repertoire.Moves()[0].chapters == std::vector<std::size_t>{ 1, 0 }));
    }

    void TestRestore()
    {
        Repertoire::RestoreReport report;

        // Plain data comes back as it is.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 5), MakeMove("b", AFTER_E4, "e7e5", 6),
                                                   MakeMove("c", AFTER_E4, "c7c5", 7, true) },
                                                 report) };

            CHECK(repertoire.Id() == "id1");
            CHECK(repertoire.Name() == "Name");
            CHECK(repertoire.CreatedAt() == 10);
            CHECK(repertoire.UpdatedAt() == 20);
            CHECK(repertoire.Extra() == "{\"x\":1}");
            CHECK(repertoire.Moves().size() == 3);
            CHECK(repertoire.LiveMoveCount() == 2);
            CHECK(report.duplicates == 0 && report.conflicts == 0);
        }

        // Two moves with the same id: the first stays.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 5), MakeMove("a", START, "d2d4", 9) },
                                                 report) };

            CHECK(repertoire.Moves().size() == 1);
            CHECK(repertoire.Moves()[0].uci == "e2e4");
            CHECK(report.duplicates == 1 && report.conflicts == 0);
        }

        // Two devices have chosen a move for the same position: the newer one stays.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 10), MakeMove("b", START, "d2d4", 20) },
                                                 report) };

            CHECK(repertoire.Find("a")->deleted);
            CHECK(!repertoire.Find("b")->deleted);
            CHECK(repertoire.Find("a")->updatedAt == 10); // the time of the loser is not touched
            CHECK(repertoire.UsersMoveFrom(START)->id == "b");
            CHECK(report.conflicts == 1);
        }

        // The same, with the newer one first.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 30), MakeMove("b", START, "d2d4", 20) },
                                                 report) };

            CHECK(!repertoire.Find("a")->deleted);
            CHECK(repertoire.Find("b")->deleted);
        }

        // A tie: the later one in the list wins, whatever the order of the two.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 20), MakeMove("b", START, "d2d4", 20) },
                                                 report) };

            CHECK(repertoire.Find("a")->deleted);
            CHECK(!repertoire.Find("b")->deleted);
        }

        // Three in one position: exactly one stays, the newest.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 20), MakeMove("b", START, "d2d4", 40),
                                                   MakeMove("c", START, "c2c4", 30) },
                                                 report) };

            CHECK(repertoire.LiveMoveCount() == 1);
            CHECK(!repertoire.Find("b")->deleted);
            CHECK(report.conflicts == 2);
        }

        // A deleted move does not compete with a live one.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", START, "e2e4", 50, true),
                                                   MakeMove("b", START, "d2d4", 20) },
                                                 report) };

            CHECK(!repertoire.Find("b")->deleted);
            CHECK(report.conflicts == 0);
        }

        // Two live copies of the same move of the opponent (two devices added it): one stays. Other replies stay.
        {
            const Repertoire repertoire{ Restore({ MakeMove("a", AFTER_E4, "e7e5", 20),
                                                   MakeMove("b", AFTER_E4, "e7e5", 25),
                                                   MakeMove("c", AFTER_E4, "c7c5", 1) },
                                                 report) };

            CHECK(repertoire.Find("a")->deleted);
            CHECK(!repertoire.Find("b")->deleted);
            CHECK(!repertoire.Find("c")->deleted);
            CHECK(repertoire.MovesFrom(AFTER_E4).size() == 2);
            CHECK(report.conflicts == 1);
        }

        // Without a report pointer it works as well.
        const Repertoire plain{ Repertoire::Restore("id2", "", sg::chess::core::Color::BLACK,
                                                    sg::chess::core::RepertoireSource::STUDY, 0, 0, "", {}, {}) };
        CHECK(plain.Moves().empty());
        CHECK(plain.GetColor() == sg::chess::core::Color::BLACK);
    }
} // namespace

int main()
{
    TestKeys();
    TestSourceCodes();
    TestAddAndQuery();
    TestOneMovePerPosition();
    TestRevive();
    TestChapters();
    TestBlack();
    TestCardsAndPaths();
    TestCycle();
    TestRemoveFollowing();
    TestPrune();
    TestRename();
    TestRestore();
    TestRestoreChapters();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
