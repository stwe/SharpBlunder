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
#include "Check.h"
#include "core/RepertoireDraft.h"

namespace
{
    // Position keys: the first three fields of the FEN, written out by hand.
    constexpr const char* START{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_E4{ "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_D4{ "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq" };
    constexpr const char* AFTER_E4_E5{ "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq" };

    using Draft = sg::chess::core::RepertoireDraft;
    using AddStatus = sg::chess::core::Repertoire::AddStatus;

    sg::chess::core::Repertoire::NewMove E4()
    {
        return { START, AFTER_E4, "e2e4", "e4", {} };
    }

    sg::chess::core::Repertoire::NewMove E5()
    {
        return { AFTER_E4, AFTER_E4_E5, "e7e5", "e5", {} };
    }

    sg::chess::core::Repertoire::NewMove D4()
    {
        return { START, AFTER_D4, "d2d4", "d4", {} };
    }

    sg::chess::core::Repertoire Empty()
    {
        return { "id-1", "White", sg::chess::core::Color::WHITE, sg::chess::core::RepertoireSource::MANUAL, 100 };
    }

    // A repertoire as it comes from a file: one move.
    sg::chess::core::Repertoire Stored()
    {
        sg::chess::core::Repertoire repertoire{ Empty() };
        repertoire.AddMove(E4(), false, 150);

        return repertoire;
    }

    void TestNewAndClean()
    {
        Draft fresh{ Empty(), true };
        CHECK(fresh.IsNew());
        CHECK(!fresh.HasChanges());
        CHECK(!fresh.Undo().has_value());

        fresh.Discard();
        CHECK(fresh.IsNew());
        CHECK(fresh.Get().Id() == "id-1");

        const Draft stored{ Stored(), false };
        CHECK(!stored.IsNew());
        CHECK(!stored.HasChanges());
        CHECK(stored.Get().LiveMoveCount() == 1);
    }

    void TestAddAndUndo()
    {
        Draft draft{ Stored(), false };

        const auto added{ draft.AddMove(E5(), false, 200, { "e2e4" }) };
        CHECK(added.status == AddStatus::ADDED);
        CHECK(draft.HasChanges());
        CHECK(draft.Get().LiveMoveCount() == 2);
        CHECK(draft.Get().UpdatedAt() == 200);

        const auto line{ draft.Undo() };
        CHECK(line.has_value());
        CHECK(*line == Draft::Line{ "e2e4" });
        CHECK(!draft.HasChanges());
        CHECK(draft.Get().LiveMoveCount() == 1);
        CHECK(draft.Get().UpdatedAt() == 150);
        // The move was never saved, so not even a deleted move stays.
        CHECK(draft.Get().Moves().size() == 1);
        CHECK(draft.Get().Find(added.moveId) == nullptr);
    }

    void TestNoStepWithoutChange()
    {
        Draft draft{ Stored(), false };

        CHECK(draft.AddMove(E4(), false, 200, {}).status == AddStatus::EXISTS);
        CHECK(!draft.HasChanges());

        // Not even a chapter is added to a move that is there.
        auto withChapter{ E4() };
        withChapter.chapter = "One";
        CHECK(draft.AddMove(withChapter, false, 200, {}).status == AddStatus::EXISTS);
        CHECK(draft.Get().Chapters().empty());

        const auto conflict{ draft.AddMove(D4(), false, 200, {}) };
        CHECK(conflict.status == AddStatus::CONFLICT);
        CHECK(draft.Get().Find(conflict.moveId) != nullptr);
        CHECK(!draft.HasChanges());

        CHECK(draft.RemoveMoveAndFollowing("no-such-id", 200, {}) == 0);
        CHECK(!draft.HasChanges());
    }

    void TestReplaceAndRemove()
    {
        Draft draft{ Stored(), false };
        draft.AddMove(E5(), false, 200, { "e2e4" });

        CHECK(draft.AddMove(D4(), true, 300, {}).status == AddStatus::REPLACED);
        CHECK(draft.Get().UsersMoveFrom(START)->uci == "d2d4");

        CHECK(draft.Undo() == Draft::Line{});
        CHECK(draft.Get().UsersMoveFrom(START)->uci == "e2e4");
        CHECK(draft.Get().LiveMoveCount() == 2);

        const std::string e4{ draft.Get().UsersMoveFrom(START)->id };
        CHECK(draft.RemoveMoveAndFollowing(e4, 400, { "a", "b" }) == 2);
        CHECK(draft.Get().LiveMoveCount() == 0);

        CHECK((draft.Undo() == Draft::Line{ "a", "b" }));
        CHECK(draft.Get().LiveMoveCount() == 2);

        // The first change is still there, with its own line.
        CHECK(draft.Undo() == Draft::Line{ "e2e4" });
        CHECK(!draft.Undo().has_value());
        CHECK(draft.Get().LiveMoveCount() == 1);
    }

    void TestDiscard()
    {
        Draft draft{ Stored(), false };
        draft.AddMove(E5(), false, 200, {});
        draft.AddMove(D4(), true, 300, {});

        draft.Discard();
        CHECK(!draft.HasChanges());
        CHECK(!draft.Undo().has_value());
        CHECK(draft.Get().Moves().size() == 1);
        CHECK(draft.Get().UsersMoveFrom(START)->uci == "e2e4");
        CHECK(draft.Get().UpdatedAt() == 150);
    }

    void TestSaved()
    {
        Draft draft{ Empty(), true };
        draft.AddMove(E4(), false, 200, {});

        draft.MarkSaved();
        CHECK(!draft.IsNew());
        CHECK(!draft.HasChanges());
        CHECK(!draft.Undo().has_value());
        CHECK(draft.Get().LiveMoveCount() == 1);

        // Discard goes back to what was saved, not further.
        draft.AddMove(E5(), false, 300, {});
        draft.Discard();
        CHECK(draft.Get().LiveMoveCount() == 1);

        // A saved move that is deleted keeps its mark.
        const std::string e4{ draft.Get().UsersMoveFrom(START)->id };
        draft.RemoveMoveAndFollowing(e4, 400, {});
        CHECK(draft.Get().Find(e4) != nullptr);
        CHECK(draft.Get().Find(e4)->deleted);
    }
}

int main()
{
    TestNewAndClean();
    TestAddAndUndo();
    TestNoStepWithoutChange();
    TestReplaceAndRemove();
    TestDiscard();
    TestSaved();

    if (sg::chess::tests::failures() > 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";

        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
