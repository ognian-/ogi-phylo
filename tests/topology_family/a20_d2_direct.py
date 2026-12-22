#!/usr/bin/env python3
"""Independent signed recalculation of the chosen paths, including every threshold."""
import argparse
from collections import Counter
import json
from pathlib import Path

from a15_d2_report import table
from a19_d2_low import marked
from a20_d2 import check, ledger


def direct(row, stages, order):
    """Use a separate chart after credit removal, unlike the native shortcut."""
    parts = dict(row["parts"])
    events = {x: Counter(dict(v)) for x, v in row["events"]}
    options = {s: cuts for s, m, cuts in row["probes"]}
    base = cap = row["target"]
    mask = 0
    for j in order:
        item = stages[j-1]
        m = len(item["remove"])
        original = marked(row, events, cap, *item["mark"], set())
        for s in item["remove"]:
            for cut in options[s]:
                owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                events[owner][cut] -= 1
                check(events[owner][cut] >= 0, "missing removed credit")
                if not events[owner][cut]:
                    del events[owner][cut]
        after = marked(row, events, cap+m, *item["mark"], set())
        for t in range(base, cap+1):
            def mass(distribution, threshold, score):
                return sum(v for (u, k), v in distribution.items() if u >= threshold and k == score)

            for score in (2, 3):
                check(mass(original, t, score) == mass(after, t, score), "credit survived at high score")
            yield mask, j, t, 0, mass(original, t, 1), mass(after, t, 2), mass(after, t+m, 3)
        mask |= 1 << (j-1)
        cap += 2*m
    tail = marked(row, events, cap, 0, 0, 0, set())
    for t in range(base, cap+1):
        yield mask, 0, t, sum(v for (u, k), v in tail.items() if u >= t), 0, 0, 0


def main(run, prior):
    schedules = ledger(run/"all/thresholds-schedules.tsv", ["box", "reorder"])
    paths = ledger(run/"all/thresholds-paths.tsv", ["box", "prefix", "stage", "target"])
    inputs = json.loads((prior/"anchors.json").read_text())
    output = []
    for b in (3, 5):
        row = inputs[str(b)]
        stages = json.loads((prior/"oracle"/(str(b)+".json")).read_text())["stages"]
        order = tuple(map(int, schedules[b, 1]["order"]))
        check(sorted(order) == list(range(1, len(stages))), "invalid path")
        for result in direct(row, stages, order):
            key = b, *result[:3]
            check([b, *result] == list(map(int, paths[key].values())), "changed direct bin")
            output.append([b, *result])
        print("verified independent before/after credit transforms", b, order, flush=True)
    table(run/"d2-direct.tsv", "box prefix stage target tail one two three", output)
    print("verified", len(output), "transfer rows on chosen orders")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    main(args.run, args.data/"larch3-A19-B19.eMcgLgLA/d2")
