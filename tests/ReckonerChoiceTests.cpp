#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "reckoner_check/Situations.h"

#include <romanian_whist/Card.h>
#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/ReckonerKnobs.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>
#include <romanian_whist/strategies/reckoner/RolloutEngine.h>
#include <romanian_whist/strategies/reckoner/Sampler.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::reckoner;
using namespace romanian_whist::check;

// How the four levels choose among their bids and cards, from the labels their own simulated deals
// give them. The levels differ in how often they settle for an arguable or a reasonably good
// choice; none plays one that makes the bid in almost no deal while another makes it in many.

namespace
{
const std::string kDirectory = WHIST_RECKONER_CHECK_DIR;
constexpr std::uint32_t seedCount = 10;
constexpr unsigned int triesPerSituation = 3;

bool hasLabel(const Situation& situation, Label label)
{
    return std::ranges::any_of(situation.choices,
                               [label](const Choice& choice) { return choice.label == label; });
}

std::string nameOf(Level level)
{
    return std::string(levelName(level));
}

const Card trumpCard{ Rank::Jack, Suit::Spades };

// The three top trumps, with the trump card itself out of every hand: nothing can beat them.
const std::vector<Card> topTrumps = { Card{ Rank::Ace, Suit::Spades },
                                      Card{ Rank::King, Suit::Spades },
                                      Card{ Rank::Queen, Suit::Spades } };

const std::vector<Card> aceOfTrumps = { Card{ Rank::Ace, Suit::Spades } };

ReckonerTracker openingRound(unsigned int playerCount, unsigned int cards)
{
    ReckonerTracker tracker;
    tracker.initRound(playerCount, cards, 0, 0, trumpCard);

    return tracker;
}

unsigned int bidWith(const ReckonerKnobs& knobs, unsigned int playerCount,
                     const std::vector<Card>& hand, std::optional<unsigned int> forbidden,
                     std::uint32_t seed)
{
    const auto cards = static_cast<unsigned int>(hand.size());
    const ReckonerTracker tracker = openingRound(playerCount, cards);
    std::mt19937 rng(seed);

    return RolloutEngine::chooseBid(cards, common::cardsToMask(hand, playerCount), forbidden,
                                    tracker, knobs, rng);
}

// Two cards each at a table of four, and the Reckoner, seat 3, plays last. The three before it
// played hearts and the 10 of hearts is winning, so with the 9 and the jack of hearts it has two
// distinct cards to choose between. The others bid 1 each.
struct LastSeat
{
    ReckonerTracker tracker;
    common::Mask hand;

