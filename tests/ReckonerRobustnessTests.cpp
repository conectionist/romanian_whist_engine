#include <catch2/catch_test_macros.hpp>

#include "GameHarness.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/CardValidator.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/strategies/LowRiskStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

#include <algorithm>
#include <stdexcept>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::test;

// ReckonerStrategy decides from state that arrives through observer callbacks, not
// from its arguments alone. These cases are about that state being absent or
// disagreeing with the position, not about how well it plays.

TEST_CASE("ReckonerStrategy: an unregistered strategy refuses to decide", "[reckoner][robustness]")
{
    // Constructed on its own this strategy is inert until an engine feeds it, and
    // handing it to AiMoveProvider compiles anyway. Without the refusal it would
    // play four-handed at any table.
    ReckonerStrategy strategy(reckoner::ReckonerKnobs::alpha(), 42);

    // JACK..ACE, because the deck a Reckoner encodes through depends on the seat
    // count: ranksPerSuit is 2n and the low rank is 1 + (6-n)*2, so a two-handed
    // deck is Jack..Ace and a six-handed one is Three..Ace. The hand below has to
    // exist at the table this strategy is about to be told it is sitting at.
    const std::vector<Card> hand = { Card{ Rank::Ace, Suit::Hearts },
                                     Card{ Rank::King, Suit::Spades } };
    const std::vector<Card> played;

    const PlayContext play{ hand, played, std::nullopt, std::nullopt, 0, 0 };

    REQUIRE_THROWS_AS(strategy.getBestChoice(play), std::logic_error);

    const BetContext bet{ hand, std::nullopt, true, std::nullopt, RoundType::Normal };

    REQUIRE_THROWS_AS(strategy.getBestBet(bet), std::logic_error);

    // AND IT STOPS REFUSING AS SOON AS IT IS FED. The standalone hook is the other
    // half of the contract - a caller driving the tracker without an engine is
    // supported - so the check has to key on the tracker being initialised rather
    // than on an engine having been seen.
    strategy.onRoundStart(2, 1, std::nullopt, 0, 0);

    REQUIRE_NOTHROW(strategy.getBestChoice(play));
    REQUIRE_NOTHROW(strategy.getBestBet(bet));
}

TEST_CASE("ReckonerStrategy: a stale tracker cannot produce an illegal card",
          "[reckoner][robustness]")
{
    // The hand has one card fewer than the tracker expects, so no deal fits it, and simulating
    // would leave a seat without a card to play.
    ReckonerStrategy strategy(reckoner::ReckonerKnobs::alpha(), 7);

    // The tracker believes a trick is being led (no cards, no trump) while the
    // context says hearts were led and this hand holds one. Any drift like this
    // must not make the strategy discard the spade.
    strategy.onRoundStart(4, 4, std::nullopt, 0, 0);

    // Seven..Ace, the four-handed deck - see the case above on why this matters.
    const std::vector<Card> hand = { Card{ Rank::Seven, Suit::Hearts },
                                     Card{ Rank::Ace, Suit::Spades },
                                     Card{ Rank::King, Suit::Clubs } };

    // Hearts led by somebody the tracker never heard about.
    const std::vector<Card> played = { Card{ Rank::Ten, Suit::Hearts } };

    const PlayContext context{ hand, played, std::nullopt, Suit::Hearts, 1, 0 };

    const std::optional<Card> chosen = strategy.getBestChoice(context);

    REQUIRE(chosen.has_value());

    // Holding a heart, it must follow suit - whatever the rollout preferred.
    REQUIRE(chosen->suit == Suit::Hearts);

    // And the same answer stated the way the engine states it, so this case cannot
    // pass by agreeing with a rule nobody else applies.
    const CardValidator validator;
    const std::vector<Card> legal = validator.getLegalCards(hand, std::nullopt, Suit::Hearts);

    REQUIRE(std::find(legal.begin(), legal.end(), *chosen) != legal.end());
}

TEST_CASE("ReckonerStrategy: a missed round start still gets a legal card and bid",
          "[reckoner][robustness]")
{
    ReckonerStrategy strategy(reckoner::ReckonerKnobs::alpha(), 11);

    // A round of one card, seen to its end...
    strategy.onRoundStart(2, 1, std::nullopt, 0, 0);
    strategy.onBid(0, 1);
    strategy.onBid(1, 1);
    strategy.onCardPlayed(0, Card{ Rank::Ace, Suit::Hearts });
    strategy.onCardPlayed(1, Card{ Rank::Jack, Suit::Hearts });
    strategy.onTrickWon(0);

    // ...and then a hand of two. The tracker has no trick left, and a simulation that counts down
    // from there doesn't end.
    const std::vector<Card> hand = { Card{ Rank::King, Suit::Hearts },
                                     Card{ Rank::Queen, Suit::Clubs } };
    const std::vector<Card> played;

    const BetContext bet{ hand, std::nullopt, true, std::nullopt, RoundType::Normal };
    REQUIRE(strategy.getBestBet(bet) <= hand.size());

    const PlayContext play{ hand, played, std::nullopt, std::nullopt, 1, 0 };
    const std::optional<Card> chosen = strategy.getBestChoice(play);

    REQUIRE(chosen.has_value());
    REQUIRE(std::find(hand.begin(), hand.end(), *chosen) != hand.end());
}

