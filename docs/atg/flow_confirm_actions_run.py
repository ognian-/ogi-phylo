"""Submit only the union of locked E4 actions on disputed founders.

Each of three methods names one action per case. Complete agreements need
no native run to identify a paired difference. Every distinct choice of a
disputed case gets exactly one solve and independent evidence replay.
"""

import argparse
import csv
import os
import shutil
from pathlib import Path
from unittest.mock import patch

import geo_actions as geo
import geo_actions_grade as audit
from flow_confirm_actions import CASES, SEED, prefix_plan, roster
from frontier_actions import digest, read, require, write

MODELS = ("direct", "svd1541", "raw1541")
LOCK = "b193750a815ad5fd3eb95838bb1f29c8e62f328a97431ed9749dd6494d05757d"


def slate(rows):
    by_case = {c: {} for c in CASES}
    for r in rows:
        case, name = r["case"], r["model"]
        require(
            case in by_case and name in MODELS and name not in by_case[case],
            "decision identity",
        )
        by_case[case][name] = r["candidate_id"]
    require(
        all(set(choices) == set(MODELS) for choices in by_case.values()),
        "partial forecast",
    )
    disputed = {
        c: sorted(set(choices.values()))
        for c, choices in by_case.items()
        if len(set(choices.values())) > 1
    }
    return by_case, disputed


def design(base, install, check):
    root = base / "actions"
    folder = root / "held"
    spec = read(root / "PREFIX.json")
    prior = list(map(Path, spec["prior"]))
    require(
        spec == prefix_plan(base, prior)
        and roster(base, prior)
        == read(root / "founders.json")
        == read(folder / "founders.json"),
        "prefix changed",
    )
    with (
        patch.object(geo, "SEED", SEED),
        patch.object(geo.gen, "SEED", SEED),
        patch.dict(geo.ra.SIZES, held=len(CASES)),
    ):
        full = geo.design(base, prior, install)
    with patch.object(audit, "CASES", CASES):
        require(
            audit.pin_choices(base, folder, full, check) == LOCK, "changed forecast"
        )
    with (folder / "choices.tsv").open() as f:
        choices, disputed = slate(csv.DictReader(f, delimiter="\t"))
    keys = [c + "/" + cid for c, ids in disputed.items() for cid in ids]
    require(len(disputed) == 147 and len(keys) == 308, "changed confirmation union")
    script = Path(__file__).resolve()
    pins = dict(full["pins"])
    for p in (
        script,
        script.with_name("flow_confirm_actions.py"),
        root / "PREFIX.json",
        folder / "choices.tsv",
        folder / "freeze.json",
    ):
        pins[str(p)] = digest(p)
    plan = {
        **full,
        "pins": pins,
        "driver": digest(script),
        "choices": choices,
        "disputed": disputed,
        "jobs": {k: full["jobs"][k] for k in keys},
    }
    return plan, full


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    op = parser.add_mutually_exclusive_group(required=True)
    for name in ("launch", "grade", "check"):
        op.add_argument("--" + name, action="store_true")
    args = parser.parse_args()
    base = args.archive.resolve()
    folder = base / "actions/held"
    cpus = geo.affinity(args.cpus)
    if args.launch:
        folder.mkdir()
        shutil.copyfile(folder.parent / "founders.json", folder / "founders.json")
    plan, full = design(base, args.install.resolve(), not args.launch)
    if args.launch:
        shutil.copyfile(Path(__file__), folder / "driver.py")
        write(folder / "PLAN.json", plan)
        print(
            "disputes",
            len(plan["disputed"]),
            "branches",
            len(plan["jobs"]),
            digest(folder / "PLAN.json"),
            flush=True,
        )
        geo.ra.run(folder, plan, cpus)
    else:
        from flow_confirm_actions_grade import analyze

        analyze(base, plan, full, len(cpus), args.check)


if __name__ == "__main__":
    main()
