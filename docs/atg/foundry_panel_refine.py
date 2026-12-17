"""Pay the shape-compatible wide control after observing native binary-wide skips."""

import argparse
from pathlib import Path
from unittest.mock import patch

import foundry_panel_runs as runs
from construct_panel_donors import call, seal
from frontier_actions import require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from survive_predict import read_rows


def replacement(folder, cmd, cpu, name, accepted, check):
    if "--construct" in cmd:
        index = cmd.index("--construct") + 1
        require(cmd[index] == "wide", "wrong control")
        cmd[index] = "refine"
    return call(folder, cmd, cpu, name, accepted, check)


def main(q, cpus, check):
    root = q / "panel"
    pin(root / "controls-launch.json")
    seal(
        root / "refine-launch.json",
        [Path(__file__), root / "controls-launch.json"],
        check,
    )

    def pay(spec, cpu):
        return runs.branch(
            q, spec, "refine", cpu, check, lambda stage, *_: runs.fixed("wide", stage)
        )

    with patch.object(runs, "call", replacement):
        results = lanes(read_rows(root / "roster.tsv"), cpus, pay)
    path = root / "refine-calls.tsv"
    table(path, [r for group in results for r in group], check=check or path.exists())


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", required=True)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), affinity(a.cpus), a.check)
