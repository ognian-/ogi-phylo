"""Exploratory native branch replay if bootstrap exhausted verification without a lower."""

import argparse
from pathlib import Path
from unittest.mock import patch

import preserve_live as live
import preserve_reserve as reserve
from alternatives_panel_generate import OLD
from alternatives_panel_plan import ARMS
from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

GUARDS = {"small": (1_000_000, 2_000_000), "defer": (1, 1)}
PLAN = {
    "scope": "Exploratory after locked 256M results. Trigger on unsuccessful first bootstrap that used at least 59M verifier work. All other founders follow the original route.",
    "guards": GUARDS,
    "protocol": "Same three openings, unguided search and per-call production as before. Use 1M replay per attempt and 2M total or preflight skip until final verification. Buy all three continuations for measurement. Grade the incumbent only and price top two using native publication and indivisible-call cuts. Primary measured budget 256M.",
    "final": "Dedicated native round-zero literal evidence at 64k,96k,128k,256k,512k,1M or 3M production, each separately with 1M replay. Preserve all earlier owners. Include original fixed two-call threshold where admitting the third would exceed the last measured expense. Every attempt paid whether it succeeds or fails.",
}


def cases(q):
    base = q / "panel"
    return [
        s
        for s in read_rows(base / "roster.tsv")
        if not s["floor"]
        and read(Path(s["snapshot"]).parent / "RESULT.json")["fresh_verify_work"]
        >= 59_000_000
    ]


def acquire(q, base, spec, arm, guard, offers, old, cpu, check):
    case = spec["case"]
    path = base / guard / case
    graph = native(Path(spec["source"]))
    leaves, *_ = parse_tree(graph, literal=True)
    owner = spec
    rows = []
    for step in ("step0", "step2", "tail4"):
        row, owner, states = live.acquire(
            q.parent / OLD, path, owner, arm, step, offers, "complement", cpu, check
        )
        folder = Path(row["folder"])
        run = folder / "run"
        commits = [e for e in ledger(run) if e["event"] == "commit"]
        previous = old[case, arm, step]
        reference = Path(previous["folder"]) / "run"
        for c in commits:
            src = run / c["snapshot"]
            checked_tree(
                src / "witness.pb", (graph.reference, leaves), c["total"], c["ua"]
            )
            for name in ("source.pb", "witness.pb"):
                require(
                    digest(src / name) == digest(reference / c["snapshot"] / name),
                    "changed trajectory",
                )
        require(
            int(previous["score"]) == row["score"]
            and row["producer_work"] == int(previous["producer_work"])
            and row["coordinate"] == int(previous["coordinate"]),
            "unmatched work",
        )
        rows.append(
            {
                **row,
                "guard": guard,
                "segment": step,
                "solve_cpu": row["cpu"],
                "check_cpu": read(folder / "check.json")["cpu_s"],
                "literal": owner["literal"],
                "ledger": digest(run / "LEDGER.jsonl"),
                "states": states,
            }
        )
    return rows


def run(q, cpu, check):
    root = q / "panel"
    base = root / "rescue"
    base.mkdir(exist_ok=True)
    pin(root / "grade.json")
    specs = cases(q)
    save(
        base / "plan.json",
        {
            **PLAN,
            "guards": {k: list(v) for k, v in GUARDS.items()},
            "cases": [r["case"] for r in specs],
        },
        check,
    )
    seal(
        base / "start.json",
        [
            Path(__file__),
            Path(live.__file__),
            Path(reserve.__file__),
            base / "plan.json",
            root / "grade.json",
            root / "segments.tsv",
            q / "paired/lock.json",
        ],
        check,
    )
    offers = {(r["case"], r["method"]): r for r in read_rows(q / "paired/offers.tsv")}
    old = {
        (r["case"], r["arm"], r["segment"]): r for r in read_rows(root / "segments.tsv")
    }
    rows = []
    for guard, (first, purse) in GUARDS.items():
        with (
            patch.object(reserve.guard, "PURSE", purse),
            patch.object(reserve, "FIRST", first),
            patch.object(live, "call", reserve.reserve),
            patch.object(live, "audit", reserve.audit),
        ):
            for spec in specs:
                for arm in ARMS:
                    rows.extend(
                        acquire(q, base, spec, arm, guard, offers, old, cpu, check)
                    )
                print(guard, spec["case"], len(rows), flush=True)
    marks = []
    for r in rows:
        for state in r.pop("states"):
            marks.append(
                {
                    **{k: r[k] for k in ("case", "arm", "segment", "guard")},
                    **state,
                    "evidence": state["proof"] if state["lower"] else "",
                }
            )
    for name, data in (("segments", rows), ("checkpoints", marks)):
        f = base / (name + ".tsv")
        table(f, data, check=check or f.exists())
    seal(
        base / "audit.json",
        [base / "start.json", base / "segments.tsv", base / "checkpoints.tsv"],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpu", type=int, default=0)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.cpu, args.check)
