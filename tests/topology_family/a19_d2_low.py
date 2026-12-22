#!/usr/bin/env python3
"""Supplemental control. Use the actual induced score within each low branch."""
import argparse
from collections import Counter
import json
from pathlib import Path

from a15_d2_report import table
from a19_d2 import check, pricing, search
from a19_d2_signed import crosses, solve


def marked(row, events, target, owner, left, right, must):
    total = Counter({(0, 0): row["factor"]})
    for x, ch in row["parts"]:
        local = solve(ch, events[x], (left, right) if x == owner else (0, 0), target,
                      {y for y in must if y & x == y and y != x and not any(y & c == y for c in ch)},
                      separate=True)
        old, total = total, Counter()
        for (q, a), w in old.items():
            for (t, b), v in local.items():
                total[min(q+t, target), a+b] += v*w
    return total


def low(data, path):
    start = pricing(data)
    inputs = json.loads((path/"anchors.json").read_text())
    names = json.loads((path/"names.json").read_text())
    original = {(b, s): v for b, s, v in json.loads((path/"signed.json").read_text())}
    rows = []
    for name in ("3", "107", "4"):
        row = inputs[name]
        parts = dict(row["parts"])
        events = {x: Counter(dict(v)) for x, v in row["events"]}
        opts = {s: cuts for s, m, cuts in row["probes"]}
        label = json.loads((path/"oracle"/(name+".json")).read_text())
        assess = start(names[name])
        high = []
        for item in label["stages"]:
            box, stage, site, target = item["row"][:4]
            current = item["remove"]
            if not current:
                break
            before = None
            previous = None
            for score in range(1, 4):
                if score == 2:
                    # At least two changes preclude all one-change credits.
                    for s in current:
                        for cut in opts[s]:
                            owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                            events[owner][cut] -= 1
                            if not events[owner][cut]:
                                del events[owner][cut]
                need = target+len(current)*int(score == 3)
                maximum, literals = search(events)
                payment, added = assess(high, maximum < need, {s: score for s in current})
                required = {c for c, w, low, high_value in literals if low < need}
                must = required.union(added)
                if payment[-1] or any(crosses(x, y) for x in must for y in must):
                    counts = Counter()
                elif score == 3 and previous is not None and previous[0] == must:
                    counts = previous[1]
                else:
                    # At two changes keep the finer histogram, since the next
                    # case differs only by its credit threshold if the same
                    # clades are still compulsory.
                    cap = target+len(current) if score == 2 else need
                    total = marked(row, events, cap, *item["mark"], must)
                    if score == 2:
                        previous = must, Counter({j: total[cap, j] for j in range(4)})
                    counts = Counter({j: sum(total[t, j] for t in range(need, cap+1)) for j in range(4)})
                if score == 1:
                    check(sum(counts.values()) == original[box, stage] and not counts[0], "changed prior")
                    before = counts
                check(0 <= counts[score] <= before[score], "score condition failed")
                rows.append([box, stage, site, score, need, maximum, len(required), *payment[:3],
                             before[score], counts[score]])
                print(*rows[-1], flush=True)
            high.extend(current)
    table(path/"d2-low.tsv", "box stage site score target maximum forced firm cuts debit previous upper", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    low(args.data, args.run)
