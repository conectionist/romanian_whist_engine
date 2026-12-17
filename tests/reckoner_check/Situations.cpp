#include "Situations.h"

#include <romanian_whist/AiMoveProvider.h>
#include <romanian_whist/BetContext.h>
#include <romanian_whist/CardValidator.h>
#include <romanian_whist/Deck.h>
#include <romanian_whist/GameEngine.h>
#include <romanian_whist/PlayContext.h>
#include <romanian_whist/RoundType.h>
#include <romanian_whist/strategies/FirstCardStrategy.h>
#include <romanian_whist/strategies/ReckonerStrategy.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace romanian_whist::check
{
namespace
{
constexpr std::array<std::string_view, kLabelCount> kLabelNames{
    "clearly wrong",   "realistically wrong", "probably bad",    "arguable",
    "reasonably good", "realistically best",  "clearly correct",
};

[[noreturn]] void refuse(const std::string& file, std::size_t line, const std::string& message)
{
    throw std::runtime_error(file + ":" + std::to_string(line) + ": " + message);
}

std::string_view trimmed(std::string_view text)
{
    const std::size_t first = text.find_first_not_of(" \t\r");

    if(first == std::string_view::npos)
        return {};

    const std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::optional<unsigned int> parseNumber(std::string_view text)
{
    const std::optional<std::uint64_t> value = parseUnsigned(text);

    if(!value || *value > 1000000)
        return std::nullopt;

    return static_cast<unsigned int>(*value);
}

std::optional<Card> parseCard(std::string_view text)
{
    if(text.size() < 2)
        return std::nullopt;

    const std::string_view rankText = text.substr(0, text.size() - 1);
    std::optional<Rank> rank;

    if(rankText == "J")
        rank = Rank::Jack;
    else if(rankText == "Q")
        rank = Rank::Queen;
    else if(rankText == "K")
        rank = Rank::King;
    else if(rankText == "A")
        rank = Rank::Ace;
    else if(const std::optional<unsigned int> value = parseNumber(rankText);
            value && *value >= 2 && *value <= 10 && rankText.front() != '0')
        rank = static_cast<Rank>(*value - 2);

    std::optional<Suit> suit;

    switch(text.back())
    {
    case 'H': suit = Suit::Hearts; break;
    case 'D': suit = Suit::Diamonds; break;
    case 'S': suit = Suit::Spades; break;
    case 'C': suit = Suit::Clubs; break;
    default:  break;
    }

    if(!rank || !suit)
        return std::nullopt;

    return Card{ *rank, *suit };
}

// The pack each table size plays with, as the engine builds it.
class PackCache
{
private:
    std::array<std::optional<Deck>, 7> packs;

public:
    const Deck& get(unsigned int players)
    {
        std::optional<Deck>& pack = packs.at(players);

        if(!pack)
        {
            GameEngine engine;
            GameSetup setup;

            for(unsigned int i = 0; i < players; ++i)
                setup.seats.push_back(SeatSetup{
                    "P" + std::to_string(i),
                    std::make_unique<AiMoveProvider>(std::make_unique<FirstCardStrategy>()) });

            engine.start(std::move(setup));
            pack = engine.getDeck();
        }

        return *pack;
    }
};

struct Entry
{
    std::size_t line = 0;
    std::string value;
};

// The lines of one situation, as read, before any rule is applied to them.
struct Block
{
    unsigned int number = 0;
    std::size_t line = 0;
    std::map<std::string, Entry> entries;
};

bool isKnownKey(const std::string& key)
{
    static const std::set<std::string> keys{ "title", "players", "cards", "trump",   "opener",
                                             "bids",  "played",  "hand",  "decision" };

    return keys.contains(key) || labelFromName(key).has_value();
}

// A seat:value token, as bids and plays are written.
std::pair<unsigned int, std::string> splitSeat(const std::string& token, const std::string& file,
                                               std::size_t line)
{
    const std::size_t colon = token.find(':');
    const std::optional<unsigned int> seat =
        colon == std::string::npos ? std::nullopt
                                   : parseNumber(std::string_view(token).substr(0, colon));

    if(!seat)
        refuse(file, line, "'" + token + "' is not seat:value");

    return { *seat, token.substr(colon + 1) };
}

Situation build(const Block& block, const std::string& file, PackCache& packs)
{
    const auto has = [&](const char* key)
    {
        return block.entries.contains(key);
    };
    const auto lineOf = [&](const char* key)
    {
        return block.entries.at(key).line;
    };
    const auto valueOf = [&](const char* key) -> const std::string&
    {
        return block.entries.at(key).value;
    };

    for(const char* key : { "players", "cards", "trump", "opener", "hand", "decision" })
    {
        if(!has(key))
            refuse(file, block.line,
                   "situation " + std::to_string(block.number) + " has no '" + key + "' line");
    }

    Situation s;
    s.number = block.number;

    if(has("title"))
        s.title = valueOf("title");

    const auto number = [&](const char* key, unsigned int low, unsigned int high)
    {
        const std::optional<unsigned int> value = parseNumber(valueOf(key));

        if(!value || *value < low || *value > high)
            refuse(file, lineOf(key),
                   std::string(key) + " must be a number from " + std::to_string(low) + " to "
                       + std::to_string(high));

        return *value;
    };

    s.players = number("players", 2, 6);
    s.cards = number("cards", 1, 8);
    s.opener = number("opener", 0, s.players - 1);

    const Deck& pack = packs.get(s.players);
    std::vector<Card> seen;

    const auto card = [&](const std::string& text, const char* key)
    {
        const std::optional<Card> parsed = parseCard(text);

        if(!parsed)
            refuse(file, lineOf(key), "'" + text + "' is not a card");

        if(!pack.contains(*parsed))
            refuse(file, lineOf(key),
                   text + " is not in the pack of " + std::to_string(s.players) + " players");

        if(std::ranges::find(seen, *parsed) != seen.end())
            refuse(file, lineOf(key), text + " appears twice in the situation");

        seen.push_back(*parsed);
        return *parsed;
    };

    if(valueOf("trump") == "none")
    {
        if(s.cards != 8)
            refuse(file, lineOf("trump"),
                   "a round of " + std::to_string(s.cards) + " turns up a trump");
    }
    else
    {
        if(s.cards == 8)
            refuse(file, lineOf("trump"), "a round of 8 deals the whole pack and has no trump");

        s.trump = card(valueOf("trump"), "trump");
    }

    const std::string& decision = valueOf("decision");

    if(decision != "bid" && decision != "card")
        refuse(file, lineOf("decision"), "decision must be bid or card");

    s.isBid = decision == "bid";

    // The bids already made, in bidding order from the opener.
    if(has("bids"))
    {
        const std::vector<std::string> tokens = splitWords(valueOf("bids"));

        if(tokens.size() > s.players)
            refuse(file, lineOf("bids"), "more bids than players");

        for(std::size_t i = 0; i < tokens.size(); ++i)
        {
            const auto [seat, text] = splitSeat(tokens[i], file, lineOf("bids"));
            const unsigned int expected = (s.opener + static_cast<unsigned int>(i)) % s.players;
            const std::optional<unsigned int> bid = parseNumber(text);

            if(seat != expected)
                refuse(file, lineOf("bids"),
                       "bid " + std::to_string(i + 1) + " is from seat " + std::to_string(seat)
                           + ", but seat " + std::to_string(expected) + " bids next");

            if(!bid || *bid > s.cards)
                refuse(file, lineOf("bids"),
                       "'" + text + "' is not a bid from 0 to " + std::to_string(s.cards));

            if(i + 1 == s.players && *bid == forbiddenBid(s.cards, s.players, s.bids))
                refuse(file, lineOf("bids"),
                       "the last bid of " + text + " makes the bids add up to the number of cards");

            s.bids.push_back(*bid);
        }
    }

    const std::size_t seatsBeforeMe = (s.players - s.opener) % s.players;
    const std::size_t bidsExpected = s.isBid ? seatsBeforeMe : s.players;

    if(s.bids.size() != bidsExpected)
        refuse(file, has("bids") ? lineOf("bids") : block.line,
               "seat 0 is next to " + std::string(s.isBid ? "bid" : "play") + ", so "
                   + std::to_string(bidsExpected) + " bids should be made, not "
                   + std::to_string(s.bids.size()));

    if(s.isBid && has("played"))
        refuse(file, lineOf("played"), "a bid has nothing played yet");

    // The tricks. Each is led by the opener or by the winner of the one before.
    std::vector<unsigned int> played(s.players, 0);
    unsigned int leader = s.opener;

    if(has("played"))
    {
        const std::size_t line = lineOf("played");
        const std::string_view all = valueOf("played");
        std::size_t start = 0;

        while(start <= all.size())
        {
            const std::size_t bar = all.find('|', start);
            const std::string_view segment = all.substr(start, bar == std::string_view::npos
                                                                   ? std::string_view::npos
                                                                   : bar - start);
            const std::vector<std::string> tokens = splitWords(segment);
            const std::string trickName = "trick " + std::to_string(s.tricks.size() + 1);

            if(tokens.empty())
                refuse(file, line, trickName + " has no cards");

            if(tokens.size() > s.players)
                refuse(file, line, trickName + " has more cards than players");

            std::vector<PlayedCard> trick;

            for(std::size_t i = 0; i < tokens.size(); ++i)
            {
                const auto [seat, text] = splitSeat(tokens[i], file, line);
                const unsigned int expected = (leader + static_cast<unsigned int>(i)) % s.players;

                if(seat != expected)
                    refuse(file, line,
                           trickName + " has a card from seat " + std::to_string(seat)
                               + ", but seat " + std::to_string(expected) + " plays next");

                trick.push_back(PlayedCard{ Seat{ seat }, card(text, "played") });

                if(++played[seat] > s.cards)
                    refuse(file, line,
                           "seat " + std::to_string(seat) + " has played more cards than the "
                               + std::to_string(s.cards) + " it was dealt");
            }

            s.tricks.push_back(trick);

            if(trick.size() == s.players)
            {
                std::vector<Card> cards;

                for(const PlayedCard& entry : trick)
                    cards.push_back(entry.card);

                const std::optional<Card> best =
                    CardValidator::getWinningCard(cards, cards.front().suit, s.trump);
                const auto winner = std::ranges::find_if(trick, [&](const PlayedCard& entry)
                { return entry.card == best; });

                s.winners.push_back(winner->seat);
                leader = winner->seat.index;
            }
            else if(bar != std::string_view::npos)
            {
                refuse(file, line,
                       trickName + " has only " + std::to_string(trick.size())
                           + " cards but is followed by another");
            }

            if(bar == std::string_view::npos)
                break;

            start = bar + 1;
        }
    }

    // Whose turn it is: the next seat of the unfinished trick, or the leader of a new one.
    const bool unfinished = !s.tricks.empty() && s.winners.size() != s.tricks.size();
    const unsigned int turn = unfinished
                                ? (leader + static_cast<unsigned int>(s.tricks.back().size()))
                                      % s.players
                                : leader;

    if(!s.isBid && turn != 0)
        refuse(file, has("played") ? lineOf("played") : block.line,
               "it is seat " + std::to_string(turn) + "'s turn, not seat 0's");

    const std::vector<std::string> handTokens = splitWords(valueOf("hand"));
    const std::size_t handExpected = s.cards - s.winners.size();

    if(s.winners.size() >= s.cards)
        refuse(file, has("played") ? lineOf("played") : block.line,
               "all the tricks are played, so there is nothing left to decide");

    if(handTokens.size() != handExpected)
        refuse(file, lineOf("hand"),
               "seat 0 should hold " + std::to_string(handExpected) + " cards, not "
                   + std::to_string(handTokens.size()));

    for(const std::string& token : handTokens)
        s.hand.push_back(card(token, "hand"));

    if(unfinished)
    {
        for(const PlayedCard& entry : s.tricks.back())
            s.trickSoFar.push_back(entry.card);

        s.leadSuit = s.trickSoFar.front().suit;
    }

    for(const Seat winner : s.winners)
    {
        if(winner.index == 0)
            ++s.tricksWon;
    }

    if(!s.isBid)
        s.ownBid = s.bids.at(seatsBeforeMe);

    // Seat 0's own earlier plays had to be legal for the hand it held then.
    std::vector<Card> handThen = s.hand;

    for(std::size_t t = s.winners.size(); t-- > 0;)
    {
        for(const PlayedCard& entry : s.tricks[t])
        {
            if(entry.seat.index != 0)
                continue;

            handThen.push_back(entry.card);
            const std::optional<Suit> lead = s.tricks[t].front().seat.index == 0
                                               ? std::nullopt
                                               : std::optional<Suit>(s.tricks[t].front().card.suit);
            const std::vector<Card> legal = CardValidator::getLegalCards(handThen, s.trump, lead);

            if(std::ranges::find(legal, entry.card) == legal.end())
                refuse(file, lineOf("played"),
                       "seat 0 played " + entry.card.toString() + " in trick "
                           + std::to_string(t + 1) + ", which was not legal for the cards it held");
        }
    }

    // The choices that are legal, and a label for each.
    if(s.isBid)
    {
        s.forbiddenBid = forbiddenBid(s.cards, s.players, s.bids);

        for(unsigned int bid = 0; bid <= s.cards; ++bid)
        {
            if(s.forbiddenBid && *s.forbiddenBid == bid)
                continue;

            Choice choice;
            choice.text = std::to_string(bid);
            choice.bid = bid;
            s.choices.push_back(choice);
        }
    }
    else
    {
        for(const Card& legal : CardValidator::getLegalCards(s.hand, s.trump, s.leadSuit))
        {
            Choice choice;
            choice.text = legal.toString();
            choice.card = legal;
            s.choices.push_back(choice);
        }
    }

    std::vector<bool> labelled(s.choices.size(), false);

    // In the order of the file, so that a choice named twice is refused on the later line.
    std::vector<std::size_t> labelOrder;

    for(std::size_t index = 0; index < kLabelCount; ++index)
    {
        if(has(std::string(kLabelNames[index]).c_str()))
            labelOrder.push_back(index);
    }

    std::ranges::sort(labelOrder, [&](std::size_t a, std::size_t b)
    {
        return lineOf(std::string(kLabelNames[a]).c_str())
             < lineOf(std::string(kLabelNames[b]).c_str());
    });

    for(const std::size_t index : labelOrder)
    {
        const std::string name(kLabelNames[index]);
        const std::size_t line = lineOf(name.c_str());
        const std::vector<std::string> tokens = splitWords(valueOf(name.c_str()));

        if(tokens.empty())
            refuse(file, line, "'" + name + "' lists no choice");

        for(const std::string& token : tokens)
        {
            const auto found = std::ranges::find_if(s.choices, [&](const Choice& choice)
            { return choice.text == token; });

            if(found == s.choices.end())
            {
                if(s.isBid && !parseNumber(token))
                    refuse(file, line, "'" + token + "' is not a bid");

                if(!s.isBid && !parseCard(token))
                    refuse(file, line, "'" + token + "' is not a card");

                refuse(file, line,
                       "label '" + name + "' is on " + token + ", which is not a legal "
                           + (s.isBid ? "bid" : "card") + " here");
            }

            const std::size_t at = static_cast<std::size_t>(found - s.choices.begin());

            if(labelled[at])
                refuse(file, line, token + " has two labels");

            labelled[at] = true;
            found->label = static_cast<Label>(index);
        }
    }

    for(std::size_t i = 0; i < s.choices.size(); ++i)
    {
        if(!labelled[i])
            refuse(file, block.line,
                   "situation " + std::to_string(block.number) + ": " + s.choices[i].text
                       + " has no label");
    }

    return s;
}

} // namespace

std::string_view labelName(Label label)
{
    return kLabelNames.at(static_cast<std::size_t>(label));
}

std::optional<Label> labelFromName(std::string_view name)
{
    for(std::size_t i = 0; i < kLabelCount; ++i)
    {
        if(kLabelNames[i] == name)
            return static_cast<Label>(i);
    }

    return std::nullopt;
}

std::string fingerprintOf(const std::string& text)
{
    std::uint64_t hash = 14695981039346656037ULL;

    for(std::size_t i = 0; i < text.size(); ++i)
    {
        if(text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
            continue;

        hash ^= static_cast<unsigned char>(text[i]);
        hash *= 1099511628211ULL;
    }

    char digits[17];
    std::snprintf(digits, sizeof digits, "%016llx", static_cast<unsigned long long>(hash));
    return digits;
}

std::optional<unsigned int> forbiddenBid(unsigned int cards, unsigned int players,
                                         const std::vector<unsigned int>& bids)
{
    if(bids.size() + 1 != players)
        return std::nullopt;

    unsigned int total = 0;

    for(const unsigned int bid : bids)
        total += bid;

    // Over the number of cards already, no bid can bring the total back down to it.
    if(total > cards)
        return std::nullopt;

    return cards - total;
}

SituationList parseSituations(const std::string& text, const std::string& fileName)
{
    SituationList list;
    list.fileName = fileName;
    list.fingerprint = fingerprintOf(text);

    PackCache packs;
    std::set<unsigned int> numbers;
    std::optional<Block> block;

    const auto close = [&]
    {
        if(block)
            list.situations.push_back(build(*block, fileName, packs));

        block.reset();
    };

    std::istringstream lines(text);
    std::string raw;
    std::size_t lineNumber = 0;

    while(std::getline(lines, raw))
    {
        ++lineNumber;
        const std::string_view line = trimmed(raw);

        if(line.empty() || line.front() == '#')
            continue;

        if(line.rfind("situation", 0) == 0
           && (line.size() == 9 || line[9] == ' ' || line[9] == '\t'))
        {
            close();

            const std::vector<std::string> tokens = splitWords(line);
            const std::optional<unsigned int> number = tokens.size() == 2 ? parseNumber(tokens[1])
                                                                          : std::nullopt;

            if(!number || *number == 0)
                refuse(fileName, lineNumber, "expected 'situation' and a number from 1");

            if(!numbers.insert(*number).second)
                refuse(fileName, lineNumber,
                       "situation " + std::to_string(*number) + " appears twice");

            block = Block{ *number, lineNumber, {} };
            continue;
        }

        if(!block)
            refuse(fileName, lineNumber, "expected 'situation' and a number before this line");

        const std::size_t colon = line.find(':');

        if(colon == std::string_view::npos)
            refuse(fileName, lineNumber, "expected 'key: value'");

        const std::string key(trimmed(line.substr(0, colon)));

        if(!isKnownKey(key))
            refuse(fileName, lineNumber, "unknown key '" + key + "'");

        if(block->entries.contains(key))
            refuse(fileName, lineNumber, "'" + key + "' appears twice in the situation");

        block->entries[key] = Entry{ lineNumber, std::string(trimmed(line.substr(colon + 1))) };
    }

    close();

    if(list.situations.empty())
        refuse(fileName, 1, "no situations in the file");

    return list;
}

SituationList loadSituations(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);

    if(!file)
        throw std::runtime_error("cannot read " + path);

    const std::string text((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    return parseSituations(text, path);
}

std::size_t chooseOnce(const Situation& situation, Level level, std::uint32_t seed)
{
    ReckonerStrategy strategy(knobsFor(level), seed);
    strategy.onRoundStart(situation.players, situation.cards, situation.trump, situation.opener, 0);

    for(std::size_t i = 0; i < situation.bids.size(); ++i)
        strategy.onBid((situation.opener + static_cast<unsigned int>(i)) % situation.players,
                       situation.bids[i]);

    for(std::size_t t = 0; t < situation.tricks.size(); ++t)
    {
        for(const PlayedCard& entry : situation.tricks[t])
            strategy.onCardPlayed(entry.seat.index, entry.card);

        if(t < situation.winners.size())
            strategy.onTrickWon(situation.winners[t].index);
    }

    if(situation.isBid)
    {
        const BetContext context{ .hand = situation.hand,
                                  .trump = situation.trump,
                                  .isFirstPlayer = situation.opener == 0,
                                  .forbiddenBet = situation.forbiddenBid,
                                  .roundType = RoundType::Normal };
        const unsigned int bid = strategy.getBestBet(context);

        for(std::size_t i = 0; i < situation.choices.size(); ++i)
        {
            if(situation.choices[i].bid == bid)
                return i;
        }

        throw std::logic_error("situation " + std::to_string(situation.number)
                               + ": the strategy bid " + std::to_string(bid)
                               + ", which is not legal");
    }

    const PlayContext context{ .hand = situation.hand,
                               .playedCards = situation.trickSoFar,
                               .trump = situation.trump,
                               .leadSuit = situation.leadSuit,
                               .bet = situation.ownBid,
                               .tricksWon = situation.tricksWon };
    const std::optional<Card> played = strategy.getBestChoice(context);

    for(std::size_t i = 0; i < situation.choices.size(); ++i)
    {
        if(played && situation.choices[i].card == *played)
            return i;
    }

    throw std::logic_error("situation " + std::to_string(situation.number)
                           + ": the strategy played a card that is not legal");
}

std::vector<unsigned int> countChoices(const Situation& situation, Level level, unsigned int tries,
                                       std::uint64_t baseSeed)
{
    std::vector<unsigned int> counts(situation.choices.size(), 0);

    for(unsigned int attempt = 0; attempt < tries; ++attempt)
    {
        const std::uint32_t seed =
            deriveSeed(baseSeed, { situation.number, static_cast<std::uint64_t>(level), attempt });
        ++counts.at(chooseOnce(situation, level, seed));
    }

    return counts;
}

} // namespace romanian_whist::check
