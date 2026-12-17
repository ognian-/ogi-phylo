"""Run full clade compatibility on targets left open by the fast screen."""

import argparse
import json
from pathlib import Path

import numpy as np
from horizons_branch_roster import domain
from horizons_signal_run import evaluate
from horizons_signal_setup import BEFORE, sources
from repairs_signal import digest, require
from reversals_growth_paths import prepare, probe


def run(root, offset, stride, rest=False):
    d = root / "signal"
    old = root.parent / BEFORE
    gate = np.loadtxt(d / "all.gate", dtype=int)
    raw, base, _x, keys = sources(root)
    panel = json.loads((root / "branch/nearest5.json").read_text())
    require(digest(d / "anchors.json") == panel["anchors"], "panel")
    basis = (
        [i for i in range(len(gate)) if i not in set(panel["broad"])]
        if rest
        else panel["broad"]
    )
    ids = [i for i in basis if gate[i, 0] == 0][offset::stride]
    values = domain(old / "branch")[ids, :667] + base
    M, W = prepare(keys, raw)
    labels, _ = probe(old / "growth/paths.so", M, W, values, [[0, 1]], raw, True)
    for goal, cap, p in zip(ids, values, labels, strict=True):
        groups = np.array([len(np.unique(s)) for s in p])
        color = np.where((groups == cap + 1)[:, None], p, raw)
        path = d / f"defer-{goal}.in"
        np.savetxt(path, np.column_stack([cap, p, color, raw]), fmt="%d")
        evaluate(d, f"defer-{goal}", True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("--offset", type=int, default=0)
    cli.add_argument("--stride", type=int, default=1)
    cli.add_argument("--rest", action="store_true")
    args = cli.parse_args()
    run(args.root, args.offset, args.stride, args.rest)
