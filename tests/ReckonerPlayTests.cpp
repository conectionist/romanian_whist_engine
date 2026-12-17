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

using namespace romanian_whist;
using namespace romanian_whist::reckoner;

namespace
{
constexpr unsigned int playerCount = 4;
constexpr std::uint32_t seedCount = 10;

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

// A round of two cards with the king of spades turned up. Seat 0 opened with the 7 of hearts, seat 1
// followed with the 8 and seat 2 with the 10, which is winning. The Reckoner sits in seat 3, plays
// last and holds the 9 and the jack of hearts. The other three bid 1 each, so none of the Reckoner's
// bids makes the total equal to the two tricks. Its random moves are off.
Card playLast(ReckonerKnobs knobs, int bid, std::uint32_t seed)
{
    knobs.epsilon = 0.0f;

    ReckonerTracker tracker;
    tracker.rankGapConfScale = knobs.rankGapConfScale;
    tracker.initRound(playerCount, 2, 3, 0, Card{ Rank::King, Suit::Spades });

    tracker.bids[0] = 1;
    tracker.bids[1] = 1;
    tracker.bids[2] = 1;
    tracker.bids[3] = bid;

    tracker.recordCardPlayed(0, Card{ Rank::Seven, Suit::Hearts });
    tracker.recordCardPlayed(1, Card{ Rank::Eight, Suit::Hearts });
    tracker.recordCardPlayed(2, Card{ Rank::Ten, Suit::Hearts });

    const common::Mask hand = common::cardsToMask({ Card{ Rank::Nine, Suit::Hearts },
                                                    Card{ Rank::Jack, Suit::Hearts } },
                                                  playerCount);

    std::mt19937 rng(seed);

    return common::idToCard(RolloutEngine::choosePlay(hand, tracker, knobs, rng), playerCount);
}

void requireEverySeedPlays(const std::string& preset, int bid, const Card& expected)
{
    const ReckonerKnobs knobs = presetNamed(preset);

    for(std::uint32_t seed = 0; seed < seedCount; ++seed)
    {
        CAPTURE(preset, seed);

        REQUIRE(playLast(knobs, bid, seed) == expected);
    }
}
} // namespace

TEST_CASE("RolloutEngine: the winning card counts as a card between two held cards",
          "[reckoner][play]")
{
    // The 10 is winning, so the 9 and the jack are not alike: one loses the trick and one wins it.
    const std::string preset = GENERATE(as<std::string>{}, "Alpha", "Beta", "Gamma", "Delta");

    const Card nine{ Rank::Nine, Suit::Hearts };
    const Card jack{ Rank::Jack, Suit::Hearts };

    SECTION("Both tricks are needed: it takes this one")
    {
        requireEverySeedPlays(preset, 2, jack);
    }

    SECTION("One of the two is needed: it takes this one")
    {
        requireEverySeedPlays(preset, 1, jack);
    }

    SECTION("None is needed: it keeps out of this one")
    {
        requireEverySeedPlays(preset, 0, nine);
    }
}
