#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/strategies/DuckingStrategy.h>
#include <romanian_whist/strategies/FirstCardStrategy.h>
#include <romanian_whist/strategies/LowRiskStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

#include <string>
#include <utility>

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
    REQUIRE(run(2, GameStructure::S_181, 10) == std::vector<int>{ 97, -9 });
    REQUIRE(run(3, GameStructure::S_181, 11) == std::vector<int>{ 56, 41, 54 });
    REQUIRE(run(4, GameStructure::S_181, 12) == std::vector<int>{ 60, 53, 60, 55 });
    REQUIRE(run(4, GameStructure::S_818, 13) == std::vector<int>{ 101, 54, 83, 28 });
    REQUIRE(run(5, GameStructure::S_181, 14) == std::vector<int>{ 117, 119, 82, 92, 70 });
    REQUIRE(run(6, GameStructure::S_818, 15) == std::vector<int>{ 161, 94, 98, 77, 96, 101 });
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

TEST_CASE("ReckonerStrategy: the players' names don't change how it plays", "[reckoner]")
{
    auto play = [](const reckoner::ReckonerKnobs& knobs, const std::string& second,
                   const std::string& third)
    {
        GameEngine engine;
        RoundRecorder rounds;
        engine.addObserver(&rounds);

        GameSetup setup;
        setup.seats.push_back(makeReckonerSeat("Reckoner", engine, knobs, 999));
        setup.seats.push_back(
            { second, std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
        setup.seats.push_back(
            { third, std::make_unique<AiMoveProvider>(std::make_unique<DuckingStrategy>()) });
        setup.shuffleSeed = 42;

        engine.start(std::move(setup));
        engine.run();
        return rounds.record;
    };

    for(const auto& knobs : { reckoner::ReckonerKnobs::beta(), reckoner::ReckonerKnobs::gamma() })
    {
        CAPTURE(knobs.K_play);
        const RoundRecord plain = play(knobs, "Ada", "Bob");

        CHECK(play(knobs, "LowRisk", "Bob") == plain);
        CHECK(play(knobs, "Ada", "Ducking") == plain);
    }
}

TEST_CASE("ReckonerStrategy: a second game starts with nothing from the first", "[reckoner]")
{
    // It only watches, so one object can outlive both engines.
    ReckonerStrategy watcher(reckoner::ReckonerKnobs::beta(), 1);
    watcher.setPlayerName("P2");
    const reckoner::ReckonerTracker& tracker = watcher.getTracker();

    auto startSecondGame = [&](GameEngine& engine)
    {
        engine.addObserver(&watcher);

        // P2 changes places with P0.
        GameSetup setup = buildSetup(GameStructure::S_181, buildRoundRobinProviders(4), 8);
        std::swap(setup.seats[0].name, setup.seats[2].name);
        engine.start(std::move(setup));
    };

    SECTION("the scores, the streaks and what it learned are gone")
    {
        playFullGame(GameStructure::S_181, buildRoundRobinProviders(4), 7, { &watcher });

        // Without these, an empty tracker after the second start would prove nothing.
        REQUIRE(tracker.scoreLeaderSeat.has_value());
        REQUIRE(tracker.myConsecutiveWins + tracker.myConsecutiveLosses > 0);
        REQUIRE(tracker.opponentModels[1].sampleCount > 0);

        GameEngine second;
        startSecondGame(second);

        CHECK_FALSE(tracker.scoreLeaderSeat.has_value());
        CHECK(tracker.totalScores == decltype(tracker.totalScores){});
        CHECK(tracker.myConsecutiveWins == 0);
        CHECK(tracker.myConsecutiveLosses == 0);

        for(const reckoner::OpponentModel& model : tracker.opponentModels)
        {
            CHECK(model.sampleCount == 0);
            CHECK(model.bias == 0.0f);
        }

        CHECK(tracker.rankGapConfScale == watcher.getKnobs().rankGapConfScale);
    }

    SECTION("a seat found by name follows the player")
    {
        playFullGame(GameStructure::S_181, buildRoundRobinProviders(4), 7, { &watcher });
        REQUIRE(tracker.mySeat == 2);

        GameEngine second;
        startSecondGame(second);
        CHECK(tracker.mySeat == 0);
    }

    SECTION("a seat given with setSeat() stays")
    {
        watcher.setSeat(Seat{ 1 });
        playFullGame(GameStructure::S_181, buildRoundRobinProviders(4), 7, { &watcher });
        REQUIRE(tracker.mySeat == 1);

        GameEngine second;
        startSecondGame(second);
        CHECK(tracker.mySeat == 1);
    }
}
