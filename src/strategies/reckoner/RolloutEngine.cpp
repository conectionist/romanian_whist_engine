#include <romanian_whist/strategies/reckoner/RolloutEngine.h>
#include <romanian_whist/Scoring.h>
#include <romanian_whist/strategies/common/OneTrickThreshold.h>
#include <romanian_whist/strategies/reckoner/ChoiceLabels.h>
#include <romanian_whist/strategies/reckoner/ReckonerKnobs.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <utility>
#include <vector>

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

// One card of each group of legal cards that play the same: cards of a suit with no separator
// between them.
std::vector<CardId> distinctCards(Mask legal, Mask separators, const DeckProfile& profile)
{
    std::vector<CardId> cards;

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
            if(i == 0 || (separators & maskBetween(cards.back(), suitCards[i], profile)) != 0)
                cards.push_back(suitCards[i]);
        }
    }

    return cards;
}

// Plays `card` for `seat` in the trick under way, and records the voids it shows.
void playCard(RolloutState& state, unsigned int seat, CardId card, const ReckonerTracker& tracker,
              const DeckProfile& profile)
{
    state.hands[seat] &= ~cardBit(card);
    state.live &= ~cardBit(card);
    if(state.handSize[seat] > 0)
        state.handSize[seat]--;

    // Nobody has led yet, so this card sets the suit and cannot fail to follow it
    if(!state.trick.leadSuit)
    {
        state.trick.leadSuit = static_cast<Suit>(cardSuit(card, profile.ranksPerSuit));
        state.trick.bestCard = card;
        state.trick.bestHolder = seat;
        return;
    }

    state.voidMask[seat] |= voidsShownBy(card, *state.trick.leadSuit, tracker.trumpSuit,
                                         profile.ranksPerSuit);

    if(tracker.cardBeats(card, state.trick.bestCard, *state.trick.leadSuit))
    {
        state.trick.bestCard = card;
        state.trick.bestHolder = seat;
    }
}

// The trick goes to its winner, who leads the next one.
void closeTrick(RolloutState& state, unsigned int playerCount)
{
    state.won[state.trick.bestHolder]++;
    state.remTricks--;
    state.currentLeader = state.trick.bestHolder;

    state.trick.leadSuit = std::nullopt;
    state.trick.bestCard = INVALID_CARD_ID;
    state.trick.bestHolder = state.currentLeader;
    state.trick.playersYetToPlay.clear();
    for(unsigned int i = 0; i < playerCount; ++i)
        state.trick.playersYetToPlay.push_back((state.currentLeader + i) % playerCount);
}

// The deal of `sample` as it stands now, with `myCard` played if it is given.
RolloutState startingState(const DealSample& sample, std::optional<CardId> myCard, Mask myHand,
                           const ReckonerTracker& tracker, const DeckProfile& profile)
{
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
        playCard(state, tracker.mySeat, *myCard, tracker, profile);

        auto it = std::ranges::find(state.trick.playersYetToPlay, tracker.mySeat);
        if(it != state.trick.playersYetToPlay.end())
        {
            state.trick.playersYetToPlay.erase(it);
        }
    }

    return state;
}

// The Reckoner's points for its tricks, with the streak bonus when a run of five is at stake.
float ownPoints(unsigned int myTricks, int myBid, const ReckonerTracker& tracker)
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

    return own;
}

// How a simulated round is played on.
struct Playout
{
    const ReckonerTracker& tracker;
    const DeckProfile& profile;
    const std::array<int, 6>& targets;
    unsigned int lookAheadTricks; // the Reckoner looks ahead once at most this many are left
    unsigned int lookAheadDeals;  // the deals each look-ahead plays its cards on
};

CardId policyCard(const RolloutState& state, unsigned int seat, const Playout& play)
{
    EvalContext ctx{};
    ctx.playerCount = play.tracker.playerCount;
    ctx.live = state.live;
    ctx.handSize = state.handSize;
    ctx.voidMask = state.voidMask;
    ctx.trumpSuit = play.tracker.trumpSuit;

    return BasePolicy::chooseCard(state.hands[seat], seat, play.targets[seat], state.won[seat],
                                  state.remTricks, state.trick, ctx);
}

// SplitMix64's step.
std::uint64_t mix(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31U);
}

