#ifndef ROMANIAN_WHIST_RECKONER_KNOBS_H
#define ROMANIAN_WHIST_RECKONER_KNOBS_H

namespace romanian_whist::reckoner
{

enum class ReckonerPreset
{
    Alpha,
    Beta,
    Gamma,
    Delta
};

struct ReckonerKnobs
{
    unsigned int K_play = 100;
    unsigned int K_bid = 250;
    float rankGapConfScale = 1.0f;
    float lambdaDefault = 0.25f;
    float lambdaLeader = 0.5f;
    float margin = 0.15f;

    // In the rounds simulated for a card or in a bid's second pass, the Reckoner's own cards come
    // from a short look-ahead once at most this many tricks are left, each distinct card played out
    // on this many deals. 0 for either leaves them all to the base policy.
    unsigned int ownLookAheadTricks = 6;
    unsigned int ownLookAheadDeals = 4;

    // A bid is first simulated with the base policy. Then this many bids with the most points, and
    // any bid that then comes out ahead, are simulated again with the look-ahead, on this many of
    // the same deals. 0 for any of these four knobs leaves bids to the base policy.
    unsigned int bidLookAheadBids = 2;
    unsigned int bidLookAheadDeals = 200;

    // How often a choice is played that is arguable, reasonably good or the best one. They are
    // weights of their sum, and a set that is all 0 plays the best.
    float arguablePercent = 0.0f;
    float reasonablyGoodPercent = 0.0f;
    float bestPercent = 100.0f;

    static constexpr ReckonerKnobs alpha()
    {
        ReckonerKnobs k{};
        k.K_play = 60;
        k.K_bid = 100;
        k.bidLookAheadBids = 0;
        k.rankGapConfScale = 0.0f;
        k.lambdaDefault = 0.0f;
        k.lambdaLeader = 0.0f;
        k.margin = 0.3f;
        k.arguablePercent = 45.0f;
        k.reasonablyGoodPercent = 55.0f;
        k.bestPercent = 0.0f;
        return k;
    }

    static constexpr ReckonerKnobs beta()
    {
        ReckonerKnobs k{};
        k.K_play = 60;
        k.K_bid = 100;
        k.bidLookAheadBids = 0;
        k.rankGapConfScale = 0.5f;
        k.lambdaDefault = 0.15f;
        k.lambdaLeader = 0.15f;
        k.margin = 0.3f;
        k.arguablePercent = 0.0f;
        k.reasonablyGoodPercent = 100.0f;
        k.bestPercent = 0.0f;
        return k;
    }

    static constexpr ReckonerKnobs gamma()
    {
        ReckonerKnobs k{};
        k.K_play = 100;
        k.K_bid = 250;
        k.bidLookAheadBids = 2;
        k.bidLookAheadDeals = 200;
        k.rankGapConfScale = 1.0f;
        k.lambdaDefault = 0.25f;
        k.lambdaLeader = 0.50f;
        k.margin = 0.15f;
        k.arguablePercent = 0.0f;
        k.reasonablyGoodPercent = 40.0f;
        k.bestPercent = 60.0f;
        return k;
    }

    static constexpr ReckonerKnobs delta()
    {
        ReckonerKnobs k{};
        k.K_play = 200;
        k.K_bid = 500;
        k.bidLookAheadBids = 2;
        k.bidLookAheadDeals = 200;
        k.rankGapConfScale = 1.0f;
        k.lambdaDefault = 0.40f;
        k.lambdaLeader = 0.60f;
        k.margin = 0.10f;
        k.arguablePercent = 0.0f;
        k.reasonablyGoodPercent = 0.0f;
        k.bestPercent = 100.0f;
        return k;
    }
};

} // namespace romanian_whist::reckoner

#endif
