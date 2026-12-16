"""Feed single-deletion points from positively charged portfolios back to native ranking."""

import argparse
import json
import subprocess
from fractions import Fraction as Q
from math import ceil
from pathlib import Path

import construct_points_check as checker
import construct_records_bank as banks
import construct_records_grade as grade
import construct_records_pack as refit
import construct_records_run as previous
import numpy as np
from scipy.optimize import LinearConstraint
from shift_points import wire
from shift_points_learn import matrices, reduced, solve
from shift_records import encode, inputs, read, require, sha, table
from shift_records_grade import check_bank, inventory, reconstruct, selected
from shift_records_run import command

CASES = ("d7", "d8")


def support(study, name):
    path = study / name
    raw = json.loads((path / "refit/cells/solution.json").read_bytes())
    positive = {k for k, mass in grade.projected(raw) if k[0] == "q" and mass > 0}
    original = path / "inputs/bank.txt"
    bank = banks.load(original)
    keys, div = refit.names(original)
    positive.difference_update(keys)
    pool = reconstruct(
        (path / "cells/pool.txt").read_bytes(), *checker.observations(name), {}
    )
    active = {k: (dict(k[1][1]), b) for k, b in pool if k in positive}
    require(len(active) == len(positive) and 1 <= len(active) <= 64, "support")
    return bank, keys, div, pool, active, Q(raw["total"])


def examples(bank, active, target, out, seconds):
    extended = matrices(bank, active)
    n = len(active)
    reps, mx, cons = reduced(extended, n, target - bank.base)
    kept, stats = [], []
    for i in range(n):
        # A designated deletion must actually be violated. All other
        # paid additions and every original constraint remain hard.
        j = len(extended.rhs) - n + i
        row = np.r_[extended.rows[j, reps].toarray().ravel(), np.zeros(n)]
        force = LinearConstraint(row, 0, extended.rhs[j] - 1)
        point, diag = solve(
            extended,
            n,
            target,
            reps,
            mx,
            [*cons, force],
            set(range(n)) - {i},
            seconds,
            1,
        )
        if point is not None:
            require(diag["violated"] == [i], "one deletion")
            kept.append(point)
        stats.append(diag)
        print(out.name, i, "witnesses", len(kept), "solver", diag["status"], flush=True)
    (out / "deletions.json").write_bytes(encode(stats))
    require(kept, "no verified examples")
    (out / "prices.txt").write_bytes(banks.wire(np.stack(kept)))


def check_examples(bank, active, target, out):
    ext = matrices(bank, active)
    points = banks.decode((out / "prices.txt").read_bytes(), b"POINTS2")
    require(np.all(bank.verify(points) == target), "wrong budget")
    stats = json.loads((out / "deletions.json").read_bytes())
    ids = [i for i, d in enumerate(stats) if "violated" in d]
    slacks = ext.evaluate(points)[-len(active) :, :]
    require(len(ids) == len(points) and len(stats) == len(active), "point count")
    for j, i in enumerate(ids):
        require(
            np.flatnonzero(slacks[:, j] < 0).tolist() == [i] == stats[i]["violated"],
            "missing single violation",
        )
    return points


def study_case(study, spec, binary, out, seconds, check):
    name, target = spec["case"], int(spec["lower"])
    path = study / name
    bank, keys, div, menu, active, optimum = support(study, name)
    if not check:
        out.mkdir()
        examples(bank, active, target, out, seconds)
    learned = check_examples(bank, active, target, out)
    prior = banks.decode((path / "inputs/prices.txt").read_bytes(), b"POINTS2")
    require(np.all(bank.verify(prior) == target), "prior point")
    rows = []
    for phase in ("original", "deletions", "support"):
        trial = out / phase
        points = prior if phase == "original" else learned
        mode = "all" if phase == "support" else "combined"
        pool = [(k, v[1]) for k, v in active.items()] if mode == "all" else menu
        cmd = command(mode)
        cmd[3] = "prior.txt"
        cmd[cmd.index("--bank-in") + 1] = "base.txt"
        cmd[cmd.index("--projections") + 2] = str(len(active))
        cmd[-1] = "prices.txt"
        files = {
            "prior.txt": read(path / "inputs/prior.txt", spec["lower_proof_sha256"]),
            "source.pb": read(
                path / "inputs/source.pb", spec["lower_source_file_sha256"]
            ),
            "base.txt": (path / "inputs/bank.txt").read_bytes(),
            "prices.txt": banks.wire(points),
            "pool.txt": wire({k: (dict(k[1][1]), h) for k, h in pool}, bank.sites),
            "argv.json": encode(cmd),
        }
        if not check:
            trial.mkdir()
            for f, raw in files.items():
                (trial / f).write_bytes(raw)
            p = subprocess.run(
                [binary, *cmd], cwd=trial, capture_output=True, timeout=560, check=True
            )
            require(not p.stderr, "stderr")
            (trial / "stdout").write_bytes(p.stdout)
        for f, raw in files.items():
            read(trial / f, sha(raw))
        v = previous.parse(trial, spec, "start")
        require(v["status"] == "verified" and v["published"] == 0, "review new record")
        known = {
            (key[1][1], int(bank.rhs[i])) for i, key in enumerate(keys) if key[0] == "q"
        }
        picked = selected(pool, known, points, mode, v, len(active))
        check_bank(bank, keys, div, trial / "bank.txt", picked, points, v)
        charge = Q(v["pack_n"], v["pack_d"])
        extra = Q(v["pack_extra"], v["pack_d"])
        if phase == "support":
            require(charge == optimum, "support failed to recover optimum")
        rows.append(
            {
                "case": name,
                "phase": phase,
                "target": target,
                "active": len(active),
                "witnesses": len(learned),
                "points": len(points),
                "offers": len(pool),
                "kept": len(picked),
                "paid_recovered": sum(k in active for k, _ in picked),
                "covered": v["proj_covered"],
                "charge": str(charge),
                "bonus": str(extra),
                "candidate": ceil(charge + extra),
                "retained": v["lower"],
                "work": v["work"],
            }
        )
        print(rows[-1], flush=True)
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--cases", nargs="+", default=CASES)
    cli.add_argument("--seconds", type=float, default=1.5)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study = args.study.resolve()
    specs = {s["case"]: s for s in inputs(study.parent.parent)}
    binary = args.binary.resolve()
    out = args.out.resolve()
    meta = {
        "primary": sha((study / "run.json").read_bytes()),
        "binary": sha(binary.read_bytes()),
    }
    if not args.check:
        out.mkdir()
    rows = []
    for name in args.cases:
        rows.extend(
            study_case(study, specs[name], binary, out / name, args.seconds, args.check)
        )
    if args.check:
        require(
            json.loads((out / "run.json").read_bytes())
            == dict(meta, rows=rows, files=inventory(out)),
            "changed study",
        )
    else:
        table(out / "trials.tsv", rows)
        (out / "run.json").write_bytes(
            encode(dict(meta, rows=rows, files=inventory(out)))
        )
