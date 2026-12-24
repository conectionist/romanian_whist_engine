#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "GameHarness.h"
#include "reckoner_check/Jobs.h"
#include "reckoner_check/Measure.h"
#include "reckoner_check/Report.h"
#include "reckoner_check/Situations.h"

#include <romanian_whist/GameEngine.h>
#include <romanian_whist/IGameObserver.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <initializer_list>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

using namespace romanian_whist;
using namespace romanian_whist::check;
using namespace romanian_whist::test;
using Catch::Matchers::ContainsSubstring;

namespace
{
const std::string kDirectory = WHIST_RECKONER_CHECK_DIR;

std::string joinLines(const std::vector<std::string>& lines)
{
    std::string text;

    for(const std::string& line : lines)
        text += line + "\n";

    return text;
}

// Three players, three cards, seat 0 bids last, and 1 is the bid it may not make. Line 2 is the
// situation, line 11 the first label.
std::vector<std::string> bidLines()
{
    return { "# A comment, and then the situation",
             "situation 1",
             "title: Three cards",
             "players: 3",
             "cards: 3",
             "trump: KH",
             "opener: 1",
             "bids: 1:1 2:1",
             "hand: AH AD 9S",
             "decision: bid",
             "realistically best: 2",
             "probably bad: 3",
             "clearly wrong: 0" };
}

// Three players, three cards, seat 0 led and won the first trick, and now leads again. Line 2 is
// the situation, line 9 the played tricks.
std::vector<std::string> cardLines()
{
    return { "situation 1",
             "players: 3",
             "cards: 3",
             "trump: 9H",
             "opener: 0",
             "bids: 0:1 1:1 2:0",
             "played: 0:AS 1:KS 2:QS",
             "hand: 10C 9C",
             "decision: card",
             "realistically best: 10C",
             "arguable: 9C" };
}

void refuses(const std::vector<std::string>& lines, std::size_t line, const std::string& text)
{
    INFO(joinLines(lines));
    REQUIRE_THROWS_WITH(parseSituations(joinLines(lines), "broken.txt"),
                        ContainsSubstring("broken.txt:" + std::to_string(line) + ":")
                            && ContainsSubstring(text));
}

std::vector<std::string> with(std::vector<std::string> lines, std::size_t index,
                              const std::string& replacement)
{
    lines.at(index) = replacement;
    return lines;
}

} // namespace

TEST_CASE("Reckoner check: the situation files load", "[reckoner][check]")
{
    const SituationList reviewed = loadSituations(kDirectory + "/reviewed.txt");
    const SituationList random = loadSituations(kDirectory + "/random.txt");

    CHECK(reviewed.situations.size() == 66);
    CHECK(random.situations.size() == 400);
    CHECK(reviewed.fingerprint.size() == 16);

    for(const SituationList* list : { &reviewed, &random })
    {
        for(const Situation& situation : list->situations)
        {
            CAPTURE(list->fileName, situation.number);
            CHECK_FALSE(situation.choices.empty());
            CHECK(situation.hand.size() == situation.cards - situation.winners.size());
        }
    }
}

TEST_CASE("Reckoner check: a valid situation is read as the engine would hand it over",
          "[reckoner][check]")
{
    SECTION("a bid by the last bidder")
    {
        const SituationList list = parseSituations(joinLines(bidLines()), "bid.txt");
        REQUIRE(list.situations.size() == 1);
        const Situation& s = list.situations.front();

        CHECK(s.title == "Three cards");
        CHECK(s.isBid);
        CHECK(s.forbiddenBid == 1u);
        CHECK(s.bids == std::vector<unsigned int>{ 1, 1 });

        // The bids are 0, 2 and 3: 1 would make the bids add up to the three cards.
        REQUIRE(s.choices.size() == 3);
        CHECK(s.choices[0].bid == 0);
        CHECK(s.choices[0].label == Label::ClearlyWrong);
        CHECK(s.choices[1].bid == 2);
        CHECK(s.choices[1].label == Label::RealisticallyBest);
        CHECK(s.choices[2].bid == 3);
        CHECK(s.choices[2].label == Label::ProbablyBad);
    }

    SECTION("a card after a trick that was ruffed, following the suit that was led")
    {
        std::vector<std::string> lines = cardLines();
        lines[6] = "played: 0:AS 1:KS 2:10H | 2:JC";
        lines[7] = "hand: QC 9D";
        lines[9] = "clearly correct: QC";
        lines.pop_back();

        const SituationList list = parseSituations(joinLines(lines), "card.txt");
        const Situation& s = list.situations.front();

        // Seat 2 played a trump and took the first trick, so it leads the second.
        REQUIRE(s.winners.size() == 1);
        CHECK(s.winners.front().index == 2);
        CHECK(s.tricksWon == 0);
        CHECK(s.ownBid == 1);
        REQUIRE(s.trickSoFar.size() == 1);
        CHECK(s.leadSuit == Suit::Clubs);

        // Only the club may be played: the other card of the hand does not follow suit.
        REQUIRE(s.choices.size() == 1);
        CHECK(s.choices.front().text == "QC");
    }

    SECTION("the winner of a trick is the one the engine's ranking names")
    {
        std::vector<std::string> lines = cardLines();
        const SituationList list = parseSituations(joinLines(lines), "card.txt");
        const Situation& s = list.situations.front();

        // Seat 0 led the ace of spades and nobody ruffed.
        REQUIRE(s.winners.size() == 1);
        CHECK(s.winners.front().index == 0);
        CHECK(s.tricksWon == 1);
        CHECK(s.choices.size() == 2);
    }
}

