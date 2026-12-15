#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "GameHarness.h"
#include "ScriptedMoveProvider.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/IGameObserver.h>
#include <romanian_whist/RoundSetup.h>
#include <romanian_whist/Snapshot.h>
#include <romanian_whist/strategies/FirstCardStrategy.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::test;

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::MessageMatches;

namespace
{
const Card AceClubs{ Rank::Ace, Suit::Clubs };
const Card KingClubs{ Rank::King, Suit::Clubs };
const Card QueenClubs{ Rank::Queen, Suit::Clubs };
const Card JackClubs{ Rank::Jack, Suit::Clubs };
const Card TenClubs{ Rank::Ten, Suit::Clubs };
const Card NineClubs{ Rank::Nine, Suit::Clubs };
const Card AceSpades{ Rank::Ace, Suit::Spades };
const Card KingSpades{ Rank::King, Suit::Spades };
const Card QueenSpades{ Rank::Queen, Suit::Spades };
const Card JackSpades{ Rank::Jack, Suit::Spades };
const Card NineSpades{ Rank::Nine, Suit::Spades };
const Card SevenDiamonds{ Rank::Seven, Suit::Diamonds };
const Card EightDiamonds{ Rank::Eight, Suit::Diamonds };
const Card NineDiamonds{ Rank::Nine, Suit::Diamonds };
const Card JackHearts{ Rank::Jack, Suit::Hearts };
const Card TenHearts{ Rank::Ten, Suit::Hearts };

std::unique_ptr<IMoveProvider> dummyProvider()
{
    return std::make_unique<AiMoveProvider>(std::make_unique<FirstCardStrategy>());
}

std::vector<std::unique_ptr<IMoveProvider>> dummyProviders(unsigned int count)
{
    std::vector<std::unique_ptr<IMoveProvider>> providers;

    for(unsigned int i = 0; i < count; i++)
        providers.push_back(dummyProvider());

    return providers;
}

// A setup of `seatCount` seats playing `rounds`. The standard schedule's three
// settings are set to something else, so a given schedule is seen to override them.
GameSetup setupWith(unsigned int seatCount, std::vector<RoundSetup> rounds, std::uint32_t seed = 1u)
{
    GameSetup setup = buildSetup(GameStructure::S_818, dummyProviders(seatCount), seed, true, true);
    setup.rounds = std::move(rounds);

    return setup;
}

RoundSetup shuffledRound(unsigned int cards, RoundType type = RoundType::Normal)
{
    RoundSetup round;
    round.cards = cards;
    round.type = type;

    return round;
}

// The lesson's deal: four seats, three cards each, hearts trump.
RoundSetup lessonRound()
{
    RoundSetup round;
    round.cards = 3;
    round.hands = {
        { AceClubs, AceSpades, SevenDiamonds },
        { KingClubs, NineSpades, NineDiamonds },
        { QueenClubs, JackClubs, TenClubs },
        { NineClubs, JackHearts, EightDiamonds },
    };
    round.trump = TenHearts;

    return round;
}

// The pack of a table of `seatCount`, listed here on its own rather than read
// from the engine, so that a pack the engine got wrong is not agreed with. The
// lowest ranks are docs/RULES.md's: Ace down to Jack for 2 seats, and so on.
std::vector<Card> packOf(unsigned int seatCount)
{
    const std::array<Rank, 5> lowest = { Rank::Jack, Rank::Nine, Rank::Seven, Rank::Five,
                                         Rank::Three };
    const int first = static_cast<int>(lowest.at(seatCount - 2));

    std::vector<Card> pack;

    for(int s = 0; s < 4; s++)
        for(int r = first; r <= static_cast<int>(Rank::Ace); r++)
            pack.emplace_back(static_cast<Rank>(r), static_cast<Suit>(s));

    return pack;
}

// A fixed deal of `cards` for every seat, from the pack reversed and turned by
// `shift`, so no two deals read the same and none reads in pack order.
RoundSetup fixedRound(unsigned int seatCount, unsigned int cards, std::size_t shift)
{
    std::vector<Card> order = packOf(seatCount);
    std::reverse(order.begin(), order.end());
    std::rotate(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(shift % order.size()),
                order.end());

    RoundSetup round;
    round.cards = cards;

    for(unsigned int seat = 0; seat < seatCount; seat++)
    {
        const auto first = order.begin() + static_cast<std::ptrdiff_t>(cards * seat);
        round.hands.emplace_back(first, first + static_cast<std::ptrdiff_t>(cards));
    }

    if(cards < 8)
        round.trump = order[cards * seatCount];

    return round;
}

// Plays the cards it is told, by name and in order, and bids as told. The
// engine still judges every move, so a script that breaks a rule fails here.
class NamedMoveProvider : public IMoveProvider
{
private:
    std::vector<unsigned int> bids;
    std::vector<Card> cards;
    std::size_t betsMade = 0;
    std::size_t cardsPlayed = 0;

public:
    NamedMoveProvider(std::vector<unsigned int> _bids, std::vector<Card> _cards)
        : bids(std::move(_bids)), cards(std::move(_cards))
    {
    }

