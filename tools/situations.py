#!/usr/bin/env python3
"""Builds docs/reckoner-situations/: a page and a Markdown file showing the reviewed situations.

    python3 tools/situations.py           writes index.html and README.md
    python3 tools/situations.py --check   fails if either is out of date, as CI runs it

It reads three files:

- tests/reckoner_check/reviewed.txt: the situations and their labels, as reckoner_check reads them;
- docs/reckoner-situations/referee.txt: how often each choice made the bid, and its average points, when
  the labels were made;
- the reckoner_check result file named by MEASUREMENT below: how each level chooses.

After a change to the Reckoner, measure it, point MEASUREMENT and MEASURED at the new result, and run this.
A change to reviewed.txt needs a new measurement too, since reckoner_check won't compare results across
lists. A new situation also needs its referee lines added to referee.txt by hand: the referee isn't in
this repository.
"""

import json
import re
import sys
from decimal import ROUND_HALF_UP, Decimal
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REVIEWED = ROOT / "tests/reckoner_check/reviewed.txt"
REFEREE = ROOT / "docs/reckoner-situations/referee.txt"
TEMPLATE = Path(__file__).resolve().parent / "situations_page.html"
OUT = ROOT / "docs/reckoner-situations"

# How each level chooses: keep these up to date with the Reckoner. A result file's engine-version can be
# older than the release it measured, so the version is written here, and the commit must match the file's.
MEASUREMENT = ROOT / "docs/reckoner-measurements/8f-percentages.txt"
MEASURED = {"date": "28 December 2026", "version": "7.0.0", "commit": "2e3d7ab17cee"}

LABELS = ["clearly wrong", "realistically wrong", "probably bad", "arguable", "reasonably good",
          "realistically best", "clearly correct"]
LEVELS = ["Alpha", "Beta", "Gamma", "Delta"]
NAMES = ["You", "Ana", "Bogdan", "Carmen", "Doru", "Elena"]
SUITS = {"H": "♥", "D": "♦", "S": "♠", "C": "♣"}
RANKS = ["2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"]


def fail(message):
    sys.exit(f"situations.py: {message}")


def read_reviewed():
    situations, current = [], None
    for raw in REVIEWED.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        number = re.fullmatch(r"situation\s+(\d+)", line)
        if number:
            current = {"n": int(number.group(1)), "title": "", "labels": {}, "bids": "", "played": ""}
            situations.append(current)
            continue
        key, _, value = (part.strip() for part in line.partition(":"))
        if key in LABELS:
            for choice in value.split():
                current["labels"][choice] = LABELS.index(key)
        else:
            current[key] = value
    return situations


def read_referee():
    numbers, current = {}, None
    for line_number, raw in enumerate(REFEREE.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        where = f"referee.txt:{line_number}"
        number = re.fullmatch(r"situation\s+(\d+)", line)
        if number:
            if int(number.group(1)) in numbers:
                fail(f"{where}: situation {number.group(1)} appears twice")
            current = numbers[int(number.group(1))] = {}
            continue
        parts = re.fullmatch(r"(\S+)\s+(\d+(?:\.\d+)?)%\s+([+-]?\d+(?:\.\d+)?)(?:\s+(.*))?", line)
        if current is None or not parts:
            fail(f"{where}: expected 'situation N' or '<choice> <makes>% <points> [reason]'")
        choice, makes, points, reason = parts.groups()
        if choice in current:
            fail(f"{where}: choice {choice} appears twice")
        current[choice] = {"makes": float(makes), "points": float(points), "reason": reason or ""}
    return numbers


def fingerprint(path):
    """reckoner_check's fingerprint of a situations file: FNV-1a over its bytes, CRLF read as LF."""
    data, value = path.read_bytes(), 14695981039346656037
    for i, byte in enumerate(data):
        if byte == 13 and data[i + 1:i + 2] == b"\n":
            continue
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016x}"


