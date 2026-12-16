"""Exploratory path-first sensitivity on matched equal-price historical topologies."""

import argparse
from itertools import product
from pathlib import Path
from unittest.mock import patch

import active_panel_history as control
from active_panel_plan import install
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows

SHIFT = "atg-shift.vh99z6DD"
ARMS = ("incumbent", "alternative")
CAP = 250_000_000


def main(u, cpus, check):
    root = u / "panel/path-first"
    if not check:
        root.mkdir(exist_ok=True)
    old = u.parent / SHIFT / "ordinary/matched"
    earlier = u / "panel/historical"
    for f in (
        earlier / "start.json",
        old / "active/start.json",
        old / "active/grade.json",
    ):
        pin(f)
    exe = install(u) / "bin/larch3"
    replay = install(u) / "share/larch3/larch3_joint_replay.py"
    roster = read_rows(control.REGISTER)
    previous = read_rows(old / "active/summary.tsv")
    sources = {}
    for spec, p in zip(roster, previous, strict=True):
        case = spec["case"]
        require(
            p["case"] == case
            and p["distinct_start"] == p["preserved_topology"] == "1"
            and p["start"] == spec["upper"],
            "incompatible previous alternative",
        )
        sources[case, "incumbent"] = (
            u.parent / control.HISTORY / "natural" / case / "run/witness.pb"
        )
        sources[case, "alternative"] = (
            old / "neutral" / case / "run/construct-000000.pb"
        )
    settings = control.SETTINGS.copy()
    for arg in ("--rounds", "--slice-jobs"):
        settings[settings.index(arg) + 1] = "1"
    plan = {
        "settings": settings,
        "path_work": CAP,
        "paths_after": 0,
        "purpose": "Single first path search. Restore one physical topology as sole source per arm. Historical incumbent versus checked equal-price alternative. Keep all stronger prior floors externally. No tuning to fresh synthetic outcomes.",
    }
    save(root / "plan.json", plan, check)
    seal(
        root / "start.json",
        [
            root / "plan.json",
            Path(__file__),
            Path(control.__file__),
            earlier / "start.json",
            old / "active/grade.json",
            *sources.values(),
        ],
        check,
    )
    with patch.multiple(control, SETTINGS=settings, CLOCKS={k: (0, CAP) for k in ARMS}):
        rows = lanes(
            list(product(roster, ARMS)),
            cpus,
            lambda task, cpu: control.pay(
                *task, cpu, root, sources[task[0]["case"], task[1]], exe, replay, check
            ),
        )
    names = (
        "inspected",
        "eligible",
        "repair_quotes",
        "repair_work",
        "repair_restored",
        "repair_resolved",
        "repair_strict",
        "path_nominated",
        "path_seed_rows",
        "path_joins",
    )
    cases = {}
    table_rows = []
    for result, jobs in rows:
        case, arm = result["case"], result["mode"]
        if result["status"] == "checked":
            d = root / arm / case / "run"
            events = ledger(d)
            topology = events[0]["topology_sha256"]
            require(topology == events[1]["topology_sha256"], "reordered topology")
            require(topology not in cases.setdefault(case, set()), "same topology")
            cases[case].add(topology)
            require(
                len(jobs) == 1 and jobs[0]["kind"] == "paths", "unexpected path menu"
            )
            (job,) = (
                e
                for e in ledger(d / jobs[0]["barrier"])
                if e["event"] == "enrichment-job"
            )
            result.update(
                {
                    "input_topology": topology,
                    "path_stop": job["stop"],
                    **{k: job.get(k, 0) for k in names},
                }
            )
        table_rows.append(result)
    path = root / "summary.tsv"
    table(path, table_rows, check=check or path.exists())
    seal(root / "grade.json", [root / "start.json", path], check)
    print(path, digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
