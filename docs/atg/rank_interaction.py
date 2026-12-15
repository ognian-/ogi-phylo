"""Run a second paid cohort on the original inputs and unprobed controls.

Prepare with FOLDER prepare --study ORIGINAL. Use the same train and held
commands as rank_trials.py, with a separate fit in between. Hard links retain
the exact original inputs and control receipts. Their ledger paths still
refer to the original study. Reused controls are one set of measurements.
"""

import argparse
import os
import shutil
import sys
from pathlib import Path

import rank_trials as driver


def prepare(folder, source):
    plan = driver.validate(source)
    controls = driver.read(source / "controls.json")
    if controls["plan"] != driver.digest(source / "PLAN.json"):
        raise ValueError("unmatched control set")
    folder.mkdir()
    shutil.copytree(source / "inputs", folder / "inputs", copy_function=os.link)
    for case in plan["held"]:
        for arm in driver.CONTROLS:
            path = Path("runs") / case / arm
            if not (source / path / "replay.json").is_file():
                raise ValueError(f"incomplete original control {path}")
            shutil.copytree(source / path, folder / path, copy_function=os.link)
    plan["study"] = driver.digest(source / "PLAN.json")
    plan["rank_hub"] = "interaction"
    plan["settings"] = driver.SETTINGS
    plan["sources"][Path(__file__).name] = driver.digest(Path(__file__))
    driver.save(folder / "PLAN.json", plan)
    driver.save(folder / "controls.json", controls)


def main():
    # Keep one shared invocation and lock implementation for both cohorts.
    # This process runs only paid stages. Never change the original settings list.
    driver.SETTINGS = [*driver.SETTINGS, "--rank-hub", "interaction"]
    if len(sys.argv) > 2 and sys.argv[2] in ("train", "held"):
        plan = driver.read(Path(sys.argv[1]) / "PLAN.json")
        if plan["settings"] != driver.SETTINGS:
            raise ValueError("expected an interaction cohort")
        return driver.main()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("stage", choices=["prepare"])
    parser.add_argument("--study", type=Path, required=True)
    args = parser.parse_args()
    prepare(args.folder.resolve(), args.study.resolve())


if __name__ == "__main__":
    main()
