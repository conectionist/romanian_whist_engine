#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/strategies/CyborgStrategy.h>
#include <romanian_whist/strategies/LowRiskStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

using namespace romanian_whist;
using namespace romanian_whist::test;

// Three seat-balanced A/B matches, pinned per table size: none asserts that A wins,
// and a change that moves a total is re-pinned on purpose. If one platform differs,
// suspect a lost -ffp-contract=off before a WHIST_PIN_FLOAT_GOLDENS gate.

namespace
{
cyborg::CyborgKnobs knobsFor(bool heuristicBid, bool heuristicPlay)
{
    // Always both, so changing the default of either cannot move a pin.
    cyborg::CyborgKnobs knobs{};
    knobs.useHeuristicBid = heuristicBid;
    knobs.useHeuristicPlay = heuristicPlay;
    return knobs;
}

struct MatchResult
{
    long totalA = 0;
    long totalB = 0;

    // The LowRisk seats filling the rest of the table, for an absolute read
    // alongside the relative one. Empty at two players, where A and B are the
    // whole table.
    long lowRiskTotal = 0;
    unsigned int lowRiskSeatGames = 0;

    std::size_t fallbacks = 0;
    unsigned int games = 0;
};

// Two Cyborgs, A and B, at a table filled with LowRisk. Every deal is played once
// for each pair of adjacent seats A and B can take, and again with A and B
// swapped, so neither seat position nor bidding order decides the result.
MatchResult playAbMatch(const cyborg::CyborgKnobs& knobsA, const cyborg::CyborgKnobs& knobsB,
                        unsigned int playerCount, unsigned int seeds, std::uint32_t firstSeed)
{
    MatchResult result;

    for(unsigned int seed = 0; seed < seeds; ++seed)
    {
        for(unsigned int shift = 0; shift < playerCount; ++shift)
        {
            for(const bool swapped : { false, true })
            {
                const unsigned int left = shift;
                const unsigned int right = (shift + 1) % playerCount;
                const unsigned int seatA = swapped ? right : left;
                const unsigned int seatB = swapped ? left : right;

                GameEngine engine;
                GameSetup setup;

                // Held so the fallback counters can be read after the game;
                // SeatSetup owns the providers, not these pointers.
                CyborgStrategy* cyborgA = nullptr;
                CyborgStrategy* cyborgB = nullptr;

                for(unsigned int i = 0; i < playerCount; ++i)
                {
                    const std::string name = "P" + std::to_string(i);

                    if(i != seatA && i != seatB)
                    {
                        setup.seats.push_back({ name, std::make_unique<AiMoveProvider>(
                                                          std::make_unique<LowRiskStrategy>()) });
                        continue;
                    }

                    auto strategy = std::make_unique<CyborgStrategy>(i == seatA ? knobsA : knobsB);
                    (i == seatA ? cyborgA : cyborgB) = strategy.get();
                    strategy->setPlayerName(name);
                    engine.addObserver(strategy.get());
                    setup.seats.push_back(SeatSetup{
                        name, std::make_unique<AiMoveProvider>(std::move(strategy)) });
                }

                setup.shuffleSeed = firstSeed + seed;
                engine.start(std::move(setup));
                engine.run();

                const auto scores = finalScores(engine);
                result.totalA += scores[seatA];
                result.totalB += scores[seatB];

                for(unsigned int i = 0; i < playerCount; ++i)
                {
                    if(i != seatA && i != seatB)
                    {
                        result.lowRiskTotal += scores[i];
                        ++result.lowRiskSeatGames;
                    }
                }

                result.fallbacks += cyborgA->getFallbacksTaken() + cyborgB->getFallbacksTaken();
                ++result.games;
            }
        }
    }

    return result;
}

struct Expected
{
    unsigned int players;
    long totalA;
    long totalB;
};

void checkPins(const cyborg::CyborgKnobs& knobsA, const cyborg::CyborgKnobs& knobsB,
               const std::array<Expected, 5>& expected)
{
    for(const Expected& e : expected)
    {
        const MatchResult result = playAbMatch(knobsA, knobsB, e.players, 40, 30000);

        const unsigned int players = e.players;
        const unsigned int games = result.games;
        const long totalA = result.totalA;
        const long totalB = result.totalB;
        const long lowRiskTotal = result.lowRiskTotal;
        const unsigned int lowRiskSeatGames = result.lowRiskSeatGames;
        CAPTURE(players, games, totalA, totalB, lowRiskTotal, lowRiskSeatGames);

        CHECK(result.fallbacks == 0);
        CHECK(totalA == e.totalA);
        CHECK(totalB == e.totalB);
    }
}
} // namespace