    explicit LastSeat(int bid)
    {
        tracker.initRound(4, 2, 3, 0, Card{ Rank::King, Suit::Spades });
        tracker.bids[0] = 1;
        tracker.bids[1] = 1;
        tracker.bids[2] = 1;
        tracker.bids[3] = bid;
        tracker.recordCardPlayed(0, Card{ Rank::Seven, Suit::Hearts });
        tracker.recordCardPlayed(1, Card{ Rank::Eight, Suit::Hearts });
        tracker.recordCardPlayed(2, Card{ Rank::Ten, Suit::Hearts });

        hand = common::cardsToMask({ Card{ Rank::Nine, Suit::Hearts },
                                     Card{ Rank::Jack, Suit::Hearts } },
                                   4);
    }
};

std::vector<Card> distinctCards(std::mt19937& dealer, unsigned int count, unsigned int playerCount)
{
    std::vector<common::CardId> ids;
    while(ids.size() < count)
    {
        const auto id = static_cast<common::CardId>(dealer() % (8 * playerCount));
        if(std::ranges::find(ids, id) == ids.end())
            ids.push_back(id);
    }

    std::vector<Card> cards;
    for(const common::CardId id : ids)
        cards.push_back(common::idToCard(id, playerCount));

    return cards;
}

// How many of 40 first leads change when the points of the player in the lead count much more than
// the others'. The Reckoner is seat 2 of 4, and every seat bid 1.
unsigned int leadsMovedByTheLeadersWeight(const std::optional<std::vector<int>>& totals)
{
    constexpr unsigned int playerCount = 4;
    constexpr unsigned int cards = 3;

    // With a wide margin more cards count as equal, so the weights decide more often.
    ReckonerKnobs same = ReckonerKnobs::gamma();
    same.K_play = 60;
    same.margin = 1.0f;
    same.lambdaLeader = same.lambdaDefault;

    ReckonerKnobs heavier = same;
    heavier.lambdaLeader = 5.0f;

    std::mt19937 dealer(2026);
    unsigned int moved = 0;

    for(std::uint32_t deal = 0; deal < 40; ++deal)
    {
        const std::vector<Card> dealt = distinctCards(dealer, cards + 1, playerCount);
        const common::Mask hand = common::cardsToMask({ dealt[0], dealt[1], dealt[2] },
                                                      playerCount);

        ReckonerTracker tracker;
        if(totals)
        {
            tracker.initRound(playerCount, 1, 2, 2, std::nullopt);
            tracker.recordRoundEnd({}, *totals);
        }
        tracker.initRound(playerCount, cards, 2, 2, dealt[cards]);
        for(unsigned int seat = 0; seat < playerCount; ++seat)
            tracker.bids[seat] = 1;

        std::mt19937 first(deal);
        std::mt19937 second(deal);

        if(RolloutEngine::choosePlay(hand, tracker, same, first)
           != RolloutEngine::choosePlay(hand, tracker, heavier, second))
            ++moved;
    }

    return moved;
}

// What the sampler does to a generator, and nothing more.
std::mt19937 afterSampling(unsigned int count, const ReckonerTracker& tracker, common::Mask hand,
                           std::uint32_t seed)
{
    std::mt19937 rng(seed);
    static_cast<void>(Sampler::drawSamples(count, tracker, hand, rng));

    return rng;
}
} // namespace

TEST_CASE("Reckoner levels: every level bids 1 in a round of one card when the card cannot lose",
          "[reckoner][labels]")
{
    const Level level = GENERATE(Level::Alpha, Level::Beta, Level::Gamma, Level::Delta);

    for(std::uint32_t seed = 0; seed < seedCount; ++seed)
    {
        CAPTURE(nameOf(level), seed);

        REQUIRE(bidWith(knobsFor(level), 3, aceOfTrumps, std::nullopt, seed) == 1);
    }
}

TEST_CASE("Reckoner levels: the bid that is not allowed is never made", "[reckoner][labels]")
{
    const Level level = GENERATE(Level::Alpha, Level::Beta, Level::Gamma, Level::Delta);

    // Each bid is barred in turn, the best one included.
    for(unsigned int barred = 0; barred <= 3; ++barred)
    {
        for(std::uint32_t seed = 0; seed < 3; ++seed)
        {
            CAPTURE(nameOf(level), barred, seed);

            const unsigned int bid = bidWith(knobsFor(level), 6, topTrumps, barred, seed);

            REQUIRE(bid <= 3);
            REQUIRE(bid != barred);
        }
    }

    for(unsigned int barred = 0; barred <= 1; ++barred)
    {
        CAPTURE(nameOf(level), barred);

        REQUIRE(bidWith(knobsFor(level), 3, aceOfTrumps, barred, 0) == 1 - barred);
    }
}

