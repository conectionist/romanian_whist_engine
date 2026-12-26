#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <romanian_whist/RoundType.h>
#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>

#include <array>
#include <optional>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::common;
using namespace romanian_whist::reckoner;
using Catch::Approx;

TEST_CASE("ReckonerTracker: must-trump rule and fail-to-follow void inference",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    const unsigned int n = 4;
    const unsigned int r = 5;
    const Card trumpCard{ Rank::Seven, Suit::Spades };

    tracker.initRound(n, r, 0, 1, trumpCard);

    // Turn-up card is excluded from live
    const CardId trumpId = cardToId(trumpCard, n);
    REQUIRE((tracker.live & cardBit(trumpId)) == 0);

    // Trick 1: Seat 1 leads Hearts
    tracker.recordCardPlayed(1, Card{ Rank::Ten, Suit::Hearts });

    // Seat 2 cannot follow Hearts and plays Clubs (an off-suit non-trump discard)
    tracker.recordCardPlayed(2, Card{ Rank::Eight, Suit::Clubs });

    // Must-trump rule (§1.3): Seat 2 failed to follow Hearts, AND did not play trump Spades.
    // Proves Seat 2 is void in BOTH Hearts AND Spades!
    const unsigned int heartsSuit = static_cast<unsigned int>(Suit::Hearts);
    const unsigned int spadesSuit = static_cast<unsigned int>(Suit::Spades);

    REQUIRE((tracker.voidMask[2] & (1 << heartsSuit)) != 0);
    REQUIRE((tracker.voidMask[2] & (1 << spadesSuit)) != 0);

    // Seat 3 follows Hearts
    tracker.recordCardPlayed(3, Card{ Rank::Jack, Suit::Hearts });
    REQUIRE((tracker.voidMask[3] & (1 << heartsSuit)) == 0);
}

TEST_CASE("ReckonerTracker: turned-up card makes King the master trump", "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    const unsigned int n = 4;
    const unsigned int r = 7;
    const Card aceSpades{ Rank::Ace, Suit::Spades };

    tracker.initRound(n, r, 0, 0, aceSpades);

    // Turn-up card Ace of Spades is dead
    const CardId aceId = cardToId(aceSpades, n);
    REQUIRE((tracker.live & cardBit(aceId)) == 0);

    // For King of Spades, cards above it in unseen is 0!
    const Card kingSpades{ Rank::King, Suit::Spades };
    const CardId kingId = cardToId(kingSpades, n);
    const auto& profile = getDeckProfile(n);

    const Mask unseen = tracker.getUnseenCards(cardBit(kingId));
    REQUIRE(popcount(unseen & maskAbove(kingId, profile)) == 0);
}

TEST_CASE("ReckonerTracker: rank-gap constraint recording", "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    const unsigned int n = 4;
    const unsigned int r = 4;
    const Card trumpCard{ Rank::Eight, Suit::Diamonds };

    tracker.initRound(n, r, 0, 1, trumpCard);
    tracker.recordBid(2, 0); // Seat 2 bid 0 (DUCK mode)

    // Trick 1: Seat 1 leads 10 of Spades
    tracker.recordCardPlayed(1, Card{ Rank::Ten, Suit::Spades });

    // Seat 2 follows with 8 of Spades (does not beat 10)
    tracker.recordCardPlayed(2, Card{ Rank::Eight, Suit::Spades });

    // Seat 2 is in DUCK mode, followed suit, c did not beat B:
    // Ranked gap inference (§1.4): holds no Spades in (8, 10), i.e. no 9 of Spades
    REQUIRE(!tracker.constraints.empty());
    const auto& c = tracker.constraints.front();
    REQUIRE(c.player == 2);

    const CardId nineSpades = cardToId(Card{ Rank::Nine, Suit::Spades }, n);
    REQUIRE((c.excluded & cardBit(nineSpades)) != 0);
}

