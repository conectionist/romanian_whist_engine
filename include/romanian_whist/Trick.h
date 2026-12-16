#ifndef ROMANIAN_WHIST_TRICK_H
#define ROMANIAN_WHIST_TRICK_H

#include <romanian_whist/Card.h>
#include <romanian_whist/Seat.h>

#include <vector>

namespace romanian_whist
{
// A card and the seat that played it. The card is held by value: a Trick
// outlives the round it belongs to, and the deck it was dealt from is
// reshuffled at the top of the next one.
struct PlayedCard
{
    Seat seat;
    Card card;
};

class Trick
{
private:
    std::vector<PlayedCard> playedCards;

    // leadSuit and winner hold a placeholder until they are set, since reading an uninitialised
    // enum is undefined. leadSuitSet and winnerSet tell a real value from the placeholder.
    Suit leadSuit = Suit::Hearts;
    bool leadSuitSet = false;
    Seat winner{ 0 };
    bool winnerSet = false;

public:
    Trick() = default;

    void addPlayedCard(Seat seat, Card card);

    // In the order the cards were played, so the first entry is the leader's.
    [[nodiscard]] const std::vector<PlayedCard>& getPlayedCards() const;

    // The cards alone, in play order. PlayContext::playedCards is a flat list
    // of cards - no strategy asks who played what - so this is what gets handed
    // to a move provider. Built fresh each call, against a hand of at most
    // eight cards.
    [[nodiscard]] std::vector<Card> cardsInPlayOrder() const;

    void setLeadSuit(Suit suit);

    // Only meaningful once hasLeadSuit() is true: a trick with no cards played
    // yet has no lead suit, and the value returned then is the placeholder.
    [[nodiscard]] const Suit& getLeadSuit() const;
    [[nodiscard]] bool hasLeadSuit() const;

    void setWinner(Seat seat);

    // Likewise, only meaningful once hasWinner() is true. Before setWinner()
    // the value returned is the placeholder, which names seat 0 without
    // meaning it.
    [[nodiscard]] Seat getWinner() const;
    [[nodiscard]] bool hasWinner() const;
};

} // namespace romanian_whist

#endif
