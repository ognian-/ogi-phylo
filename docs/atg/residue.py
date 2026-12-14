"""Finite residue trellises on archived Larch3 packing rows. No tree I/O or native changes."""

import argparse
import json
import sys
from collections import defaultdict
from fractions import Fraction as Q
from hashlib import sha256
from itertools import combinations, product
from math import ceil, lcm
from pathlib import Path
from random import Random

REPO = Path(__file__).resolve().parents[2]


def reduce_vector(v, basis, p):
    """Normal form in F_p^m / span(basis), using echelon columns."""
    v = v.copy()
    remainder = {}
    while v:
        i = min(v)
        if i not in basis:
            remainder[i] = v.pop(i)
        else:
            factor = v[i]
            for j, a in basis[i].items():
                t = (v.get(j, 0) - factor * a) % p
                if t:
                    v[j] = t
                else:
                    v.pop(j, None)
    return remainder


def insert(v, basis, p):
    v = reduce_vector(v, basis, p)
    if v:
        i = min(v)
        k = pow(v[i], -1, p)
        basis[i] = {j: k * a % p for j, a in v.items()}


def trellis(columns, target, p, cap):
    """Minimize nonnegative linear prices over [0,p-1] coordinates with fixed syndrome."""
    free = {}
    for v, w in columns:
        if w == 0:
            insert(v, free, p)
    target = reduce_vector(target, free, p)
    if not target:
        return Q(0), 1
    # Merge identical residual columns. Their total residue can be bought at the cheapest price.
    prices = {}
    for v, w in columns:
        key = tuple(reduce_vector(v, free, p).items())
        if key and (key not in prices or w < prices[key]):
            prices[key] = w
    # Factor connected components of the paid incidence graph. A component with
    # zero target admits the all-zero solution, regardless of its cut ranks.
    incident = defaultdict(list)
    for v in prices:
        for i, _ in v:
            incident[i].append(v)
    extra, peak = Q(0), 1
    seen = set()
    for start in sorted(target):
        if start in seen:
            continue
        pending = [start]
        ordered = []
        added = set()
        rhs = {}
        while pending:
            i = pending.pop()
            if i in seen:
                continue
            seen.add(i)
            if i in target:
                rhs[i] = target[i]
            for v in incident[i]:
                if v not in added:
                    added.add(v)
                    ordered.append(v)
                    pending.extend(j for j, _ in v if j not in seen)
        cost, count = component(ordered, prices, rhs, p, cap)
        extra += cost
        peak = max(peak, count)
    return extra, peak


def component(ordered, prices, target, p, cap):
    suffix = [{}]
    for v in reversed(ordered):
        basis = suffix[-1].copy()
        insert(dict(v), basis, p)
        suffix.append(basis)
    suffix.pop()
    # The state is the syndrome still to be supplied by the unprocessed suffix.
    states = {tuple(sorted(target.items())): Q(0)}
    peak = 1
    for v in ordered:
        basis = suffix.pop()
        new = {}
        for state, cost in states.items():
            for a in range(p):
                need = dict(state)
                for i, b in v:
                    t = (need.get(i, 0) - a * b) % p
                    if t:
                        need[i] = t
                    else:
                        need.pop(i, None)
                if reduce_vector(need, basis, p):
                    continue
                key = tuple(sorted(need.items()))
                price = cost + prices[v] * a
                if key not in new or price < new[key]:
                    new[key] = price
                    if len(new) > cap:
                        raise OverflowError("unfinished trellis")
        states = new
        peak = max(peak, len(states))
    return states[()], peak


def packing(base, rows, slate):
    # Rows are (dictionary of site coefficients, excess beyond the singleton floor).
    costs = defaultdict(Q)
    by_site = defaultdict(dict)
    target = {}
    columns = []
    value = Q(base)
    for i, (row, weight) in enumerate(sorted(slate.items())):
        cells, rhs = rows[row]
        if weight <= 0 or not cells or rhs < 0 or min(cells.values()) <= 0:
            raise ValueError("bad row or weight")
        scale = lcm(rhs.denominator, *(a.denominator for a in cells.values()))
        target[i] = int(rhs * scale)
        value += weight * rhs
        for site, a in cells.items():
            by_site[site][i] = int(scale * a)
            costs[site] += weight * a
            if costs[site] > 1:
                raise ValueError("capacity exceeded")
        columns.append(({i: -1}, weight / Q(scale)))
    columns.extend((v, 1 - costs[site]) for site, v in by_site.items())
    return value, columns, target


