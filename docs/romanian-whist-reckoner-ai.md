# "Reckoner" — a tracking + Monte-Carlo AI for Romanian Whist

Design goals, in priority order: (1) consistently beat LowRisk, (2) be a hard opponent for a skilled
human, (3) decide in well under 100 ms per move on one core, as a rule: the first cards of a large
round can take up to about a quarter of a second (§10). Everything below is meant to be
implementable directly from the pseudocode. Numbers that are guesses rather than derivations are
listed as knobs in §9.

## 0. Architecture

Five components, layered:

| Component | Role | Cost |
|---|---|---|
| **Tracker** (§1) | Bitmask memory of the round: cards played and by whom, the turned-up trump card (dead), known voids (incl. trump voids implied by the must-trump rule), bids/tricks, and soft "rank-gap" constraints inferred from how each opponent played | O(1) per observed card |
| **Evaluator** (§2) | Fast, round-shape-aware estimate of a hand's expected tricks | ~0.1–0.3 µs |
| **Sampler** (§3) | Draws plausible full deals of the unseen cards consistent with the Tracker, weighted by bid plausibility and play consistency | ~3–5 µs per deal |
| **Base policy** (§4) | Rule-based target-hitting player: DUCK / TAKE / BALANCE modes, sure-win logic, 1-ply "alignment" lookahead. Runs inside every simulation; also the fallback move | ~0.3–2.5 µs per decision |
| **Decision layer** (§5, §6) | Bidding and card play by Monte-Carlo rollouts: for each candidate (bid or card), play out the rest of the round over many sampled deals with everyone using the base policy, except my own cards in the last tricks of a card's rollouts and of the best bids' second pass (§5.2, §6.1); label each candidate by its own expected score (streak bonus included) and how often it makes the bid, and play one of the best labels (§5.5) | 1–250 ms per play, 20–170 ms per bid |

The base policy alone already beats LowRisk (memory, sure-win/sure-lose logic, and real
exact-hit decisions). The MC layer adds lookahead and opponent modeling and is what makes it hard
for a human.

The method is "determinization" (perfect-information Monte Carlo, as in Bridge and Skat programs).
Its known bias — strategy fusion, i.e. acting as if you will know the deal later — is kept small by
using an information-limited rollout policy instead of a double-dummy solver.

---

## 1. Representation and Tracker

### 1.1 Cards as bitmasks

```
D = deck size (8·N for N players).  card id c in [0, D).
suit(c) = c / RANKS,  rank(c) = c % RANKS    (higher rank = stronger)
Mask = uint64_t

Precomputed masks:
  SUIT[s]        all cards of suit s
  ABOVE[c]       cards of suit(c) with rank > rank(c)
  BELOW[c]       cards of suit(c) with rank < rank(c)
  BETWEEN(a,b)   = ABOVE[a] & BELOW[b]   (same suit, a lower than b)
```

