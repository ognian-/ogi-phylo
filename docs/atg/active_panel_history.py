"""Exploratory ordinary clock controls on all ten historical best singleton trees."""

import argparse
import sys
from itertools import product
from pathlib import Path

from active_panel_plan import CLOCKS, install
from construct_panel_donors import call, seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from response_schedule import save
from shift_ordinary import HISTORY
from shift_ordinary_grade import grade
from survive_predict import read_rows

REGISTER = Path(__file__).with_name("memory_intervals.tsv")
SETTINGS = [
    "--shared-grammar",
    "--unguided",
    "--rounds",
    "4",
    "--slice-jobs",
    "2",
    "--seed",
    "788039",
    "--proof-candidates",
    "0",
    "--proof-work",
    "3000000",
    "--proof-total-work",
    "3000000",
    "--verify-work",
    "120000000",
    "--proof-preflight",
    "--seconds",
    "300",
    "--search-seconds",
    "60",
]


def pay(row, k, cpu, base, source, exe, replayer, check):
    case = row["case"]
    path = base / k / case
    run = path / "run"
    after, budget = CLOCKS[k]
    cmd = [
        exe,
        "joint",
        "--source",
        source,
        "--out",
        run,
        *SETTINGS,
        "--paths-after",
        str(after),
        "--path-work",
        str(budget),
    ]
    solve = call(path, cmd, cpu, "solve", (0, 3, 2, 124), check)
    if solve["returncode"] not in (0, 3):
        return {
            "case": case,
            "mode": k,
            "status": "censored",
            "returncode": solve["returncode"],
            "solve_cpu_s": solve["cpu_s"],
        }, []
    call(
        path,
        [sys.executable, "-B", replayer, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    receipt = read(path / "check.stdout")
    require(
        all(receipt[t] == row[t] for t in ("observations_sha256", "reference_sha256"))
        and digest(run / "source.pb") == digest(source)
        and receipt["scope"] == "all_topologies",
        "different historical basis",
    )
    result, jobs = grade(base / k, row, k)
    paths = [j for j in jobs if j["kind"] == "paths"]
    require(
        result["proof_work"] <= 3_000_000
        and all(int(j["work"]) <= budget for j in paths),
        "unexpected charge",
    )
    result.update(
        {
            "status": "checked",
            "path_visits": len(paths),
            "path_work": sum(j["work"] for j in paths),
            "offers": sum(j["offers"] for j in jobs),
            "first_path": paths[0]["job"] if paths else 0,
            "registered_floor": row["lower"],
            "increment": result["retained_floor"] - int(row["lower"]),
        }
    )
    print(case, k, result["jobs"], result["saving"], result["increment"], flush=True)
    return result, jobs


def main(u, cpus, check):
    root = u / "panel/historical"
    if not check:
        root.mkdir(exist_ok=True)
    exe = install(u) / "bin/larch3"
    replayer = install(u) / "share/larch3/larch3_joint_replay.py"
    files = [
        Path(__file__),
        Path(__file__).with_name("shift_ordinary_grade.py"),
        REGISTER,
        exe,
        replayer,
    ]
    roster = read_rows(REGISTER)
    require(
        [r["case"] for r in roster] == [f"d{i}" for i in range(1, 11)],
        "historical register",
    )
    sources = {}
    for row in roster:
        key = row["case"]
        folder = u.parent / HISTORY / "natural" / key
        source = folder / "run/witness.pb"
        rec = folder / "replay.json"
        old = read(rec)["best_checked"]
        require(
            digest(source) == old["file_sha256"] and old["TOTAL"] == int(row["upper"]),
            "different historical best",
        )
        sources[key] = source
        files.extend((source, rec))
    save(
        root / "plan.json",
        {
            "settings": SETTINGS,
            "clocks": {k: list(v) for k, v in CLOCKS.items()},
            "design": "Each previous checked historical witness as a fresh singleton. Four path schedules, no donors. Preserve all earlier stronger endpoints. Report any incomplete jobs and censoring.",
        },
        check,
    )
    seal(root / "start.json", [*files, root / "plan.json"], check)
    calls = lanes(
        list(product(roster, CLOCKS)),
        cpus,
        lambda task, cpu: pay(
            *task, cpu, root, sources[task[0]["case"]], exe, replayer, check
        ),
    )
    outputs = []
    for name, batch in (
        ("summary", [r for r, _ in calls]),
        ("jobs", [j for _, rows in calls for j in rows]),
    ):
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        outputs.append(path)
    seal(root / "grade.json", [root / "start.json", *outputs], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
