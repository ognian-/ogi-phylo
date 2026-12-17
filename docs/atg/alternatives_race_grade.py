"""Reconcile paired retention margins at each publication budget on the paid panel."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_race_model import ARMS, CAPS, CASES, CLOCKS, METHODS, MODELS, SEED
from frontier_actions import digest, read, require, table
from preserve_race_model import calendar, histories, settlement
from survive_predict import read_rows


def validate(root):
    for path in (
        root / "race/opening.json",
        root / "race/lock.json",
        root / "panel/audit.json",
    ):
        for p, sha in read(path).items():
            require(digest(Path(p)) == sha, "changed purchase")


def observed(v):
    specs = {r["case"]: r for r in read_rows(v / "panel/roster.tsv")}
    hist = histories(v)
    prefix = {(r["case"], r["arm"]): r for r in read_rows(v / "race/features.tsv")}
    require(len(hist) == 576 and len(prefix) == 192, "incomplete menu")
    for (c, a), row in prefix.items():
        require(
            hist[c, a, "step0"][-1] == (int(row["work"]), int(row["score"])),
            "prefix mismatch",
        )
    return specs, hist


def trace(h, c, room, price, leader, other):
    # The challenger receives the second pair before the leader's tail.
    elapsed = 0
    best = price
    front = price
    for segment, a in calendar(leader, other):
        states = h[c, a, segment]
        for charge, value in states:
            if elapsed + charge <= room:
                best = min(best, value)
                if a == leader:
                    front = min(front, value)
        elapsed += states[-1][0]
    solo = settlement(h, c, room, price, calendar(leader))
    require(solo <= front and best <= front, "invalid pair")
    first = sum(h[c, a, "step2"][-1][0] for a in (leader, other))
    return {
        "actual": solo - best,
        "extension": front - best,
        "delay": front - solo,
        "first": first,
        "full": elapsed,
        "solo": solo,
        "pair": best,
    }


def candidates(v, specs, h):
    for q in read_rows(v / "race/forecasts.tsv"):
        c, a, b = q["case"], q["leader"], q["parent"]
        cap = int(q["cap"])
        charge = int(specs[c]["work"]) + sum(h[c, t, "step0"][-1][0] for t in ARMS)
        room = int(q["room"])
        require(room == cap * 10**6 - charge and a != b, "budget discrepancy")
        prefix = h[c, a, "step0"][-1][1]
        event = trace(h, c, room, prefix, a, b)
        require(event["actual"] == event["extension"] - event["delay"], "decomposition")
        if room < 0:
            # No complete menu to choose from. Only earlier prefix publications are valid.
            partial = settlement(
                h,
                c,
                room + charge - int(specs[c]["work"]),
                int(specs[c]["admission"]),
                [("step0", k) for k in ARMS],
            )
            event["solo"] = event["pair"] = partial
        eligible = int(room >= 0)
        require(all(bool(q[m]) == bool(eligible) for m in MODELS), "missing forecast")
        yield {**q, **event, "funded": eligible}


def grouped(rows, cap):
    out = {c: {} for c in CASES}
    for r in rows:
        if int(r["cap"]) == cap:
            out[r["case"]][r["parent"]] = r
    require(all(len(s) == 2 for s in out.values()), "missing candidates")
    return out


def errors(rows):
    for k in CAPS:
        founders = grouped(rows, k)
        for tag in ("funded", "published"):
            subset = lambda q, tag=tag: (
                q["funded"] and (tag == "funded" or int(q["room"]) >= q["first"])
            )
            eligible = [
                x for batch in founders.values() for x in batch.values() if subset(x)
            ]
            if not eligible:
                continue
            actual = np.array([v["actual"] for v in eligible])
            for m in ("price", *MODELS):
                scores = lambda r, m=m: (
                    -float(r["gap"]) if m == "price" else float(r[m])
                )
                votes = []
                for batch in founders.values():
                    a, b = batch.values()
                    if subset(a) and subset(b) and a["actual"] != b["actual"]:
                        sign = (a["actual"] - b["actual"]) * (scores(a) - scores(b))
                        votes.append(float(0.5 + 0.5 * np.sign(sign)))
                z = np.array([scores(r) for r in eligible])
                yield {
                    "cap": k,
                    "scope": tag,
                    "method": m,
                    "n": len(actual),
                    "positive": int(sum(actual > 0)),
                    "negative": int(sum(actual < 0)),
                    "actual": float(actual.mean()),
                    "orderable": len(votes),
                    "accuracy": float(np.mean(votes)) if votes else "",
                    "predicted": float(z.mean()) if m != "price" else "",
                    "mae": float(np.mean(abs(z - actual))) if m != "price" else "",
                    "rmse": float(np.mean((z - actual) ** 2) ** 0.5)
                    if m != "price"
                    else "",
                }


def timing(v, h, rows):
    data = []
    for r in read_rows(v / "race/expenses.tsv"):
        c, a = r["case"], r["arm"]
        data.append(
            {**r, "first": h[c, a, "step2"][-1][0], "tail": h[c, a, "tail4"][-1][0]}
        )
    for scope, group, targets in (
        ("arm", data, ("first", "tail")),
        ("pair", [q for q in rows if int(q["cap"]) == 256], ("first", "full")),
    ):
        for target in targets:
            for clock in CLOCKS:
                y = np.array([r[target] for r in group]) / 1e6
                z = np.array([int(r[f"{clock}_{target}"]) for r in group]) / 1e6
                delta = z - y
                yield {
                    "scope": scope,
                    "target": target,
                    "clock": clock,
                    "n": len(y),
                    "actual": float(y.mean()),
                    "forecast": float(z.mean()),
                    "bias": float(delta.mean()),
                    "mae": float(np.mean(abs(delta))),
                    "rmse": float(np.mean(delta**2) ** 0.5),
                    "p90_absolute": float(np.quantile(abs(delta), 0.90)),
                }


def coverage(rows):
    for k in CAPS:
        batch = [r for r in rows if int(r["cap"]) == k and r["funded"]]
        for clock in CLOCKS:
            for stage in ("first", "full"):
                truth = np.array(
                    [r[stage] <= int(r["room"]) for r in batch], dtype=bool
                )
                gate = np.array(
                    [int(r[f"{clock}_{stage}"]) <= int(r["room"]) for r in batch],
                    dtype=bool,
                )
                yield {
                    "cap": k,
                    "clock": clock,
                    "stage": stage,
                    "pairs": len(batch),
                    "actual": int(truth.sum()),
                    "projected": int(gate.sum()),
                    "false_accept": int((gate & ~truth).sum()),
                    "false_reject": int((truth & ~gate).sum()),
                }


def policy_values(v, rows):
    plans = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(v / "race/decisions.tsv")
    }
    for cap in CAPS:
        for c, batch in grouped(rows, cap).items():
            ex = next(iter(batch.values()))
            best = max([0, *[r["actual"] for r in batch.values()]])
            for m in METHODS:
                if m == "single":
                    continue
                q = plans[c, m, cap]
                chosen = q["parent"]
                actual = batch[chosen]["actual"] if chosen else 0
                kind, _, clock = m.partition("-")
                available = [
                    r
                    for r in batch.values()
                    if not clock or int(r[clock + "_first"]) <= int(r["room"])
                ]
                leader_best = max([0, *[r["actual"] for r in available]])
                require(not chosen or batch[chosen] in available, "unaffordable choice")
                if kind in MODELS and chosen:
                    require(
                        float(batch[chosen][kind])
                        == max(float(x[kind]) for x in available)
                        > 0,
                        "choice drift",
                    )
                yield {
                    "case": c,
                    "cap": cap,
                    "method": m,
                    "parent": chosen,
                    "retained": int(bool(chosen)),
                    "published": int(
                        bool(chosen) and int(ex["room"]) >= batch[chosen]["first"]
                    ),
                    "score": ex["solo"] - actual,
                    "net": actual,
                    "extension": batch[chosen]["extension"] if chosen else 0,
                    "delay": batch[chosen]["delay"] if chosen else 0,
                    "opportunity": best,
                    "timing_loss": best - leader_best,
                    "choice_loss": leader_best - actual,
                    "missed": int(best > actual),
                    "foregone": int(best > 0 and not chosen),
                }


def aggregate(policy):
    for cap in CAPS:
        for m in METHODS:
            if m == "single":
                continue
            batch = [r for r in policy if r["method"] == m and r["cap"] == cap]
            require(len(batch) == 64, "incomplete method")
            out = {
                k: sum(r[k] for r in batch)
                for k in (
                    "retained",
                    "published",
                    "score",
                    "net",
                    "extension",
                    "delay",
                    "opportunity",
                    "timing_loss",
                    "choice_loss",
                    "missed",
                    "foregone",
                )
            }
            require(
                out["opportunity"]
                == out["net"] + out["timing_loss"] + out["choice_loss"],
                "regret",
            )
            yield {"cap": cap, "method": m, **out}


def interval(values):
    data = np.array(values)
    require(data.shape == (64,), "founder bootstrap")
    idx = np.random.default_rng(SEED).integers(0, 64, (5000, 64))
    lo, hi = np.percentile(data[idx].sum(1), [2.5, 97.5])
    return {
        "delta": int(data.sum()),
        "wins": int(sum(data > 0)),
        "losses": int(sum(data < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def contrasts(policy):
    decisions = {(s["case"], s["method"], s["cap"]): s for s in policy}
    for cap in CAPS:
        for model in ("residual-repeat", "residual-deadline"):
            for baseline in METHODS:
                if baseline in ("single", model):
                    continue
                changes = [
                    decisions[c, model, cap]["net"] - decisions[c, baseline, cap]["net"]
                    for c in CASES
                ]
                different = sum(
                    decisions[c, model, cap]["parent"]
                    != decisions[c, baseline, cap]["parent"]
                    for c in CASES
                )
                yield {
                    "cap": cap,
                    "model": model,
                    "baseline": baseline,
                    "changes": different,
                    **interval(changes),
                }


def grade(v, check):
    validate(v)
    specs, h = observed(v)
    rows = list(candidates(v, specs, h))
    policies = list(policy_values(v, rows))
    outputs = {
        "candidates": rows,
        "errors": errors(rows),
        "times": timing(v, h, rows),
        "deadlines": coverage(rows),
        "valuation": policies,
        "values": aggregate(policies),
        "contrasts": contrasts(policies),
    }
    for label, batch in outputs.items():
        path = v / "race" / f"{label}.tsv"
        data = list(batch)
        table(path, data, check=check or path.exists())
        print(label, len(data), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("v", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    start = time.monotonic()
    while args.watch and not (args.v / "panel/audit.json").exists():
        require(time.monotonic() - start < 1800, "missing audit")
        time.sleep(2)
    grade(args.v.resolve(), args.check)