    unsigned int makeBet(const BetContext&) override { return bids.at(betsMade++); }

    std::optional<std::size_t> playCard(const PlayContext& context) override
    {
        const Card wanted = cards.at(cardsPlayed++);
        const auto found = std::find(context.hand.begin(), context.hand.end(), wanted);

        REQUIRE(found != context.hand.end());

        return static_cast<std::size_t>(std::distance(context.hand.begin(), found));
    }
};

std::unique_ptr<IMoveProvider> named(std::vector<unsigned int> bids, std::vector<Card> cards)
{
    return std::make_unique<NamedMoveProvider>(std::move(bids), std::move(cards));
}

// What each round dealt, taken when the round starts.
struct DealRecord
{
    std::vector<std::vector<Card>> hands;
    std::optional<Card> trump;
};

struct DealRecorder : IGameObserver
{
    std::vector<DealRecord> deals;

    void onRoundStarted(const GameEngine& engine) override
    {
        DealRecord deal;

        for(const Player& player : engine.getPlayers())
            deal.hands.push_back(player.getHand());

        deal.trump = engine.getCurrentTrumpCard();
        deals.push_back(std::move(deal));
    }
};

void requireRejected(unsigned int seatCount, std::vector<RoundSetup> rounds,
                     const std::string& mention)
{
    GameEngine engine;

    REQUIRE_THROWS_MATCHES(engine.start(setupWith(seatCount, std::move(rounds))),
                           std::invalid_argument, MessageMatches(ContainsSubstring(mention)));

    // A rejected start applies none of the setup.
    REQUIRE(engine.getStatus() == GameStatus::NotStarted);
    REQUIRE(engine.getPlayerCount() == 0);
    REQUIRE(engine.getRoundCount() == 0);
}
}