TEST_CASE("Reckoner check: a broken situation file is refused with its line", "[reckoner][check]")
{
    SECTION("an unknown key")
    {
        std::vector<std::string> lines = bidLines();
        lines.push_back("colour: red");
        refuses(lines, 14, "unknown key 'colour'");
    }

    SECTION("a key given twice")
    {
        std::vector<std::string> lines = bidLines();
        lines.push_back("cards: 3");
        refuses(lines, 14, "appears twice");
    }

    SECTION("a missing key")
    {
        std::vector<std::string> lines = bidLines();
        lines.erase(lines.begin() + 8);
        refuses(lines, 2, "no 'hand' line");
    }

    SECTION("an unknown card")
    {
        refuses(with(bidLines(), 8, "hand: AH AD 9X"), 9, "'9X' is not a card");
        refuses(with(bidLines(), 8, "hand: AH AD 1S"), 9, "'1S' is not a card");
        refuses(with(bidLines(), 8, "hand: AH AD 9s"), 9, "'9s' is not a card");
    }

    SECTION("a card the pack of that many players does not hold")
    {
        const std::vector<std::string> lines = { "situation 1",   "players: 2",   "cards: 1",
                                                 "trump: KS",     "opener: 0",    "hand: 5H",
                                                 "decision: bid", "arguable: 0 1" };
        refuses(lines, 6, "5H is not in the pack of 2 players");
    }

    SECTION("a card that appears twice")
    {
        refuses(with(bidLines(), 8, "hand: AH AD KH"), 9, "KH appears twice");
        refuses(with(bidLines(), 8, "hand: AH AD AD"), 9, "AD appears twice");
    }

    SECTION("a duplicate situation number")
    {
        std::vector<std::string> lines = bidLines();
        const std::vector<std::string> second = bidLines();
        lines.insert(lines.end(), second.begin() + 1, second.end());
        refuses(lines, 14, "situation 1 appears twice");
    }

    SECTION("a trump in a round of 8, and none in a round below")
    {
        std::vector<std::string> eight = cardLines();
        eight[2] = "cards: 8";
        refuses(eight, 4, "a round of 8");

        refuses(with(bidLines(), 5, "trump: none"), 6, "turns up a trump");
    }

    SECTION("a bid that does not follow the bidding order")
    {
        refuses(with(bidLines(), 7, "bids: 2:1 1:1"), 8, "seat 1 bids next");
    }

    SECTION("a bid above the number of cards")
    {
        refuses(with(bidLines(), 7, "bids: 1:4 2:1"), 8, "not a bid from 0 to 3");
    }

    SECTION("a wrong number of bids for the decision")
    {
        refuses(with(bidLines(), 7, "bids: 1:1"), 8, "2 bids should be made, not 1");
    }

    SECTION("a last bid that makes the bids add up to the number of cards")
    {
        refuses(with(cardLines(), 5, "bids: 0:1 1:1 2:1"), 6, "add up to the number of cards");
    }

    SECTION("a trick led by the wrong seat")
    {
        refuses(with(cardLines(), 6, "played: 1:AS 2:KS 0:QS"), 7, "seat 0 plays next");
    }

    SECTION("a trick with seats out of order")
    {
        refuses(with(cardLines(), 6, "played: 0:AS 2:KS 1:QS"), 7, "seat 1 plays next");
    }

    SECTION("a decision that is not seat 0's turn")
    {
        refuses(with(cardLines(), 6, "played: 0:AS 1:KS"), 7, "seat 2's turn");
    }

    SECTION("a trick that stops short and is followed by another")
    {
        refuses(with(cardLines(), 6, "played: 0:AS 1:KS | 2:QS"), 7, "only 2 cards");
    }

    SECTION("a seat that has played more cards than it was dealt")
    {
        const std::vector<std::string> lines = { "situation 1",
                                                 "players: 2",
                                                 "cards: 1",
                                                 "trump: KS",
                                                 "opener: 0",
                                                 "bids: 0:1 1:1",
                                                 "played: 0:AH 1:JH | 0:QH",
                                                 "hand: JD",
                                                 "decision: card",
                                                 "arguable: JD" };
        refuses(lines, 7, "more cards than the 1 it was dealt");
    }

    SECTION("a hand of the wrong size")
    {
        refuses(with(cardLines(), 7, "hand: 10C 9C 8C"), 8, "should hold 2 cards, not 3");
        refuses(with(bidLines(), 8, "hand: AH AD"), 9, "should hold 3 cards, not 2");
    }

    SECTION("a bid that has cards played")
    {
        std::vector<std::string> lines = bidLines();
        lines.insert(lines.begin() + 8, "played: 1:AS");
        refuses(lines, 9, "nothing played yet");
    }

    SECTION("a card of seat 0 that was not legal when it was played")
    {
        // Seat 0 held a spade, the ten, and still threw a club on the ace of spades.
        std::vector<std::string> lines = cardLines();
        lines[4] = "opener: 2";
        lines[5] = "bids: 2:0 0:1 1:1";
        lines[6] = "played: 2:AS 0:KC 1:QS | 2:JC";
        lines[7] = "hand: 10S 9C";
        lines[9] = "realistically best: 9C";
        lines[10] = "arguable: 9C";
        lines.pop_back();
        refuses(lines, 7, "was not legal");
    }

    SECTION("a label given to a choice that is not legal")
    {
        refuses(with(bidLines(), 11, "probably bad: 1 3"), 12, "not a legal bid");
        refuses(with(bidLines(), 11, "probably bad: 3 7"), 12, "not a legal bid");
        refuses(with(bidLines(), 11, "probably bad: three"), 12, "'three' is not a bid");
        refuses(with(cardLines(), 10, "arguable: 9C KD"), 11, "not a legal card");
    }

    SECTION("a card label on a card that does not follow suit")
    {
        std::vector<std::string> lines = cardLines();
        lines[6] = "played: 0:AS 1:KS 2:10H | 2:JC";
        lines[7] = "hand: QC 9D";
        lines[9] = "clearly correct: QC";
        lines[10] = "clearly wrong: 9D";
        refuses(lines, 11, "not a legal card");
    }

    SECTION("a legal choice without a label")
    {
        std::vector<std::string> lines = bidLines();
        lines.pop_back();
        refuses(lines, 2, "0 has no label");
    }

    SECTION("a legal choice with two labels")
    {
        refuses(with(bidLines(), 12, "clearly wrong: 0 3"), 13, "3 has two labels");
        refuses(with(bidLines(), 12, "clearly wrong: 0 2"), 13, "2 has two labels");
        refuses(with(bidLines(), 12, "clearly wrong: 0 0"), 13, "0 has two labels");
    }

    SECTION("a label line that lists nothing, and a label that does not exist")
    {
        refuses(with(bidLines(), 12, "clearly wrong:"), 13, "lists no choice");
        refuses(with(bidLines(), 12, "terribly wrong: 0"), 13, "unknown key");
    }

    SECTION("text where no situation has started, and a file with none")
    {
        refuses({ "players: 3" }, 1, "before this line");
        refuses({ "# nothing here" }, 1, "no situations");
        refuses({ "situation x" }, 1, "a number");
        refuses({ "situation 1", "players 3" }, 2, "key: value");
    }
}