Every set the AI reasons about (hand, live cards, unseen cards, "higher cards of this suit still
out") is a mask, so every question in §2–§4 is an AND plus a popcount.

### 1.2 Tracker state (per round)

```
N, R (round size), trumpSuit (or NONE), trumpCard (or NONE)
seatOrder[], opener (leads trick 1), bid[p] (or UNBID), won[p]
live        : Mask   // not yet played and not the turned-up card: could be in a hand or in the dead pile
playedBy[p] : Mask   // cards p has played this round (for end-of-round reconstruction)
handSize[p] : int    // cards p still holds (already decremented for the current trick)
void[p]     : 4 bits // suits p is known not to hold
constraints : list of (p, excluded : Mask, conf : float)   // "p holds none of `excluded`", believed with prob conf
trick log   : leader, cards in order, winner — for each completed trick and the current one
deadCount   = popcount(live) − Σ_p handSize[p]   // undealt cards; constant through the round, 0 in 8-trick rounds
```

Derived, from my seat: `unseen = live & ~myHand`. Note that `live` excludes the turned-up card,
so its rank feeds straight into every "top remaining card" test: a turned-up trump ace makes your
trump king the master trump for the whole round, a turned-up side-suit ace makes your king in
that suit top. LowRisk ignores the turn-up's rank entirely.

In 8-trick rounds `deadCount = 0`, so every unseen card is definitely in someone's hand; the
Tracker's inferences are strongest exactly where the biggest scores are.

### 1.3 Update rules and hard inferences

On every observed play `(p, c)` in a trick with lead suit `L` (NONE if `p` led) and current best
card `B` (before `p` played):

```
live &= ~bit(c);  playedBy[p] |= bit(c);  handSize[p]--
if L != NONE and suit(c) != L:
    void[p] |= L                                     // failed to follow
    if trumpSuit != NONE and suit(c) != trumpSuit:
        void[p] |= trumpSuit                         // must-trump rule: a non-trump discard proves no trump
```

The must-trump inference is a big deal: one off-suit discard tells you a player has neither the
lead suit nor any trump. That instantly turns many "uncertain" cards in your hand into sure
winners or sure losers for the rest of the round.

### 1.4 Soft inferences from how opponents play ("rank-gap constraints")

Any sane opponent (human, LowRisk, Ducking) plays in one of two modes at a given moment:
"wants this trick" or "doesn't". The card they choose then reveals a rank interval they do not
hold. Record these as soft constraints the Sampler penalizes (§3), never as hard facts.

Model of opponent `p` at observation time: `need = bid[p] − won[p]`, `rem` = tricks remaining
including the current one.
- `need <= 0` → assume DUCK (this covers bid-0 players and players who are already over).
- `need >= rem` → assume TAKE.
- otherwise → BALANCE: unpredictable; use low confidence (or skip).

When `p` follows suit (`suit(c) == L`), with `B` the current best card:

| Situation | Inference (excluded set for `p`) | conf |
|---|---|---|
| DUCK, c does not beat B, B is in suit L | no L-card with rank in (rank(c), rank(B)) — they dump the *highest* loser | 0.80 |
| DUCK, c does not beat B, B is a trump | no L-card above rank(c) | 0.80 |
| DUCK, c beats B (forced win) | no L-card below rank(B) (they had no loser); which winner they gave up varies from player to player, so nothing about the cards above c | 0.85 |
| TAKE, c does not beat B, B in suit L | no L-card above rank(B) (they would have won if they could) | 0.90 |
| TAKE, c beats B | no L-card with rank in (rank(B), rank(c)) — they win as cheaply as possible | 0.70 |
| BALANCE, either | same intervals as above depending on win/lose | 0.35 |

When `p` ruffs (`suit(c) == trumpSuit != L`) and another trump `T` is already the best card:
DUCK and c < T (undertrump): no trump in (rank(c), rank(T)); TAKE and c > T: no trump in
(rank(T), rank(c)). Same confidences.

Store each as `(p, excludedMask, conf)`. The confidences are the same for every opponent: a name
doesn't say how a player plays, so LowRisk and Ducking are read like anybody else.

### 1.5 End-of-round reconstruction and calibration (cross-round opponent model)

When a round ends, every card has been seen, so each opponent's *starting* hand is
`playedBy[o]` exactly. Use it to calibrate their bidding:

```
E_o = evalHand(playedBy[o], o, initialContext)     // §2, evaluated as at bid time
r_o = bid[o] − E_o
update running mean bias[o] and std sigma[o] with a prior (bias 0, sigma 1.2, pseudo-count 3)
add r_o to sum[o][R] and count it in n[o][R]                  // R: this round's size

bias(o, R) = (4·bias[o] + sum[o][R]) / (4 + n[o][R])           // read in a round of R cards
```

`bias(o, R)` ("this human under-bids by 0.6") and `sigma[o]` ("this one is erratic") sharpen the
bid-plausibility weights next round (§3) and the bids guessed for the opponents still to bid (§6.1).
Keep them across the whole game. A player's habit can differ with the round size: Ducking bids 0
whatever it holds, which is far below what a hand of eight is worth and close to what one card is.
So `bias(o, R)` is the average over the rounds of that size, pulled towards `bias[o]`: one bid at a
size says little, so the size's own average counts as much as `bias[o]` only once it rests on 4.

Learn only from bids that show how a player judges a hand. After a Forehead or Hidden round, learn
nothing: the bidders could not see their own card, so their bids are not a reading of it. Skip the
last bidder too when the bid forbidden to them (the one that would make the bids add up to `R`) is
next to the bid they made and nearer than it to `E_o + bias(o, R)`, what the hand and what is known of
them lead you to expect. They were probably pushed off it: a player pushed off a bid moves one away,
and LowRisk, for one, bids one less. Any other bid is learned from as usual.

### 1.6 Hooks you need to plumb

The play interface only shows the current trick, so cards played *after* your card in a trick
would never be seen. You need:

- `onRoundStart(n, r, trump, openerSeat, mySeatIdx, roundType)` — also tells the AI the deck
  composition, and whether the bidders see their own cards (§1.5).
- `onBid(seat, value)` for every player, and its own streak counters (hits/misses in a row,
  excluding 1-trick rounds).
- `onCardPlayed(seat, card)` or at minimum `onTrickComplete(leaderSeat, cards[])`.
- `onRoundEnd()` for §1.5, and current standings (for sabotage weighting, §5.3).

---

## 2. Evaluator: expected tricks of a hand

Used for: bid plausibility of sampled opponent hands, guessing not-yet-declared bids inside
bidding rollouts, and the BALANCE alignment rule. It is a prior; the rollouts do the precise
work, so only its rough calibration and ordering matter.

```
hyper0(k, n, h):        // P(h cards drawn without replacement from n contain none of k marked cards)
    if n − k < h: return 0
    p = 1
    for i in 0..h−1: p *= (n − k − i) / (n − i)
    return p

evalHand(H, p, ctx):    // ctx = {live, handSize[], void[], trumpSuit}; H = p's current hand
    U = live & ~H;  n = popcount(U)
    others = Σ_{q≠p} handSize[q]
    q = others / n                          // chance an unknown card sits in an opponent's hand, not the dead pile
    E = 0
    for c in H:
        hi   = popcount(U & ABOVE[c])       // higher cards of this suit unaccounted for
        pTop = (1 − q·CATCH)^hi             // CATCH ≈ 0.7: a higher card that IS out is actually used against c
        if trumpSuit == NONE or suit(c) == trumpSuit:
            pW = pTop
        else:
            nS = popcount(U & SUIT[suit(c)]);  nT = popcount(U & SUIT[trumpSuit])
            pRuff = 0
            if nT > 0:
                for each opponent o with handSize[o] > 0 and not void[o][trumpSuit]:
                    pVoid = void[o][suit(c)] ? 1 : hyper0(nS, n, handSize[o])
                    pHasT = 1 − hyper0(nT, n, handSize[o])
                    pRuff = 1 − (1 − pRuff)·(1 − pVoid·pHasT)
            pW = pTop · (1 − pRuff)
        E += pW
    if trumpSuit != NONE:
        myT  = popcount(H & SUIT[trumpSuit]);  oppT = q · popcount(U & SUIT[trumpSuit])
        short = number of non-trump suits with popcount(H & SUIT[s]) <= 1 and popcount(U & SUIT[s]) > 0
        E += RUFF_W · min(myT, short)        // ruffing tricks,      RUFF_W ≈ 0.4
        E += LONG_W · max(0, myT − oppT − 1) // long-trump tricks,   LONG_W ≈ 0.5
    return clamp(E, 0, popcount(H))
```

Why this beats a static count: `pRuff` is computed from *this round's* hand sizes, so a bare ace
is worth ~1.0 tricks in an 8-trick (no-trump) round, ~0.8 in a 7-trick round, and only ~0.4 in a
2-trick round with 4 players (each opponent has a 57% chance of being void in your suit and a
43% chance of holding a trump). `q` handles the dead pile: in a 3-trick, 4-player round only 9
of the 28 unseen cards are actually in hands, so a higher card "still out" is usually not a
threat. LowRisk's ace-counting gets both of these wrong, and it overbids short rounds
systematically.

---

## 3. Sampler: plausible deals of the unseen cards

A "sample" assigns every unseen card either to an opponent's hand (respecting each hand size and
all known voids) or to the dead pile.

