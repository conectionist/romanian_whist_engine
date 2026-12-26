#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>
#include <romanian_whist/strategies/reckoner/Sampler.h>

#include <bit>
#include <initializer_list>

using namespace romanian_whist;
using namespace romanian_whist::common;
using namespace romanian_whist::reckoner;
using Catch::Approx;

TEST_CASE("Sampler: samples respect hand sizes and void constraints", "[reckoner][sampler]")
{
    ReckonerTracker tracker;
    const unsigned int n = 4;
    const unsigned int r = 4;
    const Card trumpCard{ Rank::Seven, Suit::Spades };

    tracker.initRound(n, r, 0, 1, trumpCard);

    // Give player 1 a void in Hearts
    tracker.voidMask[1] |= static_cast<std::uint8_t>(1 << static_cast<unsigned int>(Suit::Hearts));

    std::vector<Card> myHandCards = { Card{ Rank::Ace, Suit::Hearts },
                                      Card{ Rank::King, Suit::Clubs },
                                      Card{ Rank::Eight, Suit::Diamonds },
                                      Card{ Rank::Nine, Suit::Spades } };
    const Mask myHand = cardsToMask(myHandCards, n);

    std::mt19937 rng(12345);
    const unsigned int K = 50;
    const auto samples = Sampler::drawSamples(K, tracker, myHand, rng);

    REQUIRE(samples.size() == K);

    const auto& profile = getDeckProfile(n);
    const unsigned int heartsSuit = static_cast<unsigned int>(Suit::Hearts);

    for(const auto& s : samples)
    {
        // Player 1 must have exactly 4 cards
        REQUIRE(popcount(s.hands[1]) == 4);
        REQUIRE(popcount(s.hands[2]) == 4);
        REQUIRE(popcount(s.hands[3]) == 4);

        // Player 1 must NOT hold any Hearts (void constraint)
        REQUIRE((s.hands[1] & maskSuit(heartsSuit, profile)) == 0);

        // All sampled hands plus myHand must be mutually disjoint
        REQUIRE((s.hands[1] & s.hands[2]) == 0);
        REQUIRE((s.hands[1] & s.hands[3]) == 0);
        REQUIRE((s.hands[2] & s.hands[3]) == 0);
        REQUIRE((s.hands[1] & myHand) == 0);
        REQUIRE((s.hands[2] & myHand) == 0);
        REQUIRE((s.hands[3] & myHand) == 0);
    }
}

TEST_CASE("Sampler: every deal that keeps the known voids counts the same", "[reckoner][sampler]")
{
    // Three hidden aces: seat 1 holds one and lacks diamonds, seat 2 holds one and lacks hearts, and
    // one is undealt, so three deals fit. The ace of hearts, dealt first, goes undealt half the time,
    // and then seat 1 must take the spade.
    const unsigned int n = 3;
    const Card aceHearts{ Rank::Ace, Suit::Hearts };
    const Card aceDiamonds{ Rank::Ace, Suit::Diamonds };
    const Card aceSpades{ Rank::Ace, Suit::Spades };

    ReckonerTracker tracker;
    tracker.initRound(n, 1, 0, 0, std::nullopt);
    tracker.live = cardsToMask({ aceHearts, aceDiamonds, aceSpades }, n);
    tracker.voidMask[1] = static_cast<std::uint8_t>(1 << static_cast<unsigned int>(Suit::Diamonds));
    tracker.voidMask[2] = static_cast<std::uint8_t>(1 << static_cast<unsigned int>(Suit::Hearts));

    std::mt19937 rng(2026);
    const auto samples = Sampler::drawSamples(3000, tracker, 0, rng);

    const Mask spade = cardBit(cardToId(aceSpades, n));
    float spadeWithSeat1 = 0.0f;
    for(const auto& s : samples)
    {
        if((s.hands[1] & spade) != 0)
            spadeWithSeat1 += s.weight;
    }

    CHECK(spadeWithSeat1 == Approx(1.0f / 3.0f).margin(0.03f));
}

TEST_CASE("Sampler: deals count the same even when the dealing makes them very uneven",
          "[reckoner][sampler]")
{
    // Three seats lacking different suits make some deals so much likelier than others that the
    // weights look too uneven to trust. Seat 3 holds three or more of the six hidden hearts in 88% of
    // the deals that fit, though it is dealt them only a third of the time.
    const unsigned int n = 4;
    const auto& profile = getDeckProfile(n);
    const auto suitMask = [&](Suit s)
    {
        return profile.suitMasks[static_cast<unsigned int>(s)];
    };
    const auto lacks = [](std::initializer_list<Suit> suits)
    {
        unsigned int mask = 0;
        for(const Suit s : suits)
            mask |= 1U << static_cast<unsigned int>(s);
        return static_cast<std::uint8_t>(mask);
    };

    ReckonerTracker tracker;
    tracker.initRound(n, 5, 0, 0, std::nullopt);
    const Mask shownHearts =
        cardsToMask({ { Rank::Seven, Suit::Hearts }, { Rank::Eight, Suit::Hearts } }, n);
    tracker.live = (suitMask(Suit::Hearts) & ~shownHearts) | suitMask(Suit::Diamonds)
                 | suitMask(Suit::Spades);
    tracker.voidMask[1] = lacks({ Suit::Hearts, Suit::Diamonds });
    tracker.voidMask[2] = lacks({ Suit::Hearts, Suit::Spades });
    tracker.voidMask[3] = lacks({ Suit::Diamonds });

    std::mt19937 rng(2026);
    const auto samples = Sampler::drawSamples(2000, tracker, 0, rng);

    float threeHeartsWithSeat3 = 0.0f;
    for(const auto& s : samples)
    {
        if(std::popcount(s.hands[3] & suitMask(Suit::Hearts)) >= 3)
            threeHeartsWithSeat3 += s.weight;
    }

    CHECK(threeHeartsWithSeat3 == Approx(0.881f).margin(0.06f));
}
