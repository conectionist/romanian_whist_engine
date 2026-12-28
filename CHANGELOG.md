# Changelog

This project follows [Semantic Versioning](https://semver.org/). The version lives in
`CMakeLists.txt` and reaches consumers as `romanian_whist::VersionString`.

## 7.0.0

**The Reckoner's random moves and six of its `ReckonerKnobs` fields are gone, which breaks source
compatibility for code that sets or reads them.** Each level now labels the cards or bids it can
play from the deals it simulates, and plays the best choice or settles for a lesser one as often as
its three new percentages say. It never plays a wrong or probably bad choice on purpose. Alpha now
simulates deals too. `ReckonerTracker::scoreLeaderSeat` also has a new type, and
`OpponentModel::isDeterministic` is gone, which can break code that reads them. See Changed and
Removed, below, for what to write instead.

Gamma and Delta no longer bid far too high, and the Reckoner's simulations play closer to the truth:
the players it simulates keep the winners they still need, it plans its own later cards, Gamma and
Delta judge a bid by how they will play it, and it reads the other players' hands and bids more
truly. A Reckoner that missed the start of a round no longer hangs. In measured games the four
levels now rank from Alpha to Delta. Games with a Reckoner play out differently; the other
strategies play as before.

### Added

- **`common::voidsShownBy()`** in `<romanian_whist/strategies/common/CardMask.h>`: the void bits
  (bit s is `1 << s`, as in `voidMask`) that one card played into a trick proves. The Reckoner's
  simulation and `RoundMemory` both use it.
- **`ReckonerKnobs::arguablePercent`, `reasonablyGoodPercent` and `bestPercent`**: how often a
  level plays an arguable, a reasonably good or the best choice. They are weights of their sum, so
  5 and 95 mean the same as 50 and 950, and a set that is all 0 plays the best choice. The default
  is 0, 0 and 100.
- **`<romanian_whist/strategies/reckoner/ChoiceLabels.h>`**: the two steps the Reckoner uses for
  every card and every bid, so a client can test or reuse them. `labelChoices()` gives each choice
  one of six labels (`ChoiceLabel`: wrong, probably bad, arguable, reasonably good, best, always
  right) from its `ChoiceEstimate`, which holds the points it scores, how often it makes the bid and
  whether it makes it in every deal. `pickChoice()` plays one of them by the `LabelPercentages`.
  `DealTally` adds up the deals a choice was simulated in. `replayPlayable()` calls back for each
  choice that `pickChoice()` can play and that has not been simulated again yet, until there is
  none.
- **`ReckonerTracker::streakAtStake()`**: true when one more exact bid or one more miss would
  complete a run of five. The labels count the streak bonus in only then.
- **`BasePolicy::fitToNeed()`**: of the cards that can't win the trick, the one whose loss leaves
  the rest of the hand worth closest to the tricks still needed.
- **`ReckonerKnobs::ownLookAheadTricks` and `ownLookAheadDeals`**: in the rounds simulated for a
  card, the Reckoner's own cards come from a short look-ahead once at most `ownLookAheadTricks`
  tricks are left (6), each card played out on `ownLookAheadDeals` deals (4). With 0 tricks the
  base policy plays them all.
- **`ReckonerKnobs::bidLookAheadBids` and `bidLookAheadDeals`**: after a bid's simulation, the
  `bidLookAheadBids` bids with the most points (2), and any bid the level can then play, are
  simulated again on the first `bidLookAheadDeals` of its deals (200), the Reckoner's own cards
  from that look-ahead. `alpha()`
  and `beta()` set 0 bids, which leaves every bid to the base policy.
- **`ReckonerTracker::biasFor()`**: how far an opponent tends to bid from what its hand is worth,
  in a round of the current round's size. `OpponentModel` counts its bids per round size and sums
  how far each was from what the hand was worth (`sampleCountBySize`, `sumResidualsBySize`), up to
  `MaxRoundSize` cards.

### Fixed

- **Gamma and Delta no longer bid far too high in rounds of two cards or more.** They scored each
  bid as the points they expect for it times the chance of making it. Those points have the
  opponents' share taken off, so at a big table they are often below 0, and a small chance moved
  them toward 0 and made an unlikely bid look better. The chance itself was also counted from the
  sign of the score, so a bid that was made could count as missed. A bid now counts as made when
  the simulated tricks equal the bid. The setting behind the chance, `ReckonerKnobs::hitSharpening`,
  is removed (see Removed). This fix doesn't change one-card rounds or the rules for card play at
  any level; the cards played change only where a bid does. In measured games Gamma gains about 20
  points a game and Delta about 42, and both are now a little ahead of Beta
  (`docs/reckoner-measurements/`).
- **The Reckoner no longer loses a trick it needs while it holds the winning card.** When it
  follows, it keeps only one of two cards of a suit if no unplayed card lies between them, and
  plays the lower one. The card it has to beat is on the table, so it did not count as lying
  between them: with the 10 of hearts winning, the 9 and the jack of hearts looked the same, and it
  played the 9 even when it needed the trick. The card that is winning the trick now counts. All
  four levels play differently when they follow. The rules for bidding and leading are unchanged,
  but a game replayed from a seed can differ after the first trick this fix changes, because it can
  draw random numbers it did not draw before, which shifts every later draw. In measured games
  every level gains between 1.5 and 2 points a game (`docs/reckoner-measurements/`).
- **The Reckoner no longer counts the opener's first card as its own when it bids.** When another
  player opened the round, the simulation behind the bid played that player's first card for the
  Reckoner, and then let the opener play again. So the Reckoner was credited with a trick it could
  not win, and it bid too high, most of all with two or three players and, at every table, in
  rounds of 8 cards. With 2 players, 2 cards, the ace of hearts turned up and an opener who bid 1,
  a Reckoner holding the jacks of clubs and diamonds bid 2 every time; it now bids 0. In rounds of
  two cards or more where another player opens, the simulation now plays the round as it is played:
  the opener leads, and the Reckoner plays in its turn. When the Reckoner opens, its bids do not
  change. This fix doesn't change the rules for card play at any level; the cards played change
  only where a bid does. In measured games Beta, Gamma and Delta each gain about 10 points a game,
  and their wrong bids on the reviewed situations fall from about 21% to under 3%
  (`docs/reckoner-measurements/`).
- **The Reckoner's simulated players no longer think it may still hold a suit it has just shown it
  lacks.** When the Reckoner compares the cards it could play, it simulates the rest of the round
  for each one. If a card doesn't follow the suit led, everyone at the table knows from
  then on that the Reckoner has none of that suit, and no trump either if the card isn't a trump.
  The simulation recorded this for every card it played out, the Reckoner's later cards included,
  but not for the card the Reckoner was weighing, so the players after it chose their cards as if
  it might still hold that suit or a trump. That card is now recorded too. This fix doesn't change
  bids, whose simulations have no card to weigh. In measured games about 1 game in 25 to 30 plays
  differently, but the points and the choices on the reviewed situations don't change beyond the
  margins (`docs/reckoner-measurements/`).
- **A Reckoner that missed the start of a round no longer hangs.** It simulated from what it had
  tracked, even when that didn't fit the hand it was asked about. After a finished round the number
  of tricks left went below 0, and the simulation practically never ended. A card or a bid is now
  only simulated when the hand has as many cards as the tracked round has tricks left; otherwise the
  rule-based policy or the hand's estimate answers. Games in which the Reckoner sees every event
  don't change.
- **Gamma and Delta no longer take a player for the leader because of their seat.** They count the
  points of the player in the lead more than the others'. Before the first round was scored, they
  took seat 0 for the leader, and when players shared the top score, the one in the lowest seat. Now
  a player leads only when strictly ahead, and otherwise every opponent counts the same. It changes
  which of two nearly equal cards they play, and only now and then.
- **The Reckoner no longer judges players by their names.** It took any player whose name contains
  "LowRisk" or "Ducking" for that computer player, whoever it was. It then read every bid by
  LowRisk's rule, so a Ducking player's bid of 0 meant a hand without aces, and it didn't know that
  LowRisk bids one less when its bid is forbidden. Every player is now judged by their bids and
  cards alone. Games in which nobody has such a name don't change. The README used to advise servers
  not to let a person take such a name. That is no longer needed, so a client that refuses these
  names can stop.
- **A Reckoner or Cyborg used for a second game keeps nothing from the first.** If the same strategy
  object watched a second game, the Reckoner kept the first one's scores, leader, streaks and what
  it had learned about each seat, the Cyborg kept its count of fallbacks, and both kept the seat
  they had found by name, even if their player now sat elsewhere. Now all of that is cleared when a
  game starts, and both look their name up again. A seat given with `setSeat()` stays. Only the
  Reckoner's random numbers go on from where the first game left them, so with the same seed, a new
  Reckoner can play the second game differently. A strategy built for one game, as
  `makeReckonerSeat()` and `makeCyborgSeat()` do, plays as before.
- **The Reckoner no longer learns how a player bids from a Forehead or Hidden round.** The bidders
  can't see their own card there, yet it took each bid as the player's reading of the hand they
  held. Most bids in such a round are low, so it concluded that the players bid below their hands
  and expected lower bids from them in the rounds after. Now it learns nothing from those rounds.
  This matters only when one comes before rounds of two cards or more, as it does when every
  one-card round is played Forehead (`GameSetup::all1GamesAreForehead`). With four players and
  Cyborg opponents, what it had learned before the first round of two cards averaged −0.32 tricks
  there, against −0.16 with normal one-card rounds. Games whose only Forehead and Hidden rounds are
  the last two play as before.
- **The Reckoner no longer takes a bid the last bidder was pushed into for their own reading of the
  hand.** The last bidder may not make the bids add up to the number of tricks. A player who wanted
  exactly that bid has to bid another, and LowRisk, for one, then bids one less, which the Reckoner
  learned as bidding below the hand. Now it skips the last bidder when the forbidden bid is next to
  the bid they made and nearer than it to what it expects from their hand, counting what it has
  learned about them. In a trial what it learned came closer to what it learns when it never uses
  such a bid, against every kind of opponent: by 7% against Ducking, 28% at a mixed table, and about
  43% against LowRisk, Cyborg and Reckoner players. Games with a Reckoner and rounds of two cards or
  more play out differently, so Beta's pinned scores in `ReckonerStrategyTests.cpp` and the
  Reckoner's line in `docs/STRATEGIES.md` move.
- **The Reckoner and the players it simulates no longer throw away the winners they still need.**
  A player who needs some of the tricks left but can't win the current one threw the card most
  likely to win later, as a player who wants no more tricks does. So the Reckoner expected other
  players to give up their aces, and long bids looked safer than they are: at a table of six, with
  the ace, king, queen and 5 of diamonds, the ace and 8 of spades and the king and 10 of clubs,
  Gamma and Delta bid all 8 tricks. Such a player now keeps the cards that leave the rest of its
  hand closest to the tricks it still needs. The Reckoner's own cards change too: it plays this
  card when it can't simulate the rest of the round, and prefers it when another card scores only a
  hair better. A player weighing whether to win or lose a trick also no longer counts the card it
  plays as one an opponent might hold. Every level gains points: Alpha 1.4 a game, Beta 2.4, Gamma
  2.9 and Delta 3.3 in 1-8-1, and 2.3 to 5.8 in 8-1-8. Gamma and Delta get four more situations
  right and one more wrong, a bid of 6 where 4 is best: the hand estimate counts a card as a likely
  winner even when its owner never gets to lead its suit. Games with a Reckoner play out
  differently, so Beta's pinned scores in `ReckonerStrategyTests.cpp` and the Reckoner's line in
  `docs/STRATEGIES.md` move.
- **When no card makes its bid in any simulated deal, the Reckoner plays one that still can.** Its
  points then only say how far the bid is missed, so a card that could no longer make it at all
  could come out ahead: with a bid of 1, no trick yet and the king of diamonds and two clubs nobody
  else can lead to, Gamma and Delta threw the king and were sure to miss. Now each card is checked
  for a way of playing on, every seat free to play any legal card, that still makes the bid in one
  of the deals. The cards without one are left out once a way is found for another card; a card
  whose search is too big to finish stays in. The rule applies in few positions, so every level
  gains a little, each beyond the margin: 0.1 to 0.2 points a game in 1-8-1 and 0.2 to 0.7 in
  8-1-8. No level plays a clearly wrong card in the random situations any more.
- **The deals the Reckoner draws for a decision count every deal that fits what it knows the same.**
  It deals the cards it can't see one at a time, each to a seat that may hold it. Once some seats
  lack a suit, that makes some deals likelier than others: in one reviewed situation the deal in
  which a card fails came up 12% of the time where it is one of three equally likely deals. Each
  deal is now weighted by the inverse of the chance with which it was dealt. A deal that had to
  break a known void counts only when none kept them all.
- **A player forced to win a trick it didn't want is no longer assumed to have played its highest
  card.** The Reckoner concluded that such a player held no higher card of the suit. LowRisk and
  Ducking take such a trick with their lowest winner, so the conclusion was wrong in about a
  quarter to a third of these tricks. It now concludes only that the player had no card that would
  have lost the trick.
- **The Reckoner learns how each opponent bids for each round size.** One learned bias covered
  rounds of every size, so a player who bids 0 whatever it holds still looked, in a round of eight,
  like one that bids a little low. The bias it reads in a round is now how far that player's bids
  were from what its hands were worth, on average, in rounds of the same size, pulled towards the
  bias over every size, which counts as four bids. It is used where the bias was: to weigh the deals
  by the bids made, to guess the bids still to come, and to tell whether a last bidder was pushed
  off the forbidden bid. Together with the two fixes above, no level's points change beyond the
  margin, in 1-8-1 or 8-1-8. In one reviewed situation Beta, Gamma and Delta now play the best card
  most of the time, where they played a probably bad one, so Gamma's and Delta's mistakes on the
  reviewed list fall from 2.6% and 2.8% to 1.4% and 1.6%. Alpha, which then played an arguable
  choice whenever it found one, played the probably bad card there more often, as its estimate now
  puts the best card first. Games with a Reckoner play out differently, so Beta's pinned scores in
  `ReckonerStrategyTests.cpp` and the Reckoner's line in `docs/STRATEGIES.md` move.

### Changed

- **Each level labels its cards and bids, and plays by the percentages.** The Reckoner plays out the
  rest of the round over the deals it samples and labels every card or bid it could play:
  - *always right* if it makes the bid in every deal that counts (and there is one);
  - *wrong* if it makes the bid in under 2% of the deals while another choice makes it in 10% or
    more;
  - otherwise the one with the most points of those that are not wrong is *best*, and so is any
    within `margin` of it; the rest by how far their points are behind, as a share of what a
    missed bid costs: up to 15% is *reasonably good*, up to 40% *arguable*, and beyond that
    *probably bad*, as is any choice that makes the bid less than 60% as often as the best one
    does. That cost counts the streak bonus when a streak is at stake.
  An always right choice is always played. Otherwise the level draws a label by its percentages and
  plays the best choice with it; when no choice has the label, it plays one with the next better
  label. A level whose arguable and reasonably good percentages are both 0 draws no random number for
  this. One-card bids are labelled the same way. In measured games Alpha gains about 14 points a
  game, because it no longer plays at random, and makes fewer than half as many bad choices on the
  random situations. Beta loses about 7, because it now settles for less on purpose. Gamma gains
  0.5 and Delta 1.1 (`docs/reckoner-measurements/`).
- **Alpha simulates.** It samples 60 deals for a card and 100 for a bid, as Beta does, in place of
  answering from the rule-based policy alone; its percentages are 45, 55 and 0, so it plays an
  arguable choice about half the time when there is one. `K_play` or `K_bid` set to 0 still gives
  the policy's own card or the bid from the hand's estimate, at any level.
- **In the rounds it simulates for a card, the Reckoner plans its own later cards.** The base policy
  played them, and it can't plan: even with every card known it could cash its winners in the wrong
  order. In the last six tricks, each of its cards is now played out on four deals of the cards it
  can't see, and the one with the most points is played. Bids are simulated as before, except the
  ones Gamma and Delta can play (below). Gamma and Delta simulate a card over half the deals,
  `K_play` 100 and 200, and so does a default `ReckonerKnobs{}`, which has Gamma's numbers but
  always plays the best choice; with a quarter, Gamma lost points at the larger tables. Alpha and
  Beta keep 60, as with fewer deals they could play a card certain to miss the bid. Gamma and Delta
  gain about 1 point a game, beyond the margin, and the reviewed situation in which every card can
  be worked out is now right at every level. A card takes longer to choose: Delta's slowest case,
  the first lead of an 8-card round at 6 players, now takes about 0.18 s, against 0.03 s.
- **Gamma and Delta judge the bids they can play by how they will play them.** A bid was simulated
  with the base policy for every card, which plays a bid that needs careful play worse than the
  Reckoner does. Holding the ace, king, jack and 10 of spades against only the queen and the 9, with
  no trump, it ducked with spades it could never get the lead back to cash, so 4 looked no likelier
  than 6, where careful play makes 4 in 86% of the deals and 6 in 32%. The two bids with the most
  points, and any other the level can then play, are now simulated again on 200 of the same deals,
  with the Reckoner's own cards in the last six tricks from the look-ahead it uses for a card. Alpha
  and Beta bid as before. Gamma gains about 1.5 points a game and Delta about 1.1, beyond the
  margin, and their mistakes on the random list fall from 0.6% and 0.5% to 0.3% and 0.4%. A bid
  takes longer: Delta's slowest, 8 cards at 6 players, about 0.1 s against 0.05 s.
- **The presets set the percentages**: Alpha 45, 55 and 0, with `margin` 0.3; Beta 0, 100 and 0,
  `margin` 0.3; Gamma 0, 40 and 60; Delta 0, 0 and 100. They weigh each level's target shares
  against its mistakes, as a choice a level's own deals call arguable or reasonably good is often
  probably bad. In the reviewed situations Alpha's mistakes fall from 7.6% to 4.6%, within its 5%
  limit, and Beta's from 2.8% to 2.5%; Gamma's rise from 1.4% to 1.8%, as it now settles for a
  reasonably good choice 40% of the time. In measured games Alpha gains about 7 points a game and
  Beta about 1, beyond the margin, and Gamma loses about 4, so the levels now rank from Alpha to
  Delta, with Delta about 5 points ahead of Gamma. Their other numbers are as before, except Gamma's
  and Delta's `K_play` (above).
- **A simulating level looks at every card.** It used to drop the cards that win the trick when it
  needed no more tricks, and the cards that lose it when it needed every one left, before it
  compared them. Such a card can now be labelled, so the level can tell it is bad. Cards that are
  equal because nothing unplayed lies between them are still counted once.
- **A bid counts only the Reckoner's own points.** The weights for the opponents' points,
  `lambdaDefault` and `lambdaLeader`, now matter for the choice between cards only.
- **`GameEngine::start()` throws `std::logic_error` when a Reckoner isn't at the table.** Before, a
  Reckoner whose name matched no seat silently played as seat 0, reading that player's bids as its
  own. The Cyborg refused such a name already. Both now also refuse a seat given with `setSeat()`
  that the table doesn't have. `makeReckonerSeat()` and `makeCyborgSeat()` always give the right
  name.
- **Every game starts with a new `ReckonerTracker`.** A change made through
  `ReckonerStrategy::getTracker()` before `GameEngine::start()` is lost. Make it after `start()`, or
  set the knobs with `setKnobs()`.
- **`ReckonerTracker::scoreLeaderSeat` is a `std::optional<unsigned int>`.** It is empty before a
  round is scored and while the top score is shared. Code that reads the seat has to check for that
  first. `if(tracker.scoreLeaderSeat)` still compiles, but it now asks whether anybody leads, where
  it used to be false for seat 0.
- **`margin` is measured in the Reckoner's own points.** Among the choices with the label that is
  played, those within `margin` of the one with the most points count as equal, and the one that is
  best once the opponents' points are weighed is played. The base policy's card stays unless
  another is ahead of it by `margin`.
- **`ReckonerTracker::initRound()` and `ReckonerStrategy::onRoundStart()` take the round type** as
  their last argument, `RoundType::Normal` when it is left out, and the tracker keeps it in
  `ReckonerTracker::roundType`. A client that calls `onRoundStart()` itself, without an engine,
  should pass it for Forehead and Hidden rounds, or the Reckoner learns from them as before. Calls
  without it still compile.
- **Games with a Reckoner in them play out differently.** The levels draw other random numbers,
  and Alpha simulates, so a game replayed from a seed no longer matches one played before. The
  Reckoner's pinned scores in `ReckonerStrategyTests.cpp` and the Cyborg table in
  `docs/STRATEGIES.md` move with them.

### Removed

- **`ReckonerKnobs::epsilon` and `bidNoise` are removed.** They played a random legal card, or
  moved a bid by 1, with that chance, so a level could play a choice it knew to be wrong. To have
  a level play a lesser choice now and then, set the percentages: they play only arguable or
  reasonably good choices. Delete the lines that set the two fields.
- **`ReckonerKnobs::hitSharpening` is removed.** The labels now weigh how often a bid is made
  against the points it scores. Delete the line that sets it.
- **`ReckonerKnobs::fullMemory`, `bidWeightingSigma` and `endgameN` are removed, and so is the
  declaration of `RolloutEngine::endgameSearch()`.** Nothing read them: every level already kept
  the memory of the whole round, and none searched the endgame exactly. The function was never
  defined. Delete the lines that set them.
- **`reckoner::OpponentModel::isDeterministic` is removed.** It marked a player recognised by name
  (see Fixed). Delete the lines that read or set it.

## 6.0.0

**A few old names are gone, which breaks source compatibility for code that uses them.** They are
the Reckoner's `reckoner::` names for the shared card helpers, `Player::resetCurrentRoundScore()`
and `IStrategy::cardValidator`. Code that ignores the result of a getter now gets a compiler
warning. See Changed, below, for what to write instead.

A game can now be given its whole schedule, with fixed hands if you like, and the scoring rule has a
header of its own. The Cyborg bids better in one-card rounds and when it opens a two-card round
without a trump; the other strategies play as before.

### Added

- **`GameSetup::rounds`: a schedule given outright, with an optional fixed deal per round.** Each
  entry is a `RoundSetup` (`<romanian_whist/RoundSetup.h>`) with `cards`, `type`, `hands` and
  `trump`. Empty, the default, keeps the standard schedule from `structure`,
  `endWithForeheadAndHidden` and `all1GamesAreForehead`, and no existing call changes.
  - A round with `hands` is dealt exactly those hands and that trump in place of the shuffle. A
    round without is shuffled as before, so games with `shuffleSeed` stay reproducible.
  - Seat 0 opens the first round and the opener moves on one seat a round, as in the standard
    schedule.
  - `start()` throws `std::invalid_argument` naming the round (`rounds[i]`) for a round outside 1
    to 8 cards, a Forehead or Hidden round of other than one card, a wrong number of hands, a hand
    of the wrong size, a card outside the pack or dealt twice (the trump included), a fixed round
    below 8 cards with no trump, and a trump for a round of 8 or for a shuffled round.
  - `Deck::arrange()` and `Deck::contains()`, which it is built on.
  - `Scoreboard::initialize()` has a second overload taking the list.
- **`<romanian_whist/Scoring.h>`: the scoring rule, written once.** `scoreRound(bid, tricksWon)`,
  `countsForStreaks(trickCount)` (false for a one-card round), and the named numbers
  `ExactBidBonus` (5) and `StreakBonus` (10) beside `StreakLength`. The `Scoreboard` and the
  Reckoner use all of it and the Cyborg uses `scoreRound()`, so the points for a bid and the size
  of the streak bonus are each changed in one place. `StreakLength` moved here from
  `Scoreboard.h`, which includes the new header, so existing code still finds it. No score, bid or
  card played changes.

### Fixed

- **The engine's headers no longer use generic include guards.** Guards such as `CARD_H` and
  `ROUND_H` are now `ROMANIAN_WHIST_CARD_H` and `ROMANIAN_WHIST_ROUND_H`, and the same for the
  other public headers that had one. Two are also spelled differently: `ISTRATEGY_H` is now
  `ROMANIAN_WHIST_I_STRATEGY_H`, and `IMOVEPROVIDER_H` is now `ROMANIAN_WHIST_I_MOVE_PROVIDER_H`. A
  header of yours with the same guard, such as your own `Card.h` guarded by `CARD_H`, made the
  compiler skip one of the two without a warning. Code that tests one of the old guard names, with
  `#ifdef CARD_H` for instance, must test the new one.
- **Cyborg reads its card when it bids last in a one-card round and both bids are legal.** It used to
  bid 0 whatever it held, the ace of trumps included, for a certain -1 in place of a certain +6. That
  seat is free to choose when the earlier bids add up to 2 or more. It now bids 1 on the highest
  trump still live, and on the second highest after exactly two bids of 1.
- **Cyborg reads the earlier bids when it bids in the middle of a one-card round.** After another
  middle seat had bid 1 it still priced its trump as if nobody had, so it bid 1 on trumps that rarely
  or never win. It now takes a middle seat's 1 to mean a trump, a 0 to mean no higher trump, and the
  opener's 1 to mean a card the opener would have backed. After two or more bids of 1 it follows the
  last seat's rule instead. The bids are read as a Cyborg's, so against players who bid differently
  some of its bids are still wrong. Low trumps at a three-player table bid 1 more often after the
  opener's 1; elsewhere it bids 1 less often. New: `cyborg::pMiddleTrumpWins()`.
- **Cyborg bids 0 when it opens a two-card round without a trump.** It used to bid 1 whenever one of
  its two cards was in the top half of its suit (a jack or higher at four players), and then rarely
  took exactly one trick: at four players `K♠` `Q♦` made that bid 24% of the time, where a bid of 0
  comes in 67% of the time. It leads the lower card, as before. Worth about one point a game to each
  Cyborg at every table size. At two players two aces, and an ace and king of two suits, score less
  than before, though the rule is still better there on average.

The Cyborg fixes change bids, so games with a Cyborg in them may play out differently. The pinned
totals in `CyborgTournamentTests.cpp` move.

### Changed

- **`CardValidator::getLegalCards()` is static.** Call it as `CardValidator::getLegalCards(...)`,
  with no object. Existing calls through an object still compile.
- **`IStrategy::cardValidator` is removed.** A strategy of yours that calls
  `cardValidator.getLegalCards(...)` must call `CardValidator::getLegalCards(...)` and include
  `<romanian_whist/CardValidator.h>`, which `IStrategy.h` no longer does. This breaks source
  compatibility for such a strategy.
- **`Scoreboard::commitRoundScores()` is static.** Call it as
  `Scoreboard::commitRoundScores(players)`, with no object. Existing calls through an object still
  compile.
- **Getters and queries are `[[nodiscard]]`.** That is `GameEngine::getPhase()`, `Deck::size()`,
  `Card::toString()` and the other `const` member functions that return a value, operators aside,
  with their non-`const` versions, such as `PlayerList::at()`. It is also the static
  `CardValidator::getLegalCards()`, `beats()` and `getWinningCard()`, and the free functions
  `snapshotFrom()`, `scoreRound()` and `countsForStreaks()`. A call that ignores the result now
  gives a compiler warning, which is an error in a build with warnings as errors. Use the result or
  drop the call; where the call is made only to see whether it throws, write
  `static_cast<void>(...)`. No score, bid or card played changes.
- **`common::DeckProfile` keeps its masks in `std::array`s.** `suitMasks`, `aboveMasks` and
  `belowMasks` were C arrays. Code that passes one to a function taking a pointer must call
  `.data()`. Indexing them reads the same values, but an index out of range now stops a build that
  has the standard library's assertions on. No score, bid or card played changes.
- **`Player::resetCurrentRoundScore()` is now `commitRoundScore()`.** It adds the round's score to
  the total and clears it, which the old name did not say. `GameEngine` hands out players only
  through `const` references, so code that gets its players from the engine is not affected. Code
  that creates its own `Player` or `PlayerList` and calls the old name must rename the call.
- **The Reckoner's old names for the shared card helpers are removed.** `reckoner::Mask`,
  `reckoner::cardToId()`, `reckoner::hyper0()`, `reckoner::UNBID` and 18 more were aliases of the
  `common::` names, and `strategies/reckoner/CardMask.h` is deleted. Write `common::` instead, and
  include the header from `strategies/common/`: `CardMask.h`, `Hypergeometric.h` for `hyper0()`, or
  `RoundMemory.h` for `UNBID`, `TrickCard`, `CompletedTrick` and `PrePlayState`. This breaks source
  compatibility for code that uses the old names. No score, bid or card played changes.

## 5.2.0

**The streak bonus and penalty pay every fifth round, not only the first.** A run of five exact
bids, or of five misses, now starts over once it pays, so a tenth, fifteenth, … in a row pays again.
The counters read 0 to 4 after scoring. One addition, `StreakLength`, and no existing call changes.

### Added

- **`romanian_whist::StreakLength`** in `<romanian_whist/Scoreboard.h>`: the run of exact bids, or
  of misses, that pays `+10` or `-10`. The scoreboard and `ReckonerStrategy` both read it.

### Fixed

- **A streak pays out every fifth round, not only the first time.** `Scoreboard::calculateScores`
  gave `+10` when a run of exact bids reached 5 but never reset the counter, so a sixth, seventh
  and later hit carried on counting and the tenth earned nothing. The same held for `-10` on
  misses. The counter now starts over once it pays.
  - `Player::getConsecutiveWins()` and `getConsecutiveLosses()` read 0 right after a payout and
    never exceed 4 after scoring, so a UI showing the run shows progress towards the next one.
  - `ReckonerStrategy`'s tracker counts the same way, so its lookahead sees the second bonus.
  - The pinned totals in `CyborgTournamentTests.cpp` and `ReckonerStrategyTests.cpp` move: every
    change is a multiple of 10. In `ReckonerStrategyTests.cpp` a LowRisk seat moved in the 2-player
    game and the Reckoner itself (seat 0) in the 6-player game. Its lookahead now values the later
    payouts too, so some of its choices may differ.

## 5.1.0

**A snapshot of the game for one viewer, a promise about stand-ins, and a new license.** The first
two are additions, and no existing call changes. Keeping the promise took one fix: a Cyborg sharing
a seat changes how it plays (see Fixed). The license is now the AGPL-3.0-or-later: see Changed,
below.

### Added

- **`<romanian_whist/Snapshot.h>`: `GameSnapshot` and `snapshotFrom(engine, viewer)`.** A copy of
  the game state a client renders, by value, for another thread or another machine.
  - The viewer is a required parameter. A seat's hand is in the snapshot only when `canSeeHand()`
    lets that viewer see it, and `std::nullopt`, a spectator, sees none.
  - A hand the viewer may not see is absent rather than flagged hidden, so a serialiser has
    nothing to leak.
  - `ledBy` comes from the trick's first card, because `getTrickLeaderSeat()` has already moved
    to the winner by `onTrickWon()`.
  - The README's new section "Snapshots for another thread or another machine" describes it.
- **A strategy can stand in for a seat it does not play.** A `CyborgStrategy` or
  `ReckonerStrategy` given a seat with `setSeat()`, and registered as an observer before
  `start()`, can be asked for a bid or a card at any point, including partway through a round in
  which it made none of that seat's decisions.
  - The code already allowed this. It is now documented, in the README's "A strategy for a seat
    it does not play" and on `ReckonerStrategy::setSeat()`, and it is tested by
    `tests/StandbyTests.cpp`.
  - That section also notes that the Reckoner treats any seat whose name contains `LowRisk` or
    `Ducking` as deterministic, whoever plays it.

### Fixed

- **A Cyborg sharing a seat no longer carries a stale cashing suit.** Leading a cash sets the suit
  it is cashing, but a lead made by whoever else plays the seat never cleared it. So after the seat
  changed hands the Cyborg could keep cashing a suit its seat had moved on from. Now a lead from
  the seat that the Cyborg did not choose ends the run when it is in another suit; a lead in the
  suit being cashed carries the run on. A Cyborg that plays its own seat throughout chooses every
  lead, and plays as before.

### Changed

- **The license is now the AGPL-3.0-or-later**, in place of the GPL-3.0. The new obligation is
  section 13: a modified engine that people use over a network, such as a game server built on it,
  must offer those users its source code. Versions up to and including 5.0.0 stay under the
  GPL-3.0. No code changes.

## 5.0.0

**The Reckoner's presets are renamed, and `ReckonerKnobs` has a renamed field — both break
source compatibility.** The old names promised a difficulty ladder the presets do not climb: in
play `Hard` is often no stronger than `Easy` or `Medium`, and `Brutal` overbids and regularly
finishes last. Until they are retuned, they carry names that promise nothing.

### Changed

- `ReckonerPreset::Easy / Medium / Hard / Brutal` are now `Alpha / Beta / Gamma / Delta`, and
  `ReckonerKnobs::easy() / medium() / hard() / brutal()` are now `alpha() / beta() / gamma() /
  delta()`. The knobs behind each preset are unchanged.
- `ReckonerKnobs::gamma` (the P(hit) sharpening exponent) is now `ReckonerKnobs::hitSharpening`,
  freeing the name for the preset.

**The engine builds with warnings on, and CI treats them as errors.** Nothing here changes what the
engine does; it changes what its own build refuses to let through.

### Added

- `WHIST_ENABLE_WARNINGS` (default `PROJECT_IS_TOP_LEVEL`) builds with `-Wall -Wextra -Wshadow
  -Wpedantic -Wnon-virtual-dtor -Woverloaded-virtual`, or `/W4` on MSVC.
- `WHIST_WARNINGS_AS_ERRORS` (default `OFF`) adds `-Werror` / `/WX`. CI configures with it on.

  Both default to leaving a consumer's build alone. Compile options are appended to the ones your
  build already sets, so warnings that are always on would put our sources under your `-Werror` —
  and a future compiler release adding a warning would then break your build on our code. Turn them
  on deliberately if you want them.

### Fixed

- **`ReckonerStrategy` did 200 rollouts per one-trick bid and discarded every result.** The bid came
  from a separate calculation below it. No bid changes; the work was simply thrown away.
- **The one-trick bid ignored its own importance weights.** Its samples are drawn from a constrained
  proposal and weighted by how well each deal explains the bids already made, but that estimate
  counted them one apiece — measuring the proposal's win rate rather than the posterior's. It now
  averages by weight, as every other bid already did. The two estimates differ by 0.007 on average,
  so the bid moves only near the decision threshold: 4 bids in 608 over 100 measured games.
- `BetContext` and `PlayContext` give their `std::optional` members default initializers, so
  `BetContext{hand}` and `PlayContext{hand, played}` no longer warn under
  `-Wmissing-field-initializers` in a consumer's build.
- Four `size_t` to `unsigned int` narrowings in `GameEngine` and `Scoreboard` are now explicit, and
  a handful of shadowed locals and unused parameters are gone.

## 4.3.0

**A sixth strategy: `CyborgStrategy`.** A rule-based opponent that remembers the whole round and
prices every card in its hand exactly, then bids for the best expected score and plays to hit that
bid. It sits between the two strategies it was built to be measured against. At four players it
scores 14.4 points a game more than `LowRiskStrategy` and 14.7 fewer than the Reckoner's `medium()`
preset, and it is ahead of LowRisk at every table size. A decision takes about half a microsecond,
and it is deterministic, with no presets and no seed. The design is in
[docs/romanian-whist-cyborg-ai.md](docs/romanian-whist-cyborg-ai.md), and
[docs/STRATEGIES.md](docs/STRATEGIES.md) has a section on it.

Like the Reckoner, it is an `IStrategy` **and** an `IGameObserver`, so it must be registered before
`start()`. `makeCyborgSeat()` does that for you. It has the guards 4.2.0 gave the Reckoner, plus
one more: `start()` throws if its name matches no seat at the table.

Additive: no signature changed, and no existing strategy's rules changed. One build change can
move floating-point results on some platforms; see **Changed**.

### Added

- `CyborgStrategy` and `makeCyborgSeat()`, in `strategies/CyborgStrategy.h`, with its parts under
  `strategies/cyborg/`: the odds kit, bidding, the plan, card play, and `CyborgKnobs`. The knobs are
  development tuning, not a difficulty dial.
- `strategies/common/`: `RoundMemory`, `CardMask` and `hyper0`, the card counting both remembering
  strategies share. They were extracted from the Reckoner, whose old `reckoner::` spellings still
  work. `ReckonerTracker` now derives from `common::RoundMemory`, and every member it had is still
  reachable through it.
- `heuristics::safeCards()` and `heuristics::winningCards()` in `TrickHeuristics.h`: the split of a
  legal list on the card currently winning the trick.
- Tests: the Cyborg suites (`tests/Cyborg*Tests.cpp`), including a tournament bar that asserts
  standings rather than exact totals, and a parity test that pins Cyborg's fallback to
  `LowRiskStrategy`'s play card for card.

### Changed

- **The engine builds with `-ffp-contract=off` on GCC and Clang.** On macOS/arm64 the compiler
  fused multiply-adds, which changed the last bit of some probabilities, flipped Cyborg's
  tie-breaks and gave different games from Linux. Contraction is now off for the engine target
  (`PRIVATE`, so your own code's flags are untouched), making results match across platforms.
  If you relied on the old contraction — for instance, pinned a Reckoner score on arm64 — expect
  last-bit floating-point differences.

## 4.2.0

**A fifth strategy that counts cards, and the guard rails it needed.** `ReckonerStrategy` landed
without a version of its own — it is the Monte-Carlo opponent described in
[docs/romanian-whist-reckoner-ai.md](docs/romanian-whist-reckoner-ai.md), and this release is where
it appears in the version, the README and [docs/STRATEGIES.md](docs/STRATEGIES.md), which all still
said the engine shipped four.

It is unlike the other four in one way that matters to every client: it is an `IStrategy` **and** an
`IGameObserver`, and it is inert as the first until it has been registered as the second. That
dependency was undocumented and unchecked, which is the rest of this release.

Additive: no signature changed, and `makeReckonerSeat`, `ReckonerKnobs` and `ReckonerPreset` — all a
client needs — behave as before.

### Added

- `ReckonerStrategy`, `makeReckonerSeat()`, `ReckonerKnobs` and `ReckonerPreset`, documented for the
  first time here. Four presets, `easy()` through `brutal()`, differing only in sampling depth,
  memory and a handful of weights.
- `ReckonerTracker::MaxPlayers` — the width of the per-seat arrays, and the engine's own 2..6 ceiling
  on a table.
- `tests/ReckonerRobustnessTests.cpp` — what happens when the tracker is absent, stale, or describes
  a different table from the one being played.

### Fixed

- **`ReckonerStrategy::getBestChoice()` could return an illegal card.**
  `RolloutEngine::choosePlay()` is handed no `PlayContext`: it reconstructs the lead suit, the trump
  and the deck profile from the tracker, so its answer is legal with respect to a *replica* of the
  position. Any drift from the real one became an illegal move that nothing below caught. The answer
  is now filtered through the same `CardValidator` every other strategy uses — as
  `PlayContext`'s own documentation asks — and falls back to a legal card.
- **Encoding a hand could throw rather than merely disagree.** The deck profiles are not nested in
  both directions (two-handed is Jack..Ace, six-handed Three..Ace), so a tracker believing the table
  is smaller than it is met a card it had no id for and threw `std::invalid_argument` out of
  `cardsToMask()` before any answer existed. Both decisions now contain that.
- **An unregistered strategy played on regardless.** Built but never passed to `addObserver()`, it
  kept the tracker's initialisers — a four-handed table, no trump, an empty deck — and played from
  them; seen from a two-handed game as "played a card that is not legal in this trick", a failure
  several layers from its cause. Both decisions now throw `std::logic_error` naming
  `makeReckonerSeat()` if they are reached before the strategy saw a round start. The check keys on
  `initRound()`, the single funnel for the observer callback and the standalone hook alike, so a
  tracker driven either way still answers.
- **`ReckonerTracker::initRound()` wrote per-seat arrays through an unclamped count** and reset only
  the seats in play, leaving a stale tail behind for anything that read past `playerCount`. Seats are
  clamped to the array width and every slot is reset. This also clears a `-Wstringop-overflow`
  warning at `-O2`.

### Known

- `RolloutEngine::rollout()` passes `BasePolicy::chooseCard()`'s `INVALID_CARD_ID` straight to
  `cardBit()` and `maskSuit()` (`RolloutEngine.cpp:256`, `:278`), which UBSan reports as a 255-bit
  shift and a read of `suitMasks[31]` when the rollout is driven from a sufficiently inconsistent
  tracker. Not reachable from ordinary play — the `[reckoner]` games report zero UBSan errors — and
  not fixed here, because the right recovery inside a sampled rollout is a judgement that would bias
  the estimator with nothing to catch it.

## 4.1.0

**A drawn game has more than one winner.** The engine ranked the standings but never said who won,
so every client decided that for itself — and the obvious way to decide it, reading the first row,
quietly names one winner of a game two seats drew. Romanian Whist has no tie-breaker, so the answer
is a list.

Additive: no existing call changes behaviour, and `Standing` gains a field rather than losing one.

### Added

- `Standing::place` — a competition ranking, from 1. Seats level on points share a place and the
  places a tie consumes are skipped, so 50, 40, 40, 30 ranks 1, 2, 2, 4. Ranking in the engine is
  what stops one client deciding a tie differently from the next.
- `GameEngine::getWinners()` — every seat on the top score, in seat order. More than one row for a
  drawn game, never empty for a started game. Like `getStandings()` it answers during a game too,
  where it means "currently leading"; a client announcing a *winner* checks `getStatus()` first.

### Changed

- `getStandings()` now fills `place` on every row. Existing readers of `seat`, `name` and `score`
  are unaffected.
- [docs/RULES.md](docs/RULES.md) §8 gains a **Winning** section: highest total wins, ties are
  shared, and there is no tie-breaker.

## 4.0.0

**The engine owns the game loop.** In 3.x a client wrote the loop itself out of engine
primitives — deal, ask each player to bid, resolve each trick, score, advance — which meant every
client hand-wrote the same game rules, no client's loop could be tested, and rules that needed the
loop (the Forehead and Hidden rounds) had nowhere to live. The loop is now
`GameEngine::run()`/`playRound()`, and a client decides moves (`IMoveProvider`) and renders events
(`IGameObserver`).

This is a breaking release throughout. See [README.md](README.md) for the shape of a v4 client.

### Migration

| 3.0.0 | 4.0.0 |
|---|---|
| `addPlayer()` + `initializeScoreboard()` + `initializeDeck()` | `start(GameSetup)` — one validated call |
| a hand-written `while(isInProgress())` loop | `run()` / `playRound()`, plus `IGameObserver` to render |
| `setStatus()`, `shuffleDeck()`, `dealCards()`, `placeBet()`, `calculateScores()`, `commitRoundScores()`, `completeCurrentRound()`, `determineTrickWinner()` | private — `playRound()` is their only caller |
| `PlayerList::iterator` in the public API | `Seat` |
| `getFirstPlayerOfTheRound()` / `setFirstPlayerOfTheRound()` / `getNextPlayer()` | `getRoundLeaderSeat()` / `getTrickLeaderSeat()` / `getNextSeat()` |
| `IMoveProvider::playCard()` → `Card*` | → `std::optional<std::size_t>`, an index into `context.hand` |
| `IStrategy::getBestChoice()` → `Card*` | → `std::optional<Card>` |
| `Card*` in `BetContext`, `PlayContext`, `Trick`, `CardValidator` | cards by value; `nullptr` becomes an empty `std::optional` |
| `getCurrentTrumpCard()` → `Card*` | → `std::optional<Card>` |
| `getPlayerScores()` / `getPlayerRoundScores()` | `getStandings()` / `getRoundScore(Seat)` / `getTotalScore(Seat)` |
| `Round::hasBet(name)` / `Round::getBet(name)` | `GameEngine::getBet(Seat)` → `std::optional<unsigned int>` |
| `Round::getActual(name)` / `GameEngine::setResult()` | `getTricksWon(Seat)` — derived from the round's stored tricks; there is no setter |
| `Round::getOpeningPlayer()` / `Round::getFirstPlayer()` | `getRoundLeaderSeat()` / `getTrickLeaderSeat()` |
| reaching a `Player` to call `playCard`/`getBet` | both are private, with `friend class GameEngine` |

### Added

- `IGameObserver` — thirteen no-op callbacks covering the whole game, called synchronously on the
  thread running it. `addObserver()` / `removeObserver()`.
- `GameEngine::run()` and `playRound()`, and `requestStop()` to end a game cleanly at the next
  round, bid or trick boundary. A stop never scores the round it lands in, and yields
  `onGameStopped()` rather than `onGameOver()`.
- `GameSetup` / `SeatSetup` and `start()`, which validates the whole setup — 2–6 seats, non-empty
  names, no duplicates — before applying any of it, and leaves the engine untouched if it refuses.
- `Seat`, and per-card seats in `Trick` via `PlayedCard`, so no client has to reconstruct turn
  order arithmetically.
- `canSeeHand(viewer, holder)` — the Forehead/Hidden visibility rule, in one place. It is a rule,
  not a guard; see the README before building a networked client on it.
- `getPhase()`, `isSetUp()`, `getActiveSeat()`, `getCurrentTrick()`, `getCurrentTrickLeader()`,
  `getCurrentTrickNumber()`, `getBiddingOrder(Seat)`, `getRound(index)`, `getStandings()`.
- `GameSetup::shuffleSeed` and `RandomCardStrategy(std::uint32_t)` for reproducible games, on a
  hand-rolled Fisher-Yates shuffle that gives the same sequence on every standard library.
- A Catch2 test suite, gated on `WHIST_BUILD_TESTS` (default: `PROJECT_IS_TOP_LEVEL`), run on
  Linux, Windows and macOS. The engine had no automated tests before this release.
- [docs/RULES.md](docs/RULES.md) — the rules the engine implements, alongside the code for each.

### Changed — behaviour

- **Forehead and Hidden rounds are played.** They were stored in the schedule and ignored. A
  bidder is now told which round they are in through `BetContext::roundType`, and
  `LowRiskStrategy` bids 0 in them rather than reading a hand it is not supposed to see. **This
  changes scores: a game played on 3.0.0 does not reproduce on 4.0.0.** It is the only intentional
  behaviour change in this release.
- Every accessor whose answer depends on a current round now throws `std::logic_error` before
  `start()`, instead of indexing an empty vector. `isSetUp()` is how to ask.
- The engine validates the moves it is given — an out-of-range bid, a barred bid, an index that is
  not a card in the hand — and throws rather than obeying. In 3.x the bundled strategies happened
  to be well-behaved and nothing checked.

### Fixed

- **A completed round no longer misreports itself.** Every finished `Round` held its trump and its
  tricks as `Card*` into a deck that is re-shuffled at the top of each round, so from round two
  onward every stored round reported cards that were never played in it — and kept changing for
  the rest of the game. Nothing read round history, so nobody had seen it; the first client to
  render "the previous round" would have. Cards are held by value now.

### Removed

- `Bet::actual`, `Round::setResult()`, `Round::getActual()`, `Round::hasBet()`. Tricks won are
  derived from the tricks the round already stores.
- `GameEngine::getPlayer(Seat)`, and the rest of the driving API listed in the migration table.

## 3.0.0 and earlier

Predate this changelog. See the git history.