TEST_CASE("A given schedule is played as given", "[given-schedule]")
{
    // setupWith() raises the standard schedule's settings, and none of them may
    // add a round or change a type.
    std::vector<RoundSetup> rounds{
        shuffledRound(2),
        shuffledRound(5),
        shuffledRound(1, RoundType::Forehead),
        shuffledRound(8),
        shuffledRound(1, RoundType::Hidden),
        shuffledRound(1),
    };

    struct Watcher : IGameObserver
    {
        std::vector<unsigned int> trickCounts;
        std::vector<RoundType> types;
        std::vector<unsigned int> openers;
        std::vector<std::size_t> tricksPlayed;
        std::vector<unsigned int> indexes;

        void onRoundStarted(const GameEngine& engine) override
        {
            indexes.push_back(engine.getCurrentRoundIndex());
            trickCounts.push_back(engine.getCurrentRoundTrickCount());
            types.push_back(engine.getCurrentRoundType());
            openers.push_back(engine.getRoundLeaderSeat().index);
        }

        void onRoundScored(const GameEngine& engine) override
        {
            tricksPlayed.push_back(engine.getCurrentRound().getPlayedTrickCount());
        }
    } watcher;

    GameEngine engine;
    engine.addObserver(&watcher);
    engine.start(setupWith(3, rounds));

    REQUIRE(engine.getRoundCount() == rounds.size());

    for(unsigned int i = 0; i < rounds.size(); i++)
    {
        REQUIRE(engine.getRound(i).getTrickCount() == rounds[i].cards);
        REQUIRE(engine.getRound(i).getRoundType() == rounds[i].type);
    }

    engine.run();

    REQUIRE(engine.getStatus() == GameStatus::Finished);
    REQUIRE(watcher.indexes == std::vector<unsigned int>{ 0, 1, 2, 3, 4, 5 });
    REQUIRE(watcher.trickCounts == std::vector<unsigned int>{ 2, 5, 1, 8, 1, 1 });
    REQUIRE(watcher.tricksPlayed == std::vector<std::size_t>{ 2, 5, 1, 8, 1, 1 });
    REQUIRE(watcher.types
            == std::vector<RoundType>{ RoundType::Normal, RoundType::Normal, RoundType::Forehead,
                                       RoundType::Normal, RoundType::Hidden, RoundType::Normal });

    // Seat 0 opens the first round and the opener moves on one seat a round.
    REQUIRE(watcher.openers == std::vector<unsigned int>{ 0, 1, 2, 0, 1, 2 });
}

TEST_CASE("The standard schedule written out as a given one plays the same game",
          "[given-schedule]")
{
    // Same seed, same providers, and no fixed deal, so the generator is drawn
    // from identically: the only difference is where the schedule came from.
    for(const GameStructure structure : { GameStructure::S_181, GameStructure::S_818 })
        for(unsigned int seats = 2; seats <= 6; seats++)
        {
            GameEngine standard;
            RoundRecorder standardRecorder;
            standard.addObserver(&standardRecorder);
            standard.start(buildSetup(structure, buildRoundRobinProviders(seats), 7u, true, true));

            std::vector<RoundSetup> rounds;

            for(unsigned int i = 0; i < standard.getRoundCount(); i++)
                rounds.push_back(shuffledRound(standard.getRound(i).getTrickCount(),
                                               standard.getRound(i).getRoundType()));

            standard.run();

            GameEngine given;
            RoundRecorder givenRecorder;
            given.addObserver(&givenRecorder);

            GameSetup setup = buildSetup(structure, buildRoundRobinProviders(seats), 7u, false,
                                         false);
            setup.rounds = std::move(rounds);
            given.start(std::move(setup));
            given.run();

            INFO("seats " << seats);
            REQUIRE(given.getRoundCount() == standard.getRoundCount());
            REQUIRE(finalScores(given) == finalScores(standard));
            REQUIRE(givenRecorder.record == standardRecorder.record);
        }
}

TEST_CASE("A fixed deal deals exactly those hands and that trump", "[given-schedule]")
{
    // Every table size and every round size, so the indexing that dealCards()
    // reads is checked at each: 8 rounds, one for each card count.
    for(unsigned int seats = 2; seats <= 6; seats++)
    {
        std::vector<RoundSetup> rounds;

        for(unsigned int cards = 1; cards <= 8; cards++)
            rounds.push_back(fixedRound(seats, cards, cards * 5 + seats));

        DealRecorder recorder;
        GameEngine engine;
        engine.addObserver(&recorder);
        engine.start(setupWith(seats, rounds));
        engine.run();

        INFO("seats " << seats);
        REQUIRE(recorder.deals.size() == rounds.size());

        for(std::size_t i = 0; i < rounds.size(); i++)
        {
            INFO("round " << i);
            REQUIRE(recorder.deals[i].hands == rounds[i].hands);
            REQUIRE(recorder.deals[i].trump == rounds[i].trump);
        }

        // Still the whole pack after being arranged eight times over.
        std::vector<Card> deck(engine.getDeck().begin(), engine.getDeck().end());
        std::vector<Card> pack = packOf(seats);

        REQUIRE(deck.size() == pack.size());
        REQUIRE(std::is_permutation(deck.begin(), deck.end(), pack.begin()));
    }
}

