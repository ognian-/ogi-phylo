"""Numerical audit of the omitted rows on each frozen d1 bank.

The LPs below are diagnostics. Only the separate native receipts certify.
"""

import argparse
import json
import warnings
from fractions import Fraction
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from memory_carry import digest
from scipy.optimize import linprog
from scipy.sparse import hstack, vstack


def minimize(c, a, b, *, dual=False):
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        res = linprog(
            c,
            A_ub=-a,
            b_ub=-b,
            method="highs-ds",
            options={"threads": 1, "time_limit": 90},
        )
    assert res.success, res.message
    prices = -res.ineqlin.marginals
    assert min(res.x) >= -1e-7 and min(prices) >= -1e-7
    assert min(a @ res.x - b) >= -1e-6 and max(a.T @ prices - c) <= 1e-6
    assert abs(prices @ b - res.fun) <= 1e-6
    return (res.fun, res.x, prices) if dual else (res.fun, res.x)


def evaluate(path):
    bank = banks.load(path / "bank.txt")
    record = json.loads((path / "result.json").read_text())
    assert digest(path / "bank.txt") == record["bank"]
    reps = np.array([group[0] for group in banks.groups(bank)])
    a, b = bank.rows[:, reps], bank.rhs
    c = (reps < bank.sites).astype(float)
    all_cost, _ = minimize(c, a, b)
    reported = float(Fraction(record["audit"]["total"]))
    data = {"bank": record["bank"], "native": reported, "all": all_cost + bank.base}
    assert reported <= data["all"] + 1e-6
    if path.name == "full":
        return data
    header, *rows = (path / "active.txt").read_text().splitlines()
    _, pin, total, count = header.split()
    assert (
        pin == record["bank"] and int(total) == a.shape[0] and int(count) == len(rows)
    )
    mask = np.zeros(len(b), dtype=bool)
    mask[[int(s.split()[1]) for s in rows]] = True
    assert mask.sum() == len(rows)
    current, _ = minimize(c, a[mask], b[mask])
    assert reported <= bank.base + current + 1e-6 and current <= all_cost + 1e-6
    # Keep one column representation throughout. Only the virtual row
    # coefficients in the last column differentiate the dormant inequalities.
    scale = np.maximum(1, abs(bank.rows).max(axis=1).toarray().ravel())
    soft = hstack([a, (scale * ~mask)[:, None]], format="csr")
    face = vstack([soft, np.r_[-c, 0][None, :]], format="csr")
    margin, _ = minimize(np.r_[c * 0, 1], face, np.r_[b, -current - 1e-7])
    steps = []
    for _ in range(17):
        value, x = minimize(c, a[mask], b[mask])
        deficit = (b - a @ x) / scale
        missed = np.flatnonzero((~mask) & (deficit > 1e-8))
        steps.append(
            [
                int(mask.sum()),
                float(value + bank.base),
                len(missed),
                float(max(deficit)),
            ]
        )
        if not len(missed) or all_cost - value <= 1e-7:
            break
        mask[missed[np.argsort(-deficit[missed], kind="stable")[:64]]] = True
    data.update(active=current + bank.base, margin=margin, steps=steps)
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("modes", nargs="+")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for mode in args.modes:
        folder = args.output / "d1" / mode
        result = evaluate(folder)
        name = folder / "face.json"
        if not args.check:
            with name.open("x") as stream:
                json.dump(result, stream, indent=2, sort_keys=True)
                stream.write("\n")
        assert json.loads(name.read_text()) == result
        print(mode, result, flush=True)
