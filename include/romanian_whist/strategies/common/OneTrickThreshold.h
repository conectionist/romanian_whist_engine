#ifndef ROMANIAN_WHIST_COMMON_ONE_TRICK_THRESHOLD_H
#define ROMANIAN_WHIST_COMMON_ONE_TRICK_THRESHOLD_H

#include <romanian_whist/Scoring.h>

namespace romanian_whist::common
{
// With one card, bid 1 when its chance of winning is above this. A bid of 0 gains
// over a bid of 1 when the card loses, and a bid of 1 gains over a bid of 0 when
// it wins; the two bids are worth the same where those gains balance, 6/13 today.
inline constexpr float THRESHOLD_ONE_TRICK = []
{
    const int gainIfCardLoses = scoreRound(0, 0) - scoreRound(1, 0);
    const int gainIfCardWins = scoreRound(1, 1) - scoreRound(0, 1);

    return static_cast<float>(gainIfCardLoses)
         / static_cast<float>(gainIfCardLoses + gainIfCardWins);
}();

} // namespace romanian_whist::common

#endif