TEST_CASE("Reckoner check: the fingerprint ignores the line ending", "[reckoner][check]")
{
    CHECK(fingerprintOf("") == "cbf29ce484222325");
    CHECK(fingerprintOf("a") == "af63dc4c8601ec8c");
    CHECK(fingerprintOf("a\nb\n") == fingerprintOf("a\r\nb\r\n"));
    CHECK(fingerprintOf("a\nb\n") != fingerprintOf("a\nc\n"));
}

TEST_CASE("Reckoner check: the forbidden bid is the engine's", "[reckoner][check]")
{
    CHECK(forbiddenBid(5, 3, { 2, 1 }) == 2u);
    CHECK_FALSE(forbiddenBid(5, 3, { 3, 3 }).has_value());
    CHECK(forbiddenBid(5, 3, { 5, 0 }) == 0u);
    CHECK_FALSE(forbiddenBid(5, 3, { 2 }).has_value());
    CHECK(forbiddenBid(1, 2, { 0 }) == 1u);

    // The same answer as the engine's over whole games, one-card rounds included.
    struct Checker : IGameObserver
    {
        unsigned int asked = 0;
        unsigned int differing = 0;

        void onBetRequested(const GameEngine& engine, Seat seat) override
        {
            std::vector<unsigned int> bids;

            for(Seat from = engine.getRoundLeaderSeat(); from != seat;
                from = engine.getNextSeat(from))
                bids.push_back(engine.getBet(from).value_or(0));

            ++asked;

            if(forbiddenBid(engine.getCurrentRoundTrickCount(), engine.getPlayerCount(), bids)
               != engine.getForbiddenBet())
                ++differing;
        }
    };

    for(unsigned int players = 2; players <= 6; ++players)
    {
        Checker checker;
        playFullGame(GameStructure::S_181, buildRoundRobinProviders(players), 7, { &checker },
                     true);

        CAPTURE(players);
        CHECK(checker.asked > 0);
        CHECK(checker.differing == 0);
    }
}

TEST_CASE("Reckoner check: a seed is the same on every compiler", "[reckoner][check]")
{
    CHECK(deriveSeed(2026, { 1, 2, 3 }) == deriveSeed(2026, { 1, 2, 3 }));
    CHECK(deriveSeed(2026, { 1, 2, 3 }) != deriveSeed(2026, { 3, 2, 1 }));
    CHECK(deriveSeed(2026, { 1, 2, 3 }) != deriveSeed(2027, { 1, 2, 3 }));
    CHECK(deriveSeed(2026, { 1, 2 }) != deriveSeed(2026, { 1, 2, 0 }));

    // Pinned: changing the hash would give every later measurement other games.
    CHECK(deriveSeed(2026, { 1, 2, 3 }) == 0x6f817e42u);
}

