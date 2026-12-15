"""Independent integer replay. No solver, generator, or Fitch implementation imported."""

import csv
import json
import sys
from ast import literal_eval
from functools import cache
from hashlib import sha256
from itertools import combinations
from math import prod
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT.parent / "ogi-phylo-results/atg-bundles.HFoqQ48S/shape/measured"
sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from replay import check_identity, native, parse_tree


def require(ok, where="invalid proof"):
    if not ok:
        raise ValueError(where)


def insert(t, j):
    # Subdivide each edge in turn, including the edge to the fixed reference.
    yield (t, j)
    if type(t) is tuple:
        a, b = t
        for u in insert(a, j):
            yield (u, b)
        for u in insert(b, j):
            yield (a, u)


@cache
def forest(n):
    trees = [0]
    for j in range(1, n):
        trees = [u for t in trees for u in insert(t, j)]
    require(len(trees) == prod(range(1, 2 * n - 2, 2)))
    labels = []
    joins = []
    for t in trees:
        steps = []
        groups = []

        def walk(v, steps=steps, groups=groups):
            if type(v) is int:
                return v, 1 << v
            a, x = walk(v[0])
            b, y = walk(v[1])
            steps.append((a, b))
            groups.append(x | y)
            return n + len(steps) - 1, x | y

        walk(t)
        labels.append(tuple(sorted(groups)))
        joins.append(steps)
    require(len(set(labels)) == len(trees))
    return labels, np.array(joins)


def sankoff(tips, reference):
    labels, joins = forest(len(tips))
    # Costs seen by the parent's four possible states. Tiny instances
    # have at most 13 edges including the unary reference edge.
    n = len(tips)
    lane = np.arange(len(labels))
    state = np.empty((len(labels), 2 * n - 1, len(reference), 4), dtype=np.int16)
    state[:, :n] = np.asarray(tips)[:, :, None] != np.arange(4)
    for j in range(n - 1):
        inside = state[lane, joins[:, j, 0]] + state[lane, joins[:, j, 1]]
        state[:, n + j] = np.minimum(inside, 1 + inside.min(axis=2, keepdims=True))
    return np.stack([state[:, -1, i, a] for i, a in enumerate(reference)], axis=1)


def project(clades, tips):
    keep = sum(1 << j for j in tips)
    places = {x & keep for x in clades if (x & keep).bit_count() > 1}
    require(len(places) == len(tips) - 1)
    return sum(1 << x for x in places)


@cache
def axis(n, tips):
    labels, _ = forest(n)
    codes = [project(l, tips) for l in labels]
    roots = {z: i for i, z in enumerate(sorted(set(codes)))}
    require(len(roots) == prod(range(1, 2 * len(tips) - 2, 2)))
    ranks = np.array([roots[z] for z in codes])
    order = np.argsort(ranks)
    return order, np.r_[0, np.cumsum(np.bincount(ranks))[:-1]], ranks


@cache
def map_to(n, tips, common):
    order, starts, parent = axis(n, tips)
    child = axis(n, common)[2]
    mapping = child[order[starts]]
    require(np.array_equal(mapping[parent], child), "inconsistent restriction")
    return mapping.tolist()


def instance(record, actual):
    i, n = int(record["case"]), int(record["n"])
    require(4 <= n <= 7 and actual["case"] == i)
    folder = DATA / "synthetic" / f"{i:03}" / "run" / "proof-000001"
    proof = (folder / "proof.txt").read_bytes()
    lines = proof.decode().splitlines()
    source = folder / "source.pb"
    require(
        lines[0] == "LARCH3-G4-1 shape"
        and sha256(proof).hexdigest() == actual["receipt"]
    )
    require(sha256(source.read_bytes()).hexdigest() == actual["source"] == lines[1])
    require(actual["observations"] == lines[2] and actual["reference"] == lines[3])
    graph = native(source)
    obs, *_ = parse_tree(graph)
    check_identity(
        {"observations_sha256": lines[2], "reference_sha256": lines[3]},
        obs,
        graph.reference,
        graph.reference_id,
    )
    fixed = [b"ACGT".index(x) for x in graph.reference]
    require(len(obs) == 18 and 1 <= len(fixed) <= 15)
    leaves = []
    for tip in sorted(obs):
        row = fixed.copy()
        for p, m in obs[tip]:
            row[p - 1] = [1, 2, 4, 8].index(m)
        leaves.append(row)
    require(all(t == fixed for t in leaves[n:]))
    cost = sankoff(leaves[:n], fixed)
    require(int(cost.sum(axis=1).min()) == int(record["optimum"]) == actual["optimum"])
    blocks = []
    used = set()
    for line in lines[6:]:
        width, *r = map(int, line.split())
        require(1 <= width <= 3 and len(r) == 6 and not any(r[width:3]))
        sites = r[:width]
        require(
            sites == sorted(set(sites))
            and 1 <= sites[0] <= sites[-1] <= len(fixed)
            and used.isdisjoint(sites)
        )
        used.update(sites)
        blocks.append(cost[:, np.array(sites) - 1].sum(axis=1))
    require(len(blocks) == int(lines[4].split()[3]) == int(record["blocks"]))
    floors = sum(
        len(set(s)) - 1 for i, s in enumerate(zip(*leaves, fixed), 1) if i not in used
    )
    values = np.stack(blocks, axis=1)
    base = int(floors + values.min(axis=0).sum())
    require(base == actual["independent"] == int(record["independent"]))
    excess = values - values.min(axis=0)

    @cache
    def prices(q, atoms):
        order, starts, _ = axis(n, q)
        costs = excess[:, atoms].sum(axis=1)
        return np.minimum.reduceat(costs[order], starts).tolist()

    return n, len(blocks), base, prices


