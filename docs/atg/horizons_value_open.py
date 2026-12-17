"""Pay the fixed planners using only published stop checkpoints. Seal before grading."""

import argparse
from pathlib import Path
from time import process_time_ns

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, require
from horizons_value_fit import history
from horizons_value_policy import BUDGET, Model, evaluate, native, select
from stitches_rights import fee, owner, save


def signature(mark):
    return (
        mark.order,
        mark.total,
        mark.used,
        mark.prices,
        mark.probes,
        tuple(digest(p) if p else "" for p in mark.paths),
        mark.witness,
        mark.source,
    )


def estimates(info, heads):
    for j, d in enumerate(heads):
        fixed = {
            name: d[name] for name in ("native", "flat", "reversed", "kernel", "pooled")
        }
        fixed.update({"w" + str(b): v for b, v in zip(BUDGET, d["curve"], strict=True)})
        for name, (p, s, v) in fixed.items():
            yield {
                **info,
                "cursor": j,
                "model": name,
                "probability": int(p),
                "size": int(s),
                "return": int(v),
                "work_pred": d["fee"],
            }


def vote(model, root, k, period):
    loc = root / "live" / k[0] / k[1]
    scores = []
    votes = []
    timings = []
    decisions = {}
    paid = None
    for order in ("01", "01" + "0" * period, "01" + "1" * period):
        tic = process_time_ns()
        seq = history(loc / order, order)
        if order == "01":
            require(len(seq) == 2, "missing probes")
            paid = [signature(s) for s in seq]
        else:
            require([signature(s) for s in seq[:2]] == paid, "different paid start")
        initial = order == "01"
        info = {"group": k[0], "case": k[1], "prefix": order}
        if len(seq) == len(order):
            mark = seq[-1]
            jobs = period * (4 if initial else 2)
            result, v, data = evaluate(model, mark, jobs, k)
            require(result["cursor"] == v["native"], "token")
            decisions[order] = v | {"native_stop": result["stop"]}
            votes.append({**info, **result})
            scores.extend(estimates({**info, "jobs": jobs}, data))
            if initial:
                half = jobs // 2
                near = model.measures(mark, half) if mark.complete() else []
                scores.extend(estimates({**info, "jobs": half}, near))

                arm = native(mark, half, near)["cursor"]
        timings.append({**info, "work": fee(process_time_ns() - tic)})
    picks = select(decisions, period)
    mid = "01" + str(arm) * period
    picks["native_half"] = mid
    picks["native_near"] = (
        mid + str(decisions[mid]["native"] if mid in decisions else arm) * period
    )
    choices = []
    for method, policy in picks.items():
        first = policy[2:3] if policy.startswith("01") else ""
        review = (
            policy[: 2 + period]
            if len(policy) > 2 + period and policy.startswith("01")
            else ""
        )
        consult = review if method.endswith(("_review", "_stop", "_near")) else ""
        if method in ("native_stop", "rate_stop") and len(policy) == 2 + period:
            consult = policy
        choices.append(
            {
                "group": k[0],
                "case": k[1],
                "method": method,
                "policy": policy,
                "first": first,
                "consult": consult,
            }
        )
    return votes, scores, choices, timings


def dispatch(root, period, check):
    q = root / "value"
    study = root / "panel"
    if period == 3:
        study = study / "long"
    target = q / ("short" if period == 1 else "long")
    target.mkdir(exist_ok=True)
    inputs = [
        q / "lock.json",
        q / "training.json",
        study / "launch.json",
        study / "stops.json",
    ]
    for p in inputs:
        verify_pins(p)
    # No final trajectories, stop-verification results or proof metadata enter the forecast.
    roster = sorted(
        owner(r) for r in read_rows(study / "schedule.tsv") if r["policy"] == "01"
    )
    require(len(roster) == len(set(roster)) == 80, "roster")
    tic = process_time_ns()
    model = Model(root)
    setup = fee(process_time_ns() - tic)
    tables = [[], [], [], []]
    for k in roster:
        for t, rows in zip(tables, vote(model, study, k, period), strict=True):
            t.extend(rows)
    for name, rows in zip(
        ("votes", "scores", "choices", "timing", "setup"),
        [*tables, [{"work": setup}]],
        strict=True,
    ):
        f = target / (name + ".tsv")
        if name in ("timing", "setup") and f.exists():
            old = read_rows(f)
            require(
                len(old) == len(rows)
                and all(
                    all(r[k] == v for k, v in x.items() if k != "work")
                    for r, x in zip(old, rows, strict=True)
                ),
                "timing coverage",
            )
        else:
            save(f, rows, check)
        inputs.append(f)
    seal(target / "choices.json", inputs, check)
    print(target, [len(t) for t in tables])


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--long", action="store_true")
    args = p.parse_args()
    dispatch(args.archive.resolve(), 3 if args.long else 1, args.check)
