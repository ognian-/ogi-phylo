"""Find sparse triangle supports and exact rational counterexamples on d1."""

import argparse
import json
import warnings
from collections import defaultdict
from fractions import Fraction
from itertools import combinations
from math import lcm
from pathlib import Path

import numpy as np
import resume_points as policy
from construct_records import encode, require, sha
from scipy.optimize import linprog
from scipy.sparse import bmat, csr_matrix, eye


def triangles(bank, n):
    higher, edges = defaultdict(set), {}
    for i in range(n):
        row, rhs = policy.extract(bank, i)
        if (
            rhs == 1
            and len(row) == 2
            and max(row) < bank.sites
            and set(row.values()) == {1}
        ):
            a, b = sorted(row)
            higher[a].add(b)
            edges.setdefault((a, b), i)
    for a in sorted(higher):
        for b in sorted(higher[a]):
            for c in sorted(higher[a] & higher[b]):
                yield (
                    2,
                    tuple(sorted((edges[p], 1) for p in combinations((a, b, c), 2))),
                )


def family(archive, study):
    """The search uses every all-site unit triangle on the pre-import prefix."""
    start = archive / "release/base.old.0.all/bank.txt"
    bank = policy.banks.load(start)
    n = policy.count(start)
    recipes = list(triangles(bank, n))
    catalog = {}

    def include(recipe):
        row, rhs = policy.combine(bank, *recipe)
        key = tuple(sorted(row.items())), rhs
        catalog.setdefault(key, recipe)

    for recipe in recipes:
        include(recipe)
    require(len(catalog) == len(recipes), "duplicate triangle")
    # Also challenge any lower certificate with both generated pools,
    # retaining only cuts independent of the chosen projection alternative.
    for choice in (20, 58):
        path = archive / f"release/choice{choice}.learned.5.all/bank.txt"
        candidate = policy.banks.load(path)
        require(
            not (candidate.rows[:n] != bank.rows[:n]).nnz
            and np.array_equal(candidate.rhs[:n], bank.rhs[:n]),
            "prefix",
        )
        pool = (study / f"deep{choice}/pool.txt").read_bytes()
        for recipe in policy.parse(pool, candidate, policy.count(path)):
            if all(i < n for i, _ in recipe[1]):
                include(recipe)
    cols, values, offsets, rhs = [], [], [0], []
    for row, h in catalog:
        cols.extend(i for i, _ in row)
        values.extend(v for _, v in row)
        offsets.append(len(cols))
        rhs.append(h)
    matrix = csr_matrix((values, cols, offsets), shape=(len(rhs), bank.columns))
    extras = policy.banks.Bank(bank.sites, bank.base, matrix, np.array(rhs), {})
    return list(catalog.values()), len(recipes), extras


def review(record, bank, extras):
    d = record["denominator"]
    require(type(d) is int and 0 < d <= 10**8, "denominator")
    p = np.zeros(bank.columns, dtype=np.int64)
    for j, value in record["entries"]:
        require(
            type(j) is type(value) is int
            and 0 <= j < bank.columns
            and not p[j]
            and 0 < value <= 2**32 - 1,
            "numerator",
        )
        p[j] = value
    require(sum(map(int, p[: bank.sites])) <= d * (11006 - bank.base), "price")

    def slack(system):
        width = int(np.diff(system.rows.indptr).max())
        require(
            int(np.abs(system.rows.data).max()) * int(p.max()) * width
            + d * int(system.rhs.max())
            < 2**63,
            "scaled range",
        )
        return system.rows @ p - d * system.rhs

    require(slack(bank).min() >= 0, "invalid fractional point")
    return set(map(int, np.flatnonzero(slack(extras) < 0)))


def propose(bank, extras, subset):
    keep = list(subset)
    # Minimize unpaid fractional violation mass with the chosen rows mandatory.
    n = len(extras.rhs)
    site = csr_matrix((np.arange(bank.columns) < bank.sites).astype(float))
    a = bmat(
        [
            [bank.rows, None],
            [extras.rows[keep], None],
            [-site, None],
            [extras.rows, eye(n)],
        ],
        format="csr",
    )
    rhs = np.r_[bank.rhs, extras.rhs[keep], bank.base - 11006, extras.rhs]
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        r = linprog(
            np.r_[np.zeros(bank.columns), np.ones(n)],
            A_ub=-a,
            b_ub=-rhs,
            method="highs-ds",
            options={"threads": 1, "time_limit": 60},
        )
    if r.status == 2:
        return None
    require(r.success, r.message)
    nonzero = {
        j: Fraction(float(v)).limit_denominator(10000)
        for j, v in enumerate(r.x[: bank.columns])
        if v > 1e-9
    }
    d = lcm(*(q.denominator for q in nonzero.values()))
    return {"denominator": d, "entries": [[j, int(d * q)] for j, q in nonzero.items()]}


def hit(violated, k):
    """Exact cardinality search. All columns with identical coverage are interchangeable."""
    if not violated:
        return ()
    if not k:
        return None
    pending = min(violated, key=len) if k > 1 else set.intersection(*violated)
    groups = {}
    for j in sorted(pending):
        mask = tuple(i for i, v in enumerate(violated) if j in v)
        groups.setdefault(mask, j)
    for mask in sorted(groups, key=lambda m: (-len(m), groups[m])):
        result = hit([v for i, v in enumerate(violated) if i not in mask], k - 1)
        if result is not None:
            return tuple(sorted((*result, groups[mask])))
    return None


def run(args, choice, recipes, ntri, extras):
    path = args.fixtures / f"release/choice{choice}.learned.5.all/bank.txt"
    bank = policy.banks.load(path)
    cert = args.out / f"cover{choice}.json"
    proposal = args.out / ("common.txt" if choice == 20 else "pair.txt")
    if args.check:
        record = json.loads(cert.read_bytes())
        points = record["points"]
        used = tuple(record["selected"])
    else:
        points = []
        prices = []
        for _ in range(128):
            used = next(
                (t for k in range(4) if (t := hit(prices, k)) is not None), None
            )
            require(used is not None, "no size-three menu")
            print(choice, len(points), used, flush=True)
            p = propose(bank, extras, used)
            if p is None:
                break
            missed = review(p, bank, extras)
            require(missed and not missed.intersection(used), "regeneration")
            points.append(p)
            prices.append(missed)
        else:
            raise RuntimeError("incomplete search")
    masks = [review(p, bank, extras) for p in points]
    require(0 < len(used) <= 3 and all(0 <= i < ntri for i in used), "not triangles")
    require(
        hit(masks, len(used) - 1) is None and all(set(used) & m for m in masks),
        "not minimal",
    )
    body = policy.wire(bank, policy.count(path), [recipes[i] for i in used])
    result = encode(
        {
            "bank": sha(path.read_bytes()),
            "universe": len(recipes),
            "triangles": ntri,
            "selected": used,
            "points": points,
            "proposal": sha(body),
        }
    )
    if not args.check:
        cert.write_bytes(result)
        proposal.write_bytes(body)
    require(cert.read_bytes() == result and proposal.read_bytes() == body, "ledger")
    print(choice, ntri, len(recipes), len(points), used, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("fixtures", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    inputs = family(args.fixtures, args.study)
    for choice in (20, 58):
        run(args, choice, *inputs)