```
drawSamples(K):
    U = list of cards in (live & ~myHand)
    cap[o] = handSize[o] for each opponent o;  dead = |U| − Σ cap
    order U so the most constrained suits come first (suits that more players are void in),
    random order within a suit
    samples = []
    repeat K times:
        hand[o] = 0 ∀o;  cap' = cap;  deadLeft = dead;  q = 1
        for c in U (order above):
            elig = { o : cap'[o] > 0 and not void[o][suit(c)] }  ∪  { DEAD if deadLeft > 0 }
            if elig is empty: restart this sample (after 50 restarts: ignore voids for this sample and
                              log it — contradictory hard constraints mean a rules bug)
            pick o in elig with probability ∝ remaining capacity (cap'[o], or deadLeft)
            q *= that probability;  assign c to o
        w = 1
        for each opponent o:
            startHand = hand[o] | playedBy[o]                       // its full starting hand under this sample
            if bid[o] != UNBID: w *= bidLik(o, bid[o], evalHand(startHand, o, initialContext))
            for (p, excluded, conf) in constraints with p == o:
                if hand[o] & excluded: w *= (1 − conf)
        samples.push((hand[], w, q))                 // q = 0 if this sample ignored the voids
    normalize w;  ESS = (Σw)² / Σw²
    if ESS < ESS_MIN · K:      // e.g. ESS_MIN = 0.25: the weights are too peaked to be trustworthy
        relax (sigma ×2, every conf ×0.5) and redraw once; if still low, use uniform weights
    w *= min(q) / q for each sample with q > 0, and w = 0 for the others, unless none has q > 0
    normalize w
    return samples

bidLik(o, b, E):
    exp(−(b − E − bias(o, R))² / (2·sigma[o]²))       // sigma default 1.2; bias(o, R) in §1.5
```

`initialContext` is the round's starting state from `o`'s point of view (`live` = full deck minus
the turn-up, `handSize` = R for everyone), computed once per round.

Without voids, the capacity-proportional pick deals every possible deal with the same chance. With
them it doesn't: a card only some seats may hold goes where it can, whatever that leaves for the
cards after it, so some deals come up more often than others. In one reviewed situation the deal in
which a card fails came up 12% of the time where it is one of three equally likely deals. Weighting
each sample by `1/q`, the inverse of the chance with which it was dealt, makes every deal that keeps
the voids count the same. A sample that had to ignore them can't be the real deal, so it counts
only when none kept them. The ESS is read before this correction: a looser redraw changes how the
bids and inferences weigh the deals, never how often each deal is dealt. Read after it, a very
uneven dealing would end in uniform weights and lose the bids, the inferences and the correction
alike.

Cost: O(|U|) per sample plus one `evalHand` per opponent → ~3–5 µs. Draw the samples once per
decision and reuse them for every candidate (see §5.2).

---

## 4. Base policy: the rule-based target hitter

Inputs: my hand `H`, the current trick (lead suit `L`, cards so far, best card `B` and its
holder), my target `T` (my bid, or a candidate bid during bidding rollouts), `won`, and public
info (`live`, `void[]`, `handSize[]`). It uses **only** public info plus its own hand, also when
running inside a simulation — no peeking at sampled hands. That keeps its "sure" judgments
honest and makes simulated opponents behave like real ones.

### 4.1 Legality, mode, intent

```
legalCards(H, L, trump):
    if L == NONE:                      return H
    if H & SUIT[L]:                    return H & SUIT[L]
    if trump != NONE and H & SUIT[trump]: return H & SUIT[trump]     // must-trump
    return H

need = T − won;  rem = tricks remaining including the current one
mode = need <= 0 ? DUCK : need >= rem ? TAKE : BALANCE
```

Note the two "busted" cases collapse into the same modes: if you are already over, every extra
trick costs one more point, so keep ducking; if you cannot reach your bid any more, every trick
you take recovers one point, so take everything. Sabotage (§5.3) is layered on top.

Intent for *this trick*: DUCK → WANT_LOSE, TAKE → WANT_WIN, BALANCE → `balanceDecide()` (§4.6).

### 4.2 The sure-win test

`safeFromLaterPlayers(c)` — c currently beats `B`; can anyone still to play beat it?

```
for each player q yet to play in this trick:
    if trump != NONE and suit(c) != trump:
        if (unseen & SUIT[trump]) != 0 and not void[q][trump]:        return false   // q might ruff
        if (unseen & ABOVE[c]) != 0 and not void[q][L]:                 return false   // q might overtake in suit
    else:                                                               // c is a trump (or no trump suit exists)
        if (unseen & ABOVE[c]) != 0 and not void[q][suit(c)]:          return false
return true
```

`unseen = live & ~myHand`. This is deliberately conservative: it only says "sure" when the
public information proves it. The rollouts supply the probabilistic version.

### 4.3 Following

```
W = { c in legal : beats(c, B, L, trump) }        // would be winning right now
Lo = legal \ W                                    // cannot win this trick no matter what
sureW = { c in W : safeFromLaterPlayers(c) }

WANT_LOSE:
    if Lo not empty: return shed(Lo)              // dump the loser that is most dangerous to keep (§4.5)
    return highest(W)                             // forced to win: get rid of the biggest card

WANT_WIN:
    if sureW not empty: return lowest(sureW)      // cheapest certain win
    if W not empty:
        if amLastToPlay or not winnersScarce: return lowest(W)
        return highest(W)                         // maximise P(win now) when I cannot afford to lose winnable tricks
    return keep(Lo)                               // cannot win: throw the least valuable card (§4.5)

winnersScarce := evalHand(H) <= need + 0.5
```

### 4.4 Leading

For every card, estimate `pLed(c)` = P(c wins if led), from public info:

```
hi = popcount(unseen & ABOVE[c]);  pTop = (hi == 0) ? 1 : (1 − q·CATCH)^hi
pRuff as in evalHand, except an opponent known void in suit(c) and not known void in trump
      counts with pVoid = 1
pLed(c) = pTop · (1 − pRuff)                     (for trumps and in no-trump rounds: pLed = pTop)
certain(c) = hi == 0 and (trump == NONE or suit(c) == trump or popcount(unseen & SUIT[trump]) == 0
                          or every opponent is known void in trump)

WANT_LOSE:
    choose argmin pLed(c); tie-breaks in order:
      non-trump over trump;
      the suit with the most live cards outside my hand (opponents must follow, someone must beat me);
      if I hold trumps: prefer my longest suit (do not create voids — voids force me to ruff);
      else: prefer my shortest suit (voids give me free discards later);
      lowest rank

WANT_WIN:
    C = { c : certain(c) }
    if C not empty:
        if trump != NONE and (C & SUIT[trump]) != 0 and popcount(unseen & SUIT[trump]) > 0 and need >= 2:
            return highest(C & SUIT[trump])        // draw trumps while I control them, so side winners survive
        return the c in C whose suit has the most live cards outside (least ruff exposure); lowest rank there
    return argmax pLed(c); tie → higher rank
```

When leading, the code counts every player's hand in `q` and in `pRuff`, the leader's own included,
and not the opponents' alone: the formula overrates low cards, and the extra hand offsets most of
that. With 2 players a led card wins 48% of the time; the estimate says 42% with the own hand and
59% without it, and the Reckoner plays worse with the opponents alone.

