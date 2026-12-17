"""Reconstruct the twelve-path witnesses for the three exact E3 residuals.

The proof search code, branch LP, cached d10 matrix and native extensions of this
experiment are not used. First run the complete earlier layer verifier.
"""

import argparse
import json
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory

from futures_layers import verify as replay_layers
from reach_records import columns, data

HERE = Path(__file__).resolve().parent


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def extract(sources):
    """Use only the integer unit projection premises in previously verified receipts."""
    joined = {}
    for path in sources:
        prices = {}
        ids = {}
        for line in (path / "proof.txt").read_text().splitlines():
            if line.startswith("topology_certify_weight_row S "):
                d = dict(pair.split("=") for pair in line.split()[2:])
                if d["kind"] == "0" and d["denominator"] == "1":
                    j = int(d["ordinal"])
                    prices[j] = int(d["numerator"]), int(d["count"])
                    ids[j] = []
            if line.startswith("topology_certify_weight_site S "):
                d = dict(pair.split("=") for pair in line.split()[2:])
                j = int(d["row"])
                if j in ids:
                    if int(d["numerator"]) == int(d["denominator"]) > 0:
                        ids[j].append(int(d["site"]) - 1)
                    else:
                        del ids[j]
        for j, k in ids.items():
            value, n = prices[j]
            if (
                1 < len(k) <= 32
                and k == sorted(set(k))
                and n == len(k)
                and 0 <= min(k) <= max(k) < 667
            ):
                joined[tuple(k)] = max(value, joined.get(tuple(k), 0))
    return joined


def find(parent, i):
    while parent[i] != i:
        parent[i] = parent[parent[i]]
        i = parent[i]
    return i


def join(parent, u, v):
    a, b = find(parent, u), find(parent, v)
    if a != b:
        parent[a] = b


def equalities(raw, keys, x):
    """Every equal observed pair in a tight support forces a constant path at each of its sites."""
    tips = len(raw[0])
    p = [list(range(tips)) for _ in raw]
    terms = [(s,) for s, col in enumerate(raw) if x[s] == 0 and max(col) > 0]
    for k, debit in keys.items():
        payment = sum(x[j] for j in k)
        require(payment >= debit, "violated elementary premise")
        if payment == debit:
            terms.append(k)
    for k in terms:
        reps = {}
        same = []
        for t, word in enumerate(zip(*(raw[s] for s in k), strict=True)):
            u = reps.setdefault(word, t)
            if t != u:
                same.append((u, t))
        for s in k:
            row = p[s]
            for u, t in same:
                if row[u] != row[t]:
                    join(row, u, t)
    return [[find(row, t) for t in range(tips)] for row in p]


def avoiding(raw, parts, a, b):
    """All vertices in any one returned component can be joined off path a to b."""
    p = list(range(len(raw[0])))
    for letters, row in zip(raw, parts, strict=True):
        if row[a] != row[b]:
            continue
        color = letters[a]
        for i, j in enumerate(row):
            if letters[i] != color:
                join(p, i, j)
    return [find(p, i) for i in range(len(p))]


def reject(raw, x, parts, paths, site):
    require(len(paths) > len(set(raw[site])) - 1 + x[site], "insufficient path count")
    tips = len(raw[0])
    require(
        len({v for path in paths for v in path}) == 2 * len(paths), "repeated endpoint"
    )
    for a, b in paths:
        require(
            type(a) is int and type(b) is int and 0 <= a < tips and 0 <= b < tips,
            "terminal",
        )
        require(raw[site][a] != raw[site][b], "path can be constant")
    exclusion = [avoiding(raw, parts, a, b) for a, b in paths]
    count = 0
    for i, j in combinations(range(len(paths)), 2):
        a, b = paths[i]
        c, d = paths[j]
        require(
            exclusion[i][c] == exclusion[i][d] or exclusion[j][a] == exclusion[j][b],
            f"unproved disjointness {i} {j}",
        )
        count += 1
    return count


def check(bundle, basis, moves, witnesses):
    raw = columns(*data(bundle / "final/source.pb"))
    require(len(raw) == 667 and len(raw[0]) == 298, "observations")
    keys = extract([bundle / "final", bundle / "fiberproof", bundle / "fiberproof2"])
    selected = json.loads((HERE / "reversals_dual_subset.json").read_bytes())
    keys = {tuple(k): keys[tuple(k)] for k in selected}
    require(len(moves) == len(witnesses) == 3, "residuals")
    results = []
    for i, (move, witness) in enumerate(zip(moves, witnesses, strict=True)):
        x = list(basis)
        for t, j in enumerate(move):
            x[j] += 1 if t < 3 else -1
        require(len(x) == 667 and min(x) >= 0 and sum(x) == 253, "628 score")
        p = equalities(raw, keys, x)
        n = reject(raw, x, p, witness, 542)
        result = {
            "index": i,
            "paths": len(witness),
            "checks": n,
            "site": 543,
            "absolute_cap": x[542] + len(set(raw[542])) - 1,
        }
        results.append(result)
        print(result, flush=True)
    return results


def run(bundle, binary):
    if not __debug__:
        raise RuntimeError("Run without -O")
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        replay_layers(bundle, binary, folder)
        moves = json.loads((folder / "compact.json").read_bytes())["moves"]
        basis = list(map(int, (folder / "site629.txt").read_text().split()))
        witnesses = json.loads((HERE / "reversals_dual_witness.json").read_bytes())
        check(bundle, basis, moves, witnesses)
    print("d10 cost 628 requires E >= 4", flush=True)


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument("bundle", type=Path)
    a.add_argument("binary", type=Path)
    opts = a.parse_args()
    run(opts.bundle.resolve(), opts.binary.resolve())
