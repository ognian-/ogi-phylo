"""Match the number of published jobs on the locked 256M calendars."""

import argparse
from pathlib import Path

from alternatives_race_grade import interval, validate
from alternatives_race_guard import records
from alternatives_race_model import CASES, METHODS
from frontier_actions import require, table
from preserve_race_model import calendar
from survive_predict import read_rows


def trace(grouped, plan, target):
    """Stop at a job publication. Charge any started tail even if it runs past it."""
    c = plan["case"]
    route = [("initial", "initial")]
    route.extend(("step0", arm) for arm in plan["prefix"].split(","))
    route.extend(calendar(plan["incumbent"], plan["parent"]))
    jobs = used = lower = 0
    score = float("inf")
    for segment, arm in route:
        rows = grouped[c, arm, segment]
        for r in rows:
            score = min(score, r["price"])
            lower = max(lower, r["lower"])
            if jobs + r["jobs"] == target:
                return {
                    "score": score,
                    "lower": lower,
                    "published_work": used + r["work"],
                    "used": used + rows[-1]["work"],
                    "launched": jobs + rows[-1]["jobs"],
                }
        jobs += rows[-1]["jobs"]
        used += rows[-1]["work"]
    raise ValueError("unreachable job publication")


def matched(v):
    validate(v)
    grouped, _ = records(v)
    plans = {
        (r["case"], r["method"]): r
        for r in read_rows(v / "race/decisions.tsv")
        if r["cap"] == "256"
    }
    rows, totals = [], []
    for k in (8, 10, 12):
        scores = {}
        for m in METHODS:
            if k > 8 and m == "single":
                continue
            obs = [
                dict(case=c, method=m, jobs=k, **trace(grouped, plans[c, m], k))
                for c in CASES
            ]
            require(
                all(
                    r["lower"] <= r["score"]
                    and r["published_work"] <= r["used"]
                    and k <= r["launched"] <= k + 2
                    for r in obs
                ),
                "invalid job settlement",
            )
            rows.extend(obs)
            scores[m] = obs
        for m, obs in scores.items():
            gains = [
                a["score"] - b["score"]
                for a, b in zip(scores["leader"], obs, strict=True)
            ]
            require(
                m == "single" or k != 8 or all(x == 0 for x in gains), "unequal prefix"
            )
            totals.append(
                dict(
                    method=m,
                    jobs=k,
                    owners=sum(bool(r["lower"]) for r in obs),
                    **{
                        f: sum(r[f] for r in obs)
                        for f in ("score", "published_work", "used", "launched")
                    },
                    **interval(gains),
                )
            )
    return {"job_events": rows, "job_totals": totals}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("v", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in matched(args.v.resolve()).items():
        path = args.v / "race" / f"{name}.tsv"
        table(path, batch, check=args.check or path.exists())
