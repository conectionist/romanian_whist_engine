#ifndef ROMANIAN_WHIST_RECKONER_CHECK_SITUATIONS_H
#define ROMANIAN_WHIST_RECKONER_CHECK_SITUATIONS_H

#include "Common.h"

#include <romanian_whist/Card.h>
#include <romanian_whist/Seat.h>
#include <romanian_whist/Trick.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace romanian_whist::check
{
// From worst to best, so a higher value is a better label.
enum class Label
{
    ClearlyWrong,
    RealisticallyWrong,
    ProbablyBad,
    Arguable,
    ReasonablyGood,
    RealisticallyBest,
    ClearlyCorrect
};

inline constexpr std::size_t kLabelCount = 7;

// The words the situation files use, with spaces.
std::string_view labelName(Label label);
std::optional<Label> labelFromName(std::string_view name);

// One legal answer to a situation: a bid or a card, and the label it was given.
struct Choice
{
    std::string text; // "3" for a bid, "KS" for a card
    unsigned int bid = 0;
    Card card;
    Label label = Label::Arguable;
};

// One decision of seat 0, with everything the engine would have told its strategy.
struct Situation
{
    unsigned int number = 0;
    std::string title;
    unsigned int players = 0;
    unsigned int cards = 0;
    std::optional<Card> trump;
    unsigned int opener = 0;

    // Bid i was made by seat (opener + i) % players.
    std::vector<unsigned int> bids;

    // Every trick played so far; the last may be unfinished. winners[i] took tricks[i], worked out
    // with the engine's own ranking, so it is shorter than tricks by the unfinished one.
    std::vector<std::vector<PlayedCard>> tricks;
    std::vector<Seat> winners;

    std::vector<Card> hand;
    bool isBid = false;

    // What the context of this decision holds, as GameEngine would fill it.
    std::optional<unsigned int> forbiddenBid;
    std::vector<Card> trickSoFar;
    std::optional<Suit> leadSuit;
    unsigned int ownBid = 0;
    unsigned int tricksWon = 0;

    // Every legal choice, once: bids from 0 up, cards in the order of the hand.
    std::vector<Choice> choices;
};

struct SituationList
{
    std::string fileName;
    std::string fingerprint;
    std::vector<Situation> situations;
};

// FNV-1a over the text with CRLF turned into LF, as sixteen hex digits, so a checkout with
// either line ending gives the same one.
std::string fingerprintOf(const std::string& text);

// The one bid the last bidder may not make. bids holds the bids made so far, in bidding order.
// This is GameEngine::getForbiddenBet(), which needs a running game to be asked.
std::optional<unsigned int> forbiddenBid(unsigned int cards, unsigned int players,
                                         const std::vector<unsigned int>& bids);

// Throws std::runtime_error, with the file name and a line number, for anything that is not a
// situation the engine could have reached: the text, and every rule of the game it names.
SituationList parseSituations(const std::string& text, const std::string& fileName);
SituationList loadSituations(const std::string& path);

// A fresh strategy of this level, told what the engine would have told it, and its answer as an
// index into situation.choices.
std::size_t chooseOnce(const Situation& situation, Level level, std::uint32_t seed);

// How often each choice came out in `tries` asks. The seed of each ask is derived from `baseSeed`,
// the situation, the level and the try.
std::vector<unsigned int> countChoices(const Situation& situation, Level level, unsigned int tries,
                                       std::uint64_t baseSeed);

} // namespace romanian_whist::check

#endif
