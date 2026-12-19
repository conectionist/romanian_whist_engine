#include <romanian_whist/strategies/reckoner/RolloutEngine.h>
#include <romanian_whist/Scoring.h>
#include <romanian_whist/strategies/common/OneTrickThreshold.h>
#include <romanian_whist/strategies/reckoner/ChoiceLabels.h>
#include <romanian_whist/strategies/reckoner/ReckonerKnobs.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace romanian_whist::reckoner
{

using namespace common;

namespace
{

struct RolloutState
{
    std::array<Mask, 6> hands{};
    std::array<unsigned int, 6> won{};
    Mask live = 0;
    std::array<std::uint8_t, 6> voidMask{};
    std::array<unsigned int, 6> handSize{};
    TrickState trick{};
    unsigned int remTricks = 0;
    unsigned int currentLeader = 0;
};

CardId findEquivalentRepresentative(CardId card, const std::vector<CardId>& cand, Mask separators,
                                    const DeckProfile& profile)
{
    for(CardId c : cand)
    {
        if(card == c)
            return c;
        if(cardSuit(card, profile.ranksPerSuit) == cardSuit(c, profile.ranksPerSuit))
        {
            const CardId low =
                (cardRank(card, profile.ranksPerSuit) < cardRank(c, profile.ranksPerSuit)) ? card
                                                                                           : c;
            const CardId high =
                (cardRank(card, profile.ranksPerSuit) < cardRank(c, profile.ranksPerSuit)) ? c
                                                                                           : card;
            if((separators & maskBetween(low, high, profile)) == 0)
            {
                return c;
            }
        }
    }
    return cand.empty() ? card : cand.front();
}

LabelPercentages percentagesOf(const ReckonerKnobs& knobs)
{
    return { knobs.arguablePercent, knobs.reasonablyGoodPercent, knobs.bestPercent };
}

// The cards that suit what the Reckoner needs from this trick: the ones that lose it when it
// needs no more tricks, the ones that win it when it needs every trick left.
std::vector<CardId> cardsFittingNeed(std::vector<CardId> candidates, int need, int rem,
                                     std::optional<Suit> leadSuit, CardId bestCard,
                                     const ReckonerTracker& tracker)
{
    if(!leadSuit || bestCard == INVALID_CARD_ID)
        return candidates;

    std::vector<CardId> winning;
    std::vector<CardId> losing;
    for(CardId c : candidates)
    {
        if(tracker.cardBeats(c, bestCard, *leadSuit))
            winning.push_back(c);
        else
            losing.push_back(c);
    }

    if(need <= 0)
        return losing.empty() ? candidates : losing;
    if(need >= rem)
        return winning.empty() ? candidates : winning;

    return candidates;
}

} // namespace

RolloutEngine::RolloutResult RolloutEngine::scoreUtility(unsigned int myTricks,
                                                         const std::array<unsigned int, 6>& won,
                                                         int myBid, const std::array<int, 6>& bids,
                                                         const ReckonerTracker& tracker,
                                                         const ReckonerKnobs& knobs)
{
    float own = static_cast<float>(scoreRound(static_cast<unsigned int>(myBid), myTricks));

    if(countsForStreaks(tracker.roundTrickCount))
    {
        if(std::cmp_equal(myTricks, myBid))
        {
            if(tracker.myConsecutiveWins + 1 == StreakLength)
                own += static_cast<float>(StreakBonus);
        }
        else
        {
            if(tracker.myConsecutiveLosses + 1 == StreakLength)
                own -= static_cast<float>(StreakBonus);
        }
    }

    float sab = 0.0f;
    for(unsigned int o = 0; o < tracker.playerCount; ++o)
    {
        if(o != tracker.mySeat && bids[o] != UNBID)
        {
            const int oppBid = bids[o];
            const unsigned int oppTricks = won[o];
            const float oppScore = static_cast<float>(scoreRound(static_cast<unsigned int>(oppBid),
                                                                 oppTricks));
            const float lam = (o == tracker.scoreLeaderSeat) ? knobs.lambdaLeader
                                                             : knobs.lambdaDefault;
            sab += lam * oppScore;
        }
    }

    return { own, own - sab, myTricks };
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): laid out like the Reckoner doc, §5.2
RolloutEngine::RolloutResult RolloutEngine::rollout(const DealSample& sample,
                                                    std::optional<CardId> myCard, Mask myHand,
                                                    const ReckonerTracker& tracker,
                                                    const ReckonerKnobs& knobs,
                                                    const std::array<int, 6>& targets)
{
    const auto& profile = getDeckProfile(tracker.playerCount);

    RolloutState state{};
    state.hands[tracker.mySeat] = myHand;
    for(unsigned int o = 0; o < tracker.playerCount; ++o)
    {
        if(o != tracker.mySeat)
            state.hands[o] = sample.hands[o];
    }
    state.won = tracker.won;
    state.live = tracker.live;
    state.voidMask = tracker.voidMask;
    state.handSize = tracker.handSize;
    state.remTricks = tracker.roundTrickCount
                    - static_cast<unsigned int>(tracker.completedTricks.size());
    state.currentLeader = tracker.currentTrickLeader;

    // Set up current trick state
    if(!tracker.currentTrickCards.empty())
    {
        const CardId leadC = tracker.currentTrickCards.front().card;
        state.trick.leadSuit = static_cast<Suit>(cardSuit(leadC, profile.ranksPerSuit));
        state.trick.bestCard = leadC;
        state.trick.bestHolder = tracker.currentTrickCards.front().seat;

        for(std::size_t i = 1; i < tracker.currentTrickCards.size(); ++i)
        {
            if(tracker.cardBeats(tracker.currentTrickCards[i].card, state.trick.bestCard,
                                 *state.trick.leadSuit))
            {
                state.trick.bestCard = tracker.currentTrickCards[i].card;
                state.trick.bestHolder = tracker.currentTrickCards[i].seat;
            }
        }
    }
    else
    {
        state.trick.leadSuit = std::nullopt;
        state.trick.bestCard = INVALID_CARD_ID;
        state.trick.bestHolder = state.currentLeader;
    }

    // Determine players yet to play in current trick
    std::vector<bool> playedInTrick(tracker.playerCount, false);
    for(const auto& tc : tracker.currentTrickCards)
    {
        playedInTrick[tc.seat] = true;
    }

    state.trick.playersYetToPlay.clear();
    unsigned int cur = state.currentLeader;
    for(unsigned int i = 0; i < tracker.playerCount; ++i)
    {
        if(!playedInTrick[cur])
        {
            state.trick.playersYetToPlay.push_back(cur);
        }
        cur = (cur + 1) % tracker.playerCount;
    }

    if(myCard)
    {
        state.hands[tracker.mySeat] &= ~cardBit(*myCard);
        state.live &= ~cardBit(*myCard);
        if(state.handSize[tracker.mySeat] > 0)
            state.handSize[tracker.mySeat]--;

        if(!state.trick.leadSuit)
        {
            state.trick.leadSuit = static_cast<Suit>(cardSuit(*myCard, profile.ranksPerSuit));
            state.trick.bestCard = *myCard;
            state.trick.bestHolder = tracker.mySeat;
        }
        else
        {
            state.voidMask[tracker.mySeat] |= voidsShownBy(*myCard, *state.trick.leadSuit,
                                                           tracker.trumpSuit, profile.ranksPerSuit);

            if(tracker.cardBeats(*myCard, state.trick.bestCard, *state.trick.leadSuit))
            {
                state.trick.bestCard = *myCard;
                state.trick.bestHolder = tracker.mySeat;
            }
        }

        auto it = std::ranges::find(state.trick.playersYetToPlay, tracker.mySeat);
        if(it != state.trick.playersYetToPlay.end())
        {
            state.trick.playersYetToPlay.erase(it);
        }
    }

    // Finish current trick with remaining players
    while(!state.trick.playersYetToPlay.empty())
    {
        const unsigned int q = state.trick.playersYetToPlay.front();
        state.trick.playersYetToPlay.erase(state.trick.playersYetToPlay.begin());

        EvalContext ctx{};
        ctx.playerCount = tracker.playerCount;
        ctx.live = state.live;
        ctx.handSize = state.handSize;
        ctx.voidMask = state.voidMask;
        ctx.trumpSuit = tracker.trumpSuit;

        const CardId c = BasePolicy::chooseCard(state.hands[q], q, targets[q], state.won[q],
                                                state.remTricks, state.trick, ctx);

        state.hands[q] &= ~cardBit(c);
        state.live &= ~cardBit(c);
        if(state.handSize[q] > 0)
            state.handSize[q]--;

        // Nobody has led yet, so this card sets the suit and cannot fail to follow it
        if(!state.trick.leadSuit)
        {
            state.trick.leadSuit = static_cast<Suit>(cardSuit(c, profile.ranksPerSuit));
            state.trick.bestCard = c;
            state.trick.bestHolder = q;
            continue;
        }

        state.voidMask[q] |= voidsShownBy(c, *state.trick.leadSuit, tracker.trumpSuit,
                                          profile.ranksPerSuit);

        if(tracker.cardBeats(c, state.trick.bestCard, *state.trick.leadSuit))
        {
            state.trick.bestCard = c;
            state.trick.bestHolder = q;
        }
    }

    state.won[state.trick.bestHolder]++;
    state.remTricks--;
    state.currentLeader = state.trick.bestHolder;

    // Play remaining tricks to end of round
    while(state.remTricks > 0)
    {
        state.trick.leadSuit = std::nullopt;
        state.trick.bestCard = INVALID_CARD_ID;
        state.trick.bestHolder = state.currentLeader;
        state.trick.playersYetToPlay.clear();

        for(unsigned int i = 1; i < tracker.playerCount; ++i)
        {
            state.trick.playersYetToPlay.push_back((state.currentLeader + i) % tracker.playerCount);
        }

        // Leader plays
        const unsigned int leader = state.currentLeader;
        EvalContext leadCtx{};
        leadCtx.playerCount = tracker.playerCount;
        leadCtx.live = state.live;
        leadCtx.handSize = state.handSize;
        leadCtx.voidMask = state.voidMask;
        leadCtx.trumpSuit = tracker.trumpSuit;

        const CardId leadC = BasePolicy::chooseCard(state.hands[leader], leader, targets[leader],
                                                    state.won[leader], state.remTricks, state.trick,
                                                    leadCtx);

        state.hands[leader] &= ~cardBit(leadC);
        state.live &= ~cardBit(leadC);
        if(state.handSize[leader] > 0)
            state.handSize[leader]--;

        state.trick.leadSuit = static_cast<Suit>(cardSuit(leadC, profile.ranksPerSuit));
        state.trick.bestCard = leadC;
        state.trick.bestHolder = leader;

        // Followers play
        while(!state.trick.playersYetToPlay.empty())
        {
            const unsigned int q = state.trick.playersYetToPlay.front();
            state.trick.playersYetToPlay.erase(state.trick.playersYetToPlay.begin());

            EvalContext ctx{};
            ctx.playerCount = tracker.playerCount;
            ctx.live = state.live;
            ctx.handSize = state.handSize;
            ctx.voidMask = state.voidMask;
            ctx.trumpSuit = tracker.trumpSuit;

            const CardId c = BasePolicy::chooseCard(state.hands[q], q, targets[q], state.won[q],
                                                    state.remTricks, state.trick, ctx);

            state.hands[q] &= ~cardBit(c);
            state.live &= ~cardBit(c);
            if(state.handSize[q] > 0)
                state.handSize[q]--;

            state.voidMask[q] |= voidsShownBy(c, *state.trick.leadSuit, tracker.trumpSuit,
                                              profile.ranksPerSuit);

            if(tracker.cardBeats(c, state.trick.bestCard, *state.trick.leadSuit))
            {
                state.trick.bestCard = c;
                state.trick.bestHolder = q;
            }
        }

        state.won[state.trick.bestHolder]++;
        state.remTricks--;
        state.currentLeader = state.trick.bestHolder;
    }

    const unsigned int myTricks = state.won[tracker.mySeat];
    return scoreUtility(myTricks, state.won, targets[tracker.mySeat], targets, tracker, knobs);
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): laid out like the Reckoner doc, §5
CardId RolloutEngine::choosePlay(Mask myHand, const ReckonerTracker& tracker,
                                 const ReckonerKnobs& knobs, std::mt19937& rng)
{
    const auto& profile = getDeckProfile(tracker.playerCount);

    std::optional<Suit> leadSuit = std::nullopt;
    CardId bestCard = INVALID_CARD_ID;
    unsigned int bestHolder = tracker.currentTrickLeader;

    if(!tracker.currentTrickCards.empty())
    {
        const CardId leadC = tracker.currentTrickCards.front().card;
        leadSuit = static_cast<Suit>(cardSuit(leadC, profile.ranksPerSuit));
        bestCard = leadC;
        bestHolder = tracker.currentTrickCards.front().seat;

        for(std::size_t i = 1; i < tracker.currentTrickCards.size(); ++i)
        {
            if(tracker.cardBeats(tracker.currentTrickCards[i].card, bestCard, *leadSuit))
            {
                bestCard = tracker.currentTrickCards[i].card;
                bestHolder = tracker.currentTrickCards[i].seat;
            }
        }
    }

    const Mask legal = BasePolicy::legalCards(myHand, leadSuit, tracker.trumpSuit, profile);
    if(legal == 0)
        return INVALID_CARD_ID;
    if(popcount(legal) == 1)
        return static_cast<CardId>(std::countr_zero(legal));

    // Candidate reduction by equivalence classes (§5.1)
    // The card that is winning the trick separates two held cards too: the higher one may beat it
    // and the lower one may not.
    Mask separators = tracker.getUnseenCards(myHand);
    if(bestCard != INVALID_CARD_ID)
        separators |= cardBit(bestCard);

    std::vector<CardId> candidates;

    for(unsigned int s = 0; s < 4; ++s)
    {
        Mask inSuit = legal & maskSuit(s, profile);
        std::vector<CardId> suitCards;
        while(inSuit != 0)
        {
            const CardId c = static_cast<CardId>(std::countr_zero(inSuit));
            suitCards.push_back(c);
            inSuit &= inSuit - 1ULL;
        }

        std::ranges::sort(suitCards, [&](CardId a, CardId b)
        { return cardRank(a, profile.ranksPerSuit) < cardRank(b, profile.ranksPerSuit); });

        for(std::size_t i = 0; i < suitCards.size(); ++i)
        {
            if(i == 0)
            {
                candidates.push_back(suitCards[i]);
            }
            else
            {
                const CardId prev = candidates.back();
                const CardId curr = suitCards[i];
                if((separators & maskBetween(prev, curr, profile)) != 0)
                {
                    candidates.push_back(curr);
                }
            }
        }
    }

    if(candidates.size() == 1)
        return candidates.front();

    const int bid = tracker.bids[tracker.mySeat];
    const int need = (bid != UNBID) ? (bid - static_cast<int>(tracker.won[tracker.mySeat])) : 0;
    const int rem = static_cast<int>(tracker.roundTrickCount - tracker.completedTricks.size());

    // Prepare trick state for BasePolicy
    TrickState trickState{};
    trickState.leadSuit = leadSuit;
    trickState.bestCard = bestCard;
    trickState.bestHolder = bestHolder;

    std::vector<bool> playedInTrick(tracker.playerCount, false);
    for(const auto& tc : tracker.currentTrickCards)
        playedInTrick[tc.seat] = true;

    unsigned int cur = tracker.currentTrickLeader;
    for(unsigned int i = 0; i < tracker.playerCount; ++i)
    {
        if(!playedInTrick[cur] && cur != tracker.mySeat)
            trickState.playersYetToPlay.push_back(cur);
        cur = (cur + 1) % tracker.playerCount;
    }

    const EvalContext ctx = tracker.makeCurrentEvalContext();
    const CardId baseMove = BasePolicy::chooseCard(myHand, tracker.mySeat, bid,
                                                   tracker.won[tracker.mySeat], rem, trickState,
                                                   ctx);

    // Without a simulation the base policy's card answers, from the candidates that suit what the
    // Reckoner needs from the trick.
    const auto baseAnswer = [&]
    {
        const std::vector<CardId> fitting = cardsFittingNeed(candidates, need, rem, leadSuit,
                                                             bestCard, tracker);
        if(fitting.size() == 1)
            return fitting.front();

        return findEquivalentRepresentative(baseMove, fitting, separators, profile);
    };

    if(knobs.K_play == 0)
        return baseAnswer();

    const auto samples = Sampler::drawSamples(knobs.K_play, tracker, myHand, rng);
    if(samples.empty())
        return baseAnswer();

    // Targets for rollouts: use bids if known, else guess
    std::array<int, 6> targets{};
    for(unsigned int p = 0; p < tracker.playerCount; ++p)
    {
        targets[p] = (tracker.bids[p] != UNBID) ? tracker.bids[p] : 0;
    }

    const CardId baseRep = findEquivalentRepresentative(baseMove, candidates, separators, profile);

    std::vector<ChoiceEstimate> estimates;
    std::optional<std::size_t> baseChoice;

    for(CardId c : candidates)
    {
        DealTally tally;
        for(const auto& s : samples)
        {
            const RolloutResult result = rollout(s, c, myHand, tracker, knobs, targets);
            tally.add(s.weight, result.own, result.utility,
                      std::cmp_equal(result.myTricks, targets[tracker.mySeat]));
        }

        if(c == baseRep)
            baseChoice = estimates.size();
        estimates.push_back(tally.estimate(std::max(bid, 0)));
    }

    const std::vector<ChoiceLabel> labels = labelChoices(estimates, knobs.margin,
                                                         tracker.streakAtStake());

    return candidates[pickChoice(estimates, labels, percentagesOf(knobs), knobs.margin, baseChoice,
                                 rng)];
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): laid out like the Reckoner doc, §6
unsigned int RolloutEngine::chooseBid(unsigned int R, Mask myHand,
                                      std::optional<unsigned int> forbiddenBet,
                                      const ReckonerTracker& tracker, const ReckonerKnobs& knobs,
                                      std::mt19937& rng)
{
    // 1-trick rounds (§6.2)
    if(R == 1)
    {
        if(forbiddenBet && *forbiddenBet == 1)
            return 0;
        if(forbiddenBet && *forbiddenBet == 0)
            return 1;

        // Without a simulation the hand's own estimate answers.
        const auto bidByHand = [&]
        {
            const float e = evalHand(myHand, tracker.mySeat, tracker.initialContext);
            return (e > common::THRESHOLD_ONE_TRICK) ? 1u : 0u;
        };

        if(knobs.K_bid == 0)
            return bidByHand();

        // Estimate P(win) using samples
        const auto samples = Sampler::drawSamples(200, tracker, myHand, rng);
        if(samples.empty())
            return bidByHand();

        // One card and one trick need no rollout: each sampled deal is played
        // out directly. The samples are importance-weighted, so average them by
        // weight; counting each once estimates the proposal, not the posterior.
        float winWeight = 0.0f;
        float totalWeight = 0.0f;
        bool wonADeal = false;
        bool lostADeal = false;
        const CardId myCard = static_cast<CardId>(std::countr_zero(myHand));
        const auto& profile = getDeckProfile(tracker.playerCount);

        for(const auto& s : samples)
        {
            TrickState trick{};

            // Play in seat order from opener
            unsigned int cur = tracker.opener;
            for(unsigned int i = 0; i < tracker.playerCount; ++i)
            {
                CardId card = (cur == tracker.mySeat)
                                ? myCard
                                : static_cast<CardId>(std::countr_zero(s.hands[cur]));
                if(i == 0)
                {
                    trick.leadSuit = static_cast<Suit>(cardSuit(card, profile.ranksPerSuit));
                    trick.bestCard = card;
                    trick.bestHolder = cur;
                }
                else
                {
                    // NOLINTNEXTLINE(bugprone-unchecked-optional-access): i == 0 sets leadSuit
                    if(tracker.cardBeats(card, trick.bestCard, *trick.leadSuit))
                    {
                        trick.bestCard = card;
                        trick.bestHolder = cur;
                    }
                }
                cur = (cur + 1) % tracker.playerCount;
            }

            const bool iWin = trick.bestHolder == tracker.mySeat;
            totalWeight += s.weight;
            if(iWin)
                winWeight += s.weight;

            if(s.weight > 0.0f)
            {
                if(iWin)
                    wonADeal = true;
                else
                    lostADeal = true;
            }
        }

        // The weights can all be 0, and then nothing was won.
        const bool anyWeight = totalWeight > 0.0f;
        const float p = anyWeight ? (winWeight / totalWeight) : 0.0f;

        // Bid 0 earns 5 when another seat wins and -1 when I do; bid 1 earns 6 when I win and -1
        // when I don't. A round of one card never counts for streaks.
        const std::array<ChoiceEstimate, 2> estimates{
            ChoiceEstimate{ 5.0f - 6.0f * p, 5.0f - 6.0f * p, 1.0f - p, anyWeight && !wonADeal, 0 },
            ChoiceEstimate{ 7.0f * p - 1.0f, 7.0f * p - 1.0f, p, anyWeight && !lostADeal, 1 }
        };
        const std::vector<ChoiceLabel> labels = labelChoices(estimates, 0.0f, false);

        return static_cast<unsigned int>(pickChoice(estimates, labels, percentagesOf(knobs), 0.0f,
                                                    std::nullopt, rng));
    }

    // General rounds (R >= 2, §6.1)
    if(knobs.K_bid == 0)
    {
        const float e = evalHand(myHand, tracker.mySeat, tracker.initialContext);
        int b = std::clamp(static_cast<int>(std::round(e)), 0, static_cast<int>(R));
        if(forbiddenBet && std::cmp_equal(b, *forbiddenBet))
        {
            b = (b == 0) ? 1 : b - 1;
        }
        return static_cast<unsigned int>(b);
    }

    const auto samples = Sampler::drawSamples(knobs.K_bid, tracker, myHand, rng);
    if(samples.empty())
    {
        const float e = evalHand(myHand, tracker.mySeat, tracker.initialContext);
        int b = std::clamp(static_cast<int>(std::round(e)), 0, static_cast<int>(R));
        if(forbiddenBet && std::cmp_equal(b, *forbiddenBet))
            b = (b == 0) ? 1 : b - 1;
        return static_cast<unsigned int>(b);
    }

    const unsigned int lastBidder = (tracker.opener + tracker.playerCount - 1)
                                  % tracker.playerCount;

    // Estimate each candidate b in 0..R. The opponents' points do not count: a bid is judged by
    // what it gives the Reckoner.
    std::vector<ChoiceEstimate> estimates;
    std::vector<unsigned int> bids;

    for(unsigned int b = 0; b <= R; ++b)
    {
        if(forbiddenBet && b == *forbiddenBet)
            continue;

        DealTally tally;

        for(const auto& s : samples)
        {
            // Determine targets for simulated opponents (§6.1)
            std::array<int, 6> targets{};
            targets[tracker.mySeat] = static_cast<int>(b);

            unsigned int bidsSum = b;
            unsigned int cur = tracker.opener;

            for(unsigned int i = 0; i < tracker.playerCount; ++i)
            {
                if(cur != tracker.mySeat)
                {
                    if(tracker.bids[cur] != UNBID)
                    {
                        targets[cur] = tracker.bids[cur];
                        bidsSum += static_cast<unsigned int>(targets[cur]);
                    }
                    else
                    {
                        const Mask startHand = s.hands[cur];
                        const float eO = evalHand(startHand, cur, tracker.initialContext);
                        const float est = eO + tracker.opponentModels[cur].bias;
                        int tgt = std::clamp(static_cast<int>(std::round(est)), 0,
                                             static_cast<int>(R));

                        if(cur == lastBidder)
                        {
                            if(bidsSum + static_cast<unsigned int>(tgt) == R)
                            {
                                const float frac = est - std::floor(est);
                                if(frac >= 0.5f)
                                    tgt = std::cmp_less(tgt, R) ? (tgt + 1) : (tgt - 1);
                                else
                                    tgt = (tgt > 0) ? (tgt - 1) : (tgt + 1);
                                tgt = std::clamp(tgt, 0, static_cast<int>(R));
                            }
                        }

                        targets[cur] = tgt;
                        bidsSum += static_cast<unsigned int>(tgt);
                    }
                }
                cur = (cur + 1) % tracker.playerCount;
            }

            const RolloutResult result = rollout(s, std::nullopt, myHand, tracker, knobs, targets);
            tally.add(s.weight, result.own, result.own, result.myTricks == b);
        }

        estimates.push_back(tally.estimate(static_cast<int>(b)));
        bids.push_back(b);
    }

    const std::vector<ChoiceLabel> labels = labelChoices(estimates, 0.0f, tracker.streakAtStake());

    return bids[pickChoice(estimates, labels, percentagesOf(knobs), 0.0f, std::nullopt, rng)];
}

} // namespace romanian_whist::reckoner
