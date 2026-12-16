"""Look for integer cost ceilings by minimizing site cost directly on fixed portfolios."""

import argparse
import json
import warnings
from fractions import Fraction
from math import ceil
from pathlib import Path
from time import monotonic

import construct_records_bank as banks
import numpy as np
from scipy.optimize import LinearConstraint, milp
from shift_records import SMALL, encode, inputs, require, sha, tab


def run(study, out, case, mode, target, seconds, check):
    path = study / case / mode / "bank.txt"
    bank = banks.load(path)
    name = case + "-" + mode
    point = out / (name + ".txt")
    log = out / (name + ".json")
    if not check:
        reps = np.array([g[0] for g in banks.groups(bank)])
        cost = (reps < bank.sites).astype(float)
        start = monotonic()
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            candidate = milp(
                cost,
                integrality=1,
                constraints=LinearConstraint(bank.rows[:, reps], bank.rhs, np.inf),
                options={"time_limit": seconds, "threads": 1},
            )
        record = {
            "seconds": monotonic() - start,
            "status": int(candidate.status),
            "bank": sha(path.read_bytes()),
            "cost": None,
        }
        if candidate.x is not None:
            v = np.zeros((1, bank.columns), dtype=np.int64)
            v[0, reps] = np.rint(candidate.x).astype(np.int64)
            record["cost"] = int(bank.verify(v)[0])
            point.write_bytes(banks.wire(v))
            record["point"] = sha(point.read_bytes())
        log.write_bytes(encode(record))
    data = json.loads(log.read_bytes())
    require(data["bank"] == sha(path.read_bytes()), "bank")
    if data["cost"] is not None:
        raw = point.read_bytes()
        v = banks.decode(raw, b"POINTS2")
        require(
            data["point"] == sha(raw)
            and len(v) == 1
            and data["cost"] == int(bank.verify(v)[0]),
            "cost",
        )
    if case in SMALL:
        label = "cells" if mode == "expanded" else mode
        (row,) = [
            r
            for r in tab((study / "grade/trials.tsv").read_bytes())
            if (r["case"], r["mode"]) == (case, label)
        ]
        require(
            row["bank"] == data["bank"]
            and data["cost"] == ceil(Fraction(row["lp"])) < target,
            "integer match",
        )
    print(name, data["status"], data["cost"], "target", target, flush=True)


def check_d3(study):
    """The companion assignment should cover every archived d3 portfolio."""
    wire = (study.parent / "points/d3/stop.txt").read_bytes()
    points = banks.decode(wire, b"POINTS2")
    for mode in ("base", "all", "violating", "combined"):
        bank = banks.load(study / "d3" / mode / "bank.txt")
        require(len(points) == 1 and bank.verify(points)[0] == 7935, "d3 cover")
    print("d3 historical menus covered at 7935", sha(wire))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument(
        "--cases",
        nargs="+",
        default=["d8-expanded", "d4-combined", "d3-expanded", "d4-expanded"],
    )
    cli.add_argument("--seconds", type=int, default=20)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--d3", action="store_true")
    args = cli.parse_args()
    specs = {
        s["case"]: int(s["lower"]) for s in inputs(args.study.resolve().parent.parent)
    }
    if not args.check:
        args.out.mkdir()
    for trial in args.cases:
        name, mode = trial.split("-")
        run(args.study, args.out, name, mode, specs[name], args.seconds, args.check)

    if args.d3:
        check_d3(args.study)