TEST_CASE("Reckoner levels: a bid is chosen by the Reckoner's own points, not the opponents'",
          "[reckoner][labels]")
{
    // The same hands and random draws, with the opponents' points counting for nothing and then
    // for twice the Reckoner's own: the bids are the same.
    constexpr unsigned int playerCount = 4;
    constexpr unsigned int cards = 4;

    ReckonerKnobs nothing = ReckonerKnobs::delta();
    nothing.lambdaDefault = 0.0f;
    nothing.lambdaLeader = 0.0f;

    ReckonerKnobs doubled = ReckonerKnobs::delta();
    doubled.lambdaDefault = 2.0f;
    doubled.lambdaLeader = 2.0f;

    std::mt19937 dealer(2026);

    for(int hand = 0; hand < 12; ++hand)
    {
        // The hand, and then the trump card.
        std::vector<Card> held = distinctCards(dealer, cards + 1, playerCount);
        const Card trump = held.back();
        held.pop_back();

        ReckonerTracker tracker;
        tracker.initRound(playerCount, cards, 0, 0, trump);
        const common::Mask mask = common::cardsToMask(held, playerCount);

        CAPTURE(hand);

        std::mt19937 first(hand);
        std::mt19937 second(hand);

        REQUIRE(RolloutEngine::chooseBid(cards, mask, std::nullopt, tracker, nothing, first)
                == RolloutEngine::chooseBid(cards, mask, std::nullopt, tracker, doubled, second));
    }
}

TEST_CASE("Reckoner levels: the leader's weight counts only for a player strictly ahead",
          "[reckoner][labels]")
{
    SECTION("before any round is scored, nobody leads")
    {
        CHECK(leadsMovedByTheLeadersWeight(std::nullopt) == 0);
    }

    SECTION("with the top score shared, nobody leads")
    {
        CHECK(leadsMovedByTheLeadersWeight(std::vector<int>{ 6, 6, 5, 5 }) == 0);
    }

    SECTION("with one player ahead, its points weigh more")
    {
        CHECK(leadsMovedByTheLeadersWeight(std::vector<int>{ 6, 5, 5, 5 }) > 0);
    }

    SECTION("the Reckoner's own lead gives no opponent more weight")
    {
        CHECK(leadsMovedByTheLeadersWeight(std::vector<int>{ 5, 5, 6, 5 }) == 0);
    }
}

TEST_CASE("Reckoner levels: without a simulation the simple rule answers and no number is drawn",
          "[reckoner][labels]")
{
    ReckonerKnobs knobs = ReckonerKnobs::alpha();
    knobs.K_play = 0;
    knobs.K_bid = 0;

    std::mt19937 rng(9);
    const std::mt19937 untouched = rng;

    SECTION("a card is the base policy's")
    {
        const LastSeat position(1);

        // With one trick to win, the jack beats the 10 that is winning, and the 9 does not.
        const common::CardId card = RolloutEngine::choosePlay(position.hand, position.tracker,
                                                              knobs, rng);

        CHECK(common::idToCard(card, 4) == Card{ Rank::Jack, Suit::Hearts });
        CHECK(rng == untouched);
    }

    SECTION("a bid is the hand's own estimate")
    {
        CHECK(bidWith(knobs, 6, topTrumps, std::nullopt, 9) == 3);
        CHECK(bidWith(knobs, 3, aceOfTrumps, std::nullopt, 9) == 1);

        const ReckonerTracker tracker = openingRound(6, 3);
        const common::Mask mask = common::cardsToMask(topTrumps, 6);

        static_cast<void>(RolloutEngine::chooseBid(3, mask, std::nullopt, tracker, knobs, rng));
        CHECK(rng == untouched);
    }
}

