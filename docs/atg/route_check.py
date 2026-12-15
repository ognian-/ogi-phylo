"""Audit producer ledgers and repeat two matched founders with a later installation."""

import argparse
import json
import shutil
from collections import Counter
from pathlib import Path

import temporal_lineage as lineage
from route_grade import table
from route_trials import ARMS, CAP, digest, read, save, trial, validate


def audit(folder, plan, tokens):
    counters = Counter()
    skips = Counter()
    calls = Counter()

    def emit(name, row):
        counters[name] += 1
        if name == "calls":
            calls[row["producer"]] += 1
        elif name == "events" and row["event"] == "route_skip":
            skips[row["producer"]] += 1
        elif name == "runs":
            charge = sum(
                row.get(v + "_work", 0)
                for v in (
                    "root",
                    "retention",
                    "uphill",
                    "exchange",
                    "request",
                    "conditional",
                    "decision",
                )
            )
            if (
                not row["replay_checked"]
                or row["route_work_limit"] != CAP
                or row["route_work"] != charge
                or charge + row["route_remaining"] != CAP
            ):
                raise ValueError(row)

    for split, extra in [("train", []), ("held", ["auto", *tokens])]:
        for case in plan[split]:
            for arm in [*ARMS, *extra]:
                dest = folder / "runs" / case / arm
                with lineage.replay.directory(dest) as run:
                    result = lineage.load(run, "RESULT.json")
                    if result["settings"]["route"] != (arm if arm in ARMS else "auto"):
                        raise ValueError(dest)
                    lineage.extract(run, result, dest / "replay.json", emit)
    print(
        json.dumps(
            {
                "extractor": digest(Path(lineage.__file__)),
                "counts": counters,
                "skips": skips,
                "calls": calls,
            },
            indent=2,
        )
    )


def repeat(folder, plan, tokens, dest, install):
    cases = plan["held"][:2]
    targets = table(folder, cases, tokens)
    dest.mkdir()
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    amended = {
        **plan,
        "exe": str(exe),
        "helper": str(helper),
        "binary": digest(exe),
        "replay": digest(helper),
    }
    save(
        dest / "check.json",
        {
            "exe": digest(exe),
            "replay": digest(helper),
            "cases": cases,
            "models": digest(folder / "models.json"),
        },
    )
    for case in cases:
        shutil.copytree(folder / "inputs" / case, dest / "inputs" / case)
        for arm in [*ARMS, "auto", *tokens]:
            trial(dest, amended, case, arm, tokens)
    for old, new in zip(targets, table(dest, cases, tokens), strict=True):
        if any(old[k] != new[k] for k in old if k != "wall_ns"):
            raise ValueError((old, new))
    print("Matched", len(targets), "trajectories")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--repeat", type=Path)
    parser.add_argument("--install", type=Path)
    args = parser.parse_args()
    folder = args.folder.resolve()
    plan = validate(folder)
    tokens = read(folder / "models.json")["tokens"]
    if args.repeat:
        if not args.install:
            parser.error("--repeat requires --install")
        repeat(folder, plan, tokens, args.repeat.resolve(), args.install.resolve())
    else:
        audit(folder, plan, tokens)


if __name__ == "__main__":
    main()
