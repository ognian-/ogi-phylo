"""Diagnostic multipartite incidence cuts on archived structural partitions.

Reads the historical native panel as evidence, without rerunning the certificate
checker. Uses the independent Source reader and checks tip identities, active
coordinates, distinct genotype counts, and the archived pair ranks it tests.
"""

import argparse
import json
import sys
from collections import Counter, defaultdict
from fractions import Fraction
from hashlib import sha256
from itertools import combinations
from math import ceil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from repl import check_identity, receipt
from replay import native, parse_tree


def partition(folder, case):
    assert (
        sha256((folder / "source.pb").read_bytes()).hexdigest() == case["staged_source"]["sha256"]
    )
    assert (
        sha256((folder / "certify.stdout").read_bytes()).hexdigest()
        == case["native"]["receipt"]["sha256"]
    )
    h, data = receipt((folder / "certify.stdout").read_text())
    graph = native(folder / "source.pb")
    obs = parse_tree(graph)[0]
    check_identity(h, obs, graph.reference, graph.reference_id)
    blocks = data["topology_certify_structural_block"]
    if not blocks:
        return None
    ids = {}
    for entry in data["topology_certify_structural_site"]:
        site = entry["site"]
        assert site not in ids
        ids[site] = entry["block"]
    assert len(ids) == h["active_sites"]
    assert sum(r["lower"] for r in blocks) == h["structural_intrinsic"]
    # Pack non-reference alleles in private site lanes. Final row = fixed UA.
    codes = [[0] * (len(obs) + 1) for b in blocks]
    lane = {}
    widths = Counter()
    for site, i in ids.items():
        lane[site] = 4 * widths[i]
        widths[i] += 1
    for tip, (_, row) in enumerate(sorted(obs.items())):
        for site, state in row:
            codes[ids[site]][tip] |= state << lane[site]
    for i, block in enumerate(blocks):
        assert len(set(codes[i])) == block["distinct"] and widths[i] == block["width"]
    pairs = {(r["left"], r["right"]): r["rank"] for r in data["topology_certify_structural_rank"]}
    x = {r["block"]: r["value"] for r in data["topology_certify_structural_allocation"]}
    assert (
        h["structural_exact"]
        and sum(x.values()) + h["structural_intrinsic"] == h["structural_lower"]
    )
    assert all(x[a] + x[b] >= v for (a, b), v in pairs.items())
    return h, data, codes, pairs, x


def bits(codes):
    labels = {}
    packed = []
    for label in codes:
        j = labels.setdefault(label, len(labels))
        packed.append(j)
    rows = [0] * len(labels)
    for i, j in enumerate(packed):
        rows[j] |= 1 << i
    return packed, rows


def nullity(inputs):
    # Duplicating observations does not affect row rank.
    pivots = {}
    for _, rows in inputs:
        for v in rows:
            while v:
                i = v.bit_length()
                if i not in pivots:
                    pivots[i] = v
                    break
                v ^= pivots[i]
    n = len(set(zip(*(p for p, _ in inputs))))
    return n - len(pivots)


def dependencies(cols, blocks):
    """Emit fundamental binary circuits and their union, with its nullity."""
    codes = [cols[i][0] for i in blocks]
    start = 0
    indicators = []
    for i in blocks:
        width = len(cols[i][1])
        indicators.append([1 << (start + j) for j in range(width)])
        start += width
    pivots = {}
    circuits = []
    tuples = sorted(set(zip(*codes)))
    for j, key in enumerate(tuples):
        v = sum(t[i] for t, i in zip(indicators, key))
        support = 1 << j
        while v:
            i = v.bit_length()
            if i not in pivots:
                pivots[i] = v, support
                break
            v ^= pivots[i][0]
            support ^= pivots[i][1]
        else:
            circuits.append(support)

    def term(mask):
        rows = set()
        while mask:
            low = mask & -mask
            mask ^= low
            rows.update(zip(blocks, tuples[low.bit_length() - 1]))
        return tuple(sorted(rows))

    combined = 0
    for support in circuits:
        combined |= support
        yield term(support), 1
    if len(circuits) > 1:
        yield term(combined), len(circuits)


def pack(weights):
    """Use floats to propose weights, then check every debit exactly."""
    import numpy as np
    from scipy.optimize import linprog
    from scipy.sparse import csc_matrix

    ids, index, pointers = {}, [], [0]
    for rows in weights:
        index.extend(ids.setdefault(i, len(ids)) for i in rows)
        pointers.append(len(index))
    matrix = csc_matrix((np.ones(len(index)), index, pointers), shape=(len(ids), len(weights)))
    result = linprog(
        -np.array(list(weights.values())), A_ub=matrix, b_ub=np.ones(len(ids)), method="highs-ds"
    )
    assert result.success
    masses = {
        s: Fraction(float(v)).limit_denominator(10000)
        for s, v in zip(weights, result.x, strict=True)
        if v > 1e-10
    }
    load = Counter()
    for rows, v in masses.items():
        for j in rows:
            load[j] += v
    assert min(masses.values()) > 0 and max(load.values()) <= 1
    return sum(v * weights[s] for s, v in masses.items()), masses


def solve(data, cols, cuts):
    weights = cuts.copy()
    clauses = {}
    for c in data["topology_certify_structural_clause"]:
        p = tuple(sorted((c["left"], c["right"])))
        rows = tuple((i, j) for i in p for j in range(len(cols[i][1])))
        debit = min(c["left_debit"], c["right_debit"])
        if debit > weights.get(rows, 0):
            weights[rows] = debit
            clauses[rows] = c["ordinal"]
    price, masses = pack(weights)
    terms = []
    for rows, v in masses.items():
        if rows in clauses:
            proof = clauses[rows]
        else:
            groups = defaultdict(list)
            for i, j in rows:
                groups[i].append(cols[i][0].index(j))
            proof = [[i, tips] for i, tips in groups.items()]
        terms.append([v.numerator, v.denominator, weights[rows], proof])
    return price, terms


