"""Finite rooted-shape dual and G4 laboratory. See geo_shape.md for scope."""

import argparse
import csv
import json
import sys
from dataclasses import dataclass
from functools import cache
from hashlib import sha256
from itertools import combinations
from math import prod
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT.parent / "ogi-phylo-results/atg-bundles.HFoqQ48S/shape/measured"


def check(ok, reason="invalid certificate"):
    if not ok:
        raise ValueError(reason)


@cache
def trees(names):
    """Unordered labeled bifurcations by the child containing the smallest tip."""
    if len(names) == 1:
        return names
    return tuple(
        (x, y)
        for k in range(len(names) - 1)
        for subset in combinations(names[1:], k)
        for x in trees((names[0],) + subset)
        for y in trees(tuple(i for i in names[1:] if i not in subset))
    )


def first(t):
    while isinstance(t, tuple):
        t = t[0]
    return t


def restrict(t, keep):
    if isinstance(t, int):
        return t if t in keep else None
    a, b = restrict(t[0], keep), restrict(t[1], keep)
    if a is None:
        return b
    if b is None:
        return a
    return (a, b) if first(a) < first(b) else (b, a)


@cache
def projection(names, part):
    lookup = {t: i for i, t in enumerate(trees(part))}
    result = tuple(lookup[restrict(t, part)] for t in trees(names))
    check(set(result) == set(lookup.values()), "missing shape")
    return result


@dataclass(frozen=True)
class Factor:
    names: tuple
    values: tuple


def domains(factors, edges):
    for f in factors:
        check(3 <= len(f.names) <= 4 and tuple(sorted(set(f.names))) == f.names)
        check(
            len(f.values) == len(trees(f.names))
            and all(type(x) is int and x >= 0 for x in f.values)
        )
    seen = set()
    for a, b in edges:
        check(0 <= a < b < len(factors) and (a, b) not in seen)
        seen.add((a, b))
        x, y = factors[a].names, factors[b].names
        common = tuple(i for i in x if i in y)
        check(len(common) == 3)
        yield projection(x, common), projection(y, common)


