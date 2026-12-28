#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <romanian_whist/strategies/reckoner/ChoiceLabels.h>

#include <array>
#include <cstddef>
#include <optional>
#include <random>
#include <vector>

using namespace romanian_whist::reckoner;
using Catch::Approx;

// These cases run on plain numbers, with no simulation, so every compiler gives the same answers.
// The points are chosen to be exact in a float, so that a limit is tested from both sides.

namespace
{
constexpr bool streak = true;
constexpr bool noStreak = false;

// A choice for a bid of 2, whose points are read on a scale of 8 (10 with a streak at stake: 18).
ChoiceEstimate choice(float points, float madeShare, bool alwaysMade = false, int bid = 2)
{
    return { points, points, madeShare, alwaysMade, bid };
}

std::vector<ChoiceLabel> labels(const std::vector<ChoiceEstimate>& choices, float margin = 0.0f,
                                bool streakAtStake = noStreak)
{
    return labelChoices(choices, margin, streakAtStake);
}

// The choices replayPlayable() replays, in order, when a replay gives choice i the estimate
// `after[i]`.
std::vector<std::size_t> replaysOf(std::vector<ChoiceEstimate> choices, std::vector<bool> replayed,
                                   const LabelPercentages& percentages,
                                   const std::vector<ChoiceEstimate>& after)
{
    std::vector<std::size_t> calls;
    replayPlayable(choices, replayed, percentages, 0.0f, noStreak, [&](std::size_t i)
    {
        calls.push_back(i);
        choices[i] = after[i];
    });

    return calls;
}

using L = ChoiceLabel;
} // namespace

TEST_CASE("labelChoices: the labels run from wrong to always right", "[reckoner][labels]")
{
    STATIC_REQUIRE(L::Wrong < L::ProbablyBad);
    STATIC_REQUIRE(L::ProbablyBad < L::Arguable);
    STATIC_REQUIRE(L::Arguable < L::ReasonablyGood);
    STATIC_REQUIRE(L::ReasonablyGood < L::Best);
    STATIC_REQUIRE(L::Best < L::AlwaysRight);
}

TEST_CASE("labelChoices: the labels by how far a choice is behind the best", "[reckoner][labels]")
{
    // The best choice makes the bid in 90% of the deals. The others are 0.5 points, 2 points,
    // 4 points and 6 points behind it, that is 6%, 25%, 50% and 75% of the scale.
    const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f), choice(9.5f, 0.9f),
                                                  choice(8.0f, 0.9f), choice(6.0f, 0.9f),
                                                  choice(4.0f, 0.9f) };

    REQUIRE(labels(choices)
            == std::vector<ChoiceLabel>{ L::Best, L::ReasonablyGood, L::Arguable, L::ProbablyBad,
                                         L::ProbablyBad });
}

TEST_CASE("labelChoices: a choice that is always made is always right", "[reckoner][labels]")
{
    SECTION("whatever its points")
    {
        const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f),
                                                      choice(7.0f, 1.0f, true) };

        REQUIRE(labels(choices) == std::vector<ChoiceLabel>{ L::Best, L::AlwaysRight });
    }

    SECTION("and the others are still read against the best choice")
    {
        const std::vector<ChoiceEstimate> choices = { choice(8.0f, 1.0f, true), choice(7.0f, 0.9f),
                                                      choice(5.0f, 0.9f) };

        // 1 point behind the best is 12.5% of the scale, and 3 points are 37.5%.
        REQUIRE(labels(choices)
                == std::vector<ChoiceLabel>{ L::AlwaysRight, L::ReasonablyGood, L::Arguable });
    }
}