TEST_CASE("A shuffled round among fixed ones is still shuffled from the seed", "[given-schedule]")
{
    RoundSetup forehead;
    forehead.cards = 1;
    forehead.type = RoundType::Forehead;
    forehead.hands = { { AceSpades }, { KingSpades }, { QueenSpades }, { JackSpades } };
    forehead.trump = TenHearts;

    const std::vector<RoundSetup> rounds{ lessonRound(), shuffledRound(2), forehead,
                                          shuffledRound(4) };

    auto play = [&rounds](std::uint32_t seed)
    {
        DealRecorder recorder;
        GameEngine engine;
        engine.addObserver(&recorder);
        engine.start(setupWith(4, rounds, seed));
        engine.run();

        return recorder.deals;
    };

    const std::vector<DealRecord> first = play(11u);
    const std::vector<DealRecord> again = play(11u);
    const std::vector<DealRecord> other = play(12u);

    REQUIRE(first.size() == 4);

    SECTION("the fixed rounds are dealt as given whatever the seed")
    {
        for(const std::vector<DealRecord>& deals : { first, other })
        {
            REQUIRE(deals[0].hands == rounds[0].hands);
            REQUIRE(deals[0].trump == rounds[0].trump);
            REQUIRE(deals[2].hands == rounds[2].hands);
            REQUIRE(deals[2].trump == rounds[2].trump);
        }
    }

    SECTION("the shuffled rounds follow the seed")
    {
        REQUIRE(again[1].hands == first[1].hands);
        REQUIRE(again[3].hands == first[3].hands);
        REQUIRE(other[1].hands != first[1].hands);
    }

    SECTION("a shuffled round still deals a hand of the right size and no card twice")
    {
        for(const std::size_t index : { std::size_t{ 1 }, std::size_t{ 3 } })
        {
            const DealRecord& deal = first[index];
            std::vector<Card> dealt;

            for(const std::vector<Card>& hand : deal.hands)
            {
                REQUIRE(hand.size() == rounds[index].cards);
                dealt.insert(dealt.end(), hand.begin(), hand.end());
            }

            REQUIRE(deal.trump.has_value() == (rounds[index].cards < 8));

            if(deal.trump)
                dealt.push_back(*deal.trump);

            for(std::size_t i = 0; i < dealt.size(); i++)
                for(std::size_t j = i + 1; j < dealt.size(); j++)
                    REQUIRE(dealt[i] != dealt[j]);
        }
    }
}

