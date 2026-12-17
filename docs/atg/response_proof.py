"""Cross-check mixed proofs in Python on independently reconstructed observations.

Run on directories containing source.pb and proof.txt. The ordinary structural
and weighted premises require a separate native replay. This program checks
the extra hybrid arithmetic, starting from those independently replayed
premises. No native column prices, shape tables or LP state are inputs.
"""

import argparse
import csv
import sys
from collections import Counter, defaultdict
from fractions import Fraction
from math import ceil, lcm
from pathlib import Path

import hybrid
import residue
from flow_shape_check import require, sankoff
from incidence import check_identity, native, parse_tree, receipt


def projected_price(obs, ref, ranks, factors, single):
    """Enumerate all rooted trees by edge insertion and use four-state Sankoff."""
    sites = list(factors)
    require(4 <= len(ranks) <= 7 and 2 <= len(sites) <= 64)
    require(sorted(set(ranks)) == ranks and 0 <= ranks[0] and ranks[-1] < len(obs))
    require(sorted(set(sites)) == sites and 1 <= sites[0] and sites[-1] <= len(ref))
    require(all(0 < v <= 65535 for v in factors.values()))
    tips = [[obs[i].get(s, ref[s - 1]) for s in sites] for i in ranks]
    fixed = [ref[s - 1] for s in sites]
    singleton = [len(set(v)) - 1 for v in zip(*tips, fixed, strict=True)]
    paid = sankoff(tips, fixed)
    prices = paid - singleton
    require(int(prices.min()) >= 0)
    value = int((prices @ list(factors.values())).min())
    require(value > 0)
    # Matched conservative control on these same sites and factors.
    # This comparison holds the selected recipe fixed, without refitting.
    old = paid - [single.get(s, 0) for s in sites]
    conservative = int((old.clip(min=0) @ list(factors.values())).min())
    require(0 <= conservative <= value)
    return value, conservative


def circuit(labels, debit, reps):
    """Eliminate the induced, deduplicated tuple columns over the binary field."""
    support = dict.fromkeys(labels, 1)
    groups = sorted({i for i, t in labels})
    require(len(groups) >= 2 and debit and len(support) == len(labels))
    require(all(reps[i][t] == t for i, t in support))
    pivots = {}
    count = 0
    for key in set(zip(*(reps[i] for i in groups), strict=True)):
        column = set(zip(groups, key, strict=True))
        if not column <= support.keys():
            continue
        count += 1
        while column:
            lead = min(column)
            if lead not in pivots:
                pivots[lead] = column
                break
            column ^= pivots[lead]
    require(count >= debit + len(pivots))
    return support, debit


def projection_pair(obs, ref, weights, rows, terms, debit):
    """Reconstruct bipartite nullity by GF(2) elimination, including the UA."""
    require(len(terms) == 1 and debit > 0)
    left, right = terms[0]
    return _projection_nullity(obs, ref, weights, rows, (left, right), debit)


def projection_triple(obs, ref, weights, rows, terms, debit):
    """Canonical ordered projection triple, with the shared first ID repeated."""
    require(len(terms) == 2 and debit > 0)
    (a, b), (again, c) = terms
    require(a == again)
    return _projection_nullity(obs, ref, weights, rows, (a, b, c), debit)


def _core_rank(center, partner, excluded):
    # Independent reference, including cycles outside the largest component.
    graph = defaultdict(set)
    for a, b in zip(center, partner, strict=True):
        if a in excluded:
            continue
        graph[0, a].add((1, b))
        graph[1, b].add((0, a))
    leaves = [v for v in graph if len(graph[v]) == 1]
    while leaves:
        v = leaves.pop()
        for u in graph.pop(v):
            graph[u].remove(v)
            if len(graph[u]) == 1:
                leaves.append(u)
    active = {a for side, a in graph if not side}
    rank = sum(map(len, graph.values())) // 2 - len(graph)
    while graph:
        rank += 1
        stack = [next(iter(graph))]
        while stack:
            stack.extend(graph.pop(stack.pop(), ()))
    return rank, active


def center_bonus(a, b, c):
    best = 0
    for first, last in ((b, c), (c, b)):
        left, used = _core_rank(a, first, set())
        right, _ = _core_rank(a, last, used)
        if left and right:
            best = max(best, left + right)
    return best


def projection_fiber(obs, ref, weights, rows, terms, debit):
    from stitches_triple_audit import projection_fiber as verify

    return verify(obs, ref, weights, rows, terms, debit)


def projection_paths(obs, ref, weights, rows, terms, target):
    from horizons_audit import projection_paths as verify

    return verify(obs, ref, weights, rows, terms, target)