TEST_CASE("labelChoices: a choice is wrong when it is made in under 2% of the deals and another "
          "in at least 10%",
          "[reckoner][labels]")
{
    SECTION("2% is not under 2%")
    {
        REQUIRE(labels({ choice(10.0f, 0.5f), choice(10.0f, 0.02f) })
                == std::vector<ChoiceLabel>{ L::Best, L::Best });
    }

    SECTION("just under 2% is wrong")
    {
        REQUIRE(labels({ choice(10.0f, 0.5f), choice(10.0f, 0.019f) })
                == std::vector<ChoiceLabel>{ L::Best, L::Wrong });
    }

    SECTION("10% for the other choice is enough")
    {
        REQUIRE(labels({ choice(10.0f, 0.1f), choice(10.0f, 0.0f) })
                == std::vector<ChoiceLabel>{ L::Best, L::Wrong });
    }

    SECTION("just under 10% is not")
    {
        REQUIRE(labels({ choice(10.0f, 0.099f), choice(10.0f, 0.0f) })
                == std::vector<ChoiceLabel>{ L::Best, L::Best });
    }

    SECTION("a wrong choice is never the best, however many points it has")
    {
        const std::vector<ChoiceEstimate> choices = { choice(12.0f, 0.0f), choice(7.0f, 0.5f),
                                                      choice(6.0f, 0.5f) };

        REQUIRE(labels(choices)
                == std::vector<ChoiceLabel>{ L::Wrong, L::Best, L::ReasonablyGood });
    }
}

TEST_CASE("labelChoices: a bid that is lost whatever the choice is read by its points",
          "[reckoner][labels]")
{
    // Nobody makes the bid, so nothing is wrong and no choice is bad for being made less often.
    const std::vector<ChoiceEstimate> choices = { choice(-1.0f, 0.0f), choice(-2.0f, 0.0f),
                                                  choice(-4.0f, 0.0f), choice(-8.0f, 0.0f) };

    REQUIRE(labels(choices)
            == std::vector<ChoiceLabel>{ L::Best, L::ReasonablyGood, L::Arguable, L::ProbablyBad });
}

TEST_CASE("labelChoices: the margin around the best choice is best too", "[reckoner][labels]")
{
    const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f), choice(9.75f, 0.9f),
                                                  choice(9.5f, 0.9f) };

    SECTION("a choice exactly a margin behind is best")
    {
        REQUIRE(labels(choices, 0.25f)
                == std::vector<ChoiceLabel>{ L::Best, L::Best, L::ReasonablyGood });
    }

    SECTION("a choice a little more behind is not")
    {
        REQUIRE(labels(choices, 0.2f)
                == std::vector<ChoiceLabel>{ L::Best, L::ReasonablyGood, L::ReasonablyGood });
    }
}

TEST_CASE("labelChoices: the limits of the gap, from both sides", "[reckoner][labels]")
{
    // On a scale of 8, 15% is 8 * 0.15f points and 40% is 8 * 0.4f, which are exact in a float, so
    // a gap of just that size is on the limit. The other choice has no points, so the gap is the
    // best choice's points.
    const auto behind = [](float gap)
    {
        return labels({ choice(gap, 0.9f), choice(0.0f, 0.9f) }).back();
    };

    CHECK(behind(8.0f * 0.15f) == L::ReasonablyGood);
    CHECK(behind(1.25f) == L::Arguable);
    CHECK(behind(8.0f * 0.4f) == L::Arguable);
    CHECK(behind(3.25f) == L::ProbablyBad);
}

TEST_CASE("labelChoices: the limit of how often the bid is made, from both sides",
          "[reckoner][labels]")
{
    // One point behind is reasonably good, unless the choice makes the bid in under 60% of the
    // deals the best one does. The best one makes it in half of them, and 60% of that is 0.3.
    const auto madeIn = [](float share)
    {
        return labels({ choice(10.0f, 0.5f), choice(9.0f, share) }).back();
    };

    CHECK(madeIn(0.3f) == L::ReasonablyGood);
    CHECK(madeIn(0.29f) == L::ProbablyBad);

    // The limit is on the share, whatever the gap: a choice within the margin stays best.
    CHECK(labels({ choice(10.0f, 0.5f), choice(9.75f, 0.1f) }, 0.25f).back() == L::Best);
}

