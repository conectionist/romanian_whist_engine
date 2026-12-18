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
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::reckoner;
using namespace romanian_whist::test;

// The Reckoner's decimals and random draws differ a little between compilers, so the cases that
// search pin no exact value: they ask for a bid that wins by a wide margin, and for bids that stay
// near what the hands are worth.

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
    bool openerLeadsScore = false;
};

unsigned int bidAfterOpener(ReckonerKnobs knobs, const OpenedRound& round,
                            const std::vector<Card>& hand, std::uint32_t seed)
{
    knobs.bidNoise = 0.0f;

    const unsigned int opener = (round.mySeat + round.playerCount - 1) % round.playerCount;

    ReckonerTracker tracker;
    tracker.rankGapConfScale = knobs.rankGapConfScale;
    tracker.initRound(round.playerCount, round.cards, round.mySeat, opener, round.turnedUp);
    tracker.bids[opener] = static_cast<int>(round.openerBid);
    if(round.openerLeadsScore)
        tracker.scoreLeaderSeat = opener;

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
    const std::string preset = GENERATE(as<std::string>{}, "Beta", "Gamma", "Delta");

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
    const std::string preset = GENERATE(as<std::string>{}, "Beta", "Gamma", "Delta");

    // The ace of hearts is turned up, so the king and the queen are the two highest trumps left.
    const OpenedRound round{ .playerCount = 2, .mySeat = 0, .openerBid = 1, .forbiddenBet = 1 };

    requireEverySeedBids(preset, round,
                         { Card{ Rank::King, Suit::Hearts }, Card{ Rank::Queen, Suit::Hearts } },
                         2);
}

TEST_CASE("RolloutEngine: a bid that misses by one is not counted as made", "[reckoner][bidding]")
{
    // Five tricks are close to certain (the hearts, and the ace and queen of the trump diamonds); the
    // king of clubs wins a sixth only if the opponent lacks the ace. The opponent leads the score, so
    // its missed 4 weighs enough that a bid of 6 taking 5 scores above 0, though it isn't made.
    const OpenedRound round{ .playerCount = 2,
                             .mySeat = 1,
                             .openerBid = 4,
                             .forbiddenBet = 2,
                             .cards = 6,
                             .turnedUp = Card{ Rank::Jack, Suit::Diamonds },
                             .openerLeadsScore = true };

    requireEverySeedBids("Gamma", round,
                         { Card{ Rank::Ace, Suit::Hearts }, Card{ Rank::King, Suit::Hearts },
                           Card{ Rank::Jack, Suit::Hearts }, Card{ Rank::Ace, Suit::Diamonds },
                           Card{ Rank::Queen, Suit::Diamonds }, Card{ Rank::King, Suit::Clubs } },
                         5);
}

TEST_CASE("RolloutEngine::guessBid: a forbidden bid moves to the allowed bid nearer the estimate",
          "[reckoner][bidding]")
{
    struct Row
    {
        float estimate;
        unsigned int cards;
        std::optional<unsigned int> forbidden;
        unsigned int expected;
    };

    // clang-format off
    const std::vector<Row> rows = {
        // The estimate rounds to the forbidden bid; the guess goes to the neighbour nearer it.
        { 1.7f,  3, 2,            1 },
        { 1.2f,  3, 1,            2 },
        // Both neighbours are equally near, so it goes down.
        { 2.0f,  3, 2,            1 },
        // The bid is at the top (3.4 rounds to 3) or at the bottom (-0.3 rounds to 0): the one
        // neighbour inside 0 to 3 is taken.
        { 3.4f,  3, 3,            2 },
        { -0.3f, 3, 0,            1 },
        // Nothing is forbidden, so the estimate is only rounded.
        { 1.7f,  3, std::nullopt, 2 },
    };
    // clang-format on

    for(const Row& row : rows)
    {
        INFO("estimate " << row.estimate << ", cards " << row.cards << ", forbidden "
                         << (row.forbidden ? std::to_string(*row.forbidden) : "none"));
        CHECK(RolloutEngine::guessBid(row.estimate, row.cards, row.forbidden) == row.expected);
    }
}

TEST_CASE("RolloutEngine::guessBid: any estimate gives a bid in 0..R, and R = 0 is refused",
          "[reckoner][bidding]")
{
    CHECK(RolloutEngine::guessBid(std::numeric_limits<float>::quiet_NaN(), 3, std::nullopt) == 0);
    CHECK(RolloutEngine::guessBid(std::numeric_limits<float>::quiet_NaN(), 3, 0U) == 1);
    CHECK(RolloutEngine::guessBid(1e30f, 3, std::nullopt) == 3);
    CHECK(RolloutEngine::guessBid(std::numeric_limits<float>::infinity(), 3, 3U) == 2);
    CHECK(RolloutEngine::guessBid(-1e30f, 3, std::nullopt) == 0);
    CHECK_THROWS_AS(RolloutEngine::guessBid(0.4f, 0, std::nullopt), std::invalid_argument);
}