// Gives each of `seats`, in turn, the first cards of `cards` it may hold, as many as it holds in
// `state`. False when a seat runs short.
bool dealInOrder(const std::vector<CardId>& cards, const std::vector<unsigned int>& seats,
                 RolloutState& state, const DeckProfile& profile)
{
    std::array<Mask, 6> hands{};
    Mask dealt = 0;
    for(const unsigned int o : seats)
    {
        int need = popcount(state.hands[o]);
        for(const CardId c : cards)
        {
            if(need == 0)
                break;
            const bool lacksSuit = ((state.voidMask[o] >> cardSuit(c, profile.ranksPerSuit)) & 1U)
                                != 0;
            if((dealt & cardBit(c)) != 0 || lacksSuit)
                continue;
            hands[o] |= cardBit(c);
            dealt |= cardBit(c);
            --need;
        }
        if(need > 0)
            return false;
    }

    for(const unsigned int o : seats)
        state.hands[o] = hands[o];
    return true;
}

// Deals the cards `seat` can't see, undealt ones included, to the other seats, each keeping its
// number of cards and the suits it is known to lack; the seats with the most voids are dealt first.
// If 20 tries find no such deal, the deal stays as it was.
void dealAgain(RolloutState& state, unsigned int seat, const Playout& play, std::uint64_t& seed)
{
    const Mask pool = state.live & ~state.hands[seat];
    std::vector<unsigned int> seats;
    for(unsigned int o = 0; o < play.tracker.playerCount; ++o)
    {
        if(o != seat)
            seats.push_back(o);
    }
    std::ranges::stable_sort(seats, std::ranges::greater{},
                             [&](unsigned int o) { return std::popcount(state.voidMask[o]); });

    std::vector<CardId> cards;
    for(Mask m = pool; m != 0; m &= m - 1ULL)
        cards.push_back(static_cast<CardId>(std::countr_zero(m)));

    for(int attempt = 0; attempt < 20; ++attempt)
    {
        for(std::size_t i = cards.size(); i > 1; --i)
        {
            seed = mix(seed);
            std::swap(cards[i - 1], cards[seed % i]);
        }
        if(dealInOrder(cards, seats, state, play.profile))
            return;
    }
}

void playOn(RolloutState& state, const Playout& play);

// The Reckoner's own card later in a simulated round. Each distinct legal card is played out by
// the base policy on a few deals of the cards it can't see, never the simulated deal itself, which
// it would not know at the table. The card with the most points over them is played; the policy's
// own card, if it is among them.
CardId lookAheadCard(const RolloutState& state, unsigned int seat, const Playout& play)
{
    const Mask legal = BasePolicy::legalCards(state.hands[seat], state.trick.leadSuit,
                                              play.tracker.trumpSuit, play.profile);
    Mask separators = (state.trick.bestCard != INVALID_CARD_ID) ? cardBit(state.trick.bestCard) : 0;
    for(unsigned int o = 0; o < play.tracker.playerCount; ++o)
    {
        if(o != seat)
            separators |= state.hands[o];
    }

    const std::vector<CardId> candidates = distinctCards(legal, separators, play.profile);
    if(candidates.size() < 2)
        return candidates.empty() ? policyCard(state, seat, play) : candidates.front();

    Playout byPolicy = play;
    byPolicy.lookAheadTricks = 0;

    // Seeded from the position, so a rollout depends on its deal alone and draws nothing from the
    // decision's generator.
    std::uint64_t seed = state.live;
    for(const Mask hand : state.hands)
        seed = mix(seed ^ hand);

    const int bid = std::max(play.targets[seat], 0);
    std::vector<float> points(candidates.size(), 0.0f);
    for(unsigned int d = 0; d < play.lookAheadDeals; ++d)
    {
        RolloutState deal = state;
        dealAgain(deal, seat, play, seed);

        for(std::size_t i = 0; i < candidates.size(); ++i)
        {
            RolloutState after = deal;
            playCard(after, seat, candidates[i], play.tracker, play.profile);
            playOn(after, byPolicy);
            points[i] += ownPoints(after.won[seat], bid, play.tracker);
        }
    }

    const float most = *std::ranges::max_element(points);
    const CardId policy = findEquivalentRepresentative(policyCard(state, seat, play), candidates,
                                                       separators, play.profile);
    const auto chosen = std::ranges::find(candidates, policy);
    if(chosen != candidates.end()
       && points[static_cast<std::size_t>(chosen - candidates.begin())] == most)
        return policy;
    return candidates[static_cast<std::size_t>(std::ranges::find(points, most) - points.begin())];
}