TEST_CASE("Reckoner check: asking gives a legal choice, the same one for the same seed",
          "[reckoner][check]")
{
    const SituationList reviewed = loadSituations(kDirectory + "/reviewed.txt");

    for(const std::size_t index : { std::size_t{ 0 }, std::size_t{ 9 }, std::size_t{ 30 } })
    {
        const Situation& situation = reviewed.situations.at(index);

        for(const Level level : { Level::Alpha, Level::Beta })
        {
            CAPTURE(situation.number, std::string(levelName(level)));
            const std::size_t first = chooseOnce(situation, level, 5);
            CHECK(first < situation.choices.size());
            CHECK(chooseOnce(situation, level, 5) == first);

            const std::vector<unsigned int> counts = countChoices(situation, level, 6, 1);
            REQUIRE(counts.size() == situation.choices.size());
            CHECK(std::accumulate(counts.begin(), counts.end(), 0u) == 6);
        }
    }
}

// ---- targets ---------------------------------------------------------------------------------

namespace
{
using Target = std::array<double, kLabelCount>;

// Order: clearly wrong, realistically wrong, probably bad, arguable, reasonably good,
// realistically best, clearly correct.
Target target(std::initializer_list<double> values)
{
    Target result{};
    std::ranges::copy(values, result.begin());
    return result;
}
} // namespace

TEST_CASE("Reckoner check: a label a situation lacks passes its share up", "[reckoner][check]")
{
    SECTION("a clearly correct choice makes it the whole target")
    {
        CHECK(situationTarget({ Label::ClearlyCorrect, Label::ClearlyWrong }, Level::Delta)
              == target({ 0, 0, 0, 0, 0, 0, 100 }));
    }

    SECTION("all three labels present keep their shares")
    {
        CHECK(situationTarget({ Label::Arguable, Label::ReasonablyGood, Label::RealisticallyBest },
                              Level::Gamma)
              == target({ 0, 0, 0, 15, 25, 60, 0 }));
    }

    SECTION("reasonably good missing: its share goes to the best label above it")
    {
        // Delta: 5 arguable, 10 + 85 realistically best.
        CHECK(situationTarget({ Label::Arguable, Label::RealisticallyBest }, Level::Delta)
              == target({ 0, 0, 0, 5, 0, 95, 0 }));
    }

    SECTION("arguable missing: its share goes up, to reasonably good")
    {
        CHECK(situationTarget({ Label::ReasonablyGood, Label::RealisticallyBest }, Level::Beta)
              == target({ 0, 0, 0, 0, 67, 33, 0 }));
    }

    SECTION("realistically best missing, with nothing above: its share goes to the best there is")
    {
        // Alpha: 50 arguable, 30 reasonably good, and the 20 for the best joins the 30.
        CHECK(situationTarget({ Label::Arguable, Label::ReasonablyGood }, Level::Alpha)
              == target({ 0, 0, 0, 50, 50, 0, 0 }));
    }

    SECTION("only the best label present takes everything")
    {
        CHECK(situationTarget({ Label::RealisticallyBest, Label::ProbablyBad }, Level::Alpha)
              == target({ 0, 0, 0, 0, 0, 100, 0 }));
    }

    SECTION("only the lower labels present: the best of them takes everything")
    {
        CHECK(situationTarget({ Label::ProbablyBad, Label::ClearlyWrong }, Level::Gamma)
              == target({ 0, 0, 100, 0, 0, 0, 0 }));
    }

    SECTION("the target of a list is the average of its situations")
    {
        SituationResult first;
        first.labels = { Label::ClearlyWrong, Label::RealisticallyBest };
        SituationResult second;
        second.labels = { Label::ProbablyBad, Label::Arguable };
        ListResult list;
        list.situations = { first, second };

        // First: everything on realistically best. Second: everything on arguable.
        CHECK(listTarget(list, Level::Alpha) == target({ 0, 0, 0, 50, 0, 50, 0 }));
    }
}

TEST_CASE("Reckoner check: the targets of the levels", "[reckoner][check]")
{
    CHECK(targetsFor(Level::Alpha).limits == std::array<double, 3>{ 0, 0, 5 });
    CHECK(targetsFor(Level::Alpha).shares == std::array<double, 3>{ 50, 30, 20 });
    CHECK(targetsFor(Level::Beta).limits == std::array<double, 3>{ 0, 0, 1 });
    CHECK(targetsFor(Level::Beta).shares == std::array<double, 3>{ 34, 33, 33 });
    CHECK(targetsFor(Level::Gamma).limits == std::array<double, 3>{ 0, 0, 0 });
    CHECK(targetsFor(Level::Gamma).shares == std::array<double, 3>{ 15, 25, 60 });
    CHECK(targetsFor(Level::Delta).limits == std::array<double, 3>{ 0, 0, 0 });
    CHECK(targetsFor(Level::Delta).shares == std::array<double, 3>{ 5, 10, 85 });
}

// ---- a result worked out by hand ---------------------------------------------------------------

