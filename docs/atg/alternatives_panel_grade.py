"""Settle frozen policies and matched controls on each paid founder, preserving proof owners."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from alternatives_panel_pay import assemble, endpoints, settle
from alternatives_panel_plan import ARMS, CAPS, CASES, METHODS, SEED
from alternatives_panel_runs import choices
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from preserve_panel_grade import intake
from preserve_panel_owners import credential
from reach_panel_runs import pin
from survive_predict import read_rows


def exposure(r, cap):
    """Primary budget-specific outcomes. Keep cases without evidence separate."""
    lower = r[f"score{cap}_lower"] or 0
    retained = r[f"retained{cap}"] or 0
    floor = r["initial_lower"] or 0
    hard = r[f"hard{cap}_lower"] or 0
    require(lower >= floor and hard >= floor, "missing common floor")
    return {
        "case": r["case"],
        "method": r["method"],
        "cap": cap,
        "score": r[f"score{cap}"],
        "hard": r[f"hard{cap}"],
        "planned": r[f"planned{cap}"],
        "full": r[f"full{cap}"],
        "uncapped": r["score"],
        "uncapped_work": r["work"],
        "uncapped_jobs": r["jobs"],
        "used": r[f"used{cap}"],
        "launched": r[f"launched{cap}"],
        "calls": r[f"calls{cap}"],
        "jobs": r[f"score{cap}_jobs"],
        "paid": r[f"score{cap}_paid"],
        "verify": r[f"verify{cap}"],
        "hard_used": r[f"hard{cap}_paid"],
        "hard_jobs": r[f"hard{cap}_jobs"],
        "overrun": r[f"overrun{cap}"],
        "overruns": int(r[f"overrun{cap}"] > 0),
        "dropped": r[f"dropped{cap}"],
        "dropped_proof": r[f"dropped_proof{cap}"],
        "dropped_saving": r[f"kept{cap}"] - r[f"score{cap}"],
        "owned": int(lower > 0),
        "hard_owned": int(hard > 0),
        "recovered": int(lower > 0 and not floor),
        "strict": int(lower > floor > 0),
        "gain": lower - floor if floor else 0,
        "hard_gain": hard - floor if floor else 0,
        "dropped_gain": lower - retained if retained else 0,
        "dropped_unique": int(bool(lower) and not retained),
    }


def evaluate(q):
    root = q / "panel"
    decision = choices(q)
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(q / "paired/cost.tsv")}
    fit = round(read(q / "race/cost.json")["cpu_s"] * 1e9 / len(CASES))
    states = defaultdict(list)
    for r in read_rows(root / "checkpoints.tsv"):
        states[r["case"], r["arm"], r["segment"]].append(r)
    lookup = {}
    for r in read_rows(root / "segments.tsv"):
        key = r["case"], r["arm"], r["segment"]
        require(key not in lookup and key in states, "bad ledger")
        lookup[key] = r, states[key]
    records = []
    controls = []
    for spec in read_rows(root / "roster.tsv"):
        c = spec["case"]
        start = int(spec["admission"])
        initial = intake(spec)
        require(
            initial.pop("construct_work") == 0 and int(spec["work"]) <= min(CAPS) * 1e6,
            "bootstrap outside smallest cap",
        )
        rank = tuple(
            sorted(ARMS, key=lambda a: (int(lookup[c, a, "step0"][0]["score"]), a))
        )
        static = {
            "fixed": (ARMS[:2], ARMS[:2]),
            "all": (ARMS, rank),
            "none": (("none",), ("none",)),
            "compensation": (("compensation",), ("compensation",)),
        }
        cache = {}
        for m in (*METHODS, *static):
            for cap in CAPS:
                pair = static[m] if m in static else decision[c, m, cap]
                prefix, suffix = pair
                trained = (
                    m.startswith(("linear-", "residual-", "shuffle-"))
                    or m == "price-deadline"
                )
                key = pair, trained
                if key not in cache:
                    calls, bill = assemble(
                        spec,
                        lookup,
                        menu[c] if prefix != ("none",) else 0,
                        fit if trained else 0,
                        prefix,
                        suffix,
                        initial,
                    )
                    final = settle(calls, start, bill["work"])
                    row = {
                        **bill,
                        **{k: final[k] for k in ("score", "witness", "proof", "lower")},
                    }
                    for cut in CAPS:
                        row.update(endpoints(calls, start, cut))
                    cache[key] = row
                r = {
                    "case": c,
                    "method": m,
                    "cap": cap,
                    "prefix": ",".join(prefix),
                    "continuation": ",".join(suffix),
                    "start": start,
                    "initial_lower": int(spec["floor"] or 0) or "",
                    **cache[key],
                }
                for kind, proof in (("score", "proof"), ("hard", "hard_proof")):
                    evidence = r[f"{proof}{cap}"]
                    lower = r[f"{kind}{cap}_lower"]
                    require(bool(evidence) == bool(lower), "unbacked certificate")
                    if evidence:
                        value, _ = credential(
                            Path(evidence), spec["alignment"], spec["reference"]
                        )
                        require(value == lower, "wrong lower owner")
                (records if m in METHODS else controls).append(r)
    return records, controls


def aggregate(rows):
    by = defaultdict(dict)
    for r in rows:
        key = r["method"], r["cap"]
        require(r["case"] not in by[key], "duplicate result")
        by[key][r["case"]] = r
    draws = np.random.default_rng(SEED).integers(len(CASES), size=(5000, len(CASES)))
    totals = []
    contrasts = []
    for (m, cap), panel in by.items():
        require(set(panel) == set(CASES), "cohort mismatch")
        totals.append(
            {
                "method": m,
                "cap": cap,
                "n": len(CASES),
                **{
                    k: sum(r[k] for r in panel.values())
                    for k in panel[CASES[0]]
                    if k not in ("case", "cap", "method")
                },
            }
        )
        if not m.startswith("residual") and m not in (
            "price",
            "fixed",
            "leader",
            "linear-repeat",
        ):
            continue
        for ref, other in by:
            if other != cap or ref == m:
                continue
            for key in ("score", "hard", "planned", "full", "uncapped", "used", "gain"):
                sign = -1 if key == "gain" else 1
                delta = np.array(
                    [sign * (by[ref, cap][c][key] - panel[c][key]) for c in CASES]
                )
                lo, hi = np.percentile(delta[draws].sum(axis=1), [2.5, 97.5])
                contrasts.append(
                    {
                        "reference": ref,
                        "method": m,
                        "cap": cap,
                        "key": key,
                        "saving": int(delta.sum()),
                        "wins": int(sum(delta > 0)),
                        "ties": int(sum(delta == 0)),
                        "losses": int(sum(delta < 0)),
                        "low": float(lo),
                        "high": float(hi),
                    }
                )
    return totals, contrasts


def run(q, check):
    root = q / "panel"
    files = [root / "audit.json", q / "race/lock.json", q / "paired/lock.json"]
    for path in files:
        pin(path)
    files.extend(
        [
            Path(__file__),
            *[
                Path(__file__).with_name(k + ".py")
                for k in (
                    "alternatives_panel_pay",
                    "alternatives_panel_runs",
                    "preserve_panel_grade",
                    "preserve_panel_owners",
                    "response_schedule_lock",
                )
            ],
        ]
    )
    schedules, controls = evaluate(q)
    results = [exposure(r, r["cap"]) for r in schedules + controls]
    totals, contrasts = aggregate(results)
    for name, rows in (
        ("schedules", schedules),
        ("controls", controls),
        ("results", results),
        ("totals", totals),
        ("contrasts", contrasts),
    ):
        path = root / (name + ".tsv")
        if not path.exists() and not check:
            tmp = path.with_suffix(".part")
            table(tmp, rows)
            tmp.rename(path)
        table(path, rows, check=True)
        files.append(path)
        print(name, len(rows), digest(path), flush=True)
    seal(root / "grade.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
