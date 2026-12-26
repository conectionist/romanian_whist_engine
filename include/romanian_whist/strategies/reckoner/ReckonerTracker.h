#ifndef ROMANIAN_WHIST_RECKONER_TRACKER_H
#define ROMANIAN_WHIST_RECKONER_TRACKER_H

#include <romanian_whist/RoundType.h>
#include <romanian_whist/strategies/common/CardMask.h>
#include <romanian_whist/strategies/common/RoundMemory.h>
#include <romanian_whist/strategies/reckoner/Evaluator.h>

#include <array>
#include <optional>
#include <vector>

namespace romanian_whist::reckoner
{

struct SoftConstraint
{
    unsigned int player = 0;
    common::Mask excluded = 0;
    float conf = 0.8f;
};

// A round deals each player at most this many cards.
inline constexpr unsigned int MaxRoundSize = 8;

struct OpponentModel
{
    float bias = 0.0f;
    float sigma = 1.2f;
    unsigned int sampleCount = 0;
    float sumResiduals = 0.0f;
    float sumSqResiduals = 0.0f;

    // The same count and sum for each round size, a round of r cards at index r - 1.
    std::array<unsigned int, MaxRoundSize> sampleCountBySize{};
    std::array<float, MaxRoundSize> sumResidualsBySize{};
};

// Round memory plus the two things only Reckoner does with it: soft "rank-gap"
// constraints inferred from how each opponent played, and a cross-round model
// of how each opponent bids.
//
// Both are guesses. The base class holds only what is certain, which is why it
// is the part worth sharing - see common::RoundMemory.
//
// initRound() and recordCardPlayed() extend their base versions rather than
// override them - they hide the base name and call it explicitly. They are not
// virtual because nothing here is ever reached through a common::RoundMemory&:
// callers hold a ReckonerTracker by value, so they get these. (The base does
// have a virtual destructor, but that guards against a future owner holding one
// by base pointer; it is not an invitation to dispatch these two.)
class ReckonerTracker : public common::RoundMemory
{
public:
    // "p holds none of `excluded`", believed with probability conf. Consumed by
    // the Sampler when it weights candidate deals; nothing else reads them.
    std::vector<SoftConstraint> constraints;

    // Kept across the whole game, unlike everything in the base.
    std::array<OpponentModel, MaxPlayers> opponentModels{};

    // `{}` is correct here, unlike the base's `bids`: zero is the right score
    // before a game has been scored, so there is nothing to distinguish from.
    std::array<int, MaxPlayers> totalScores{};

    // The seat strictly ahead of every other. Empty before a round is scored and while the top score
    // is shared, so that no player is favoured by their seat number.
    std::optional<unsigned int> scoreLeaderSeat;

    // Of the round in play, as initRound() was told.
    RoundType roundType = RoundType::Normal;

    unsigned int myConsecutiveWins = 0;
    unsigned int myConsecutiveLosses = 0;

    // 0 switches the soft inference off entirely - no constraints are recorded
    // and applyRankGapInferences() returns before it allocates.
    float rankGapConfScale = 1.0f;

    // `roundInitialised`, `MaxPlayers` and every per-seat array are inherited from
    // common::RoundMemory - they guard and describe the round memory itself, not
    // Reckoner's use of it, so both AIs get them from one place. The guard that
    // reads the flag and throws naming makeReckonerSeat() is in ReckonerStrategy.
    EvalContext initialContext{};

    ReckonerTracker() = default;

    // NOLINTNEXTLINE(bugprone-derived-method-shadowing-base-method): extends the base's version
    void initRound(unsigned int n, unsigned int r, unsigned int mySeatIdx, unsigned int openerSeat,
                   std::optional<Card> trump, RoundType type = RoundType::Normal);

    // NOLINTNEXTLINE(bugprone-derived-method-shadowing-base-method): extends the base's version
    common::PrePlayState recordCardPlayed(unsigned int seat, const Card& card);

    void recordRoundEnd(const std::vector<int>& roundScores, const std::vector<int>& runningTotals);

    [[nodiscard]] EvalContext makeCurrentEvalContext() const;

    // One more exact bid, or one more miss, would complete a streak, and this round counts for
    // streaks.
    [[nodiscard]] bool streakAtStake() const;

    // How far `seat` tends to bid from what its hand is worth, in a round of this round's size: the
    // average of its bids at this size, pulled towards its bias over every size.
    [[nodiscard]] float biasFor(unsigned int seat) const;

private:
    // Cross-round calibration (§1.5): how far each opponent bid from what their hand was worth.
    void learnHowOpponentsBid();

    void applyRankGapInferences(unsigned int p, common::CardId c, common::CardId bestBefore,
                                unsigned int bestHolderBefore, std::optional<Suit> leadSuit);
};

} // namespace romanian_whist::reckoner

#endif