def projection_hidden(obs, ref, weights, rows, terms, debit):
    """Reconstruct every possible tight Hamming tree with up to one extra word."""
    require(len(terms) > 0 and debit > 0)
    key = terms[0][0]
    chosen = Counter(site for _, site in terms)
    require(
        terms == [(key, site) for site in sorted(chosen.elements())]
        and max(chosen.values()) <= 2,
        "hidden terms",
    )
    coeff, floor, cols = _projection_parts(obs, ref, weights, rows, (key,), 0)
    require(chosen.keys() <= coeff.keys(), "hidden subset")
    words = set(cols[0])
    require(debit <= 2 * len(words) and debit < 2**63 - 2)
    alphabet = [len(set(v)) - 1 for v in zip(*words, strict=True)]
    levels = [{i for i, j in enumerate(coeff) if chosen[j] >= k} for k in (1, 2)]
    need = sum(alphabet[i] for level in levels for i in level) + debit
    hidden = sum(alphabet) + floor + 1 - len(words)
    require(hidden in (0, 1), "hidden word count")

    def neighbors(word, omit):
        for i, letter in enumerate(word):
            if i not in omit:
                for alt in range(4):
                    if alt != letter:
                        yield word[:i] + (alt,) + word[i + 1 :]

    def components(omit):
        ids = {}
        n = 0
        for v in words:
            if v in ids:
                continue
            n += 1
            ids[v] = n
            stack = [v]
            while stack:
                for u in neighbors(stack.pop(), omit):
                    if u in words and u not in ids:
                        ids[u] = n
                        stack.append(u)
        return ids, n

    whole, count = components(())
    cuts = [(level, *components(level)) for level in levels if level]
    if not hidden:
        require(
            count > 1 or sum(n - 1 for _, _, n in cuts) >= need, "excess hidden bonus"
        )
    else:
        require(count > 1, "connected observations")
        # A connecting word must neighbor every component. Intersect
        # their outer boundaries, then count restricted merges exactly.
        boundary = [set() for _ in range(count)]
        for v, label in whole.items():
            boundary[label - 1].update(u for u in neighbors(v, ()) if u not in words)
        for extra in set.intersection(*boundary):
            # Both levels must use this very same completion.
            value = 0
            for level, parts, groups in cuts:
                merged = {parts[u] for u in neighbors(extra, level) if u in words}
                value += groups - len(merged)
            require(value >= need, "excess hidden bonus")
    return {j: debit + chosen[j] for j in coeff}, debit * (floor + 1)


def projection_center(obs, ref, weights, rows, terms, debit):
    """The center ID may come after one or both partner IDs."""
    require(len(terms) == 2 and debit >= 2)
    (a, b), (again, c) = terms
    require(a == again and a != b and a != c and b < c)
    load, charge, columns = _projection_parts(obs, ref, weights, rows, (a, b, c), debit)
    require(center_bonus(*columns) >= debit, "excess center debit")
    return load, charge


def _projection_parts(obs, ref, weights, rows, keys, debit):
    require(0 <= min(keys) and max(keys) < len(rows))
    load = Counter()
    charge = debit
    columns = []
    for key in keys:
        coeff, floor = weights[key]
        require(rows[key]["ordinal"] == key and rows[key]["kind"] == 0)
        require(floor > 0 and floor.denominator == 1 and 0 < len(coeff) <= 32)
        require(list(coeff) == sorted(coeff))
        require(all(0 < j <= len(ref) and v == 1 for j, v in coeff.items()))
        # A site consumes capacity once per projection in which it occurs.
        load.update(coeff)
        charge += floor
        columns.append(
            [tuple(tip.get(j, ref[j - 1]) for j in coeff) for tip in [*obs, {}]]
        )
    return dict(load), charge, columns


def _projection_nullity(obs, ref, weights, rows, keys, debit):
    require(tuple(sorted(set(keys))) == keys)
    load, charge, columns = _projection_parts(obs, ref, weights, rows, keys, debit)
    edges = set(zip(*columns, strict=True))
    pivots = {}
    for edge in edges:
        col = set(enumerate(edge))
        while col:
            p = min(col)
            if p not in pivots:
                pivots[p] = col
                break
            col ^= pivots[p]
    require(len(edges) - len(pivots) >= debit, "excess projection cycle charge")
    return dict(load), charge