TEST_CASE("The lesson deal plays to the end as scripted", "[given-schedule]")
{
    // Seat 0: A clubs, A spades, 7 diamonds. Seat 1: K clubs, 9 spades, 9 diamonds.
    // Seat 2: Q clubs, J clubs, 10 clubs. Seat 3: 9 clubs, J hearts, 8 diamonds.
    // Hearts are trump. Seat 3 wants 1, which is the bid it may not make.
    std::vector<std::unique_ptr<IMoveProvider>> providers;
    providers.push_back(named({ 2 }, { AceClubs, AceSpades, SevenDiamonds }));
    providers.push_back(named({ 0 }, { KingClubs, NineSpades, NineDiamonds }));
    providers.push_back(named({ 0 }, { QueenClubs, JackClubs, TenClubs }));
    providers.push_back(named({ 2 }, { NineClubs, JackHearts, EightDiamonds }));

    struct Watcher : IGameObserver
    {
        std::vector<std::pair<unsigned int, unsigned int>> bids;
        std::vector<std::optional<unsigned int>> forbiddenAtRequest;
        std::vector<std::pair<unsigned int, Card>> plays;
        std::vector<std::pair<unsigned int, unsigned int>> winners;
        std::vector<Seat> trickLeaders;
        bool oneBidLegalForSeat3 = true;
        unsigned int snapshotRoundCount = 0;
        unsigned int snapshotTrickCount = 0;
        std::optional<Card> snapshotTrump;

        void onRoundStarted(const GameEngine& engine) override
        {
            const GameSnapshot snapshot = snapshotFrom(engine, Seat{ 2 });

            snapshotRoundCount = snapshot.roundCount;
            snapshotTrickCount = snapshot.trickCount;
            snapshotTrump = snapshot.trump;
        }

        void onBetRequested(const GameEngine& engine, Seat seat) override
        {
            forbiddenAtRequest.push_back(engine.getForbiddenBet());

            if(seat.index == 3)
                oneBidLegalForSeat3 = engine.isBetLegal(1);
        }

        void onBetPlaced(const GameEngine&, Seat seat, unsigned int bet) override
        {
            bids.emplace_back(seat.index, bet);
        }

        void onTrickStarted(const GameEngine&, unsigned int, Seat leader) override
        {
            trickLeaders.push_back(leader);
        }

        void onCardPlayed(const GameEngine&, Seat seat, const Card& card) override
        {
            plays.emplace_back(seat.index, card);
        }

        void onTrickWon(const GameEngine&, Seat winner, unsigned int trickNumber) override
        {
            winners.emplace_back(trickNumber, winner.index);
        }
    } watcher;

    GameEngine engine;
    engine.addObserver(&watcher);

    GameSetup setup = buildSetup(GameStructure::S_181, std::move(providers), 1u);
    setup.rounds = { lessonRound() };
    engine.start(std::move(setup));

    REQUIRE(engine.getRoundCount() == 1);

    engine.run();

    REQUIRE(engine.getStatus() == GameStatus::Finished);

    REQUIRE(watcher.snapshotRoundCount == 1);
    REQUIRE(watcher.snapshotTrickCount == 3);
    REQUIRE(watcher.snapshotTrump == TenHearts);

    using Bid = std::pair<unsigned int, unsigned int>;
    REQUIRE(watcher.bids == std::vector<Bid>{ { 0, 2 }, { 1, 0 }, { 2, 0 }, { 3, 2 } });

    // Only the last bidder is held to a bid: 2 + 0 + 0 + 1 would be 3 tricks.
    REQUIRE(watcher.forbiddenAtRequest
            == std::vector<std::optional<unsigned int>>{ std::nullopt, std::nullopt, std::nullopt,
                                                         1u });
    REQUIRE_FALSE(watcher.oneBidLegalForSeat3);

    using Play = std::pair<unsigned int, Card>;
    const std::vector<Play> expectedPlays{
        { 0, AceClubs },      { 1, KingClubs },     { 2, QueenClubs },   { 3, NineClubs },
        { 0, AceSpades },     { 1, NineSpades },    { 2, JackClubs },    { 3, JackHearts },
        { 3, EightDiamonds }, { 0, SevenDiamonds }, { 1, NineDiamonds }, { 2, TenClubs },
    };

    REQUIRE(watcher.plays == expectedPlays);

    // Seat 0 wins with the highest club, seat 3 with the only trump, and seat 1
    // with the highest diamond, though seat 2's 10 of clubs is the higher card.
    using Won = std::pair<unsigned int, unsigned int>;
    REQUIRE(watcher.winners == std::vector<Won>{ { 1, 0 }, { 2, 3 }, { 3, 1 } });

    REQUIRE(watcher.trickLeaders[0] == Seat{ 0 });
    REQUIRE(watcher.trickLeaders[1] == Seat{ 0 });
    REQUIRE(watcher.trickLeaders[2] == Seat{ 3 });

    REQUIRE(finalScores(engine) == std::vector<int>{ -1, -1, 5, -1 });

    const std::vector<Standing> winners = engine.getWinners();

    REQUIRE(winners.size() == 1);
    REQUIRE(winners[0].seat == Seat{ 2 });
}