TEST_CASE("labelChoices: the scale is the best choice's bid, and a streak at stake adds the bonus",
          "[reckoner][labels]")
{
    SECTION("a bid of 3 gives a scale of 9, whichever bid the other choice is for")
    {
        // 1.3 points are 14.4% of 9, but would be 21.7% of 6.
        const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f, false, 3),
                                                      choice(8.7f, 0.9f, false, 0) };

        REQUIRE(labels(choices) == std::vector<ChoiceLabel>{ L::Best, L::ReasonablyGood });
    }

    SECTION("a bid of 0 gives a scale of 6")
    {
        // 0.9 points are 15% of 6, and 1 point is 16.7%.
        CHECK(labels({ choice(10.0f, 0.9f, false, 0), choice(9.0f, 0.9f, false, 0) }).back()
              == L::Arguable);
        CHECK(labels({ choice(10.0f, 0.9f, false, 0), choice(9.2f, 0.9f, false, 0) }).back()
              == L::ReasonablyGood);
    }

    SECTION("a streak at stake makes a scale of 18, so the same points are behind by less")
    {
        // 2.5 points are 31% of 8 but 14% of 18; 5 points are 62% of 8 but 28% of 18.
        const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f), choice(7.5f, 0.9f),
                                                      choice(5.0f, 0.9f) };

        CHECK(labels(choices, 0.0f, noStreak)
              == std::vector<ChoiceLabel>{ L::Best, L::Arguable, L::ProbablyBad });
        CHECK(labels(choices, 0.0f, streak)
              == std::vector<ChoiceLabel>{ L::Best, L::ReasonablyGood, L::Arguable });
    }
}

TEST_CASE("labelChoices: choices with no weight behind them", "[reckoner][labels]")
{
    // A tally with no deals, or deals that all weigh 0, says nothing: no choice is always right,
    // none is wrong, and all are as good as each other.
    DealTally none;

    DealTally weightless;
    weightless.add(0.0f, 6.0f, 6.0f, true);
    weightless.add(0.0f, -1.0f, -1.0f, false);

    for(const DealTally& tally : { none, weightless })
    {
        const std::vector<ChoiceEstimate> choices = { tally.estimate(0), tally.estimate(1),
                                                      tally.estimate(2) };

        CHECK_FALSE(choices[0].alwaysMade);
        CHECK(labels(choices) == std::vector<ChoiceLabel>(3, L::Best));
    }
}

TEST_CASE("labelChoices: a single choice is the best", "[reckoner][labels]")
{
    CHECK(labels({ choice(3.0f, 0.4f) }) == std::vector<ChoiceLabel>{ L::Best });
    CHECK(labels({}).empty());
}

TEST_CASE("DealTally: averages by the weight of each deal", "[reckoner][labels]")
{
    DealTally tally;
    tally.add(1.0f, 6.0f, 4.0f, true);
    tally.add(3.0f, -1.0f, -2.0f, false);

    const ChoiceEstimate estimate = tally.estimate(2);

    CHECK(estimate.points == Approx(0.75f));
    CHECK(estimate.value == Approx(-0.5f));
    CHECK(estimate.madeShare == Approx(0.25f));
    CHECK_FALSE(estimate.alwaysMade);
    CHECK(estimate.bid == 2);
}

TEST_CASE("DealTally: always made means every deal with weight, and at least one",
          "[reckoner][labels]")
{
    DealTally tally;

    SECTION("a deal with no weight that misses the bid does not count")
    {
        tally.add(2.0f, 7.0f, 7.0f, true);
        tally.add(0.0f, -1.0f, -1.0f, false);
        tally.add(1.0f, 7.0f, 7.0f, true);

        CHECK(tally.estimate(2).alwaysMade);
        CHECK(tally.estimate(2).madeShare == Approx(1.0f));
    }

    SECTION("a deal with a little weight that misses it does")
    {
        tally.add(2.0f, 7.0f, 7.0f, true);
        tally.add(0.001f, -1.0f, -1.0f, false);

        CHECK_FALSE(tally.estimate(2).alwaysMade);
    }

    SECTION("with no deals, or none that weighs anything, it is not")
    {
        CHECK_FALSE(tally.estimate(2).alwaysMade);

        tally.add(0.0f, 7.0f, 7.0f, true);

        CHECK_FALSE(tally.estimate(2).alwaysMade);
        CHECK(tally.estimate(2).madeShare == 0.0f);
    }
}

