"""Founder-paired estimates, including retrospective completed-prefix budgets."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from frontier_actions import digest, require, table
from shift_policy_run import POS
from survive_predict import read_rows


def contrast(deltas):
    n = len(deltas)
    if not n:
        return {"n": 0}
    samples = np.random.default_rng(2782).choice(deltas, (5000, n), replace=True)
    lo, hi = np.quantile(samples.mean(axis=1), [0.025, 0.975])
    return {
        "n": n,
        "saving": sum(deltas),
        "win": sum(x > 0 for x in deltas),
        "tie": deltas.count(0),
        "loss": sum(x < 0 for x in deltas),
        "mean": sum(deltas) / n,
        "lo": float(lo),
        "hi": float(hi),
    }


def prefix(row, cap):
    """Credit only whole published checkpoints, including their proof attempts."""
    for k in range(int(row["rounds"]), -1, -1):
        if int(row[f"work{k}"]) <= cap:
            return int(row[f"search{k}"]), int(row[f"jobs{k}"]), int(row[f"work{k}"])
    return int(row["arrival"]), 0, 0


def paired(rows):
    groups = defaultdict(dict)
    for r in rows:
        key = r["seed"], r["case"]
        require(r["method"] not in groups[key], "duplicate schedule")
        groups[key][r["method"]] = r
    for arms in groups.values():
        require(
            set(arms) == set(POS) and len({r["arrival"] for r in arms.values()}) == 1,
            "unmatched founder",
        )
    return list(groups.values())


def budgets(group):
    result = []
    for arms in group:
        ordinary = arms["ordinary"]
        caps = {
            "ordinary": int(ordinary["work"]),
            "minimum": min(int(r["work"]) for r in arms.values()),
        }
        caps.update({str(m) + "M": m * 1000000 for m in (16, 64, 256)})
        for name, cap in caps.items():
            baseline, reference_jobs, reference_work = prefix(ordinary, cap)
            for m, r in arms.items():
                score, jobs, work = prefix(r, cap)
                result.append(
                    {
                        "seed": r["seed"],
                        "case": r["case"],
                        "budget": name,
                        "cap": cap,
                        "method": m,
                        "score": score,
                        "jobs": jobs,
                        "work": work,
                        "ordinary_score": baseline,
                        "ordinary_jobs": reference_jobs,
                        "ordinary_work": reference_work,
                        "saving": baseline - score,
                    }
                )
    return result


def summarize(rows, group, budget):
    summary = []
    flat = [a for a in group if a["ordinary"]["arrival"] == a["ordinary"]["search2"]]
    for m in POS:
        chosen = [r for r in rows if r["method"] == m]
        totals = {
            k: sum(int(r[k]) for r in chosen)
            for k in (
                "arrival",
                "search1",
                "search2",
                "search3",
                "score",
                "jobs",
                "work",
                "producer_work",
                "chart_work",
                "proof_work",
                "verify_work",
                "profile_work",
                "paths",
                "path_offers",
                "paths_work",
                "terminal_production",
                "terminal_verification",
            )
        }
        totals.update(
            {
                k: round(sum(float(r[k]) for r in chosen), 4)
                for k in ("solve_cpu", "check_cpu")
            }
        )
        totals.update(
            {k: max(int(r[k]) for r in chosen) for k in ("rss_kib", "retained_peak")}
        )
        summary.append(
            {
                "method": m,
                "target": "all",
                "exposed": sum(int(r["paths"]) > 0 for r in chosen),
                "floor_coverage": sum(bool(r["floor"]) for r in chosen),
                "live_coverage": sum(bool(r["best_lower"]) for r in chosen),
                "terminal_coverage": sum(bool(r["terminal_lower"]) for r in chosen),
                **totals,
                **contrast(
                    [int(a["ordinary"]["score"]) - int(a[m]["score"]) for a in group]
                ),
            }
        )
        summary.append(
            {
                "method": m,
                "target": "ordinary_flat",
                "score": sum(int(a[m]["score"]) for a in flat),
                **contrast(
                    [int(a["ordinary"]["score"]) - int(a[m]["score"]) for a in flat]
                ),
            }
        )
        for endpoint in ("floor", "best_lower", "terminal_lower"):
            pairs = [(a[m][endpoint], a["ordinary"][endpoint]) for a in group]
            summary.append(
                {
                    "method": m,
                    "target": endpoint,
                    **contrast([int(x) - int(y) for x, y in pairs if x and y]),
                }
            )
        for endpoint in ("best_lower", "terminal_lower"):
            summary.append(
                {
                    "method": m,
                    "target": endpoint + "_vs_floor",
                    **contrast(
                        [
                            int(r[endpoint]) - int(r["floor"])
                            for r in chosen
                            if r["floor"] and r[endpoint]
                        ]
                    ),
                }
            )
        for name in ("ordinary", "minimum", "16M", "64M", "256M"):
            bought = [r for r in budget if r["method"] == m and r["budget"] == name]
            summary.append(
                {
                    "method": m,
                    "target": "prefix_" + name,
                    "score": sum(r["score"] for r in bought),
                    "jobs": sum(r["jobs"] for r in bought),
                    "work": sum(r["work"] for r in bought),
                    "exposed": sum(r["jobs"] > 0 for r in bought),
                    **contrast([r["saving"] for r in bought]),
                }
            )
    return summary


def execute(root, check):
    rows = read_rows(root / "history.tsv")
    group = paired(rows)
    require(len(group) == (43 if root.name == "historical" else 64), "missing founders")
    limits = budgets(group)
    summary = summarize(rows, group, limits)
    for name, data in (("budgets", limits), ("summary", summary)):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        print(root.name, name, len(data), digest(path))
    for r in summary:
        if r["method"] == "advance" or r["target"] == "all":
            print(
                r["method"],
                r["target"],
                r.get("score"),
                r.get("n"),
                r.get("saving"),
                r.get("win"),
                r.get("tie"),
                r.get("loss"),
                r.get("mean"),
                r.get("lo"),
                r.get("hi"),
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--historical", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(
        args.archive.resolve() / ("policy/historical" if args.historical else "policy"),
        args.check,
    )
