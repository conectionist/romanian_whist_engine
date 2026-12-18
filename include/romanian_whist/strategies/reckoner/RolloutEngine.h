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

    // The bid a player is guessed to make: the estimate rounded and kept between 0 and R, or if
    // that is forbidden, the allowed neighbour nearer it (the lower one on a tie). R must be at
    // least 1, so a neighbour is always allowed; 0 throws std::invalid_argument.
    static unsigned int guessBid(float estimate, unsigned int R,
                                 std::optional<unsigned int> forbidden);

private:
    struct RolloutResult
    {
        float utility;
        unsigned int myTricks;
    };

    // Without myCard, the policy plays every seat still to play in the current trick, mine
    // included, and the first card played sets the suit.
    static RolloutResult rollout(const DealSample& sample, std::optional<common::CardId> myCard,
                                 common::Mask myHand, const ReckonerTracker& tracker,
                                 const ReckonerKnobs& knobs, const std::array<int, 6>& targets);

    static float scoreUtility(unsigned int myTricks, const std::array<unsigned int, 6>& won,
                              int myBid, const std::array<int, 6>& bids,
                              const ReckonerTracker& tracker, const ReckonerKnobs& knobs);

    static float endgameSearch(const DealSample& sample, common::Mask myHand,
                               const ReckonerTracker& tracker, const ReckonerKnobs& knobs,
                               common::CardId candidate);
};

} // namespace romanian_whist::reckoner

#endif