// ---- pickChoice ------------------------------------------------------------------------------

namespace
{
std::size_t pick(const std::vector<ChoiceEstimate>& choices,
                 const std::vector<ChoiceLabel>& labelled, const LabelPercentages& percentages,
                 std::mt19937& rng, float margin = 0.0f,
                 std::optional<std::size_t> base = std::nullopt)
{
    return pickChoice(choices, labelled, percentages, margin, base, rng);
}

// One choice with each label, best last.
const std::vector<ChoiceEstimate> oneOfEach = { choice(1.0f, 0.5f), choice(2.0f, 0.5f),
                                                choice(3.0f, 0.5f), choice(4.0f, 0.5f),
                                                choice(5.0f, 0.5f), choice(6.0f, 1.0f, true) };
const std::vector<ChoiceLabel> eachLabel = { L::Wrong,          L::ProbablyBad, L::Arguable,
                                             L::ReasonablyGood, L::Best,        L::AlwaysRight };
} // namespace

TEST_CASE("pickChoice: a choice that is always right is always played", "[reckoner][labels]")
{
    std::mt19937 rng(1);

    for(const LabelPercentages& percentages :
        { LabelPercentages{ 100.0f, 0.0f, 0.0f }, LabelPercentages{ 0.0f, 100.0f, 0.0f },
          LabelPercentages{ 0.0f, 0.0f, 100.0f }, LabelPercentages{ 30.0f, 30.0f, 40.0f } })
    {
        for(int i = 0; i < 50; ++i)
            REQUIRE(pick(oneOfEach, eachLabel, percentages, rng) == 5);
    }
}

TEST_CASE("pickChoice: with no choice that is always right, the label is drawn by the percentages",
          "[reckoner][labels]")
{
    const std::vector<ChoiceLabel> noneRight = { L::Wrong,          L::ProbablyBad, L::Arguable,
                                                 L::ReasonablyGood, L::Best,        L::Best };
    const std::vector<ChoiceEstimate> choices = { choice(1.0f, 0.5f), choice(2.0f, 0.5f),
                                                  choice(3.0f, 0.5f), choice(4.0f, 0.5f),
                                                  choice(5.0f, 0.5f), choice(5.0f, 0.5f) };
    std::mt19937 rng(7);

    SECTION("each label by itself")
    {
        CHECK(pick(choices, noneRight, { 100.0f, 0.0f, 0.0f }, rng) == 2);
        CHECK(pick(choices, noneRight, { 0.0f, 100.0f, 0.0f }, rng) == 3);
        CHECK(pick(choices, noneRight, { 0.0f, 0.0f, 100.0f }, rng) == 4);
    }

    SECTION("never a wrong or a probably bad choice")
    {
        for(int i = 0; i < 2000; ++i)
            CHECK(pick(choices, noneRight, { 40.0f, 30.0f, 30.0f }, rng) >= 2);
    }

    SECTION("the shares come out as the percentages say")
    {
        constexpr int draws = 30000;
        std::array<int, 6> played{};

        for(int i = 0; i < draws; ++i)
            ++played[pick(choices, noneRight, { 20.0f, 30.0f, 50.0f }, rng)];

        // The two best choices tie, so the first is the one played.
        CHECK(static_cast<double>(played[2]) / draws == Approx(0.2).margin(0.02));
        CHECK(static_cast<double>(played[3]) / draws == Approx(0.3).margin(0.02));
        CHECK(static_cast<double>(played[4] + played[5]) / draws == Approx(0.5).margin(0.02));
    }

    SECTION("the percentages are weights, so they need not add up to 100")
    {
        constexpr int draws = 30000;
        std::array<int, 6> played{};

        for(int i = 0; i < draws; ++i)
            ++played[pick(choices, noneRight, { 1.0f, 1.0f, 2.0f }, rng)];

        CHECK(static_cast<double>(played[2]) / draws == Approx(0.25).margin(0.02));
        CHECK(static_cast<double>(played[3]) / draws == Approx(0.25).margin(0.02));
        CHECK(static_cast<double>(played[4] + played[5]) / draws == Approx(0.5).margin(0.02));
    }

    SECTION("a negative percentage counts as none")
    {
        for(int i = 0; i < 200; ++i)
            CHECK(pick(choices, noneRight, { -50.0f, 100.0f, 0.0f }, rng) == 3);
    }
}

