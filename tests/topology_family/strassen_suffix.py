"""Quotient the B1 deterministic prefix by suffix and incoming incidences."""

import argparse
import json
import random
import sys
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path

from count import ORACLES, boxes

sys.path.insert(0, str(ORACLES))
from experiment import CASES, Circuit, fold, read, routes, topologies, validate
from oracle import explicit


def plans(addresses, columns, work):
    """At each prefix length, record equal and strictly wider future choices."""
    n = len(addresses)
    if n == 1:
        return [None] * len(columns)
    work["address_comparisons"] += n * (n - 1)
    wider = [{j for j in range(n) if i == j or addresses[i] <= addresses[j]} for i in range(n)]
    result = [None] * len(columns)
    for k in reversed(range(len(columns))):
        # A plan at k applies just AFTER column k. At the final column
        # only addresses matter. Mutual containment is an equivalence.
        work["relation_entries"] += sum(map(len, wider))
        rep = [1 << min(j for j in row if i in wider[j]) for i, row in enumerate(wider)]
        strict = [sum(1 << j for j in row if i not in wider[j]) for i, row in enumerate(wider)]
        result[k] = rep, strict
        if k:
            allow = columns[k]
            work["suffix_comparisons"] += sum(len(row) - 1 for row in wider)
            wider = [{j for j in row if i == j or allow[i] <= allow[j]}
                     for i, row in enumerate(wider)]
    return result


def reduce_prefix(mask, plan, work):
    if plan is None:
        return mask
    representatives, strict = plan
    bits, result = mask, 0
    while bits:
        bit = bits & -bits
        bits ^= bit
        i = bit.bit_length() - 1
        work["owner_visits"] += 1
        if not strict[i] & mask:
            result |= representatives[i]
    assert result
    return result


def quotient(g):
    """Return only the distinct count and support. Bits are behavior IDs."""
    groups = defaultdict(lambda: defaultdict(list))
    incoming = defaultdict(set)
    incoming[g.root].add((-1, -1))
    work, stats = Counter(), Counter()
    for v, parts in g.slots.items():
        groups[0 if v == g.root else g.cover[v]][tuple(parts)].append(v)
        for span, children in parts.items():
            for child in children:
                work["incoming_edges"] += 1
                incoming[child].add((v, span))
    # A completed gate placed at node v is an index for finding gates
    # allowed by incoming slots. It need not be physically realized at v.
    index = defaultdict(list)
    circuit = Circuit()
    for mask in sorted(groups.keys() - {0}, key=lambda x: (x.bit_count(), x)) + [0]:
        for parts, nodes in groups[mask].items():
            columns = []
            for part in parts:
                sets = [{gate for c in g.slots[v][part] for gate in index[c]} for v in nodes]
                work["column_entries"] += sum(map(len, sets))
                columns.append(sets)
            reductions = plans([incoming[v] for v in nodes], columns, work)
            current = {(1 << len(nodes)) - 1: None}
            for column, plan in zip(columns, reductions, strict=True):
                owners = defaultdict(int)
                for i, row in enumerate(column):
                    for child in row:
                        owners[child] |= 1 << i
                choices = {}
                for gate, bits in owners.items():
                    choices[bits] = circuit.accumulate(choices.get(bits), gate)
                stats["products"] += len(current) * len(choices)
                joint = {}
                for left, a in current.items():
                    for right, b in choices.items():
                        if left & right:
                            key = reduce_prefix(left & right, plan, work)
                            gate = circuit.accumulate(a, b, True)
                            joint[key] = circuit.accumulate(joint.get(key), gate)
                current = joint
                stats["max_prefix"] = max(stats["max_prefix"], len(current))
            for bits, gate in current.items():
                if not parts:
                    gate = 0
                assert gate is not None
                if parts and mask and mask != g.cover[g.root]:
                    circuit.mark.append((mask, gate))
                while bits:
                    bit = bits & -bits
                    index[nodes[bit.bit_length() - 1]].append(gate)
                    bits ^= bit
                stats["states"] += int(bool(mask))
    (root,) = index[g.root]
    stats["gates"] = len(circuit.ops)
    return circuit.evaluate(root), stats, work


