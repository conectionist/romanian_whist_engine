#ifndef ROMANIAN_WHIST_ROUND_SETUP_H
#define ROMANIAN_WHIST_ROUND_SETUP_H

#include <romanian_whist/Card.h>
#include <romanian_whist/RoundType.h>

#include <optional>
#include <vector>

namespace romanian_whist
{
// One round of a schedule given outright (GameSetup::rounds), with an optional
// fixed deal. GameEngine::start() checks it against the table before using it.
struct RoundSetup
{
    // 1 to 8: the cards each seat is dealt, and so the round's trick count.
    // Left at 0 so a round that forgot to say is rejected, not played as one card.
    unsigned int cards = 0;

    // Forehead and Hidden are one-card rounds, so anything but Normal needs
    // cards == 1.
    RoundType type = RoundType::Normal;

    // Empty: the round is shuffled and dealt as in any game. Otherwise one hand
    // per seat, in seat order, each holding `cards` cards in the order dealt.
    std::vector<std::vector<Card>> hands;

    // The card turned up after the deal, which names the trump. Needed with
    // `hands` when cards < 8, and given for no other round: a round of 8 has no
    // card left to turn, and a shuffled round turns its own.
    std::optional<Card> trump;
};

} // namespace romanian_whist

#endif
