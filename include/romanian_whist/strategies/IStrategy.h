#ifndef ROMANIAN_WHIST_I_STRATEGY_H
#define ROMANIAN_WHIST_I_STRATEGY_H

#include <romanian_whist/BetContext.h>
#include <romanian_whist/Card.h>
#include <romanian_whist/CardValidator.h>
#include <romanian_whist/PlayContext.h>

#include <optional>

#include <vector>

namespace romanian_whist
{
class IStrategy
{
protected:
    // Kept for strategies written outside the engine, which may use it.
    CardValidator cardValidator;
    
public:
    virtual ~IStrategy() = default;
    virtual unsigned int getBestBet(const BetContext& context) = 0;
    // The card to play, or empty when there is no legal play at all.
    // Strategies reason in cards; turning that into the index the engine
    // wants is AiMoveProvider's job, and only its job.
    virtual std::optional<Card> getBestChoice(const PlayContext& context) = 0;
};

} // namespace romanian_whist

#endif
