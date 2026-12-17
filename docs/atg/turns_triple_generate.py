"""Reproduce the deeper pricing scan. Cache candidate supports, including pair controls."""

import argparse
import json
from collections import Counter
from pathlib import Path

import active_parity as ap
import cursors_cover_triples as trial
import numpy as np
from construct_records import require
from cursors_dual_search import expand
from turns_branch import load


def save(out, sites, excess, rank, best):
    def row(keys, bonus):
        return [[sites[i] for i in keys], [excess[i] for i in keys], bonus]

    anchors = [row([k], 0) for k in sorted({i for t in rank for i in t})]
    pairs = [row(k, r) for k, r in rank.items() if r]
    triples = [row([i, j, k], r) for _, i, j, k, r, _ in best]
    for name, pool in [
        ("anchors", anchors),
        ("pairs", pairs),
        ("initial", triples),
        ("ranks", best),
    ]:
        path = out / f"{name}.json"
        data = json.dumps(pool)
        if path.exists():
            require(path.read_text() == data, f"changed {name}")
        else:
            path.write_text(data)
    print(
        "triple margins over rounded pairs",
        Counter(
            (v > 1e-6, r - max(max(p), (sum(p) + 1) // 2)) for v, _, _, _, r, p in best
        ),
        flush=True,
    )


def fit(prefix, out, names, label):
    bank, data = load(prefix)
    extra = []
    for name in names:
        extra += json.loads((out / f"{name}.json").read_text())
    b = expand(
        bank, [(sorted(j for a in ss for j in a), sum(ds) + r) for ss, ds, r in extra]
    )
    stale = b.rhs - b.rows @ data["x"]
    require(max(stale[: len(bank.rhs)]) < 1e-6, "prior")
    print(
        "fit",
        prefix,
        len(bank.rhs),
        names,
        len(b.rhs),
        "old",
        b.base + data["x"][:667].sum(),
        "violations",
        sum(stale > 1e-6),
        flush=True,
    )
    active = np.r_[data["active"][data["y"] > 1e-9], np.flatnonzero(stale > 1.0e-6)]
    v, x, y, act = ap.restore(b, b.rows, b.rhs, active, trace=True)
    require(
        min(y) >= -1e-6
        and abs(v - b.base - b.rhs[act] @ y) < 1.0e-5
        and (b.rhs - b.rows @ x).max() < 1.0e-6,
        "fit",
    )
    print("fit", v, len(act), sum((act >= len(bank.rhs)) & (y > 1e-9)), flush=True)
    np.savez(out / f"{label}.npz", active=act, y=y, x=x)
    (out / f"{label}.json").write_text(json.dumps(extra))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--scan", type=Path)
    parser.add_argument("--bank", type=Path)
    parser.add_argument("--label", default="deeper-fit")
    parser.add_argument("--names", nargs="*", default=["anchors", "pairs", "initial"])
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    if args.scan:
        # Capture the exact historical scan at its refit boundary.
        trial.refit = lambda root, *payload: save(args.out, *payload)
        trial.run(args.scan, True)
    if args.bank:
        fit(args.bank, args.out, args.names, args.label)
