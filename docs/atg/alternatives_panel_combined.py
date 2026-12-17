"""Combine the bootstrap-status intervention with the temporal suffix guard after grading."""

import argparse
from pathlib import Path

from alternatives_panel_final import PRODUCTION
from alternatives_panel_plan import CASES
from alternatives_panel_trigger import unresolved
from construct_panel_donors import seal
from frontier_actions import digest, require, table
from preserve_panel_owners import credential
from reach_panel_runs import pin
from survive_predict import read_rows


def run(q, check):
    root = q / "panel"
    base = root / "rescue"
    guard = q / "race/guard_events.tsv"
    files = [root / "grade.json", base / "final.json", base / "status/audit.json"]
    for f in files:
        pin(f)
    files.extend(
        [Path(__file__), guard, Path(__file__).with_name("alternatives_race_guard.py")]
    )
    data = read_rows(base / "routes.tsv") + read_rows(base / "status/routes.tsv")
    modes = sorted({r["mode"] for r in data})
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    triggered = {c for c, s in specs.items() if unresolved(s)}
    attempts = read_rows(base / "literal.tsv") + read_rows(base / "status/literal.tsv")
    cuts = []
    for mode in modes:
        for cap in (0, *PRODUCTION):
            rows = [r for r in data if r["mode"] == mode and int(r["cap"]) == cap]
            require(
                len(rows) == len(triggered) and {r["case"] for r in rows} == triggered,
                "status coverage",
            )
            cuts.append(
                {
                    "mode": mode,
                    "cap": cap,
                    "price": sum(int(r["price"]) for r in rows),
                    "lower": sum(int(r["lower"] or 0) for r in rows),
                    "owners": sum(bool(r["lower"]) for r in rows),
                    "terminal_success": sum(bool(r["new"]) for r in rows),
                    **{
                        k: sum(int(r[k]) for r in rows)
                        for k in ("jobs", "work", "charge")
                    },
                }
            )
    assignments = {
        r["case"]: r for r in data if r["mode"] == "defer-all" and r["cap"] == "128000"
    }
    combined = []
    totals = []
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(q / "paired/cost.tsv")}
    for method in ("linear-repeat", "residual-repeat"):
        pool = {
            r["case"]: r
            for r in read_rows(guard)
            if r["method"] == method and r["cap"] == "256" and r["gate"] == "deadline"
        }
        require(
            set(pool) == set(CASES)
            and {c for c, r in pool.items() if int(r["overrun"])} == triggered,
            "wrong trigger",
        )
        for c, r in pool.items():
            alt = assignments.get(c)
            score = int(alt["price"] if alt else r["score"])
            work = int(alt["work"] if alt else r["used"])
            witness = (alt or r)["witness"]
            proof = (alt or r)["proof"]
            lower = int((alt or r)["lower"])
            require(
                work <= 256_000_000
                and 0 < lower <= score
                and credential(
                    Path(proof), specs[c]["alignment"], specs[c]["reference"]
                )[0]
                == lower,
                "owner mismatch",
            )
            combined.append(
                {
                    "case": c,
                    "method": method,
                    "trigger": int(bool(alt)),
                    "score": score,
                    "witness": witness,
                    "sha": digest(Path(witness)),
                    "lower": lower,
                    "proof": proof,
                    "work": work,
                    "menu_ns": menu[c],
                    "before": int(r["score"]),
                    "old_floor": int(r["lower"]),
                    "previous_work": int(r["used"]),
                    "saving": int(r["score"]) - score,
                }
            )
        group = [r for r in combined if r["method"] == method]
        totals.append(
            {
                "method": method,
                "n": len(group),
                "max_work": max(r["work"] for r in group),
                **{
                    k: sum(r[k] for r in group)
                    for k in (
                        "score",
                        "lower",
                        "work",
                        "before",
                        "old_floor",
                        "previous_work",
                        "saving",
                    )
                },
            }
        )
    print(len(attempts), "distinct terminal invocations", flush=True)
    for k, data in (("costs", cuts), ("combined", combined), ("totals", totals)):
        path = base / (k + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
    seal(base / "combined.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