TEST_CASE("Streaks count the rounds given, and skip a one-card round", "[given-schedule]")
{
    // Seat 0 holds the higher spades, so it wins every trick whoever opens and
    // bids what it wins; seat 1 bids 1 and wins nothing. The 1-card third round
    // must not break or advance either run, so the +10 and the -10 come sixth.
    auto dealOf = [](unsigned int cards, std::vector<Card> first, std::vector<Card> second)
    {
        RoundSetup setup;
        setup.cards = cards;
        setup.hands = { std::move(first), std::move(second) };
        setup.trump = JackHearts;

        return setup;
    };

    const std::vector<Card> high{ AceSpades, KingSpades };
    const std::vector<Card> low{ QueenSpades, JackSpades };

    std::vector<RoundSetup> rounds;
    for(const unsigned int cards : { 2u, 2u, 1u, 2u, 2u, 2u })
        rounds.push_back(cards == 2 ? dealOf(2, high, low)
                                    : dealOf(1, { AceSpades }, { QueenSpades }));

    auto scripted = [](std::vector<unsigned int> bids)
    {
        auto provider = std::make_unique<ScriptedMoveProvider>();
        provider->bids = std::move(bids);

        return provider;
    };

    std::vector<std::unique_ptr<IMoveProvider>> providers;
    providers.push_back(scripted({ 2, 2, 1, 2, 2, 2 }));
    providers.push_back(scripted({ 1, 1, 1, 1, 1, 1 }));

    struct Totals : IGameObserver
    {
        std::vector<std::vector<int>> bySeat{ {}, {} };

        void onRoundComplete(const GameEngine& engine) override
        {
            bySeat[0].push_back(engine.getTotalScore(Seat{ 0 }));
            bySeat[1].push_back(engine.getTotalScore(Seat{ 1 }));
        }
    } totals;

    GameEngine engine;
    engine.addObserver(&totals);

    GameSetup setup = buildSetup(GameStructure::S_181, std::move(providers), 1u);
    setup.rounds = std::move(rounds);
    engine.start(std::move(setup));
    engine.run();

    REQUIRE(totals.bySeat[0] == std::vector<int>{ 7, 14, 20, 27, 34, 51 });
    REQUIRE(totals.bySeat[1] == std::vector<int>{ -1, -2, -3, -4, -5, -16 });
}

TEST_CASE("A fixed Forehead or Hidden round of one card is accepted", "[given-schedule]")
{
    RoundSetup forehead = fixedRound(4, 1, 3);
    forehead.type = RoundType::Forehead;

    RoundSetup hidden = fixedRound(4, 1, 9);
    hidden.type = RoundType::Hidden;

    GameEngine engine;
    REQUIRE_NOTHROW(engine.start(setupWith(4, { forehead, hidden })));
    REQUIRE_NOTHROW(engine.run());
    REQUIRE(engine.getStatus() == GameStatus::Finished);
}