def replay(factors, edges, cert, rest=0):
    """Rebuild oriented restrictions and sum exact minima without running the solver."""
    d, messages = cert["D"], cert["messages"]
    check(type(d) is int and d > 0 and type(rest) is int and rest >= 0)
    check(len(messages) == len(edges))
    tables = [[d * x for x in f.values] for f in factors]
    maps = list(domains(factors, edges))
    for (a, b), (x, y), m in zip(edges, maps, messages, strict=True):
        check(len(m) == 3 and all(type(t) is int for t in m))
        for i, s in enumerate(x):
            tables[a][i] += m[s]
        for j, s in enumerate(y):
            tables[b][j] -= m[s]
    raw = sum(min(t) for t in tables) + rest * d
    check(type(cert["numerator"]) is int and raw == cert["numerator"])
    check(type(cert["bound"]) is int and cert["bound"] == -(-raw // d))
    return cert["bound"]


def balance(factors, edges, sweeps):
    """Cyclic coordinate ascent. Clear one factor two per step, no float rounding."""
    tables = [list(f.values) for f in factors]
    maps = list(domains(factors, edges))
    messages = [[0] * 3 for _ in edges]
    d = 1
    for _ in range(sweeps):
        for k, ((a, b), (x, y)) in enumerate(zip(edges, maps)):
            p, q = (
                [min(v for v, r in zip(tables[i], rows) if r == s) for s in range(3)]
                for i, rows in ((a, x), (b, y))
            )
            delta = [v - u for u, v in zip(p, q)]
            if min(delta) == max(delta):
                continue
            d *= 2
            tables = [[2 * v for v in values] for values in tables]
            messages = [[2 * v for v in m] for m in messages]
            for i, rows, sign in ((a, x, 1), (b, y, -1)):
                for j, s in enumerate(rows):
                    tables[i][j] += sign * delta[s]
            for s in range(3):
                messages[k][s] += delta[s]
            check(
                min(tables[a]) + min(tables[b]) == 2 * min(u + v for u, v in zip(p, q))
            )
    raw = sum(min(t) for t in tables)
    cert = {"D": d, "messages": messages, "numerator": raw, "bound": -(-raw // d)}
    replay(factors, edges, cert)
    return cert


@cache
def traversal(names):
    # Batch over the entire rooted universe. Private partial-tree IDs
    # permit reuse only when the two complete children agree.
    ids = {i: i for i in names}
    levels = []
    for k in range(2, len(names) + 1):
        left, right = [], []
        for subset in combinations(names, k):
            for t in trees(subset):
                ids[t] = len(ids)
                left.append(ids[t[0]])
                right.append(ids[t[1]])
        levels.append((len(ids) - len(left), len(ids), np.array(left), np.array(right)))
    check(len(levels[-1][2]) == prod(range(1, 2 * len(names) - 2, 2)))
    return levels


def fitch(rows, ref):
    names = tuple(range(len(rows)))
    levels = traversal(names)
    masks = np.zeros((levels[-1][1], len(ref)), dtype=np.uint8)
    costs = np.zeros_like(masks)
    masks[: len(rows)] = rows
    for i, j, left, right in levels:
        common = masks[left] & masks[right]
        masks[i:j] = np.where(common, common, masks[left] | masks[right])
        costs[i:j] = costs[left] + costs[right] + (common == 0)
    return costs[i:j] + ((masks[i:j] & ref) == 0)


@cache
def bins(names, part):
    r = np.array(projection(names, part))
    return np.argsort(r), np.cumsum(np.bincount(r))[:-1]


def cells(names, part, costs):
    order, starts = bins(names, part)
    return np.minimum.reduceat(costs[order], np.r_[0, starts], axis=0).T


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def read_panel(root, record):
    # Reuse the repository's wire decoder and independent digest implementation.
    sys.path.insert(0, str(ROOT / "tests/topology_certify"))
    from replay import check_identity, native, parse_tree

    sys.path.pop(0)
    index = int(record["case"])
    n = int(record["n"])
    check(4 <= n <= 7)
    folder = root / "synthetic" / f"{index:03}" / "run" / "proof-000001"
    proof, source = folder / "proof.txt", folder / "source.pb"
    lines = proof.read_text().splitlines()
    check(
        lines[0] == "LARCH3-G4-1 shape"
        and lines[1] == digest(source)
        and digest(folder.parents[1] / "founder.pb") == record["file_sha256"]
    )
    g = native(source)
    obs, *_ = parse_tree(g)
    check_identity(
        {"observations_sha256": lines[2], "reference_sha256": lines[3]},
        obs,
        g.reference,
        g.reference_id,
    )
    ref = np.array([1 << b"ACGT".index(x) for x in g.reference], dtype=np.uint8)
    rows = np.tile(ref, (len(obs), 1))
    for i, name in enumerate(sorted(obs)):
        for p, m in obs[name]:
            rows[i, p - 1] = m
    check(len(rows) == 18 and len(ref) <= 15 and np.all(rows[n:] == ref))
    names = tuple(range(n))
    costs = fitch(rows[:n], ref)
    optimum = int(costs.sum(axis=1).min())
    check(optimum == int(record["optimum"]))
    floors = [len(set(col)) - 1 for col in np.vstack((rows, ref)).T]
    a, b, c, k = map(int, lines[4].split())
    check(0 <= a < b < c < n and k == len(lines) - 6 and k > 0)
    singleton, independent, ab, ac, bc, lower, preferred = map(int, lines[5].split())
    check(sum(floors) == singleton)
    paid = set()
    blocks = []
    prices = []
    for line in lines[6:]:
        width, *r = map(int, line.split())
        sites = tuple(r[:width])
        check(1 <= width <= 3 and len(r) == 6 and not any(r[width:3]))
        check(
            tuple(sorted(set(sites))) == sites
            and 1 <= sites[0] <= sites[-1] <= len(ref)
            and not paid.intersection(sites)
        )
        paid.update(sites)
        blocks.append(costs[:, np.array(sites) - 1].sum(axis=1, dtype=np.int64))
        prices.append(r[3:])
    residual = sum(x for i, x in enumerate(floors, 1) if i not in paid)
    matrix = np.stack(blocks, axis=1)
    # trees((a,b,c)) is bc|a, ab|c, ac|b. Native order is ab, ac, bc.
    native_cells = cells(names, (a, b, c), matrix)[:, [1, 2, 0]]
    check(native_cells.tolist() == prices, ("G4 cell", index))
    check((native_cells.sum(axis=0) + residual).tolist() == [ab, ac, bc])
    check(int(matrix.min(axis=0).sum()) + residual == independent)
    check(
        lower == min(ab, ac, bc) == int(record["shape"])
        and [ab, ac, bc].index(lower) == preferred
    )
    return (
        names,
        matrix,
        residual,
        {
            "case": index,
            "source": lines[1],
            "receipt": digest(proof),
            "observations": lines[2],
            "reference": lines[3],
            "independent": independent,
            "g4": lower,
            "optimum": optimum,
            "native": int(record["native"]),
        },
    )


def assignment(views):
    # views[block, chosen triple, connector shape]. Exact branch and bound
    # using the pointwise best possible completion for each connector shape.
    k = len(views)
    totals = views.sum(axis=0).min(axis=1)
    best = int(totals.max())
    arg = [int(totals.argmax())] * k
    optimistic = views.max(axis=1)
    stack = [(optimistic.sum(axis=0), [])]
    visited = 0
    while stack:
        envelope, path = stack.pop()
        visited += 1
        if envelope.min() <= best:
            continue
        i = len(path)
        if i == k:
            best, arg = int(envelope.min()), path
            continue
        base = envelope - optimistic[i]
        for t in range(4):
            stack.append((base + views[i, t], path + [t]))
    return best, arg, visited


def star(panel, quartet, owners, all_three):
    parts = list(combinations(quartet, 3))
    check(
        len(owners) == panel.shape[1]
        and all(type(i) is int and 0 <= i < 4 for i in owners)
    )
    factors = [
        Factor(parts[t], tuple(map(int, all_three[parts[t]][i])))
        for i, t in enumerate(owners)
    ]
    factors.append(Factor(quartet, (0,) * 15))
    return factors, [(i, len(owners)) for i in range(len(owners))]


def paired(quads, rest):
    """Best assignment to either of two overlapping four-tip panels."""
    best = -1
    sums = {}
    for q, prices in quads.items():
        # Bound all subset sums before using a finite NumPy dtype.
        check(int(prices.max(axis=1).sum()) < 2**14)
        p = np.zeros((1 << len(prices), 15), dtype=np.int32)
        for i, v in enumerate(prices):
            p[1 << i : 2 << i] = p[: 1 << i] + v
        sums[q] = p
        value = int(p[-1].min())
        if value > best:
            best, choice = value, (q, None, len(p) - 1)
    loose = best
    if len(sums) > 1:
        tips = sorted(set().union(*sums))
        for common in combinations(tips, 3):
            marginals = {}
            for extra in tips:
                if extra in common:
                    continue
                q = tuple(sorted((*common, extra)))
                order, starts = bins(q, common)
                marginals[q] = np.minimum.reduceat(
                    sums[q][:, order], np.r_[0, starts], axis=1
                )
            separate = {q: values.min(axis=1) for q, values in marginals.items()}
            for x, y in combinations(marginals, 2):
                # The reverse index is exactly the complementary mask.
                loose = max(loose, int((separate[x] + separate[y][::-1]).max()))
                floor = (marginals[x] + marginals[y][::-1]).min(axis=1)
                mask = int(floor.argmax())
                if floor[mask] > best:
                    best, choice = int(floor[mask]), (x, y, mask)
    return best + rest, choice, loose + rest


def pair_factors(quads, choice):
    x, y, mask = choice
    x, y = tuple(x), tuple(y) if y is not None else None
    check(x in quads and (y is None or y in quads))
    k = len(quads[x])
    check(type(mask) is int and 0 <= mask < 1 << k)
    check(y is not None or mask == (1 << k) - 1)
    factors = []
    for q, owner in ((x, 1), (y, 0)):
        if q is None:
            continue
        rows = quads[q][[int((mask >> i) & 1) == owner for i in range(k)]]
        factors.append(Factor(q, tuple(map(int, rows.sum(axis=0)))))
    return factors, [(0, 1)] if y is not None else []


def experiment(root, row, saved=None):
    names, panel, rest, meta = read_panel(root, row)
    triples = {t: cells(names, t, panel) for t in combinations(names, 3)}
    quads = {q: cells(names, q, panel) for q in combinations(names, 4)}
    if saved is not None:
        check(meta == saved["input"])
        q = tuple(saved["quartet"])
        check(q in combinations(names, 4))
        factors, edges = star(panel, q, saved["owners"], triples)
        star_value = replay(factors, edges, saved["dual"], rest)
        factors, edges = pair_factors(quads, saved["pair"])
        pair_value = replay(factors, edges, saved["pair_dual"], rest)
        check(star_value <= pair_value <= meta["optimum"])
        return star_value, pair_value
    triple = max(int(t.sum(axis=0).min()) for t in triples.values()) + rest
    connector, direct, nodes = -1, -1, 0
    for q, payment in quads.items():
        direct = max(direct, int(payment.sum(axis=0).min()) + rest)
        views = np.stack(
            [triples[t][:, projection(q, t)] for t in combinations(q, 3)], axis=1
        )
        price, choices, visited = assignment(views)
        nodes += visited
        if price + rest > connector:
            connector, owners, quartet = price + rest, choices, q
    factors, edges = star(panel, quartet, owners, triples)
    # Orient from each paid leaf to the free connector. Sending the
    # complete negative price flattens every leaf at once.
    dual = {
        "D": 1,
        "messages": [[-v for v in f.values] for f in factors[:-1]],
        "numerator": connector,
        "bound": connector,
    }
    replay(factors, edges, dual, rest)
    pair, choice, loose = paired(quads, rest)
    two, overlap = pair_factors(quads, choice)
    proof = balance(two, overlap, 1)
    proof["numerator"] += proof["D"] * rest
    proof["bound"] += rest
    check(replay(two, overlap, proof, rest) == pair)
    check(
        meta["independent"]
        <= meta["g4"]
        <= triple
        <= connector
        <= direct
        <= loose
        <= pair
        <= meta["optimum"]
    )
    cert = {
        "input": meta,
        "quartet": quartet,
        "owners": owners,
        "dual": dual,
        "pair": choice,
        "pair_dual": proof,
    }
    return dict(
        **{k: v for k, v in meta.items() if isinstance(v, int)},
        n=len(names),
        blocks=panel.shape[1],
        triple=triple,
        connector=connector,
        quartet=direct,
        loose=loose,
        pair=pair,
        nodes=nodes,
    ), cert


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--root", type=Path, default=DATA)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    file = args.root / "synthetic.tsv"
    with file.open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    check([int(r["case"]) for r in rows] == list(range(200)))
    proofs = args.out / "messages.json"
    if args.check:
        data = json.loads(proofs.read_text())
        check(data["version"] == 1 and data["table"] == digest(file))
        with (args.out / "results.tsv").open() as stream:
            results = csv.DictReader(stream, delimiter="\t")
            for r, c, saved in zip(rows, data["cases"], results, strict=True):
                check(saved["case"] == r["case"])
                check(
                    experiment(args.root, r, c)
                    == (int(saved["connector"]), int(saved["pair"]))
                )
        print(
            "Replayed 200 connector and 200 quartet certificates and all archived cells"
        )
        return
    results, certs = zip(*(experiment(args.root, r) for r in rows))
    args.out.mkdir(parents=True, exist_ok=True)
    proofs.write_text(
        json.dumps({"version": 1, "table": digest(file), "cases": certs}, indent=1)
        + "\n"
    )
    with (args.out / "results.tsv").open("w") as stream:
        writer = csv.DictWriter(
            stream, fieldnames=results[0], delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(results)
    for k in (
        "independent",
        "g4",
        "triple",
        "connector",
        "quartet",
        "loose",
        "pair",
        "optimum",
    ):
        print(k, sum(r[k] for r in results), sum(r[k] == r["optimum"] for r in results))


if __name__ == "__main__":
    main()
