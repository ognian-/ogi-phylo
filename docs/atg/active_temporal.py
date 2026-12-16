"""Fit crossed producer clocks on prior outcomes and freeze all prospective choices."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import numpy as np
from active_panel_plan import MODELS
from active_temporal_profiles import OLD
from frontier_actions import digest, read, require, table, write
from memory_shared import scores
from memory_temporal import CLOCKS, HORIZONS
from memory_temporal_variants import REPLY
from survive_predict import read_rows

PRODUCERS = ("paths", "paid", "other")
COMPENSATION = (
    "penalty_initial",
    "penalty_neutral",
    "penalty_end",
    "penalty_max",
    "deficit_initial",
    "deficit_end",
    "near_end",
    "whole_ties",
    "recoverable",
    "improved_but_costly",
)
SENSITIVITIES = (
    "direct-ungated",
    "spectral-ungated",
    "direct-uncompensated",
    "spectral-uncompensated",
    "direct-constant",
)


def response(jobs):
    visits = np.zeros((4, len(PRODUCERS)))
    gains = np.zeros_like(visits)
    require(sorted(int(r["job"]) for r in jobs) == list(range(1, 9)), "job coverage")
    for r in jobs:
        i = int(r["pair"]) - 1
        j = PRODUCERS.index(r["kind"]) if r["kind"] in PRODUCERS else 2
        visits[i, j] = 1
        gains[i, j] += int(r["gain"])
    return visits.ravel(), gains.ravel()


def dataset(q, data):
    features = {(r["case"], r["parent"]): r for r in data}
    jobs = defaultdict(list)
    for r in read_rows(q / "panel/jobs.tsv"):
        jobs[r["case"], r["parent"], r["schedule"]].append(r)
    train = []
    visits = []
    gains = []
    work = []
    for r in read_rows(q / "panel/history.tsv"):
        k = r["case"], r["parent"]
        if k not in features:
            continue
        schedule = r["schedule"]
        x = features[k]
        require(x["price_at_admission"] == r["arrival"], "historical admission")
        v, g = response(jobs[(*k, schedule)])
        require(
            np.array_equal(
                g.reshape(4, -1).sum(1),
                -np.diff([int(r[f"search{i}"]) for i in range(5)]),
            ),
            "timed gains",
        )
        visits.append(v)
        gains.append(g)
        work.append(int(r["work"]) / 1e6)
        train.append((x, schedule))
    require(len(train) == 4 * len(features) == 660, "historical crossed panel")
    return train, np.array(visits), np.array(gains), np.array(work)


def vector(row, schedule, method):
    early, cap = CLOCKS[schedule]
    timing, budget = 2 * early - 1, 1 if cap == 5 else -1
    if method.endswith("constant"):
        timing = budget = 0
    values = {
        k: float(v) for k, v in row.items() if k not in ("case", "parent", "symmetry")
    }
    remove = (
        REPLY
        if method == "no-reply"
        else COMPENSATION
        if method.endswith("uncompensated")
        else ()
    )
    for k in remove:
        values[k] = 0
    contacts = (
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
        "penalty_end",
        "recoverable",
    )
    return [
        *values.values(),
        timing,
        budget,
        timing * budget,
        *(values[k] * z for z in (timing, budget) for k in contacts),
    ]


def pool(values, held):
    groups = defaultdict(list)
    for i, (r, schedule) in enumerate(held):
        groups[r["case"], schedule, r["symmetry"], r["price_at_admission"]].append(i)
    for idx in groups.values():
        values[idx] = values[idx].mean(0)
    return values


def fitted(training, held, method):
    train, v, g, work = training
    groups = np.array([r["case"] + "-" + s for r, s in train])
    mode = "direct" if method == "no-reply" else method.split("-")[0]
    x = np.array([vector(r, s, method) for r, s in train])
    h = np.array([vector(r, s, method) for r, s in held])

    def fit(y, mask=None):
        idx = np.ones(len(x), dtype=bool) if mask is None else mask
        require(idx.any(), "empty training target")
        if mode == "price":
            return np.tile(np.mean(y[idx], axis=0), (len(h), 1))
        return scores(x[idx], y[idx], h, mode=mode, groups=groups[idx])

    joint = fit(np.column_stack([v, work, g]))
    probability = pool(np.clip(joint[:, :12], 0, 1), held)
    predicted_work = np.maximum(0, joint[:, 12]) * 1e6
    conditional = np.zeros_like(probability)
    if method.endswith("ungated"):
        expected = pool(np.maximum(0, joint[:, 13:]), held)
    else:
        for i in range(v.shape[1]):
            present = v[:, i] > 0
            if np.any(g[present, i]):
                conditional[:, i] = fit(g[:, i, None], present)[:, 0]
        conditional = pool(np.maximum(0, conditional), held)
        expected = probability * conditional
    return expected, probability, conditional, predicted_work


def predict(cases, held, training):
    predictions = []
    sensitivity = []
    choices = []
    gates = []
    for method in (*MODELS, *SENSITIVITIES):
        expected, prob, cond, work = fitted(training, held, method)
        options = defaultdict(list)
        for i, (r, clock) in enumerate(held):
            price = int(r["price"])
            base = int(r["price_at_admission"])
            stage = np.maximum(0, base - np.cumsum(expected[i].reshape(4, -1).sum(1)))
            key = {
                "case": r["case"],
                "parent": r["parent"],
                "schedule": clock,
                "method": method,
            }
            row = {
                **key,
                "arrival": price,
                "physical": base,
                **dict(zip(HORIZONS, stage.round(8).tolist(), strict=True)),
                "work": round(float(work[i]), 4),
            }
            if method in SENSITIVITIES:
                sensitivity.append(row)
                continue
            predictions.append(row)
            options[r["case"], clock].append(row)
            for pair in range(4):
                for j, producer in enumerate(PRODUCERS):
                    n = pair * 3 + j
                    gates.append(
                        {
                            **key,
                            "pair": pair + 1,
                            "producer": producer,
                            "probability": round(float(prob[i, n]), 8),
                            "conditional": round(float(cond[i, n]), 8),
                            "expected": round(float(expected[i, n]), 8),
                        }
                    )
        if method not in MODELS:
            continue
        for c in cases:
            for clock in CLOCKS:
                metric = "arrival" if method == "price" else "search4"
                menu = options[c, clock]
                best = (
                    min(menu, key=lambda r, k=metric: (r[k], r["parent"]))["parent"]
                    if menu
                    else "ordinary"
                )
                choices.append(
                    {"case": c, "method": method, "schedule": clock, "parent": best}
                )
    return predictions, sensitivity, choices, gates


def main(u, check):
    tic = time.process_time()
    root = u / "temporal"
    q = u.parent / OLD
    train = dataset(q, read_rows(root / "prior-features.tsv"))
    test = read_rows(root / "fresh-features.tsv")
    sampled = read_rows(u / "panel/sample.tsv")
    require(
        [(r["case"], r["parent"]) for r in test]
        == [(r["case"], r["parent"]) for r in sampled],
        "independent sample",
    )
    held = [(r, k) for k in CLOCKS for r in test]
    cases = sorted(r["case"] for r in read_rows(u / "policy/roster.tsv"))
    pred, extra, choices, gates = predict(cases, held, train)
    files = [
        root / "menu.json",
        root / "plan.json",
        u / "panel/sample.tsv",
        u / "panel/sample.json",
        u / "panel/plan.json",
        u / "policy/roster.tsv",
        q / "policy/roster.tsv",
        q / "panel/history.tsv",
        q / "panel/jobs.tsv",
        q / "temporal/features.tsv",
        q / "temporal/fresh/parents.tsv",
    ]
    for name in ("fresh-stages", "prior-stages", "fresh-features", "prior-features"):
        files.append(root / (name + ".tsv"))
    for src in (
        "active_temporal",
        "active_temporal_profiles",
        "active_panel_plan",
        "memory_shared",
        "memory_temporal_physical",
        "memory_temporal_profiles",
        "memory_temporal_variants",
        "memory_temporal",
        "reach_temporal_symmetry",
    ):
        files.append(Path(__file__).with_name(src + ".py").resolve())
    for name, data in [
        ("predictions", pred),
        ("sensitivity", extra),
        ("decisions", choices),
        ("access", gates),
    ]:
        path = root / (name + ".tsv")
        table(path, data, check)
        files.append(path)
    for site in (q, u):
        for r in read_rows(site / "policy/roster.tsv"):
            files.extend(
                Path(r["snapshot"]) / name for name in ("source.pb", "witness.pb")
            )
    pins = {str(p): digest(p) for p in files}
    target = root / "lock.json"
    if check:
        require(pins == read(target), "forecast lock")
    else:
        write(target, pins)
    print(len(pred), len(choices), digest(target), time.process_time() - tic)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("u", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.u.resolve(), a.check)
