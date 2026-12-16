"""Use the same stopping and clock rules as the previous experiment. Include held gates separately."""

import argparse
from pathlib import Path
from unittest.mock import patch

import memory_panel_exposure as exposure
import memory_panel_grade as grade
from active_panel_gate import TARGETS
from active_panel_plan import CONTROLS, MODELS, SEED
from construct_panel_donors import seal
from reach_panel_runs import pin
from survive_predict import read_rows


def main(u, check):
    root = u / "panel"
    files = [root / "gate.json", root / "blind.json"]
    for file in files:
        pin(file)
    gate = root / "gate-decisions.tsv"
    files.extend(
        [gate, Path(__file__), Path(__file__).with_name("active_panel_plan.py")]
    )
    original = grade.select

    def select(history, decisions, hold):
        yield from original(history, [*decisions, *read_rows(gate)], hold)

    def commit(file, paths, flag):
        seal(file, [*paths, *files], flag)

    with patch.multiple(
        grade,
        SEED=SEED,
        MODELS=(*MODELS, *TARGETS),
        CONTROLS=CONTROLS,
        POLICIES=(*CONTROLS, *MODELS, *TARGETS),
        select=select,
        seal=commit,
    ):
        grade.main(u, check)
    exposure.main(u, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
