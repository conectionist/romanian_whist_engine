#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"

#include <romanian_whist/Card.h>
#include <romanian_whist/Deck.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/Evaluator.h>
#include <romanian_whist/strategies/reckoner/ReckonerKnobs.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>
#include <romanian_whist/strategies/reckoner/RolloutEngine.h>

#include <cstdint>
#include <optional>
#include <random>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::reckoner;
using namespace romanian_whist::test;

// The Reckoner's decimals differ a little between compilers, so these cases pin no exact value:
// they ask for a bid that is certain, and for a bid that stays near what the hand is worth.

namespace
{
// The pack a table of `playerCount` plays with, as the engine builds it.
Deck packOf(unsigned int playerCount)
{
    GameEngine engine;
    engine.start(buildSetup(GameStructure::S_181, buildRoundRobinProviders(playerCount), 1));

    return engine.getDeck();
}

// How far the bids of a Reckoner who bids first sit above the estimates of its hands, on average.
// Deck::shuffle() deals the same cards on every compiler, which std::shuffle does not.
double averageOverbid(const ReckonerKnobs& knobs, unsigned int playerCount, unsigned int cards,
                      std::uint32_t firstSeed)
{
    constexpr unsigned int handCount = 30;
    const Deck pack = packOf(playerCount);

    double bidSum = 0.0;
    double estimateSum = 0.0;

    for(unsigned int h = 0; h < handCount; ++h)
    {
        std::mt19937 rng(firstSeed + h);
        Deck deck = pack;
        deck.shuffle(rng);

        std::vector<Card> hand;
        for(unsigned int i = 0; i < cards; ++i)
            hand.push_back(deck[i]);

        const common::Mask mask = common::cardsToMask(hand, playerCount);

        ReckonerTracker tracker;
        tracker.initRound(playerCount, cards, 0, 0, deck[cards]);

        estimateSum += evalHand(mask, 0, tracker.initialContext);
        bidSum += RolloutEngine::chooseBid(cards, mask, std::nullopt, tracker, knobs, rng);
    }

    return (bidSum - estimateSum) / handCount;
}
} // namespace

TEST_CASE("RolloutEngine: a hand that takes every trick bids for every trick",
          "[reckoner][bidding]")
{
    // The three top trumps, with the trump card itself out of every hand: nothing can beat them.
    // The opponents' points count double, so a bid that is only unlikely must not look better.
    constexpr unsigned int playerCount = 6;
    const common::Mask hand = common::cardsToMask({ Card{ Rank::Ace, Suit::Spades },
                                                    Card{ Rank::King, Suit::Spades },
                                                    Card{ Rank::Queen, Suit::Spades } },
                                                  playerCount);

    ReckonerKnobs knobs = ReckonerKnobs::delta();
    knobs.lambdaDefault = 2.0f;
    knobs.lambdaLeader = 2.0f;

    for(std::uint32_t seed = 0; seed < 10; ++seed)
    {
        CAPTURE(seed);

        ReckonerTracker tracker;
        tracker.initRound(playerCount, 3, 0, 0, Card{ Rank::Jack, Suit::Spades });

        std::mt19937 rng(seed);

        REQUIRE(RolloutEngine::chooseBid(3, hand, std::nullopt, tracker, knobs, rng) == 3);
    }
}

TEST_CASE("RolloutEngine: bids stay near what the hands are worth", "[reckoner][bidding]")
{
    // A hand worth about one trick must not be bid for three or four.
    constexpr double largestOverbid = 1.0;
    constexpr std::uint32_t firstSeed = 201;

    SECTION("Delta, 6 players, 7 cards")
    {
        const double overbid = averageOverbid(ReckonerKnobs::delta(), 6, 7, firstSeed);

        CAPTURE(overbid);
        REQUIRE(overbid <= largestOverbid);
    }

    SECTION("Gamma, 6 players, 5 cards")
    {
        const double overbid = averageOverbid(ReckonerKnobs::gamma(), 6, 5, firstSeed);

        CAPTURE(overbid);
        REQUIRE(overbid <= largestOverbid);
    }
}