Leading your *lowest* card of a suit in DUCK mode is not arbitrary: nobody can duck under it, so it
wins only if every opponent is void in the suit and out of trumps — which the Tracker can see
coming (`popcount(unseen & SUIT[s]) == 0`) and the tie-breaks avoid.

### 4.5 Discards and "which loser to throw"

```
danger(c) = 1 − popcount(unseen & ABOVE[c]) / (popcount(unseen & SUIT[suit(c)]) + 1)
            // ~ probability this card wins a trick if I am ever forced to play it

shed(Lo):   // WANT_LOSE
    if following suit, or under-trumping: return highest(Lo)
    if discarding (void in L and no trump held, or no trump suit):
        if I hold trumps (DUCK mode with trumps is dangerous): discard highest card of my longest non-trump suit
        else: discard argmax danger(c); tie → shorter suit (create a void for free discards)

keep(Lo):   // WANT_WIN but this trick is lost
    if following suit: return lowest(Lo)
    if discarding: lowest danger among non-trumps; never discard a trump while a non-trump exists;
                   if I hold trumps, prefer shortening a suit (enables ruffs)
```

### 4.6 BALANCE: the alignment rule (the real "hit it exactly" decision)

When you need some but not all of the remaining tricks, the question is *which* tricks to take.
Rule: take or lose this trick so that what you still need afterwards is as close as possible to
what your remaining cards will naturally produce.

```
balanceDecide():
    cW = the card §4.3/§4.4 would play under WANT_WIN;  cL = under WANT_LOSE
    if following and W empty:          // this trick is lost whatever is played
        play fitToNeed(Lo) = argmin over c in Lo of |need − evalHand(H \ c)|,
             equal gaps to the lower danger(c)
    if following and Lo empty → WANT_WIN
    pW = following ? (cW in sureW ? 1.0 : pHoldsUp(cW)) : pLed(cW)
         // pHoldsUp: the pLed formula of §4.4 restricted to the players still to play in this trick
    pL = following ? 1.0 : 1 − pLed(cL)
    E_W = evalHand(H \ cW);  E_L = evalHand(H \ cL)          // expected tricks from the rest of the hand
    scoreW = pW·(−|(need − 1) − E_W|) + (1 − pW)·(−|need − E_W|)
    scoreL = pL·(−|need − E_L|)       + (1 − pL)·(−|(need − 1) − E_L|)
    if cW is a non-trump card with hi == 0 and popcount(unseen & SUIT[suit(cW)]) <= number of opponents:
        scoreW += WASTE_BONUS          // a top card in a suit that is running out: use it or lose it to a ruff (≈ 0.4)
    return scoreW >= scoreL ? WANT_WIN : WANT_LOSE
```

When no card can win the trick, the duck rule's "shed the most dangerous card" is wrong for a
player who still needs tricks: it throws the ace it needs later. Keeping the rest of the hand as
close as possible to `need` keeps that ace, and still throws a winner when the hand holds more than
it needs. There, and for `E_W` and `E_L`, the card played leaves `live` before the rest of the hand
is rated: counted as unseen, it would sit in an opponent's hand and make the lower cards of its
suit look weaker.

This is a genuine 1-ply lookahead with a state evaluation, which LowRisk lacks entirely: it will
duck with an ace in hand when it needs only one more trick and the ace is still safe, and it will
cash that ace early when the suit is about to be ruffable.

---

## 5. Card-play decision (Monte-Carlo layer)

### 5.1 Candidate reduction

```
choosePlay():
    legal = legalCards(myHand, L, trump);  if |legal| == 1: return it
    sep  = unseen ∪ {card now winning the trick, if any}                    // can stand between two of my cards
    cand = one representative per equivalence class:
           c1 ~ c2  iff same suit and (sep & BETWEEN(c1, c2)) == 0          // nothing live or winning between them
    if |cand| == 1: return it
    base = representative in cand of the class containing basePolicy(me)'s card
    if K_play == 0 or |myHand| ≠ tricks left: return base                   // no simulation
    S = drawSamples(K_play);  if S is empty: return base
    for c in cand: est[c] = Σ_s w_s · rollout(s, c) / Σ_s w_s               // SAME samples for every c
    labels = labelChoices(est, MARGIN)                                      // §5.5
    return cand[pickChoice(est, labels, percentages, MARGIN, base)]
```

Equivalence classes matter: on the first trick of an 8-card hand you often have 8 legal cards
but only 3–4 distinct decisions. The card that is winning the trick separates two of my cards too,
although it is on the table and no longer unseen: if ♥10 is winning, then ♥9 and ♥J are two
different decisions, because one loses the trick and the other wins it. The class of the base
policy's card is found with the same `sep`.

When simulating, every class is a candidate, the ones that win the trick and the ones that lose it
alike. A level can settle for a worse choice on purpose (§5.5), and the labels then say which of
the choices are bad; dropping a candidate beforehand would hide one of them.

### 5.2 Rollouts

```
rollout(sample s, my card c, or none):
    state = copy of: my hand, hands from s, current trick so far, won[], live, void[]
    if c is given: play c for me, and record the voids it proves (§1.3), as for every card
    finish the trick: each remaining player q plays basePolicy(q, hand_q, target = bid[q])
                      using public info of `state` plus hand_q only;
                      my own cards, once ≤ ownLookAheadTricks tricks are left: lookAhead (below)
    resolve winner; winner leads; repeat until the round ends
    return (own points, utility, myTricks)                // §5.3
```

When choosing a card, c is the candidate. When bidding there is no c: nothing has been played, so
every seat plays in turn from the first card of the round, the opener first and I at my place with
the bid I am trying as my target, and the first card played sets the suit led.

Use the same K samples for every candidate (common random numbers): the difference between two
candidates is then a paired comparison, which cuts the variance by an order of magnitude compared
to sampling separately per candidate. Seed the RNG per decision so any move can be replayed
exactly when you debug.

Inside rollouts the simulated players use `bid[q]` as targets. A simulated opponent who has already
missed will duck or grab per §4.1, exactly like a real one.

The base policy can't plan: even with every card known, it may cash its winners in the wrong order
and leave itself without an entry. So in a rollout for a card, once at most `ownLookAheadTricks`
(6) tricks are left, my own cards come from a short look-ahead instead:

```
lookAhead(state):
    cand = one card per equivalence class of my legal cards (§5.1), the other seats' cards
           of `state` and the card winning the trick as separators
    deals = ownLookAheadDeals deals of the cards I can't see, undealt ones included, to the
            other seats, each keeping its number of cards and the suits it is known to lack
    for c in cand: pts[c] = Σ over deals of points(c) (§5.3), every seat playing on by basePolicy
    return basePolicy's card if its class has the most pts, else the first card with the most
```

