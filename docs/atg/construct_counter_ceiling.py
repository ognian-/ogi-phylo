"""Upper limits on unrounded rational packing for named, finite BANK1 systems."""

import argparse
import csv
import json
import warnings
from fractions import Fraction
from math import ceil, lcm
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from construct_records import encode, require, sha
from scipy.optimize import linprog


def equations(bank):
    a = bank.rows
    for i, rhs in enumerate(bank.rhs):
        lo, hi = a.indptr[i : i + 2]
        yield (
            int(rhs),
            list(zip(a.indices[lo:hi].tolist(), a.data[lo:hi].tolist(), strict=True)),
        )


def primal(bank, method):
    """Use prices as advice, then reconstruct a rational covering point."""
    reps = np.array([group[0] for group in banks.groups(bank)])
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        fit = linprog(
            (reps < bank.sites).astype(float),
            A_ub=-bank.rows[:, reps],
            b_ub=-bank.rhs,
            method=method,
            options={"time_limit": 90, "threads": 1},
        )
    require(fit.success, fit.message)
    positive = [
        (int(c), float(v)) for c, v in zip(reps, fit.x, strict=True) if v > 1e-10
    ]
    prices = [(c, Fraction(v).limit_denominator(10**6)) for c, v in positive]
    d = 1
    for _, price in prices:
        d = lcm(d, price.denominator)
        if d > 10**25:
            # Approximate the primal on a shared grid. Correct every
            # deficit with integer arithmetic below.
            d = 10**12
            prices = [(c, Fraction(ceil(d * v), d)) for c, v in positive]
            break
    x = [0] * bank.columns
    for c, price in prices:
        x[c] = int(price * d)
    # First satisfy positive occurrence-only rows. Then pay for every
    # remaining deficit using site excess, which has no negative coefficients.
    for site_stage in (False, True):
        for rhs, row in equations(bank):
            site = next((c for c, _ in row if c < bank.sites), None)
            if (site is not None) != site_stage:
                continue
            deficit = d * rhs - sum(x[c] * w for c, w in row)
            if deficit > 0:
                w, c = max((w, c) for c, w in row if (c < bank.sites) == site_stage)
                require(w > 0, "missing covering variable")
                x[c] += (deficit + w - 1) // w
    return d, [[c, v] for c, v in enumerate(x) if v]


def validate(bank, d, values):
    require(type(d) is int and d > 0, "bad denominator")
    x = [0] * bank.columns
    for c, v in values:
        require(
            type(c) is type(v) is int and 0 <= c < len(x) and not x[c] and v > 0,
            "bad variable",
        )
        x[c] = v
    for rhs, row in equations(bank):
        require(
            sum(x[c] * w for c, w in row) >= d * rhs,
            "infeasible rational covering point",
        )
    return Fraction(sum(x[: bank.sites]), d) + bank.base


def run(study, name, stage, check, out):
    path = study / "records" / name / stage / "bank.txt"
    bank = banks.load(path)
    out = out or study / "counter" / "ceiling"
    proof = out / f"{name}-{stage}.json"
    if check:
        obj = json.loads(proof.read_bytes())
        d, prices = obj["denominator"], obj["values"]
    else:
        # IPM recovered small rational prices on d3 after the simplex
        # solution produced unnecessary large denominators.
        method = "highs-ipm" if name == "d3" or stage == "third" else "highs-ds"
        d, prices = primal(bank, method)
    ceiling = validate(bank, d, prices)
    record = {
        "case": name,
        "stage": stage,
        "bank": sha(path.read_bytes()),
        "bound": str(ceiling),
        "ceiling": ceil(ceiling),
        "denominator": d,
        "values": prices,
    }
    # The independent grading pass establishes feasibility of the
    # matching lower objective with exact arithmetic, before any DP bonus.
    with (study / "records/grade/trials.tsv").open() as stream:
        (grade,) = [
            row
            for row in csv.DictReader(stream, delimiter="\t")
            if row["case"] == name and row["stage"] == stage
        ]
    require(
        grade["bank"] == record["bank"] and grade["lp"] == record["bound"],
        "unmatched rational packing or different bank",
    )
    if not check:
        out.mkdir(exist_ok=True, parents=True)
        with proof.open("xb") as f:
            f.write(encode(record))
    require(proof.read_bytes() == encode(record), "changed ceiling proof")
    print(name, stage, ceiling, ceil(ceiling), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument(
        "--cases", nargs="+", default=["d" + str(i) for i in [1, 2, 3, 4, 6, 7, 8, 10]]
    )
    cli.add_argument(
        "--stages", nargs="+", default=["first", "second", "third", "frozen"]
    )
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--out", type=Path)
    args = cli.parse_args()
    for name in args.cases:
        for stage in args.stages:
            run(args.study, name, stage, args.check, args.out)
