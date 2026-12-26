#include <romanian_whist/strategies/reckoner/ReckonerTracker.h>

#include <romanian_whist/Scoring.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace romanian_whist::reckoner
{

using namespace common;

namespace
{
// The bid that would have made the bids add up to the tricks, which the last bidder may not make.
// Below 0 when no bid was forbidden.
int forbiddenBid(const RoundMemory& round, unsigned int lastBidder)
{
    int forbidden = static_cast<int>(round.roundTrickCount);

    for(unsigned int p = 0; p < round.playerCount; ++p)
    {
        if(p == lastBidder)
            continue;

        if(round.bids[p] == UNBID)
            return -1;

        forbidden -= round.bids[p];
    }

    return forbidden;
}

// A player pushed off the forbidden bid moves one away from it. When it is next to theirs and nearer
// than theirs to what their hand leads us to expect, they were probably pushed, and their bid is no
// reading of the hand.
bool pushedOff(int bid, int forbidden, float expected)
{
    return forbidden >= 0 && std::abs(bid - forbidden) == 1
        && std::abs(static_cast<float>(forbidden) - expected)
               < std::abs(static_cast<float>(bid) - expected);
}
} // namespace

void ReckonerTracker::initRound(unsigned int n, unsigned int r, unsigned int mySeatIdx,
                                unsigned int openerSeat, std::optional<Card> trump, RoundType type)
{
    // The base clamps the seat count to the array width, resets every slot
    // rather than only the seats in play, and raises roundInitialised: these
    // are properties of the memory, not of Reckoner's reading of it.
    roundType = type;
    common::RoundMemory::initRound(n, r, mySeatIdx, openerSeat, trump);

    constraints.clear();

    // Compute initial context for o's starting hand evaluation
    initialContext.playerCount = playerCount;
    initialContext.live = live;
    for(unsigned int p = 0; p < MaxPlayers; ++p)
    {
        initialContext.handSize[p] = (p < playerCount) ? roundTrickCount : 0;
        initialContext.voidMask[p] = 0;
    }
    initialContext.trumpSuit = trumpSuit;
}

bool ReckonerTracker::streakAtStake() const
{
    return countsForStreaks(roundTrickCount)
        && (myConsecutiveWins + 1 == StreakLength || myConsecutiveLosses + 1 == StreakLength);
}

PrePlayState ReckonerTracker::recordCardPlayed(unsigned int seat, const Card& card)
{
    if(seat >= playerCount)
        return PrePlayState{};

    const CardId c = cardToId(card, playerCount);

    // The base records the card and draws the certain inferences, and hands
    // back the position the player was choosing from.
    const PrePlayState before = common::RoundMemory::recordCardPlayed(seat, card);

    // Soft rank-gap inferences (§1.4). Nothing below reads currentTrickCards,
    // so it does not matter that the base has already appended to it.
    if(seat != mySeat && before.leadSuit && before.bestBefore != INVALID_CARD_ID)
    {
        applyRankGapInferences(seat, c, before.bestBefore, before.bestHolderBefore,
                               before.leadSuit);
    }

    return before;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): laid out like the Reckoner doc, §1.4
void ReckonerTracker::applyRankGapInferences(unsigned int p, CardId c, CardId bestBefore,
                                             unsigned int /*bestHolderBefore*/,
                                             std::optional<Suit> leadSuit)
{
    if(!leadSuit || rankGapConfScale <= 0.0f)
        return;

    const auto& profile = getDeckProfile(playerCount);
    const int bid = bids[p];
    if(bid == UNBID)
        return;

    const int need = bid - static_cast<int>(won[p]);
    const int rem = static_cast<int>(roundTrickCount - completedTricks.size());

    enum class Mode
    {
        Duck,
        Take,
        Balance
    };
    Mode mode = Mode::Balance;
    if(need <= 0)
        mode = Mode::Duck;
    else if(need >= rem)
        mode = Mode::Take;

    const unsigned int cSuit = cardSuit(c, profile.ranksPerSuit);
    const unsigned int lSuit = static_cast<unsigned int>(*leadSuit);
    const unsigned int bSuit = cardSuit(bestBefore, profile.ranksPerSuit);
    const bool beatsBest = cardBeats(c, bestBefore, *leadSuit);

    const std::optional<unsigned int> trumpSuitIdx =
        trumpSuit ? std::optional<unsigned int>(static_cast<unsigned int>(*trumpSuit))
                  : std::nullopt;

    auto addConstraint = [&](Mask excluded, float conf)
    {
        if(excluded != 0)
        {
            float finalConf = std::min(0.98f, conf * rankGapConfScale);
            constraints.push_back(SoftConstraint{ p, excluded, finalConf });
        }
    };

    if(cSuit == lSuit)
    {
        // Followed suit
        if(mode == Mode::Duck)
        {
            if(!beatsBest)
            {
                if(bSuit == lSuit)
                {
                    // No L-card in (rank(c), rank(B))
                    addConstraint(maskBetween(c, bestBefore, profile), 0.80f);
                }
                else if(trumpSuitIdx && bSuit == *trumpSuitIdx)
                {
                    // B is trump: no L-card above rank(c)
                    addConstraint(maskAbove(c, profile), 0.80f);
                }
            }
            else
            {
                // Forced win: no L-card below rank(B), or it could have ducked. The card it took the
                // trick with says nothing more: players differ in which winner they give up.
                addConstraint(maskBelow(bestBefore, profile), 0.85f);
            }
        }
        else if(mode == Mode::Take)
        {
            if(!beatsBest)
            {
                if(bSuit == lSuit)
                {
                    // No L-card above rank(B)
                    addConstraint(maskAbove(bestBefore, profile), 0.90f);
                }
            }
            else
            {
                // Won: no L-card in (rank(B), rank(c))
                if(bSuit == lSuit)
                {
                    addConstraint(maskBetween(bestBefore, c, profile), 0.70f);
                }
            }
        }
        else // Balance
        {
            if(!beatsBest)
            {
                if(bSuit == lSuit)
                {
                    addConstraint(maskBetween(c, bestBefore, profile), 0.35f);
                }
                else if(trumpSuitIdx && bSuit == *trumpSuitIdx)
                {
                    addConstraint(maskAbove(c, profile), 0.35f);
                }
            }
            else
            {
                if(bSuit == lSuit)
                {
                    addConstraint(maskBetween(bestBefore, c, profile), 0.35f);
                }
            }
        }
    }
    else if(trumpSuitIdx && cSuit == *trumpSuitIdx && bSuit == *trumpSuitIdx)
    {
        // Ruffed when another trump T was already best card
        if(mode == Mode::Duck && !beatsBest)
        {
            // Under-trumped: no trump in (rank(c), rank(T))
            addConstraint(maskBetween(c, bestBefore, profile), 0.80f);
        }
        else if(mode == Mode::Take && beatsBest)
        {
            // Over-trumped: no trump in (rank(T), rank(c))
            addConstraint(maskBetween(bestBefore, c, profile), 0.70f);
        }
        else if(mode == Mode::Balance)
        {
            if(!beatsBest)
                addConstraint(maskBetween(c, bestBefore, profile), 0.35f);
            else
                addConstraint(maskBetween(bestBefore, c, profile), 0.35f);
        }
    }
}

void ReckonerTracker::recordRoundEnd(const std::vector<int>& /*roundScores*/,
                                     const std::vector<int>& runningTotals)
{
    // Standings & score leader
    if(runningTotals.size() >= playerCount)
    {
        int maxScore = -100000;
        scoreLeaderSeat.reset();
        for(unsigned int p = 0; p < playerCount; ++p)
        {
            totalScores[p] = runningTotals[p];
            if(totalScores[p] > maxScore)
            {
                maxScore = totalScores[p];
                scoreLeaderSeat = p;
            }
            else if(totalScores[p] == maxScore)
            {
                scoreLeaderSeat.reset();
            }
        }
    }

    // Streak update for my seat
    if(countsForStreaks(roundTrickCount))
    {
        if(bids[mySeat] != UNBID && std::cmp_equal(bids[mySeat], won[mySeat]))
        {
            myConsecutiveWins++;
            myConsecutiveLosses = 0;

            // A run starts over once it pays, so the lookahead sees every fifth hit as a bonus
            if(myConsecutiveWins == StreakLength)
                myConsecutiveWins = 0;
        }
        else
        {
            myConsecutiveLosses++;
            myConsecutiveWins = 0;

            if(myConsecutiveLosses == StreakLength)
                myConsecutiveLosses = 0;
        }
    }

    // A Forehead or Hidden bid was made without seeing the own card, so it is no reading of a hand.
    if(roundType == RoundType::Normal)
        learnHowOpponentsBid();
}

void ReckonerTracker::learnHowOpponentsBid()
{
    // initRound() leaves 0 seats when it refuses an empty table, and the last bidder needs one.
    if(playerCount < 2)
        return;

    const unsigned int lastBidder = (opener + playerCount - 1) % playerCount;
    const int forbidden = forbiddenBid(*this, lastBidder);

    for(unsigned int o = 0; o < playerCount; ++o)
    {
        if(o != mySeat && bids[o] != UNBID)
        {
            const Mask startHand = playedBy[o];
            const float eO = evalHand(startHand, o, initialContext);
            const float rO = static_cast<float>(bids[o]) - eO;

            auto& model = opponentModels[o];

            if(o == lastBidder && pushedOff(bids[o], forbidden, eO + biasFor(o)))
                continue;

            model.sampleCount++;
            model.sumResiduals += rO;
            model.sumSqResiduals += rO * rO;

            if(roundTrickCount >= 1 && roundTrickCount <= MaxRoundSize)
            {
                model.sampleCountBySize[roundTrickCount - 1]++;
                model.sumResidualsBySize[roundTrickCount - 1] += rO;
            }

            // Bayesian prior: prior_mean = 0, prior_sigma = 1.2, prior_var = 1.44, pseudo-count M = 3
            constexpr float M = 3.0f;
            constexpr float priorMean = 0.0f;
            constexpr float priorVar = 1.44f;

            const float totalCount = M + static_cast<float>(model.sampleCount);
            model.bias = (M * priorMean + model.sumResiduals) / totalCount;

            const float sumSq = M * (priorVar + priorMean * priorMean) + model.sumSqResiduals;
            const float var = (sumSq / totalCount) - (model.bias * model.bias);
            model.sigma = std::sqrt(std::max(0.1f, var));
        }
    }
}

float ReckonerTracker::biasFor(unsigned int seat) const
{
    // One bid at a round size says little, so that size's own average counts as much as the bias
    // over every size only once it rests on this many bids.
    constexpr float WeightOfEverySize = 4.0f;

    const OpponentModel& model = opponentModels[seat];
    if(roundTrickCount < 1 || roundTrickCount > MaxRoundSize)
        return model.bias;

    const unsigned int size = roundTrickCount - 1;
    return (WeightOfEverySize * model.bias + model.sumResidualsBySize[size])
         / (WeightOfEverySize + static_cast<float>(model.sampleCountBySize[size]));
}

EvalContext ReckonerTracker::makeCurrentEvalContext() const
{
    EvalContext ctx{};
    ctx.playerCount = playerCount;
    ctx.live = live;
    ctx.handSize = handSize;
    ctx.voidMask = voidMask;
    ctx.trumpSuit = trumpSuit;
    return ctx;
}

} // namespace romanian_whist::reckoner
