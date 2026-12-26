#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/strategies/LowRiskStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

#include <chrono>
#include <iostream>

using namespace romanian_whist;
using namespace romanian_whist::test;

TEST_CASE("Reckoner beats LowRisk in multi-game tournament and satisfies latency budget",
          "[reckoner][tournament]")
{
    // 1 Reckoner vs 3 LowRisk across 15 full games (15 * 24 = 360 rounds)
    constexpr unsigned int kGames = 15;
    int reckonerTotalScore = 0;
    int lowRiskTotalScore = 0;

    auto startTime = std::chrono::steady_clock::now();

    for(unsigned int g = 0; g < kGames; ++g)
    {
        GameEngine engine;
        GameSetup setup;

        setup.seats.push_back(makeReckonerSeat("Reckoner", engine, reckoner::ReckonerKnobs::beta(),
                                               1000 + g));
        setup.seats.push_back(
            { "LowRisk1", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "LowRisk2", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "LowRisk3", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.shuffleSeed = 2000 + g;

        engine.start(std::move(setup));
        engine.run();

        const auto scores = finalScores(engine);
        reckonerTotalScore += scores[0];
        lowRiskTotalScore += (scores[1] + scores[2] + scores[3]);
    }

    auto endTime = std::chrono::steady_clock::now();
    auto elapsedMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();

    const double reckonerAvg = static_cast<double>(reckonerTotalScore) / kGames;
    const double lowRiskAvg = static_cast<double>(lowRiskTotalScore) / (3.0 * kGames);

    // Goal 1: Reckoner consistently beats LowRisk
    REQUIRE(reckonerAvg > lowRiskAvg);

    // About 1800 decisions. An optimised build plays them in a few seconds, so 60 s still catches
    // a large slowdown. Under ASan they take about twenty times as long, on CI runners whose speed
    // varies twofold, so an unoptimised build gets 100 ms a decision.
#ifdef NDEBUG
    constexpr long long kLimitMs = 60000;
#else
    constexpr long long kLimitMs = 180000;
#endif
    REQUIRE(elapsedMs < kLimitMs);
}
