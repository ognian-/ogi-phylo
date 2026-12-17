"""Reconcile each selected history, both endpoints and the complete acquisition reserve."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from frontier_actions import digest, ledger, read, require, table
from futures_race_metrics import auc
from futures_tail_fit import MODES, probe
from reversals_race_fit import issue
from reversals_race_geometry import SEED
from reversals_race_history import SIZES, members
from stitches_rights import fee, owner

RESERVE = 4_000_000


def locked(r):
    root = r / "race"
    for path in ("training", "opening", "lock"):
        verify_pins(root / (path + ".json"))
    rows = read(root / "design.json")
    model = read(root / "model.json")
    data = [d for row in rows for d in issue([row], model)]
    table(root / "decisions.tsv", data, check=True)
    by = {(owner(d), d["method"]): d for d in data}
    require(len(by) == len(data) == 14 * 80, "decision count")
    costs = {owner(c): int(c["work"]) for c in read_rows(root / "cost.tsv")}
    for p in read_rows(root / "cost.tsv"):
        require(
            costs[owner(p)]
            == fee(int(p["trace_ns"]) + int(p["inference_ns"]))
            <= RESERVE,
            "unpaid predictor",
        )
    return by, {owner(x): x for x in rows}, costs


def bindings(folder):
    run = folder / "run"
    admission = run / "grammar-000001/witness.pb"
    if not admission.exists():
        admission = run / "grammar-000000/witness.pb"
    files = [admission]
    for i in range(2):
        part = run / f"search-{i:06d}"
        files.append(run / f"cursor-{i:06d}.pb")
        files.extend(Path(e["path"]) for e in ledger(part) if e["event"] == "cursor")
        files.append(part / "witness.pb")
    return [digest(f) for f in files]


def inspect(root, sample, schedules=MODES, cap=56_000_000):
    def group(file):
        return {owner(q): q for q in read_rows(file)}

    parent = root if root.name == "panel" else root.parent
    paid = [
        group(parent / "rights" / (k + ".tsv")) for k in ("opening", "tbr", "label")
    ]
    outcomes = {}
    for mode in schedules:
        path = root / ("live-" + mode + ".tsv")
        cohort = group(path)
        for k, r in cohort.items():
            first, left, right = [p[k] for p in paid]
            evidence = [first, left, right, r]
            start = sum(
                int(p["work"]) + int(p.get("charge", 0)) for p in evidence[:-1]
            ) + int(first["generator"])
            folder = Path(r["folder"])
            q = sample[k]
            require(
                folder == root / "live" / k[0] / k[1] / mode
                and r["policy"] == mode
                and mode.startswith(r["order"])
                and r["order"].startswith("01"),
                "wrong path",
            )
            require(
                [[a, b] for a, b in probe(folder)] == q["pair"]
                and bindings(folder) == q["pins"],
                "physical prefix mismatch",
            )
            require(
                int(r["spent"]) == start
                and start + int(r["work"]) + RESERVE
                == int(r["total"])
                <= cap
                == start + int(r["limit"]) + RESERVE,
                "bill",
            )
            low = max(int(p["lower"] or 0) for p in evidence)
            require(
                low
                == int(r["floor"])
                <= int(r["price"])
                == min(int(p["price"]) for p in evidence)
                and any(
                    p["folder"] == r["issuer"] and int(p["lower"] or 0) == low
                    for p in evidence
                ),
                "owner",
            )
            require(digest(folder / "check.stdout") == r["receipt"], "changed receipt")
            steps = [e for e in ledger(folder / "run") if e["event"] == "commit"]
            chart = [e for e in steps if e["reason"] == "search"]
            require(
                len(chart) >= 2
                and chart[1]["total"] == q["prices"][2][2]
                and steps[-1]["total"] == int(r["price"]),
                "wrong chart",
            )
            key = (k, mode)
            outcomes[key] = {
                **{
                    name: int(r[name])
                    for name in (
                        "price",
                        "jobs",
                        "floor",
                        "total",
                        "spent",
                        "proof_work",
                        "verify",
                    )
                },
                "retained": int(low > int(r["lower"] or 0)),
                "start": chart[1]["online_used"] + RESERVE + start,
                "after": chart[2]["total"] if len(chart) >= 3 else chart[1]["total"],
                "chart_pin": chart[1]["source_sha256"],
                "issuer": r["issuer"],
                "folder": folder,
            }
    for k in sample:
        group_rows = [outcomes[k, p] for p in schedules]
        require(
            all(
                len({z[key] for z in group_rows}) == 1
                for key in ("spent", "start", "chart_pin")
            ),
            "unmatched chart",
        )
    return outcomes


def interval(a, draw):
    low, high = np.quantile(a[draw].sum(1), [0.025, 0.975])
    return float(low), float(high)


def summarize(rows, ref, draw):
    def field(side, key):
        return np.array([a[key] for a in side])

    outcome = field(rows, "margin")
    y = field(rows, "target")
    predicted = field(rows, "choose")
    current = field(ref, "choose")
    gain = field(ref, "price") - field(rows, "price")
    require(np.array_equal(gain, (predicted - current) * y), "forced differential")
    correct = y * (2 * predicted - 1) > 0
    low, high = interval(gain, draw)
    monetary = field(rows, "total") - field(ref, "total")
    floor = field(rows, "floor") - field(ref, "floor")
    fl, fh = interval(floor, draw)
    sl, sh = interval(monetary, draw)
    regret = np.maximum(y, 0) - predicted * y
    moved = predicted != current
    positive = y != 0
    missed = np.maximum(y, 0) - current * y
    residual = outcome - field(ref, "margin")
    delta = 2 * residual * (y - field(ref, "margin")) - residual**2
    return {
        "n": len(rows),
        "strict": int(positive.sum()),
        "correct": int(correct.sum()),
        "auc": auc(outcome[positive], y[positive] > 0),
        "mae": float(np.abs(outcome - y).mean()),
        "sse_gain": float(delta.sum()),
        "sse_trim": float(delta.sum() - delta[np.argmax(np.abs(delta))]),
        "regret": int(regret.sum()),
        "opportunity": int(missed.sum()),
        "switched": int(moved.sum()),
        "same": int((~moved).sum()),
        "wins": int(sum(gain > 0)),
        "losses": int(sum(gain < 0)),
        "gross": int(sum(gain[gain > 0])),
        "waste": int(-sum(gain[gain < 0])),
        "net": int(sum(gain)),
        "low": low,
        "high": high,
        "without_one": int(sum(gain) - gain[np.argmax(np.abs(gain))]),
        "work_delta": int(monetary.sum()),
        "work_low": sl,
        "work_high": sh,
        "lb_delta": int(floor.sum()),
        "lb_low": fl,
        "lb_high": fh,
        **{
            k: int(field(rows, k).sum())
            for k in (
                "price",
                "floor",
                "total",
                "jobs",
                "full",
                "retained",
                "start",
                "fee",
            )
        },
    }


def select(decisions, sample, costs, trials, paths, reference="price"):
    details = []
    for (key, method), r in decisions.items():
        if key not in sample:
            continue
        a, b = [trials[key, p] for p in paths]
        take = r["choose"]
        p = (a, b)[take]
        delta = a["price"] - b["price"]
        details.append(
            {
                **r,
                "route": paths[take],
                "target": delta,
                "fee": costs[key],
                "full": int(p["jobs"] == 2 * len(paths[take])),
                "first_gap": a["after"] - b["after"],
                "profit": (take - decisions[key, reference]["choose"]) * delta,
                **{
                    k: p[k]
                    for k in ("price", "floor", "retained", "total", "start", "jobs")
                },
            }
        )
    return details


def grade(details):
    for group in SIZES:
        for scope in ("all", "far", "close"):
            market = [
                r
                for r in details
                if r["group"] == group
                and (scope == "all" or (abs(r["gap"]) >= 2) == (scope == "far"))
            ]
            methods = sorted({r["method"] for r in market})
            buckets = {m: [r for r in market if r["method"] == m] for m in methods}
            if not buckets:
                continue
            n = len(buckets["price"])
            draw = np.random.default_rng(SEED).integers(n, size=(5000, n))
            for m, rows in buckets.items():
                for control in ("price", "greedy4", "direct", "shuffle", "reverse"):
                    ref = buckets[control]
                    require(
                        list(map(owner, rows)) == list(map(owner, ref)),
                        "founder mismatch",
                    )
                    yield {
                        "group": group,
                        "scope": scope,
                        "method": m,
                        "control": control,
                        **summarize(rows, ref, draw),
                    }


def run(fn):
    cli = argparse.ArgumentParser(description=fn.__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.r.resolve() / "race"
    for k, items in fn(args.r.resolve()).items():
        values = list(items)
        path = root / (k + ".tsv")
        table(path, values, check=args.check or path.exists())
        print(k, len(values), flush=True)


def primary(r):
    decisions, rows, costs = locked(r)
    trials = inspect(r / "panel", rows)
    require(set(rows) == set(members()), "truncated cohort")
    detail = select(decisions, rows, costs, trials, MODES)
    return {"selected": detail, "summary": grade(detail)}


if __name__ == "__main__":
    run(primary)
