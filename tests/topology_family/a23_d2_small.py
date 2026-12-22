#!/usr/bin/env python3
"""Compare paid histograms with literal named trees under multiple exterior colors."""
import argparse
from collections import Counter
from itertools import product
from pathlib import Path
from random import Random
import subprocess

from a19_d2_small import all_trees, literal
from a21_joint_profiles import STATES
from a23_d2 import check, invoke, text


def project(values, budget, a, b, cap, full=False):
    want = Counter()
    for (c, x, y), v in values.items():
        p = a*max(0, x-2) + b*max(0, y-2)
        if p <= budget:
            i, j = (x, y) if full else (min(2, x), min(2, y))
            want[min(cap, c), i, j, p] += v
    return want


def named(trees, labels, events, require=()):
    exact = Counter()
    n = len(labels)-1
    marks = [tuple(sum(1 << i for i in range(n) if STATES[labels[i]][j] == k) for k in (1, 2))
             for j in (0, 1)]
    for tree in trees:
        cuts, scores = set(), []
        for j, (l, r) in enumerate(marks):
            cost, state, _ = literal(tree, l, r, cuts)
            scores.append(cost+(not state & STATES[labels[-1]][j]))
        if not all(cuts & group for group in require):
            continue
        repeated = single = 0
        for cut, bitmask, count in events:
            if cut in cuts:
                repeated |= bitmask
                single += count
        exact[single+repeated.bit_count(), *scores] += 1
    return exact


def shifts(tool, trees, labels, events):
    # G_B counts total credit after shifting it by one for each newly
    # satisfied grant in B. Take subset differences, then divide by z-1
    # once per required grant. The credit cap must not pool the tail.
    groups = [{3, 7, 15}, {7, 71, 95}, {56, 96, 112}]
    cap = 20
    charts = {}
    for mask in range(1 << len(groups)):
        added = {cut: (v, s) for cut, v, s in events}
        for j, cuts in enumerate(groups):
            if mask >> j & 1:
                for cut in cuts:
                    v, s = added.get(cut, (0, 0))
                    added[cut] = v | (4 << j), s
        cuts = sorted(((cut, v, s) for cut, (v, s) in added.items()),
                      key=lambda x: (x[0].bit_count(), x[0]))
        charts[mask], _ = invoke(tool, text(labels, cuts, 1, 1, 4, cap, 1), forced=True)
    for mask in charts:
        difference = Counter()
        for subset, values in charts.items():
            if subset & ~mask:
                continue
            sign = (-1)**(mask ^ subset).bit_count()
            for k, v in values.items():
                difference[k] += sign*v
        for _ in range(mask.bit_count()):
            quotient = Counter()
            for rest in {k[1:] for k in difference}:
                value = 0
                for c in range(cap+1):
                    value -= difference[c, *rest]
                    if value:
                        quotient[c, *rest] = value
                check(value == 0, "inexact shift division")
            difference = quotient
        required = [g for j, g in enumerate(groups) if mask >> j & 1]
        exact = project(named(trees, labels, events, required), 4, 1, 1, cap)
        check(exact and difference == exact, "incorrect conditional histogram")
    print("verified", len(charts), "conditional histograms after at most three grant shifts")


def checks(tool):
    n = 7
    full = (1 << n)-1
    trees = list(all_trees(full, set()))
    check(len(trees) == 10395, "incomplete named panel")
    rng = Random(23)
    samples = [[3, 3, 3, 4, 4, 4, 5, 5], [3, 4, 3, 4, 3, 4, 3, 4],
               [2, 1, 0, 3, 4, 3, 4, 5], [3, 3, 5, 5, 4, 4, 2, 1],
               [5, 3, 4, 5, 2, 3, 3, 4], [3, 4, 5, 4, 3, 4, 5, 4]]
    samples.extend([[rng.randrange(6) for i in range(n)]+[exterior] for exterior in range(6)])
    jobs = 0
    merged = 0
    # 7 and 71 share the first site. 7 and 15 share the second site.
    # Repeated credits may also reach a shared ancestor simultaneously.
    events = [(3, 0, 2), (12, 0, 1), (96, 0, 1), (7, 3, 0), (56, 0, 3),
              (15, 2, 1), (71, 1, 0), (95, 3, 0)]
    for j, labels in enumerate(samples):
        values = named(trees, labels, events)
        settings = [(1, 1, 0, 12), (1, 1, 3, 2), (1, 1, 4, 10), (1, 2, 3, 0),
                    (2, 1, 3, 15), (3, 4, 8, 11), (4, 4, 15, 255)]
        if j == 0:
            settings.extend((1, 1, h, cap) for h, cap in product((1, 2), (0, 4, 10)))
        for a, b, budget, cap in settings:
            axes = project(values, budget, a, b, cap, True)
            want = project(values, budget, a, b, cap)
            merged += len(axes)-len(want)
            for ref, forced, prune in ((True, False, 1), (False, False, 0),
                                       (False, False, 1), (False, True, 1)):
                raw = text(labels, events, a, b, budget, cap, prune)
                got, _ = invoke(tool, raw, ref, forced)
                check((axes if ref else want) == got, f"literal disagreement panel {j}")
                jobs += 1
    check(merged > 0, "missing score collision")
    print("verified", jobs, "charts on", len(samples), "panels of", len(trees),
          "named trees,", merged, "merged output cells")
    shifts(tool, trees, samples[0], events)
    controls = [
        ("--compressed", text(labels, events, 0, 1, 3, 6, 1), "unsupported joint price"),
        ("--compressed", text(labels, events, 1, 0, 3, 6, 1), "unsupported joint price"),
        ("--compressed", text(labels, events, 7, 7, 16, 6, 1), "unsupported joint price"),
        ("--forced", text(labels, events, 1, 1, 3, 6, 0), "unsupported joint price"),
        ("--compressed", text(labels, events, 1, 1, 5, 6, 1), "unsupported joint chart dimensions"),
        ("--compressed", text(labels, events, 1, 1, 3, 6, 1, limit=1), "work limit"),
        ("--full", text(labels, events, 1, 1, 3, 6, 1, mib=1), "owned-memory budget exceeded"),
        ("--forced", text(labels, [(3, 1, 0), (12, 1, 0)], 1, 1, 3, 6, 1),
         "disjoint joint credits"),
    ]
    for mode, raw, reason in controls:
        bad = subprocess.run([tool, mode], input=raw, capture_output=True, text=True)
        check(bad.returncode == 1 and not bad.stdout and reason in bad.stderr,
              "failed to reject "+reason)
    print("verified", len(controls), "rejections without a reported histogram")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    exe = p.parse_args().tool.resolve()
    subprocess.run([exe], check=True)
    checks(exe)
