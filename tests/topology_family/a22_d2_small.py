#!/usr/bin/env python3
"""Independent branch split recursion, literal named trees and resource controls."""
import argparse
from collections import Counter
from itertools import combinations_with_replacement, product
from pathlib import Path
import subprocess

from a19_d2_small import all_trees, literal
from a21_joint_profiles import BITS
from a21_joint_small import plain
from a22_d2 import check, encode, invoke, setup, text


def profiles(tool):
    codes = [sum(BITS[j] for j in v) for n in range(1, 9)
             for v in combinations_with_replacement(range(6), n)]
    request = str(len(codes))+" "+" ".join(map(str, codes))
    result = subprocess.run([tool, "--profiles"], input=request, capture_output=True, text=True, check=True)
    observed = {c: {} for c in codes}
    for line in result.stdout.splitlines():
        c, m, i, j, v = map(int, line.split())
        check((m, i, j) not in observed[c] and v > 0, "duplicate root profile")
        observed[c][m, i, j] = v
    for c in codes:
        check(plain(c) == observed[c], "wrong paired root count")
    print("verified", len(codes), "six-state multisets and", len(result.stdout.splitlines()),
          "nonempty rooted score and state bins")


def named(tool):
    n = 7
    full = (1 << n)-1
    ext = 2*full+1
    marks = [(7, ext ^ 71), (56, ext ^ 56)]
    groups = [(7, 71), (56,), (3,), (3,), (12,), (31, 96)]
    weights = Counter(x for group in groups for x in group)
    row = dict(parts=[(full, [1 << j for j in range(n)])],
               events=[(full, list(weights.items()))],
               probes=[(j, 0, v) for j, v in enumerate(groups)])
    source = setup(row)[full]
    labels, events = encode(source, marks)
    exact = Counter()
    nested = 0
    for tree in all_trees(full, set()):
        cuts, scores = set(), []
        for l, r in marks:
            cost, state, _ = literal(tree, l, r, cuts)
            outside = 1 if l >> n else 2 if r >> n else 3
            scores.append(cost+(not state & outside))
        nested += 7 in cuts and 71 in cuts
        credits = sum(bool(cuts.intersection(group)) for group in groups)
        exact[credits, *scores] += 1
    check(nested and sum(exact.values()) == 10395, "missing nested credit fixture")
    cases = 0
    for i, j, cap in [*product(range(1, 5), range(1, 5), [6]), (2, 1, 2), (3, 3, 0)]:
        want = Counter()
        for (c, a, b), v in exact.items():
            if a <= i and b <= j:
                want[min(c, cap), a, b] += v
        for prune in (0, 1):
            got, _ = invoke(tool, text(labels, events, i, j, cap, prune))
            check(want == got, "literal joint count disagreement")
            cases += 1
    print("verified", cases, "joint clips and pruning choices on 10395 trees,", nested, "nested")
    controls = [
        (text(labels, events, 3, 3, 6, 1, limit=1), "work limit"),
        (text(labels, events, 3, 3, 6, 1, mib=1), "owned-memory budget exceeded"),
        (text(labels, events, 7, 3, 6, 1), "unsupported joint chart dimensions"),
        (text([6]+labels[1:], events, 3, 3, 6, 1), "invalid joint terminal state"),
        (text(labels, [(3, 1, 0), (12, 1, 0)], 3, 3, 6, 1), "disjoint joint credits"),
        (text(labels, [(3, 1, 0)]*2, 3, 3, 6, 1), "duplicate joint cut"),
        (text(labels, [(7, 1, 0), (3, 1, 0)], 3, 3, 6, 1), "unsorted joint cuts"),
    ]
    for request, reason in controls:
        bad = subprocess.run([tool, "--chart"], input=request, capture_output=True, text=True)
        check(bad.returncode == 1 and not bad.stdout and reason in bad.stderr, "failed to reject "+reason)
    print("verified", len(controls), "rejections without a reported histogram")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    exe = p.parse_args().tool.resolve()
    subprocess.run([exe], check=True)
    profiles(exe)
    named(exe)
