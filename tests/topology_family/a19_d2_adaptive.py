#!/usr/bin/env python3
"""Compare every assignment of first-high thresholds on a fixed A18 schedule."""
import argparse
from collections import Counter
from itertools import product
import json
from pathlib import Path

from a15_d2_report import table
from a19_d2 import check, records
from a19_d2_low import marked


def suffix(arms, base, tail):
    # The all-high continuation depends only on the threshold. Compare
    # a backward recurrence against every full assignment of thresholds.
    base_cost = {t: (tail[t, 0], "") for t in range(base, base+2*sum(k for k, _ in arms)+1)}
    for size, masses in reversed(arms):
        base_cost = {t: min((sum(values[:h-1])+base_cost[t+size*(h-2)][0],
                            str(h)+base_cost[t+size*(h-2)][1]) for h in (2, 3, 4))
                     for t, values in masses.items()}
    choices = []
    for thresholds in product((2, 3, 4), repeat=len(arms)):
        total, t = 0, base
        for h, (size, masses) in zip(thresholds, arms):
            total += sum(masses[t][:h-1])
            t += size*(h-2)
        choices.append((total+tail[t, 0], "".join(map(str, thresholds))))
    check(base_cost[base] == min(choices), "disagreeing schedules")
    return choices


def plans(row, label, low, expected=5, trace=True):
    parts = dict(row["parts"])
    events = {x: Counter(dict(v)) for x, v in row["events"]}
    opts = {s: cuts for s, m, cuts in row["probes"]}
    arms = []
    base = row["target"]
    for item in label["stages"]:
        box, stage, site, target = item["row"][:4]
        current = item["remove"]
        # Dropping paid cuts here permits the same lookup table on
        # every earlier high path with the same credit threshold.
        original = marked(row, events, target, *item["mark"], set())
        if not current:
            break
        for s in current:
            for cut in opts[s]:
                owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                events[owner][cut] -= 1
                if not events[owner][cut]:
                    del events[owner][cut]
        size = len(current)
        removed = marked(row, events, target+size, *item["mark"], set())
        check(not any(j == 0 and v for (t, j), v in original.items()), "empty mark")

        def count(data, t, j):
            return sum(v for (x, y), v in data.items() if y == j and x >= t)

        masses = {t: [count(original, t, 1), count(removed, t, 2), count(removed, t+size, 3)]
                  for t in range(base, target+1)}
        if box == 3:
            for j, v in enumerate(masses[target], 1):
                check(v >= low[box, stage, j], "paid branch should be a subset")
        arms.append((size, masses))
        if trace:
            print(box, stage, target, *masses[target], flush=True)
    check(len(arms) == expected and not current, "changed A18 order")
    tail = Counter({(t, 0): sum(v for (x, y), v in original.items() if not y and x >= t)
                    for t in range(base, target+1)})
    return suffix(arms, base, tail)


def adaptive(path):
    inputs = json.loads((path/"anchors.json").read_text())
    low = {(int(r["box"]), int(r["stage"]), int(r["score"])): int(r["upper"])
           for r in records(path/"d2-low.tsv")}
    results = []
    for name in ("3", "5"):
        row = inputs[name]
        label = json.loads((path/"oracle"/(name+".json")).read_text())
        box = int(name)
        choices = plans(row, label, low)
        print(box, "best", min(choices), flush=True)
        results.extend([box, h, total] for total, h in sorted(choices))
    table(path/"d2-adaptive.tsv", "box high_thresholds upper", results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    adaptive(args.run)
