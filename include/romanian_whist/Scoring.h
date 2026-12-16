#ifndef ROMANIAN_WHIST_SCORING_H
#define ROMANIAN_WHIST_SCORING_H

namespace romanian_whist
{
// Points on top of the bid for an exact bid.
inline constexpr int ExactBidBonus = 5;

// Exact bids, or misses, in a row that pay +10 or -10. The run then starts over,
// so the counters never read more than StreakLength - 1 once a round is scored.
inline constexpr unsigned int StreakLength = 5;

inline constexpr int StreakBonus = 10;

// One seat's score for a round: ExactBidBonus + bid for an exact bid, minus the
// miss otherwise. Compares rather than calling std::abs, which is not constexpr.
[[nodiscard]] constexpr int scoreRound(unsigned int bid, unsigned int tricksWon)
{
    if(bid == tricksWon)
        return ExactBidBonus + static_cast<int>(bid);

    const int difference = static_cast<int>(bid) - static_cast<int>(tricksWon);
    return difference < 0 ? difference : -difference;
}

// One-card rounds neither advance a streak nor break one.
[[nodiscard]] constexpr bool countsForStreaks(unsigned int trickCount)
{
    return trickCount > 1;
}

} // namespace romanian_whist

#endif