TEST_CASE("ReckonerTracker: a forced win says nothing about the cards above the winner",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    const unsigned int n = 4;

    tracker.initRound(n, 4, 0, 1, Card{ Rank::Eight, Suit::Diamonds });
    tracker.recordBid(2, 0);

    // Seat 2 wants no trick and takes the ten of spades with the king, so it holds no spade below
    // the ten. LowRisk and Ducking take such a trick with their lowest winner, so it may well hold
    // the ace.
    tracker.recordCardPlayed(1, Card{ Rank::Ten, Suit::Spades });
    tracker.recordCardPlayed(2, Card{ Rank::King, Suit::Spades });

    REQUIRE(tracker.constraints.size() == 1);
    const SoftConstraint& constraint = tracker.constraints.front();
    CHECK(constraint.player == 2);
    CHECK((constraint.excluded & cardBit(cardToId(Card{ Rank::Nine, Suit::Spades }, n))) != 0);
    CHECK((constraint.excluded & cardBit(cardToId(Card{ Rank::Ace, Suit::Spades }, n))) == 0);
}

TEST_CASE("ReckonerTracker: a streak starts over once it pays, as the scoreboard's does",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    tracker.playerCount = 2;
    tracker.roundTrickCount = 3;
    tracker.mySeat = 0;

    const std::vector<int> totals{ 0, 0 };

    SECTION("ten exact bids in a row")
    {
        tracker.bids[0] = 1;
        tracker.won[0] = 1;

        for(unsigned int i = 1; i <= 10; i++)
        {
            tracker.recordRoundEnd({}, totals);
            REQUIRE(tracker.myConsecutiveWins == i % 5);
            REQUIRE(tracker.myConsecutiveLosses == 0);
        }
    }

    SECTION("ten misses in a row")
    {
        tracker.bids[0] = 0;
        tracker.won[0] = 1;

        for(unsigned int i = 1; i <= 10; i++)
        {
            tracker.recordRoundEnd({}, totals);
            REQUIRE(tracker.myConsecutiveLosses == i % 5);
            REQUIRE(tracker.myConsecutiveWins == 0);
        }
    }
}

TEST_CASE("ReckonerTracker: only a player strictly ahead leads the score", "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    tracker.initRound(3, 2, 1, 0, std::nullopt);

    SECTION("nobody leads before a round is scored")
    {
        REQUIRE_FALSE(tracker.scoreLeaderSeat.has_value());
    }

    SECTION("the one player ahead leads, in any seat")
    {
        tracker.recordRoundEnd({}, { 7, 5, 6 });
        REQUIRE(tracker.scoreLeaderSeat == 0u);

        tracker.recordRoundEnd({}, { 7, 5, 12 });
        REQUIRE(tracker.scoreLeaderSeat == 2u);
    }

    SECTION("a score below 0 can lead too")
    {
        tracker.recordRoundEnd({}, { -3, -1, -2 });
        REQUIRE(tracker.scoreLeaderSeat == 1u);
    }

    SECTION("nobody leads while the top score is shared")
    {
        tracker.recordRoundEnd({}, { 7, 5, 7 });
        REQUIRE_FALSE(tracker.scoreLeaderSeat.has_value());

        tracker.recordRoundEnd({}, { 5, 7, 7 });
        REQUIRE_FALSE(tracker.scoreLeaderSeat.has_value());

        tracker.recordRoundEnd({}, { 6, 6, 6 });
        REQUIRE_FALSE(tracker.scoreLeaderSeat.has_value());
    }

    SECTION("a tie lower down doesn't matter")
    {
        tracker.recordRoundEnd({}, { 5, 5, 8 });
        REQUIRE(tracker.scoreLeaderSeat == 2u);
    }

    SECTION("a tie ends the lead, and the next player ahead takes it")
    {
        tracker.recordRoundEnd({}, { 9, 4, 4 });
        REQUIRE(tracker.scoreLeaderSeat == 0u);

        tracker.recordRoundEnd({}, { 9, 4, 9 });
        REQUIRE_FALSE(tracker.scoreLeaderSeat.has_value());

        tracker.recordRoundEnd({}, { 9, 15, 10 });
        REQUIRE(tracker.scoreLeaderSeat == 1u);
    }
}

