"""Generate triangle cuts on the original site ledger and check integer obstructions."""

import argparse
import json
import warnings
from collections import Counter, defaultdict
from itertools import combinations
from math import ceil
from pathlib import Path
from random import Random

import adapt_face_bank as bank
import flow_bank
import flow_records as history
import hybrid
import hybrid_refine as hr
import hybrid_search as hs
import native_hybrid
import numpy as np
import response_proof
from adapt_separate import Native
from flow_records import read, require, sha
from response_records import encode, prior
from scipy.optimize import LinearConstraint, milp
from scipy.sparse import coo_matrix


def prove_point(rows, base, point):
    """Integer columns of this relaxation need not come from any topology."""
    require(all(type(x) is int and x > 0 for x in point.values()), "invalid price")
    for a, h in rows.values():
        require(
            sum(c * point.get(v, 0) for v, c in a.items()) >= h,
            "integer point misses a row",
        )
    return base + sum(x for v, x in point.items() if type(v) is int)


def integer(rows, base, limit):
    """Numerical search for a point. Only exact substitution can set a ceiling."""
    if limit <= 0:
        return None, {}
    columns = {}
    data = []
    rhs = []
    for i, (a, h) in enumerate(rows.values()):
        d = hr.scaled(a, h)
        data.extend(
            (i, columns.setdefault(v, len(columns)), int(coeff * d))
            for v, coeff in a.items()
        )
        rhs.append(int(h * d))
    r, c, v = zip(*data, strict=True)
    matrix = coo_matrix((v, (r, c)), shape=(len(rows), len(columns))).tocsc()
    objective = np.array([int(type(k) is int) for k in columns])
    with warnings.catch_warnings():
        warnings.filterwarnings(
            "ignore", message="Unrecognized options detected.*", category=RuntimeWarning
        )
        sol = milp(
            objective,
            integrality=1,
            constraints=LinearConstraint(matrix, np.array(rhs), np.inf),
            options={"time_limit": limit, "mip_rel_gap": 0, "threads": 1},
        )
    if sol.x is None:
        return None, {}
    point = {k: round(sol.x[i]) for k, i in columns.items() if sol.x[i] > 0.5}
    return prove_point(rows, base, point), point


def masks(native):
    """Repeated states including the reference, which is the final bit."""
    columns = {}
    for i, (prefix, tail) in enumerate(native.static, 1):
        ref, n = map(int, prefix.split())
        if n < 2:
            continue
        by = {ref: (1 << (native.leaves + 1)) - 1}
        parts = list(map(int, tail.split()))
        for j, mask in zip(parts[::2], parts[1::2], strict=True):
            by[ref] ^= 1 << j
            by[mask] = by.get(mask, 0) | (1 << j)
        pairs = tuple(combinations([b for b in by.values() if b.bit_count() > 1], 2))
        if pairs:
            columns[i] = pairs
    return columns


def edge(columns, leaves, i, j):
    """Find a genuine four-gamete conflict. UA may provide one of the four cells."""
    for a, b in columns[i]:
        for c, d in columns[j]:
            if a & c and a & d and b & c and b & d:
                ranks = {
                    (v & -v).bit_length() - 1 for v in (a & c, a & d, b & c, b & d)
                }
                ranks.discard(leaves)
                if len(ranks) < 4:
                    ranks.add(next(k for k in range(leaves) if k not in ranks))
                return "q", (tuple(sorted(ranks)), ((i, 1), (j, 1)))
    return None


def triangle(rows, keys):
    terms = tuple((key, 1) for key in keys)
    cut = "g", (2, terms)
    a, h = hr.cg(rows, *cut[1])
    require(
        len(a) == 3 and set(a.values()) == {1} and h == 2, "invalid clique triangle"
    )
    rows[cut] = a, h
    return cut


def separate(columns, leaves, rows, point, seed, cap, pairs=False):
    """Greedily pack several orders of triangles on underpriced original sites."""
    rng = Random(seed)
    low = [i for i in columns if point.get(i, 0) < 1 - 1e-8]
    cache = {}

    def linked(i, j):
        if i > j:
            i, j = j, i
        if (i, j) not in cache:
            cache[i, j] = edge(columns, leaves, i, j)
        return cache[i, j]

    cliques = []
    if pairs:
        # Cover sparse conflicts too. Keep each site in at most one pair
        # per sweep, including sites without an underpriced third partner.
        for sweep in range(2):
            order = sorted(
                low, key=lambda i: point.get(i, 0) + rng.random() * (0.1 + sweep)
            )
            used = set()
            for start, i in enumerate(order):
                if i in used:
                    continue
                for j in order[start + 1 : start + 181]:
                    if j in used or point.get(i, 0) + point.get(j, 0) >= 1 - 1e-7:
                        continue
                    key = linked(i, j)
                    if key is not None and key not in rows:
                        rows[key] = dict(key[1][1]), 1
                        used.update((i, j))
                        break
    for trial in range(4):
        order = sorted(
            low,
            key=lambda i: (
                point.get(i, 0) + rng.random() * (0.01 if trial == 0 else 0.7)
            ),
        )
        used = set()
        for start, i in enumerate(order):
            if i in used:
                continue
            neighbors = []
            for j in order[start + 1 : start + 181]:
                if j in used or not linked(i, j):
                    continue
                for k in neighbors:
                    if (
                        linked(j, k)
                        and sum(point.get(t, 0) for t in (i, j, k)) < 2 - 1e-7
                    ):
                        ids = sorted((i, j, k))
                        keys = [linked(u, v) for u, v in combinations(ids, 2)]
                        for key in keys:
                            rows[key] = dict(key[1][1]), 1
                        triangle(rows, keys)
                        used.update(ids)
                        cliques.append(ids)
                        break
                if i in used or len(neighbors) >= 24:
                    break
                neighbors.append(j)
            if len(cliques) >= cap:
                return cliques
    return cliques