`ownLookAheadDeals` is 4. None of them is the rollout's own deal: playing my later cards on it
would plan them with hands I won't see at the table (strategy fusion, §0). They leave out the bids
and the rank-gap hints, which cost too much for so few deals, and they are seeded from the
position, so a rollout still depends on its deal alone. Each rollout costs more this way, so
Gamma and Delta simulate a card over half the deals they would without it, 100 and 200 (§9): with
a quarter, Gamma lost points at the larger tables. Alpha and Beta keep 60: with 15, a card certain
to miss the bid could come out ahead when no card made it in any deal. A bid uses it only in a
second pass over its two most promising values, and any other it can then play (§6.1): over all
of a bid's rollouts it would cost the most time.

### 5.3 Own points, streak, sabotage

```
points(t, tricks[]):                                   // what the Reckoner earns
    own = (t == myBid) ? 5 + myBid : −|myBid − t|
    if R > 1:                                            // streak rule ignores 1-trick rounds
        own += (t == myBid) ? streakBonusIfHit : −streakPenaltyIfMiss
        // both supplied by the engine's streak logic for THIS round (10 when this round would
        // complete a run of 5, otherwise 0 — or whatever your exact rule pays)
    return own

value(t, tricks[]):                                    // own points less the opponents' share
    sab = 0
    for each opponent o: sab += lambda[o] · ((tricks[o] == bid[o]) ? 5 + bid[o] : −|bid[o] − tricks[o]|)
    return points − sab
```

Labels and bids use `points` alone. For a card, `value` only decides between cards whose points are
equal within MARGIN (§5.4), so spoiling an opponent never costs the Reckoner a point of its own.

`lambda[o]` = 0.25 by default; 0.5 for the score leader, the one player strictly ahead of all
others. Before the first round is scored, and while the top score is shared, nobody leads. Because a
hit is worth 5+ points to you and the sabotage term is scaled down, the AI never sacrifices its own
bid to hurt someone — but whenever its own outcome is locked in (all remaining cards are sure
losers, or sure winners) or already busted, the sabotage term is all that is left and the rollouts
start actively wrecking other people's bids. Three things it discovers on its own:

- **Forced ruff**: an opponent in DUCK mode who is known void in a suit and likely holding a
  trump *must* trump when that suit is led. Leading it busts them. This is the single nastiest
  weapon the must-trump rule hands you, and the Tracker knows exactly when it applies.
- **Feeding**: giving extra tricks to a player who is already over costs them a point each.
- **Denying**: overtaking a TAKE-mode player cheaply when your own bid is safe.

Because bids never sum to the trick count, at least one player must fail every round; this term
is how you make sure it is not you.

### 5.4 Regularization

`MARGIN` (0.1 to 0.3 points by level, §9) is the size of a difference in own points that rollout
noise can make. Among the cards with the label that is played, the ones within MARGIN of the most
points count as equal, and the one with the highest `value` wins. The base policy's card is kept unless
that winner is ahead of it by MARGIN or more in `value`. So noise cannot flip a decision away from
the base policy's choice when the candidates are near-equal. A bid has no base policy's choice and
a margin of 0, and the opponents' points do not count for it at all.

### 5.5 Labels and percentages

Each choice (a bid, or a card) gets one label, from three numbers the simulated deals give it:
its average own points, the share of the deals (by weight) in which the bid is made, and whether
the bid is made in every deal that has weight.

| Label | Meaning |
|---|---|
| **always right** | The bid is made in every deal with weight above 0, and there is such a deal. |
| **wrong** | Made in under 2% of the deals, while another choice is made in at least 10%. |
| **best** | The most own points of the choices that are not wrong, or within MARGIN of them. |
| **probably bad** | Makes the bid under 60% as often as the best choice, or is behind it by more than 40% of the scale. |
| **arguable** | Behind the best choice by more than 15% of the scale, and by at most 40%. |
| **reasonably good** | Behind the best choice by at most 15% of the scale. |

The scale is what missing the bid by one trick costs: 6 + the bid (for a bid, the bid of the best
choice), plus the streak bonus, 10, when a streak is at stake, that is when the round counts for
streaks and one more exact bid or one more miss would complete a run.

`reckoner_check` uses the same limits except one: it calls a choice probably bad under 40%, not 60%.
The difference is deliberate. A level labels its choices from a few hundred deals at most, the
measuring tool from far more, and with 40% some of the choices a level takes for arguable are
really bad.

When no card makes the bid in any deal, the points only say how far the bid is missed, so a card
that can't make it at all may come out ahead of one that leaves a way. Each card is then checked
before the labels: in some deal, is there any way of playing on, every seat free to play any
legal card, that gives the Reckoner exactly its bid? A search over the rest of the round answers
it, counting as one card two cards of a suit with no other card left between them. It searches a
deal through at most 2,000 positions, and a card's deals through at most 200,000. A card with no
way in any deal is dropped, as long as a way has been found for another card; a card whose search
gave up stays in. Nothing is searched when the bid is already missed or out of reach, and bids
are not checked this way.

A level then plays the best choice of one label:

```
pickChoice(labels, percentages):
    if some choice is always right: play the best of those
    if only "best" has a share: label = best                         // no random number is drawn
    else: draw label = arguable / reasonably good / best by the three percentages
    while no choice has label, label = the next better one (up to best)
    play the best choice with that label                             // §5.4 decides between near equals
```

The three percentages (`arguablePercent`, `reasonablyGoodPercent`, `bestPercent`) are weights of
their sum, so a set that does not add up to 100 still works, and a set of zeros plays the best.
Delta plays the best choice every time. Alpha, Beta and Gamma settle for an arguable or a
reasonably good choice as often as theirs say, but never for a probably bad or a wrong one, and
never for anything else when a choice is always right. A weaker level then plays like a weaker
player, not a careless one.

The presets' percentages weigh the target shares of `docs/reckoner-measurements` against mistakes. A
choice a level's own deals call arguable or reasonably good is often one the measuring tool calls
probably bad, so a level that settles more often comes nearer those shares but makes more mistakes.
Alpha settles for an arguable choice about half the time, which keeps it within its limit of
mistakes, and the other levels never do. Gamma settles for a reasonably good one 40% of the time,
which costs it a few more mistakes in the reviewed situations than playing its best every time
would.

### 5.6 Worked example (why a human finds this unpleasant)

