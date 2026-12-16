"""Price binary cube projections by sparse constraint generation on a frozen bank."""

import argparse
import ctypes
import json
import warnings
from collections import Counter
from pathlib import Path
from time import monotonic

import construct_points_check as checker
import construct_records_bank as banks
import numpy as np
from scipy.optimize import linprog
from scipy.sparse import coo_matrix, vstack
from shift_points import wire
from shift_records import PREVIOUS, SMALL, encode, require, sha


def masks(obs):
    by = {}
    kinds = {}
    for j, state in enumerate(obs):
        for i, character in state.items():
            kinds.setdefault(i, set()).add(character)
            by[i] = by.get(i, 0) | 1 << j
    return {
        i: x
        for i, x in sorted(by.items())
        if len(kinds[i]) == 1 and 2 <= x.bit_count() < len(obs)
    }


def panel(columns, leaves, sites):
    """The all-reference corner is supplied by UA. Pick one tip per other corner."""
    cells = [(1 << (leaves + 1)) - 1]
    for i in sites:
        a = columns[i]
        cells = [x for c in cells for x in (c & a, c & ~a) if x]
    ranks = {(x & -x).bit_length() - 1 for x in cells if not (x >> leaves)}
    debit = len(cells) - len(sites) - 1
    while len(ranks) < 4:
        ranks.add(next(t for t in range(leaves) if t not in ranks))
    return ("q", (tuple(sorted(ranks)), tuple((i, 1) for i in sites))), debit


def generator(library, columns, leaves):
    words = (leaves + 63) // 64
    array = np.frombuffer(
        b"".join(v.to_bytes(words * 8, "little") for v in columns.values()), dtype="<u8"
    )
    sites = np.array(list(columns))
    f = ctypes.CDLL(str(library)).price_cells
    pointers = np.ctypeslib.ndpointer
    f.argtypes = [
        ctypes.c_size_t,
        ctypes.c_size_t,
        pointers(np.uint64, ndim=1, flags="C_CONTIGUOUS"),
        pointers(np.float64, ndim=1, flags="C_CONTIGUOUS"),
        pointers(np.int32, ndim=2, flags="C_CONTIGUOUS"),
    ]
    f.restype = None

    def propose(prices):
        bids = np.zeros((2 * len(sites), 4), dtype=np.int32)
        f(len(sites), words, array, prices[sites - 1], bids)
        return {
            tuple(sorted(int(sites[k]) for k in (i, j, t) if k >= 0)): int(rhs)
            for i, j, t, rhs in bids
            if rhs > 0
        }

    return propose


def fit(bank, rows, seconds):
    indices, columns = [], []
    for j, key in enumerate(rows):
        indices.extend([j] * len(key))
        columns.extend(i - 1 for i in key)
    additions = coo_matrix(
        (np.ones(len(indices)), (indices, columns)), shape=(len(rows), bank.columns)
    )
    matrix = vstack([bank.rows, additions], format="csc")
    rhs = np.r_[bank.rhs, list(rows.values())]
    active = matrix.max(axis=0).toarray().ravel() > 0
    objective = (np.flatnonzero(active) < bank.sites).astype(float)
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = linprog(
            -rhs,
            A_ub=matrix[:, active].T,
            b_ub=objective,
            method="highs-ds",
            options={"time_limit": seconds, "threads": 1},
        )
    if not result.success:
        return None
    point = np.zeros(bank.columns)
    point[active] = -result.ineqlin.marginals
    weights = {
        k: float(v)
        for k, v in zip(rows, result.x[bank.rows.shape[0] :], strict=True)
        if v > 1e-8
    }
    return bank.base - result.fun, point, weights


def run(study, library, name, rounds, seconds):
    out = study / name / "cells"
    out.mkdir(parents=True)
    path = study / name / "inputs/bank.txt"
    bank = banks.load(path)
    price = (
        study.parent.parent / PREVIOUS / "counter" / "ceiling" / (name + "-first.json")
    )
    data = json.loads(price.read_bytes())
    require(data["bank"] == sha(path.read_bytes()), "prior bank")
    p = np.zeros(bank.columns)
    for i, v in data["values"]:
        p[i] = v / data["denominator"]
    obs, ref = checker.observations(name)
    require(bank.sites == len(ref), "wrong site count")
    columns = masks(obs)
    propose = generator(library, columns, len(obs))
    steps = []
    portfolio = {}
    retained = Counter()
    for turn in range(rounds):
        start = monotonic()
        extra = propose(p)
        proposed = {k: v for k, v in extra.items() if k not in portfolio}
        if not proposed:
            break
        portfolio.update(proposed)
        result = fit(bank, portfolio, seconds)
        record = {
            "round": turn,
            "new": len(proposed),
            "pool": len(portfolio),
            "seconds": monotonic() - start,
        }
        steps.append(record)
        if result is None:
            record["status"] = "unresolved"
            print(name, record, flush=True)
            break
        score, p, w = result
        retained.update(w)
        record.update(
            score=score, paid=len(w), paid3=sum(len(k) == 3 for k in w), status="solved"
        )
        print(name, record, flush=True)
    proposals = {}
    for key in sorted(portfolio, key=lambda k: (-retained[k], k)):
        if len(proposals) >= 2048:
            break
        q, h = panel(columns, len(obs), key)
        require(h == portfolio[key], "projection debit")
        proposals[q] = dict.fromkeys(key, 1), h
    require(proposals, "no projections")
    raw = wire(proposals, bank.sites)
    (out / "pool.txt").write_bytes(raw)
    (out / "run.json").write_bytes(
        encode(
            {
                "source": sha(price.read_bytes()),
                "binary_columns": len(columns),
                "steps": steps,
                "pool": len(proposals),
                "active": len(retained),
                "pool_sha256": sha(raw),
            }
        )
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("--cases", nargs="+", default=SMALL)
    cli.add_argument("--rounds", type=int, default=10)
    cli.add_argument("--seconds", type=int, default=18)
    args = cli.parse_args()
    for name in args.cases:
        run(
            args.study.resolve(),
            args.library.resolve(),
            name,
            args.rounds,
            args.seconds,
        )
