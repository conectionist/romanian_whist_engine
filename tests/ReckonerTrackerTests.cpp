#include <catch2/catch_test_macros.hpp>

#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>

#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::common;
using namespace romanian_whist::reckoner;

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
