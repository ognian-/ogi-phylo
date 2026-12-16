"""Measure eight-job decisions, fixed-parent clock effects and common publication budgets."""

import argparse
from collections import defaultdict
from itertools import combinations, product
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from memory_panel_plan import CLOCKS, CONTROLS, MODELS, SEED
from reach_panel_runs import pin
from survive_predict import read_rows

CAPS = (16, 32, 64, 128, 256)
POLICIES = (*CONTROLS, *MODELS)
COSTS = (
    "common_work",
    "work",
    "construct_work",
    "producer_work",
    "chart_work",
    "membership_work",
    "publication_work",
    "profile_work",
    "trace_work",
    "proof_work",
    "verify_work",
)
ROUNDS = (
    ("late1", "early1"),
    ("late5", "early5"),
    ("early1", "early5"),
    ("late1", "late5"),
)


def checkpoint(r, cap, hold=None):
    """Last fully charged checkpoint at a suffix or total native allowance."""
    common = int(r["common_work"]) if hold is not None else 0
    if common > cap:
        require(int(hold["work"]) <= cap, "unaffordable hold")
        return int(hold["job4"]), int(hold["work"]), -2
    stage = -1
    score = int(r["before"])
    cost = common
    for i in range(5):
        used = common + int(r[f"work{i}"])
        if used > cap:
            break
        stage, score, cost = i, int(r[f"search{i}"]), used
    return score, cost, stage


def allocation(r, hold):
    out = {}
    for n in CAPS:
        for label, prefix in (("cap", None), ("all", hold)):
            prefix_score, work, i = checkpoint(r, n * 1000000, prefix)
            key = label + str(n)
            out.update({key: prefix_score, key + "_spend": work, key + "_stage": i})
    return out


def select(history, decisions, hold):
    records = {
        (r["case"], r["parent"], r["schedule"]): {**r, **allocation(r, hold[r["case"]])}
        for r in history
    }
    options = {(r["case"], r["method"], r["schedule"]): r["parent"] for r in decisions}
    require(
        len(records) == len(history)
        and len(hold) == 64
        and len(decisions) == len(options) == len(hold) * len(MODELS) * len(CLOCKS),
        "missing schedule",
    )
    for case in sorted(hold):
        require(
            len({options[case, "price", k] for k in CLOCKS}) == 1,
            "price must stay fixed",
        )
        for schedule, selector in product(CLOCKS, POLICIES):
            arm = (
                selector if selector in CONTROLS else options[case, selector, schedule]
            )
            yield {"selector": selector, **records[case, arm, schedule]}


def summarize(rows):
    def total(k):
        return sum(int(r[k]) for r in rows)

    def gain(k):
        return total("before") - total(k)

    return {
        "selector": rows[0]["selector"],
        "schedule": rows[0]["schedule"],
        "n": len(rows),
        "before": total("before"),
        "quoted": gain("quoted"),
        "arrival": gain("arrival"),
        **{f"job{2 * i}": gain(f"search{i}") for i in range(1, 5)},
        "score": total("score"),
        "overshoot": total("overshoot"),
        "jobs": total("jobs"),
        "path_visited": sum(int(r["path_jobs"]) > 0 for r in rows),
        **{
            k: total(k)
            for k in ("path_jobs", "path_offers", "path_gain", "path_work", *COSTS)
        },
        **{
            k: round(sum(float(r[k]) for r in rows), 6)
            for k in ("solve_cpu", "check_cpu")
        },
        "live_coverage": sum(bool(r["best_lower"]) for r in rows),
        "prior_coverage": sum(bool(r["prior_lower"]) for r in rows),
        "live_add": sum(
            int(r["retained_lower"]) - int(r["prior_lower"])
            for r in rows
            if r["prior_lower"]
        ),
        **{k: gain(k) for k in ("cap64", "all64")},
    }


