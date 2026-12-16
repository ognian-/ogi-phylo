"""Find small d1 projection bundles by pricing only the added packing mass."""

import argparse
import json
import warnings
from fractions import Fraction as F
from math import lcm
from pathlib import Path
from random import Random

import construct_counter_ceiling as ceiling
import construct_records_bank as banks
import numpy as np
import shift_points as study
from construct_records import encode, require, sha
from scipy.optimize import linprog
from scipy.sparse import csr_matrix, vstack
from shift_points_learn import matrices, panels

TARGET = 11006
GRID = (F(1, 30), F(1, 12), F(1, 6), F(1, 4), F(3, 10))
FIXED = [39, 43, 45, 47]
H = [21, *FIXED]
J = [2, 58]
B = F(2, 9)
EPS = F(1, 200)
TAU = (B + EPS) / 4


def fraction(x):
    return F(float(x)).limit_denominator(10**6)


def sparse(items):
    return [[int(i), str(fraction(v))] for i, v in items if v > 1e-8]


def solve(matrix, representatives, sites, goal, prices):
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        fit = linprog(
            np.asarray(prices, dtype=float),
            A_ub=matrix,
            b_ub=np.r_[(representatives < sites).astype(float), -float(goal)],
            method="highs-ds",
            options={"time_limit": 45, "threads": 1},
        )
    require(fit.success, fit.message)
    dual = -fit.ineqlin.marginals
    return {
        "masses": sparse(enumerate(fit.x)),
        "prices": sparse(zip(representatives, dual[:-1], strict=True)),
        "scale": str(fraction(dual[-1])),
        "pivots": int(fit.nit),
    }


def dense(size, proof):
    entries = [F(0)] * size
    for i, v in proof:
        require(
            type(i) is int and 0 <= i < size and entries[i] == 0 and F(v) > 0,
            "bad coordinates",
        )
        entries[i] = F(v)
    return entries


def verify(bank, goal, penalties, proof):
    """Check both inequalities on original, uncompressed columns using integers."""
    masses = dense(len(bank.rhs), proof["masses"])
    cover = dense(bank.columns, proof["prices"])
    t = F(proof["scale"])
    require(t >= 0, "negative target multiplier")
    d = lcm(t.denominator, *(v.denominator for v in cover + masses + penalties))
    x = [int(v * d) for v in cover]
    y = [int(v * d) for v in masses]
    loads = [0] * bank.columns
    charge = 0
    a = bank.rows
    for i, b in enumerate(bank.rhs.tolist()):
        lo, hi = a.indptr[i : i + 2]
        slack = 0
        for j, c in zip(a.indices[lo:hi].tolist(), a.data[lo:hi].tolist(), strict=True):
            slack += x[j] * c
            loads[j] += y[i] * c
        require(slack + int(penalties[i] * d) >= b * int(t * d), f"cover {i}")
        charge += b * y[i]
    require(
        all(v <= d * (j < bank.sites) for j, v in enumerate(loads)), "packing capacity"
    )
    require(F(charge, d) >= goal, "packing target")
    price = sum(w * z for w, z in zip(masses, penalties, strict=True))
    require(price == goal * t - F(sum(x[: bank.sites]), d), "duality gap")
    return masses, price


def run(rows, original, out, check, name, delta, seed=None, subset=None):
    order = list(range(len(rows))) if subset is None else subset
    if seed is not None:
        Random(seed).shuffle(order)
    keys = list(rows)
    pool = {keys[i]: rows[keys[i]] for i in order}
    initial = len(original.rhs)
    bank = matrices(original, pool)
    if not check:
        reps = np.array([g[0] for g in banks.groups(bank)])
        matrix = vstack(
            [bank.rows[:, reps].T, -csr_matrix(bank.rhs.reshape(1, -1))], format="csr"
        )
    path = out / (name + ".json")
    archived = json.loads(path.read_bytes())["steps"] if check else None
    goal = F(TARGET - bank.base) + delta
    costs = [F(0)] * initial + [F(1)] * len(pool)
    steps = []
    for i in range(2):
        proof = archived[i] if check else solve(matrix, reps, bank.sites, goal, costs)
        y, value = verify(bank, goal, costs, proof)
        support = sorted(order[k] for k, v in enumerate(y[initial:]) if v)
        costs = [F(0)] * initial + [1 / (z + EPS) for z in y[initial:]]
        steps.append({**proof, "support": support, "objective": str(value)})
        print(name, i, delta, value, support, flush=True)
    obj = {
        "target": str(TARGET + delta),
        "seed": seed,
        "bank": sha(study.source("d1").read_bytes()),
        "pool": sha(study.wire(rows, bank.sites)),
        "steps": steps,
    }
    if subset is not None:
        obj["offered"] = subset
    payload = study.wire({keys[i]: rows[keys[i]] for i in support}, bank.sites)
    proposals = out / (name + ".txt")
    if not check:
        with path.open("xb") as f:
            f.write(encode(obj))
        if support:
            with proposals.open("xb") as f:
                f.write(payload)
    require(
        path.read_bytes() == encode(obj)
        and (not support or proposals.read_bytes() == payload),
        "changed study",
    )
    return steps