// Plays the round to its end. The Reckoner's own cards come from a look-ahead once at most
// `lookAheadTricks` tricks are left, every other card from the base policy.
void playOn(RolloutState& state, const Playout& play)
{
    do
    {
        while(!state.trick.playersYetToPlay.empty())
        {
            const unsigned int q = state.trick.playersYetToPlay.front();
            state.trick.playersYetToPlay.erase(state.trick.playersYetToPlay.begin());

            const bool lookAhead = q == play.tracker.mySeat && play.lookAheadDeals > 0
                                && state.remTricks <= play.lookAheadTricks;
            const CardId c = lookAhead ? lookAheadCard(state, q, play) : policyCard(state, q, play);
            playCard(state, q, c, play.tracker, play.profile);
        }

        closeTrick(state, play.tracker.playerCount);
    }
    while(state.remTricks > 0);
}

// A deal seen whole, while a way of playing it out is looked for.
struct Position
{
    std::array<Mask, 6> hands{};
    std::array<unsigned int, 6> won{};
    std::optional<Suit> leadSuit;
    CardId bestCard = INVALID_CARD_ID;
    unsigned int bestHolder = 0;
    unsigned int next = 0;      // the seat to play next
    unsigned int toPlay = 0;    // the seats still to play in this trick, `next` among them
    unsigned int remTricks = 0; // the trick being played among them
};

Position positionOf(const RolloutState& state)
{
    Position p{};
    p.hands = state.hands;
    p.won = state.won;
    p.leadSuit = state.trick.leadSuit;
    p.bestCard = state.trick.bestCard;
    p.bestHolder = state.trick.bestHolder;
    p.toPlay = static_cast<unsigned int>(state.trick.playersYetToPlay.size());
    p.next = state.trick.playersYetToPlay.empty() ? 0 : state.trick.playersYetToPlay.front();
    p.remTricks = state.remTricks;
    return p;
}

struct BidSearch
{
    const ReckonerTracker& tracker;
    const DeckProfile& profile;
    unsigned int seat;
    unsigned int target;
    int budget;
};

// Whether some way of playing on, every seat free to play any legal card, leaves the seat with
// exactly its target. Out of budget it stops at once and says yes, with the budget below 0.
bool canReach(BidSearch& search, Position p)
{
    if(--search.budget < 0)
        return true;

    if(p.toPlay == 0)
    {
        p.won[p.bestHolder]++;
        p.remTricks--;
        if(p.remTricks == 0)
            return p.won[search.seat] == search.target;

        p.leadSuit = std::nullopt;
        p.bestCard = INVALID_CARD_ID;
        p.next = p.bestHolder;
        p.toPlay = search.tracker.playerCount;
    }

    if(p.won[search.seat] > search.target || p.won[search.seat] + p.remTricks < search.target)
        return false;

    const unsigned int q = p.next;
    const Mask legal = BasePolicy::legalCards(p.hands[q], p.leadSuit, search.tracker.trumpSuit,
                                              search.profile);

    // Two cards of a suit with no other card left between them play the same.
    Mask others = (p.bestCard != INVALID_CARD_ID) ? cardBit(p.bestCard) : 0;
    for(unsigned int o = 0; o < search.tracker.playerCount; ++o)
    {
        if(o != q)
            others |= p.hands[o];
    }

    CardId previous = INVALID_CARD_ID;
    for(Mask rem = legal; rem != 0; rem &= rem - 1ULL)
    {
        const CardId c = static_cast<CardId>(std::countr_zero(rem));
        const bool sameAsPrevious = previous != INVALID_CARD_ID
                                 && cardSuit(previous, search.profile.ranksPerSuit)
                                        == cardSuit(c, search.profile.ranksPerSuit)
                                 && (others & maskBetween(previous, c, search.profile)) == 0;
        previous = c;
        if(sameAsPrevious)
            continue;

        Position after = p;
        after.hands[q] &= ~cardBit(c);
        if(!after.leadSuit)
        {
            after.leadSuit = static_cast<Suit>(cardSuit(c, search.profile.ranksPerSuit));
            after.bestCard = c;
            after.bestHolder = q;
        }
        else if(search.tracker.cardBeats(c, after.bestCard, *after.leadSuit))
        {
            after.bestCard = c;
            after.bestHolder = q;
        }
        after.next = (q + 1) % search.tracker.playerCount;
        after.toPlay--;

        if(canReach(search, after))
            return true;
    }

    return false;
}

} // namespace