TEST_CASE("pickChoice: a label that no choice has moves to the next better one",
          "[reckoner][labels]")
{
    std::mt19937 rng(3);

    SECTION("arguable to reasonably good")
    {
        const std::vector<ChoiceLabel> noArguable = { L::Wrong, L::ReasonablyGood, L::Best };
        const std::vector<ChoiceEstimate> choices = { choice(1.0f, 0.5f), choice(4.0f, 0.5f),
                                                      choice(5.0f, 0.5f) };

        CHECK(pick(choices, noArguable, { 100.0f, 0.0f, 0.0f }, rng) == 1);
    }

    SECTION("arguable to best, when reasonably good is missing too")
    {
        const std::vector<ChoiceLabel> onlyBest = { L::ProbablyBad, L::Best };
        const std::vector<ChoiceEstimate> choices = { choice(1.0f, 0.5f), choice(5.0f, 0.5f) };

        CHECK(pick(choices, onlyBest, { 100.0f, 0.0f, 0.0f }, rng) == 1);
        CHECK(pick(choices, onlyBest, { 0.0f, 100.0f, 0.0f }, rng) == 1);
    }

    SECTION("it never moves to a worse label")
    {
        // Nothing is arguable, so 100% arguable plays the good one and not the probably bad one.
        const std::vector<ChoiceLabel> noArguable = { L::ProbablyBad, L::ReasonablyGood, L::Best };
        const std::vector<ChoiceEstimate> choices = { choice(1.0f, 0.5f), choice(4.0f, 0.5f),
                                                      choice(5.0f, 0.5f) };

        CHECK(pick(choices, noArguable, { 100.0f, 0.0f, 0.0f }, rng) == 1);
    }
}

TEST_CASE("pickChoice: percentages that allow only the best draw no random number",
          "[reckoner][labels]")
{
    const std::vector<ChoiceLabel> noneRight = { L::Arguable, L::ReasonablyGood, L::Best };
    const std::vector<ChoiceEstimate> choices = { choice(3.0f, 0.5f), choice(4.0f, 0.5f),
                                                  choice(5.0f, 0.5f) };

    for(const LabelPercentages& percentages :
        { LabelPercentages{ 0.0f, 0.0f, 100.0f }, LabelPercentages{ 0.0f, 0.0f, 7.0f },
          LabelPercentages{ 0.0f, 0.0f, 0.0f } })
    {
        std::mt19937 rng(11);
        const std::mt19937 untouched = rng;

        CHECK(pick(choices, noneRight, percentages, rng) == 2);
        CHECK(rng == untouched);
    }

    SECTION("but any share for a worse label draws one")
    {
        std::mt19937 rng(11);
        const std::mt19937 untouched = rng;

        static_cast<void>(pick(choices, noneRight, { 0.0f, 1.0f, 99.0f }, rng));

        CHECK_FALSE(rng == untouched);
    }

    SECTION("and a choice that is always right draws none")
    {
        std::mt19937 rng(11);
        const std::mt19937 untouched = rng;

        CHECK(pick(oneOfEach, eachLabel, { 50.0f, 50.0f, 0.0f }, rng) == 5);
        CHECK(rng == untouched);
    }
}