def read_measurement():
    """The reviewed list of a reckoner_check result: each situation's choices and each level's counts."""
    chosen, current, in_reviewed = {}, None, False
    for line in MEASUREMENT.read_text(encoding="utf-8").splitlines():
        words = line.split()
        if not words:
            continue
        if words[0] == "commit" and words[1:] != [MEASURED["commit"]]:
            fail(f"{MEASUREMENT.name} measured commit {' '.join(words[1:])}, but MEASURED names {MEASURED['commit']}. "
                 "Set MEASURED to that result's commit, version and date.")
        if words[0] == "list":
            in_reviewed = words[1] == "reviewed"
            if in_reviewed and words[2:4] != ["fingerprint", fingerprint(REVIEWED)]:
                fail(f"reviewed.txt has changed since {MEASUREMENT.name} was measured, so its counts may belong to "
                     "other labels. Measure it again and point MEASUREMENT and MEASURED at the result.")
        elif not in_reviewed:
            continue
        elif words[0] == "situation":
            if int(words[1]) in chosen:
                fail(f"{MEASUREMENT.name}: situation {words[1]} appears twice in the reviewed list")
            current = chosen[int(words[1])] = {"title": ""}
        elif words[0] == "title":
            current["title"] = line[len("title "):]
        elif words[0] == "choices":
            current["choices"] = words[1:]
        elif words[0] in LEVELS:
            current[words[0]] = [int(count) for count in words[1:]]
    return chosen


def card_text(card):
    return card[:-1] + SUITS[card[-1]]


def choice_text(choice):
    return choice if choice.isdigit() else card_text(choice)


def beats(card, best, trump_suit):
    if card[-1] == best[-1]:
        return RANKS.index(card[:-1]) > RANKS.index(best[:-1])
    return card[-1] == trump_suit


def build(situation, referee, chosen):
    """Everything the page and the Markdown show of one situation."""
    n, number = int(situation["players"]), situation["n"]
    cards = int(situation["cards"])
    trump = None if situation["trump"] == "none" else situation["trump"]
    opener = int(situation["opener"])
    bids = [None] * n
    bid_order = []
    for entry in situation["bids"].split():
        seat, bid = entry.split(":")
        bids[int(seat)] = int(bid)
        bid_order.append(int(seat))

    tricks = [[(int(s), c) for s, c in (p.split(":") for p in trick.split())]
              for trick in situation["played"].split("|") if trick.strip()]
    past, current = [], []
    won = [0] * n
    leader = opener
    for trick in tricks:
        if len(trick) < n:
            current = trick
            break
        winner = trick[0]
        for play in trick[1:]:
            if beats(play[1], winner[1], trump[-1] if trump else None):
                winner = play
        past.append({"cards": [[s, c] for s, c in trick], "winner": winner[0]})
        won[winner[0]] += 1
        leader = winner[0]

    hand = situation["hand"].split()
    kind = situation["decision"]
    need = None
    barred = None
    if kind == "bid":
        if len(bid_order) == n - 1:
            rest = cards - sum(b for b in bids if b is not None)
            barred = rest if rest >= 0 else None
        goal = (f"What do you bid, 0 {'to' if cards > 1 else 'or'} {cards}?" if barred is None
                else f"What do you bid? You're last, so {barred} isn't allowed.")
    else:
        left = len(hand)
        need = bids[0] - won[0]
        if need < 0:
            goal = f"You bid {bids[0]} and already have {won[0]}. Which card do you play?"
        elif need > left:
            goal = (f"You bid {bids[0]}, have {won[0]}, and {left} trick{' is' if left == 1 else 's are'} left. "
                    "Which card do you play?")
        elif need == 0:
            goal = (f"You bid {bids[0]} and need no more tricks. {left} {'is' if left == 1 else 'are'} left. "
                    "Which card do you play?")
        else:
            wanted = ({1: "the last trick", 2: "both tricks left"}.get(left, f"all {left} tricks left") if need == left
                      else f"{need} of the {left} tricks left")
            goal = f"You bid {bids[0]} and need {wanted}. Which card do you play?"
    # The bid is beyond reach, so how often a card makes it says nothing.
    lost = kind == "card" and (need < 0 or need > len(hand))

    seen = set(hand) | {c for t in tricks for _, c in t} | ({trump} if trump else set())
    deck_ranks = RANKS[13 - 2 * n:]
    unseen = {suit: [r for r in reversed(deck_ranks) if r + suit not in seen] for suit in SUITS}

    if chosen["title"] != situation["title"]:
        fail(f"situation {number}: the measurement calls it {chosen['title']!r}, reviewed.txt {situation['title']!r}")
    if set(chosen["choices"]) != set(situation["labels"]) or set(referee) != set(situation["labels"]):
        fail(f"situation {number}: the choices differ between reviewed.txt, the referee and the measurement")

    choices = []
    for choice in chosen["choices"]:
        index = chosen["choices"].index(choice)
        tries = {level: chosen[level][index] for level in LEVELS}
        total = {level: sum(chosen[level]) for level in LEVELS}
        makes = None if lost else referee[choice]["makes"]
        choices.append({
            "c": choice,
            "l": situation["labels"][choice],
            "makes": makes,
            "makesText": None if makes is None else percent(makes),
            "points": referee[choice]["points"],
            "pointsText": signed(referee[choice]["points"]),
            "why": referee[choice]["reason"],
            "levels": [int(rounded(Decimal(100 * tries[level]) / total[level])) for level in LEVELS],
            "counts": [tries[level] for level in LEVELS],
        })
    # Best first, as a reader compares them.
    choices.sort(key=lambda c: (-c["l"], -c["points"]))

    return {"n": number, "title": situation["title"], "kind": kind, "players": n, "cards": cards, "trump": trump,
            "opener": opener, "bids": bids, "bidOrder": bid_order, "past": past, "current": [[s, c] for s, c in current],
            "leader": leader, "won": won, "hand": hand, "goal": goal, "unseen": unseen, "choices": choices,
            "tries": sum(chosen["Alpha"])}


