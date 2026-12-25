#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "CardStringMaker.h"

#include <romanian_whist/Card.h>
#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/ReckonerKnobs.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>
#include <romanian_whist/strategies/reckoner/RolloutEngine.h>

#include <cstdint>
#include <random>
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::reckoner;

namespace
{
constexpr unsigned int playerCount = 4;
constexpr std::uint32_t seedCount = 10;

ReckonerKnobs presetNamed(const std::string& name)
{
    if(name == "Alpha without a simulation")
    {
        ReckonerKnobs knobs = ReckonerKnobs::alpha();
        knobs.K_play = 0;

        return knobs;
    }
    if(name == "Alpha")
        return ReckonerKnobs::alpha();
    if(name == "Beta")
        return ReckonerKnobs::beta();
    if(name == "Gamma")
        return ReckonerKnobs::gamma();

    return ReckonerKnobs::delta();
}

struct LastSeat
{
    Card winning; // seat 2's card, which is winning the trick
    std::vector<Card> hand;
};

// The other three bid 1 each, so none of the Reckoner's bids is forbidden.
Card playLast(const ReckonerKnobs& knobs, int bid, std::uint32_t seed, const LastSeat& last)
{
    ReckonerTracker tracker;
    tracker.rankGapConfScale = knobs.rankGapConfScale;
    tracker.initRound(playerCount, 2, 3, 0, Card{ Rank::King, Suit::Spades });

    tracker.bids[0] = 1;
    tracker.bids[1] = 1;
    tracker.bids[2] = 1;
    tracker.bids[3] = bid;

    tracker.recordCardPlayed(0, Card{ Rank::Seven, Suit::Hearts });
    tracker.recordCardPlayed(1, Card{ Rank::Eight, Suit::Hearts });
    tracker.recordCardPlayed(2, last.winning);

    const common::Mask hand = common::cardsToMask(last.hand, playerCount);

    std::mt19937 rng(seed);

    return common::idToCard(RolloutEngine::choosePlay(hand, tracker, knobs, rng), playerCount);
}

void requireEverySeedPlays(const std::string& preset, int bid, const LastSeat& last,
                           const Card& expected)
{
    const ReckonerKnobs knobs = presetNamed(preset);

    for(std::uint32_t seed = 0; seed < seedCount; ++seed)
    {
        CAPTURE(preset, seed);

        REQUIRE(playLast(knobs, bid, seed, last) == expected);
    }
}
} // namespace

TEST_CASE("RolloutEngine: the winning card counts as a card between two held cards",
          "[reckoner][play]")
{
    // The 10 is winning, so the 9 and the jack are not alike: one loses the trick and one wins it.
    const std::string preset = GENERATE(as<std::string>{}, "Alpha without a simulation", "Alpha",
                                        "Beta", "Gamma", "Delta");

    const Card nine{ Rank::Nine, Suit::Hearts };
    const Card jack{ Rank::Jack, Suit::Hearts };
    const LastSeat last{ Card{ Rank::Ten, Suit::Hearts }, { nine, jack } };

    SECTION("Both tricks are needed: it takes this one")
    {
        requireEverySeedPlays(preset, 2, last, jack);
    }

    SECTION("One of the two is needed: it takes this one")
    {
        requireEverySeedPlays(preset, 1, last, jack);
    }

    SECTION("None is needed: it keeps out of this one")
    {
        requireEverySeedPlays(preset, 0, last, nine);
    }
}

TEST_CASE("RolloutEngine: a trump that is winning counts as a card between two held trumps",
          "[reckoner][play]")
{
    // Seat 2 had no heart and took the trick with the 10 of spades, a trump. The Reckoner has no
    // heart either, so both its trumps are legal, and the jack beats the 10 where the 9 does not.
    const std::string preset = GENERATE(as<std::string>{}, "Alpha without a simulation", "Alpha",
                                        "Beta", "Gamma", "Delta");

    const Card nine{ Rank::Nine, Suit::Spades };
    const Card jack{ Rank::Jack, Suit::Spades };
    const LastSeat last{ Card{ Rank::Ten, Suit::Spades }, { nine, jack } };

    SECTION("Both tricks are needed: it takes this one")
    {
        requireEverySeedPlays(preset, 2, last, jack);
    }

    SECTION("One of the two is needed: it keeps the jack for the last trick")
    {
        // The jack wins the last trick unless the queen or the ace of spades is still out, three
        // times in four, so keeping it for then makes exactly one trick likelier than taking this.
        requireEverySeedPlays(preset, 1, last, nine);
    }

    SECTION("None is needed: it keeps out of this one")
    {
        requireEverySeedPlays(preset, 0, last, nine);
    }
}

TEST_CASE(
    "RolloutEngine: the search for a way to the bid tells a way found from a search that gave up",
    "[reckoner][play]")
{
    // Seat 0 leads with a bid of 1 and holds the ace of hearts and the 7 of diamonds; the 8 of
    // diamonds is the only other diamond, and nobody holds a trump. Led first, the ace wins and the
    // 8 can then take the 7. Led first, the 7 loses to the 8 and the ace never gets the lead.
    ReckonerTracker tracker;
    tracker.initRound(playerCount, 2, 0, 0, Card{ Rank::King, Suit::Spades });
    tracker.bids[0] = 1;

    const Card ace{ Rank::Ace, Suit::Hearts };
    const Card seven{ Rank::Seven, Suit::Diamonds };
    const common::Mask hand = common::cardsToMask({ ace, seven }, playerCount);

    DealSample deal;
    deal.hands[1] = common::cardsToMask({ Card{ Rank::Eight, Suit::Diamonds },
                                          Card{ Rank::Nine, Suit::Clubs } },
                                        playerCount);
    deal.hands[2] = common::cardsToMask({ Card{ Rank::Nine, Suit::Hearts },
                                          Card{ Rank::Ten, Suit::Clubs } },
                                        playerCount);
    deal.hands[3] = common::cardsToMask({ Card{ Rank::Ten, Suit::Hearts },
                                          Card{ Rank::Jack, Suit::Clubs } },
                                        playerCount);
    const std::vector<DealSample> deals{ deal };

    const auto reach = [&](const Card& card, int dealBudget, int cardBudget)
    {
        return RolloutEngine::reachBid(common::cardToId(card, playerCount), deals, hand, tracker, 1,
                                       dealBudget, cardBudget);
    };

    SECTION("with room to search, the ace has a way and the 7 has none")
    {
        CHECK(reach(ace, RolloutEngine::SearchDealBudget, RolloutEngine::SearchCardBudget)
              == RolloutEngine::BidReach::Found);
        CHECK(reach(seven, RolloutEngine::SearchDealBudget, RolloutEngine::SearchCardBudget)
              == RolloutEngine::BidReach::Impossible);
    }

    SECTION("a search that runs out of room has proved nothing")
    {
        CHECK(reach(seven, 1, RolloutEngine::SearchCardBudget) == RolloutEngine::BidReach::GaveUp);
        CHECK(reach(seven, RolloutEngine::SearchDealBudget, 1) == RolloutEngine::BidReach::GaveUp);
    }
}