TEST_CASE("Reckoner levels: a level that plays the best choice draws only what the sampler does",
          "[reckoner][labels]")
{
    const ReckonerKnobs knobs = ReckonerKnobs::gamma();

    SECTION("a card")
    {
        const LastSeat position(1);

        std::mt19937 rng(21);
        static_cast<void>(RolloutEngine::choosePlay(position.hand, position.tracker, knobs, rng));

        CHECK(rng == afterSampling(knobs.K_play, position.tracker, position.hand, 21));
    }

    SECTION("a bid for several tricks")
    {
        const ReckonerTracker tracker = openingRound(4, 3);
        const common::Mask mask = common::cardsToMask({ Card{ Rank::Ace, Suit::Hearts },
                                                        Card{ Rank::Nine, Suit::Spades },
                                                        Card{ Rank::Seven, Suit::Clubs } },
                                                      4);

        std::mt19937 rng(22);
        static_cast<void>(RolloutEngine::chooseBid(3, mask, std::nullopt, tracker, knobs, rng));

        CHECK(rng == afterSampling(knobs.K_bid, tracker, mask, 22));
    }

    SECTION("a bid for one trick")
    {
        const ReckonerTracker tracker = openingRound(4, 1);
        const common::Mask mask = common::cardsToMask({ Card{ Rank::Ten, Suit::Hearts } }, 4);

        std::mt19937 rng(23);
        static_cast<void>(RolloutEngine::chooseBid(1, mask, std::nullopt, tracker, knobs, rng));

        CHECK(rng == afterSampling(200, tracker, mask, 23));
    }
}

TEST_CASE("Reckoner levels: Alpha simulates its cards and its bids", "[reckoner][labels]")
{
    const ReckonerKnobs knobs = ReckonerKnobs::alpha();

    const LastSeat position(1);
    std::mt19937 rng(31);
    const std::mt19937 untouched = rng;

    static_cast<void>(RolloutEngine::choosePlay(position.hand, position.tracker, knobs, rng));
    CHECK_FALSE(rng == untouched);

    const ReckonerTracker tracker = openingRound(6, 3);
    std::mt19937 bidRng(32);
    const std::mt19937 bidUntouched = bidRng;

    static_cast<void>(RolloutEngine::chooseBid(3, common::cardsToMask(topTrumps, 6), std::nullopt,
                                               tracker, knobs, bidRng));
    CHECK_FALSE(bidRng == bidUntouched);
}

TEST_CASE("Reckoner levels: no level plays a choice that is certain to miss", "[reckoner][labels]")
{
    // On the reviewed list, a clearly wrong choice is certain to miss its bid while another can
    // still make it, so in every deal a level imagines the choice is made in none.
    const SituationList reviewed = loadSituations(kDirectory + "/reviewed.txt");
    const Level level = GENERATE(Level::Alpha, Level::Beta, Level::Gamma, Level::Delta);

    unsigned int checked = 0;

    for(const Situation& situation : reviewed.situations)
    {
        if(!hasLabel(situation, Label::ClearlyWrong))
            continue;

        const std::vector<unsigned int> played = countChoices(situation, level, triesPerSituation,
                                                              2026);

        for(std::size_t i = 0; i < situation.choices.size(); ++i)
        {
            if(situation.choices[i].label != Label::ClearlyWrong)
                continue;

            CAPTURE(nameOf(level), situation.number, situation.choices[i].text);
            CHECK(played[i] == 0);
        }

        ++checked;
    }

    REQUIRE(checked > 0);
}

TEST_CASE("Reckoner levels: every level plays the choice that is certain to make its bid",
          "[reckoner][labels]")
{
    // A clearly correct choice makes the bid in every deal, so even the levels that settle for
    // less than the best play it.
    const SituationList reviewed = loadSituations(kDirectory + "/reviewed.txt");
    const Level level = GENERATE(Level::Alpha, Level::Beta, Level::Gamma, Level::Delta);

    unsigned int checked = 0;

    for(const Situation& situation : reviewed.situations)
    {
        if(!hasLabel(situation, Label::ClearlyCorrect))
            continue;

        const std::vector<unsigned int> played = countChoices(situation, level, triesPerSituation,
                                                              2026);

        for(std::size_t i = 0; i < situation.choices.size(); ++i)
        {
            if(situation.choices[i].label == Label::ClearlyCorrect)
                continue;

            CAPTURE(nameOf(level), situation.number, situation.choices[i].text);
            CHECK(played[i] == 0);
        }

        ++checked;
    }

    REQUIRE(checked > 0);
}