def verify(cert, n, k, base, prices):
    # The receipt proposes no numerical topology floor. Replay derives
    # all of them from the reconstructed observations and restrictions.
    d = cert["D"]
    require(type(d) is int and d > 0 and type(cert["wide"]) is bool)
    panels = list(combinations(range(n), 4))
    if cert["wide"]:
        panels.extend(combinations(range(n), 5))
    potentials = [[0] * (15 if len(q) == 4 else 105) for q in panels]
    remaining = [d] * k
    for i, atoms, v in cert["pay"]:
        require(type(i) is int and 0 <= i < len(panels) and len(panels[i]) == 4)
        require(
            1 <= len(atoms) <= 2
            and all(type(b) is int and 0 <= b < k for b in atoms)
            and atoms == sorted(set(atoms))
        )
        require(type(v) is int and v > 0)
        for b in atoms:
            remaining[b] -= v
            require(remaining[b] >= 0, "overdraw")
        for s, x in enumerate(prices(panels[i], tuple(atoms))):
            potentials[i][s] += v * x
    for i, j, vector in cert["messages"]:
        require(type(i) is type(j) is int and 0 <= i < j < len(panels))
        common = tuple(sorted(set(panels[i]) & set(panels[j])))
        require(
            3 <= len(common) <= 4 and len(vector) == (3 if len(common) == 3 else 15)
        )
        require(all(type(x) is int for x in vector))
        for index, sign in ((i, 1), (j, -1)):
            for s, r in enumerate(map_to(n, panels[index], common)):
                potentials[index][s] += sign * vector[r]
    raw = base * d + sum(min(p) for p in potentials)
    require(type(cert["raw"]) is int and type(cert["lower"]) is int)
    require(raw == cert["raw"] and -(-raw // d) == cert["lower"])
    return cert["lower"]


def protocol(tag, cert, res):
    require(cert["wide"] == (tag == "hubs"))
    if tag in ("separate", "mixed_loose"):
        require(not cert["messages"])
    if tag in ("plain", "pressure", "uniform"):
        selected = literal_eval(res[tag + "_row"])
        require(all(len(s) == 1 or tuple(s) == selected for _, s, _ in cert["pay"]))
    elif tag not in ("mixed", "mixed_loose"):
        require(all(len(s) == 1 for _, s, _ in cert["pay"]))
    raw_column = {
        "network": "raw_single",
        "pressure": "raw_pressure",
        "mixed": "raw_mixed",
    }.get(tag)
    if raw_column:
        require(cert["raw"] == int(res[raw_column]))


def main(out):
    tags = {
        "separate",
        "network",
        "hubs",
        "plain",
        "uniform",
        "pressure",
        "mixed_loose",
        "mixed",
    }
    checked = 0
    with (
        (DATA / "synthetic.tsv").open() as f,
        (out / "results.tsv").open() as r,
        (out / "proofs.jsonl").open() as p,
    ):
        for i, (record, res, line) in enumerate(
            zip(
                csv.DictReader(f, delimiter="\t"),
                csv.DictReader(r, delimiter="\t"),
                p,
                strict=True,
            )
        ):
            require(i == int(record["case"]) == int(res["case"]))
            c = json.loads(line)
            args = instance(record, c["input"])
            for key in ("native", "optimum"):
                require(int(res[key]) == int(record[key]))
            require(int(res["g4"]) == int(record["shape"]))
            require(set(c["certs"]) == tags)
            for tag, cert in c["certs"].items():
                protocol(tag, cert, res)
                require(verify(cert, *args) == int(res[tag]) <= int(record["optimum"]))
                checked += 1
    require(checked == 1600)
    print(checked, "integer bounds replayed on 200 cases")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
