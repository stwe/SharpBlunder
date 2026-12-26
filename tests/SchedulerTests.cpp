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
#include <vector>
#include "Check.h"
#include "core/Repertoire.h"
#include "core/ReviewLog.h"
#include "core/Scheduler.h"

namespace
{
    constexpr const char* START{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq" };
    constexpr const char* AFTER_E4{ "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq" };

    constexpr std::int64_t DAY{ 86400 };

    // A made-up chain of positions; only the side to move matters:
    //   START -e2e4-> A -e7e5-> B -g1f3-> C -b8c6-> D -f1b5-> E -a7a6-> F -b5a4-> G
    // The user (White) moves in START, B, D and F. That makes four cards, in this order.
    constexpr const char* KEY_B{ "b w KQkq" };
    constexpr const char* KEY_D{ "d w KQkq" };
    constexpr const char* KEY_F{ "f w KQkq" };

    sg::chess::core::ReviewEvent Event(const std::int64_t t_time, const std::string& t_key, const std::string& t_uci,
                                       const bool t_correct, const std::string& t_repertoire = "r1")
    {
        return { t_time, t_repertoire, t_key, t_uci, t_correct, "dev" };
    }

    // The time at 01:00 UTC of a day.
    std::int64_t At(const std::int64_t t_day)
    {
        return t_day * DAY + 3600;
    }

    sg::chess::core::Repertoire MakeChain()
    {
        sg::chess::core::Repertoire repertoire{ "r1", "Chain", sg::chess::core::Color::WHITE,
                                                sg::chess::core::RepertoireSource::MANUAL, 1 };

        const auto add = [&repertoire](const std::string& t_from, const std::string& t_to, const std::string& t_uci)
        { repertoire.AddMove({ t_from, t_to, t_uci, t_uci, "" }, false, 1); };

        add(START, AFTER_E4, "e2e4");
        add(AFTER_E4, KEY_B, "e7e5");
        add(KEY_B, "c b KQkq", "g1f3");
        add("c b KQkq", KEY_D, "b8c6");
        add(KEY_D, "e b KQkq", "f1b5");
        add("e b KQkq", KEY_F, "a7a6");
        add(KEY_F, "g b KQkq", "b5a4");

        return repertoire;
    }

    void TestDayNumber()
    {
        using sg::chess::core::day_number;

        CHECK(day_number(0, 0) == 0);
        CHECK(day_number(86399, 0) == 0);
        CHECK(day_number(86400, 0) == 1);
        CHECK(day_number(20000 * DAY + 5, 0) == 20000);
        CHECK(day_number(-1, 0) == -1);
        CHECK(day_number(-86400, 0) == -1);
        CHECK(day_number(-86401, 0) == -2);

        // Local time: 23:00 UTC is already the next day in Germany in winter (+1 hour).
        CHECK(day_number(82800, 3600) == 1);
        CHECK(day_number(82799, 3600) == 0);
        CHECK(day_number(3599, -3600) == -1);
        CHECK(day_number(3600, -3600) == 0);
    }

    void TestProgress()
    {
        using sg::chess::core::CardState;
        using sg::chess::core::ReviewState;

        const CardState fresh{ ReviewState{}.Get("r1", START, "e2e4") };
        CHECK(fresh.isNew && fresh.stage == 0 && fresh.reviews == 0);
        CHECK(!fresh.IsDue(1000000));

        // The days (worked out by hand): 20000 +1 = 20001, +3 = 20004, +7 = 20011, +14 = 20025, +30 = 20055,
        // +90 = 20145, +90 = 20235 (the last stage stays), then a wrong answer: back to stage 1 (+1 = 20236).
        const std::vector<std::int64_t> days{ 20000, 20001, 20004, 20011, 20025, 20055, 20145 };
        const std::vector<std::int64_t> due{ 20001, 20004, 20011, 20025, 20055, 20145, 20235 };
        const std::vector<int> stages{ 1, 2, 3, 4, 5, 6, 6 };

        std::vector<sg::chess::core::ReviewEvent> events;
        for (std::size_t i{ 0 }; i < days.size(); ++i)
        {
            events.push_back(Event(At(days[i]), START, "e2e4", true));

            const CardState state{ ReviewState::FromEvents(events, 0).Get("r1", START, "e2e4") };
            CHECK(!state.isNew);
            CHECK(state.stage == stages[i]);
            CHECK(state.dueDay == due[i]);
            CHECK(state.reviews == static_cast<int>(i) + 1);
            CHECK(state.lapses == 0);
            CHECK(state.firstReview == At(20000));
            CHECK(state.firstDay == 20000);
            CHECK(state.lastReview == At(days[i]));
        }

        // Due: on the day and after it, not before.
        const CardState last{ ReviewState::FromEvents(events, 0).Get("r1", START, "e2e4") };
        CHECK(!last.IsDue(20234));
        CHECK(last.IsDue(20235));
        CHECK(last.IsDue(30000));

        // A wrong answer.
        events.push_back(Event(At(20235), START, "e2e4", false));
        const CardState wrong{ ReviewState::FromEvents(events, 0).Get("r1", START, "e2e4") };
        CHECK(wrong.stage == 1 && wrong.dueDay == 20236 && wrong.lapses == 1 && wrong.reviews == 8);
        CHECK(wrong.firstDay == 20000);

        // And up again from stage 1.
        events.push_back(Event(At(20236), START, "e2e4", true));
        const CardState again{ ReviewState::FromEvents(events, 0).Get("r1", START, "e2e4") };
        CHECK(again.stage == 2 && again.dueDay == 20239 && again.lapses == 1);

        // A new card that is answered wrong starts at stage 1, too.
        const CardState first{ ReviewState::FromEvents({ Event(At(500), KEY_B, "g1f3", false) }, 0)
                                   .Get("r1", KEY_B, "g1f3") };
        CHECK(first.stage == 1 && first.dueDay == 501 && first.lapses == 1 && first.reviews == 1);
    }

    void TestCardsAreSeparate()
    {
        using sg::chess::core::ReviewState;

        const ReviewState state{ ReviewState::FromEvents({ Event(At(100), START, "e2e4", true),
                                                           Event(At(100), START, "e2e4", true, "r2"),
                                                           Event(At(100), START, "d2d4", false) },
                                                         0) };

        // The same position with another move, and the same card in another repertoire, are other cards.
        CHECK(state.Get("r1", START, "e2e4").stage == 1);
        CHECK(state.Get("r1", START, "d2d4").stage == 1 && state.Get("r1", START, "d2d4").lapses == 1);
        CHECK(state.Get("r2", START, "e2e4").stage == 1);
        CHECK(state.Get("r2", START, "d2d4").isNew);
        CHECK(state.Get("r3", START, "e2e4").isNew);
        CHECK(state.Get("r1", AFTER_E4, "e2e4").isNew);

        // Only the card that was answered twice goes up.
        const ReviewState twice{ ReviewState::FromEvents({ Event(At(100), START, "e2e4", true),
                                                           Event(At(101), START, "d2d4", true),
                                                           Event(At(101), START, "e2e4", true) },
                                                         0) };
        CHECK(twice.Get("r1", START, "e2e4").stage == 2);
        CHECK(twice.Get("r1", START, "d2d4").stage == 1);
    }

    void TestOffset()
    {
        using sg::chess::core::ReviewState;

        // 23:00 UTC on day 20000. Local time (+1 hour) it is the next day, so the card is due a day later.
        const sg::chess::core::ReviewEvent late{ Event(20000 * DAY + 82800, START, "e2e4", true) };

        CHECK(ReviewState::FromEvents({ late }, 0).Get("r1", START, "e2e4").dueDay == 20001);
        CHECK(ReviewState::FromEvents({ late }, 3600).Get("r1", START, "e2e4").dueDay == 20002);
        CHECK(ReviewState::FromEvents({ late }, 3600).Get("r1", START, "e2e4").firstDay == 20001);
    }

    void TestAdd()
    {
        using sg::chess::core::ReviewState;

        const std::vector<sg::chess::core::ReviewEvent> events{ Event(At(10), START, "e2e4", true),
                                                                Event(At(11), START, "e2e4", false),
                                                                Event(At(12), START, "e2e4", true) };

        ReviewState built;
        for (const sg::chess::core::ReviewEvent& event : events)
        {
            built.Add(event, 0);
        }

        const sg::chess::core::CardState a{ built.Get("r1", START, "e2e4") };
        const sg::chess::core::CardState b{ ReviewState::FromEvents(events, 0).Get("r1", START, "e2e4") };

        CHECK(a.stage == 2 && a.stage == b.stage);
        CHECK(a.dueDay == 12 + 3 && a.dueDay == b.dueDay);
        CHECK(a.lapses == 1 && a.reviews == 3);
    }

    void TestCounts()
    {
        using sg::chess::core::ReviewState;

        const sg::chess::core::Repertoire repertoire{ MakeChain() };
        CHECK(repertoire.Cards().size() == 4);

        // Today is day 102. START: answered once on day 100 (due on 101). B: answered on 100 and 101 (due 104).
        // D: answered wrong on day 90 (due 91). F: never answered.
        const ReviewState real{ ReviewState::FromEvents({ Event(At(90), KEY_D, "f1b5", false),
                                                          Event(At(100), START, "e2e4", true),
                                                          Event(At(100), KEY_B, "g1f3", true),
                                                          Event(At(101), KEY_B, "g1f3", true) },
                                                        0) };

        const sg::chess::core::CardCounts counts{ sg::chess::core::count_cards(repertoire, real, 102) };
        CHECK(counts.fresh == 1);
        CHECK(counts.due == 2);
        CHECK(counts.learned == 1);

        // On day 104 B is due as well, on day 100 nothing but D (late) is due.
        const sg::chess::core::CardCounts later{ sg::chess::core::count_cards(repertoire, real, 104) };
        CHECK(later.fresh == 1 && later.due == 3 && later.learned == 0);
        const sg::chess::core::CardCounts earlier{ sg::chess::core::count_cards(repertoire, real, 100) };
        CHECK(earlier.fresh == 1 && earlier.due == 1 && earlier.learned == 2);

        // Without any answer all cards are new. An empty repertoire has no cards.
        const sg::chess::core::CardCounts none{ sg::chess::core::count_cards(repertoire, ReviewState{}, 102) };
        CHECK(none.fresh == 4 && none.due == 0 && none.learned == 0);
        const sg::chess::core::Repertoire empty{ "e", "", sg::chess::core::Color::WHITE,
                                                 sg::chess::core::RepertoireSource::MANUAL, 1 };
        CHECK(sg::chess::core::count_cards(empty, ReviewState{}, 102).fresh == 0);

        // A card whose move was changed is new again: the answers belong to the old move.
        const ReviewState changed{ ReviewState::FromEvents({ Event(At(100), START, "d2d4", true) }, 0) };
        CHECK(sg::chess::core::count_cards(repertoire, changed, 102).fresh == 4);
    }

    void TestQueue()
    {
        using sg::chess::core::ReviewState;

        const sg::chess::core::Repertoire repertoire{ MakeChain() };

        const ReviewState state{ ReviewState::FromEvents({ Event(At(90), KEY_D, "f1b5", false),
                                                           Event(At(100), START, "e2e4", true),
                                                           Event(At(100), KEY_B, "g1f3", true),
                                                           Event(At(101), KEY_B, "g1f3", true) },
                                                         0) };

        // Due: D (since day 91) before START (since day 101), although START comes first in the repertoire.
        const sg::chess::core::TrainingQueue queue{ sg::chess::core::build_queue(repertoire, state, 102, 10) };
        CHECK(queue.due.size() == 2);
        CHECK(queue.due.size() == 2 && queue.due[0].uci == "f1b5" && queue.due[1].uci == "e2e4");
        CHECK(queue.fresh.size() == 1 && queue.fresh[0].positionKey == KEY_F && queue.fresh[0].uci == "b5a4");

        // The limit does not touch the due cards.
        const sg::chess::core::TrainingQueue none{ sg::chess::core::build_queue(repertoire, state, 102, 0) };
        CHECK(none.due.size() == 2 && none.fresh.empty());
        CHECK(sg::chess::core::build_queue(repertoire, state, 102, -5).fresh.empty());
    }

    void TestPracticeQueue()
    {
        using sg::chess::core::ReviewState;

        const sg::chess::core::Repertoire repertoire{ MakeChain() };
        const auto queue = [&repertoire](const ReviewState& t_state, const std::int64_t t_day, const int t_limit)
        { return sg::chess::core::build_practice_queue(repertoire, t_state, t_day, t_limit); };

        // While the day has something to do, it is the normal queue.
        CHECK(queue(ReviewState{}, 200, 1).fresh.size() == 1);

        CHECK(queue(ReviewState{}, 200, -5).fresh.empty());

        // One card begun and a limit of two: one is left for today, not a whole portion.
        ReviewState one;
        one.Add({ 200 * 86400, repertoire.Id(), START, "e2e4", true, "device" }, 0);
        CHECK(queue(one, 200, 2).fresh.size() == 1);

        // Two cards begun today reach a limit of two: the next portion comes all the same.
        ReviewState state;
        for (const sg::chess::core::Card& card : sg::chess::core::build_queue(repertoire, state, 200, 2).fresh)
        {
            state.Add({ 200 * 86400, repertoire.Id(), card.positionKey, card.uci, true, "device" }, 0);
        }

        CHECK(sg::chess::core::build_queue(repertoire, state, 200, 2).fresh.empty());
        CHECK(queue(state, 200, 2).fresh.size() == 2);
        CHECK(queue(state, 200, 1).fresh.size() == 1);
        CHECK(queue(state, 200, 9).fresh.size() == 2);
        CHECK(queue(state, 200, 0).fresh.empty());

        // The next day the two cards are due, and they and the portion of the day come as usual.
        CHECK(queue(state, 201, 1).due.size() == 2);
        CHECK(queue(state, 201, 1).fresh.size() == 1);

        // With due cards and a used up limit, only the due ones come: no extra portion.
        CHECK(queue(state, 201, 0).fresh.empty());
        for (const sg::chess::core::Card& card : queue(state, 201, 1).fresh)
        {
            state.Add({ 201 * 86400, repertoire.Id(), card.positionKey, card.uci, true, "device" }, 0);
        }

        CHECK(queue(state, 201, 1).due.size() == 2);
        CHECK(queue(state, 201, 1).fresh.empty());
    }

    void TestNewCardLimit()
    {
        using sg::chess::core::ReviewState;

        const sg::chess::core::Repertoire repertoire{ MakeChain() };

        // Four new cards: the first ones in the order of the repertoire are chosen.
        const auto fresh = [&repertoire](const ReviewState& t_state, const int t_limit)
        { return sg::chess::core::build_queue(repertoire, t_state, 200, t_limit).fresh; };

        CHECK(fresh(ReviewState{}, 2).size() == 2);
        CHECK(fresh(ReviewState{}, 2)[0].uci == "e2e4" && fresh(ReviewState{}, 2)[1].uci == "g1f3");
        CHECK(fresh(ReviewState{}, 4).size() == 4);
        CHECK(fresh(ReviewState{}, 100).size() == 4);
        CHECK(fresh(ReviewState{}, 0).empty());

        // START was started today: it is no new card any more and counts against the limit.
        const ReviewState startedToday{ ReviewState::FromEvents({ Event(At(200), START, "e2e4", true) }, 0) };
        CHECK(fresh(startedToday, 2).size() == 1);
        CHECK(fresh(startedToday, 2).size() == 1 && fresh(startedToday, 2)[0].uci == "g1f3");
        CHECK(fresh(startedToday, 1).empty());
        CHECK(fresh(startedToday, 3).size() == 2);

        // A card that was started yesterday does not count.
        const ReviewState yesterday{ ReviewState::FromEvents({ Event(At(199), START, "e2e4", true) }, 0) };
        CHECK(fresh(yesterday, 2).size() == 2);
        CHECK(fresh(yesterday, 2)[0].uci == "g1f3");

        // The first answer counts, not the last: a card that was started yesterday and repeated today.
        const ReviewState repeated{ ReviewState::FromEvents({ Event(At(199), START, "e2e4", false),
                                                              Event(At(200), START, "e2e4", true) },
                                                            0) };
        CHECK(fresh(repeated, 1).size() == 1);
    }

    void TestNewCardLimitIsGlobal()
    {
        using sg::chess::core::ReviewState;

        const sg::chess::core::Repertoire repertoire{ MakeChain() };

        // Two cards were started today in another repertoire: they count against the limit of this one.
        const ReviewState other{ ReviewState::FromEvents({ Event(At(200), START, "e2e4", true, "r2"),
                                                           Event(At(200), KEY_B, "g1f3", true, "r2") },
                                                         0) };

        CHECK(other.StartedOn(200) == 2);
        CHECK(other.StartedOn(199) == 0);
        CHECK(other.StartedOn(201) == 0);

        CHECK(sg::chess::core::new_cards_left(other, 200, 5) == 3);
        CHECK(sg::chess::core::new_cards_left(other, 200, 2) == 0);
        CHECK(sg::chess::core::new_cards_left(other, 200, 1) == 0); // more started than allowed: not negative
        CHECK(sg::chess::core::new_cards_left(other, 200, 0) == 0);
        CHECK(sg::chess::core::new_cards_left(other, 200, -3) == 0);
        CHECK(sg::chess::core::new_cards_left(other, 201, 5) == 5);

        CHECK(sg::chess::core::build_queue(repertoire, other, 200, 3).fresh.size() == 1);
        CHECK(sg::chess::core::build_queue(repertoire, other, 200, 2).fresh.empty());
        CHECK(sg::chess::core::build_queue(repertoire, other, 200, 10).fresh.size() == 4);
        CHECK(sg::chess::core::build_queue(repertoire, other, 201, 3).fresh.size() == 3);

        // A card of this repertoire and a card of another one count together, and a card is counted once, however
        // often it is answered.
        const ReviewState both{ ReviewState::FromEvents({ Event(At(200), START, "e2e4", true, "r2"),
                                                          Event(At(200), START, "e2e4", false, "r2"),
                                                          Event(At(200), START, "e2e4", true) },
                                                        0) };
        CHECK(both.StartedOn(200) == 2);
        CHECK(sg::chess::core::build_queue(repertoire, both, 200, 3).fresh.size() == 1);

        // A card that is not in any repertoire (its move was changed) still counts: it was learned today.
        const ReviewState gone{ ReviewState::FromEvents({ Event(At(200), START, "d2d4", true) }, 0) };
        CHECK(sg::chess::core::build_queue(repertoire, gone, 200, 2).fresh.size() == 1);

        // The state that is updated while the user trains shrinks the allowance with every new card.
        ReviewState training;
        CHECK(sg::chess::core::new_cards_left(training, 200, 2) == 2);
        training.Add(Event(At(200), START, "e2e4", true), 0);
        CHECK(sg::chess::core::new_cards_left(training, 200, 2) == 1);
        training.Add(Event(At(200), START, "e2e4", false), 0);
        CHECK(sg::chess::core::new_cards_left(training, 200, 2) == 1);
        training.Add(Event(At(200), KEY_B, "g1f3", true, "r2"), 0);
        CHECK(sg::chess::core::new_cards_left(training, 200, 2) == 0);
    }
} // namespace

int main()
{
    TestDayNumber();
    TestProgress();
    TestCardsAreSeparate();
    TestOffset();
    TestAdd();
    TestCounts();
    TestQueue();
    TestPracticeQueue();
    TestNewCardLimit();
    TestNewCardLimitIsGlobal();

    if (sg::chess::tests::failures() != 0)
    {
        std::cerr << sg::chess::tests::failures() << " check(s) failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "All checks passed\n";

    return EXIT_SUCCESS;
}