TEST_CASE("ReckonerTracker: a streak is at stake when one more result would complete it",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    tracker.playerCount = 2;
    tracker.roundTrickCount = 3;

    REQUIRE_FALSE(tracker.streakAtStake());

    SECTION("four exact bids in a row")
    {
        tracker.myConsecutiveWins = 3;
        REQUIRE_FALSE(tracker.streakAtStake());

        tracker.myConsecutiveWins = 4;
        REQUIRE(tracker.streakAtStake());
    }

    SECTION("four misses in a row")
    {
        tracker.myConsecutiveLosses = 3;
        REQUIRE_FALSE(tracker.streakAtStake());

        tracker.myConsecutiveLosses = 4;
        REQUIRE(tracker.streakAtStake());
    }

    SECTION("a round of one card neither advances a streak nor breaks one")
    {
        tracker.roundTrickCount = 1;
        tracker.myConsecutiveWins = 4;
        tracker.myConsecutiveLosses = 4;

        REQUIRE_FALSE(tracker.streakAtStake());
    }
}

namespace
{
// Three seats, one card and no trump, the tracker in seat 0, which opens. Seats 0 and 1 bid 1, so
// no bid is forbidden to seat 2, which bids 0; seat 1 wins with the ace of hearts.
void playOneCardRound(ReckonerTracker& tracker, RoundType type)
{
    tracker.initRound(3, 1, 0, 0, std::nullopt, type);
    tracker.recordBid(0, 1);
    tracker.recordBid(1, 1);
    tracker.recordBid(2, 0);
    tracker.recordCardPlayed(0, Card{ Rank::Ten, Suit::Hearts });
    tracker.recordCardPlayed(1, Card{ Rank::Ace, Suit::Hearts });
    tracker.recordCardPlayed(2, Card{ Rank::Nine, Suit::Clubs });
    tracker.recordTrickWon(1);
    tracker.recordRoundEnd({}, { 5, 10, 5 });
}

// Three seats, two cards, spades trumps, the tracker in seat 0, which opens. Seat 2 bids last and
// holds the ace and king of spades, a hand worth two tricks, and takes both.
void playTwoCardRound(ReckonerTracker& tracker, std::array<unsigned int, 3> bids)
{
    tracker.initRound(3, 2, 0, 0, Card{ Rank::Nine, Suit::Spades });

    for(unsigned int seat = 0; seat < 3; ++seat)
        tracker.recordBid(seat, bids[seat]);

    tracker.recordCardPlayed(0, Card{ Rank::Ten, Suit::Hearts });
    tracker.recordCardPlayed(1, Card{ Rank::Jack, Suit::Hearts });
    tracker.recordCardPlayed(2, Card{ Rank::Ace, Suit::Spades });
    tracker.recordTrickWon(2);
    tracker.recordCardPlayed(2, Card{ Rank::King, Suit::Spades });
    tracker.recordCardPlayed(0, Card{ Rank::King, Suit::Hearts });
    tracker.recordCardPlayed(1, Card{ Rank::Queen, Suit::Hearts });
    tracker.recordTrickWon(2);
    tracker.recordRoundEnd({}, { 5, 5, 10 });
}

unsigned int samplesOf(const ReckonerTracker& tracker, unsigned int seat)
{
    return tracker.opponentModels[seat].sampleCount;
}
} // namespace

TEST_CASE("ReckonerTracker: a bid made without seeing the own card teaches no bias",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;

    SECTION("a Normal round teaches it about both others")
    {
        playOneCardRound(tracker, RoundType::Normal);

        CHECK(samplesOf(tracker, 0) == 0);
        CHECK(samplesOf(tracker, 1) == 1);
        CHECK(samplesOf(tracker, 2) == 1);
    }

    for(const RoundType type : { RoundType::Forehead, RoundType::Hidden })
    {
        DYNAMIC_SECTION("round type " << static_cast<int>(type))
        {
            playOneCardRound(tracker, type);

            for(const OpponentModel& model : tracker.opponentModels)
            {
                CHECK(model.sampleCount == 0);
                CHECK(model.bias == 0.0f);
            }

            // The scores are still kept.
            CHECK(tracker.totalScores[1] == 10);
            CHECK(tracker.scoreLeaderSeat == 1u);

            // A Normal round after it teaches again.
            playOneCardRound(tracker, RoundType::Normal);
            CHECK(samplesOf(tracker, 1) == 1);
            CHECK(samplesOf(tracker, 2) == 1);
        }
    }
}