def prefix(n, identify=False):
    tips, nodes = boxes([[(0,) if i == j else (0, 1) for i in range(n)] for j in range(n)])
    if identify:
        # Expose parent i with a distinct sibling tree on one fixed span.
        # Each sibling has a cherry joining its first tip to tip i+1.
        (parents,) = nodes.pop(max(nodes))
        start = max(nodes) + 1
        extra = range(start, start + n + 1)
        tips.update({v: f"z{v:05d}".encode() for v in extra})

        def add(*slots):
            v = len(tips) + len(nodes)
            nodes[v] = slots
            return v

        outer = []
        for p, v in zip(parents, extra[1:], strict=True):
            cherry = add((start,), (v,))
            sibling = add((cherry,), *((j,) for j in extra[1:] if j != v))
            outer.append(add((p,), (sibling,)))
        add(tuple(outer))
    return validate({**dict.fromkeys(tips, ()), **nodes}, tips)


def compare(name, g, ref=None):
    shapes, base, _ = topologies(g)
    actual, stats, work = quotient(g)
    assert shapes == actual
    total, marked = actual
    physical = routes(g)
    if ref is None:
        if name == "prefix-16":
            n = 16
            for i in range(n):
                whole, cherry = 7 << (3 * i), 3 << (3 * i)
                assert marked[whole] == total and physical[1][whole] == physical[0]
                assert marked[cherry] == 2**(n - 1) - 1
                assert physical[1][cherry] == (n - 1) * 2**(n - 2)
        else:
            assert explicit(g) == (actual, physical)
    else:
        assert total == ref["distinct_topologies"] and len(marked) == ref["proper_clades"]
        assert physical[0] == ref["raw"]["routes"]
        reduced = routes(fold(g))
        assert reduced[0] == ref["signature_fold"]["routes"]
        rows = "".join(f"{m:x}\t{marked[m]}\t{physical[1][m]}\t{reduced[1][m]}\n"
                       for m in sorted(marked))
        assert sha256(rows.encode()).hexdigest() == ref["support_rows_sha256"]
    return dict(case=name, distinct=total, routes=physical[0], clades=len(marked),
                original={k: base[k] for k in stats}, quotient=stats, bookkeeping=work)


def controls():
    rng = random.Random(20261221)
    for _ in range(64):
        slots = rng.randrange(2, 5)
        parents = [[tuple(rng.sample(range(5), rng.randrange(1, 5))) for _ in range(slots)]
                   for _ in range(rng.randrange(1, 6))]
        tips, nodes = boxes(parents)
        compare("random", validate({**dict.fromkeys(tips, ()), **nodes}, tips))
    for n, identify in ((8, False), (8, True), (16, False)):
        name = f"prefix-{n}" + ("-identified" if identify else "")
        result = compare(name, prefix(n, identify))
        assert result["routes"] == n * 2**(n - 1)
        assert result["distinct"] == (result["routes"] if identify else 2**n - 1)
        assert result["original"]["max_prefix"] == 2**n - 1
        assert result["quotient"]["max_prefix"] == (2**n - 1 if identify else 2)
        print(json.dumps(result, sort_keys=True))


def main():
    if not __debug__:
        raise RuntimeError("Run without -O so graph and result checks are active")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, nargs="?", default=Path.home() / "matsen/larch/data")
    parser.add_argument("--self-test", action="store_true", help="run only the synthetic checks")
    args = parser.parse_args()
    controls()
    if not args.self_test:
        references = json.loads((ORACLES / "counts.json").read_text())
        for case, (filename, digest, mode) in CASES.items():
            g, _ = read(args.data / filename, digest, mode)
            print(json.dumps(compare(case, g, references[case]), sort_keys=True))


if __name__ == "__main__":
    main()