def combine(divisor, terms, bank):
    rhs = 0
    coeff = Counter()
    require(divisor > 1 and len(dict(terms)) == len(terms) > 0)
    for i, multiple in terms:
        a, b = bank[i]
        require(0 < multiple < divisor)
        scale = lcm(b.denominator, *(v.denominator for v in a.values()))
        rhs += multiple * int(scale * b)
        for k, v in a.items():
            coeff[k] += multiple * int(scale * v)
    row = {k: -(-x // divisor) for k, x in coeff.items() if -(-x // divisor)}
    return row, -(-rhs // divisor)


def audit(source, proof):
    if not __debug__:
        raise RuntimeError("Enable assertions for the historical arithmetic checker")
    graph = native(source)
    raw, *_ = parse_tree(graph)
    h, rows = receipt(proof.read_text())
    check_identity(h, raw, graph.reference, graph.reference_id)
    obs = [{s: (1, 2, 4, 8).index(v) for s, v in row} for _, row in sorted(raw.items())]
    ref = [b"ACGT".index(v) for v in graph.reference.upper()]
    require(
        len(obs) == h["leaves"] and len(ref) == h["sites"] and h["proof_version"] == 5
    )
    states = defaultdict(set)
    for sample in obs:
        for s, x in sample.items():
            states[s].add(x)
    single = {s: len(a | {ref[s - 1]}) - 1 for s, a in states.items()}
    base = sum(single.values())
    require(base == h["distinct_floor"])
    _, weights, _, _, digest = residue.read_receipt(proof)
    owners = defaultdict(list)
    for r in rows["topology_certify_structural_site"]:
        owners[r["block"]].append(r["site"])
    reps = {}
    surplus = {}
    for block in rows["topology_certify_structural_block"]:
        i = block["ordinal"]
        first = {}
        reps[i] = []
        for rank, record in enumerate([*obs, {}]):
            code = tuple(record.get(s, ref[s - 1]) for s in owners[i])
            reps[i].append(first.setdefault(code, rank))
        require(len(first) == block["distinct"])
        surplus[i] = block["lower"] - sum(single.get(s, 0) for s in owners[i])
        require(surplus[i] >= 0)
    primitives, selected = {}, {}
    shapes = set()
    shape_cuts = set()
    shape_sites = set()
    other_sites = set()
    splits = []
    stronger = 0
    for i, r in enumerate(rows["topology_certify_hybrid"]):
        kind, index = r["kind"], r["index"]
        require(r["ordinal"] == i)
        n, d = r["n"], r["d"]
        terms = (
            [tuple(map(int, t.split(":"))) for t in r["terms"].split(",")]
            if "terms" in r
            else []
        )
        if kind == "q":
            require(all(t == 0 for t, _ in terms[:index]))
            ranks = [v for _, v in terms[:index]]
            a = dict(terms[index:])
            require(index == len(ranks) and len(terms) == len(a) + index)
            b, old = projected_price(obs, ref, ranks, a, single)
            stronger += int(b > old)
            shapes.add(i)
            splits.append((i, len(ranks), len(a), b, old))
        elif kind == "m":
            a, b = circuit(terms, index, reps)
        elif kind in ("r", "t", "u", "f", "h", "p"):
            evaluate = {
                "r": projection_pair,
                "t": projection_triple,
                "u": projection_center,
                "f": projection_fiber,
                "h": projection_hidden,
                "p": projection_paths,
            }[kind]
            a, b = evaluate(
                obs, ref, weights, rows["topology_certify_weight_row"], terms, index
            )
        elif kind == "w":
            a, b = weights[index]
        elif kind == "b":
            a = dict.fromkeys(owners[index], 1)
            a.update({(index, k): -1 for k in set(reps[index])})
            b = surplus[index]
        elif kind == "c":
            clause = rows["topology_certify_structural_clause"][index]
            a, b = {}, Fraction(1)
            for side in ("left", "right"):
                block = clause[side]
                factor = Fraction(1, clause[side + "_debit"])
                a.update(dict.fromkeys(owners[block], factor))
                b += factor * surplus[block]
        else:
            require(kind == "g" and n)
            a, b = combine(index, terms, primitives)
            if any(j in shapes for j, _ in terms):
                shape_cuts.add(i)
        if kind != "g":
            primitives[i] = a, b
        if n:
            selected[i] = a, b, Fraction(n, d)
            if kind == "q":
                shape_sites.update(a)
            elif i not in shape_cuts:
                other_sites.update(k for k in a if type(k) is int)
    require(len(rows["topology_certify_hybrid"]) == h["hybrid_rows"])
    total, prices, slacks, cols, target = hybrid.exact(base, selected)
    require(total == Fraction(h["hybrid_numerator"], h["hybrid_denominator"]))
    p = h["hybrid_prime"]
    bonus = (
        hybrid.mod_extra(prices, slacks, cols, target, p, cap=65536)[0]
        if p
        else Fraction()
    )
    require(
        bonus == Fraction(h["hybrid_extra_numerator"], h["hybrid_extra_denominator"])
    )
    require(ceil(total + bonus) == h["hybrid_lower"])
    require(max(h["hybrid_prior"], h["hybrid_lower"]) == h["lower_bound"])
    return {
        "lower": h["lower_bound"],
        "prior": h["hybrid_prior"],
        "total": str(total),
        "extra": str(bonus),
        "rows": h["hybrid_rows"],
        "q": len(shapes),
        "paid_q": len(shapes & selected.keys()),
        "q_cuts": len(shape_cuts),
        "q_stronger": stronger,
        "paid_other": len(selected.keys() - shapes - shape_cuts),
        "shared_sites": len(shape_sites & other_sites),
        "q_details": ",".join("/".join(map(str, item)) for item in splits),
        "sha256": digest,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", nargs="+", type=Path)
    args = parser.parse_args()
    writer = None
    for folder in args.folders:
        row = {
            "folder": str(folder),
            **audit(folder / "source.pb", folder / "proof.txt"),
        }
        if not writer:
            writer = csv.DictWriter(
                sys.stdout, list(row), delimiter="\t", lineterminator="\n"
            )
            writer.writeheader()
        writer.writerow(row)


if __name__ == "__main__":
    main()