def shares(data):
    """Each level's share of choices with each label, over the whole list."""
    result = {}
    for i, level in enumerate(LEVELS):
        counts = [0] * len(LABELS)
        for situation in data:
            for choice in situation["choices"]:
                counts[choice["l"]] += choice["counts"][i]
        total = sum(counts)
        result[level] = [f"{rounded(Decimal(100 * c) / total, 1)}%" for c in counts]
    return result


def anchor(situation):
    """GitHub's anchor for a situation's heading in the Markdown."""
    text = f"{situation['n']}. {situation['title']}".lower()
    return re.sub(r"[^\w\- ]", "", text).replace(" ", "-")


def rounded(value, places=0):
    """Halves rounded away from zero. Both files show text made from this, so they can't disagree."""
    return Decimal(str(value)).quantize(Decimal(1).scaleb(-places), rounding=ROUND_HALF_UP)


def percent(value):
    """Whole percent, with one decimal near 0 and 100, so only a certain result reads as 0% or 100%."""
    return f"{rounded(value, 1 if 0 < value < 1 or 99.5 <= value < 100 else 0)}%"


def signed(value):
    """Points with their sign, and none on a value that rounds to zero."""
    text = rounded(value, 1)
    return "0.0" if text == 0 else f"{'+' if text > 0 else '−'}{abs(text)}"