TEST_CASE("Cyborg tournament: section 4 bidding against heuristic bidding, pinned per table size",
          "[cyborg][tournament]")
{
    // Section 4 bidding (A) against heuristic bidding (B), with heuristic play
    // on both sides.
    //
    // Moved by: a bidding change, not card play: neither seat reaches
    // cyborg::choosePlay. If a change confined to card play moves these,
    // something leaked into a helper the heuristics also reach, and that is the
    // thing to find.
    //
    // Seeds 30000..30039. Average points per game at the pinned totals:
    //
    //     players     A        B      A - B
    //        2      29.9     18.9    +10.9
    //        3      55.4     46.3     +9.0
    //        4      73.7     67.1     +6.6
    //        5      92.0     85.5     +6.5
    //        6     109.0    103.0     +6.1
    constexpr std::array<Expected, 5> expected{ {
        { 2, 4776, 3028 },
        { 3, 13284, 11115 },
        { 4, 23578, 21475 },
        { 5, 36816, 34210 },
        { 6, 52336, 49425 },
    } };

    checkPins(knobsFor(false, true), knobsFor(true, true), expected);
}

TEST_CASE("Cyborg tournament: section 6 play against heuristic play, pinned per table size",
          "[cyborg][tournament]")
{
    // Section 6 play (A) against heuristic play (B), both bidding by section 4,
    // so the play is the only difference. Section 6 play is the default: it is
    // ahead at every table size but five, where the loss is small.
    //
    // Moved by: card play, and by bidding, since both arms bid by section 4.
    //
    // Seeds 30000..30039. Average points per game at the pinned totals:
    //
    //     players     A        B      A - B
    //        2      33.1     22.1    +11.1
    //        3      57.0     53.1     +4.0
    //        4      77.3     73.5     +3.8
    //        5      90.9     91.3     -0.4
    //        6     110.1    109.9     +0.2
    constexpr std::array<Expected, 5> expected{ {
        { 2, 5302, 3532 },
        { 3, 13687, 12737 },
        { 4, 24737, 23521 },
        { 5, 36343, 36517 },
        { 6, 52852, 52737 },
    } };

    checkPins(knobsFor(false, false), knobsFor(false, true), expected);
}

TEST_CASE("Cyborg tournament: section 4 bidding against heuristic bidding under section 6 play",
          "[cyborg][tournament]")
{
    // Section 4 bidding (A) against heuristic bidding (B), with section 6 play
    // on both sides. Heuristic play rewards bidding low, so a match with it
    // cannot say whether section 4 bidding pays once play is good.
    //
    // Moved by: bidding, and by card play.
    //
    // Seeds 30000..30039. Average points per game at the pinned totals:
    //
    //     players     A        B      A - B
    //        2      32.7     11.3    +21.4
    //        3      56.5     45.2    +11.2
    //        4      76.5     68.0     +8.5
    //        5      91.7     83.4     +8.3
    //        6     109.7    103.7     +6.0
    constexpr std::array<Expected, 5> expected{ {
        { 2, 5236, 1814 },
        { 3, 13556, 10859 },
        { 4, 24479, 21762 },
        { 5, 36664, 33360 },
        { 6, 52655, 49767 },
    } };

    checkPins(knobsFor(false, false), knobsFor(true, false), expected);
}

// ---- The strength bar -----------------------------------------------------------
// The A/B pins above catch a rule change; these catch the strategy getting worse.
// They use margins, not exact totals, so a deliberate improvement passes.