4 players (32-card deck, 7–A), 5-trick round, trump ♠. Bids: P1 = 2, P2 = 0, P3 = 1,
Reckoner = 1. In trick 2 someone ruffed with ♠J, and P2, unable to follow ♥, played ♠7 under it.
Tracker: P2 is void in ♥ and has shown a trump; the rank-gap rule (P2 in DUCK mode undertrumped
with its highest losing trump) adds "P2 holds no ♠8–♠10". P2 bid 0, so the bid-plausibility
weight favours samples where P2 has no *other* trump, but a decent share of samples still give
P2 a ♠Q/K/A. After trick 3 Reckoner has its one trick (DUCK mode) and leads holding ♥7 and ♣J.
♥7 is a near-certain loser (nobody can duck under the lowest heart; it wins only if everyone is
void in ♥ and out of trumps, which the Tracker checks against the live-card masks), and in every sample where P2 still
holds a trump, P2 is *forced* to ruff and wins the trick unless someone overtrumps — busting a
bid-0 player. ♣J is the human-looking "safe" lead, but it can win a trick outright if clubs are
nearly exhausted, which would break the Reckoner's own bid, so ♥7 is ahead on own points. Where the
two come within MARGIN of each other, `value` decides, and breaking P2's bid picks ♥7 again. LowRisk
would simply lead its weakest card by rank and never notice either effect.

---

## 6. Bidding

The bid is chosen by asking, for every legal value b, "if I commit to b and then play toward it,
how often do I make it, and what does that score?" — over sampled deals, with the opponents
playing toward their own bids (declared ones, or guessed ones for players who bid after me). Each
b then gets a label (§5.5), and the level plays one of the best.

### 6.1 General rounds (R ≥ 2)

```
chooseBid(R, hand, trumpCard, bidsSoFar, forbidden):
    initialize Tracker for the round (nothing played; live = deck minus turn-up)
    if K_bid == 0, or the Tracker's round isn't this one:                   // no simulation
        return round(evalHand(hand)) clamped to 0..R, stepped to a legal value
    S = drawSamples(K_bid)                       // weights use only the bids already declared
    if S is empty: the same as without a simulation
    for s in S:
        for each opponent o with bid[o] == UNBID, in seat order:
            tgt[o] = clamp(round(evalHand(startHand_o) + bias(o, R)), 0, R)
            if o is the last bidder and the bids would sum to R: move tgt[o] one step (up if the
                fractional part of the estimate was >= 0.5, else down; clamp to [0, R]).
                This depends on my own candidate b, so evaluate the last bidder's target per b.
        for b in 0..R:
            t_s[b] = tricks I take in rollout(s, none) from trick 1, opener leading, me playing the
                     base policy with target b, opponents with targets tgt[]
    for b in 0..R with b != forbidden:
        points[b] = Σ_s w_s · ( score(t_s[b], b) + streakTerm(t_s[b] == b) ) / Σ_s w_s
                    where score(t, b) = (t == b) ? 5 + b : −|b − t|
        made[b]   = Σ_s w_s · [t_s[b] == b] / Σ_s w_s        // the share of samples where I make my bid
        always[b] = every sample with w_s > 0 has t_s[b] == b
    if bidLookAheadBids > 0:                                  // Gamma and Delta: 2 bids, 200 deals
        replay(b): points[b], made[b] = the same over the first bidLookAheadDeals samples, my own
                       cards from lookAhead (§5.2) once ≤ ownLookAheadTricks tricks are left
                   always[b] = always[b] and the same over those samples
        replay the bidLookAheadBids values of b with the most points
        while a b the level can play (§5.5) has not been replayed: replay(b)
    labels = labelChoices(points, made, always, margin = 0)  // §5.5
    return the b that pickChoice() plays
```

The opponents' points do not count for a bid. A bid is judged by what it gives the Reckoner, and
by how often it is made: a bid that is made in under 2% of the deals while another is made in at
least 10% is wrong, whatever its points, and one made under 60% as often as the best bid is
probably bad. Nothing is multiplied by the chance of making the bid.

What this captures that LowRisk cannot:

- **Table pressure.** If the players before me bid high (sum near or above R), the simulated
  opponents fight for tricks, my rollouts take fewer, and the points peak lower — the classic
  "everyone wants tricks, so bid low and let them collide". If they bid low, tricks get forced onto
  someone and the points peak higher. No hand-crafted adjustment needed; it falls out of the
  rollouts.
- **Trump length and control.** A long trump suit draws trumps in the rollout and then cashes
  side winners; a short one gets over-ruffed. The base policy plays both correctly, so the hit
  curve reflects it.
- **Steerability, not just strength.** A hand of aces and deuces hits many targets; a hand of
  all middle cards hits none reliably. `made[b]` measures P(hit b) *given that I steer toward b*,
  which is what the scoring rule pays for.
- **Voids from round shape.** In short rounds the sampler deals opponents 2–3 cards each, so
  voids and ruffs dominate the rollouts and aces are discounted automatically.

With the base policy for me, the rollouts play the hand worse than the Reckoner will, and worst the
bids that need careful play: cashing winners while I hold the lead, or giving up the right card.
With A♠ K♠ J♠ 10♠, K♥ J♥ and two small cards against only the Q♠ and the 9♠ (3 players, no trump),
the base policy ducks with spades it can never get the lead back to cash, so 4 came out no likelier
than 6, where careful play (the referee of the random situations) makes 4 in 86% of the deals and 6
in 32%. So the bids with the most points are simulated again with the look-ahead of §5.2. The
look-ahead can also lower a bid's points, and a bid it never played can then come out ahead; a level
that settles can also play a bid behind the best. So every bid the level can play (§5.5) is
simulated again too, until none is left that the look-ahead has not played. It makes a rollout about
twelve times dearer, which is why it starts with only two bids, on 200 of the deals: in measured
games that kept the gain of playing every bid with it, for about a seventh of the time that added.
Alpha and Beta don't use it: neither gained beyond the margin in measured games.

A bid is met when the tricks I take equal the bid, not when the points are above 0.

### 6.2 One-trick rounds

Play is forced, so the only question is P(my card wins), which is p. Each sampled deal is played
out directly, one card each, with K = 200 deals whatever `K_bid` is, unless `K_bid` is 0. The two
bids score

```
points(bid 1) = 7p − 1,   points(bid 0) = 5 − 6p     →   bid 1 earns more iff p > 6/13 ≈ 0.46
```