def proposal(x, rows, masses, z):
    def describe(k):
        kind, index = k
        if kind == "m":
            groups = defaultdict(list)
            for i, j in index:
                groups[i].append(x.representatives[i][j])
            index = [list(groups.items()), rows[k][1]]
        elif kind == "g":
            p, ingredients = index
            index = [p, [[*describe(u), m] for u, m in ingredients]]
        return kind, index

    selected = {k: (*rows[k], m) for k, m in masses.items()}
    require(hybrid.exact(x.base, selected)[0] == z, "inexact slate")
    return {
        "terms": [
            [*describe(k), m.numerator, m.denominator] for k, m in masses.items()
        ],
        "total": str(z),
    }


def run(args, name):
    folder = args.out / name
    folder.mkdir()
    x, rows, old = bank.load(name, folder)
    native = Native(name, args.runner)
    columns = masks(native)
    shapes = (args.face / name / "shapes.json").read_bytes()
    (folder / "shapes.json").write_bytes(shapes)
    bank.add(rows, json.loads(shapes))
    print(name, len(rows), "initial", old["total"], flush=True)
    z, m, prices = hs.propose(x, rows)
    if args.start:
        saved = json.loads((args.start / name / "initial.json").read_bytes())
        first = saved["total"]
        point = {k if type(k) is int else tuple(k): v for k, v in saved["point"]}
        if point:
            require(prove_point(rows, x.base, point) == first, "start witness failed")
    else:
        first, point = integer(rows, x.base, args.seconds)
    (folder / "initial.json").write_bytes(
        encode({"total": first, "point": list(point.items())})
    )
    trace = []
    print(name, "initial point", first, "lower", float(z), flush=True)
    for it in range(args.rounds):
        before = len(rows)
        cliques = separate(
            columns,
            native.leaves,
            rows,
            point if it == 0 and point else prices,
            101 + it,
            args.cap,
            args.pairs,
        )
        if it:
            flow_bank.cuts(rows, prices, 31 + it)
        z, m, prices = hs.propose(x, rows)
        stats = {
            "iteration": it + 1,
            "added": len(rows) - before,
            "triangles": len(cliques),
            "value": str(z),
            "floor": ceil(z),
            "selected": dict(Counter(k[0] for k in m)),
        }
        print(name, stats, float(z), flush=True)
        (folder / f"round-{it}.json").write_bytes(encode(proposal(x, rows, m, z)))
        trace.append(dict(stats, cliques=cliques))
        if not stats["added"]:
            break
    (folder / "trace.json").write_bytes(encode(trace))
    upper, point = integer(rows, x.base, args.seconds)
    (folder / "final.json").write_bytes(
        encode({"total": upper, "point": list(point.items())})
    )
    print(name, "final point", upper, "lower", str(z), flush=True)
    publish(args, name, proposal(x, rows, m, z), ceil(z))


def publish(args, name, obj, lower):
    folder = args.out / name
    spec = bank.spec_for(name)
    original, pin = prior.COLD[name]
    premise = bank.ROOT / original
    source = read(premise / "source.pb", spec["lower_source_file_sha256"])
    raw = read(premise / "certify.stdout", pin).decode()
    proof = native_hybrid.attach(raw, obj).encode()
    (folder / "source.pb").write_bytes(source)
    (folder / "proof.txt").write_bytes(proof)
    result = history.verify(
        args.out, args.binary.resolve(), args.out, spec, name, sha(source), sha(proof)
    )
    checked = response_proof.audit(folder / "source.pb", folder / "proof.txt")
    require(result["lower"] == checked["lower"] == lower, "replay")
    (folder / "checked.json").write_bytes(encode({"receipt": result, "audit": checked}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("face", type=Path)
    parser.add_argument("runner", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--cases", nargs="+", default=["d1", "d4", "d3"])
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--seconds", type=int, default=35)
    parser.add_argument("--cap", type=int, default=1200)
    parser.add_argument(
        "--start",
        type=Path,
        help="Reuse a previously saved integer point after checking every inequality",
    )
    parser.add_argument(
        "--pairs",
        action="store_true",
        help="Include two passes over isolated pair conflicts",
    )
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    (args.out / "logs").mkdir()
    for name in args.cases:
        run(args, name)


if __name__ == "__main__":
    main()
