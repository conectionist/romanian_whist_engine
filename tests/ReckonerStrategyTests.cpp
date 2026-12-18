#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/strategies/DuckingStrategy.h>
#include <romanian_whist/strategies/FirstCardStrategy.h>
#include <romanian_whist/strategies/LowRiskStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

using namespace romanian_whist;
using namespace romanian_whist::test;

TEST_CASE("ReckonerStrategy: full game integration across player counts and presets", "[reckoner]")
{
    // Test 2 players with Alpha preset
    {
        GameEngine engine;
        GameSetup setup;
        setup.seats.push_back(makeReckonerSeat("ReckonerAlpha", engine,
                                               reckoner::ReckonerKnobs::alpha(), 42));
        setup.seats.push_back(
            { "LowRisk", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.shuffleSeed = 100;

        engine.start(std::move(setup));
        REQUIRE_NOTHROW(engine.run());
        REQUIRE(engine.getStatus() == GameStatus::Finished);
    }

    // Test 4 players with Gamma preset
    {
        GameEngine engine;
        GameSetup setup;
        setup.seats.push_back(makeReckonerSeat("ReckonerGamma", engine,
                                               reckoner::ReckonerKnobs::gamma(), 42));
        setup.seats.push_back(
            { "LowRisk1", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "LowRisk2", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "Ducking", std::make_unique<AiMoveProvider>(std::make_unique<DuckingStrategy>()) });
        setup.shuffleSeed = 200;

        engine.start(std::move(setup));
        REQUIRE_NOTHROW(engine.run());
        REQUIRE(engine.getStatus() == GameStatus::Finished);
    }

    // Test 4 players with Delta preset
    {
        GameEngine engine;
        GameSetup setup;
        setup.seats.push_back(makeReckonerSeat("ReckonerDelta", engine,
                                               reckoner::ReckonerKnobs::delta(), 42));
        setup.seats.push_back(
            { "LowRisk1", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "LowRisk2", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back({ "FirstCard", std::make_unique<AiMoveProvider>(
                                                 std::make_unique<FirstCardStrategy>()) });
        setup.shuffleSeed = 300;

        engine.start(std::move(setup));
        REQUIRE_NOTHROW(engine.run());
        REQUIRE(engine.getStatus() == GameStatus::Finished);
    }
}

// Beta's exact scores catch a change that leaves the Reckoner working but changes how it plays.
// Its decimals and random draws differ between standard libraries, so they are pinned on Linux with
// GCC only: re-pin them there when a change to how the Reckoner decides moves them.
#if defined(WHIST_PIN_FLOAT_GOLDENS)
TEST_CASE("ReckonerStrategy: pinned scores across every deck profile",
          "[reckoner][golden][fp-pinned]")
{
    auto run = [](unsigned int playerCount, GameStructure structure, std::uint32_t shuffleSeed)
    {
        GameEngine engine;
        GameSetup setup;
        setup.structure = structure;
        setup.shuffleSeed = shuffleSeed;

        setup.seats.push_back(makeReckonerSeat("Reckoner", engine, reckoner::ReckonerKnobs::beta(),
                                               999));
        for(unsigned int i = 1; i < playerCount; i++)
        {
            const std::string name = "LowRisk" + std::to_string(i);
            setup.seats.push_back(
                { name, std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        }

        engine.start(std::move(setup));
        engine.run();
        return finalScores(engine);
    };

    // Every player count and both structures: the card masks depend on the player count, so a
    // mistake in them can show up at one table size only.
    REQUIRE(run(2, GameStructure::S_181, 10) == std::vector<int>{ 132, -28 });
    REQUIRE(run(3, GameStructure::S_181, 11) == std::vector<int>{ 85, 39, 42 });
    REQUIRE(run(4, GameStructure::S_181, 12) == std::vector<int>{ 87, 68, 78, 63 });
    REQUIRE(run(4, GameStructure::S_818, 13) == std::vector<int>{ 109, 52, 107, 53 });
    REQUIRE(run(5, GameStructure::S_181, 14) == std::vector<int>{ 138, 99, 110, 92, 76 });
    REQUIRE(run(6, GameStructure::S_818, 15) == std::vector<int>{ 146, 76, 111, 93, 88, 89 });
}
#endif

TEST_CASE("ReckonerStrategy: deterministic replay given same seed", "[reckoner]")
{
    auto runGame = [](std::uint32_t seed)
    {
        GameEngine engine;
        GameSetup setup;
        setup.seats.push_back(makeReckonerSeat("Reckoner", engine, reckoner::ReckonerKnobs::beta(),
                                               999));
        setup.seats.push_back(
            { "LowRisk1", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "LowRisk2", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { "Ducking", std::make_unique<AiMoveProvider>(std::make_unique<DuckingStrategy>()) });
        setup.shuffleSeed = seed;

        engine.start(std::move(setup));
        engine.run();
        return finalScores(engine);
    };

    const auto scores1 = runGame(42);
    const auto scores2 = runGame(42);

    REQUIRE(scores1 == scores2);
}