namespace
{
// Mean time per Cyborg decision, in microseconds. See the first bar test.
constexpr double kMicrosPerDecisionBound = 200.0;

// A Cyborg that times its own decisions, for the latency bound.
struct TimedCyborg : CyborgStrategy
{
    using CyborgStrategy::CyborgStrategy;

    std::chrono::nanoseconds spent{ 0 };
    std::size_t decisions = 0;

    unsigned int getBestBet(const BetContext& context) override
    {
        const auto start = std::chrono::steady_clock::now();
        const unsigned int bid = CyborgStrategy::getBestBet(context);
        spent += std::chrono::steady_clock::now() - start;
        ++decisions;
        return bid;
    }

    std::optional<Card> getBestChoice(const PlayContext& context) override
    {
        const auto start = std::chrono::steady_clock::now();
        const std::optional<Card> card = CyborgStrategy::getBestChoice(context);
        spent += std::chrono::steady_clock::now() - start;
        ++decisions;
        return card;
    }
};

struct TableResult
{
    double cyborgAvg = 0.0;
    double lowRiskAvg = 0.0;
    std::size_t fallbacks = 0;
    std::chrono::nanoseconds spent{ 0 };
    std::size_t decisions = 0;
};

// One Cyborg with today's defaults among LowRisk players, in every seat in turn.
TableResult playCyborgAmongLowRisk(unsigned int playerCount, unsigned int seeds,
                                   std::uint32_t firstSeed,
                                   GameStructure structure = GameStructure::S_181)
{
    long cyborgTotal = 0;
    long lowRiskTotal = 0;
    unsigned int games = 0;
    unsigned int lowRiskSeatGames = 0;
    TableResult result;

    for(unsigned int seed = 0; seed < seeds; ++seed)
    {
        for(unsigned int cyborgSeat = 0; cyborgSeat < playerCount; ++cyborgSeat)
        {
            GameEngine engine;
            GameSetup setup;
            setup.structure = structure;
            TimedCyborg* cyborg = nullptr;

            for(unsigned int i = 0; i < playerCount; ++i)
            {
                const std::string name = "P" + std::to_string(i);

                if(i != cyborgSeat)
                {
                    setup.seats.push_back({ name, std::make_unique<AiMoveProvider>(
                                                      std::make_unique<LowRiskStrategy>()) });
                    continue;
                }

                auto strategy = std::make_unique<TimedCyborg>();
                cyborg = strategy.get();
                strategy->setPlayerName(name);
                engine.addObserver(strategy.get());
                setup.seats.push_back(SeatSetup{
                    name, std::make_unique<AiMoveProvider>(std::move(strategy)) });
            }

            setup.shuffleSeed = firstSeed + seed;
            engine.start(std::move(setup));
            engine.run();

            const auto scores = finalScores(engine);
            ++games;
            cyborgTotal += scores[cyborgSeat];

            for(unsigned int i = 0; i < playerCount; ++i)
            {
                if(i != cyborgSeat)
                {
                    lowRiskTotal += scores[i];
                    ++lowRiskSeatGames;
                }
            }

            result.fallbacks += cyborg->getFallbacksTaken();
            result.spent += cyborg->spent;
            result.decisions += cyborg->decisions;
        }
    }

    result.cyborgAvg = static_cast<double>(cyborgTotal) / games;
    result.lowRiskAvg = static_cast<double>(lowRiskTotal) / lowRiskSeatGames;
    return result;
}
} // namespace

