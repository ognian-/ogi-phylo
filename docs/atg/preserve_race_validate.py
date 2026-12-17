"""Cross-check booked work, publication calendar, independently preserved owners and policy value."""

import argparse
import time
from collections import defaultdict
from functools import cache
from pathlib import Path

import numpy as np
from frontier_actions import read, require, table
from preserve_race_model import CAPS, CASES, METHODS, SEED, calendar
from survive_predict import read_rows


@cache
def initial(snapshot):
    snap = Path(snapshot)
    calls = read(snap.parent.parent / "check.stdout")["evidence"]
    verified = [x for x in calls if x["lower_bound"] is not None]
    if not verified:
        return 0, ""
    best = max(verified, key=lambda x: x["lower_bound"])
    return best["lower_bound"], str(snap.parent / best["dir"] / "proof.txt")


def trace(spec, records, decision, limit):
    c = spec["case"]
    bill = int(spec["work"])
    lower, proof = initial(spec["snapshot"])
    require(lower == int(spec["floor"] or 0), "initial floor mismatch")
    score = int(spec["admission"])
    tree = str(Path(spec["snapshot"]) / "witness.pb")
    if bill > limit:
        return {
            "score": score,
            "witness": "source",
            "proof": "",
            "lower": 0,
            "jobs": 0,
            "paid": 0,
        }
    jobs = 0
    prefix = decision["prefix"].split(",")
    sequence = [("step0", a) for a in prefix] + calendar(
        decision["incumbent"], decision["parent"]
    )
    published_jobs = 0
    paid = bill
    for segment, arm in sequence:
        events = records[c, arm, segment]
        for check in events:
            if bill + int(check["work"]) > limit:
                break
            paid = bill + int(check["work"])
            published_jobs = jobs + int(check["jobs"])
            loc = Path(check["folder"]) / "run"
            if int(check["price"]) < score:
                tree = str(loc / check["snapshot"] / "witness.pb")
                score = int(check["price"])
            if int(check["lower"] or 0) > lower:
                proof = str(loc / check["evidence"] / "proof.txt")
                lower = int(check["lower"])
        bill += int(events[-1]["work"])
        jobs += int(events[-1]["jobs"])
        if bill > limit:
            break
    require(
        score >= lower
        and Path(tree).is_file()
        and (not lower or Path(proof).is_file()),
        "owner discrepancy",
    )
    return {
        "score": score,
        "witness": tree,
        "proof": proof,
        "lower": lower,
        "jobs": published_jobs,
        "paid": paid,
    }


def interval(values):
    sample = np.array(values)
    require(sample.shape == (64,), "whole founders")
    boot = np.random.default_rng(SEED).integers(0, 64, (5000, 64))
    lo, hi = np.percentile(sample[boot].sum(1), [2.5, 97.5])
    return {
        "delta": int(sample.sum()),
        "wins": int(sum(sample > 0)),
        "losses": int(sum(sample < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def results(t):
    folder = t / "panel"
    specs = {r["case"]: r for r in read_rows(folder / "roster.tsv")}
    events = defaultdict(list)
    for r in read_rows(folder / "checkpoints.tsv"):
        events[r["case"], r["arm"], r["segment"]].append(r)
    decisions = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(t / "race/decisions.tsv")
    }
    regret = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(t / "race/regret.tsv")
    }
    paid = []
    totals = []
    for r in read_rows(folder / "schedules.tsv"):
        c, m, k = r["case"], r["method"], int(r["cap"])
        plan = decisions[c, m, k]
        raw = trace(specs[c], events, plan, int(k) * 10**6)
        expected = {
            "score": int(r[f"score{k}"]),
            "witness": r[f"witness{k}"],
            "proof": r[f"proof{k}"],
            "lower": int(r[f"score{k}_lower"] or 0),
            "jobs": int(r[f"score{k}_jobs"]),
            "paid": int(r[f"score{k}_paid"]),
        }
        require(
            raw == expected and raw["score"] == int(regret[c, m, k]["score"]),
            ("panel drift", c, m, k, raw, expected),
        )
        abandoned = set(plan["prefix"].split(",")) - set(
            plan["continuation"].split(",")
        )
        saved = int(any(f"/{a}/step0/" in raw["proof"] for a in abandoned))
        paid.append({"case": c, "method": m, "cap": k, "retained_proof": saved, **raw})
    require(len(paid) == 1280, "coverage")
    for cap in CAPS:
        for method in METHODS:
            rows = [r for r in paid if r["cap"] == cap and r["method"] == method]
            totals.append(
                {
                    "cap": cap,
                    "method": method,
                    **{
                        k: sum(r[k] for r in rows)
                        for k in ("score", "jobs", "paid", "retained_proof")
                    },
                    "owned": sum(bool(r["lower"]) for r in rows),
                    "strict": sum(
                        r["lower"] > int(specs[r["case"]]["floor"] or 0) > 0
                        for r in rows
                    ),
                }
            )
    comparisons = []
    for cap in CAPS:
        for base in ("linear", "price", "shuffle"):
            for name in ("score", "acquisition", "survivors"):
                values = [
                    int(regret[c, base, cap][name])
                    - int(regret[c, "residual", cap][name])
                    for c in CASES
                ]
                comparisons.append(
                    {"cap": cap, "baseline": base, "target": name, **interval(values)}
                )
    return {"receipts": paid, "paid": totals, "intervals": comparisons}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("t", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    t = args.t.resolve()
    start = time.monotonic()
    while args.watch and not (
        (t / "race/totals.tsv").exists() and (t / "panel/grade.json").exists()
    ):
        require(time.monotonic() - start < 1800, "missing grade")
        time.sleep(2)
    for k, batch in results(t).items():
        path = t / "race" / f"{k}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(k, len(batch), flush=True)