def check(base, rows, slate, expected=None):
    value, columns, target = packing(base, rows, slate)
    if expected is not None and value != expected:
        raise ValueError(f"wrong slate value {value} vs {expected}")

    def mod(v, p):
        return {i: x % p for i, x in v.items() if x % p}

    answers = [str(value)]
    best = value
    for p in (2, 3, 5):
        try:
            extra, peak = trellis([(mod(v, p), w) for v, w in columns], mod(target, p), p, 4096)
            best = max(best, value + extra)
            answers.append(f"{extra}@{peak}")
        except OverflowError:
            answers.append("open")
    return " ".join(answers) + " => " + str(ceil(best))


def controls():
    for name, n in [("two-K4", 2), ("two-triples", 3)]:
        rows = [
            ({j + start: 1 for j in c}, 1) for start in [0, 4] for c in combinations(range(4), n)
        ]
        weights = dict.fromkeys(range(len(rows)), Q(1, 3))
        print(name, check(0, rows, weights))
    # Compare against full residue enumeration including free columns and rational coefficients.
    rng = Random(323)
    for p in (2, 3, 5):
        for _ in range(40):
            rows = [
                ({j: Q(rng.randrange(1, 5), 2) for j in range(3)}, rng.randrange(1, 10))
                for _ in range(3)
            ]
            slate = dict.fromkeys(range(3), Q(1, max(sum(r[0][j] for r in rows) for j in range(3))))
            _, columns, target = packing(0, rows, slate)

            def mod(v, p=p):
                return {i: x % p for i, x in v.items() if x % p}

            actual, _ = trellis([(mod(v), w) for v, w in columns], mod(target), p, 4096)
            # For fixed x, u = Ax-b (mod p) uniquely fixes all slack residues.
            best = min(
                sum(w * a for (v, w), a in zip(columns[3:], x))
                + sum(
                    columns[i][1]
                    * ((sum(v[i] * a for (v, w), a in zip(columns[3:], x)) - target[i]) % p)
                    for i in target
                )
                for x in product(range(p), repeat=3)
            )
            if actual != best:
                raise AssertionError((p, best, actual))
    print("120 exhaustive residue controls passed")


def average(slates):
    result = defaultdict(Q)
    for slate in slates:
        for i, w in slate.items():
            result[i] += Q(w) / len(slates)
    return result


def read_receipt(path):
    rows = {}
    sizes = {}
    selected = {}
    banks = defaultdict(dict)
    digest = sha256()
    with path.open("rb") as lines:
        for line in lines:
            digest.update(line)
            if not line.startswith((b"topology_certify ", b"topology_certify_weight_")):
                continue
            tag, _, *fields = line.decode().split()
            rec = dict(token.split("=", 1) for token in fields)
            if tag == "topology_certify":
                header = rec
                continue
            if "numerator" not in rec:
                continue
            q = Q(int(rec["numerator"]), int(rec["denominator"]))
            if tag == "topology_certify_weight_row":
                i = int(rec["ordinal"])
                rows[i] = {}, q
                sizes[i] = int(rec["count"])
            elif tag == "topology_certify_weight_site":
                rows[int(rec["row"])][0][int(rec["site"])] = q
            elif tag == "topology_certify_weight_selection":
                selected[int(rec["row"])] = q
            elif tag == "topology_certify_weight_bank":
                banks[int(rec["bank"])][int(rec["row"])] = q
    if (
        len(rows) != int(header["weight_rows"])
        or len(selected) != int(header["weight_selection_rows"])
        or any(len(rows[i][0]) != n for i, n in sizes.items())
    ):
        raise ValueError("partial weighted receipt")
    return header, rows, selected, list(banks.values()), digest.hexdigest()