TEST_CASE(
    "Cyborg tournament: one Cyborg beats three LowRisk by a clear margin, within its time budget",
    "[cyborg][tournament]")
{
    // Seeds 1000..1019, Cyborg in every seat: 80 games. Cyborg leads by about 15
    // points a game. The margin is about half of that: a real slide fails, which a
    // bare `>` would miss, and losing a point or two does not.
    constexpr double kMargin = 7.0;

    const TableResult result = playCyborgAmongLowRisk(4, 20, 1000);

    const double cyborgAvg = result.cyborgAvg;
    const double lowRiskAvg = result.lowRiskAvg;
    CAPTURE(cyborgAvg, lowRiskAvg);

    CHECK(result.fallbacks == 0);
    REQUIRE(cyborgAvg > lowRiskAvg + kMargin);

    // Latency. A decision takes about half a microsecond on Release, and a few on
    // Debug; this bound is far above both, so it cannot flake on a slow runner,
    // yet an accidental enumeration (design section 6.5 is thousands of deals a
    // decision) would blow straight through it.
    const double microsPerDecision = std::chrono::duration<double, std::micro>(result.spent).count()
                                   / static_cast<double>(result.decisions);
    CAPTURE(microsPerDecision);
    REQUIRE(microsPerDecision < kMicrosPerDecisionBound);
}

TEST_CASE("Cyborg tournament: Reckoner ahead of Cyborg ahead of LowRisk", "[cyborg][tournament]")
{
    constexpr unsigned int kGames = 15;
    long cyborgTotal = 0;
    long reckonerTotal = 0;
    long lowRiskTotal = 0;

    for(unsigned int g = 0; g < kGames; ++g)
    {
        GameEngine engine;
        GameSetup setup;

        const unsigned int cyborgSeat = g % 4;
        const unsigned int reckonerSeat = (g + 2) % 4;

        for(unsigned int i = 0; i < 4; ++i)
        {
            const std::string name = "P" + std::to_string(i);

            if(i == cyborgSeat)
                setup.seats.push_back(makeCyborgSeat(name, engine));
            else if(i == reckonerSeat)
                setup.seats.push_back(makeReckonerSeat(name, engine,
                                                       reckoner::ReckonerKnobs::beta(), 2000 + g));
            else
                setup.seats.push_back({ name, std::make_unique<AiMoveProvider>(
                                                  std::make_unique<LowRiskStrategy>()) });
        }

        setup.shuffleSeed = 2000 + g;
        engine.start(std::move(setup));
        engine.run();

        const auto scores = finalScores(engine);
        cyborgTotal += scores[cyborgSeat];
        reckonerTotal += scores[reckonerSeat];
        for(unsigned int i = 0; i < 4; ++i)
        {
            if(i != cyborgSeat && i != reckonerSeat)
                lowRiskTotal += scores[i];
        }
    }

    const double cyborgAvg = static_cast<double>(cyborgTotal) / kGames;
    const double reckonerAvg = static_cast<double>(reckonerTotal) / kGames;
    const double lowRiskAvg = static_cast<double>(lowRiskTotal) / (2.0 * kGames);
    CAPTURE(reckonerAvg, cyborgAvg, lowRiskAvg);

    // The design's bar: beat LowRisk, lose to the Reckoner. Only the order is
    // asserted, because the Reckoner's floats differ across libm. If Cyborg ever
    // comes out ahead of it, suspect a bug in one of them.
    REQUIRE(reckonerAvg > cyborgAvg);
    REQUIRE(cyborgAvg > lowRiskAvg);
}

TEST_CASE("Cyborg tournament: Cyborg beats LowRisk at every table size and in S_818",
          "[cyborg][tournament]")
{
    // The weaker bar at the other table sizes: five seeds each, Cyborg in every
    // seat, plus one run in the S_818 structure at four players.
    for(const unsigned int playerCount : { 2u, 3u, 5u, 6u })
    {
        const TableResult result = playCyborgAmongLowRisk(playerCount, 5, 3000);

        const double cyborgAvg = result.cyborgAvg;
        const double lowRiskAvg = result.lowRiskAvg;
        CAPTURE(playerCount, cyborgAvg, lowRiskAvg);

        CHECK(result.fallbacks == 0);
        CHECK(cyborgAvg > lowRiskAvg);
    }

    const TableResult s818 = playCyborgAmongLowRisk(4, 5, 3000, GameStructure::S_818);

    const double cyborgAvg = s818.cyborgAvg;
    const double lowRiskAvg = s818.lowRiskAvg;
    CAPTURE(cyborgAvg, lowRiskAvg);

    CHECK(s818.fallbacks == 0);
    CHECK(cyborgAvg > lowRiskAvg);
}
