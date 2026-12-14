"""Offline score-only replay of archived unit-cost charts. Run from the repository root."""

import hashlib
import itertools
import json
import sys
from graphlib import TopologicalSorter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from larch3_shared.geometry import _ALLELE, _fields, _mutation

ARCHIVE = ROOT.parent / "ogi-phylo-results"
BITS = (1, 2, 4, 8)


def join(selection, ref, weights):
    """Return a sparse response, scalar minimum and pattern and raw site counts."""
    support = {}
    degree = len(selection)
    cost = 0
    for changes, child_cost in selection:
        cost += child_cost
        for site, mask in changes:
            if site not in support:
                support[site] = [degree if bit == ref[site] else 0 for bit in BITS]
            counts = support[site]
            for i, bit in enumerate(BITS):
                counts[i] += bool(bit & mask) - (bit == ref[site])
    result = []
    raw = 0
    for site, counts in sorted(support.items()):
        best = max(counts)
        raw += weights[site]
        cost += weights[site] * (degree - best)
        mask = sum(bit for bit, count in zip(BITS, counts) if count == best)
        if mask != ref[site]:
            result.append((site, mask))
    return tuple(result), cost, len(support), raw


def check_join():
    for ref, a, b, c in itertools.product(BITS, range(1, 16), range(1, 16), range(1, 16)):
        children = (a, b, c)
        selected = [(() if mask == ref else ((0, mask),), 2) for mask in children]
        row, baseline, _, _ = join(selected, (ref,), (3,))
        dense = {s: 6 + 3 * sum(not (m & s) for m in children) for s in BITS}
        best = min(dense.values())
        expected = sum(s for s in BITS if dense[s] == best)
        if baseline != best or dict(row).get(0, ref) != expected:
            raise ValueError("ternary join mismatch")


def pattern_weights(states, ref):
    """Keep the first site with each exact reference and named observation vector."""
    columns = [[] for _ in ref]
    for node, row in states.items():
        for site, mask in row.items():
            columns[site].append((node << 4) | mask)
    first, weights = {}, {}
    for site, entries in enumerate(columns):
        index = first.setdefault((ref[site], tuple(entries)), site)
        weights[index] = weights.get(index, 0) + 1
    return weights


def replay(label, source_path, pin, native):
    source = source_path.read_bytes()
    if not native["exact"] or hashlib.sha256(source).hexdigest() != pin["sha256"]:
        raise ValueError("unexpected source or reference result")
    # Decode these pinned files only. Reconstruct the observed tip masks
    # on every path. Internal labels have no role in the later optimization.
    groups, names, writes = {}, {}, {}
    order = TopologicalSorter()
    ref = None
    edge_count = 0
    for tag, wire, raw in _fields(source):
        if wire != 2:
            continue
        if tag == 4:
            ref = bytes(_ALLELE[base] for base in raw)
        elif tag == 2:
            node = {k: v for k, _, v in _fields(raw)}
            key = node.get(1, 0)
            groups.setdefault(key, {})
            if 2 in node:
                names[key] = node[2]
        elif tag == 1:
            edge = list(_fields(raw))
            ids = {k: v for k, w, v in edge if w == 0}
            parent, group, child = (ids.get(k, 0) for k in (2, 3, 4))
            groups.setdefault(parent, {}).setdefault(group, []).append(child)
            changes = dict(_mutation(v) for k, w, v in edge if k == 5 and w == 2)
            writes.setdefault(parent, []).append((child, changes))
            order.add(parent, child)
            edge_count += 1
    nodes = tuple(order.static_order())
    root = nodes[-1]
    if (
        len(ref) != native["sites"]
        or edge_count != native["edges"]
        or len(groups) != native["nodes"]
        or len(groups[root]) != 1
        or len(set(names.values())) != native["leaves"]
        or len(names) != native["leaves"]
        or set(names) != {node for node in groups if not groups[node]}
    ):
        raise ValueError("inconsistent archive metadata")
    states = {root: {}}
    for node in reversed(nodes):
        parent_state = states[node]
        for child, updates in writes.pop(node, ()):
            row = parent_state.copy()
            for site, mask in updates.items():
                if mask == ref[site]:
                    row.pop(site, None)
                else:
                    row[site] = mask
            if states.setdefault(child, row) != row:
                raise ValueError("inconsistent assigned genomes")
        if node not in names:
            del states[node]
    if sum(map(len, states.values())) != native["observation_entries"]:
        raise ValueError("unexpected sparse leaf count")
    weights = pattern_weights(states, ref)
    if len(weights) != native["patterns"] or sum(weights.values()) != native["sites"]:
        raise ValueError("unexpected pattern count")
    table = {}
    products = dense_slots = sparse_slots = raw_slots = emitted = max_width = 0
    for node in nodes:
        if node in names:
            leaf = tuple(
                sorted((site, m) for site, m in states.pop(node).items() if site in weights)
            )
            table[node] = {leaf: 0}
            continue
        pools = [
            [entry for child in options for entry in table[child].items()]
            for options in groups[node].values()
        ]
        if node == root:
            score = min(
                cost + sum(weights[pos] for pos, mask in row if not (mask & ref[pos]))
                for row, cost in pools[0]
            )
            continue
        table[node] = out = {}
        for selection in itertools.product(*pools):
            row, cost, touched, raw = join(selection, ref, weights)
            raw_slots += raw
            products += 1
            dense_slots += native["patterns"]
            sparse_slots += touched
            out[row] = min(out.get(row, cost), cost)
        emitted += sum(map(len, out))
        max_width = max(max_width, len(out))
    if score != native["chart_score"]:
        raise ValueError(f"{label} has {score}, expected {native['chart_score']}")
    return label, score, products, dense_slots, sparse_slots, raw_slots, emitted, max_width


if __name__ == "__main__":
    check_join()
    print(
        "case",
        "total",
        "nonterminal_products",
        "dense_pattern_slots",
        "visited_patterns",
        "equivalent_raw_columns",
        "retained_nondefault_entries",
        "max_internal_width",
        sep="\t",
    )
    for cohort, cases in (
        (
            "same-tree-drift-qualification.lvUGGl18/suite-v2",
            [f"d{i}/larch/cold" for i in range(1, 11)] + ["startmat/larch/cold"],
        ),
        ("20c-adaptive-comparison.i7hApPPB", ["adaptive/cold", "recovery/cold"]),
    ):
        for case in cases:
            folder = ARCHIVE / cohort / case
            pin = json.loads((folder / "PLAN.json").read_text())["source"]
            chart = json.loads((folder / "RESULT.json").read_text())["chart"]
            path = ARCHIVE / pin["path"].split("/ogi-phylo-results/")[1]
            print(*replay(case, path, pin, chart), sep="\t", flush=True)
    for case in (
        "merge-smoke",
        "raw-de-novo-union",
        "paired-de-novo-union",
        "full-original-graft-union",
        "historical-best-graft-source-union",
    ):
        folder = ARCHIVE / "startmat-hamming-one.js9vnYuf" / case
        receipt = json.loads((folder / "FINAL.json").read_text())
        print(
            *replay(case, folder / "source.pb", receipt["source"], receipt["native_chart"]),
            sep="\t",
            flush=True,
        )