TEST_CASE("ReckonerStrategy: a hand its deck cannot encode still gets a legal answer",
          "[reckoner][robustness]")
{
    // The other direction of drift, which comparing the answer cannot catch: a
    // tracker that believes the table is smaller than it is meets a card it has
    // no id for, and cardToId() throws before any answer exists to validate.
    ReckonerStrategy strategy(reckoner::ReckonerKnobs::alpha(), 3);

    // Told it is at a two-handed table...
    strategy.onRoundStart(2, 3, std::nullopt, 0, 0);

    // ...and then handed a six-handed hand, whose low cards its deck cannot name.
    const std::vector<Card> hand = { Card{ Rank::Three, Suit::Hearts },
                                     Card{ Rank::Four, Suit::Hearts },
                                     Card{ Rank::Five, Suit::Clubs } };
    const std::vector<Card> played = { Card{ Rank::Six, Suit::Hearts } };

    const PlayContext context{ hand, played, std::nullopt, Suit::Hearts, 1, 0 };

    std::optional<Card> chosen;
    REQUIRE_NOTHROW(chosen = strategy.getBestChoice(context));

    REQUIRE(chosen.has_value());

    // Still following suit, because the fallback is the validator's own list.
    REQUIRE(chosen->suit == Suit::Hearts);

    // AND THE BID SEAM TOO, which encodes the same hand the same way.
    const BetContext bet{ hand, std::nullopt, true, std::nullopt, RoundType::Normal };

    unsigned int bid = 99;
    REQUIRE_NOTHROW(bid = strategy.getBestBet(bet));
    REQUIRE(bid <= hand.size());
}

TEST_CASE("ReckonerStrategy: a name or a seat the table doesn't have is fatal at start",
          "[reckoner][robustness]")
{
    // Without a seat it would read another player's bids and hand sizes as its own.
    ReckonerStrategy watcher(reckoner::ReckonerKnobs::alpha(), 5);

    auto startTwoPlayers = [&watcher]
    {
        GameEngine engine;
        engine.addObserver(&watcher);
        engine.start(buildSetup(GameStructure::S_181, buildRoundRobinProviders(2), 9));
    };

    SECTION("no name at all")
    {
        REQUIRE_THROWS_AS(startTwoPlayers(), std::logic_error);
    }

    SECTION("a name nobody at the table has")
    {
        watcher.setPlayerName("Nobody");
        REQUIRE_THROWS_AS(startTwoPlayers(), std::logic_error);
    }

    SECTION("a seat the table doesn't have")
    {
        watcher.setSeat(Seat{ 2 });
        REQUIRE_THROWS_AS(startTwoPlayers(), std::logic_error);
    }

    SECTION("a second game without the name, whatever the first one found")
    {
        watcher.setPlayerName("P2");
        playFullGame(GameStructure::S_181, buildRoundRobinProviders(3), 9, { &watcher });
        REQUIRE_THROWS_AS(startTwoPlayers(), std::logic_error);
    }

    SECTION("a seat the table has needs no name")
    {
        watcher.setSeat(Seat{ 1 });
        REQUIRE_NOTHROW(startTwoPlayers());
    }
}

TEST_CASE("ReckonerTracker: a seat count past the array width is clamped", "[reckoner][robustness]")
{
    // UNREACHABLE THROUGH THE ENGINE, which rejects any table outside 2..6 by name
    // - so this is about the cost if it ever became reachable. Every per-seat array
    // in the tracker is written by a loop bounded by playerCount, so an unclamped
    // count is a buffer overflow rather than a bad estimate, and GCC says so at -O2.
    //
    // Run this one under a sanitizer for it to mean anything: without the clamp it
    // is a heap write past the end of a std::array, which passes uninstrumented as
    // often as not.
    reckoner::ReckonerTracker tracker;

    REQUIRE_NOTHROW(tracker.initRound(99, 3, 42, 77, std::nullopt));

    REQUIRE(tracker.playerCount <= reckoner::ReckonerTracker::MaxPlayers);
    REQUIRE(tracker.mySeat < reckoner::ReckonerTracker::MaxPlayers);
    REQUIRE(tracker.opener < reckoner::ReckonerTracker::MaxPlayers);
}

TEST_CASE("ReckonerStrategy: a registered strategy still plays a whole legal game",
          "[reckoner][robustness]")
{
    // THE COUNTERWEIGHT. Three cases above are about refusing and clamping, and a
    // guard that rejected everything would satisfy all of them. This is the one
    // that says the ordinary path still works, through the factory, end to end.
    GameEngine engine;
    GameSetup setup;

    setup.seats.push_back(makeReckonerSeat("Reckoner", engine, reckoner::ReckonerKnobs::alpha(),
                                           42));
    setup.seats.push_back(
        { "LowRisk", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
    setup.seats.push_back(
        { "LowRisk2", std::make_unique<AiMoveProvider>(std::make_unique<LowRiskStrategy>()) });
    setup.shuffleSeed = 4242;

    engine.start(std::move(setup));

    REQUIRE_NOTHROW(engine.run());
    REQUIRE(engine.getStatus() == GameStatus::Finished);
}