namespace
{
SituationResult situationOf(unsigned int number, const std::string& title, bool isBid,
                            std::vector<std::string> choices, std::vector<Label> labels,
                            std::vector<std::vector<unsigned int>> counts)
{
    SituationResult situation;
    situation.number = number;
    situation.title = title;
    situation.isBid = isBid;
    situation.choices = std::move(choices);
    situation.labels = std::move(labels);
    situation.counts = std::move(counts);
    return situation;
}

// Two levels, four tries, and in each list two situations. In "A king", Alpha moves from bid 0
// to bid 1 and Beta stays put; in "Two cards", Alpha's answers move a little and Beta's a lot.
ListResult exampleList(const std::string& name, bool moved)
{
    ListResult list;
    list.name = name;
    list.fingerprint = "0123456789abcdef";

    list.situations.push_back(situationOf(
        1, "A king", true, { "0", "1" }, { Label::ClearlyWrong, Label::RealisticallyBest },
        moved ? std::vector<std::vector<unsigned int>>{ { 0, 4 }, { 2, 2 } }
              : std::vector<std::vector<unsigned int>>{ { 4, 0 }, { 2, 2 } }));
    list.situations.push_back(
        situationOf(2, "Two cards", false, { "KS", "QS" }, { Label::ProbablyBad, Label::Arguable },
                    moved ? std::vector<std::vector<unsigned int>>{ { 1, 3 }, { 1, 3 } }
                          : std::vector<std::vector<unsigned int>>{ { 1, 3 }, { 3, 1 } }));
    return list;
}

// Alpha and Beta, at three tables and two sizes, four games each. `before` scores 10 everywhere;
// `after` adds the differences below to it, game by game, and 50 at the Reckoner table.
Result exampleResult(bool after)
{
    Result result;
    result.build = { "6.0.0", after ? "bbbbbbbbbbbb" : "aaaaaaaaaaaa", "GNU 13.3.0", "Release",
                     "Linux x86_64" };
    result.settings.reviewedTries = 4;
    result.settings.randomTries = 4;
    result.settings.games = 4;
    result.settings.reckonerGames = 4;
    result.settings.seed = after ? 2 : 1;
    result.settings.levels = { Level::Alpha, Level::Beta };
    result.settings.tables = { Table::Cyborgs, Table::LowRisk, Table::Reckoners };
    result.settings.players = { 2, 3 };
    result.reviewed = exampleList("reviewed", after);
    result.random = exampleList("random", after);

    // Per combination, in the order of the result: the differences for Alpha, then for Beta.
    const std::vector<std::vector<int>> alpha = {
        { 1, 1, 1, 1 }, { 2, 0, 2, 0 }, { 0, 0, 0, 0 }, { 3, 3, 3, 3 }
    };
    const std::vector<int> beta = { 4, -3, 4, -3 };
    std::size_t combination = 0;

    for(const Table table : result.settings.tables)
    {
        for(const unsigned int players : result.settings.players)
        {
            for(const Level level : result.settings.levels)
            {
                ComboResult combo;
                combo.table = table;
                combo.players = players;
                combo.level = level;
                combo.wins60 = after ? 120 : 60;
                combo.bidsMade = after ? 3 : 2;
                combo.bidsTotal = 4;

                for(std::size_t g = 0; g < 4; ++g)
                {
                    const int difference = table == Table::Reckoners ? 50
                                         : level == Level::Alpha     ? alpha[combination / 2][g]
                                                                     : beta[g];
                    combo.scores.push_back(10 + (after ? difference : 0));
                }

                result.games.push_back(combo);
                ++combination;
            }
        }
    }

    return result;
}
} // namespace

TEST_CASE("Reckoner check: shares of a list, by hand", "[reckoner][check]")
{
    const ListResult before = exampleList("reviewed", false);

    // Alpha: "A king" chose its clearly wrong bid every time, and "Two cards" chose probably bad
    // one time in four. The two situations count the same.
    const std::array<double, kLabelCount> alpha = listShares(before, 0);
    CHECK(alpha[0] == Catch::Approx(50.0));
    CHECK(alpha[2] == Catch::Approx(12.5));
    CHECK(alpha[3] == Catch::Approx(37.5));
    CHECK(alpha[5] == Catch::Approx(0.0));

    // Beta: half of "A king" on each of its labels, and "Two cards" three times in four arguable.
    const std::array<double, kLabelCount> beta = listShares(before, 1);
    CHECK(beta[0] == Catch::Approx(25.0));
    CHECK(beta[5] == Catch::Approx(25.0));
    CHECK(beta[2] == Catch::Approx(37.5));
    CHECK(beta[3] == Catch::Approx(12.5));
}

TEST_CASE("Reckoner check: when a choice counts as changed", "[reckoner][check]")
{
    CHECK(mostFrequent({ 1, 3 }) == 1);
    CHECK(mostFrequent({ 2, 2 }) == 0);
    CHECK(distance({ 4, 0 }, { 0, 4 }) == Catch::Approx(1.0));
    CHECK(distance({ 2, 2 }, { 1, 3 }) == Catch::Approx(0.25));
    CHECK(distance({ 3, 1 }, { 3, 1 }) == Catch::Approx(0.0));
}

