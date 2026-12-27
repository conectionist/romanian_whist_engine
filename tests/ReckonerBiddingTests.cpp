#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::reckoner;
using namespace romanian_whist::test;

// The Reckoner's decimals and random draws differ a little between compilers, so these cases pin
// no exact value: they ask for a bid that wins by a wide margin, and for bids that stay near what
// the hands are worth.

namespace
{
constexpr std::uint32_t seedCount = 10;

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

ReckonerKnobs presetNamed(const std::string& name)
{
    if(name == "Alpha")
        return ReckonerKnobs::alpha();
    if(name == "Beta")
        return ReckonerKnobs::beta();
    if(name == "Gamma")
        return ReckonerKnobs::gamma();

    return ReckonerKnobs::delta();
}

// The seat right before the Reckoner opened and bid; the seats after the Reckoner have not bid yet.
// The round has two cards and the ace of hearts turned up unless it says otherwise.
struct OpenedRound
{
    unsigned int playerCount;
    unsigned int mySeat;
    unsigned int openerBid;
    std::optional<unsigned int> forbiddenBet;
    unsigned int cards = 2;
    Card turnedUp{ Rank::Ace, Suit::Hearts };
};

unsigned int bidAfterOpener(const ReckonerKnobs& knobs, const OpenedRound& round,
                            const std::vector<Card>& hand, std::uint32_t seed)
{
    const unsigned int opener = (round.mySeat + round.playerCount - 1) % round.playerCount;

    ReckonerTracker tracker;
    tracker.rankGapConfScale = knobs.rankGapConfScale;
    tracker.initRound(round.playerCount, round.cards, round.mySeat, opener, round.turnedUp);
    tracker.bids[opener] = static_cast<int>(round.openerBid);

    std::mt19937 rng(seed);

    return RolloutEngine::chooseBid(round.cards, common::cardsToMask(hand, round.playerCount),
                                    round.forbiddenBet, tracker, knobs, rng);
}

void requireEverySeedBids(const std::string& preset, const OpenedRound& round,
                          const std::vector<Card>& hand, unsigned int expected)
{
    for(std::uint32_t seed = 0; seed < seedCount; ++seed)
    {
        CAPTURE(preset, seed);

        REQUIRE(bidAfterOpener(presetNamed(preset), round, hand, seed) == expected);
    }
}
} // namespace

TEST_CASE("RolloutEngine: a hand that takes every trick bids for every trick",
          "[reckoner][bidding]")
{
    // The three top trumps, with the trump card itself out of every hand: nothing can beat them.
    // The bid for all three tricks is made in every deal, and every other bid in none.
    constexpr unsigned int playerCount = 6;
    const common::Mask hand = common::cardsToMask({ Card{ Rank::Ace, Suit::Spades },
                                                    Card{ Rank::King, Suit::Spades },
                                                    Card{ Rank::Queen, Suit::Spades } },
                                                  playerCount);

    const std::string preset = GENERATE(as<std::string>{}, "Alpha", "Beta", "Gamma", "Delta");

    for(std::uint32_t seed = 0; seed < 10; ++seed)
    {
        CAPTURE(preset, seed);

        ReckonerTracker tracker;
        tracker.initRound(playerCount, 3, 0, 0, Card{ Rank::Jack, Suit::Spades });

        std::mt19937 rng(seed);

        REQUIRE(RolloutEngine::chooseBid(3, hand, std::nullopt, tracker, presetNamed(preset), rng)
                == 3);
    }
}

TEST_CASE("RolloutEngine: bids stay near what the hands are worth", "[reckoner][bidding]")
{
    // On average a bid is at most a trick above what the hand is worth, so a hand worth about one
    // trick is not bid for three or four. Delta's is also at most a trick below; Gamma's hands here
    // are too weak for that limit to fail.
    constexpr double largestOverbid = 1.0;
    constexpr double smallestOverbid = -1.0;
    constexpr std::uint32_t firstSeed = 201;

    SECTION("Delta, 6 players, 7 cards")
    {
        const double overbid = averageOverbid(ReckonerKnobs::delta(), 6, 7, firstSeed);

        CAPTURE(overbid);
        REQUIRE(overbid <= largestOverbid);
        REQUIRE(overbid >= smallestOverbid);
    }

    SECTION("Gamma, 6 players, 5 cards")
    {
        const double overbid = averageOverbid(ReckonerKnobs::gamma(), 6, 5, firstSeed);

        CAPTURE(overbid);
        REQUIRE(overbid <= largestOverbid);
    }
}

