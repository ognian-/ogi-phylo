"""Generate integer counterexamples that violate few of the offered projections."""

import argparse
import warnings
from pathlib import Path
from time import monotonic

import numpy as np
import shift_points as study
from construct_records_bank import Bank, groups, load, wire
from flow_records import require
from scipy.optimize import Bounds, LinearConstraint, milp
from scipy.sparse import csr_matrix, diags, hstack, vstack


def matrices(bank, rows):
    extra = np.zeros((len(rows), bank.columns), dtype=np.int64)
    for r, (a, _) in enumerate(rows.values()):
        for i, v in a.items():
            extra[r, i - 1] = v
    return Bank(
        bank.sites,
        bank.base,
        vstack([bank.rows, csr_matrix(extra)], format="csr"),
        np.r_[bank.rhs, [b for _, b in rows.values()]],
        bank.labels,
    )


def restrict(bank, n, goal):
    bare = (
        Bank(bank.sites, bank.base, bank.rows[:-n], bank.rhs[:-n], bank.labels)
        if n
        else bank
    )
    _, approx = study.records.solve(bare, 30)
    require(approx is not None, "LP unresolved")
    rows, masses = study.records.active(bare, approx)
    exact = study.records.hybrid_search.rational_basis(rows, masses)
    require(exact, "packing")
    z, prices, *_ = study.c.pack.hybrid.exact(
        bank.base, {i: (*rows[i], m) for i, m in exact.items()}
    )
    room = goal + bank.base - z
    require(room >= 0, "target")
    bounds = np.full(len(bank.rhs), np.inf)
    for i, m in exact.items():
        bounds[i] = int(bank.rhs[i]) + room // m

    def limit(i):
        price = prices.get(
            int(i) if i < bank.sites else ("occ", int(i)), int(i < bank.sites)
        )
        return room // price if price else np.inf

    return bounds, np.array([limit(i) for i in range(bank.columns)])


def reduced(bank, n, goal):
    bounds, maxima = restrict(bank, n, goal)
    reps = np.array([g[0] for g in groups(bank) if maxima[g[0]] > 0])
    if not n:
        labels = (reps < bank.sites).astype(float)
        return (
            reps,
            maxima[reps],
            [
                LinearConstraint(bank.rows[:, reps], bank.rhs, bounds),
                LinearConstraint(labels, goal, goal),
            ],
        )
    normal = bank.rows[:-n, reps]
    added = bank.rows[-n:, reps]
    big_m = diags(bank.rhs[-n:], dtype=float)
    mat = vstack(
        [hstack([normal, csr_matrix((normal.shape[0], n))]), hstack([added, big_m])],
        format="csr",
    )
    cost = np.r_[(reps < bank.sites).astype(float), np.zeros(n)]
    return (
        reps,
        maxima[reps],
        [
            LinearConstraint(mat, bank.rhs, bounds),
            LinearConstraint(cost, goal, goal),
        ],
    )


def solve(bank, n, base, reps, maxima, constraints, required, seconds, limit):
    upper = np.ones(n)
    upper[list(required)] = 0
    nonnegative = Bounds(0, np.r_[maxima, upper])
    objective = np.r_[np.zeros(len(reps)), np.ones(n)]
    if limit:
        constraints = constraints + [LinearConstraint(objective, 0, limit)]
        objective = objective * 0
    t = monotonic()
    with warnings.catch_warnings():
        warnings.filterwarnings(
            "ignore", message="Unrecognized options detected.*", category=RuntimeWarning
        )
        sol = milp(
            objective,
            integrality=1,
            bounds=nonnegative,
            constraints=constraints,
            options={"time_limit": seconds, "threads": 1},
        )
    stats = {"status": int(sol.status), "elapsed": monotonic() - t}
    if sol.x is None:
        return None, stats
    x = np.zeros(bank.columns, dtype=np.int64)
    x[reps] = np.rint(sol.x[: len(reps)]).astype(np.int64)
    require(bank.objective(x[None, :])[0] == base, "objective")
    slacks = bank.evaluate(x[None, :])[:, 0]
    require(
        np.all(slacks[: len(slacks) - n] >= 0)
        and all(slacks[-n + i] >= 0 for i in required),
        "violated hard row",
    )
    bad = np.flatnonzero(slacks[len(slacks) - n :] < 0).tolist()
    stats.update(
        violated=bad, tight=np.flatnonzero(slacks[len(slacks) - n :] == 0).tolist()
    )
    return x, stats