TEST_CASE("Reckoner check: the change in points, by hand", "[reckoner][check]")
{
    const Result before = exampleResult(false);
    const Result after = exampleResult(true);

    // Alpha: the four combinations changed by 1, 1, 0 and 3, so by 1.25 on average. The second one
    // differs by 2, 0, 2, 0: a variance of 4/3 over four games leaves 1/3 for its mean, and the
    // others have none. The standard error is sqrt(1/3) / 4, and the margin 2.5758 times that.
    const PointsChange alpha = pointsChange(before, after, Level::Alpha);
    CHECK(alpha.mean == Catch::Approx(1.25));
    CHECK(alpha.margin == Catch::Approx(2.5758293 * std::sqrt(1.0 / 3.0) / 4.0));
    CHECK(alpha.real);

    // Beta: every combination differs by 4, -3, 4, -3: a mean of 0.5 and a sum of squares of 49
    // around it, so a variance of 49 / 3 over four games, which four of them add up to
    // 4 * 49 / 12. The margin is 2.5758 * sqrt(4 * 49 / 12) / 4, far above 0.5.
    const PointsChange beta = pointsChange(before, after, Level::Beta);
    CHECK(beta.mean == Catch::Approx(0.5));
    CHECK(beta.margin == Catch::Approx(2.5758293 * std::sqrt(4.0 * 49.0 / 12.0) / 4.0));
    CHECK_FALSE(beta.real);

    // The Reckoner table is left out of both, and has a change of its own.
    const PointsChange reckoners = pointsChange(before, after, Level::Beta, true);
    CHECK(reckoners.mean == Catch::Approx(50.0));
    CHECK(reckoners.margin == Catch::Approx(0.0));

    // Nothing changed: no change is real.
    const PointsChange none = pointsChange(before, before, Level::Alpha);
    CHECK(none.mean == 0.0);
    CHECK_FALSE(none.real);
}

TEST_CASE("Reckoner check: the comparison in words", "[reckoner][check]")
{
    const Result before = exampleResult(false);
    const Result after = exampleResult(true);
    const std::string report = reportCompare({ before, after }, { "old.txt", "new.txt" });

    SECTION("the situations that changed")
    {
        // "A king" moved Alpha from bid 0 to bid 1; "Two cards" moved only Beta, from KS to QS.
        CHECK_THAT(report, ContainsSubstring("1 A king: Alpha bid 0 (clearly wrong), now 1 "
                                             "(realistically best)"));
        CHECK_THAT(report, ContainsSubstring("2 Two cards: Beta card KS (probably bad), now QS "
                                             "(arguable)"));
        CHECK_THAT(report, !ContainsSubstring("1 A king: Beta"));
    }

    SECTION("how many got a better label")
    {
        // Reviewed, and random alike: one situation changed for each of the two levels, and for the
        // better. Under changed, better, worse and same label.
        const auto column = [](const std::string& text, std::size_t width)
        {
            return std::string(width - text.size(), ' ') + text;
        };
        const std::string row = column("1", 9) + column("1", 9) + column("0", 9) + column("0", 12);

        CHECK_THAT(report, ContainsSubstring("Alpha   " + row));
        CHECK_THAT(report, ContainsSubstring("Beta    " + row));
    }

    SECTION("the verdict on the points")
    {
        std::istringstream lines(report);
        std::string line;
        bool alphaReal = false;
        bool betaLuck = false;

        while(std::getline(lines, line))
        {
            if(line.rfind("Alpha", 0) == 0 && line.find("+1.25") != std::string::npos
               && line.find("0.37") != std::string::npos && line.find("real") != std::string::npos)
                alphaReal = true;

            if(line.rfind("Beta", 0) == 0 && line.find("+0.50") != std::string::npos
               && line.find("2.60") != std::string::npos
               && line.find("could be luck") != std::string::npos)
                betaLuck = true;
        }

        CHECK(alphaReal);
        CHECK(betaLuck);
    }

    SECTION("the same points in every game are no change")
    {
        const std::string same = reportCompare({ before, before }, { "old.txt", "old.txt" });
        CHECK_THAT(same, ContainsSubstring("0.00  no change"));
        CHECK_THAT(same, !ContainsSubstring("0.00  could be luck"));
    }

    SECTION("what differs besides the measurements")
    {
        CHECK_THAT(report, ContainsSubstring("seed: 1 before, 2 now"));
        CHECK_THAT(report, ContainsSubstring("commit: aaaaaaaaaaaa before, bbbbbbbbbbbb now"));
    }

    SECTION("a share that one decimal would print as 0.0 still shows")
    {
        Result rare = after;
        rare.random.situations[1].counts[0] = { 1, 4999 };

        CHECK_THAT(reportOne(rare, "new.txt"), ContainsSubstring(" <0.1  max 5 OK"));
    }

    SECTION("no table is wider than 109 columns")
    {
        std::istringstream lines(report + reportOne(after, "new.txt"));
        std::string line;

        while(std::getline(lines, line))
            CHECK(line.size() < 110);
    }
}

