"""Exploratory diagnosis on pairs sharing local incidence. No forecast refitting."""

import argparse
from collections import defaultdict
from itertools import combinations
from pathlib import Path
from statistics import mean

import frontier_trials as ft
import numpy as np
from construct_spectral_graph import Landscape
from frontier_actions import digest, read, require, table
from phase_refine import neighbors
from phase_tie_repair import snapshot
from reach_temporal_validate import Check, encode, unique
from survive_predict import read_rows

PLAN = "3ae027be43eda31e72809231efa908d5066b77c18f1bdd07ebb5532072e5c22a"
HORIZONS = ("arrival", "search1", "search2", "search4")
DIRECTIONS = ("best", "mass", "new_mass", "new_count", "reachable_best")
LEVELS = (
    "price",
    "split",
    "priced",
    "count",
    "inside",
    "flip",
    "outside",
    "full",
    "roots",
    "contact",
    "direct",
    "escape",
    "child",
)


def escape_features(g, t):
    """Newly opened strict gains, once per named split even under multiple paths."""
    direct = {k: gain for k, (gain, _) in g.moves(t).items()}
    dormant = {}
    best = max(direct.values(), default=0)
    top = best
    before = g.score(t)
    for u in neighbors(t):
        if g.score(u) != before:
            continue
        for k, (gain, _) in g.moves(u).items():
            top = max(top, gain)
            if k not in direct:
                dormant[k] = max(gain, dormant.get(k, 0))
    return {
        "best": best,
        "mass": sum(direct.values()),
        "new_mass": sum(dormant.values()),
        "new_count": len(dormant),
        "reachable_best": top,
        "strict_key": encode(sorted(direct.items())),
        "zero_key": encode(sorted(dormant.items())),
    }


def compute(q, check):
    root = q / "temporal"
    roster = unique(read_rows(q / "policy/roster.tsv"), "case")
    signatures = unique(read_rows(root / "fresh-signatures.tsv"), "case", "parent")
    out = []
    for r in read_rows(root / "fresh/parents.tsv"):
        case = r["case"]
        sig = signatures.pop((case, r["parent"]))
        original = Path(roster[case,]["snapshot"]) / "witness.pb"
        old = snapshot(original)[0]
        neutral = snapshot(Path(r["neutral"]))[0]
        child = snapshot(Path(r["child"]))[0]
        x = ft.data(f"literal-7719317/{case}")
        oracle = Check(x)
        require(
            encode(child) == sig["child"] and oracle.quote(child) == int(sig["price"]),
            "nominee",
        )
        (k,) = set(oracle.groups(neutral)) - set(oracle.groups(old))
        d = escape_features(Landscape(x), child)
        # Exclude neutral IDs and named neutral splits. Count only differences
        # visible through boundary masks and through conditional strict gain sets.
        roots = encode((sig["full"], r["neutral_ref"], r["neutral_alt"]))
        contact = encode((roots, oracle.boundary(neutral, k)))
        direct = encode((contact, d["strict_key"]))
        escape = encode((direct, d["zero_key"]))
        out.append(
            {
                **sig,
                "roots": roots,
                "contact": contact,
                "direct": direct,
                "escape": escape,
                **d,
            }
        )
    require(not signatures, "missing row")
    table(root / "escape.tsv", out, check)


def paired(groups):
    return [(x, y) for g in groups.values() for x, y in combinations(g, 2)]


def group_by(rows, label):
    groups = defaultdict(list)
    for row in rows:
        groups[row["case"], row[label]].append(row)
    return groups


def summary(label, groups, pairs):
    return {
        "profile": label,
        "classes": len(groups),
        "pairs": len(pairs),
        "founders": len({x["case"] for x, _ in pairs}),
        "different_child": sum(x["child"] != y["child"] for x, y in pairs),
        "different_work": sum(x["work"] != y["work"] for x, y in pairs),
        **{h: sum(x[h] != y[h] for x, y in pairs) for h in HORIZONS},
    }


def preference(label, pairs, direction, horizon):
    costs = []
    differences = defaultdict(list)
    abstain = 0
    for x, y in pairs:
        a, b = int(x[direction]), int(y[direction])
        sign = int(a > b) - int(a < b)
        abstain += sign == 0
        delta = sign * (int(y[horizon]) - int(x[horizon]))
        costs.append(delta)
        differences[x["case"]].append(delta)
    founder = np.array([mean(v) for v in differences.values()])
    rng = np.random.default_rng(7719317)
    lo, hi = np.quantile(
        rng.choice(founder, size=(10000, len(founder))).mean(axis=1), [0.025, 0.975]
    )
    return {
        "profile": label,
        "direction": direction,
        "horizon": horizon,
        "founders": len(founder),
        "pairs": len(costs),
        "wins": sum(x > 0 for x in costs),
        "ties": sum(x == 0 for x in costs),
        "losses": sum(x < 0 for x in costs),
        "abstain": abstain,
        "delta": float(founder.mean()),
        "lo": float(lo),
        "hi": float(hi),
    }


def grade(q, check):
    root = q / "temporal"
    rows = read_rows(root / "escape.tsv")
    outcomes = unique(
        [r for r in read_rows(q / "panel/history.tsv") if r["neutral_sha"]],
        "case",
        "parent",
    )
    for s in rows:
        r = outcomes.pop((s["case"], s["parent"]))
        require(r["quoted"] == s["price"], "price mismatch")
        s.update({k: r[k] for k in (*HORIZONS, "work")})
    require(not outcomes, "missing proposal")
    coverage = []
    directions = []
    for label in LEVELS:
        groups = group_by(rows, label)
        pairs = paired(groups)
        coverage.append(summary(label, groups, pairs))
        if label in ("price", "full"):
            for d in DIRECTIONS:
                for h in HORIZONS:
                    directions.append(preference(label, pairs, d, h))
    table(root / "collisions.tsv", coverage, check)
    table(root / "preferences.tsv", directions, check)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("q", type=Path)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--grade", action="store_true")
    args = parser.parse_args()
    require(
        digest(args.q / "temporal/diagnostic-plan.json") == PLAN, "exploratory plan"
    )
    for path, pin in read(args.q / "temporal/lock.json").items():
        require(digest(Path(path)) == pin, "changed " + path)
    (grade if args.grade else compute)(args.q, args.check)