and are labelled as in §5.5, with a margin of 0. Bid 1 is made in the share p of the deals and bid 0
in the share 1 − p, and a card that wins in every deal makes bid 1 always right (one that wins in
none, bid 0). The `forbidden` bid is removed first: the last bidder in a 1-trick round is always
fully forced, and the streak rule ignores these rounds, so nothing more is needed. With `K_bid` = 0
the bid is 1 iff `evalHand` is above the same 6/13.

### 6.3 The last-bidder restriction

LowRisk steps down by one when its ideal is barred. Reckoner simply removes the barred value from
the candidate set and labels the rest, which picks up or down depending on whether the hand is
easier to *push* (extra trumps, long suit, ruff potential) or to *shed* (few unavoidable
winners). Frequently the barred value is not even the best one, in which case nothing changes.
Without a simulation the estimate `round(evalHand)` steps down by one, or up from 0.

### 6.4 Standings-aware risk (optional)

Late in a game, if far behind, multiply the hit bonus for higher bids by (1 + RISK), which favours
higher-variance, higher-payoff bids; if far ahead, set RISK < 0. Default RISK = 0.

---

## 7. Opponent modeling — what is inferred from what

| Evidence | Effect | Hard/soft |
|---|---|---|
| Fails to follow suit | void in that suit | hard |
| Discards a non-trump when unable to follow | void in trump too (must-trump rule) | hard |
| Declared bid vs. Evaluator's estimate of a sampled hand | sample weight (Gaussian, per-opponent bias for the round size and σ, learned from reconstructed hands, §1.5) | soft |
| Which loser/winner was played, given the player's mode | rank-gap constraints (§1.4) | soft, conf 0.35–0.90 |
| Bids and tricks of everyone | targets for simulated opponents, so rollouts predict who fights and who ducks | model |
| Score standings | sabotage weights λ (default / leader) | policy |

Note that the more predictable an opponent is, the more the Sampler learns. A steady bidder gets a
smaller `sigma` round by round, so its bids weigh more. The void inferences are large against
anybody: alone they typically fix a third of the unseen cards' locations by mid-round.

---

## 8. Why each piece beats LowRisk specifically

| LowRisk weakness | Reckoner mechanism |
|---|---|
| Static ace/trump count, wrong in short rounds and no-trump rounds | Evaluator's `pRuff`/`q` (§2) and, above all, bidding by rollouts (§6): bids are calibrated to *this* round's hand sizes, trump situation and the sampler's dead pile |
| Ignores opponents' bids | Bids shape sample weights (§3) and set simulated opponents' targets (§6.1) → table pressure is priced in; LowRisk overbids into crowded rounds and busts |
| Step-down-by-one when barred | Best legal alternative by simulated hit rate (§6.3) |
| No memory of played cards | Bitmask Tracker (§1): sure winners/losers become exact; suit exhaustion and trump counts are known; the turn-up card is treated as dead |
| "Win until met, then duck" | Modes + BALANCE alignment rule (§4.6) decide *which* tricks to take; rollouts (§5) do so with lookahead; it will hold an ace and duck, or cash early before a ruff |
| Dumb lead heuristic | Leads chosen by `pLed` from live cards and known voids, with trump-drawing and ruff-exposure logic (§4.4); MC picks among them by outcome |
| No opponent modeling | Voids, must-trump voids, rank-gap constraints, bias calibration (§7) |
| Never tries to make others fail | Sabotage term (§5.3): forced ruffs, feeding, denying — and someone *must* fail every round |
| Fully predictable | Most of its plays fit the rank-gap rules (§1.4), and the Reckoner learns round by round how its bids relate to its hand (§1.5) |

Expected outcome of a 4-seat table with one Reckoner and three LowRisk: Reckoner's hit rate should
be substantially higher and its average round score well above theirs; the gap should widen in
7- and 8-trick rounds where memory and inference matter most, and in 2–3-trick rounds where
LowRisk's ace-counting overbids. If the gap is small in the long rounds, the Sampler or the rank-gap
constraints are not wired correctly.

---

## 9. Knobs and presets

| Knob | Meaning | Alpha | Beta | Gamma | Delta |
|---|---|---|---|---|---|
| `K_play` | samples per play decision (0 = base policy only) | 60 | 60 | 100 | 200 |
| `K_bid` | samples per bid (0 = bid `round(evalHand)` with the ±1 restriction fix) | 100 | 100 | 250 | 500 |
| rank-gap `conf` scale | multiplier on §1.4 confidences | 0 | 0.5 | 1.0 | 1.0 |
| `lambda` | sabotage weight (default / leader) | 0 | 0.15 / 0.15 | 0.25 / 0.5 | 0.4 / 0.6 |
| `margin` | how close to the best a card must be to count as equal (§5.4) | 0.3 | 0.3 | 0.15 | 0.1 |
| `ownLookAheadTricks` | in a card's rollouts, and in a bid's second pass, my own cards come from the look-ahead once at most this many tricks are left (0 = base policy only, §5.2) | 6 | 6 | 6 | 6 |
| `ownLookAheadDeals` | deals each look-ahead plays its cards on | 4 | 4 | 4 | 4 |
| `bidLookAheadBids` | bids with the most points that a second pass simulates again with the look-ahead, followed by any bid the level can then play (0 = none, §6.1) | 0 | 0 | 2 | 2 |
| `bidLookAheadDeals` | deals of that second pass, the first of the bid's samples | 200 | 200 | 200 | 200 |
| `arguablePercent` | weight of playing an arguable choice (§5.5) | 45 | 0 | 0 | 0 |
| `reasonablyGoodPercent` | weight of playing a reasonably good choice | 55 | 100 | 40 | 0 |
| `bestPercent` | weight of playing the best choice | 0 | 0 | 60 | 100 |

The three percentages are weights of their sum, so 5 and 95 mean the same as 50 and 950. A set
that is all 0 plays the best choice.

Evaluator / base-policy constants, same at every level: `CATCH` 0.7, `RUFF_W` 0.4, `LONG_W` 0.5,
`WASTE_BONUS` 0.4, `ESS_MIN` 0.25, and the weight 4 of a player's bias over every round size in
`bias(o, R)` (§1.5). Tune them by tournament, not by hand.

The presets differ in how much they simulate and in how often they settle for less. Alpha simulates
few deals, ignores the rank-gap hints and the opponents' points, and settles for an arguable choice
about half the time and a reasonably good one otherwise. Beta simulates as many deals but takes the
opponents' play into account and settles for a reasonably good choice. Gamma is the target "skilled
human" setting and plays the best choice 60% of the time and a reasonably good one otherwise. Delta
samples more deals, weighs the opponents' points more and always plays the best choice. In measured
games Alpha is the weakest, Beta comes next, and Gamma and Delta are about equally strong, which is
why the presets carry neutral names rather than difficulty labels.

