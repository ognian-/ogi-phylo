"""Paired validation with hold acquisition and wide admission charged before clock trials."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from frontier_actions import digest, require, table
from shift_confirm_plan import PLAN
from shift_policy_grade import prefix
from survive_predict import read_rows


def contrast(deltas):
    n = len(deltas)
    if not n:
        return {"n": 0}
    samples = np.random.default_rng(2783).choice(deltas, (5000, n), replace=True)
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


def checkpoint(spec, row, cap):
    acquisition = int(spec["acquisition_work"])
    wide = int(spec["work"])
    if acquisition > cap:
        return None, 0, 0, "unavailable"
    if acquisition + wide > cap:
        return int(spec["job4"]), 0, acquisition, "hold"
    score, jobs, paid = prefix(row, cap - acquisition - wide)
    return (
        score,
        jobs,
        acquisition + wide + paid,
        ("search" if jobs else "bootstrap" if paid else "wide"),
    )


def totals(rows, control):
    metrics = {
        k: sum(int(r[k]) for r in rows)
        for k in (
            "arrival",
            "search1",
            "search2",
            "search3",
            "score",
            "jobs",
            "acquisition_work",
            "wide_work",
            "work",
            "all_work",
            "producer_work",
            "paths",
            "paths_work",
            "verified_paths",
            "work_stops",
            "strict_stops",
            "verified_at_limit",
            "overshoot",
            "proof_work",
            "verify_work",
            "terminal_production",
            "terminal_verification",
        )
    }
    metrics.update(
        {
            k: round(sum(float(r[k]) for r in rows), 4)
            for k in ("solve_cpu", "check_cpu")
        }
    )
    metrics.update(
        {
            k: max(int(r[k]) for r in rows)
            for k in ("peak_path_work", "rss_kib", "retained_peak")
        }
    )
    metrics["cheaper"] = sum(
        int(x["all_work"]) < int(y["all_work"]) for x, y in zip(rows, control)
    )
    metrics["live_coverage"] = sum(bool(r["best_lower"]) for r in rows)
    metrics["terminal_coverage"] = sum(bool(r["terminal_lower"]) for r in rows)
    return metrics


def paired(rows, roster):
    groups = defaultdict(dict)
    for r in rows:
        case = r["case"]
        name = r["method"]
        spec = roster[case]
        bound = PLAN["schedules"][name][1]
        require(
            name not in groups[case]
            and r["arrival"] == spec["admission"]
            and r["acquisition_work"] == spec["acquisition_work"]
            and r["wide_work"] == spec["work"]
            and int(r["all_work"])
            == int(r["work"]) + int(spec["acquisition_work"]) + int(spec["work"]),
            "ownership",
        )
        require(
            int(r["peak_path_work"]) <= int(r["path_cap"]) == bound
            and int(r["overshoot"]) == 0,
            "path cap",
        )
        groups[case][name] = r
    require(
        set(groups) == set(roster)
        and len(groups) == 64
        and all(set(v) == set(PLAN["schedules"]) for v in groups.values()),
        "incomplete panel",
    )
    return [groups[c] for c in sorted(groups)]


def execute(q, check):
    root = q / "policy"
    roster = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    groups = paired(read_rows(root / "history.tsv"), roster)
    ordinary = [a["ordinary"] for a in groups]
    summary = []
    allocations = []
    for name in PLAN["schedules"]:
        rows = [a[name] for a in groups]
        deltas = [int(y["score"]) - int(x["score"]) for x, y in zip(rows, ordinary)]
        summary.append(
            {
                "method": name,
                "target": "all",
                **totals(rows, ordinary),
                **contrast(deltas),
            }
        )
        for k in ("best_lower", "terminal_lower"):
            d = [int(x[k]) - int(y[k]) for x, y in zip(rows, ordinary) if x[k] and y[k]]
            summary.append({"method": name, "target": k, **contrast(d)})
        for cap in (16, 64, 256):
            result = []
            for row, control in zip(rows, ordinary):
                budget = cap * 1000000
                spec = roster[row["case"]]
                score, jobs, paid, kind = checkpoint(spec, row, budget)
                reference, _, _, _ = checkpoint(spec, control, budget)
                require(paid <= budget, "budget overrun")
                result.append(
                    {
                        "case": row["case"],
                        "method": name,
                        "cap": cap,
                        "score": score,
                        "jobs": jobs,
                        "all_work": paid,
                        "checkpoint": kind,
                        "saving": reference - score
                        if reference is not None and score is not None
                        else None,
                    }
                )
            allocations.extend(result)
            summary.append(
                {
                    "method": name,
                    "target": str(cap) + "M",
                    **{
                        k: sum(r[k] for r in result if r[k] is not None)
                        for k in ("score", "jobs", "all_work")
                    },
                    **{
                        k: sum(r["checkpoint"] == k for r in result)
                        for k in ("hold", "wide", "bootstrap", "search", "unavailable")
                    },
                    **contrast(
                        [r["saving"] for r in result if r["saving"] is not None]
                    ),
                }
            )
    for name, data in (("summary", summary), ("budgets", allocations)):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        print(name, len(data), digest(path))
    for row in summary:
        print(
            row["method"],
            row["target"],
            row.get("score"),
            row["n"],
            row.get("saving"),
            row.get("win"),
            row.get("tie"),
            row.get("loss"),
            row.get("mean"),
            row.get("lo"),
            row.get("hi"),
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), args.check)