def repack(rows):
    # Optional floating proposal. Only the exact capacity-checked fractions are subsequently used.
    import numpy as np
    from scipy.optimize import linprog
    from scipy.sparse import coo_matrix

    cells = [(s, i, float(a)) for i, (row, rhs) in rows.items() for s, a in row.items()]
    sites, ids, data = zip(*cells)
    matrix = coo_matrix((data, (sites, ids))).tocsr()
    obj = np.array([float(rows[i][1]) for i in range(len(rows))])
    rng = Random(871)
    for t in range(4):
        noise = 0 if not t else np.array([rng.uniform(-1e-5, 1e-5) for _ in rows])
        sol = linprog(-obj + noise, matrix, np.ones(matrix.shape[0]), method="highs-ds")
        if not sol.success:
            raise ValueError(sol.message)
        slate = {}
        used = defaultdict(Q)
        for i, x in enumerate(sol.x):
            if x > 1e-9 and rows[i][1] > 0:
                row = rows[i][0]
                w = min(
                    Q(float(x)).limit_denominator(10000),
                    min((1 - used[s]) / a for s, a in row.items()),
                )
                if w:
                    slate[i] = w
                    for s, a in row.items():
                        used[s] += w * a
        yield slate


def native(root, optimize):
    root = root / "topology-native-port.XbBPZMJT"
    for panel in ("panel-private-qualified", "panel-literal-repaired"):
        folder = root / panel
        for case in json.loads((folder / "summary.json").read_text())["cases"]:
            name = case["dataset"]
            if name == "startmat-witness" and panel != "panel-literal-repaired":
                continue
            path = folder / name / "certify.stdout"
            h, rows, selected, banks, digest = read_receipt(path)
            if digest != case["native"]["receipt"]["sha256"]:
                raise ValueError("receipt checksum mismatch")
            print(name, "global", h["lower_bound"], "rows", len(rows), "selected", len(selected))
            if not selected:
                continue
            base = int(h["distinct_floor"])
            total = Q(int(h["weighted_numerator"]), int(h["weighted_denominator"]))
            print("  selected", check(base, rows, selected, total))
            if banks:
                print("  banks", len(banks), check(base, rows, average(banks), total))
            if optimize:
                candidates = list(repack(rows))
                print("  proposal", check(base, rows, candidates[0]))
                print("  average", check(base, rows, average(candidates)))


def historical(root):
    sys.path.insert(0, str(REPO / "tools" / "topology_score_only"))
    from joint_column_proof import _read_pinned, joint_portfolio
    from structural_surplus_proof import load_archive

    folder = root / "topology-certify.lD1gEaw1/native-multiblock/full-proof-cutoff-dec10/hybrid"
    proof = json.loads((folder / "d3.alternate-proof.json").read_text())
    _, receipt = _read_pinned(proof["lp_certificate"])
    inputs = receipt["inputs"]
    archive = load_archive(
        *(_read_pinned(inputs["archived"][k])[0] for k in ["partition", "surplus"])
    )
    _, network = _read_pinned(inputs["network_and_rank"])
    _, weighted = _read_pinned(inputs["weighted"])
    sites, terms, _, verify = joint_portfolio(archive, network, weighted)
    rows = {i: (dict(t.coefficients), t.excess) for i, t in terms.items()}
    slates = [{r["index"]: Q(r["weight"]) for r in receipt["allocations"]}]
    slates += [{int(i): Q(w) for i, w in bank.items()} for bank in proof["banks"]]
    for i in sorted(average(slates)):
        verify(i)
    print("historic d3", len(slates), check(sum(sites.values()), rows, average(slates), 7747))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=REPO.parent / "ogi-phylo-results")
    parser.add_argument("--panel", action="store_true")
    parser.add_argument("--historical", action="store_true")
    parser.add_argument(
        "--repack", action="store_true", help="also try SciPy proposals on full native banks"
    )
    args = parser.parse_args()
    print("slate extra@peak-states for p=2,3,5 => rounded")
    controls()
    if args.panel or args.repack:
        native(args.results, args.repack)
    if args.historical:
        historical(args.results)
