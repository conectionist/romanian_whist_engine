#ifndef ROMANIAN_WHIST_SCRIPTED_MOVE_PROVIDER_H
#define ROMANIAN_WHIST_SCRIPTED_MOVE_PROVIDER_H

#include <romanian_whist/BetContext.h>
#include <romanian_whist/CardValidator.h>
#include <romanian_whist/IMoveProvider.h>
#include <romanian_whist/PlayContext.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <vector>

namespace romanian_whist::test
{
// Answers from a script, so a test can hand the engine a move no bundled strategy
// would make, or run a cheap deterministic game. What the script leaves out falls
// back to the first legal card and the lowest legal bid.
class ScriptedMoveProvider : public IMoveProvider
{
public:
    // Bids, in the order this seat is asked. Exhausted entries fall back below.
    std::vector<unsigned int> bids;

    // Indices into the LEGAL cards for each play, in the order this seat is
    // asked. Legal rather than the whole hand, so a script does not have to
    // know what was dealt to stay legal.
    std::vector<std::size_t> cardChoices;

    // Set to make this provider bid something the round forbids, whatever the
    // script says - the engine should throw before it is ever recorded.
    std::optional<unsigned int> forcedIllegalBid;

    // Set to make this provider play a card it is not allowed to play: the
    // first card of the hand that getLegalCards() left out. Silently does
    // nothing in a trick where every card is legal, which is what the tests
    // using it arrange against.
    bool playFirstIllegalCard = false;

    // Set to name a position past the end of the hand, which the engine must
    // reject. The boundary is an index, so a card the player was never dealt cannot
    // be named.
    bool playOutOfRangeIndex = false;

    // The card this provider MEANT to play, recorded at the moment it picked
    // one. The index boundary means the provider names a position and the
    // engine resolves it, so nothing else in the suite can tell the difference
    // between "the engine played what was chosen" and "the engine played
    // something consistent with what it reported" - Player::playCard reads and
    // erases at the same index, so an off-by-one moves both together. This is
    // the intent that reading is measured against; see the positional-erase
    // test in MoveValidationTests.cpp.
    //
    // Left empty on a pass (no legal card), and on the two sabotage paths,
    // where the engine is expected to throw before anything is played.
    std::optional<Card> lastIntendedCard;

    unsigned int makeBet(const BetContext& context) override
    {
        if(forcedIllegalBid)
            return *forcedIllegalBid;

        if(betsMade < bids.size())
            return bids[betsMade++];

        betsMade++;

        // The lowest bid that is allowed. A round always has at least one
        // trick, so stepping 0 up to 1 can never exceed the trick count.
        return context.forbiddenBet && *context.forbiddenBet == 0 ? 1u : 0u;
    }

    std::optional<std::size_t> playCard(const PlayContext& context) override
    {
        lastIntendedCard.reset();

        if(playOutOfRangeIndex)
            return context.hand.size();

        const CardValidator validator;
        const std::vector<Card> legal = validator.getLegalCards(context.hand,
                                                                context.trump,
                                                                context.leadSuit);

        if(playFirstIllegalCard)
        {
            for(std::size_t i = 0 ; i < context.hand.size() ; i++)
            {
                if(std::find(legal.begin(), legal.end(), context.hand[i]) == legal.end())
                    return i;
            }
        }

        if(legal.empty())
            return std::nullopt;

        const std::size_t choice = cardsPlayed < cardChoices.size() ? cardChoices[cardsPlayed] : 0;

        cardsPlayed++;

        // The script indexes the LEGAL cards, so the choice has to be mapped
        // back onto a hand position before it goes out - the same translation
        // any provider owes when it shows the player a filtered view of the
        // hand. Cards are unique within a deck, so the first match is the only
        // one.
        const Card& picked = legal[choice < legal.size() ? choice : 0];
        const auto it = std::find(context.hand.begin(), context.hand.end(), picked);

        lastIntendedCard = picked;

        return static_cast<std::size_t>(std::distance(context.hand.begin(), it));
    }

private:
    std::size_t betsMade = 0;
    std::size_t cardsPlayed = 0;
};

} // namespace romanian_whist::test

#endif
