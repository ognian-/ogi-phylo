"""Try a nearby integer assignment on a newly enlarged d10 bank."""

import argparse
import warnings
from pathlib import Path
from time import monotonic

import construct_records_bank as banks
import numpy as np
from bundles_integer import problem
from construct_records import require
from scipy.optimize import Bounds, LinearConstraint, milp
from scipy.sparse import csr_matrix, hstack


def fractional(bank, seed, x, seconds):
    """Search the LP rounding box, then relax the affected coordinates."""
    budget = int(bank.objective(seed)[0]) - bank.base
    changing = np.flatnonzero(
        (abs(x - np.round(x)) > 1.0e-6) | (abs(x - seed[0]) > 1.0e-6)
    )
    require(len(changing) > 0, "no displaced coordinates")
    # Free every coordinate that changed since the previous integer proposal.
    # At width zero, allow the full range from its floor to ceil and the seed.
    coeff = bank.rows[:, changing]
    until = monotonic() + seconds
    for radius in (0, 1, 2):
        bound = np.rint(x).astype(np.int64)
        bound[changing] = np.maximum(
            0, np.minimum(np.floor(x[changing] + 1.0e-6), seed[0, changing]) - radius
        )
        width = (
            np.maximum(np.ceil(x[changing] - 1.0e-6), seed[0, changing])
            + radius
            - bound[changing]
        ).astype(np.int64)
        residual = bank.rhs - bank.rows @ bound
        # Skip rows already feasible at the least favorable end of every
        # coordinate. Coefficients of occurrence variables may be negative.
        use = np.flatnonzero(residual > coeff.minimum(0) @ width)
        rows = coeff[use].toarray()
        # Rows equal on all adjustable columns and RHS are interchangeable.
        packed = np.ascontiguousarray(np.column_stack([rows, residual[use]]))
        _, ids = np.unique(
            packed.view(np.dtype((np.void, packed.shape[1] * packed.itemsize))),
            return_index=True,
        )
        ids = use[ids]
        remaining = until - monotonic()
        if remaining <= 0:
            break
        cost = changing < bank.sites
        target = budget - int(bound[: bank.sites].sum())
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            model = milp(
                np.zeros(len(changing)),
                integrality=1,
                bounds=Bounds(0, width),
                constraints=[
                    LinearConstraint(cost, target, target),
                    LinearConstraint(coeff[ids], residual[ids], np.inf),
                ],
                options={"threads": 1, "time_limit": remaining},
            )
        print(
            "local", radius, len(changing), len(use), len(ids), model.status, flush=True
        )
        if model.x is not None:
            bound[changing] += np.rint(model.x).astype(np.int64)
            point = bound[None, :]
            require(bank.verify(point).tolist() == [budget + bank.base], "full point")
            return point
    return None


def repair(bank, active, seed, seconds):
    """Keep useful coordinates and screen proposals against all omitted rows."""
    require(len(seed) == 1, "one starting assignment")
    budget = int(bank.objective(seed)[0]) - bank.base
    missed = np.flatnonzero(bank.evaluate(seed)[:, 0] < 0)
    if not len(missed):
        return seed
    print("initial violations", len(missed), flush=True)
    # Displace a small number of site units. Occurrences may adjust for free.
    # d_j >= seed_j - x_j on the positive support of seed. Nonnegative d_j
    # can be continuous because the minimizing choice is automatically integral.
    sites = np.flatnonzero(seed[0, : bank.sites])
    n = bank.columns
    m = len(sites)
    obj = np.r_[np.zeros(n), np.ones(m)]
    maintain = np.zeros((m, n + m))
    maintain[np.arange(m), sites] = 1
    maintain[np.arange(m), n + np.arange(m)] = 1
    control = [
        LinearConstraint(np.arange(n + m) < bank.sites, budget, budget),
        LinearConstraint(maintain, seed[0, sites], np.inf),
    ]
    # The first feasibility model includes the earlier paid/tight candidates,
    # all occurrence couplings and every newly violated inequality.
    has_occ = bank.rows[:, bank.sites :].getnnz(axis=1) > 0
    current = np.unique(np.r_[active, missed, np.flatnonzero(has_occ)])
    until = monotonic() + seconds
    for iteration in range(40):
        remaining = until - monotonic()
        if remaining <= 0:
            break
        rows = hstack([bank.rows[current], csr_matrix((len(current), m))], format="csr")
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            model = milp(
                obj,
                integrality=np.arange(n + m) < n,
                bounds=Bounds(0, budget),
                constraints=[
                    *control,
                    LinearConstraint(rows, bank.rhs[current], np.inf),
                ],
                options={"threads": 1, "time_limit": remaining},
            )
        print("attempt", iteration, len(current), model.status, model.fun, flush=True)
        if model.x is None:
            break
        point = np.rint(model.x[:n]).astype(np.int64)[None, :]
        require(bank.objective(point).tolist() == [budget + bank.base], "integer cost")
        missed = np.flatnonzero(bank.evaluate(point)[:, 0] < 0)
        print("violations", len(missed), flush=True)
        if not len(missed):
            return point
        current = np.unique(np.r_[current, missed])
    return None


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("label", type=Path)
    cli.add_argument("seed", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--seconds", type=float, default=60)
    cli.add_argument(
        "--local",
        action="store_true",
        help="Only free columns where an LP optimum disagrees with the seed",
    )
    args = cli.parse_args()
    b, _, _, d = problem(args.output.parent, args.label)
    seed = banks.decode(args.seed.read_bytes(), b"POINTS2")
    result = (
        fractional(b, seed, d["x"], args.seconds)
        if args.local
        else repair(b, d["active"], seed, args.seconds)
    )
    if result is None:
        print("unresolved")
    else:
        print("verified survivor", b.verify(result), len(b.rhs))
        args.output.write_bytes(banks.wire(result))
