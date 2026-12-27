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
#include "Check.h"
#include "FakeRules.h"
#include "core/GameBaseline.h"
#include "core/Move.h"

namespace
{
    sg::chess::core::Move Uci(const char* t_uci)
    {
        return *sg::chess::core::Move::FromUci(t_uci);
    }

    void TestMovesAndComments()
    {
        sg::chess::tests::FakeRules rules;
        sg::chess::core::GameState game{ rules };
        sg::chess::core::PgnHeaders headers{ sg::chess::core::PgnHeaders::MakeDefault("2026.12.27") };
        sg::chess::core::GameBaseline baseline;

        // Nothing on the board: nothing to lose, also without a saved state and with changed tags.
        CHECK(!baseline.HasUnsavedWork(game, headers));
        headers.Set("White", "Someone");
        CHECK(!baseline.HasUnsavedWork(game, headers));

        // A comment on the game alone is work.
        game.SetAnnotation(0, { "about the game", "", {} });
        CHECK(baseline.HasUnsavedWork(game, headers));
        baseline.Set(game, headers);
        CHECK(!baseline.HasUnsavedWork(game, headers));

        CHECK(game.Play(Uci("e2e4")));
        CHECK(baseline.HasUnsavedWork(game, headers));
        baseline.Set(game, headers);
        CHECK(!baseline.HasUnsavedWork(game, headers));

        // Going back and forth changes nothing.
        game.GoToStart();
        CHECK(!baseline.HasUnsavedWork(game, headers));

        // A variation, a comment on a move and a tag are changes.
        CHECK(game.Play(Uci("d2d4")));
        CHECK(baseline.HasUnsavedWork(game, headers));
        baseline.Set(game, headers);
        game.SetAnnotation(game.CurrentId(), { "a comment", "", {} });
        CHECK(baseline.HasUnsavedWork(game, headers));
        baseline.Set(game, headers);
        headers.Set("White", "Another");
        CHECK(baseline.HasUnsavedWork(game, headers));
    }

    void TestOpeningTagsDoNotCount()
    {
        sg::chess::tests::FakeRules rules;
        sg::chess::core::GameState game{ rules };
        sg::chess::core::PgnHeaders headers{ sg::chess::core::PgnHeaders::MakeDefault("2026.12.27") };
        sg::chess::core::GameBaseline baseline;

        // A move is work, even if nothing was ever saved and there is no comment.
        CHECK(game.Play(Uci("e2e4")));
        CHECK(baseline.HasUnsavedWork(game, headers));
        baseline.Set(game, headers);

        headers.Set("ECO", "B00");
        headers.Set("Opening", "King's Pawn Game");
        headers.Set("Variation", "v");
        headers.Set("SubVariation", "s");
        CHECK(!baseline.HasUnsavedWork(game, headers));
    }
}

int main()
{
    TestMovesAndComments();
    TestOpeningTagsDoNotCount();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";

        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
