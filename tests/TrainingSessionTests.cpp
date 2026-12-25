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
#include <string>
#include "Check.h"
#include "core/TrainingSession.h"

namespace
{
    using Session = sg::chess::core::TrainingSession;

    // The session only looks at the moves of the cards, so the cards can be made up.
    sg::chess::core::Card Make(const std::string& t_uci)
    {
        return { "position " + t_uci, t_uci, "id " + t_uci };
    }

    void TestEmpty()
    {
        Session session{ {} };
        CHECK(session.IsDone());
        CHECK(!session.ShowsAnswer());
        CHECK(!session.IsNewCard());
        CHECK(session.Remaining() == 0);

        const auto answer{ session.Play("e2e4") };
        CHECK(!answer.correct);
        CHECK(!answer.log.has_value());
    }

    void TestDueCorrect()
    {
        Session session{ { { Make("a"), Make("b") }, {} } };
        CHECK(session.Remaining() == 2);
        CHECK(session.Current().uci == "a");
        CHECK(!session.ShowsAnswer());
        CHECK(!session.IsNewCard());

        const auto answer{ session.Play("a") };
        CHECK(answer.correct);
        CHECK(answer.log == true);
        CHECK(session.Current().uci == "b");
        CHECK(session.Play("b").log == true);
        CHECK(session.IsDone());
        CHECK(session.GetSummary().correct == 2);
        CHECK(session.GetSummary().wrong == 0);
        CHECK(session.GetSummary().learned == 0);
    }

    void TestDueWrong()
    {
        Session session{ { { Make("a"), Make("b"), Make("c"), Make("d") }, {} } };

        const auto wrong{ session.Play("x") };
        CHECK(!wrong.correct);
        CHECK(wrong.log == false);
        CHECK(session.ShowsAnswer());
        CHECK(session.Current().uci == "a");

        // While the move is shown, another move changes nothing.
        const auto again{ session.Play("x") };
        CHECK(!again.correct);
        CHECK(!again.log.has_value());
        CHECK(session.ShowsAnswer());
        CHECK(session.Current().uci == "a");

        const auto shown{ session.Play("a") };
        CHECK(shown.correct);
        CHECK(!shown.log.has_value());

        // It comes back after two other cards.
        CHECK(session.Remaining() == 4);
        CHECK(session.Current().uci == "b");
        CHECK(!session.ShowsAnswer());
        session.Play("b");
        CHECK(session.Current().uci == "c");
        session.Play("c");
        CHECK(session.Current().uci == "a");
        CHECK(!session.ShowsAnswer());

        // Wrong once more: shown again, not logged again.
        const auto second{ session.Play("x") };
        CHECK(!second.log.has_value());
        CHECK(session.ShowsAnswer());
        session.Play("a");
        CHECK(session.Current().uci == "d");
        session.Play("d");

        const auto found{ session.Play("a") };
        CHECK(found.correct);
        CHECK(!found.log.has_value());
        CHECK(session.IsDone());
        CHECK(session.GetSummary().correct == 3);
        CHECK(session.GetSummary().wrong == 1);
    }

    void TestNewCard()
    {
        Session session{ { {}, { Make("a"), Make("b"), Make("c") } } };
        CHECK(session.ShowsAnswer());
        CHECK(session.IsNewCard());

        const auto shown{ session.Play("a") };
        CHECK(shown.correct);
        CHECK(!shown.log.has_value());

        CHECK(session.Current().uci == "b");
        session.Play("b");
        CHECK(session.Current().uci == "c");
        session.Play("c");

        CHECK(session.Current().uci == "a");
        CHECK(!session.ShowsAnswer());
        CHECK(session.IsNewCard());
        CHECK(session.Play("a").log == true);
        CHECK(session.GetSummary().learned == 1);
        CHECK(session.GetSummary().correct == 1);
        CHECK(session.Remaining() == 2);
    }

    void TestNewCardForgotten()
    {
        // A single card is asked at once.
        Session session{ { {}, { Make("a") } } };
        session.Play("a");
        CHECK(!session.ShowsAnswer());

        CHECK(session.Play("x").log == false);
        CHECK(session.ShowsAnswer());
        session.Play("a");
        CHECK(!session.ShowsAnswer());

        const auto found{ session.Play("a") };
        CHECK(!found.log.has_value());
        CHECK(session.IsDone());
        CHECK(session.GetSummary().learned == 1);
        CHECK(session.GetSummary().wrong == 1);
        CHECK(session.GetSummary().correct == 0);
    }

    void TestDueBeforeNew()
    {
        Session session{ { { Make("due") }, { Make("new") } } };
        CHECK(session.Current().uci == "due");
        session.Play("due");
        CHECK(session.Current().uci == "new");
        CHECK(session.ShowsAnswer());
    }
}

int main()
{
    TestEmpty();
    TestDueCorrect();
    TestDueWrong();
    TestNewCard();
    TestNewCardForgotten();
    TestDueBeforeNew();

    if (sg::chess::tests::failures() > 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";

        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