TEST_CASE("RolloutEngine: a hand that cannot win a trick bids 0 when another seat opens",
          "[reckoner][bidding]")
{
    const std::string preset = GENERATE(as<std::string>{}, "Alpha", "Beta", "Gamma", "Delta");

    SECTION("Two players: the opener bid 1, so 1 is forbidden")
    {
        // The two jacks are among the weakest cards of this pack, so 0 is clearly right.
        const OpenedRound round{ .playerCount = 2, .mySeat = 0, .openerBid = 1, .forbiddenBet = 1 };

        requireEverySeedBids(preset, round,
                             { Card{ Rank::Jack, Suit::Clubs },
                               Card{ Rank::Jack, Suit::Diamonds } },
                             0);
    }

    SECTION("Three players: the Reckoner bids in the middle, after an opener who bid 2")
    {
        // The opener bid for both tricks, so it leads its best card, which the two 9s, the lowest
        // cards of this pack, will not beat.
        const OpenedRound round{
            .playerCount = 3, .mySeat = 1, .openerBid = 2, .forbiddenBet = std::nullopt
        };

        requireEverySeedBids(preset, round,
                             { Card{ Rank::Nine, Suit::Clubs },
                               Card{ Rank::Nine, Suit::Diamonds } },
                             0);
    }
}

TEST_CASE("RolloutEngine: the two highest trumps bid for both tricks when another seat opens",
          "[reckoner][bidding]")
{
    const std::string preset = GENERATE(as<std::string>{}, "Alpha", "Beta", "Gamma", "Delta");

    // The ace of hearts is turned up, so the king and the queen are the two highest trumps left.
    const OpenedRound round{ .playerCount = 2, .mySeat = 0, .openerBid = 1, .forbiddenBet = 1 };

    requireEverySeedBids(preset, round,
                         { Card{ Rank::King, Suit::Hearts }, Card{ Rank::Queen, Suit::Hearts } },
                         2);
}

TEST_CASE("RolloutEngine: five near-certain tricks and one doubtful one bid for five",
          "[reckoner][bidding]")
{
    // Five tricks are close to certain (the hearts, and the ace and queen of the trump diamonds); the
    // king of clubs wins a sixth only if the opponent lacks the ace, so a 6 mostly misses by one.
    const OpenedRound round{ .playerCount = 2,
                             .mySeat = 1,
                             .openerBid = 4,
                             .forbiddenBet = 2,
                             .cards = 6,
                             .turnedUp = Card{ Rank::Jack, Suit::Diamonds } };

    requireEverySeedBids("Gamma", round,
                         { Card{ Rank::Ace, Suit::Hearts }, Card{ Rank::King, Suit::Hearts },
                           Card{ Rank::Jack, Suit::Hearts }, Card{ Rank::Ace, Suit::Diamonds },
                           Card{ Rank::Queen, Suit::Diamonds }, Card{ Rank::King, Suit::Clubs } },
                         5);
}

TEST_CASE("RolloutEngine: a bid that needs careful play is judged by how the Reckoner plays",
          "[reckoner][bidding]")
{
    // Three players, no trump, the whole pack dealt. Once led, the spades take four tricks, as the
    // others hold only the queen and the 9, and the rest can lose every trick. With the base policy
    // alone, 4 comes out no likelier than 6, though careful play makes 4 in 86% of deals, 6 in 32%.
    constexpr unsigned int playerCount = 3;
    constexpr unsigned int cards = 8;
    const common::Mask hand =
        common::cardsToMask({ Card{ Rank::King, Suit::Hearts }, Card{ Rank::Jack, Suit::Hearts },
                              Card{ Rank::Nine, Suit::Diamonds }, Card{ Rank::Ace, Suit::Spades },
                              Card{ Rank::King, Suit::Spades }, Card{ Rank::Jack, Suit::Spades },
                              Card{ Rank::Ten, Suit::Spades }, Card{ Rank::Ten, Suit::Clubs } },
                            playerCount);

    const std::string preset = GENERATE(as<std::string>{}, "Gamma", "Delta");

    // The estimate is what is tested, so both levels play their best bid: Gamma's percentages
    // would otherwise let it settle for a reasonably good one now and then.
    ReckonerKnobs knobs = presetNamed(preset);
    knobs.arguablePercent = 0.0f;
    knobs.reasonablyGoodPercent = 0.0f;
    knobs.bestPercent = 100.0f;

    unsigned int fours = 0;
    for(std::uint32_t seed = 0; seed < seedCount; ++seed)
    {
        ReckonerTracker tracker;
        tracker.initRound(playerCount, cards, 0, 1, std::nullopt);
        tracker.bids[1] = 1;
        tracker.bids[2] = 2;

        std::mt19937 rng(seed);
        if(RolloutEngine::chooseBid(cards, hand, 5, tracker, knobs, rng) == 4)
            ++fours;
    }

    CAPTURE(preset);
    REQUIRE(fours >= 7);
}