def search(name, raw):
    h, data, codes, pairs, x = raw
    cols = list(map(bits, codes))
    priority = Counter()
    for (a, b), rank in pairs.items():
        priority[a] += rank
        priority[b] += rank
    pool = sorted(range(len(cols)), key=lambda i: (-priority[i], -len(cols[i][1]), i))[:30]
    cuts, whole = {}, pairs.copy()
    for c in data["topology_certify_structural_clause"]:
        pair = tuple(sorted((c["left"], c["right"])))
        whole[pair] = max(whole.get(pair, 0), min(c["left_debit"], c["right_debit"]))
    base = h["structural_intrinsic"]
    best = None
    for k in (2, 3, 4):
        count = violations = 0
        for blocks in pairs if k == 2 else combinations(sorted(pool[: 20 if k == 4 else 30]), k):
            n = nullity([cols[i] for i in blocks])
            if k == 2:
                assert n == pairs[blocks]
            count += 1
            if not n:
                continue
            violations += n > sum(x[i] for i in blocks)
            whole[blocks] = max(n, whole.get(blocks, 0))
            for rows, z in dependencies(cols, blocks):
                cuts[rows] = max(cuts.get(rows, 0), z)
        price, terms = solve(data, cols, cuts)
        coarse = pack(whole)[0]
        floor = base + ceil(price)
        if best is None or floor > best["floor"]:
            best = {"floor": floor, "terms": terms}
        print(name, k, count, violations, base, coarse, price, floor, h["lower_bound"], flush=True)
    return best


def ternary_nullity(columns):
    """Sparse column elimination mod 3 for the independent field control."""
    tuples = set(zip(*columns))
    basis = {}
    for key in tuples:
        v = dict.fromkeys(enumerate(key), 1)
        while v:
            pivot = min(v)
            c = v[pivot]
            if pivot not in basis:
                # The two nonzero elements of F3 are self-inverse.
                basis[pivot] = {i: x * c % 3 for i, x in v.items()}
                break
            for i, x in basis[pivot].items():
                v[i] = (v.get(i, 0) - c * x) % 3
                if not v[i]:
                    del v[i]
    return len(tuples) - len(basis)


def verify(raw, record):
    """Rebuild each selected induced submatrix from its genotype representatives."""
    h, data, codes, _, _ = raw
    labels = []
    for column in codes:
        ids = {}
        labels.append([ids.setdefault(x, i) for i, x in enumerate(column)])
    load = Counter()
    total = Fraction(h["structural_intrinsic"])
    stronger_mod_two = 0
    for num, den, debit, evidence in record["terms"]:
        assert all(type(v) is int and v > 0 for v in (num, den, debit))
        v = Fraction(num, den)
        if type(evidence) is int:
            assert evidence >= 0
            c = data["topology_certify_structural_clause"][evidence]
            assert debit <= min(c["left_debit"], c["right_debit"])
            selected = {i: set(labels[i]) for i in (c["left"], c["right"])}
        else:
            selected = {}
            for i, tips in evidence:
                assert type(i) is int and i >= 0 and i not in selected
                assert tips and all(type(t) is int and t >= 0 and labels[i][t] == t for t in tips)
                selected[i] = set(tips)
            assert len(selected) >= 2
            keep = [
                t
                for t in range(len(labels[0]))
                if all(labels[i][t] in allowed for i, allowed in selected.items())
            ]
            columns = [[labels[i][t] for t in keep] for i in selected]
            assert nullity([bits(column) for column in columns]) >= debit
            if len(selected) > 2 and ternary_nullity(columns) < debit:
                stronger_mod_two += 1
        for i, tips in selected.items():
            for t in tips:
                load[i, t] += v
                assert load[i, t] <= 1
        total += debit * v
    assert ceil(total) == record["floor"] <= h["upper_bound"]
    return total, stronger_mod_two


def main():
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=ROOT.parent / "ogi-phylo-results")
    parser.add_argument(
        "--search", type=Path, help="Regenerate proposals into a new JSON file using SciPy"
    )
    parser.add_argument(
        "--cuts", type=Path, default=Path(__file__).with_name("incidence-cuts.json")
    )
    args = parser.parse_args()
    folder = args.archive / "topology-native-port.XbBPZMJT/panel-private-qualified"
    panel = (folder / "summary.json").read_bytes()
    assert (
        sha256(panel).hexdigest()
        == "1b5428f648de32ebf040f77d4fcb8356de2c21238c57d7899558c87d04fa5e84"
    )
    cases = {row["dataset"]: row for row in json.loads(panel)["cases"]}
    if args.search:
        records = {}
        print("dataset arity tested violations intrinsic block_excess row_excess floor native")
    else:
        records = json.loads(args.cuts.read_text())
    for name in (f"d{i}" for i in range(1, 11)):
        raw = partition(folder / name, cases[name])
        if raw is None:
            assert name in ("d5", "d9") and name not in records
            continue
        if args.search:
            records[name] = search(name, raw)
        total, binary_only = verify(raw, records[name])
        if not args.search:
            print(
                name,
                "verified packing",
                total,
                "ceil",
                ceil(total),
                "native",
                raw[0]["lower_bound"],
                "terms failing mod 3",
                binary_only,
            )
    if args.search:
        with args.search.open("x") as out:
            json.dump(records, out, separators=(",", ":"))
            out.write("\n")


if __name__ == "__main__":
    main()
