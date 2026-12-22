"""Fit all forecast coefficients on A15 only, with one weight per start."""

import argparse
import json
from collections import Counter, defaultdict
from multiprocessing import Pool
from pathlib import Path
from time import process_time_ns

from a15_founder import check, table
from a15_founder_native import digest, read
from a15_temporal import MODES, dot, ridge
from a15_temporal_actions import features
from t16_founder_cycles import decorate

TRAIN = "larch3-A15-B15.PsYgo0iE/founder"
PILOT = "larch3-strassen-xxxii.VBfCioi4/pilots/temporal_pilot.py"
PINS = ("72e094b17c3b94d5bc55ec62544befbaba1bd993a6a395ac484b3ec8af775e60",
        "b5eeaac1e0553ef7549805602876e08a5c2f567dd129b3bfdbfb85441823b305",
        "8e80fc211c3f0e64c8ccb2cda848ba8e351df6a9fd6803b763d3ef6927889383")
CONTROL = ("degree", "cycles", "both", "shuffle")
EXTRA = (*MODES, *CONTROL)
FIELDS = "a b cut_b graft_b after_ab disjoint profiles splits removed added key".split()


def inputs(root, training=False):
    paid = root if training else root / "paid"
    if training:
        check(tuple(digest(root / n) for n in ("starts.tsv", "actions.tsv", "orders.tsv")) == PINS,
              "foreign training data")
    starts = {s["start"]: s for s in read(root / "starts.tsv")}
    acts, orders, gains = defaultdict(list), defaultdict(dict), defaultdict(dict)
    counts = Counter()
    for r in read(paid / "actions.tsv"):
        acts[r["start"]].append(r)
    for r in read(paid / "orders.tsv"):
        n = r["start"]
        counts[n] += 1
        check(training or not {"prices", "ties", "best_ab", "winner"}.intersection(r), "unsealed outcome")
        if not r["after_ab"]:
            continue
        key = int(r["a"]), int(r["b"])
        check(key not in orders[n], "duplicate pair")
        orders[n][key] = {k: r[k] for k in FIELDS}
        if training:
            gains[n][key] = int(r["best_ab"])
    for n, s in starts.items():
        check(counts[n] == 414 and [int(r["id"]) for r in acts[n]] == list(range(24)), "menu")
        yield n, s, acts[n], orders[n], gains[n]


def feature_rows(case):
    name, start, acts, paid, outcomes = case
    begin = process_time_ns()
    rows, floor = features(start, acts, list(paid.values()), "pair")
    mid = process_time_ns()
    persistence = decorate(rows)
    end = process_time_ns()
    return (name, rows, floor, [max(0, floor - outcomes[p]) for p in rows] if outcomes else [],
            [name, len(rows), sum(any(r["cycles"]) for r in rows.values()), len(persistence),
             sum(rank > 0 for _, _, _, rank in persistence), mid - begin, end - mid])


FEATURE_STATS = "start legal nonzero transitions positive spectral_ns graph_ns"


def main(root, out, jobs):
    check(digest(root / PILOT) == "5fe46a6d1f614e6b83e2097c5a033219575cf0b178a68459669b69942a4ccf01",
          "changed pilot")
    with Pool(jobs) as pool:
        data = pool.map(feature_rows, list(inputs(root / TRAIN, True)))
    stats = [row[-1] for row in data]
    check(len(data) == 105 and sum(x[1] for x in stats) == 30948 and sum(x[2] for x in stats) == 132,
          "historical regression")
    check(sum(x[3] for x in stats) == 315 and not any(x[4] for x in stats), "persistence regression")
    table(out / "training-work.tsv", FEATURE_STATS, stats)
    train = [r for _, menu, _, _, _ in data for r in menu.values()]
    response = [y for _, _, _, labels, _ in data for y in labels]
    groups = [n for n, rows, _, _, _ in data for _ in rows]
    check(sum(response) == 84, "wrong labels")
    weights = {}
    elapsed = []
    for mode in ("direct", *EXTRA):
        time = process_time_ns()
        x = [r[mode] for r in train]
        weights[mode] = ridge(x, response, groups)
        if mode == "direct":
            response = [y - dot(r, weights["direct"]) for y, r in zip(response, x, strict=True)]
        elapsed.append([mode, len(x[0]), process_time_ns() - time])
    table(out / "training-fit.tsv", "policy columns cpu_ns", elapsed)
    (out / "weights.json").write_text(json.dumps(weights, indent=2) + "\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--jobs", default=3, type=int)
    args = p.parse_args()
    main(args.source, args.out, args.jobs)