TEST_CASE("Reckoner check: results that cannot be compared are refused, with the reason",
          "[reckoner][check]")
{
    const Result base = exampleResult(false);

    const auto refusedFor = [&](const Result& other, const std::string& reason)
    {
        CAPTURE(reason);
        REQUIRE_THROWS_WITH(reportCompare({ base, other }, { "a.txt", "b.txt" }),
                            ContainsSubstring("cannot compare a.txt with b.txt")
                                && ContainsSubstring(reason));
    };

    Result other = base;
    other.settings.reviewedTries = 8;
    refusedFor(other, "tries for the reviewed situations differ (4 and 8)");

    other = base;
    other.settings.games = 5;
    refusedFor(other, "the games per combination differ (4 and 5)");

    other = base;
    other.settings.levels = { Level::Alpha };
    refusedFor(other, "the levels differ (Alpha Beta and Alpha)");

    other = base;
    other.reviewed.fingerprint = "ffffffffffffffff";
    refusedFor(other, "the reviewed situation files differ");

    other = base;
    other.build.compiler = "Clang 18";
    refusedFor(other, "the compilers differ (GNU 13.3.0 and Clang 18)");

    other = base;
    other.build.os = "Windows AMD64";
    refusedFor(other, "the operating systems differ");

    other = base;
    other.settings.rules.structure = GameStructure::S_818;
    refusedFor(other, "the structures differ (181 and 818)");

    other = base;
    other.settings.rules.foreheadOnes = true;
    refusedFor(other, "the Forehead one-card rounds differ (off and on)");

    // The seed, the commit and the engine version may differ: they are shown instead.
    other = base;
    other.settings.seed = 99;
    other.build.commit = "cccccccccccc";
    other.build.engineVersion = "6.1.0";
    CHECK(incompatibilities(base, other).empty());
    CHECK_THAT(reportCompare({ base, other }, { "a.txt", "b.txt" }),
               ContainsSubstring("engine version: 6.0.0 before, 6.1.0 now"));
}

TEST_CASE("Reckoner check: three results are compared with the last one", "[reckoner][check]")
{
    const Result baseline = exampleResult(false);
    const Result previous = exampleResult(true);
    const Result now = exampleResult(true);
    const std::string report = reportCompare({ baseline, previous, now },
                                             { "baseline.txt", "previous.txt", "now.txt" });

    CHECK_THAT(report, ContainsSubstring("now against baseline"));
    CHECK_THAT(report, ContainsSubstring("now against previous"));
    CHECK_THAT(report, ContainsSubstring("baseline: baseline.txt"));

    // Against the previous step nothing changed at all.
    CHECK_THAT(report, ContainsSubstring("No situation changed."));
}

// ---- the result file ---------------------------------------------------------------------------

TEST_CASE("Reckoner check: a result written and read back is the same result", "[reckoner][check]")
{
    const Result result = exampleResult(true);
    const std::string text = writeResult(result);
    const Result read = parseResult(text, "result.txt");

    CHECK(read == result);
    CHECK(writeResult(read) == text);
    CHECK(text.rfind("reckoner-check-result 1\n", 0) == 0);
    CHECK_THAT(text, ContainsSubstring("commit bbbbbbbbbbbb\n"));
    CHECK_THAT(text, ContainsSubstring("scores 10 10 10 10\n"));
}

TEST_CASE("Reckoner check: the rules of the games are kept in the result file", "[reckoner][check]")
{
    Result result = exampleResult(true);
    const std::string plain = writeResult(result);
    CHECK_THAT(plain, ContainsSubstring("reckoner-games 4\nstructure 181\nforehead-ones no\n"));

    result.settings.rules = { GameStructure::S_818, true };
    const std::string text = writeResult(result);
    CHECK_THAT(text, ContainsSubstring("structure 818\nforehead-ones yes\n"));
    CHECK(parseResult(text, "result.txt") == result);
    CHECK_THAT(reportOne(result, "result.txt"),
               ContainsSubstring("8-1-8, every one-card round Forehead"));

    // A file from before the two lines existed was 1-8-1 without Forehead one-card rounds.
    std::string old = plain;
    const std::string lines = "structure 181\nforehead-ones no\n";
    old.erase(old.find(lines), lines.size());
    CHECK(parseResult(old, "old.txt") == exampleResult(true));
}

TEST_CASE("Reckoner check: a broken result file is refused with its line", "[reckoner][check]")
{
    const std::string good = writeResult(exampleResult(true));

    const auto refusedAt =
        [&](const std::string& from, const std::string& to, const std::string& reason)
    {
        std::string text = good;
        const std::size_t at = text.find(from);
        REQUIRE(at != std::string::npos);

        // The line the change is on.
        const std::size_t line =
            1
            + static_cast<std::size_t>(std::count(text.begin(),
                                                  text.begin() + static_cast<long>(at), '\n'));
        text.replace(at, from.size(), to);

        CAPTURE(from, to);
        REQUIRE_THROWS_WITH(parseResult(text, "r.txt"),
                            ContainsSubstring("r.txt:" + std::to_string(line) + ":")
                                && ContainsSubstring(reason));
    };

    refusedAt("reckoner-check-result 1", "reckoner-check-result 2", "reads format 1");
    refusedAt("levels Alpha Beta", "levels Alpha Omega", "'Omega' is not a level");
    refusedAt("random-tries 4", "random-tries many", "'many' is not a number");
    refusedAt("structure 181", "structure 811", "'811' is not a structure");
    refusedAt("forehead-ones no", "forehead-ones maybe", "yes or no, not 'maybe'");
    refusedAt("labels clearly-wrong realistically-best", "labels clearly-wrong great",
              "'great' is not a label");
    refusedAt("Alpha 0 4\n", "Alpha 0 3\n", "do not add up to the 4 tries");
    refusedAt("scores 10 10 10 10\n", "scores 10 10 10\n", "expected 4 scores");
    refusedAt("end\n", "end\nmore\n", "more after 'end'");
}

// ---- measuring ---------------------------------------------------------------------------------