def bound(rows, original, out, check, tag, allowed, delta):
    """Prove an upper limit on the unrounded packing of a subset."""
    bank = matrices(
        original, {k: v for i, (k, v) in enumerate(rows.items()) if i in allowed}
    )
    path = out / f"bound-{tag}.json"
    if check:
        obj = json.loads(path.read_bytes())
        den, x = obj["denominator"], obj["prices"]
    else:
        den, x = ceiling.primal(bank, "highs-ds")
    score = ceiling.validate(bank, den, x)
    require(score == TARGET + delta, "unexpected covering value")
    payload = encode({"support": allowed, "denominator": den, "prices": x})
    if not check:
        with path.open("xb") as f:
            f.write(payload)
    require(path.read_bytes() == payload, "changed covering point")
    print(tag, "upper", score, flush=True)


def frontier(study_root, out, check):
    rows = study.pool("d1")
    original = banks.load(study.source("d1"))
    require(
        len(rows) == 73
        and study.wire(rows, original.sites)
        == (study_root / "points/d1/pool.txt").read_bytes(),
        "historical pool changed",
    )
    x = banks.decode((study_root / "points/d1/learned.txt").read_bytes(), b"POINTS2")
    require(
        set(panels(original, rows, x)) == {(i,) for i in FIXED} | {(20, 21, 58, 68)},
        "changed disjoint witnesses",
    )

    def test(name, delta, **kw):
        return run(rows, original, out, check, name, delta, **kw)

    def cap(tag, allowed, delta):
        bound(rows, original, out, check, tag, allowed, delta)

    def masses(step):
        n = len(original.rhs)
        return {k - n: F(v) for k, v in step["masses"] if k >= n}

    def line(step, delta, multiplier=F(1)):
        slope = F(step["scale"]) * multiplier
        return slope, F(step["objective"]) * multiplier - slope * delta

    trials = [test(f"target-{i}", d) for i, d in enumerate(GRID)]
    for seed, fifth in enumerate([21, 21, 68]):
        trial = test(f"permutation-{seed}", F(1, 12), seed=seed)
        require(trial[1]["support"] == sorted(FIXED + [fifth]), "permutation support")
    base = test("base", F(-1, 3))
    zero = test("zero", F(0))
    threshold = test("threshold", TAU)
    knot = test("knot", F(5, 18))
    six = test("six", F(3, 14), subset=[2, *H])
    require(six[0]["support"] == [2, *H], "six-row support")

    # Endpoints for interpolation, and matching dual lines valid at any target.
    require(not masses(base[0]), "base packing")
    require(masses(zero[0]) == dict.fromkeys(H + J, B), "zero endpoint")
    require(
        masses(knot[0]) == dict.fromkeys(H, F(1, 2)) | dict.fromkeys(J, B),
        "knot endpoint",
    )
    require(
        masses(trials[-1][0]) == dict.fromkeys(H, F(1, 2)) | {2: F(2, 5), 58: F(1, 5)},
        "end packing",
    )
    require(line(trials[1][0], GRID[1]) == (5, F(14, 9)), "first line")
    require(line(trials[-1][0], GRID[-1]) == (7, 1), "second line")
    require(
        masses(threshold[0]) == dict.fromkeys(H, B + TAU) | dict.fromkeys(J, B),
        "threshold prices",
    )
    require(line(threshold[1], TAU, B + TAU + EPS) == (5, F(5, 3)), "threshold line")
    q = 1 + F(5, 18) / (B + EPS)
    require(
        line(knot[1], F(5, 18), B + F(5, 18) + EPS) == (4 * q, F(5, 2) - 2 * q / 3),
        "knot pricing line",
    )
    require(masses(trials[2][1]) == dict.fromkeys(H, F(1, 2)), "five-row endpoint")
    require(
        [len(t[1]["support"]) for t in trials] == [7, 5, 5, 7, 7], "reweighted supports"
    )

    # Four mandatory recipes, one of {20,21,68}, and above 1/6
    # also one of {2,58}. Above 9/50 recipe 2 itself is required.
    ids = list(range(len(rows)))
    cap("full", ids, F(3, 10))
    cap("no21", [i for i in ids if i not in (20, 21, 68)], F(-1, 8))
    cap("no2-58", [i for i in ids if i not in J], F(1, 6))
    cap("no2", [i for i in ids if i != 2], F(9, 50))
    for fifth, d in [(20, F(-1, 5)), (21, F(1, 6)), (58, F(-1, 8)), (68, F(1, 6))]:
        cap(str(fifth), [fifth, *FIXED], d)
    for tag, fifth, d in [
        ("six-2-20", 20, F(-1, 5)),
        ("six-2", 21, F(3, 14)),
        ("six-2-68", 68, F(3, 14)),
    ]:
        cap(tag, sorted([2, fifth, *FIXED]), d)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    frontier(args.study, args.out, args.check)
