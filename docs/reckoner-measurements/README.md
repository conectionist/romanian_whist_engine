# Reckoner measurements

The Reckoner's fixes are measured with `reckoner_check`, one at a time. This folder keeps the result of each step, so
every change can be compared with the start and with the step before it. How to run it is in the main
[README](../../README.md#measuring-the-reckoner).

## Results

Average points per game, for 2 to 6 players, at the five tables whose opponents stay the same (Cyborgs, LowRisk,
Ducking, beginners, and a mix):

| Step | Result | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---:|---:|
| 1. Before any fix | [1-baseline.txt](1-baseline.txt) | 63.5 | 85.4 | 69.1 | 47.1 |
| 2. Bids of Gamma and Delta corrected | [2-bid-sharpening.txt](2-bid-sharpening.txt) | 63.5 | 85.4 | 89.4 | 89.2 |
| 3. The card to beat counts when choosing a card | [3-winning-card.txt](3-winning-card.txt) | 65.0 | 87.3 | 91.3 | 91.1 |
| 5. The opener plays its own first card in the simulated bids | [5-opener-first-card.txt](5-opener-first-card.txt) | 65.0 | 96.9 | 101.2 | 101.2 |
| #87. The voids its own card proves count in the simulation | [87-own-void.txt](87-own-void.txt) | 65.0 | 96.9 | 101.2 | 101.2 |
| 7. The levels choose by labels and percentages | [7-labels.txt](7-labels.txt) | 79.4 | 90.3 | 101.7 | 102.3 |
| #89. It learns only from bids that show how a player judges a hand | [89-learn-from-seen-bids.txt](89-learn-from-seen-bids.txt) | 79.3 | 90.8 | 101.7 | 102.0 |
| 8a. Simulated players keep the winners they still need | [8a-keep-winners.txt](8a-keep-winners.txt) | 80.7 | 93.2 | 104.5 | 105.4 |
| 8b. A card that can still make the bid, when none does in any deal | [8b-can-still-make-it.txt](8b-can-still-make-it.txt) | 80.9 | 93.4 | 104.6 | 105.5 |
| 8c. In the simulated rounds, it plans its own later cards | [8c-look-ahead.txt](8c-look-ahead.txt) | 80.2 | 93.6 | 105.7 | 106.4 |
| 8d. Every deal that fits what it knows counts the same | [8d-closer-to-the-truth.txt](8d-closer-to-the-truth.txt) | 80.5 | 93.8 | 105.5 | 106.6 |
| 8e. Its most promising bids are simulated as it will play them | [8e-bid-look-ahead.txt](8e-bid-look-ahead.txt) | 80.5 | 93.8 | 107.1 | 107.7 |
| 8f. The levels' percentages set again | [8f-percentages.txt](8f-percentages.txt) | 87.7 | 94.6 | 102.8 | 107.7 |

Steps 4 and 6 made things worse and were taken back, so they have no result here. The smaller faults listed in issue #81
are named by their issue number. #88 (nobody leads the score while the top is shared) has no row, because it hardly
shows in these 1-8-1 games: it changed 32 of Gamma's 6,250, and the average stayed at 101.7. It shows most in the first
round of 8-1-8. In a trial with 8-1-8 it changed about 3% of Gamma's and Delta's games, and their points stayed the same
within the margin. #90 (the Reckoner no longer judges players by their names) has none either: the seats here are called
P0, P1 and so on, so no game changes.

#89 (it learns only from bids that show how a player judges a hand) has two parts. Skipping a last bidder pushed off the
forbidden bid changes ordinary games, and its row above changes no level beyond the margin; it is compared with step 7,
so it also holds #88's small change. Not learning from Forehead and Hidden rounds shows only when such a round comes
before rounds of two cards or more, so it was measured with `--forehead-ones`, which plays every one-card round
Forehead, 40 games per combination before and after: Alpha +1.1 ± 1.3 points a game, Beta +0.1 ± 1.3, Gamma −0.3 ± 0.9
and Delta −0.2 ± 0.8 (95% margins). No situation changed.

Step 8 is several fixes, 8a, 8b and so on, each measured on its own. Each also gets a short run of 8-1-8, 40 games per
combination, on the same games before and after; its result file ends in `-818`. 8a (a player who can't win the trick
keeps the cards it still needs) gains at every level beyond the margin: Alpha +1.4 points a game, Beta +2.4, Gamma +2.9
and Delta +3.3 against #89, with margins of 0.6 to 0.8. In 8-1-8 against #89's code it gains Alpha +2.3 ± 1.7, Beta
+3.3 ± 1.7, Gamma +5.8 ± 1.4 and Delta +5.5 ± 1.3 (95% margins). For Gamma and Delta it fixes reviewed situations 23
and 30 and random 103 and 278. Random 151 gets worse: they bid 6 there, which is probably bad, where they bid the best
4 before. Random 117 stays clearly wrong. Both come from the hand estimate, which counts a card as a likely winner even
when its owner never gets to lead its suit.

8b (when no card makes the bid in any simulated deal, it plays one that still can) gains a little at every level,
because the rule applies in few positions, and each gain is beyond the margin: Alpha +0.23 points a game, Beta +0.14,
Gamma +0.09 and Delta +0.12 against 8a, with margins of 0.05 to 0.12. In 8-1-8 it gains Alpha +0.6, Beta +0.7, Gamma
+0.3 and Delta +0.2, also beyond the margin. No situation gets worse. Random 119 is now right for every level, and
random 117 for Gamma and Delta, so no level plays a clearly wrong card on the random list any more.

8c (in the rounds it simulates for a card, the Reckoner plans its own later cards in the last six tricks) makes each of
those rounds about twelve times as costly, so Gamma and Delta simulate a card over half the deals, 100 and 200. Against 8b,
Gamma gains 1.06 points a game and Delta 0.97, beyond margins of 0.55 and 0.52; Alpha −0.65 and Beta +0.23 could be
luck. In 8-1-8, Delta gains 1.67 beyond its margin of 1.44, and Alpha −0.09, Beta +1.07 and Gamma −0.32 could be luck.
Reviewed situation 53, where every card can be worked out, is now right at every level, so no level makes a
realistically wrong choice on the reviewed list. In 52 the best card now comes out in 15 of Gamma's 50 tries and 9 of
Delta's, against none. Beta plays the probably bad card in reviewed 29 more often, 14 times in 50 against 5. With a
quarter of the deals, 50 and 100, Gamma lost 2.08 points a game in 8-1-8, beyond its margin of 1.63; at 100 that loss is
gone, and in 1-8-1 Gamma gains 0.94 over 50, beyond its margin of 0.55. Delta at 200 gains 0.32 over 100, which could be
luck, so Delta at 100 is still to be measured. A full measurement now takes 2 h 53 min, against 1 h 17 min for 8b.

8d brings three of the Reckoner's conclusions closer to the truth. Every deal that fits what it knows counts the same,
where the order in which it dealt the cards it can't see made some deals likelier than others. A player forced to win a
trick is no longer taken to have played its highest card. And each player's bias is learned per round size. No level's
points change beyond the margin: against 8c, Alpha +0.27 points a game, Beta +0.17, Gamma −0.16 and Delta +0.18, with
margins of 0.41 to 0.58. In 8-1-8, Alpha −0.09, Beta +0.54, Gamma −0.33 and Delta −1.07 could be luck too, with margins
of 1.30 to 1.94. In reviewed situation 32 the best card now comes out in 28 of Beta's 50 tries, 38 of Gamma's and 39 of
Delta's, against 2, 0 and 0. Alpha plays the probably bad card there in 27 tries, against 8: it plays an arguable choice
whenever its estimate finds one, and the estimate now puts the best card first. In random 391 it plays a probably bad
card in 7 tries of 10, against none. Gamma's and Delta's mistakes on the reviewed list fall to 1.4% and 1.6%. A full
measurement takes 2 h 55 min.

8e simulates Gamma's and Delta's two most promising bids a second time, on 200 of the deals, with the Reckoner's own
cards in the last six tricks planned by the look-ahead of 8c, and then any bid that comes out ahead of them. Until now a
bid was simulated with the simple rules for every card, which play a bid that needs careful play worse than the Reckoner
does. Against 8d, Gamma gains 1.52 points a game and Delta 1.11, beyond margins of 0.49 and 0.48; Alpha and Beta play
the same games. In 8-1-8, Gamma gains 2.09 and Delta 2.64, beyond margins of 1.47 and 1.49. Their mistakes on the random
list fall to 0.3% and 0.4%: in random 151 Gamma now bids the best 4 in all 10 tries and Delta in 6, where both bid 6,
which is probably bad. On the random list 11 of Gamma's most frequent choices get better and 3 worse, and 15 of Delta's
better and 5 worse; none of the worse ones is probably bad. In reviewed 65, Gamma now bids 8, which is arguable, in 39
tries of 50 and Delta in 38, against 20 and 17, and the best 7 falls to 5 and 4 tries. A full measurement now takes 3 h
56 min, against 2 h 55 min for 8d.

8f sets the levels' percentages (arguable/reasonably good/best) again, after the fixes of step 8: Alpha 45/55/0, against
100/0/0, Beta 0/100/0, against 5/95/0, and Gamma 0/40/60, against 0/0/100; Delta keeps 0/0/100. A choice a level's own
deals call arguable or reasonably good is often one this tool calls probably bad, so the percentages weigh the target
shares against mistakes. Gamma and Delta now also simulate with the look-ahead every bid they can play, not only the two
most promising. Against 8e, Alpha gains 7.22 points a game and Beta 0.85, beyond margins of 0.73 and 0.38, and Gamma
loses 4.29, beyond a margin of 0.63; Delta's +0.01 could be luck. In 8-1-8, Alpha gains 9.11 and Beta 1.27, and Gamma
loses 5.86, beyond margins of 2.18, 1.26 and 1.90; Delta's −0.01 could be luck. The levels now rank in points from Alpha
to Delta, and Delta leads Gamma by 5.0 points a game, against 0.7. Alpha's mistakes on the reviewed list fall to 4.6%,
within its limit of 5%, and Beta's to 2.5%; Gamma's rise to 1.8%, as it settles for a reasonably good choice 40% of the
time. On the random list 16 of Alpha's most frequent choices get better and 5 worse, and 5 of Gamma's better and 7
worse, none of them to a probably bad one. A full measurement takes 3 h 59 min.

Beta loses points in step 7 on purpose: it now settles for a reasonably good choice most of the time, where it used to
try for its best one and play at random now and then. Alpha settles for less too, but its random moves cost it more.

Mistakes, which are the choices labelled "clearly wrong", "realistically wrong" or "probably bad", on the reviewed
situations / on the random ones:

| Step | Alpha | Beta | Gamma | Delta |
|---|---:|---:|---:|---:|
| 1. Before any fix | 22.0% / 9.3% | 22.3% / 6.8% | 23.1% / 11.1% | 34.0% / 19.4% |
| 2. Bids of Gamma and Delta corrected | 22.0% / 9.3% | 22.3% / 6.8% | 21.7% / 4.8% | 22.2% / 4.9% |
| 3. The card to beat counts when choosing a card | 17.6% / 9.3% | 17.8% / 6.8% | 17.1% / 4.8% | 17.6% / 4.9% |
| 5. The opener plays its own first card in the simulated bids | 17.6% / 9.3% | 8.1% / 1.7% | 7.3% / 0.8% | 7.5% / 0.8% |
| #87. The voids its own card proves count in the simulation | 17.6% / 9.3% | 8.1% / 1.7% | 7.3% / 0.8% | 7.5% / 0.8% |
| 7. The levels choose by labels and percentages | 12.8% / 4.2% | 8.2% / 1.5% | 7.2% / 1.1% | 7.4% / 1.0% |
| #89. It learns only from bids that show how a player judges a hand | 12.8% / 4.2% | 8.2% / 1.5% | 7.2% / 1.1% | 7.4% / 1.0% |
| 8a. Simulated players keep the winners they still need | 9.3% / 2.7% | 5.4% / 1.0% | 4.5% / 1.0% | 4.5% / 1.0% |
| 8b. A card that can still make the bid, when none does in any deal | 9.3% / 2.5% | 5.4% / 0.7% | 4.5% / 0.5% | 4.5% / 0.5% |
| 8c. In the simulated rounds, it plans its own later cards | 7.0% / 2.4% | 3.5% / 0.6% | 2.6% / 0.6% | 2.8% / 0.5% |
| 8d. Every deal that fits what it knows counts the same | 7.6% / 2.7% | 2.8% / 0.7% | 1.4% / 0.6% | 1.6% / 0.5% |
| 8e. Its most promising bids are simulated as it will play them | 7.6% / 2.7% | 2.8% / 0.7% | 1.4% / 0.3% | 1.6% / 0.4% |
| 8f. The levels' percentages set again | 4.6% / 1.6% | 2.5% / 0.5% | 1.8% / 0.4% | 1.6% / 0.4% |
| Target | at most 5% | at most 1% | 0% | 0% |

The result files hold much more than this. `reckoner_check compare` shows it for two or three of them.

A step that makes things worse is checked first (is it the measurement, or the assumption behind the fix?). If it
still makes them worse, it is taken back.

Compare two steps only if both were measured on the same machine with the same compiler. The Reckoner decides by
comparing decimals, and those differ slightly between platforms. If the machine or the compiler changes, measure the
last step again first. The same goes for a change to the Cyborg, LowRisk or Ducking, because they are the opponents.

## The situations

- `reviewed.txt`: 66 situations picked to cover what matters (bidding and card play, 2 to 6 players, early and late in
  a round). Their labels were checked one by one by a person.
- `random.txt`: 400 decisions from random games, labelled by the program described below, and not checked by hand.
  They show whether a change helps in general, or only on the reviewed list. Rounds of 8 cards with 2 players are left
  out: every card is known there, so the referee below would play the same game over and over.

Both are in [`tests/reckoner_check/`](../../tests/reckoner_check). [`docs/reckoner-situations/`](../reckoner-situations)
shows the reviewed ones: the table, the referee's numbers for every choice, and how often each level chooses it. After a
new measurement, point `MEASUREMENT` and `MEASURED` in `tools/situations.py` at the new result and run
`python3 tools/situations.py`, which brings the levels' numbers there up to date.

## The labels

Every legal choice in a situation has one of seven labels:

| Label | Meaning |
|---|---|
| **Clearly wrong** | Certain to miss the bid, while another choice can still make it. |
| **Realistically wrong** | Can't be proven wrong, but makes the bid less than 2% of the time, while another choice makes it at least 10% of the time. |
| **Probably bad** | Far behind the best choice: more than 40% on the scale below, or makes the bid less than 40% as often as the best choice does. |
| **Arguable** | 15% to 40% behind the best choice. |
| **Reasonably good** | At most 15% behind the best choice. |
| **Realistically best** | The most points on average. |
| **Clearly correct** | Certain to make the bid if the rest is played well, or the only choice that isn't clearly wrong. |

The scale is *points behind the best choice ÷ (6 + bid)*. 6 + bid is what a player loses by missing a bid by one trick:
the 5 + bid points for making it, and 1 more. For a bidding decision, the bid is the best choice. If the bid is lost
whatever the player does, only the points count.

"Certain" means proven. A program tries every deal and every play the rules allow. Where too many cards are left for
that, only simple proofs are used, such as holding the highest trumps. So a few choices labelled "realistically wrong"
may in fact be certain to miss the bid. Both labels have the same target: never.

The points come from a separate program, the referee. It deals the unseen cards in thousands of ways that fit the bids
and the cards played so far, and plays every choice to the end of the round, 4,500 times each, against three kinds of
opponents: Cyborgs, LowRisk players, and a mix with Ducking players. The formula then gives the labels.

On the reviewed list, a person went over the result and changed the labels they disagreed with. The formula agrees
with the final labels in 89% of the choices, and is within one step in all but one. The labels are fixed: a change in
the Reckoner, or in any other strategy, doesn't move them.

## The targets

How often each level should make a choice with each label:

| Label | Alpha | Beta | Gamma | Delta |
|---|---:|---:|---:|---:|
| Clearly wrong | 0% | 0% | 0% | 0% |
| Realistically wrong | 0% | 0% | 0% | 0% |
| Probably bad | at most 5% | at most 1% | 0% | 0% |
| Arguable | 50% | 34% | 15% | 5% |
| Reasonably good | 30% | 33% | 25% | 10% |
| Realistically best | 20% | 33% | 60% | 85% |

- A clearly correct choice, where there is one, should be made every time, by every level.
- "Probably bad" is a limit for accidents. No level makes such a choice on purpose.
- Where a situation has no choice with a label, that share moves to the next better label there. If there is none, it
  goes to the best label the situation has.
