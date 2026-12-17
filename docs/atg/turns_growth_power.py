"""Audit exact incremental exclusions that need more than the first cycle."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import require
from turns_branch import load
from turns_growth_check import verify
from turns_growth_picks import emit


def select(hits, gap, slack):
    left, right, rank = hits[:, :3].T
    delta = gap[left] + gap[right]
    hit = (delta < rank[:, None]) & (delta > 0)
    margin = rank - slack[left] - slack[right]
    ids = {}
    for i in np.flatnonzero(hit.any(axis=1)):
        mask = np.packbits(hit[i]).tobytes()
        if mask not in ids or margin[i] > margin[ids[mask]]:
            ids[mask] = int(i)
    print(
        "positive-slack",
        len(ids),
        hit.any(axis=0).sum(),
        hit.any(axis=1).sum(),
        flush=True,
    )
    return list(ids.values())


def run(a):
    b, _ = load(a.start)
    d = np.load(a.scan)
    hits, gap, slack, ids = (d[k] for k in ("hits", "gap", "slack", "ids"))
    chosen = select(hits, gap, slack)
    pairs = {}
    for i in chosen:
        l, r, rank = map(int, hits[i, :3])
        require(rank >= 2, "rank")
        pairs[tuple(sorted((int(ids[l]), int(ids[r]))))] = rank
    verify(a.binary, a.source, a.out, emit(pairs, b))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["start", "scan", "source", "binary", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