def panels(bank, rows, x):
    """Use only the original inequalities and independently priced new recipes."""
    require(np.all(bank.verify(x) == 11006), "counterexample budget")
    hit_sets = [
        tuple(np.flatnonzero(row < 0).tolist()) for row in study.evaluate(rows, x).T
    ]
    seen = set()
    for hit in hit_sets:
        require(
            hit and not seen.intersection(hit), "hit sets must be nonempty and disjoint"
        )
        seen.update(hit)
    return hit_sets


def regenerate(bank, rows, seconds):
    n = len(rows)
    full = matrices(bank, rows)
    reps, maxima, constraints = reduced(full, n, 11006 - bank.base)
    required = set()
    stats = []
    points = []
    while len(required) < n:
        p, sol = solve(full, n, 11006, reps, maxima, constraints, required, seconds, 0)
        stats.append(sol)
        if p is None:
            break
        points.append(p)
        print(
            "counterexample", len(points), sol["violated"], sol["elapsed"], flush=True
        )
        require(sol["violated"], "all proposals still admit this budget")
        required.update(sol["violated"])
    require(points, "no usable points")
    return np.array(points), stats


def upper(bank, rows, seconds):
    full = matrices(bank, rows)
    reps, maxima, constraints = reduced(full, 0, 11007 - bank.base)
    p, stats = solve(full, 0, 11007, reps, maxima, constraints, set(), seconds, 0)
    require(p is not None, "larger target unresolved")
    return p[None, :], stats


def verify(bank, rows, points, stop):
    groups = panels(bank, rows, points)
    require(len(groups) == 5, "expected five disjoint groups")
    require(
        np.all(bank.verify(stop) == 11007) and np.all(study.evaluate(rows, stop) >= 0),
        "wrong ceiling",
    )
    print("disjoint supports", groups, "upper", 11007, flush=True)
    return groups


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--seconds", type=float, default=18)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    bank = load(study.source("d1"))
    rows = study.pool("d1")
    require(len(rows) == 73, "wrong pool")
    keys = list(rows)
    dest = args.out / "d1"
    if args.check:
        panel = study.banks.decode((dest / "learned.txt").read_bytes(), b"POINTS2")
        stop = study.banks.decode((dest / "stop.txt").read_bytes(), b"POINTS2")
    else:
        dest.mkdir(parents=True, exist_ok=True)
        panel, stats = regenerate(bank, rows, args.seconds)
        stop, last = upper(bank, rows, args.seconds)
        (dest / "search.json").write_bytes(
            study.c.pack.encode({"attempts": stats, "ceiling": last})
        )
    groups = verify(bank, rows, panel, stop)
    artifacts = {"learned.txt": wire(panel), "stop.txt": wire(stop)}
    singles = [g[0] for g in groups if len(g) == 1]
    require(len(singles) == 4, "expected four mandatory rows")
    (group,) = [g for g in groups if len(g) > 1]
    for j in group:
        subset = {keys[i]: rows[keys[i]] for i in sorted([*singles, j])}
        artifacts[f"choice{j}.txt"] = study.wire(subset, bank.sites)
    for name, data in artifacts.items():
        path = dest / name
        if args.check:
            require(path.read_bytes() == data, "output mismatch")
        else:
            path.write_bytes(data)


if __name__ == "__main__":
    main()
