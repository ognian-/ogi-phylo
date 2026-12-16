"""Pay all schedules on a sealed sample independent of the models and all no-donor controls."""

import argparse
from itertools import product
from pathlib import Path
from unittest.mock import patch

import memory_panel_runs as previous
from active_panel_plan import CLOCKS, PLAN, SEED, install
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from reach_panel_runs import pin
from survive_predict import read_rows


def cohort(u):
    root = u / "panel"
    plans = [root / "registration.json", root / "start.json", u / "policy/prefix.json"]
    for path in plans:
        pin(path)
    roster = read_rows(u / "policy/roster.tsv")
    require(
        read(root / "plan.json") == PLAN
        and len(roster) == len({r["case"] for r in roster}) == 64
        and all(int(r["seed"]) == SEED and r["candidate_id"] == "hold" for r in roster),
        "unexpected population",
    )
    return roster, [*plans, u / "policy/roster.tsv"]


def jobs(u, controls, check):
    root = u / "panel"
    roster, files = cohort(u)
    files.extend(
        [
            Path(__file__),
            Path(previous.__file__),
            Path(__file__).with_name("active_panel_plan.py"),
            Path(__file__).with_name("shift_policy_prefix.py"),
            install(u) / "bin/larch3",
        ]
    )
    if controls:
        population = [(s, {"case": s["case"], "parent": "ordinary"}) for s in roster]
        label = "controls"
    else:
        import active_panel_sample as sample

        population = sample.proposals(u, roster, True)
        files.extend(
            [
                Path(sample.__file__),
                root / "sample.json",
                root / "sample.tsv",
                u / "temporal/menu.json",
            ]
        )
        label = "choices"
    seal(root / (label + "-launch.json"), files, check)
    return [(s, r, k) for (s, r), k in product(population, CLOCKS)]


def main(u, cpus, controls, check):
    tasks = jobs(u, controls, check)
    label = "controls" if controls else "choices"
    print(
        "locked", len(tasks), digest(u / "panel" / (label + "-launch.json")), flush=True
    )
    # Solver inputs and replay semantics are identical to the previous panel.
    with patch.object(previous, "install", install):
        records = previous.lanes(
            tasks, cpus, lambda task, cpu: previous.purchase(u, task, cpu, check)
        )
    path = u / "panel" / (label + "-calls.tsv")
    table(path, records, check=check or path.exists())
    print(path, len(records), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--controls", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.controls, args.check)