TEST_CASE("GameEngine::start rejects a schedule that cannot be dealt", "[given-schedule]")
{
    RoundSetup valid = lessonRound();

    SECTION("the lesson deal itself is accepted")
    {
        GameEngine engine;
        REQUIRE_NOTHROW(engine.start(setupWith(4, { valid })));
    }

    SECTION("a round of no cards")
    {
        requireRejected(4, { shuffledRound(0) }, "0 cards");
    }

    SECTION("a round of more than 8 cards")
    {
        requireRejected(4, { shuffledRound(9) }, "9 cards");
    }

    SECTION("a Forehead round of more than one card")
    {
        requireRejected(4, { shuffledRound(2, RoundType::Forehead) }, "one-card");
    }

    SECTION("a Hidden round of more than one card, with hands")
    {
        RoundSetup round = valid;
        round.type = RoundType::Hidden;

        requireRejected(4, { round }, "one-card");
    }

    SECTION("too few hands")
    {
        RoundSetup round = valid;
        round.hands.pop_back();

        requireRejected(4, { round }, "3 hands for 4 seats");
    }

    SECTION("too many hands")
    {
        RoundSetup round = valid;
        round.hands.push_back({ EightDiamonds, SevenDiamonds, NineDiamonds });

        requireRejected(4, { round }, "5 hands for 4 seats");
    }

    SECTION("a hand of too few cards")
    {
        RoundSetup round = valid;
        round.hands[1].pop_back();

        requireRejected(4, { round }, "seat 1 a hand of 2 cards, not 3");
    }

    SECTION("a hand of too many cards")
    {
        RoundSetup round = valid;
        round.hands[3].push_back(Card(Rank::Eight, Suit::Spades));

        requireRejected(4, { round }, "seat 3 a hand of 4 cards, not 3");
    }

    SECTION("a card outside the pack of this table")
    {
        // A 4-player pack starts at the 7, so the 6 is a card of a bigger table.
        RoundSetup round = valid;
        round.hands[2][0] = Card(Rank::Six, Suit::Hearts);

        requireRejected(4, { round }, "6H, which is not in the pack for 4 seats");
    }

    SECTION("a trump outside the pack of this table")
    {
        RoundSetup round = valid;
        round.trump = Card(Rank::Two, Suit::Hearts);

        requireRejected(4, { round }, "2H, which is not in the pack");
    }

    SECTION("a card dealt to two seats")
    {
        RoundSetup round = valid;
        round.hands[1][0] = AceClubs;

        requireRejected(4, { round }, "deals AC twice");
    }

    SECTION("a card twice in one hand")
    {
        RoundSetup round = valid;
        round.hands[0][1] = AceClubs;

        requireRejected(4, { round }, "deals AC twice");
    }

    SECTION("a trump that is also in a hand")
    {
        RoundSetup round = valid;
        round.trump = NineDiamonds;

        requireRejected(4, { round }, "deals 9D twice");
    }

    SECTION("a fixed round below 8 cards with no trump")
    {
        RoundSetup round = valid;
        round.trump.reset();

        requireRejected(4, { round }, "needs a trump");
    }

    SECTION("a trump for a round of 8")
    {
        RoundSetup round = fixedRound(4, 8, 0);
        round.trump = AceClubs;

        requireRejected(4, { round }, "has no trump");
    }

    SECTION("a trump for a round that is shuffled")
    {
        RoundSetup round = shuffledRound(3);
        round.trump = TenHearts;

        requireRejected(4, { round }, "takes no trump of its own");
    }

    SECTION("a round of 8 with a hand of 7")
    {
        RoundSetup round = fixedRound(4, 8, 0);
        round.hands[0].pop_back();

        requireRejected(4, { round }, "seat 0 a hand of 7 cards, not 8");
    }

    SECTION("the message names the round that is wrong")
    {
        RoundSetup bad = valid;
        bad.hands.pop_back();

        requireRejected(4, { shuffledRound(2), valid, bad }, "rounds[2]");
    }

    SECTION("a table of another size judges a deal by its own pack and seats")
    {
        requireRejected(3, { fixedRound(4, 3, 0) }, "4 hands for 3 seats");

        // A 3-player pack starts at the 9, so the 7 of diamonds is out of it.
        RoundSetup round = fixedRound(3, 3, 0);
        round.hands[0][0] = SevenDiamonds;

        requireRejected(3, { round }, "7D, which is not in the pack for 3 seats");
    }
}

TEST_CASE("A rejected schedule leaves the engine startable", "[given-schedule]")
{
    GameEngine engine;
    RoundSetup bad = lessonRound();
    bad.trump.reset();

    REQUIRE_THROWS_AS(engine.start(setupWith(4, { bad })), std::invalid_argument);
    REQUIRE_FALSE(engine.isSetUp());

    REQUIRE_NOTHROW(engine.start(setupWith(4, { lessonRound() })));
    REQUIRE(engine.getRoundCount() == 1);
}
