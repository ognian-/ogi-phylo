"""Minimum support certificates on the d7 and d8 expanded portfolios."""

import argparse
import json
from fractions import Fraction as F
from pathlib import Path

import construct_counter_ceiling as ceiling
import construct_records_bank as banks
import numpy as np
from construct_records import encode, require, sha
from scipy.sparse import csr_matrix, vstack
from shift_counter_prices import solve, verify

FORCED = (1, 10, 18, 19, 20, 23, 25, 39, 70, 73, 74, 82, *range(83, 92))
UPPER = (64, 69, 71, 92, 93, 99)
GOAL = {"d7": F(16821, 4), "d8": F(2208)}


def discover(fit, first, fees, current):
    """Alternate support pricing and exact upper bounds on active variables."""
    seen = set()
    caps = set()
    prices = fees.copy()
    for iteration in range(1, 11):
        limited = False
        for i, mass in enumerate(current):
            if not 0 < mass < 1 or i in seen:
                continue
            seen.add(i)
            c = [F(0)] * len(prices)
            c[first + i] = F(-1)
            _, negative = fit(f"up-{i}", c)
            if -1 < negative < 0:
                prices[first + i] = -1 / negative
                caps.add(i)
                limited = True
        if not limited:
            break
        current, _ = fit(f"mass-{iteration}", prices)
    required = set()
    for i, mass in enumerate(current):
        if mass:
            c = [F(0)] * len(fees)
            c[first + i] = F(1)
            _, minimum = fit(f"lo-{i}", c)
            if minimum > 0:
                required.add(i)
    return sorted(required), sorted(caps - required)


def case(source, out, name, check, search):
    root = source / "records" / name
    original = root / "inputs/bank.txt"
    path = root / "expanded/bank.txt"
    bank = banks.load(path)
    with original.open("rb") as stream:
        first = int(stream.readline().split()[4])
    n = len(bank.rhs) - len(banks.load(original).rhs)
    goal = GOAL[name]
    rows = bank.rows
    with (root / "refit/cells/cover.json").open() as stream:
        cover = json.load(stream)
    require(
        ceiling.validate(bank, cover["d"], cover["values"]) == goal, "target ceiling"
    )
    require(
        n == 2048 and (rows.data[rows.indices < bank.sites] >= 0).all(),
        "negative site coefficient",
    )
    require(
        np.all(rows[first : first + n, : bank.sites].sum(axis=1) >= 1), "empty proposal"
    )
    if not check:
        reps = np.array([g[0] for g in banks.groups(bank)])
        matrix = vstack(
            [rows[:, reps].T, -csr_matrix(bank.rhs.reshape(1, -1))], format="csr"
        )

    solved = {}

    def fit(tag, costs):
        if tag in solved:
            return solved[tag]
        cert = out / f"{name}-{tag}.json"
        if check:
            proof = json.loads(cert.read_bytes())
        else:
            proof = solve(matrix, reps, bank.sites, goal - bank.base, costs)
            with cert.open("xb") as f:
                f.write(encode(proof))
        y, value = verify(bank, goal - bank.base, costs, proof)
        solved[tag] = y[first : first + n], value
        return solved[tag]

    fees = [F(0)] * len(bank.rhs)
    fees[first : first + n] = [F(1)] * n
    initial, uniform = fit("mass", fees)
    forced = {}
    upper = {}
    if name == "d7":
        required, caps = (
            discover(fit, first, fees, initial) if search else (FORCED, UPPER)
        )
        for i in required:
            c = [F(0)] * len(fees)
            c[first + i] = F(1)
            _, v = fit(f"lo-{i}", c)
            require(v > 0, "not forced")
            forced[i] = str(v)
            fees[first + i] = F(0)
        for i in caps:
            c = [F(0)] * len(fees)
            c[first + i] = F(-1)
            _, v = fit(f"up-{i}", c)
            require(-1 < v < 0 and fees[first + i], "invalid cap")
            upper[i] = str(-v)
            fees[first + i] = -1 / v
        y, value = fit("force", fees)
        require(value == 7 and len(forced) == 21, "optional lower bound")
    else:
        y, value = initial, uniform
        require(value == 15, "d8 mass")
    support = [i for i, v in enumerate(y) if v]
    if name == "d7":
        require(len(support) == 28, "attaining support")
    obj = {
        "target": str(goal),
        "minimum_mass": str(uniform),
        "forced": forced,
        "caps": upper,
        "conditional": str(value),
        "required": int(value) + len(forced),
        "bank": sha(path.read_bytes()),
    }
    if name == "d7":
        obj["attained"] = support
        header, *pool = (root / "expanded/pool.txt").read_bytes().splitlines()
        text = (
            b"\n".join(
                [header.rsplit(b" ", 1)[0] + b" 28", *(pool[i] for i in support)]
            )
            + b"\n"
        )
        if not check:
            (out / "d7-minimum.txt").write_bytes(text)
        require((out / "d7-minimum.txt").read_bytes() == text, "projections")
    return obj


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--discover", action="store_true")
    args = cli.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    obj = {k: case(args.source, args.out, k, args.check, args.discover) for k in GOAL}
    summary = args.out / "minimum.json"
    if not args.check:
        with summary.open("xb") as f:
            f.write(encode(obj))
    require(summary.read_bytes() == encode(obj), "summary")
    print({k: v["required"] for k, v in obj.items()})
