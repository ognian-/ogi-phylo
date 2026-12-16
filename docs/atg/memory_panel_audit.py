"""Reconcile clock, all settled producer steps, cumulative publication costs and replay receipts."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from itertools import pairwise
from pathlib import Path
from unittest.mock import patch

import reach_panel_audit
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from memory_panel_plan import CLOCKS, SEED
from memory_panel_runs import jobs, location
from reach_panel_runs import pin
from shift_policy_audit import check_clock
from survive_predict import read_rows


def trace(run, row):
    """Match each candidate offer to the producer that published it, in log order."""
    after, cap = CLOCKS[row["schedule"]]
    result = read(run / "RESULT.json")
    s = result["settings"]
    require(
        s["path_work"] == cap
        and int(s["paths_after"]) == after
        and s["proof_work"] == s["proof_total_work"] == 3000000
        and s["verify_work"] == 120000000
        and s["proof_preflight"],
        "different budget",
    )
    records = []
    spent = 0
    score = row["arrival"]
    for i in range(1, 5):
        d = run / f"search-{i - 1:06}"
        offers = []
        screened = 0
        for e in ledger(d):
            if e["event"] == "enrichment-offer":
                offers.append(e)
            if e["event"] == "enrichment-offer-screened":
                require(e["reason"] == "retention_allowance", "unknown screening")
                screened += 1
            if e["event"] != "enrichment-job":
                continue
            require(
                e["input_TOTAL"] == score and e["offers"] == len(offers) + screened,
                ("unmatched job input", d, e["kind"]),
            )
            start = score
            accepted = 0
            files = []
            for o in offers:
                require(o["start_TOTAL"] == score, "wrong start")
                if o.get("settled"):
                    score = o["settled_TOTAL"]
                if "path" in o:
                    path = Path(o["path"])
                    require(path.parent == d and path.is_file(), "missing offer")
                    files.append(str(path))
                accepted += int(o["admitted"])
            spent += e["work"]
            records.append(
                {
                    "case": row["case"],
                    "parent": row["parent"],
                    "schedule": row["schedule"],
                    "job": len(records) + 1,
                    "pair": i,
                    "generation": e["generation"],
                    "kind": e["kind"],
                    "depth": e["depth"],
                    "before": start,
                    "end": score,
                    "gain": start - score,
                    "offers": e["offers"],
                    "screened": screened,
                    "accepted": accepted,
                    "stop": e["stop"],
                    "complete": int(e["complete"]),
                    "work": e["work"],
                    "producer_running": spent,
                    "publication_work": e["publication_work"],
                    "wall_ns": e["wall_ns"],
                    "method": e.get("method", ""),
                    "path_nominated": e.get("path_nominated", 0),
                    "path_joins": e.get("path_joins", 0),
                    "repair_work": e.get("repair_work", 0),
                    "overshoot": max(0, e["work"] - cap) if e["kind"] == "paths" else 0,
                    "pair_work": row[f"work{i}"],
                    "files": "|".join(files),
                }
            )
            offers = []
            screened = 0
        require(
            not offers
            and not screened
            and len(records) == i * 2
            and score == row[f"search{i}"],
            ("pair mismatch", d),
        )
    require(spent == row["producer_work"], "producer costs")
    return records


def inspect(packet):
    folder, _spec, _hold, _row, call = packet
    schedule = call["schedule"]

    def verify(_, steps):
        check_clock("advance" if not CLOCKS[schedule][0] else "ordinary", steps)

    with patch.object(reach_panel_audit, "check_clock", verify):
        entry = reach_panel_audit.inspect(packet)
    entry["seed"] = SEED
    records = trace(folder / "run", entry)
    paths = [r for r in records if r["kind"] == "paths"]
    entry.update(
        {
            "path_jobs": len(paths),
            "path_offers": sum(r["offers"] for r in paths),
            "path_gain": sum(r["gain"] for r in paths),
            "path_work": sum(r["work"] for r in paths),
            "first_path": paths[0]["job"] if paths else 0,
            "overshoot": sum(r["overshoot"] for r in paths),
        }
    )
    return entry, records


def packets(m):
    root = m / "panel"
    hold = {r["case"]: r for r in read_rows(root / "snapshots.tsv")}
    pin(root / "choices-launch.json")
    for controls, label in ((True, "controls"), (False, "choices")):
        tasks = jobs(m, controls, True)
        calls = read_rows(root / (label + "-calls.tsv"))
        for (spec, r, clock), call in zip(tasks, calls, strict=True):
            require(call["schedule"] == clock, "different nominal schedule")
            folder = location(m, spec["case"], r["parent"], clock)
            yield folder, spec, hold[spec["case"]], r, call


def validate(rows):
    by_arm = {}
    for r in rows:
        key = (r["case"], r["parent"])
        require(r["schedule"] not in by_arm.setdefault(key, {}), "duplicate trial")
        by_arm[key][r["schedule"]] = r
        require(
            all(r[f"work{i}"] <= r[f"work{j}"] for i, j in pairwise(range(5))),
            "nonmonotone cost",
        )
    for group in by_arm.values():
        require(
            set(group) == set(CLOCKS)
            and all(
                len({r[k] for r in group.values()}) == 1
                for k in (
                    "before",
                    "quoted",
                    "arrival",
                    "admission_sha",
                    "grammar_sha",
                    "prior_lower",
                )
            ),
            "unmatched admission",
        )


def main(m, workers, check):
    root = m / "panel"
    tasks = list(packets(m))
    with ProcessPoolExecutor(workers) as pool:
        results = list(pool.map(inspect, tasks, chunksize=4))
    rows = [r for r, _ in results]
    validate(rows)
    files = [
        root / "controls-launch.json",
        root / "choices-launch.json",
        root / "controls-calls.tsv",
        root / "choices-calls.tsv",
        Path(__file__),
        Path(reach_panel_audit.__file__),
        Path(__file__).with_name("shift_policy_audit.py"),
    ]
    for name, data in (
        ("jobs", [item for _, records in results for item in records]),
        ("history", rows),
    ):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
        print(path, len(data), digest(path), flush=True)
    seal(root / "audit.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=4)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.workers, args.check)
