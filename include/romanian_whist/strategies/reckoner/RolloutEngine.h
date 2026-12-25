#ifndef ROMANIAN_WHIST_ROLLOUT_ENGINE_H
#define ROMANIAN_WHIST_ROLLOUT_ENGINE_H

#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/reckoner/BasePolicy.h>
#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>
#include <romanian_whist/strategies/reckoner/Sampler.h>

#include <array>
#include <optional>
#include <random>
#include <vector>

namespace romanian_whist::reckoner
{

struct ReckonerKnobs;

class RolloutEngine
{
public:
    static common::CardId choosePlay(common::Mask myHand, const ReckonerTracker& tracker,
                                     const ReckonerKnobs& knobs, std::mt19937& rng);

    static unsigned int chooseBid(unsigned int R, common::Mask myHand,
                                  std::optional<unsigned int> forbiddenBet,
                                  const ReckonerTracker& tracker, const ReckonerKnobs& knobs,
                                  std::mt19937& rng);

    // What a search of the rest of the round finds for one card.
    enum class BidReach
    {
        Found,     // some deal has a way of playing on that makes the bid
        GaveUp,    // none found, but a deal was too big to search through
        Impossible // no deal has one
    };

    // A deal is searched through at most this many positions, a card's deals at most the other.
    static constexpr int SearchDealBudget = 2000;
    static constexpr int SearchCardBudget = 200000;

    // After the Reckoner plays `card`, whether one of the deals has a way of playing on, every seat
    // free to play any legal card, that gives it exactly `bid` tricks.
    static BidReach reachBid(common::CardId card, const std::vector<DealSample>& samples,
                             common::Mask myHand, const ReckonerTracker& tracker, unsigned int bid,
                             int dealBudget, int cardBudget);

private:
    struct RolloutResult
    {
        float own;     // the Reckoner's own points, a streak bonus included
        float utility; // own minus the opponents' share
        unsigned int myTricks;
    };

    // Without myCard, every seat still to play in the current trick plays, mine included, and the
    // first card played sets the suit. My own cards come from a look-ahead once at most
    // `lookAheadTricks` tricks are left (0: never), every other card from the policy.
    static RolloutResult rollout(const DealSample& sample, std::optional<common::CardId> myCard,
                                 common::Mask myHand, const ReckonerTracker& tracker,
                                 const ReckonerKnobs& knobs, const std::array<int, 6>& targets,
                                 unsigned int lookAheadTricks);

    static RolloutResult scoreUtility(unsigned int myTricks, const std::array<unsigned int, 6>& won,
                                      int myBid, const std::array<int, 6>& bids,
                                      const ReckonerTracker& tracker, const ReckonerKnobs& knobs);
};

} // namespace romanian_whist::reckoner

#endif