RolloutEngine::BidReach RolloutEngine::reachBid(CardId card, const std::vector<DealSample>& samples,
                                                Mask myHand, const ReckonerTracker& tracker,
                                                unsigned int bid, int dealBudget, int cardBudget)
{
    const auto& profile = getDeckProfile(tracker.playerCount);

    int left = cardBudget;
    bool gaveUp = false;
    for(const DealSample& sample : samples)
    {
        if(sample.weight <= 0.0f)
            continue;
        if(left <= 0)
            return BidReach::GaveUp;

        const int budget = std::min(dealBudget, left);
        BidSearch search{ tracker, profile, tracker.mySeat, bid, budget };
        const bool reached =
            canReach(search, positionOf(startingState(sample, card, myHand, tracker, profile)));
        left -= budget - std::max(search.budget, 0);

        if(search.budget < 0)
            gaveUp = true;
        else if(reached)
            return BidReach::Found;
    }

    return gaveUp ? BidReach::GaveUp : BidReach::Impossible;
}

RolloutEngine::RolloutResult RolloutEngine::scoreUtility(unsigned int myTricks,
                                                         const std::array<unsigned int, 6>& won,
                                                         int myBid, const std::array<int, 6>& bids,
                                                         const ReckonerTracker& tracker,
                                                         const ReckonerKnobs& knobs)
{
    const float own = ownPoints(myTricks, myBid, tracker);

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

RolloutEngine::RolloutResult
RolloutEngine::rollout(const DealSample& sample, std::optional<CardId> myCard, Mask myHand,
                       const ReckonerTracker& tracker, const ReckonerKnobs& knobs,
                       const std::array<int, 6>& targets, unsigned int lookAheadTricks)
{
    const auto& profile = getDeckProfile(tracker.playerCount);
    RolloutState state = startingState(sample, myCard, myHand, tracker, profile);
    playOn(state, Playout{ tracker, profile, targets, lookAheadTricks, knobs.ownLookAheadDeals });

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

    std::vector<CardId> candidates = distinctCards(legal, separators, profile);
    if(candidates.size() == 1)
        return candidates.front();

    const int bid = tracker.bids[tracker.mySeat];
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

    const CardId baseRep = findEquivalentRepresentative(baseMove, candidates, separators, profile);

    // Without a simulation the base policy's card answers. A tracker that has missed events gets
    // none: its deals would leave a simulated seat without a card, or play on past the last trick.
    if(knobs.K_play == 0 || popcount(myHand) != rem)
        return baseRep;

    const auto samples = Sampler::drawSamples(knobs.K_play, tracker, myHand, rng);
    if(samples.empty())
        return baseRep;

    // Targets for rollouts: use bids if known, else guess
    std::array<int, 6> targets{};
    for(unsigned int p = 0; p < tracker.playerCount; ++p)
    {
        targets[p] = (tracker.bids[p] != UNBID) ? tracker.bids[p] : 0;
    }

    std::vector<ChoiceEstimate> estimates;
    std::optional<std::size_t> baseChoice;

    for(CardId c : candidates)
    {
        DealTally tally;
        for(const auto& s : samples)
        {
            const RolloutResult result = rollout(s, c, myHand, tracker, knobs, targets,
                                                 knobs.ownLookAheadTricks);
            tally.add(s.weight, result.own, result.utility,
                      std::cmp_equal(result.myTricks, targets[tracker.mySeat]));
        }

        if(c == baseRep)
            baseChoice = estimates.size();
        estimates.push_back(tally.estimate(std::max(bid, 0)));
    }

    // When no card makes the bid in any deal, the points tell the cards apart only by how far the
    // bid is missed. A card that no way of playing any deal makes it with is then out, when a way
    // has been found for another one. A card whose search gave up stays in.
    const unsigned int won = tracker.won[tracker.mySeat];
    const bool bidStillOpen = bid >= 0 && std::cmp_less_equal(won, bid)
                           && std::cmp_less_equal(bid, static_cast<int>(won) + rem);
    if(bidStillOpen && std::ranges::all_of(estimates, [](const ChoiceEstimate& e) {
        return e.madeShare <= 0.0f;
    }))
    {
        std::vector<BidReach> reach;
        for(CardId c : candidates)
            reach.push_back(reachBid(c, samples, myHand, tracker, static_cast<unsigned int>(bid),
                                     SearchDealBudget, SearchCardBudget));

        if(std::ranges::find(reach, BidReach::Found) != reach.end())
        {
            for(std::size_t i = candidates.size(); i-- > 0;)
            {
                if(reach[i] != BidReach::Impossible)
                    continue;
                candidates.erase(candidates.begin() + static_cast<std::ptrdiff_t>(i));
                estimates.erase(estimates.begin() + static_cast<std::ptrdiff_t>(i));
                if(baseChoice == i)
                    baseChoice = std::nullopt;
                else if(baseChoice && *baseChoice > i)
                    --*baseChoice;
            }
        }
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
    // A tracker that has missed the start of the round cannot deal it.
    const bool canSimulate = knobs.K_bid > 0 && tracker.roundTrickCount == R
                          && tracker.completedTricks.empty() && std::cmp_equal(popcount(myHand), R);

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

        if(!canSimulate)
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
    const auto bidByHand = [&]
    {
        const float e = evalHand(myHand, tracker.mySeat, tracker.initialContext);
        int b = std::clamp(static_cast<int>(std::round(e)), 0, static_cast<int>(R));
        if(forbiddenBet && std::cmp_equal(b, *forbiddenBet))
            b = (b == 0) ? 1 : b - 1;
        return static_cast<unsigned int>(b);
    };

    if(!canSimulate)
        return bidByHand();

    const auto samples = Sampler::drawSamples(knobs.K_bid, tracker, myHand, rng);
    if(samples.empty())
        return bidByHand();

    const unsigned int lastBidder = (tracker.opener + tracker.playerCount - 1)
                                  % tracker.playerCount;

    // Estimate each candidate b in 0..R. The opponents' points do not count: a bid is judged by
    // what it gives the Reckoner.
    std::vector<ChoiceEstimate> estimates;
    std::vector<unsigned int> bids;

    // A bid's estimate over the first `deals` deals, the Reckoner's own cards from the look-ahead
    // once at most `lookAhead` tricks are left. The deals are drawn independently, so the first
    // ones are a fair share of them.
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): laid out like the Reckoner doc, §6.1
    const auto estimateBid = [&](unsigned int b, std::size_t deals, unsigned int lookAhead)
    {
        DealTally tally;

        for(std::size_t d = 0; d < deals; ++d)
        {
            const DealSample& s = samples[d];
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
                        const float est = eO + tracker.biasFor(cur);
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

            const RolloutResult result = rollout(s, std::nullopt, myHand, tracker, knobs, targets,
                                                 lookAhead);
            tally.add(s.weight, result.own, result.own, result.myTricks == b);
        }

        return tally.estimate(static_cast<int>(b));
    };

    for(unsigned int b = 0; b <= R; ++b)
    {
        if(forbiddenBet && b == *forbiddenBet)
            continue;

        estimates.push_back(estimateBid(b, samples.size(), 0));
        bids.push_back(b);
    }

    // The base policy plays a bid that needs careful play worse than the Reckoner will. The
    // look-ahead makes a rollout about twelve times dearer, so it replays only the bids that can
    // come out best, on fewer deals.
    if(knobs.bidLookAheadBids > 0 && knobs.bidLookAheadDeals > 0 && knobs.ownLookAheadTricks > 0
       && knobs.ownLookAheadDeals > 0)
    {
        const std::size_t dealCount = std::min<std::size_t>(knobs.bidLookAheadDeals,
                                                            samples.size());
        std::vector<bool> replayed(estimates.size(), false);
        const auto replay = [&](std::size_t i)
        {
            const ChoiceEstimate again = estimateBid(bids[i], dealCount, knobs.ownLookAheadTricks);
            // Made in every deal only if both passes say so: the first saw more deals, the second
            // played them better.
            const bool alwaysMade = estimates[i].alwaysMade && again.alwaysMade;
            estimates[i] = again;
            estimates[i].alwaysMade = alwaysMade;
            replayed[i] = true;
        };

        std::vector<std::size_t> order(estimates.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        std::ranges::stable_sort(order, [&](std::size_t a, std::size_t c)
        { return estimates[a].points > estimates[c].points; });
        for(std::size_t i = 0; i < std::min<std::size_t>(knobs.bidLookAheadBids, order.size()); ++i)
            replay(order[i]);

        // The look-ahead can also lower a bid's points, and then a bid it never played comes out
        // ahead. Replaying that one too keeps every bid that can be played checked by it.
        while(true)
        {
            std::size_t best = 0;
            for(std::size_t i = 1; i < estimates.size(); ++i)
            {
                if(estimates[i].points > estimates[best].points)
                    best = i;
            }
            if(replayed[best])
                break;
            replay(best);
        }
    }

    const std::vector<ChoiceLabel> labels = labelChoices(estimates, 0.0f, tracker.streakAtStake());

    return bids[pickChoice(estimates, labels, percentagesOf(knobs), 0.0f, std::nullopt, rng)];
}

} // namespace romanian_whist::reckoner