Tuning method: round-robin tournaments of ≥ 5,000 rounds per configuration, fixed RNG seeds,
coordinate-descent on one knob at a time, metric = mean points per round at a mixed table
(1 Reckoner + 3 LowRisk, then 2 + 2, then Reckoner vs Reckoner for self-consistency).

`reckoner_check` measures the four presets on a fixed list of reviewed situations, on random
situations and in full games, and compares one measurement with another; see "Measuring the
Reckoner" in the README.

---

## 10. Computational cost and engineering notes

Single-threaded, modern x86, C++ with bitmasks (all estimates; measure):

| Operation | Cost |
|---|---|
| Tracker update | < 0.1 µs |
| `evalHand` (≤ 8 cards, ≤ 5 opponents, hypergeometric via 8-step products or a lookup table) | 0.1–0.3 µs |
| Base-policy decision (incl. up to one `evalHand` call per card in BALANCE) | 0.3–2.5 µs |
| Sample (constrained deal + weights) | 3–5 µs |
| Rollout (≤ 8 tricks × ≤ 6 players, hands shrinking), base policy for every seat | 10–40 µs |
| Rollout for a card, with the look-ahead (§5.2) in its last six tricks | about 12 times a rollout without it |
| **Play decision**, worst case (trick 1 of an 8-card round, 6 players, 8 distinct candidates, K = 200 → 1,600 rollouts) | 180 ms on average, 245 ms at most (measured: Delta, 20 deals, no trump); 14 ms without the look-ahead |
| **Play decision**, typical (the 213 card situations of `reckoner_check`'s two lists) | 6 ms on average for Gamma, 12 ms for Delta (measured) |
| **Bid**, 8 cards, first to bid: every value over K deals, then the second pass (§6.1) | Delta 110 ms on average and 163 ms at most with 6 players, 61 and 77 ms with 3; Gamma 81 and 137 ms with 6 players (measured, 20 hands); without the second pass, 56 ms for Delta and 29 for Gamma with 6 players |

Samples are independent, so `K` splits across cores trivially (std::thread / OpenMP); with 4
cores every decision lands under ~65 ms. If you want a hard real-time budget, make `K` adaptive:
run in batches of 50 samples until either the leader's margin over the runner-up exceeds
2·(standard error) or the time budget is spent.

Implementation notes:

- Precompute `hyper0` as a table `[n ≤ 48][k ≤ 16][h ≤ 8]` of floats; that removes the only
  division loops from the hot path.
- Keep one `RoundState` struct that is trivially copyable (a few masks and small arrays) so a
  rollout is `copy; loop; return`. The look-ahead (§5.2) copies it for every card and deal it tries.
- Determinism: seed the RNG from (game seed, round, trick, seat) so a decision can be replayed
  when you debug a bad play.
- Sanity assertions that catch rules bugs early: the sampler never needs the void-relaxation
  fallback; the sum of sampled hand sizes plus dead equals `|unseen|`; every rollout ends with
  `Σ tricks == R`.
- Ablation harness: switch off the rank-gap constraints, the sabotage weight and the alignment
  rule one at a time and check each costs points. That tells you which parts are
  actually doing the work at your table sizes and is the fastest way to find a mis-wired
  inference.
- Strategy-fusion check: if the AI starts making "hero" plays that only work when it knows the
  deal, lower `K_play`'s reliance by raising `margin`, or make sure the base policy inside
  rollouts is really information-limited (no peeking at sampled hands). The look-ahead deals the
  cards it can't see afresh for the same reason.

---

## 11. Known limitations

Two gaps between this design and the shipped implementation, both open as issues rather than
fixed. Neither is reachable from ordinary play; both are about what happens when the tracker
stops describing the table actually being played.

### The replica is the authority, not the argument

The engine hands `getBestChoice()` a `PlayContext` describing the real position — the lead suit,
the trump, the hand — and the decision is then computed from the tracker instead.
`RolloutEngine::choosePlay()` receives no `PlayContext` at all: it reconstructs the lead suit from
`tracker.currentTrickCards`, the trump from `tracker.trumpSuit` and the deck profile from
`tracker.playerCount`. So every card it proposes is legal with respect to a *replica* of the
position, and any way the replica can drift from the real one — a callback that never arrived, a
seat resolved wrongly, a bug in §1 — is a decision about a table that does not exist.

Since 4.2.0 that is survivable rather than silent: `getBestChoice()` filters the answer through
`CardValidator` and returns a legal card regardless, and a hand the tracker's deck profile cannot
encode is caught rather than thrown. But the strategy still *reasons* about the wrong position and
is then overruled, so what it plays in that state is a fallback, not a good card.

Closing it properly means passing the position in rather than reconstructing it, which is blocked
on where `playerCount` should come from — it is in neither `PlayContext` nor `BetContext`, and
adding it there is a public-surface decision affecting every `IStrategy` implementer.
See [issue #17](https://github.com/conectionist/romanian_whist_engine/issues/17).

### The rollout does not check its own base policy's sentinel

`BasePolicy::chooseCard()` returns `INVALID_CARD_ID` for a seat with no legal card, and
`RolloutEngine::rollout()` uses the value without testing it — passing 255 to `cardBit()` (a
255-bit shift) and, through `cardSuit()`, indexing `suitMasks[31]`. Both are undefined behaviour
and UBSan reports them.

Most of the ways to get there are closed: a card or bid is only simulated when the Reckoner's hand
has as many cards as the Tracker has tricks left. What remains is a Tracker that agrees with its own
hand but is wrong about another seat's. The observer callbacks do not produce that on their own: the
`[reckoner]` suite plays full games at Alpha, Gamma and Delta with zero UBSan errors. It matters
because it is the layer *below* the guard above — `getBestChoice()` can contain a bad answer and can
contain an exception, but it cannot contain undefined behaviour.

The fix is not just a null check: what a rollout should *do* with a dead seat (abandon the sample,
pass, score the trick differently) biases the estimator differently in each case, and the only
play-strength check in the suite is the tournament assertion, which a subtle bias would not turn
red. See [issue #16](https://github.com/conectionist/romanian_whist_engine/issues/16).

### What the suite does about them today

`tests/ReckonerRobustnessTests.cpp` covers the drift cases at the Alpha preset: a hand that doesn't
fit the Tracker, a round start it missed, and a deck that can't encode the hand. In all of them the
simulation is skipped and the base policy or the legal-card fallback answers. No test exercises drift
*through* the rollout, about another seat's cards. That coverage comes with #16.