TEST_CASE("pickChoice: of the choices with the label, the one that is best on points is played",
          "[reckoner][labels]")
{
    std::mt19937 rng(5);
    const std::vector<ChoiceLabel> labelled = { L::Best, L::Best, L::Arguable };

    SECTION("by points, when the margin is none")
    {
        const std::vector<ChoiceEstimate> choices = { { 5.0f, 9.0f, 0.5f, false, 2 },
                                                      { 5.5f, 1.0f, 0.5f, false, 2 },
                                                      { 9.0f, 9.0f, 0.5f, false, 2 } };

        // The third has the most points but a different label.
        CHECK(pick(choices, labelled, { 0.0f, 0.0f, 100.0f }, rng) == 1);
    }

    SECTION("a tie goes to the first")
    {
        const std::vector<ChoiceEstimate> choices = { choice(5.0f, 0.5f), choice(5.0f, 0.5f),
                                                      choice(1.0f, 0.5f) };

        CHECK(pick(choices, labelled, { 0.0f, 0.0f, 100.0f }, rng) == 0);
    }

    SECTION("and a label of one choice is that choice")
    {
        const std::vector<ChoiceEstimate> choices = { choice(5.0f, 0.5f), choice(5.5f, 0.5f),
                                                      choice(1.0f, 0.5f) };

        CHECK(pick(choices, labelled, { 100.0f, 0.0f, 0.0f }, rng) == 2);
    }
}

TEST_CASE("pickChoice: near equals on points are told apart by value", "[reckoner][labels]")
{
    std::mt19937 rng(5);
    const std::vector<ChoiceLabel> allBest(3, L::Best);

    // Points, value, made share. A margin of 0.25 puts the first two together, 0.5 behind the top.
    const std::vector<ChoiceEstimate> choices = { { 10.0f, 4.0f, 0.5f, false, 2 },
                                                  { 9.75f, 5.0f, 0.5f, false, 2 },
                                                  { 9.5f, 9.0f, 0.5f, false, 2 } };

    SECTION("the one with the most value among those within the margin of the most points")
    {
        CHECK(pick(choices, allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.25f) == 1);
    }

    SECTION("with a wider margin the third joins in")
    {
        CHECK(pick(choices, allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.5f) == 2);
    }

    SECTION("with no margin only the most points count")
    {
        CHECK(pick(choices, allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.0f) == 0);
    }
}

TEST_CASE("pickChoice: the base policy's card is kept unless the winner is ahead by the margin",
          "[reckoner][labels]")
{
    std::mt19937 rng(5);
    const std::vector<ChoiceLabel> allBest(3, L::Best);

    // The winner is the second. The first, the base policy's card, has value 5 and 0.25 less points.
    const auto withWinnerValue = [](float value)
    {
        return std::vector<ChoiceEstimate>{ { 9.75f, 5.0f, 0.5f, false, 2 },
                                            { 10.0f, value, 0.5f, false, 2 },
                                            { 1.0f, 0.0f, 0.5f, false, 2 } };
    };

    SECTION("ahead by less than the margin: the base card")
    {
        CHECK(pick(withWinnerValue(5.25f), allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.5f, 0) == 0);
    }

    SECTION("ahead by exactly the margin: the winner")
    {
        CHECK(pick(withWinnerValue(5.5f), allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.5f, 0) == 1);
    }

    SECTION("with no base card: the winner")
    {
        CHECK(pick(withWinnerValue(5.25f), allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.5f) == 1);
    }

    SECTION("a base card that is a margin behind on points is not kept")
    {
        CHECK(pick(withWinnerValue(5.25f), allBest, { 0.0f, 0.0f, 100.0f }, rng, 0.25f, 0) == 1);
    }

    SECTION("a base card with another label is not kept")
    {
        const std::vector<ChoiceLabel> baseIsGood = { L::ReasonablyGood, L::Best, L::Best };

        CHECK(pick(withWinnerValue(5.25f), baseIsGood, { 0.0f, 0.0f, 100.0f }, rng, 0.5f, 0) == 1);
    }

    SECTION("a base card is kept among the choices of its own label, whichever label it is")
    {
        const std::vector<ChoiceLabel> twoGood = { L::ReasonablyGood, L::ReasonablyGood, L::Best };

        CHECK(pick(withWinnerValue(5.25f), twoGood, { 0.0f, 100.0f, 0.0f }, rng, 0.5f, 0) == 0);
        CHECK(pick(withWinnerValue(5.5f), twoGood, { 0.0f, 100.0f, 0.0f }, rng, 0.5f, 0) == 1);
    }
}