def markdown(data, totals):
    as_of = f"engine {MEASURED['version']}, measured on {MEASURED['date']} ({MEASUREMENT.name})"
    lines = [
        "<!-- Written by tools/situations.py from tests/reckoner_check/reviewed.txt, referee.txt and a",
        "     reckoner_check result. Edit those and run the script; don't edit this file. -->",
        "",
        "# The reviewed situations",
        "",
        f"These are the {len(data)} situations `reckoner_check` uses to judge the Reckoner: one decision each, a bid or a",
        "card, with every legal choice labelled from clearly wrong to clearly correct. A person checked every label.",
        "[index.html](index.html) shows the same situations with the table drawn; open it in a browser from a checkout.",
        "",
        "For each choice:",
        "",
        "- **Label**: what [the measurements' README](../reckoner-measurements/README.md#the-labels) says it means.",
        "- **Makes the bid** and **Average points**: what the referee measured when the labels were made, playing the",
        "  choice to the end of the round 4,500 times. They don't change with the engine. Where the bid can no longer be",
        "  made, only the points count.",
        "- **Why**: for a clearly correct or clearly wrong choice, the reason it is certain, where a proof gives one.",
        f"- **Alpha** to **Delta**: how often each level chose it, in {data[0]['tries']} tries.",
        "",
        "> **Keep the levels' columns up to date.**",
        f"> They are from {as_of}.",
        "> After a change to the Reckoner, measure it, point `MEASUREMENT` and `MEASURED` in `tools/situations.py` at the",
        "> new result, and run the script. A change to `reviewed.txt` needs a new measurement too, and a new situation",
        "> also needs its referee lines added to [referee.txt](referee.txt) by hand: the referee isn't in this repository.",
        "",
        "## How each level chooses on this list",
        "",
        "| Level | " + " | ".join(label.capitalize() for label in LABELS) + " |",
        "|---|" + "---:|" * len(LABELS),
    ]
    for level in LEVELS:
        lines.append(f"| {level} | " + " | ".join(totals[level]) + " |")
    lines += ["", "## The situations", "", "| # | Situation | Decision | Players | Cards |", "|---:|---|---|---:|---:|"]
    for s in data:
        lines.append(f"| {s['n']} | [{s['title']}](#{anchor(s)}) | {s['kind']} | {s['players']} | {s['cards']} |")
    for s in data:
        lines += ["", f"### {s['n']}. {s['title']}", ""]
        trump = f"trump {card_text(s['trump'])}" if s["trump"] else "no trump: the whole deck is dealt"
        lines.append(f"- {s['players']} players, {s['cards']} card{'s' if s['cards'] > 1 else ''} each, {trump}. "
                     f"{NAMES[s['opener']]} bid first.")
        if s["bidOrder"]:
            lines.append("- Bids: " + ", ".join(f"{NAMES[seat]} {s['bids'][seat]}" for seat in s["bidOrder"]) + ".")
        for i, trick in enumerate(s["past"], 1):
            played = ", ".join(f"{NAMES[seat]} {card_text(c)}" for seat, c in trick["cards"])
            lines.append(f"- Trick {i}: {played}. {NAMES[trick['winner']]} won.")
        if s["kind"] == "card":
            played = ", ".join(f"{NAMES[seat]} {card_text(c)}" for seat, c in s["current"])
            lines.append(f"- This trick: {played + ', then you' if played else 'you lead'}.")
        lines += [f"- Your hand: {' '.join(card_text(c) for c in s['hand'])}.", "", f"**{s['goal']}**", "",
                  "| Choice | Label | Makes the bid | Average points | Why | " + " | ".join(LEVELS) + " |",
                  "|---|---|---:|---:|---|" + "---:|" * len(LEVELS)]
        for c in s["choices"]:
            makes = c["makesText"] or ""
            levels = " | ".join(f"{v}%" if v else "" for v in c["levels"])
            lines.append(f"| {choice_text(c['c'])} | {LABELS[c['l']].capitalize()} | {makes} | {c['pointsText']} | "
                         f"{c['why']} | {levels} |")
    return "\n".join(lines) + "\n"


def html(data, totals):
    page = TEMPLATE.read_text(encoding="utf-8")
    payload = {"situations": data, "totals": totals, "measured": {**MEASURED, "file": MEASUREMENT.name}}
    text = json.dumps(payload, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    marker = "const DATA=/*DATA*/null;"
    note = re.compile(r"<!-- The template of .*? -->")
    if page.count(marker) != 1 or len(note.findall(page)) != 1:
        fail(f"{TEMPLATE.name} needs exactly one line {marker} and one comment '<!-- The template of ... -->'")
    written = ("<!-- Written by tools/situations.py from tools/situations_page.html, tests/reckoner_check/reviewed.txt,\n"
               "     referee.txt and a reckoner_check result. Edit those and run the script; don't edit this file. -->")
    return note.sub(lambda _: written, page).replace(marker, f"const DATA={text};")


def main():
    referee = read_referee()
    chosen = read_measurement()
    reviewed = read_reviewed()
    for name, numbers in (("referee.txt", referee), (MEASUREMENT.name, chosen)):
        extra = sorted(set(numbers) - {situation["n"] for situation in reviewed})
        if extra:
            fail(f"{name} has situations reviewed.txt doesn't: {', '.join(map(str, extra))}")
    data = []
    for situation in reviewed:
        number = situation["n"]
        if number not in referee or number not in chosen:
            fail(f"situation {number} is missing from {'referee.txt' if number not in referee else MEASUREMENT.name}")
        data.append(build(situation, referee[number], chosen[number]))
    totals = shares(data)
    outputs = {OUT / "README.md": markdown(data, totals), OUT / "index.html": html(data, totals)}

    if sys.argv[1:] == ["--check"]:
        stale = [path for path, text in outputs.items()
                 if not path.exists() or path.read_text(encoding="utf-8") != text]
        if stale:
            fail("out of date: " + ", ".join(str(p.relative_to(ROOT)) for p in stale)
                 + ". Run python3 tools/situations.py and commit the result.")
        print(f"{len(data)} situations, both files up to date")
        return
    if sys.argv[1:]:
        fail("the only option is --check")
    for path, text in outputs.items():
        path.write_text(text, encoding="utf-8")
    print(f"{len(data)} situations written to {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
