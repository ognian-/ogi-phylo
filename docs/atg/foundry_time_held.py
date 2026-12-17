"""Combine independently paid trajectories, including only measured physical actions."""

import argparse
import time
from pathlib import Path

from foundry_time_grade import grade
from foundry_time_trace import STEPS
from frontier_actions import digest, ledger, read, require, table
from shift_policy_audit import charges
from survive_predict import read_rows


def budget(folder, cost, price, cap=64_000_000):
    available = price
    # The source score remains available when the first publication exceeds the cap.
    for step in STEPS:
        run = folder / step / "run"
        events = ledger(run)
        commits = [e for e in events if e["event"] == "commit"]
        proofs = [e for e in events if e["event"] == "proof"]
        totals = charges(run, events, commits, read(run / "RESULT.json"), proofs)
        require(commits[0]["total"] == price, "wrong continuation")
        for r, v in zip(commits, totals, strict=True):
            if cost + v <= cap:
                available = r["total"]
        cost += totals[-1]
        price = commits[-1]["total"]
    return available, cost, price


def truth(u):
    initial = {
        r["case"]: (int(r["work"]), int(r["admission"]))
        for r in read_rows(u / "panel/roster.tsv")
    }
    roots = {}
    observed = {}
    for r in read_rows(u / "time/chronicle.tsv"):
        c = r["case"]
        folder = u / "panel/branches" / c
        if c not in roots:
            roots[c] = budget(folder / "path-first", *initial[c])
        baseline, _, plain = roots[c]
        score64, work, score = budget(folder / r["actual"], *initial[c])
        require(
            score == int(r["score"]) and plain - score == int(r["gain"]),
            "quote mismatch",
        )
        key = (c, r["key"])
        require(key not in observed, "duplicate paid observation")
        observed[key] = {
            "case": c,
            "key": r["key"],
            "actual": r["actual"],
            "schedule": "early5",
            "gain": plain - score,
            "score": score,
            "price": int(r["price"]),
            "cap_gain": baseline - score64,
            "cap": score64,
            "work": work / 1e6,
            **{
                k: float(r[k])
                for k in ("p_win", "p_paths", "p_paid", "p_reply", "protect")
            },
        }
    for r in read_rows(u / "policy/offers.tsv"):
        key = r["case"], r["neutral_sha"] + "/" + r["child_sha"]
        if key in observed:
            yield {**observed[key], "parent": r["parent"]}


def run(u, check, watch):
    root = u / "time"
    tic = time.monotonic()
    while watch and not (root / "events.tsv").exists():
        require(time.monotonic() - tic < 2000, "traces incomplete")
        time.sleep(2)
    for k in ("lock.json", "scaled-lock.json"):
        for path, sha in read(root / k).items():
            require(digest(Path(path)) == sha, "changed forecast")
    rows = list(truth(u))
    require(len({r["case"] for r in rows}) == 64, "incomplete cases")
    if check:
        results = {(r["case"], r["arm"]): r for r in read_rows(u / "panel/results.tsv")}
        for r in rows:
            paid = results[r["case"], r["actual"]]
            require(
                r["score"] == int(paid["score"])
                and r["cap"] == int(paid["score64"])
                and round(r["work"] * 1e6) == int(paid["work"]),
                "independent work or endpoint drift",
            )
    table(root / "responses.tsv", rows, check)
    grade(
        root,
        "fresh",
        read_rows(root / "predictions.tsv") + read_rows(root / "scaled.tsv"),
        rows,
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    run(args.u.resolve(), args.check, args.watch)