namespace
{
RunOptions tinyOptions(unsigned int threads)
{
    RunOptions options;
    options.reviewedPath = kDirectory + "/reviewed.txt";
    options.randomPath = kDirectory + "/random.txt";
    options.build = { "test", "test", "test", "test", "test" };
    options.threads = threads;
    options.situationLimit = 3;
    options.settings.reviewedTries = 3;
    options.settings.randomTries = 2;
    options.settings.games = 1;
    options.settings.reckonerGames = 1;
    options.settings.levels = { Level::Alpha, Level::Beta };
    options.settings.players = { 2 };
    return options;
}
} // namespace

TEST_CASE("Reckoner check: a small run gives the same text on one thread and on two",
          "[reckoner][check]")
{
    const Result first = measure(tinyOptions(1));
    const std::string text = writeResult(first);

    CHECK(writeResult(measure(tinyOptions(2))) == text);
    CHECK(writeResult(measure(tinyOptions(1))) == text);

    // All of it was measured: 3 situations of each list, and every table and level.
    CHECK(first.reviewed.situations.size() == 3);
    CHECK(first.random.situations.size() == 3);
    CHECK(first.games.size() == 6 * 1 * 2);

    for(const ComboResult& combo : first.games)
    {
        CAPTURE(std::string(tableKey(combo.table)), combo.players,
                std::string(levelName(combo.level)));
        CHECK(combo.scores.size() == 1);
        CHECK(combo.bidsTotal > 0);
        CHECK(combo.bidsMade <= combo.bidsTotal);
    }

    CHECK(parseResult(text, "tiny.txt") == first);
}

TEST_CASE("Reckoner check: every kind of table plays every size, in any seat", "[reckoner][check]")
{
    // The Reckoner table is left out: its opponents are the slow levels.
    for(const Table table :
        { Table::Cyborgs, Table::LowRisk, Table::Ducking, Table::Beginners, Table::Mixed })
    {
        for(unsigned int players = 2; players <= 6; ++players)
        {
            for(const unsigned int game : { 1u, players - 1 })
            {
                CAPTURE(std::string(tableKey(table)), players, game);
                const GameResult result = playGame(table, players, Level::Alpha, game, 5);

                CHECK(result.bidsTotal == 3 * players + 14);
                CHECK(result.bidsMade <= result.bidsTotal);
                CHECK(result.wins60 <= 60);

                // The same game again, to the point.
                const GameResult again = playGame(table, players, Level::Alpha, game, 5);
                CHECK(again.score == result.score);
                CHECK(again.wins60 == result.wins60);
                CHECK(again.bidsMade == result.bidsMade);
            }
        }
    }
}

TEST_CASE("Reckoner check: the rules reach the game", "[reckoner][check]")
{
    // The same cards dealt into other rounds give other scores, in at least one of a few games.
    const auto differs = [](const GameRules& rules)
    {
        for(unsigned int game = 0; game < 4; ++game)
        {
            const GameResult plain = playGame(Table::LowRisk, 3, Level::Alpha, game, 5);
            const GameResult other = playGame(Table::LowRisk, 3, Level::Alpha, game, 5, rules);

            if(plain.score != other.score || plain.bidsMade != other.bidsMade)
                return true;
        }

        return false;
    };

    CHECK(differs({ GameStructure::S_818, false }));
    CHECK(differs({ GameStructure::S_181, true }));
    CHECK_FALSE(differs({}));
}

TEST_CASE("Reckoner check: only the situations", "[reckoner][check]")
{
    RunOptions options = tinyOptions(2);
    options.situationsOnly = true;
    options.settings.games = 250;
    options.settings.rules = { GameStructure::S_818, true };

    const Result result = measure(options);
    CHECK(result.games.empty());
    CHECK(result.settings.games == 0);
    CHECK(result.settings.tables.empty());

    // No game was played by them, so they can't keep it from being compared with another run.
    CHECK(result.settings.rules == GameRules{});
    CHECK(parseResult(writeResult(result), "situations.txt") == result);
    CHECK_THAT(reportOne(result, "situations.txt"), ContainsSubstring("not measured"));
}

TEST_CASE("Reckoner check: an exception in a job comes out as an error", "[reckoner][check]")
{
    for(const unsigned int threads : { 1u, 2u })
    {
        std::atomic<unsigned int> ran{ 0 };

        CHECK_THROWS_WITH(runJobs(50, threads,
                                  [&](std::size_t i)
        {
            ++ran;

            if(i == 3)
                throw std::runtime_error("job three failed");
        }),
                          ContainsSubstring("job three failed"));
        CHECK(ran > 0);

        // Something that is not a std::exception must not end the process either.
        CHECK_THROWS_WITH(runJobs(5, threads, [](std::size_t) { throw 5; }),
                          ContainsSubstring("unknown error"));
    }

    std::atomic<unsigned int> sum{ 0 };
    runJobs(100, 2, [&](std::size_t i) { sum += static_cast<unsigned int>(i); });
    CHECK(sum == 4950);

    RunOptions options = tinyOptions(2);
    options.reviewedPath = kDirectory + "/missing.txt";
    CHECK_THROWS_WITH(measure(options), ContainsSubstring("cannot read"));

    options = tinyOptions(2);
    options.settings.randomTries = 0;
    CHECK_THROWS_WITH(measure(options), ContainsSubstring("at least 1"));
}