TEST_CASE("replayPlayable: every choice the percentages can play is replayed, and no other",
          "[reckoner][labels]")
{
    // The best choice was replayed already; the others are reasonably good, arguable and probably
    // bad. A replay leaves every estimate as it was.
    const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f), choice(9.5f, 0.9f),
                                                  choice(8.0f, 0.9f), choice(4.0f, 0.9f) };
    const std::vector<bool> replayed = { true, false, false, false };
    REQUIRE(labels(choices)
            == std::vector<ChoiceLabel>{ L::Best, L::ReasonablyGood, L::Arguable, L::ProbablyBad });

    CHECK(replaysOf(choices, replayed, { 0.0f, 0.0f, 100.0f }, choices).empty());
    CHECK(replaysOf(choices, replayed, { 0.0f, 100.0f, 0.0f }, choices)
          == std::vector<std::size_t>{ 1 });
    CHECK(replaysOf(choices, replayed, { 0.0f, 40.0f, 60.0f }, choices)
          == std::vector<std::size_t>{ 1 });
    CHECK(replaysOf(choices, replayed, { 45.0f, 55.0f, 0.0f }, choices)
          == std::vector<std::size_t>{ 1, 2 });

    SECTION("and each one replayed is marked")
    {
        std::vector<ChoiceEstimate> estimates = choices;
        std::vector<bool> marks = replayed;
        replayPlayable(estimates, marks, { 45.0f, 55.0f, 0.0f }, 0.0f, noStreak,
                       [](std::size_t) {});

        CHECK(marks == std::vector<bool>{ true, true, true, false });
    }
}

TEST_CASE("replayPlayable: a choice that a replay puts ahead is replayed too", "[reckoner][labels]")
{
    // Each replay lowers the best choice below the next one, until the last one stays ahead.
    const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f), choice(9.5f, 0.9f),
                                                  choice(9.0f, 0.9f) };
    const std::vector<ChoiceEstimate> after = { choice(7.0f, 0.9f), choice(8.0f, 0.9f),
                                                choice(8.5f, 0.9f) };

    CHECK(replaysOf(choices, { false, false, false }, { 0.0f, 0.0f, 100.0f }, after)
          == std::vector<std::size_t>{ 0, 1, 2 });
}

TEST_CASE("replayPlayable: with a choice that is always right, only that one can be played",
          "[reckoner][labels]")
{
    const std::vector<ChoiceEstimate> choices = { choice(10.0f, 0.9f), choice(6.0f, 1.0f, true) };
    REQUIRE(labels(choices) == std::vector<ChoiceLabel>{ L::Best, L::AlwaysRight });

    CHECK(replaysOf(choices, { false, false }, { 0.0f, 40.0f, 60.0f }, choices)
          == std::vector<std::size_t>{ 1 });

    SECTION("until a replay finds a deal it misses")
    {
        const std::vector<ChoiceEstimate> after = { choices[0], choice(6.0f, 0.8f) };

        CHECK(replaysOf(choices, { false, false }, { 0.0f, 40.0f, 60.0f }, after)
              == std::vector<std::size_t>{ 1, 0 });
    }
}
