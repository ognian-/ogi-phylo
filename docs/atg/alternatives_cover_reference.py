"""Cross-check a single open d10 referral without packed states or pruning."""

import argparse
import itertools
from pathlib import Path

import active_parity as ap
import construct_records_bank as banks
import numpy as np
import reach_records as rr
from memory_parity_merge import require
from scipy.sparse.csgraph import connected_components

SITES = [
    0,
    10,
    38,
    65,
    130,
    155,
    169,
    173,
    303,
    320,
    371,
    410,
    413,
    438,
    457,
    498,
    517,
    527,
    542,
    548,
    587,
    602,
    611,
    614,
    620,
    632,
    643,
    651,
]


def subsets(groups):
    for k in range(1, len(groups) + 1):
        for part in itertools.combinations(sorted(groups), k):
            yield frozenset(part)


def evaluate(raw):
    words = np.unique(raw[SITES].T, axis=0)
    n = len(words)
    _, labels = connected_components(
        (words[:, None] != words).sum(axis=2) == 1, directed=False
    )
    require(sorted(np.bincount(labels)) == [1] * 7 + [87], "unexpected d10 support")
    groups = frozenset(map(int, labels))
    cost = {}
    total = 0
    for part in subsets(groups):
        k = len(part)
        if k == 1:
            cost[part] = 0
            continue
        split = min(
            (
                cost[left | {j}] + cost[part - left]
                for j in part
                for left in subsets(part - {j})
                if len(left) < k - 1
            ),
            default=1000,
        )
        # One word per leaf component. Check every possible choice. The
        # singleton floor and longest distance are valid independently.
        product = list(
            itertools.product(*(np.flatnonzero(labels == j) for j in sorted(part)))
        )
        total += len(product)
        x = words[np.array(product)]
        length = (np.diff(np.sort(x, axis=1), axis=1) != 0).sum(axis=(1, 2))
        diameter = (x[:, :, None] != x[:, None]).sum(axis=3).max(axis=(1, 2))
        leaf = int(np.maximum(length - k + 1, diameter - 1).min())
        cost[part] = min(split, leaf)
    baseline = int(raw[SITES].max(axis=1).sum())
    print(
        "component sizes",
        np.bincount(labels).tolist(),
        "attachment cases",
        total,
        "split",
        split,
        "leaf",
        leaf,
        "floor",
        n - 1 + cost[groups],
        "baseline",
        baseline,
        "debit",
        n - 1 + cost[groups] - baseline,
    )
    require(
        (n, total, split, leaf, baseline) == (94, 11169, 10, 10, 39),
        "unexpected reference chart",
    )
    return n - 1 + cost[groups] - baseline


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("results", type=Path)
    cli.add_argument("panel", type=Path)
    a = cli.parse_args()
    states = np.array(
        rr.columns(*rr.data(ap.inputs(a.results) / "source.pb")), dtype=np.uint8
    )
    debit = evaluate(states)
    pts = banks.decode(a.panel.read_bytes(), b"POINTS2")
    print("would miss", sum(pts[:, SITES].sum(axis=1) < debit))
