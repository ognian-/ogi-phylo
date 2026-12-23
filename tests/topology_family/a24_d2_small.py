#!/usr/bin/env python3
"""Check all short chain profiles and named trees under multiple grant policies."""
import argparse
from collections import Counter
from itertools import combinations_with_replacement
from pathlib import Path
import subprocess

from a19_d2_small import all_trees, literal
from a24_d2 import PALETTE, check, invoke, text


def masks(labels):
    return [tuple(sum(1 << i for i, t in enumerate(labels) if PALETTE[t][j] == k)
                  for k in (1, 2)) for j in range(3)]


def profiles(tool):
    labels = [v for n in range(1, 6) for v in combinations_with_replacement(range(10), n)]
    codes = [sum(1 << (8*j if j < 4 else 32+4*(j-4)) for j in v) for v in labels]
    request = str(len(codes))+" "+" ".join(map(str, codes))+"\n"
    child = subprocess.run([tool, "--profiles"], input=request, capture_output=True, text=True)
    check(child.returncode == 0, "chain profile driver failed "+child.stderr)
    calculated = {c: Counter() for c in codes}
    for line in child.stdout.splitlines():
        c, root, i, j, k, v = map(int, line.split())
        index = root, i, j, k
        check(v > 0 and index not in calculated[c], "invalid chain root cell")
        calculated[c][index] = v
    trees = {n: list(all_trees((1 << n)-1, set())) for n in range(1, 6)}
    for v, c in zip(labels, codes):
        exact = Counter()
        marks = masks(v)
        for t in trees[len(v)]:
            scores, states = [], []
            for l, r in marks:
                score, root, _ = literal(t, l, r, set())
                scores.append(score)
                states.append(root)
            exact[PALETTE.index(tuple(states)), *scores] += 1
        check(exact == calculated[c], f"wrong chain profile {v}")
    print("verified", len(codes), "chain profiles and", len(child.stdout.splitlines()), "root bins")


def named(tool):
    events = [(3, 0, 2), (12, 0, 1), (96, 0, 1), (7, 3, 0), (56, 0, 3),
              (15, 2, 1), (71, 1, 0), (95, 3, 0)]
    samples = [(0, 1, 3, 2, 1, 3, 0, 2), (7, 3, 0, 2, 1, 1, 8, 3),
               (2, 4, 6, 9, 0, 1, 5, 3)]
    trees = list(all_trees(127, set()))
    check(len(trees) == 10395, "missing named trees")
    charts = 0
    for labels in samples:
        marks = masks(labels[:-1])
        values = Counter()
        for t in trees:
            scores, cuts = [], set()
            for j, (l, r) in enumerate(marks):
                cost, root, _ = literal(t, l, r, cuts)
                scores.append(cost + (not root & PALETTE[labels[-1]][j]))
            sites = count = 0
            for cut, repeated, single in events:
                if cut in cuts:
                    sites |= repeated
                    count += single
            values[count+sites.bit_count(), *scores] += 1
        for weights in ((1, 1, 4), (2, 1, 3)):
            for budget in (0, 1, 2):
                for cap in (2, 12):
                    target = Counter()
                    for (t, *s), v in values.items():
                        if sum(w*max(0, i-2) for w, i in zip(weights, s)) <= budget:
                            target[min(t, cap), *s] += v
                    for prune in (True, False):
                        result, _ = invoke(tool, text(labels, events, weights, budget, cap, prune))
                        check(result == target, f"wrong named count {labels} H={budget}")
                        charts += 1
    print("verified", charts, "price and pruning variants on three panels of 10395 trees")
    request = text(labels, events, (1, 1, 4), 0, 12)
    cases = [request+"x", text(labels, events, (1, 1, 4), 3, 12),
             text(labels, events, (1, 1, 2), 2, 12), text(labels, events, (0, 1, 4), 0, 12),
             text([4]*6, [], (1, 1, 4), 0, 0), text([10, 0], [], (1, 1, 4), 0, 0),
             text(labels, events, (1, 1, 4), 0, 12, limit=1),
             text(labels, events, (1, 1, 4), 0, 12, mib=1),
             text(labels, [(3, 1, 0), (12, 1, 0)], (1, 1, 4), 0, 1)]
    for raw in cases:
        bad = subprocess.run([tool, "--chart"], input=raw, capture_output=True, text=True)
        check(bad.returncode == 1 and not bad.stdout, "accepted invalid chain request")
    print("verified", len(cases), "rejections")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    exe = p.parse_args().tool.resolve()
    subprocess.run([exe], check=True)
    profiles(exe)
    named(exe)
