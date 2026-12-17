"""Founder-weighted forecast diagnostics on each actually paid menu."""

import argparse
from collections import defaultdict
from itertools import combinations
from math import sqrt
from pathlib import Path
from statistics import mean

from foundry_time import FIELDS
from foundry_time_data import OLD
from frontier_actions import read, require, table
from memory_panel_grade import checkpoint
from survive_predict import read_rows


def historical(u):
    active = read(u / "time/prior.json")
    rows = read_rows(u.parent / OLD / "panel/history.tsv")
    costs = {
        (r["case"], r["parent"], r["schedule"]): checkpoint(r, 64_000_000)[0]
        for r in rows
    }
    answers = []
    for c, group in active.items():
        for p, row in group["offers"].items():
            for s, data in row["labels"].items():
                a = data["target"]
                answers.append(
                    {
                        "case": c,
                        "parent": p,
                        "schedule": s,
                        "key": p,
                        "price": row["price"],
                        "score": row["before"] - a[-1] - a[0],
                        "cap_gain": costs[c, "ordinary", s] - costs[c, p, s],
                        **dict(zip(FIELDS, a, strict=True)),
                    }
                )
    return answers


def metrics(values):
    """One equally weighted case, one schedule. Compare distinct paid actions."""
    best = min(values, key=lambda v: (-float(v[0]["gain"]), v[0]["parent"]))
    top, truth = best
    gain = truth["gain"]
    cap = truth["cap_gain"]
    best_gain = max(a["gain"] for _, a in values)
    best_cap = max(a["cap_gain"] for _, a in values)
    rankings = []
    for (a, y), (b, z) in combinations(values, 2):
        delta = y["gain"] - z["gain"]
        if delta:
            s = delta * (float(a["gain"]) - float(b["gain"]))
            rankings.append(1 if s > 0 else 0 if s < 0 else 0.5)
    errors = [float(p["gain"]) - z["gain"] for p, z in values]
    center = mean(errors)
    among = [z["gain"] for _, z in values]
    item = {
        "n": len(values),
        "parent": top["parent"],
        "gain": gain,
        "regret": best_gain - gain,
        "cap_gain": cap,
        "cap_regret": best_cap - cap,
        "abstain_gain": gain if float(top["gain"]) > 0 else 0,
        "abstain_regret": max(0, best_gain) - (gain if float(top["gain"]) > 0 else 0),
        "work": truth["work"],
        "accuracy": mean(rankings) if rankings else "",
        "bias": center,
        "mse": mean(e**2 for e in errors),
        "centered_mse": mean((e - center) ** 2 for e in errors),
        "reference_mse": mean((y - mean(among)) ** 2 for y in among),
        "cost_mse": mean((float(p["score"]) - a["score"]) ** 2 for p, a in values),
        "unphysical": sum(float(p["score"]) > a["price"] for p, a in values),
    }
    for k in FIELDS[1:7]:
        scale = 1e6 if k == "work" else 1
        item[k + "_mse"] = (
            mean((float(p[k]) / scale - a[k]) ** 2 for p, a in values)
            if k in top
            else ""
        )
    return item


def summarize(rows, available):
    out = []
    for (s, m), batch in sorted(rows.items()):
        valid = [x for x in batch if x["accuracy"] != ""]
        z = {
            "schedule": s,
            "method": m,
            "cases": len(batch),
            "strict": len(valid),
            "accuracy": mean(x["accuracy"] for x in valid) if valid else "",
            "pairs": sum(r["n"] for r in batch),
            "nominations_paid": sum(available[s, m]),
            "bias": mean(x["bias"] for x in batch),
        }
        for k in (
            "gain",
            "regret",
            "cap_gain",
            "cap_regret",
            "abstain_gain",
            "abstain_regret",
            "work",
            "unphysical",
        ):
            z[k] = sum(x[k] for x in batch)
        for k, raw in batch[0].items():
            if k.endswith("mse"):
                if raw == "":
                    z[k] = ""
                    continue
                z[k] = mean(x[k] for x in batch)
                if k in (
                    "mse",
                    "centered_mse",
                    "reference_mse",
                    "work_mse",
                    "cost_mse",
                    "protect_mse",
                ):
                    z[k] = sqrt(z[k])
        out.append(
            {
                (
                    k[:-3] + "rmse"
                    if k
                    in (
                        "mse",
                        "centered_mse",
                        "reference_mse",
                        "work_mse",
                        "cost_mse",
                        "protect_mse",
                    )
                    else k
                ): v
                for k, v in z.items()
            }
        )
    return out


def grade(target, label, predictions, answers, check):
    truth = {(r["case"], r["parent"], r["schedule"]): r for r in answers}
    clocks = {r["schedule"] for r in answers}
    records = defaultdict(list)
    for r in predictions:
        if r["schedule"] in clocks:
            records[r["case"], r["schedule"], r["method"]].append(r)
    rows = defaultdict(list)
    available = defaultdict(list)
    entries = []
    for (c, s, m), group in sorted(records.items()):
        ordered = sorted(group, key=lambda r: (-float(r["gain"]), r["parent"]))
        used = {}
        for p in ordered:
            k = (c, p["parent"], s)
            if k in truth:
                a = truth[k]
                used.setdefault(a["key"], (p, a))
        if not used:
            continue
        row = metrics(list(used.values()))
        row["nominated"] = ordered[0]["parent"]
        row["covered"] = int((c, row["nominated"], s) in truth)
        entries.append({"case": c, "schedule": s, "method": m, **row})
        for clock in (s, "all"):
            rows[clock, m].append(row)
            available[clock, m].append(row["covered"])
    require(
        entries and len({len(v) for (s, m), v in rows.items() if s == "all"}) == 1,
        "unequal menu",
    )
    table(target / f"{label}-trials.tsv", entries, check)
    table(target / f"{label}-summary.tsv", summarize(rows, available), check)
    print(label, len(entries), flush=True)


def run(u, check):
    root = u / "time"
    answers = historical(u)
    grade(
        root,
        "warm",
        read_rows(root / "warm.tsv") + read_rows(root / "warm-scaled.tsv"),
        answers,
        check,
    )
    grade(root, "transfer", read_rows(root / "memory-transfer.tsv"), answers, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.u.resolve(), args.check)