def budgets(rows):
    for n in CAPS:
        for label in ("cap", "all"):
            key = label + str(n)
            counts = {
                i: sum(int(r[key + "_stage"]) == i for r in rows) for i in range(-2, 5)
            }
            yield {
                "selector": rows[0]["selector"],
                "schedule": rows[0]["schedule"],
                "scope": label,
                "limit_M": n,
                "score": sum(int(r[key]) for r in rows),
                "spent": sum(int(r[key + "_spend"]) for r in rows),
                "hold": counts[-2],
                "wide": counts[-1],
                **{f"stage{i}": counts[i] for i in range(5)},
            }


def differences(xs, ys, metric):
    require(len(xs) == len(ys) == 64, "incomplete comparison")
    return np.array(
        [int(x[metric]) - int(y[metric]) for x, y in zip(xs, ys, strict=True)]
    )


def interval(delta):
    samples = np.random.default_rng(SEED).choice(delta, (5000, len(delta)))
    return np.percentile(samples.sum(axis=1), (2.5, 97.5)).round(4)


def paired(left, right):
    pairs = list(zip(left, right, strict=True))
    require(
        all(
            x["case"] == y["case"]
            and x["before"] == y["before"]
            and x["common_work"] == y["common_work"]
            for x, y in pairs
        ),
        "different founders",
    )
    first = differences(left, right, "arrival")
    end = differences(left, right, "score")
    rec = {
        "baseline": left[0]["selector"],
        "from": left[0]["schedule"],
        "contender": right[0]["selector"],
        "to": right[0]["schedule"],
        "changed_parent": sum(x["parent"] != y["parent"] for x, y in pairs),
        "same_final": sum(x["witness_sha"] == y["witness_sha"] for x, y in pairs),
        "ahead_lose": ((first > 0) & (end < 0)).sum(),
        "behind_win": ((first < 0) & (end > 0)).sum(),
        "arrival": first.sum(),
        **{
            f"job{2 * i}": differences(left, right, f"search{i}").sum()
            for i in range(1, 5)
        },
        "work_saving": differences(left, right, "work").sum(),
    }
    for metric in ("score", "cap64", "all64"):
        delta = differences(left, right, metric)
        lo, hi = interval(delta)
        rec.update(
            {
                metric: delta.sum(),
                metric + "_wins": (delta > 0).sum(),
                metric + "_ties": (delta == 0).sum(),
                metric + "_losses": (delta < 0).sum(),
                metric + "_lo": lo,
                metric + "_hi": hi,
            }
        )
    return rec


def interaction(group, method):
    """Extra timing advantage under the larger cap. Price is fixed across all clocks."""
    out = {"selector": method}
    for metric in ("score", "cap64", "all64", "work"):
        low, high = [
            differences(group[method, x], group[method, y], metric)
            for x, y in ROUNDS[:2]
        ]
        delta = high - low
        lo, hi = interval(delta)
        out.update({metric: delta.sum(), metric + "_lo": lo, metric + "_hi": hi})
    return out


def main(m, check):
    root = m / "panel"
    for f in ("audit", "controls-launch", "choices-launch"):
        pin(root / (f + ".json"))
    files = [
        root / "audit.json",
        root / "history.tsv",
        m / "temporal/decisions.tsv",
        root / "snapshots.tsv",
        Path(__file__),
    ]
    history = read_rows(files[1])
    roster = {r["case"]: r for r in read_rows(files[3])}
    selected = list(select(history, read_rows(files[2]), roster))
    groups = defaultdict(list)
    for r in selected:
        groups[r["selector"], r["schedule"]].append(r)
    outputs = {
        "selections": selected,
        "totals": [summarize(rows) for rows in groups.values()],
        "budgets": [r for rows in groups.values() for r in budgets(rows)],
        "clocks": [
            paired(groups[p, a], groups[p, b]) for p in POLICIES for a, b in ROUNDS
        ],
        "policies": [
            paired(groups[a, k], groups[b, k])
            for a, b in combinations(POLICIES, 2)
            for k in CLOCKS
        ],
        "interactions": [interaction(groups, p) for p in POLICIES],
    }
    for k, data in outputs.items():
        path = root / (k + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
        print(path, len(data), digest(path), flush=True)
    seal(root / "grade.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
