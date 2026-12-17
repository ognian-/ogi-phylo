"""Audit matched receipts and forecast signed challenger contrasts on paid reserve calls."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_race_grade import observed, trace, validate
from alternatives_race_guard import execute, reconcile, records
from alternatives_race_jobs import trace as matched_jobs
from cursors_race_model import ARMS, CAPS, CASES, METHODS, RANKERS, SEED
from frontier_actions import require, table
from survive_predict import read_rows


def interval(changes):
    x = np.array(changes)
    require(x.shape == (64,), "require one difference per founder")
    ids = np.random.default_rng(SEED).integers(0, 64, (5000, 64))
    lo, hi = np.percentile(x[ids].sum(1), [2.5, 97.5])
    return {
        "saving": int(x.sum()),
        "wins": int(sum(x > 0)),
        "losses": int(sum(x < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def plans(w):
    rows = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(w / "race/decisions.tsv")
    }
    require(len(rows) == len(CASES) * len(METHODS) * len(CAPS), "short schedule")
    for c in CASES:
        for k in CAPS:
            votes = {bool(rows[c, m, k]["parent"]) for m in RANKERS}
            require(len(votes) == 1, "unequal abstention")
    return rows


def priced(w, specs, h):
    history = {(r["case"], r["arm"]): r for r in read_rows(w / "panel/history.tsv")}
    for r in read_rows(w / "race/forecasts.tsv"):
        c, a, b, cap = r["case"], r["leader"], r["parent"], int(r["cap"])
        charge = int(specs[c]["work"]) + sum(h[c, t, "step0"][-1][0] for t in ARMS)
        room = int(r["room"])
        require(room == cap * 10**6 - charge and a != b, "invalid budget")
        best = h[c, a, "step0"][-1][1]
        event = trace(h, c, room, best, a, b)
        event["pair_work"] = event.pop("full")
        require(not event.keys() & r.keys(), "measurement masks prediction")
        require(event["actual"] == event["extension"] - event["delay"], "lost time")
        if room < 0:
            # There is no challenger decision on this budget.
            for f in ("solo", "pair", "actual", "extension", "delay"):
                event[f] = ""
        require(all(bool(r[m]) == (room >= 0) for m in RANKERS), "forecast coverage")
        sealed = int(r["deadline_first"]) <= room
        require(int(r["eligible"]) == sealed, "reconstructed eligibility")
        yield {
            **r,
            **{
                f"lead{k}": int(history[c, a][f"score{k}"])
                - int(history[c, b][f"score{k}"])
                for k in (2, 4, 6, 8)
            },
            "funded": int(room >= 0),
            "covered": int(bool(specs[c]["floor"])),
            **event,
        }


def ranking(q):
    """Split by information visible at opening. Include *both* eligible challengers, even on a purchase veto."""
    cohort = defaultdict(list)
    for r in q:
        if r["funded"]:
            cohort[int(r["cap"]), r["case"]].append(r)
    for (cap, c), pair in cohort.items():
        a, b = pair
        gap = int(b["gap"]) - int(a["gap"])
        require(gap >= 0, "wrong price order")
        truth = a["actual"] - b["actual"]
        for m in RANKERS:
            delta = float(a[m]) - float(b[m])
            pick = a if delta >= 0 else b
            yield {
                "cap": cap,
                "case": c,
                "method": m,
                "leader": a["leader"],
                "left": a["parent"],
                "right": b["parent"],
                "gap": gap,
                "covered": a["covered"],
                "eligible": int(a["eligible"]) + int(b["eligible"]),
                "observed": truth,
                "predicted": delta,
                "correct": float(0.5 + 0.5 * np.sign(truth * delta)) if truth else "",
                "regret": max(a["actual"], b["actual"]) - pick["actual"],
                **{
                    f"delta{k}": max(0, a[f"lead{k}"]) - max(0, b[f"lead{k}"])
                    for k in (4, 6, 8)
                },
            }


def stratify(rows):
    for cap in CAPS:
        for m in RANKERS:
            all_rows = [r for r in rows if r["cap"] == cap and r["method"] == m]
            for tag in ("all", "tie", "ordered", "covered", "uncovered", "both"):
                subset = [
                    r
                    for r in all_rows
                    if {
                        "all": True,
                        "tie": r["gap"] == 0,
                        "ordered": r["gap"] > 0,
                        "covered": r["covered"],
                        "uncovered": not r["covered"],
                        "both": r["eligible"] == 2,
                    }[tag]
                ]
                signs = [r["correct"] for r in subset if r["observed"]]
                e = np.array([r["predicted"] - r["observed"] for r in subset])
                yield {
                    "cap": cap,
                    "method": m,
                    "scope": tag,
                    "n": len(subset),
                    "nonzero": len(signs),
                    "accuracy": float(np.mean(signs)) if signs else "",
                    "mae": float(np.mean(abs(e))) if subset else "",
                    "rmse": float(np.sqrt(np.mean(e**2))) if subset else "",
                    "regret": sum(r["regret"] for r in subset),
                    "later": sum(bool(r["delta8"]) and not r["delta4"] for r in subset),
                    "reversed": sum(r["delta4"] * r["delta8"] < 0 for r in subset),
                }


def clock(w, h, specs):
    entries = {
        (r["case"], r["arm"]): int(r["opening"])
        for r in read_rows(w / "race/entries.tsv")
    }
    bank = defaultdict(list)
    for row in read_rows(w / "race/expenses.tsv"):
        c, a = row["case"], row["arm"]
        for segment, stage in (
            ("step0", "opening"),
            ("step2", "first"),
            ("tail4", "tail"),
        ):
            key = bool(specs[c]["floor"])
            actual = h[c, a, segment][-1][0]
            for rule in ("prior",) if segment == "step0" else ("repeat", "deadline"):
                estimate = (
                    entries[c, a] if rule == "prior" else int(row[f"{rule}_{stage}"])
                )
                for status in ("all", "covered" if key else "uncovered"):
                    bank[stage, status, rule].append((actual, estimate))
    for (stage, status, rule), batch in bank.items():
        y, z = np.array(batch).T / 1e6
        e = z - y
        yield {
            "stage": stage,
            "scope": status,
            "clock": rule,
            "n": len(batch),
            "actual": float(y.mean()),
            "bias": float(e.mean()),
            "mae": float(np.mean(abs(e))),
            "p90": float(np.quantile(abs(e), 0.90)),
        }


def settle(w, policy, candidates):
    events, specs = records(w)
    lookup = {(r["case"], int(r["cap"]), r["parent"]): r for r in candidates}
    costs = {(r["case"], r["arm"]): r for r in read_rows(w / "race/expenses.tsv")}
    external = {
        (r["case"], r["method"], int(r["cap"])): r
        for r in read_rows(w / "panel/schedules.tsv")
    }
    require(external.keys() == policy.keys(), "policy support")
    for key, p in policy.items():
        c, m, k = key
        chosen = p["parent"]
        action = lookup[c, k, chosen] if chosen else None
        if action:
            require(
                int(action["eligible"]) and action["leader"] == p["incumbent"],
                "unpaid challenger",
            )
        for gate in ("soft", "hard", "deadline"):
            result = execute(events, costs, p, int(specs[c]["admission"]), k, gate)
            if gate != "deadline":
                reconcile(result, external[key], k, gate)
            if gate == "soft" and action:
                require(result["score"] == action["pair"], "wrong score")
            yield {
                "case": c,
                "cap": k,
                "method": m,
                "guard": gate,
                "parent": chosen,
                "covered": int(bool(specs[c]["floor"])),
                "initial": int(specs[c]["floor"] or 0),
                "extension": action["extension"] if gate == "soft" and action else 0,
                "delay": action["delay"] if gate == "soft" and action else 0,
                **result,
            }


def summarize(rows):
    groups = defaultdict(dict)
    for r in rows:
        groups[r["cap"], r["guard"], r["method"]][r["case"]] = r
    for (cap, gate, m), batch in groups.items():
        obs = list(batch.values())
        require(
            len(obs) == 64 and all(r["lower"] >= r["initial"] for r in obs),
            "lost owner",
        )
        yield {
            "cap": cap,
            "guard": gate,
            "method": m,
            "bought": sum(bool(r["parent"]) for r in obs),
            **{
                k: sum(r[k] for r in obs)
                for k in ("score", "extension", "delay", "jobs", "used", "overrun")
            },
            "overruns": sum(bool(r["overrun"]) for r in obs),
            "late": sum(
                r["overrun"] > 0 and r["final"] in ("step2", "tail4") for r in obs
            ),
            "owners": sum(r["lower"] > 0 for r in obs),
            "matched": sum(r["lower"] - r["initial"] for r in obs if r["covered"]),
        }


def comparisons(rows):
    data = {(r["case"], r["method"], r["cap"], r["guard"]): r for r in rows}
    for k in CAPS:
        for gate in ("soft", "hard", "deadline"):
            for m in METHODS:
                for base in ("linear", "leader"):
                    if m == base:
                        continue
                    a = [data[c, m, k, gate] for c in CASES]
                    b = [data[c, base, k, gate] for c in CASES]
                    delta = [y["score"] - x["score"] for x, y in zip(a, b, strict=True)]
                    if gate == "soft" and base == "leader" and m != "single":
                        require(
                            all(
                                d == x["extension"] - x["delay"]
                                for d, x in zip(delta, a, strict=True)
                            ),
                            "missed delay",
                        )
                    yield {
                        "cap": k,
                        "guard": gate,
                        "method": m,
                        "base": base,
                        "switches": sum(
                            x["parent"] != y["parent"]
                            for x, y in zip(a, b, strict=True)
                        ),
                        "gained": sum(
                            bool(x["lower"]) and not y["lower"]
                            for x, y in zip(a, b, strict=True)
                        ),
                        "lost": sum(
                            not x["lower"] and bool(y["lower"])
                            for x, y in zip(a, b, strict=True)
                        ),
                        "floor_change": sum(
                            x["lower"] - y["lower"]
                            for x, y in zip(a, b, strict=True)
                            if x["lower"] and y["lower"]
                        ),
                        **interval(delta),
                    }


def by_jobs(w, policy):
    data, _ = records(w)
    for j in (8, 10, 12):
        paid = {
            m: [matched_jobs(data, policy[c, m, 256], j) for c in CASES]
            for m in METHODS
            if j == 8 or m != "single"
        }
        for m, batch in paid.items():
            yield {
                "method": m,
                "jobs": j,
                **{f: sum(r[f] for r in batch) for f in ("score", "used", "launched")},
                "owners": sum(bool(r["lower"]) for r in batch),
                **interval(
                    [
                        x["score"] - y["score"]
                        for x, y in zip(paid["leader"], batch, strict=True)
                    ]
                ),
            }


def process(w):
    validate(w)
    specs, h = observed(w)
    policy = plans(w)
    q = list(priced(w, specs, h))
    order = list(ranking(q))
    rows = list(settle(w, policy, q))
    return {
        "candidates": q,
        "ranking": order,
        "strata": stratify(order),
        "clock": clock(w, h, specs),
        "receipts": rows,
        "totals": summarize(rows),
        "comparisons": comparisons(rows),
        "jobs": by_jobs(w, policy),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in process(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        records_out = list(batch)
        table(path, records_out, check=args.check or path.exists())
        print(name, len(records_out))
