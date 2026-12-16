"""Frozen producer-aware optimizer selectors on observed and crossed clocks."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import numpy as np
from frontier_actions import digest, read, require, table, write
from memory_shared import MODES, scores
from survive_predict import read_rows

OLD = "atg-reach.AOhb4FEy"
CLOCKS = {"early1": (1, 1), "early5": (1, 5), "late1": (0, 1), "late5": (0, 5)}
METHODS = ("price", *MODES)
HORIZONS = ("search1", "search2", "search3", "search4")


def vector(r, early, cap):
    values = [float(v) for k, v in r.items() if k not in ("case", "parent", "symmetry")]
    timing = 2 * early - 1
    budget = np.log1p(cap)
    # Producer interactions keep action-dependent responses when the clock changes.
    signal = [
        float(r[k])
        for k in (
            "lift",
            "first_gain",
            "reply_keys",
            "follow_gain",
            "follow_best",
            "joint_child",
            "gap2",
            "reuse_mass",
            "new_potential",
            "overlap",
        )
    ]
    return values + [timing, budget] + [b * x for b in (timing, budget) for x in signal]


def target(row):
    seq = [int(row[k]) for k in ("arrival", *HORIZONS)]
    return [*np.diff(-np.array(seq)), int(row["work"])]


def train(previous, profiles):
    idx = {(r["case"], r["parent"]): r for r in profiles}
    x, y, groups = [], [], []
    for file, early, cap, n in [
        ("panel/history.tsv", 0, 500, 474),
        ("spectral/clock/history.tsv", 1, 5, 116),
    ]:
        selected = [
            s
            for s in read_rows(previous / file)
            if s["parent"].startswith("p") and s["parent"][1:].isdigit()
        ]
        require(len(selected) == n, "discovery count")
        for s in selected:
            r = idx[s["case"], s["parent"]]
            require(r["price"] == s["quoted"], "training quote")
            groups.append(f"{early}-{r['case']}")
            x.append(vector(r, early, cap))
            y.append(target(s))
    return np.array(x), np.array(y), groups


def pool(rows, pred):
    pred = pred.copy()
    groups = defaultdict(list)
    for i, r in enumerate(rows):
        groups[r["case"], r["symmetry"], r["price"]].append(i)
    for ids in groups.values():
        pred[ids, :4] = pred[ids, :4].mean(0)
    return pred


def predictions(cases, held, training):
    x, y, g = training
    rows = []
    choices = []
    for schedule, (early, cap) in CLOCKS.items():
        h = np.array([vector(r, early, cap) for r in held])
        for method in METHODS:
            pred = (
                np.tile(y.mean(0), (len(h), 1))
                if method == "price"
                else scores(x, y, h, mode=method, groups=g)
            )
            pred = pool(held, np.maximum(0, pred))
            options = defaultdict(list)
            for s, p in zip(held, pred, strict=True):
                value = int(s["price"])
                stage = np.maximum(0, value - np.cumsum(p[:4]))
                row = {
                    "case": s["case"],
                    "method": method,
                    "schedule": schedule,
                    "parent": s["parent"],
                    "arrival": value,
                    **dict(zip(HORIZONS, np.round(stage, 8).tolist(), strict=True)),
                    "work": round(float(p[4]), 4),
                }
                rows.append(row)
                options[s["case"]].append(row)
            for c in cases:
                menu = options[c]
                field = "arrival" if method == "price" else "search4"
                best = (
                    min(menu, key=lambda a: (a[field], a["parent"]))["parent"]
                    if menu
                    else "ordinary"
                )
                choices.append(
                    {"case": c, "method": method, "schedule": schedule, "parent": best}
                )
    return rows, choices


def run(m, check):
    tic = time.process_time()
    q = m.parent / OLD
    d = m / "temporal"
    specs = read_rows(m / "policy/roster.tsv")
    features = read_rows(d / "features.tsv")
    cases = [s["case"] for s in specs]
    require(len(set(cases)) == 64, "founders")
    parents = read_rows(d / "fresh/parents.tsv")
    require(
        [(r["case"], r["parent"], r["price"]) for r in features]
        == [(r["case"], r["parent"], r["price"]) for r in parents],
        "coverage",
    )
    training = train(q, read_rows(d / "prior.tsv"))
    pred, chosen = predictions(cases, features, training)
    for name, rows in [("predictions", pred), ("decisions", chosen)]:
        table(d / f"{name}.tsv", rows, check)
    paths = [
        q / "panel/history.tsv",
        q / "spectral/clock/history.tsv",
        q / "policy/roster.tsv",
        m / "policy/roster.tsv",
        m / "panel/plan.json",
        m / "panel/start.json",
        d / "plan.json",
        d / "prior.tsv",
        d / "features.tsv",
        d / "predictions.tsv",
        d / "decisions.tsv",
    ]
    for src in [q / "temporal/fresh", d / "fresh"]:
        paths.extend(src / f"{f}.tsv" for f in ("parents", "cases", "arcs", "replies"))
    for code in (
        "memory_temporal",
        "memory_temporal_menu",
        "memory_temporal_profiles",
        "memory_temporal_prefix",
        "memory_shared",
        "reach_temporal",
        "reach_temporal_symmetry",
        "construct_spectral_graph",
        "phase_tie_repair",
        "frontier_trials",
    ):
        paths.append(Path(__file__).with_name(code + ".py").resolve())
    for s in specs + read_rows(q / "policy/roster.tsv"):
        paths.extend(Path(s["snapshot"]) / name for name in ("witness.pb", "source.pb"))
    pins = {str(p): digest(p) for p in paths}
    output = d / "lock.json"
    if check:
        require(pins == read(output), "changed model inputs")
    else:
        write(output, pins)
    print(
        len(pred),
        len(chosen),
        len({(r["case"], r["parent"]) for r in chosen}),
        digest(output),
        time.process_time() - tic,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.m.resolve(), a.check)