TEST_CASE("ReckonerTracker: a last bidder pushed off the forbidden bid teaches no bias",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;

    SECTION("the forbidden 2 fits the hand better than the 1 it bid")
    {
        playTwoCardRound(tracker, { 0, 0, 1 });

        CHECK(samplesOf(tracker, 1) == 1);
        CHECK(samplesOf(tracker, 2) == 0);
    }

    SECTION("the 2 it bid fits better than the forbidden 1")
    {
        playTwoCardRound(tracker, { 1, 0, 2 });
        CHECK(samplesOf(tracker, 2) == 1);
    }

    SECTION("a bid two away from the forbidden one was not pushed off it")
    {
        // The forbidden 2 fits the hand better, but a player pushed off it would have bid 1 or 3.
        playTwoCardRound(tracker, { 0, 0, 0 });
        CHECK(samplesOf(tracker, 2) == 1);
    }

    SECTION("no bid was forbidden, because the others bid more than the tricks")
    {
        playTwoCardRound(tracker, { 2, 1, 1 });
        CHECK(samplesOf(tracker, 2) == 1);
    }

    SECTION("what it learned counts: a player known to bid low was not pushed off 2")
    {
        tracker.opponentModels[2].bias = -1.5f;
        playTwoCardRound(tracker, { 0, 0, 1 });
        CHECK(samplesOf(tracker, 2) == 1);
    }
}

TEST_CASE("ReckonerTracker: a round end after a refused start learns nothing",
          "[reckoner][tracker]")
{
    ReckonerTracker tracker;
    tracker.initRound(3, 1, 0, 0, std::nullopt, RoundType::Forehead);

    // Driven without an engine, a client may go on after initRound() refused an empty table.
    REQUIRE_THROWS(tracker.initRound(0, 1, 0, 0, std::nullopt));
    CHECK(tracker.roundType == RoundType::Normal);

    tracker.recordRoundEnd({}, {});

    for(const OpponentModel& model : tracker.opponentModels)
        CHECK(model.sampleCount == 0);
}

TEST_CASE("ReckonerTracker: a player's bias is learned for each round size", "[reckoner][tracker]")
{
    // Seat 2 bids 0 on a lone nine of clubs in the rounds of one card, and 2 on the ace and king of
    // trumps in the rounds of two.
    ReckonerTracker tracker;
    playOneCardRound(tracker, RoundType::Normal);
    playTwoCardRound(tracker, { 1, 0, 2 });
    playOneCardRound(tracker, RoundType::Normal);
    playTwoCardRound(tracker, { 1, 0, 2 });

    const OpponentModel& model = tracker.opponentModels[2];
    REQUIRE(model.sampleCount == 4);
    CHECK(model.sampleCountBySize[0] == 2);
    CHECK(model.sampleCountBySize[1] == 2);
    CHECK(model.sampleCountBySize[2] == 0);

    const float oneCard = model.sumResidualsBySize[0] / 2.0f;
    const float twoCards = model.sumResidualsBySize[1] / 2.0f;
    REQUIRE(oneCard < twoCards);

    // Each size's average, pulled towards the bias over every size, which counts as four bids.
    tracker.initRound(3, 1, 0, 0, std::nullopt);
    CHECK(tracker.biasFor(2) == Approx((4.0f * model.bias + 2.0f * oneCard) / 6.0f));
    CHECK(tracker.biasFor(2) < model.bias);

    tracker.initRound(3, 2, 0, 0, std::nullopt);
    CHECK(tracker.biasFor(2) == Approx((4.0f * model.bias + 2.0f * twoCards) / 6.0f));
    CHECK(tracker.biasFor(2) > model.bias);

    // No round of three yet, so only the bias over every size is known.
    tracker.initRound(3, 3, 0, 0, std::nullopt);
    CHECK(tracker.biasFor(2) == model.bias);
}
