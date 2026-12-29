<!-- Written by tools/situations.py from tests/reckoner_check/reviewed.txt, referee.txt and a
     reckoner_check result. Edit those and run the script; don't edit this file. -->

# The reviewed situations

These are the 66 situations `reckoner_check` uses to judge the Reckoner: one decision each, a bid or a
card, with every legal choice labelled from clearly wrong to clearly correct. A person checked every label.
[index.html](index.html) shows the same situations with the table drawn; open it in a browser from a checkout.

For each choice:

- **Label**: what [the measurements' README](../reckoner-measurements/README.md#the-labels) says it means.
- **Makes the bid** and **Average points**: what the referee measured when the labels were made, playing the
  choice to the end of the round 4,500 times. They don't change with the engine. Where the bid can no longer be
  made, only the points count.
- **Why**: for a clearly correct or clearly wrong choice, the reason it is certain, where a proof gives one.
- **Alpha** to **Delta**: how often each level chose it, in 50 tries.

> **Keep the levels' columns up to date.**
> They are from engine 7.0.0, measured on 28 December 2026 (8f-percentages.txt).
> After a change to the Reckoner, measure it, point `MEASUREMENT` and `MEASURED` in `tools/situations.py` at the
> new result, and run the script. A change to `reviewed.txt` needs a new measurement too, and a new situation
> also needs its referee lines added to [referee.txt](referee.txt) by hand: the referee isn't in this repository.

## How each level chooses on this list

| Level | Clearly wrong | Realistically wrong | Probably bad | Arguable | Reasonably good | Realistically best | Clearly correct |
|---|---:|---:|---:|---:|---:|---:|---:|
| Alpha | 0.0% | 0.0% | 4.6% | 6.2% | 20.0% | 52.5% | 16.7% |
| Beta | 0.0% | 0.0% | 2.5% | 4.2% | 19.1% | 57.6% | 16.7% |
| Gamma | 0.0% | 0.0% | 1.8% | 2.6% | 19.3% | 59.5% | 16.7% |
| Delta | 0.0% | 0.0% | 1.6% | 2.5% | 17.9% | 61.4% | 16.7% |

## The situations

| # | Situation | Decision | Players | Cards |
|---:|---|---|---:|---:|
| 1 | [A king against one opponent](#1-a-king-against-one-opponent) | bid | 2 | 1 |
| 2 | [A king, but you don't lead](#2-a-king-but-you-dont-lead) | bid | 3 | 1 |
| 3 | [The highest trump](#3-the-highest-trump) | bid | 5 | 1 |
| 4 | [A low card against four opponents](#4-a-low-card-against-four-opponents) | bid | 5 | 1 |
| 5 | [Someone already wants both tricks](#5-someone-already-wants-both-tricks) | bid | 3 | 2 |
| 6 | [The bid you can't make is 1](#6-the-bid-you-cant-make-is-1) | bid | 3 | 3 |
| 7 | [Nothing worth much](#7-nothing-worth-much) | bid | 6 | 3 |
| 8 | [The bid you can't make is 2](#8-the-bid-you-cant-make-is-2) | bid | 5 | 6 |
| 9 | [No aces and no kings](#9-no-aces-and-no-kings) | bid | 3 | 8 |
| 10 | [You need both of the last two tricks](#10-you-need-both-of-the-last-two-tricks) | card | 3 | 8 |
| 11 | [Which card could still win a trick?](#11-which-card-could-still-win-a-trick) | card | 3 | 4 |
| 12 | [The 10 or the king of spades](#12-the-10-or-the-king-of-spades) | card | 3 | 6 |
| 13 | [Beat the king, or save the ace?](#13-beat-the-king-or-save-the-ace) | card | 4 | 8 |
| 14 | [Stay under the queen](#14-stay-under-the-queen) | card | 4 | 4 |
| 15 | [You need all three of the last tricks](#15-you-need-all-three-of-the-last-tricks) | card | 5 | 8 |
| 16 | [Stay under the jack](#16-stay-under-the-jack) | card | 5 | 2 |
| 17 | [A middling trump at a full table](#17-a-middling-trump-at-a-full-table) | bid | 6 | 1 |
| 18 | [The ace of trumps is face up](#18-the-ace-of-trumps-is-face-up) | bid | 2 | 2 |
| 19 | [Two aces, and you bid first](#19-two-aces-and-you-bid-first) | bid | 3 | 4 |
| 20 | [The highest trump and a second ace](#20-the-highest-trump-and-a-second-ace) | bid | 6 | 5 |
| 21 | [A strong hand with one trump](#21-a-strong-hand-with-one-trump) | bid | 2 | 7 |
| 22 | [Three certain tricks, and maybe more](#22-three-certain-tricks-and-maybe-more) | bid | 4 | 7 |
| 23 | [Three high diamonds and another ace](#23-three-high-diamonds-and-another-ace) | bid | 3 | 8 |
| 24 | [The ace and king of one suit](#24-the-ace-and-king-of-one-suit) | bid | 4 | 8 |
| 25 | [One ace in a weak hand](#25-one-ace-in-a-weak-hand) | bid | 6 | 8 |
| 26 | [One discard makes your bid safe](#26-one-discard-makes-your-bid-safe) | card | 2 | 6 |
| 27 | [The 10 or the queen of diamonds](#27-the-10-or-the-queen-of-diamonds) | card | 3 | 8 |
| 28 | [One trick needed, three trumps in hand](#28-one-trick-needed-three-trumps-in-hand) | card | 3 | 7 |
| 29 | [Your bid is lost: limit the damage](#29-your-bid-is-lost-limit-the-damage) | card | 3 | 7 |
| 30 | [You need half of the tricks left](#30-you-need-half-of-the-tricks-left) | card | 3 | 8 |
| 31 | [The 10 or the ace of hearts](#31-the-10-or-the-ace-of-hearts) | card | 4 | 8 |
| 32 | [Which of your last two cards can still lose?](#32-which-of-your-last-two-cards-can-still-lose) | card | 4 | 8 |
| 33 | [Lead the queen or the small trump?](#33-lead-the-queen-or-the-small-trump) | card | 4 | 2 |
| 34 | [Lead the 8 or the ace?](#34-lead-the-8-or-the-ace) | card | 5 | 2 |
| 35 | [You must trump: the 7 or the king?](#35-you-must-trump-the-7-or-the-king) | card | 5 | 4 |
| 36 | [Too many trumps for a bid of 1](#36-too-many-trumps-for-a-bid-of-1) | card | 6 | 6 |
| 37 | [A free discard](#37-a-free-discard) | card | 6 | 3 |
| 38 | [What to lead when you need two more](#38-what-to-lead-when-you-need-two-more) | card | 6 | 8 |
| 39 | [The 3 or the king of trumps](#39-the-3-or-the-king-of-trumps) | card | 6 | 2 |
| 40 | [An ace that can be trumped](#40-an-ace-that-can-be-trumped) | bid | 4 | 1 |
| 41 | [An ace and a king, but no trump](#41-an-ace-and-a-king-but-no-trump) | bid | 4 | 2 |
| 42 | [Three kings](#42-three-kings) | bid | 3 | 3 |
| 43 | [One good trump and two spades](#43-one-good-trump-and-two-spades) | bid | 5 | 3 |
| 44 | [One middling trump among six players](#44-one-middling-trump-among-six-players) | bid | 6 | 3 |
| 45 | [A small trump and a king](#45-a-small-trump-and-a-king) | bid | 6 | 4 |
| 46 | [The bid you can't make is 5](#46-the-bid-you-cant-make-is-5) | bid | 2 | 6 |
| 47 | [Four trumps, with ace and king of spades](#47-four-trumps-with-ace-and-king-of-spades) | bid | 5 | 6 |
| 48 | [Two trumps against one opponent](#48-two-trumps-against-one-opponent) | bid | 2 | 7 |
| 49 | [Choosing between 0 and 2](#49-choosing-between-0-and-2) | bid | 5 | 7 |
| 50 | [You can work out every card, bidding](#50-you-can-work-out-every-card-bidding) | bid | 2 | 8 |
| 51 | [Two aces and two queens, bidding last](#51-two-aces-and-two-queens-bidding-last) | bid | 3 | 8 |
| 52 | [A strong hand for a bid of 3](#52-a-strong-hand-for-a-bid-of-3) | card | 2 | 7 |
| 53 | [You can work out every card, card play](#53-you-can-work-out-every-card-card-play) | card | 2 | 8 |
| 54 | [Throw away your most dangerous card](#54-throw-away-your-most-dangerous-card) | card | 3 | 8 |
| 55 | [One more trick, with two aces in hand](#55-one-more-trick-with-two-aces-in-hand) | card | 3 | 8 |
| 56 | [An ace, a trump or a small card?](#56-an-ace-a-trump-or-a-small-card) | card | 3 | 3 |
| 57 | [What to throw away](#57-what-to-throw-away) | card | 3 | 8 |
| 58 | [Use the ace now, or wait?](#58-use-the-ace-now-or-wait) | card | 4 | 5 |
| 59 | [You must trump: the 9 or the ace?](#59-you-must-trump-the-9-or-the-ace) | card | 5 | 4 |
| 60 | [The safest lead with a bid of 0](#60-the-safest-lead-with-a-bid-of-0) | card | 6 | 4 |
| 61 | [One opponent wants both tricks](#61-one-opponent-wants-both-tricks) | card | 5 | 2 |
| 62 | [The hand from situation 28: the bid](#62-the-hand-from-situation-28-the-bid) | bid | 3 | 7 |
| 63 | [The hand from situation 36: the bid](#63-the-hand-from-situation-36-the-bid) | bid | 6 | 6 |
| 64 | [The hand from situation 54: the bid](#64-the-hand-from-situation-54-the-bid) | bid | 3 | 8 |
| 65 | [The hand from situation 55: the bid](#65-the-hand-from-situation-55-the-bid) | bid | 3 | 8 |
| 66 | [The hand from situation 60: the bid](#66-the-hand-from-situation-60-the-bid) | bid | 6 | 4 |

### 1. A king against one opponent

- 2 players, 1 card each, trump K♠. You bid first.
- Your hand: K♥.

**What do you bid, 0 or 1?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 71% | +4.0 |  | 100% | 100% | 100% | 100% |
| 0 | Arguable | 29% | +0.8 |  |  |  |  |  |

### 2. A king, but you don't lead

- 3 players, 1 card each, trump 9♣. Bogdan bid first.
- Bids: Bogdan 0.
- Your hand: K♠.

**What do you bid, 0 or 1?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Realistically best | 83% | +4.0 |  | 100% | 100% | 100% | 100% |
| 1 | Probably bad | 18% | +0.2 |  |  |  |  |  |

### 3. The highest trump

- 5 players, 1 card each, trump K♣. Carmen bid first.
- Bids: Carmen 0, Doru 1.
- Your hand: A♣.

**What do you bid, 0 or 1?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Clearly correct | 100% | +6.0 | Nothing can beat it. | 100% | 100% | 100% | 100% |
| 0 | Clearly wrong | 0% | −1.0 | You're certain to win at least 1. |  |  |  |  |

### 4. A low card against four opponents

- 5 players, 1 card each, trump K♠. Bogdan bid first.
- Bids: Bogdan 0, Carmen 0, Doru 0.
- Your hand: 9♦.

**What do you bid, 0 or 1?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Realistically best | 97% | +4.8 |  | 100% | 100% | 100% | 100% |
| 1 | Probably bad | 3% | −0.8 |  |  |  |  |  |

### 5. Someone already wants both tricks

- 3 players, 2 cards each, trump Q♦. Bogdan bid first.
- Bids: Bogdan 2.
- Your hand: 9♥ K♠.

**What do you bid, 0 to 2?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Realistically best | 96% | +4.7 |  | 100% | 100% | 100% | 100% |
| 1 | Probably bad | 14% | 0.0 |  |  |  |  |  |
| 2 | Realistically wrong | 0% | −1.9 |  |  |  |  |  |

### 6. The bid you can't make is 1

- 3 players, 3 cards each, trump K♥. Ana bid first.
- Bids: Ana 1, Bogdan 1.
- Your hand: A♥ A♦ 9♠.

**What do you bid? You're last, so 1 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 2 | Realistically best | 55% | +3.4 |  | 100% | 100% | 100% | 100% |
| 3 | Probably bad | 10% | −0.5 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −1.5 | You're certain to win at least 1. |  |  |  |  |

### 7. Nothing worth much

- 6 players, 3 cards each, trump 5♣. Elena bid first.
- Bids: Elena 0.
- Your hand: 5♥ 10♦ J♠.

**What do you bid, 0 to 3?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Realistically best | 91% | +4.5 |  | 100% | 100% | 100% | 100% |
| 1 | Probably bad | 10% | −0.3 |  |  |  |  |  |
| 2 | Realistically wrong | 1% | −1.8 |  |  |  |  |  |
| 3 | Realistically wrong | 0% | −2.9 |  |  |  |  |  |

### 8. The bid you can't make is 2

- 5 players, 6 cards each, trump 8♣. Ana bid first.
- Bids: Ana 0, Bogdan 1, Carmen 2, Doru 1.
- Your hand: K♥ 5♥ 8♦ J♠ A♣ 6♣.

**What do you bid? You're last, so 2 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 75% | +4.2 |  | 100% | 100% | 100% | 100% |
| 3 | Arguable | 21% | +0.5 |  |  |  |  |  |
| 4 | Probably bad | 2% | −1.9 |  |  |  |  |  |
| 5 | Realistically wrong | 0% | −3.1 |  |  |  |  |  |
| 6 | Realistically wrong | 0% | −4.1 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −1.3 | You're certain to win at least 1. |  |  |  |  |

### 9. No aces and no kings

- 3 players, 8 cards each, no trump: the whole deck is dealt. Bogdan bid first.
- Bids: Bogdan 5.
- Your hand: Q♥ 10♦ 9♦ 10♠ 9♠ Q♣ J♣ 9♣.

**What do you bid, 0 to 8?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Realistically best | 90% | +4.4 |  | 100% | 100% | 100% | 100% |
| 1 | Arguable | 36% | +1.5 |  |  |  |  |  |
| 2 | Arguable | 17% | −0.3 |  |  |  |  |  |
| 3 | Probably bad | 3% | −2.3 |  |  |  |  |  |
| 4 | Realistically wrong | 0% | −3.4 |  |  |  |  |  |
| 5 | Realistically wrong | 0% | −4.4 |  |  |  |  |  |
| 6 | Realistically wrong | 0% | −5.4 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −6.4 |  |  |  |  |  |
| 8 | Realistically wrong | 0% | −7.4 |  |  |  |  |  |

### 10. You need both of the last two tricks

- 3 players, 8 cards each, no trump: the whole deck is dealt. Bogdan bid first.
- Bids: Bogdan 3, You 4, Ana 0.
- Trick 1: Bogdan A♥, You K♥, Ana J♥. Bogdan won.
- Trick 2: Bogdan Q♥, You A♠, Ana 9♥. Bogdan won.
- Trick 3: Bogdan 10♥, You Q♣, Ana A♦. Bogdan won.
- Trick 4: Bogdan 9♦, You J♦, Ana 10♦. You won.
- Trick 5: You A♣, Ana J♣, Bogdan 10♣. You won.
- Trick 6: You 9♣, Ana K♠, Bogdan K♣. Bogdan won.
- This trick: Bogdan J♠, then you.
- Your hand: Q♠ 10♠.

**You bid 4 and need both tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Q♠ | Clearly correct | 100% | +9.0 | It wins, and so does every card you have left. | 100% | 100% | 100% | 100% |
| 10♠ | Clearly wrong | 0% | −1.8 | You need every trick left, and this card is already beaten. |  |  |  |  |

### 11. Which card could still win a trick?

- 3 players, 4 cards each, trump J♣. You bid first.
- Bids: You 0, Ana 2, Bogdan 1.
- Trick 1: You 10♥, Ana A♥, Bogdan 10♦. Ana won.
- This trick: Ana Q♣, Bogdan K♦, then you.
- Your hand: Q♥ J♠ 9♠.

**You bid 0 and need no more tricks. 3 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Q♥ | Clearly correct | 100% | +5.0 |  | 100% | 100% | 100% | 100% |
| J♠ | Arguable | 61% | +2.7 |  |  |  |  |  |
| 9♠ | Probably bad | 61% | +2.6 |  |  |  |  |  |

### 12. The 10 or the king of spades

- 3 players, 6 cards each, trump A♣. Bogdan bid first.
- Bids: Bogdan 2, You 1, Ana 0.
- This trick: Bogdan 9♠, then you.
- Your hand: 10♥ 9♥ J♦ K♠ 10♠ K♣.

**You bid 1 and need 1 of the 6 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 10♠ | Realistically best | 73% | +4.0 |  | 100% | 98% | 100% | 100% |
| K♠ | Probably bad | 21% | +0.4 |  |  | 2% |  |  |

### 13. Beat the king, or save the ace?

- 4 players, 8 cards each, no trump: the whole deck is dealt. Bogdan bid first.
- Bids: Bogdan 3, Carmen 1, You 2, Ana 3.
- Trick 1: Bogdan A♠, Carmen K♠, You 9♠, Ana J♠. Bogdan won.
- Trick 2: Bogdan Q♠, Carmen 7♥, You 10♠, Ana 7♣. Bogdan won.
- This trick: Bogdan K♥, Carmen 9♥, then you.
- Your hand: A♥ Q♥ J♦ 10♦ J♣ 10♣.

**You bid 2 and need 2 of the 6 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♥ | Realistically best | 79% | +5.3 |  | 100% | 100% | 100% | 100% |
| Q♥ | Probably bad | 25% | +0.8 |  |  |  |  |  |

### 14. Stay under the queen

- 4 players, 4 cards each, trump A♦. Carmen bid first.
- Bids: Carmen 1, You 0, Ana 1, Bogdan 0.
- Trick 1: Carmen 10♦, You J♥, Ana J♦, Bogdan 8♦. Ana won.
- This trick: Ana Q♠, Bogdan 7♠, Carmen 10♠, then you.
- Your hand: 9♥ K♠ 9♠.

**You bid 0 and need no more tricks. 3 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 9♠ | Clearly correct | 91% | +4.5 | Every other choice is clearly wrong. | 100% | 100% | 100% | 100% |
| K♠ | Clearly wrong | 0% | −1.1 | It's certain to win a trick you don't want. |  |  |  |  |

### 15. You need all three of the last tricks

- 5 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 2, Bogdan 0, Carmen 2, Doru 2, You 3.
- Trick 1: Ana A♥, Bogdan 10♥, Carmen 6♥, Doru 8♥, You 7♥. Ana won.
- Trick 2: Ana 5♥, Bogdan J♥, Carmen K♥, Doru 6♦, You 5♣. Carmen won.
- Trick 3: Carmen A♦, Doru 9♦, You 10♦, Ana K♦, Bogdan 8♦. Carmen won.
- Trick 4: Carmen 7♦, Doru 8♣, You 6♣, Ana 5♦, Bogdan J♦. Bogdan won.
- Trick 5: Bogdan 5♠, Carmen 6♠, Doru 8♠, You J♠, Ana Q♠. Ana won.
- This trick: Ana J♣, Bogdan Q♣, Carmen 7♣, Doru 9♠, then you.
- Your hand: A♣ K♣ 10♣.

**You bid 3 and need all 3 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♣ | Clearly correct | 100% | +8.0 | It wins, and so does every card you have left. |  |  |  |  |
| K♣ | Clearly correct | 100% | +8.0 | It wins, and so does every card you have left. | 100% | 100% | 100% | 100% |
| 10♣ | Clearly wrong | 0% | −2.4 | You need every trick left, and this card is already beaten. |  |  |  |  |

### 16. Stay under the jack

- 5 players, 2 cards each, trump 8♥. Bogdan bid first.
- Bids: Bogdan 0, Carmen 0, Doru 0, You 0, Ana 0.
- This trick: Bogdan J♦, Carmen J♠, Doru 8♦, then you.
- Your hand: Q♦ 9♦.

**You bid 0 and need no more tricks. 2 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 9♦ | Realistically best | 96% | +4.7 |  | 98% | 100% | 100% | 100% |
| Q♦ | Probably bad | 45% | +1.5 |  | 2% |  |  |  |

### 17. A middling trump at a full table

- 6 players, 1 card each, trump A♦. Carmen bid first.
- Bids: Carmen 0, Doru 0, Elena 1.
- Your hand: 9♦.

**What do you bid, 0 or 1?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Reasonably good | 59% | +3.1 |  | 82% | 100% | 100% | 100% |
| 0 | Reasonably good | 41% | +1.5 |  | 18% |  |  |  |

### 18. The ace of trumps is face up

- 2 players, 2 cards each, trump A♠. You bid first.
- Your hand: K♠ Q♠.

**What do you bid, 0 to 2?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 2 | Clearly correct | 100% | +7.0 | Every other choice is clearly wrong. | 100% | 100% | 100% | 100% |
| 1 | Clearly wrong | 0% | −1.0 | You're certain to win at least 2. |  |  |  |  |
| 0 | Clearly wrong | 0% | −2.0 | You're certain to win at least 2. |  |  |  |  |

### 19. Two aces, and you bid first

- 3 players, 4 cards each, trump Q♠. You bid first.
- Your hand: A♦ 10♦ 9♦ A♠.

**What do you bid, 0 to 4?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 87% | +4.8 |  | 60% | 66% | 94% | 96% |
| 4 | Arguable | 54% | +3.7 |  | 32% | 34% | 6% | 4% |
| 3 | Arguable | 39% | +1.9 |  | 8% |  |  |  |
| 2 | Arguable | 22% | +0.2 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −1.4 | You're certain to win at least 1. |  |  |  |  |

### 20. The highest trump and a second ace

- 6 players, 5 cards each, trump 6♥. Carmen bid first.
- Bids: Carmen 0, Doru 0, Elena 0.
- Your hand: A♥ 8♦ A♠ 9♠ 5♣.

**What do you bid, 0 to 5?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 87% | +5.1 |  | 100% | 100% | 100% | 100% |
| 2 | Reasonably good | 38% | +2.0 |  |  |  |  |  |
| 3 | Probably bad | 5% | −1.2 |  |  |  |  |  |
| 4 | Realistically wrong | 0.3% | −2.5 |  |  |  |  |  |
| 5 | Realistically wrong | 0% | −3.6 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −1.1 | You're certain to win at least 1. |  |  |  |  |

### 21. A strong hand with one trump

- 2 players, 7 cards each, trump A♦. Ana bid first.
- Bids: Ana 1.
- Your hand: K♥ J♥ K♦ A♠ A♣ K♣ Q♣.

**What do you bid? You're last, so 6 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 3 | Reasonably good | 95% | +7.5 |  |  |  |  |  |
| 4 | Reasonably good | 63% | +5.1 |  | 2% | 2% | 64% | 100% |
| 5 | Reasonably good | 46% | +4.0 |  | 98% | 98% | 36% |  |
| 2 | Probably bad | 14% | 0.0 |  |  |  |  |  |
| 7 | Probably bad | 9% | −0.4 |  |  |  |  |  |
| 1 | Realistically wrong | 0% | −2.0 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −3.0 | You're certain to win at least 1. |  |  |  |  |

### 22. Three certain tricks, and maybe more

- 4 players, 7 cards each, trump Q♠. Carmen bid first.
- Bids: Carmen 1.
- Your hand: A♠ K♠ J♠ 7♠ A♣ 9♣ 7♣.

**What do you bid, 0 to 7?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 4 | Realistically best | 90% | +8.0 |  |  |  |  |  |
| 5 | Reasonably good | 71% | +6.6 |  | 44% | 8% | 46% | 62% |
| 6 | Arguable | 64% | +6.5 |  | 56% | 92% | 54% | 38% |
| 7 | Arguable | 57% | +6.0 |  |  |  |  |  |
| 3 | Probably bad | 45% | +2.9 |  |  |  |  |  |
| 2 | Clearly wrong | 0% | −1.3 | You're certain to win at least 3. |  |  |  |  |
| 1 | Clearly wrong | 0% | −2.2 | You're certain to win at least 3. |  |  |  |  |
| 0 | Clearly wrong | 0% | −3.2 | You're certain to win at least 3. |  |  |  |  |

### 23. Three high diamonds and another ace

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 0, Bogdan 3.
- Your hand: A♥ A♦ K♦ J♦ 9♠ Q♣ J♣ 10♣.

**What do you bid? You're last, so 5 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 4 | Realistically best | 82% | +7.1 |  | 58% | 86% | 98% | 100% |
| 3 | Reasonably good | 78% | +5.9 |  | 40% | 14% | 2% |  |
| 2 | Probably bad | 52% | +2.6 |  | 2% |  |  |  |
| 6 | Probably bad | 19% | +0.9 |  |  |  |  |  |
| 1 | Probably bad | 25% | −0.2 |  |  |  |  |  |
| 0 | Probably bad | 2% | −2.6 |  |  |  |  |  |
| 7 | Realistically wrong | 1% | −2.4 |  |  |  |  |  |
| 8 | Realistically wrong | 0% | −3.3 |  |  |  |  |  |

### 24. The ace and king of one suit

- 4 players, 8 cards each, no trump: the whole deck is dealt. You bid first.
- Your hand: J♥ Q♦ 9♦ 8♦ A♠ K♠ 10♣ 8♣.

**What do you bid, 0 to 8?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 2 | Realistically best | 86% | +5.9 |  | 82% | 100% | 100% | 100% |
| 3 | Reasonably good | 65% | +4.7 |  |  |  |  |  |
| 1 | Probably bad | 65% | +3.4 |  | 18% |  |  |  |
| 4 | Probably bad | 33% | +1.8 |  |  |  |  |  |
| 0 | Probably bad | 18% | −0.3 |  |  |  |  |  |
| 5 | Probably bad | 12% | −0.7 |  |  |  |  |  |
| 6 | Realistically wrong | 1% | −2.7 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −3.9 |  |  |  |  |  |
| 8 | Realistically wrong | 0% | −4.9 |  |  |  |  |  |

### 25. One ace in a weak hand

- 6 players, 8 cards each, no trump: the whole deck is dealt. Elena bid first.
- Bids: Elena 2.
- Your hand: J♥ 9♥ 3♥ A♦ 7♠ 5♠ 10♣ 4♣.

**What do you bid, 0 to 8?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 88% | +5.2 |  | 70% | 96% | 98% | 100% |
| 2 | Arguable | 60% | +3.8 |  | 30% | 4% | 2% |  |
| 3 | Probably bad | 33% | +1.6 |  |  |  |  |  |
| 0 | Probably bad | 8% | −0.6 |  |  |  |  |  |
| 4 | Probably bad | 11% | −1.0 |  |  |  |  |  |
| 5 | Realistically wrong | 2% | −2.7 |  |  |  |  |  |
| 6 | Realistically wrong | 0.1% | −3.8 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −4.8 |  |  |  |  |  |
| 8 | Realistically wrong | 0% | −5.8 |  |  |  |  |  |

### 26. One discard makes your bid safe

- 2 players, 6 cards each, trump K♦. You bid first.
- Bids: You 0, Ana 0.
- Trick 1: You J♥, Ana J♦. Ana won.
- Trick 2: Ana Q♣, You J♣. Ana won.
- This trick: Ana K♣, then you.
- Your hand: A♥ K♥ Q♥ Q♠.

**You bid 0 and need no more tricks. 4 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Q♠ | Clearly correct | 100% | +5.0 | It loses, and no card you have left can win. | 100% | 100% | 100% | 100% |
| A♥ | Probably bad | 24% | +0.1 |  |  |  |  |  |
| K♥ | Probably bad | 24% | +0.1 |  |  |  |  |  |
| Q♥ | Probably bad | 24% | +0.1 |  |  |  |  |  |

### 27. The 10 or the queen of diamonds

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 0, Bogdan 3, You 1.
- This trick: Ana 9♦, Bogdan J♦, then you.
- Your hand: Q♥ J♥ 10♥ 9♥ Q♦ 10♦ A♠ J♠.

**You bid 1 and need 1 of the 8 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 10♦ | Reasonably good | 77% | +4.0 |  | 82% | 88% | 100% | 100% |
| Q♦ | Reasonably good | 57% | +2.5 |  | 18% | 12% |  |  |

### 28. One trick needed, three trumps in hand

- 3 players, 7 cards each, trump Q♣. Bogdan bid first.
- Bids: Bogdan 1, You 1, Ana 2.
- Trick 1: Bogdan A♥, You 10♥, Ana 9♥. Bogdan won.
- Trick 2: Bogdan 9♠, You J♠, Ana K♠. Ana won.
- This trick: Ana K♣, Bogdan Q♦, then you.
- Your hand: K♦ 9♦ A♣ J♣ 9♣.

**You bid 1 and need 1 of the 5 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| J♣ | Clearly correct | 69% | +3.7 | Every other choice is clearly wrong. | 100% | 100% | 100% | 100% |
| 9♣ | Clearly wrong | 0% | −1.2 | Your remaining trumps are then certain to win more tricks than you need. |  |  |  |  |
| A♣ | Clearly wrong | 0% | −1.7 | It wins this trick, and your other trumps are certain to win more than you need. |  |  |  |  |

### 29. Your bid is lost: limit the damage

- 3 players, 7 cards each, trump A♠. You bid first.
- Bids: You 0, Ana 1, Bogdan 2.
- Trick 1: You Q♠, Ana 10♠, Bogdan 9♥. You won.
- Trick 2: You 9♠, Ana J♠, Bogdan J♥. Ana won.
- This trick: Ana 10♣, Bogdan Q♣, then you.
- Your hand: 10♥ J♦ 9♦ K♣ J♣.

**You bid 0 and already have 1. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| J♣ | Realistically best |  | −1.2 |  | 50% | 80% | 94% | 100% |
| K♣ | Probably bad |  | −2.2 |  | 50% | 20% | 6% |  |

### 30. You need half of the tricks left

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 0, Bogdan 2, You 4.
- Trick 1: Ana 9♠, Bogdan 9♥, You Q♠. You won.
- Trick 2: You 9♣, Ana Q♣, Bogdan K♣. Bogdan won.
- This trick: Bogdan 10♦, then you.
- Your hand: A♥ A♦ 9♦ K♠ A♣ J♣.

**You bid 4 and need 3 of the 6 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♦ | Realistically best | 64% | +5.1 |  | 100% | 100% | 100% | 100% |
| 9♦ | Realistically wrong | 0% | −2.0 |  |  |  |  |  |

### 31. The 10 or the ace of hearts

- 4 players, 8 cards each, no trump: the whole deck is dealt. Carmen bid first.
- Bids: Carmen 0, You 1, Ana 3, Bogdan 2.
- This trick: Carmen K♥, then you.
- Your hand: A♥ 10♥ K♦ 7♦ 8♠ 7♠ 8♣ 7♣.

**You bid 1 and need 1 of the 8 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 10♥ | Realistically best | 79% | +4.5 |  | 70% | 94% | 98% | 100% |
| A♥ | Reasonably good | 52% | +2.5 |  | 30% | 6% | 2% |  |

### 32. Which of your last two cards can still lose?

- 4 players, 8 cards each, no trump: the whole deck is dealt. You bid first.
- Bids: You 3, Ana 0, Bogdan 1, Carmen 1.
- Trick 1: You A♣, Ana K♣, Bogdan 9♣, Carmen 10♣. You won.
- Trick 2: You J♥, Ana 8♥, Bogdan 9♥, Carmen K♥. Carmen won.
- Trick 3: Carmen 9♠, You 10♠, Ana Q♦, Bogdan 7♠. You won.
- Trick 4: You 8♣, Ana 7♣, Bogdan 8♠, Carmen J♣. Carmen won.
- Trick 5: Carmen 10♥, You K♦, Ana 7♥, Bogdan Q♥. Bogdan won.
- Trick 6: Bogdan 8♦, Carmen A♥, You A♦, Ana J♦. You won.
- This trick: you lead.
- Your hand: 9♦ Q♠.

**You bid 3 and need no more tricks. 2 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Q♠ | Realistically best | 96% | +7.6 |  | 64% | 54% | 66% | 78% |
| 9♦ | Probably bad | 23% | +0.7 |  | 36% | 46% | 34% | 22% |

### 33. Lead the queen or the small trump?

- 4 players, 2 cards each, trump 8♥. You bid first.
- Bids: You 1, Ana 0, Bogdan 1, Carmen 1.
- This trick: you lead.
- Your hand: 7♥ Q♣.

**You bid 1 and need 1 of the 2 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Q♣ | Realistically best | 59% | +3.1 |  | 100% | 100% | 100% | 100% |
| 7♥ | Probably bad | 19% | +0.3 |  |  |  |  |  |

### 34. Lead the 8 or the ace?

- 5 players, 2 cards each, trump 8♣. You bid first.
- Bids: You 0, Ana 0, Bogdan 0, Carmen 0, Doru 0.
- This trick: you lead.
- Your hand: A♦ 8♦.

**You bid 0 and need no more tricks. 2 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 8♦ | Realistically best | 93% | +4.5 |  | 52% | 96% | 98% | 100% |
| A♦ | Probably bad | 65% | +2.7 |  | 48% | 4% | 2% |  |

### 35. You must trump: the 7 or the king?

- 5 players, 4 cards each, trump 5♠. Carmen bid first.
- Bids: Carmen 0, Doru 0, You 1, Ana 0, Bogdan 0.
- Trick 1: Carmen 6♦, Doru K♦, You Q♦, Ana J♠, Bogdan 9♦. Ana won.
- This trick: Ana 9♣, Bogdan Q♣, Carmen J♣, Doru 7♣, then you.
- Your hand: 5♥ K♠ 7♠.

**You bid 1 and need 1 of the 3 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| K♠ | Realistically best | 81% | +4.7 |  | 100% | 100% | 100% | 100% |
| 7♠ | Probably bad | 11% | −0.3 |  |  |  |  |  |

### 36. Too many trumps for a bid of 1

- 6 players, 6 cards each, trump K♣. Carmen bid first.
- Bids: Carmen 0, Doru 0, Elena 1, You 1, Ana 0, Bogdan 2.
- Trick 1: Carmen 3♠, Doru 4♠, Elena 7♠, You 8♠, Ana 5♠, Bogdan A♠. Bogdan won.
- This trick: Bogdan Q♣, Carmen 10♣, Doru Q♥, Elena 9♣, then you.
- Your hand: 5♦ A♣ J♣ 4♣ 3♣.

**You bid 1 and need 1 of the 5 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| J♣ | Clearly correct | 28% | +0.8 | Every other choice is clearly wrong. | 100% | 100% | 100% | 100% |
| 4♣ | Clearly wrong | 0% | −1.2 | Your remaining trumps are then certain to win more tricks than you need. |  |  |  |  |
| 3♣ | Clearly wrong | 0% | −1.2 | Your remaining trumps are then certain to win more tricks than you need. |  |  |  |  |
| A♣ | Clearly wrong | 0% | −1.9 | It wins this trick, and your other trumps are certain to win more than you need. |  |  |  |  |

### 37. A free discard

- 6 players, 3 cards each, trump A♦. Elena bid first.
- Bids: Elena 1, You 0, Ana 0, Bogdan 0, Carmen 0, Doru 0.
- This trick: Elena K♦, then you.
- Your hand: K♥ Q♠ 3♠.

**You bid 0 and need no more tricks. 3 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| K♥ | Realistically best | 99% | +4.9 |  | 74% | 98% | 100% | 100% |
| Q♠ | Probably bad | 74% | +3.4 |  | 26% | 2% |  |  |
| 3♠ | Probably bad | 55% | +2.1 |  |  |  |  |  |

### 38. What to lead when you need two more

- 6 players, 8 cards each, no trump: the whole deck is dealt. Doru bid first.
- Bids: Doru 0, Elena 1, You 3, Ana 1, Bogdan 0, Carmen 0.
- Trick 1: Doru 3♠, Elena 4♠, You A♠, Ana 5♠, Bogdan K♠, Carmen Q♠. You won.
- This trick: you lead.
- Your hand: J♥ 7♥ 5♥ 3♥ Q♦ A♣ K♣.

**You bid 3 and need 2 of the 7 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Q♦ | Realistically best | 82% | +6.4 |  | 12% | 36% | 68% | 100% |
| 7♥ | Reasonably good | 72% | +5.3 |  | 24% | 24% | 18% |  |
| 5♥ | Reasonably good | 71% | +5.2 |  | 10% | 12% |  |  |
| A♣ | Reasonably good | 68% | +5.1 |  |  |  |  |  |
| K♣ | Reasonably good | 68% | +5.1 |  | 12% | 18% | 12% |  |
| 3♥ | Reasonably good | 70% | +5.0 |  | 22% | 10% | 2% |  |
| J♥ | Arguable | 67% | +4.8 |  | 20% |  |  |  |

### 39. The 3 or the king of trumps

- 6 players, 2 cards each, trump 6♣. Ana bid first.
- Bids: Ana 0, Bogdan 0, Carmen 0, Doru 0, Elena 0, You 1.
- This trick: Ana 5♠, Bogdan 4♠, Carmen 5♣, Doru J♠, Elena 4♣, then you.
- Your hand: K♣ 3♣.

**You bid 1 and need 1 of the 2 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 3♣ | Realistically best | 95% | +5.7 |  | 88% | 100% | 100% | 100% |
| K♣ | Probably bad | 51% | +2.6 |  | 12% |  |  |  |

### 40. An ace that can be trumped

- 4 players, 1 card each, trump J♥. You bid first.
- Your hand: A♦.

**What do you bid, 0 or 1?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Reasonably good | 57% | +2.4 |  | 36% | 36% | 50% | 78% |
| 1 | Reasonably good | 43% | +2.0 |  | 64% | 64% | 50% | 22% |

### 41. An ace and a king, but no trump

- 4 players, 2 cards each, trump 7♠. Bogdan bid first.
- Bids: Bogdan 0, Carmen 0.
- Your hand: A♥ K♦.

**What do you bid, 0 to 2?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Reasonably good | 56% | +2.2 |  | 76% | 74% | 92% | 100% |
| 1 | Arguable | 30% | +1.1 |  | 24% | 26% | 8% |  |
| 2 | Probably bad | 15% | −0.3 |  |  |  |  |  |

### 42. Three kings

- 3 players, 3 cards each, trump J♦. Bogdan bid first.
- Bids: Bogdan 0.
- Your hand: K♦ K♠ K♣.

**What do you bid, 0 to 3?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 2 | Reasonably good | 45% | +2.6 |  | 44% | 54% | 80% | 98% |
| 3 | Reasonably good | 33% | +1.6 |  | 44% | 44% | 20% | 2% |
| 1 | Reasonably good | 30% | +0.8 |  | 12% | 2% |  |  |
| 0 | Probably bad | 3% | −1.8 |  |  |  |  |  |

### 43. One good trump and two spades

- 5 players, 3 cards each, trump 7♣. Carmen bid first.
- Bids: Carmen 0, Doru 0.
- Your hand: Q♠ 10♠ Q♣.

**What do you bid, 0 to 3?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 72% | +4.0 |  | 100% | 100% | 100% | 100% |
| 2 | Arguable | 14% | −0.1 |  |  |  |  |  |
| 0 | Probably bad | 15% | −0.3 |  |  |  |  |  |
| 3 | Probably bad | 5% | −1.5 |  |  |  |  |  |

### 44. One middling trump among six players

- 6 players, 3 cards each, trump 10♦. Bogdan bid first.
- Bids: Bogdan 0, Carmen 1, Doru 0, Elena 0.
- Your hand: J♦ J♠ 6♠.

**What do you bid, 0 to 3?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 71% | +4.0 |  | 100% | 100% | 100% | 100% |
| 0 | Probably bad | 28% | +0.6 |  |  |  |  |  |
| 2 | Probably bad | 7% | −0.7 |  |  |  |  |  |
| 3 | Realistically wrong | 2% | −2.0 |  |  |  |  |  |

### 45. A small trump and a king

- 6 players, 4 cards each, trump Q♦. Ana bid first.
- Bids: Ana 0, Bogdan 1, Carmen 0, Doru 0, Elena 0.
- Your hand: 8♥ 7♦ K♣ 3♣.

**What do you bid? You're last, so 3 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 1 | Realistically best | 61% | +3.2 |  | 52% | 76% | 94% | 100% |
| 0 | Arguable | 46% | +1.8 |  | 48% | 24% | 6% |  |
| 2 | Probably bad | 11% | −0.5 |  |  |  |  |  |
| 4 | Realistically wrong | 0% | −3.3 |  |  |  |  |  |

### 46. The bid you can't make is 5

- 2 players, 6 cards each, trump J♦. Ana bid first.
- Bids: Ana 1.
- Your hand: Q♥ A♦ Q♦ J♠ A♣ K♣.

**What do you bid? You're last, so 5 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 4 | Realistically best | 79% | +6.9 |  | 100% | 100% | 100% | 100% |
| 3 | Arguable | 32% | +1.6 |  |  |  |  |  |
| 6 | Probably bad | 5% | −0.6 |  |  |  |  |  |
| 2 | Probably bad | 4% | −1.7 |  |  |  |  |  |
| 1 | Realistically wrong | 0.4% | −2.8 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −3.8 | You're certain to win at least 1. |  |  |  |  |

### 47. Four trumps, with ace and king of spades

- 5 players, 6 cards each, trump 8♣. Carmen bid first.
- Bids: Carmen 1, Doru 1.
- Your hand: A♠ K♠ A♣ 10♣ 7♣ 5♣.

**What do you bid, 0 to 6?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 5 | Realistically best | 74% | +7.1 |  | 54% | 50% | 70% | 100% |
| 4 | Reasonably good | 57% | +4.7 |  | 46% | 50% | 30% |  |
| 6 | Arguable | 50% | +4.9 |  |  |  |  |  |
| 3 | Arguable | 27% | +1.2 |  |  |  |  |  |
| 2 | Probably bad | 10% | −1.2 |  |  |  |  |  |
| 1 | Realistically wrong | 0.6% | −2.8 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −3.8 | You're certain to win at least 1. |  |  |  |  |

### 48. Two trumps against one opponent

- 2 players, 7 cards each, trump K♠. You bid first.
- Your hand: Q♥ K♦ Q♦ Q♠ J♠ A♣ J♣.

**What do you bid, 0 to 7?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 4 | Reasonably good | 60% | +5.0 |  | 70% | 98% | 88% | 100% |
| 5 | Reasonably good | 46% | +3.8 |  |  |  |  |  |
| 3 | Reasonably good | 51% | +3.5 |  | 30% | 2% | 12% |  |
| 2 | Probably bad | 11% | −0.7 |  |  |  |  |  |
| 6 | Probably bad | 4% | −1.6 |  |  |  |  |  |
| 1 | Probably bad | 2% | −2.1 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −3.0 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −3.2 | You're certain to win at least 1. |  |  |  |  |

### 49. Choosing between 0 and 2

- 5 players, 7 cards each, trump 6♣. Ana bid first.
- Bids: Ana 3, Bogdan 1, Carmen 0, Doru 2.
- Your hand: 10♥ K♦ 5♦ 7♠ 6♠ Q♣ J♣.

**What do you bid? You're last, so 1 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 2 | Realistically best | 41% | +2.2 |  | 98% | 94% | 100% | 100% |
| 0 | Arguable | 17% | −0.2 |  |  |  |  |  |
| 3 | Probably bad | 9% | −0.8 |  | 2% | 6% |  |  |
| 4 | Realistically wrong | 0.7% | −2.5 |  |  |  |  |  |
| 5 | Realistically wrong | 0% | −3.5 |  |  |  |  |  |
| 6 | Realistically wrong | 0% | −4.5 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −5.5 |  |  |  |  |  |

### 50. You can work out every card, bidding

- 2 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 3.
- Your hand: K♥ Q♥ J♥ A♦ K♦ A♠ A♣ K♣.

**What do you bid? You're last, so 5 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 7 | Realistically best | 100% | +12.0 |  | 100% | 100% | 100% | 100% |
| 6 | Realistically wrong | 0% | −1.0 |  |  |  |  |  |
| 4 | Realistically wrong | 0% | −2.7 |  |  |  |  |  |
| 3 | Realistically wrong | 0% | −3.7 |  |  |  |  |  |
| 2 | Realistically wrong | 0% | −4.7 |  |  |  |  |  |
| 1 | Realistically wrong | 0% | −5.7 |  |  |  |  |  |
| 8 | Clearly wrong | 0% | −1.0 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −6.7 |  |  |  |  |  |

### 51. Two aces and two queens, bidding last

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 1, Bogdan 1.
- Your hand: Q♥ J♥ A♦ 9♦ Q♠ 9♠ A♣ 10♣.

**What do you bid? You're last, so 6 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 3 | Reasonably good | 68% | +5.1 |  | 26% | 50% | 60% | 56% |
| 2 | Reasonably good | 53% | +3.1 |  | 22% | 4% |  |  |
| 4 | Arguable | 50% | +3.8 |  | 52% | 46% | 40% | 44% |
| 5 | Probably bad | 15% | 0.0 |  |  |  |  |  |
| 1 | Probably bad | 15% | −0.6 |  |  |  |  |  |
| 0 | Realistically wrong | 0.7% | −2.4 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −3.3 |  |  |  |  |  |
| 8 | Realistically wrong | 0% | −4.3 |  |  |  |  |  |

### 52. A strong hand for a bid of 3

- 2 players, 7 cards each, trump Q♣. You bid first.
- Bids: You 3, Ana 0.
- This trick: you lead.
- Your hand: K♥ J♥ A♦ Q♦ J♠ A♣ K♣.

**You bid 3 and need 3 of the 7 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| J♥ | Realistically best | 95% | +7.6 |  | 30% | 18% | 22% | 18% |
| J♠ | Reasonably good | 91% | +7.2 |  | 2% | 10% | 2% |  |
| A♦ | Probably bad | 9% | −0.2 |  |  |  |  |  |
| K♥ | Probably bad | 9% | −0.5 |  |  | 2% |  |  |
| A♣ | Probably bad | 5% | −1.1 |  |  |  |  |  |
| K♣ | Probably bad | 5% | −1.1 |  | 68% | 70% | 50% | 32% |
| Q♦ | Probably bad | 5% | −1.1 |  |  |  | 26% | 50% |

### 53. You can work out every card, card play

- 2 players, 8 cards each, no trump: the whole deck is dealt. You bid first.
- Bids: You 5, Ana 0.
- Trick 1: You Q♣, Ana J♣. You won.
- Trick 2: You J♦, Ana A♥. You won.
- Trick 3: You Q♦, Ana A♣. You won.
- This trick: you lead.
- Your hand: Q♥ A♦ K♦ A♠ J♠.

**You bid 5 and need 2 of the 5 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♠ | Realistically best | 100% | +10.0 |  | 100% | 100% | 100% | 100% |
| Q♥ | Realistically wrong | 0% | −1.3 |  |  |  |  |  |
| A♦ | Realistically wrong | 0% | −1.3 |  |  |  |  |  |
| K♦ | Realistically wrong | 0% | −1.3 |  |  |  |  |  |
| J♠ | Realistically wrong | 0% | −2.0 |  |  |  |  |  |

### 54. Throw away your most dangerous card

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 6, Bogdan 1, You 0.
- Trick 1: Ana A♣, Bogdan 9♣, You 10♣. Ana won.
- This trick: Ana K♣, Bogdan J♣, then you.
- Your hand: Q♥ J♥ Q♦ 10♦ 9♦ A♠ 10♠.

**You bid 0 and need no more tricks. 7 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♠ | Reasonably good | 63% | +2.7 |  | 40% | 48% | 46% | 12% |
| Q♥ | Reasonably good | 55% | +2.2 |  |  |  |  |  |
| J♥ | Reasonably good | 55% | +2.2 |  | 36% | 46% | 54% | 88% |
| Q♦ | Probably bad | 35% | +0.8 |  | 12% | 2% |  |  |
| 10♦ | Probably bad | 35% | +0.8 |  |  |  |  |  |
| 9♦ | Probably bad | 35% | +0.8 |  | 8% | 4% |  |  |
| 10♠ | Probably bad | 22% | −0.2 |  | 4% |  |  |  |

### 55. One more trick, with two aces in hand

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 2, Bogdan 1, You 6.
- Trick 1: Ana 9♦, Bogdan 10♦, You A♦. You won.
- Trick 2: You Q♥, Ana J♦, Bogdan 9♥. You won.
- Trick 3: You K♥, Ana 9♣, Bogdan J♥. You won.
- Trick 4: You 10♥, Ana J♣, Bogdan 9♠. You won.
- Trick 5: You A♠, Ana K♠, Bogdan Q♠. You won.
- This trick: you lead.
- Your hand: A♥ 10♠ A♣.

**You bid 6 and need 1 of the 3 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♣ | Realistically best | 97% | +10.6 |  | 100% | 100% | 100% | 100% |
| 10♠ | Probably bad | 26% | +2.1 |  |  |  |  |  |
| A♥ | Probably bad | 20% | +1.3 |  |  |  |  |  |

### 56. An ace, a trump or a small card?

- 3 players, 3 cards each, trump 9♠. You bid first.
- Bids: You 1, Ana 0, Bogdan 0.
- This trick: you lead.
- Your hand: A♥ 9♥ J♠.

**You bid 1 and need 1 of the 3 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| J♠ | Reasonably good | 48% | +2.2 |  | 92% | 92% | 94% | 100% |
| A♥ | Reasonably good | 26% | +0.4 |  | 4% | 2% | 2% |  |
| 9♥ | Probably bad | 28% | +0.9 |  | 4% | 6% | 4% |  |

### 57. What to throw away

- 3 players, 8 cards each, no trump: the whole deck is dealt. Bogdan bid first.
- Bids: Bogdan 3, You 2, Ana 4.
- Trick 1: Bogdan A♣, You 9♣, Ana 10♣. Bogdan won.
- Trick 2: Bogdan 9♠, You 10♠, Ana K♠. Ana won.
- Trick 3: Ana A♦, Bogdan Q♦, You J♦. Ana won.
- Trick 4: Ana A♠, Bogdan J♠, You Q♠. Ana won.
- This trick: Ana K♣, Bogdan J♣, then you.
- Your hand: A♥ 9♥ K♦ 9♦.

**You bid 2 and need 2 of the 4 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 9♦ | Clearly correct | 99% | +6.9 |  | 100% | 100% | 100% | 100% |
| A♥ | Probably bad | 31% | +1.1 |  |  |  |  |  |
| 9♥ | Probably bad | 22% | +0.8 |  |  |  |  |  |
| K♦ | Probably bad | 5% | −0.8 |  |  |  |  |  |

### 58. Use the ace now, or wait?

- 4 players, 5 cards each, trump 8♥. Carmen bid first.
- Bids: Carmen 1, You 1, Ana 0, Bogdan 1.
- Trick 1: Carmen J♥, You Q♥, Ana 10♥, Bogdan K♥. Bogdan won.
- Trick 2: Bogdan 7♠, Carmen 9♥, You 10♠, Ana 9♠. Carmen won.
- This trick: Carmen 7♦, then you.
- Your hand: A♦ 9♦ 8♣.

**You bid 1 and need 1 of the 3 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♦ | Realistically best | 76% | +4.3 |  | 94% | 100% | 100% | 100% |
| 9♦ | Probably bad | 34% | +1.4 |  | 6% |  |  |  |

### 59. You must trump: the 9 or the ace?

- 5 players, 4 cards each, trump 5♣. Ana bid first.
- Bids: Ana 0, Bogdan 0, Carmen 1, Doru 0, You 1.
- This trick: Ana 5♥, Bogdan 6♥, Carmen A♥, Doru 9♥, then you.
- Your hand: J♦ 6♦ A♣ 9♣.

**You bid 1 and need 1 of the 4 tricks left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| A♣ | Clearly correct | 78% | +4.4 | Every other choice is clearly wrong. | 100% | 100% | 100% | 100% |
| 9♣ | Clearly wrong | 0% | −1.1 | It wins this trick, and your other trumps are certain to win more than you need. |  |  |  |  |

### 60. The safest lead with a bid of 0

- 6 players, 4 cards each, trump 8♠. You bid first.
- Bids: You 0, Ana 0, Bogdan 1, Carmen 1, Doru 0, Elena 0.
- This trick: you lead.
- Your hand: A♦ 4♦ 10♠ 4♣.

**You bid 0 and need no more tricks. 4 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 10♠ | Realistically best | 83% | +4.0 |  | 100% | 100% | 100% | 100% |
| 4♣ | Probably bad | 38% | +1.3 |  |  |  |  |  |
| 4♦ | Probably bad | 34% | +1.0 |  |  |  |  |  |
| A♦ | Probably bad | 29% | +0.7 |  |  |  |  |  |

### 61. One opponent wants both tricks

- 5 players, 2 cards each, trump 8♥. Bogdan bid first.
- Bids: Bogdan 0, Carmen 0, Doru 1, You 0, Ana 2.
- This trick: Bogdan J♦, Carmen J♠, Doru 8♦, then you.
- Your hand: Q♦ 9♦.

**You bid 0 and need no more tricks. 2 are left. Which card do you play?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 9♦ | Realistically best | 99% | +4.9 |  | 72% | 100% | 100% | 100% |
| Q♦ | Arguable | 82% | +3.8 |  | 28% |  |  |  |

### 62. The hand from situation 28: the bid

- 3 players, 7 cards each, trump Q♣. Bogdan bid first.
- Bids: Bogdan 1.
- Your hand: 10♥ K♦ 9♦ J♠ A♣ J♣ 9♣.

**What do you bid, 0 to 7?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 3 | Realistically best | 70% | +5.2 |  | 72% | 64% | 34% | 52% |
| 4 | Reasonably good | 58% | +4.7 |  | 18% | 36% | 66% | 48% |
| 2 | Arguable | 53% | +3.1 |  | 10% |  |  |  |
| 5 | Probably bad | 22% | +1.1 |  |  |  |  |  |
| 1 | Probably bad | 10% | −0.8 |  |  |  |  |  |
| 6 | Probably bad | 3% | −1.8 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −3.1 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −2.4 | You're certain to win at least 1. |  |  |  |  |

### 63. The hand from situation 36: the bid

- 6 players, 6 cards each, trump K♣. Carmen bid first.
- Bids: Carmen 0, Doru 0, Elena 1.
- Your hand: 5♦ 8♠ A♣ J♣ 4♣ 3♣.

**What do you bid, 0 to 6?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 3 | Realistically best | 67% | +5.0 |  | 52% | 78% | 94% | 100% |
| 4 | Reasonably good | 56% | +4.5 |  | 2% | 2% |  |  |
| 2 | Reasonably good | 64% | +4.1 |  | 46% | 20% | 6% |  |
| 1 | Probably bad | 19% | +0.1 |  |  |  |  |  |
| 5 | Probably bad | 4% | −1.1 |  |  |  |  |  |
| 6 | Realistically wrong | 0.1% | −2.4 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −2.0 | You're certain to win at least 1. |  |  |  |  |

### 64. The hand from situation 54: the bid

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 6, Bogdan 1.
- Your hand: Q♥ J♥ Q♦ 10♦ 9♦ A♠ 10♠ 10♣.

**What do you bid? You're last, so 1 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 2 | Realistically best | 58% | +3.6 |  | 46% | 84% | 94% | 100% |
| 0 | Arguable | 46% | +1.5 |  | 38% | 4% |  |  |
| 3 | Arguable | 30% | +1.3 |  | 16% | 12% | 6% |  |
| 4 | Probably bad | 15% | −0.6 |  |  |  |  |  |
| 5 | Probably bad | 5% | −2.2 |  |  |  |  |  |
| 6 | Realistically wrong | 1% | −3.7 |  |  |  |  |  |
| 7 | Realistically wrong | 0% | −4.8 |  |  |  |  |  |
| 8 | Realistically wrong | 0% | −5.8 |  |  |  |  |  |

### 65. The hand from situation 55: the bid

- 3 players, 8 cards each, no trump: the whole deck is dealt. Ana bid first.
- Bids: Ana 2, Bogdan 1.
- Your hand: A♥ K♥ Q♥ 10♥ A♦ A♠ 10♠ A♣.

**What do you bid? You're last, so 5 isn't allowed.**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 7 | Realistically best | 85% | +10.1 |  | 18% | 32% | 8% | 8% |
| 6 | Reasonably good | 81% | +8.6 |  | 28% | 32% | 42% | 16% |
| 4 | Arguable | 82% | +6.8 |  | 22% |  |  |  |
| 8 | Arguable | 49% | +5.9 |  | 26% | 36% | 50% | 76% |
| 3 | Probably bad | 64% | +4.1 |  | 2% |  |  |  |
| 2 | Probably bad | 34% | +0.6 |  | 4% |  |  |  |
| 1 | Probably bad | 6% | −2.6 |  |  |  |  |  |
| 0 | Clearly wrong | 0% | −3.8 |  |  |  |  |  |

### 66. The hand from situation 60: the bid

- 6 players, 4 cards each, trump 8♠. You bid first.
- Your hand: A♦ 4♦ 10♠ 4♣.

**What do you bid, 0 to 4?**

| Choice | Label | Makes the bid | Average points | Why | Alpha | Beta | Gamma | Delta |
|---|---|---:|---:|---|---:|---:|---:|---:|
| 0 | Reasonably good | 79% | +3.7 |  | 54% | 10% | 52% | 60% |
| 1 | Reasonably good | 63% | +3.4 |  | 46% | 90% | 48% | 40% |
| 2 | Probably bad | 13% | −0.3 |  |  |  |  |  |
| 3 | Realistically wrong | 0.8% | −2.1 |  |  |  |  |  |
| 4 | Realistically wrong | 0% | −3.2 |  |  |  |  |  |
