"""Research count and all-clade support on pinned DAG fixtures.

Only the topology projection of the wire format is read. Run with assertions enabled.
"""

import gzip
import json
import runpy
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass
from fractions import Fraction
from graphlib import TopologicalSorter
from hashlib import sha256
from itertools import combinations
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
WIRE = runpy.run_path(str(REPO / "tests/app368/io_cli_oracle.py"))
CASES = {
    "full": (
        "testcase/full_dag.pb.gz",
        "19b429c8156e06fd3959650cd86398c0d6f499cbcf259f008a76159bfc12c9df",
        "names",
    ),
    "merged": (
        "larch_merged_dag.pb",
        "d297c0baa65b96be674f2332cb09d6ababf857e4fce54db427aacfd27b3aa80e",
        "names",
    ),
    "optimized": (
        "seedtree/seedtree_optimized_MADAG.pb",
        "aa7ae3b8890c9ed1ab337273bad76bd69ff460f4e813bedf977b9fa6d902cf08",
        "node_id",
    ),
}


@dataclass
class Graph:
    root: int
    cover: dict
    slots: dict


def validate(children, tips):
    """Check one universe, no aliases between tips, and one unary UA."""
    order = TopologicalSorter({v: [c for row in rows for c in row] for v, rows in children.items()})
    incoming = {c for rows in children.values() for row in rows for c in row}
    (root,) = children.keys() - incoming
    assert set(tips) == {v for v, rows in children.items() if not rows}
    assert len(set(tips.values())) == len(tips) and incoming <= children.keys()
    rank = {key: 1 << i for i, key in enumerate(sorted(tips.values()))}
    cover, slots = {}, {}
    for v in order.static_order():
        rows = children[v]
        parts = {}
        union = rank[tips[v]] if v in tips else 0
        for row in rows:
            assert row and len(set(row)) == len(row)
            (mask,) = {cover[c] for c in row}
            assert mask and not union & mask
            union |= mask
            parts[mask] = tuple(row)
        assert (len(parts) == 1) == (v == root)
        cover[v] = union
        slots[v] = dict(sorted(parts.items()))
    assert cover[root] == (1 << len(tips)) - 1
    return Graph(root, cover, slots)


def read(path, digest, mode):
    raw = path.read_bytes()
    assert sha256(raw).hexdigest() == digest
    data = gzip.decompress(raw) if raw.startswith(b"\x1f\x8b") else raw
    fields, unique = WIRE["fields"], WIRE["unique"]
    names = {}
    edges = defaultdict(lambda: defaultdict(list))
    stats = Counter()
    for tag, row in fields(data):
        if tag == 1:
            edge = unique((k, v) for k, v in fields(row, edge=True) if k != 5)
            edges[edge.get(2, 0)][edge.get(3, 0)].append(edge.get(4, 0))
            stats["edges"] += 1
            stats["parent_omitted"] += 2 not in edge
            stats["child_omitted"] += 4 not in edge
        elif tag == 2:
            name = unique(fields(row))
            key = name.get(1, 0)
            assert key not in names
            names[key] = name.get(2, b"")
    assert edges.keys() <= names.keys()
    children = {v: tuple(edges[v].values()) for v in names}
    tips = {v: label for v, label in names.items() if not children[v]}
    if mode == "node_id":
        assert not any(tips.values())
        tips = {v: v for v in tips}
    else:
        assert mode == "names" and all(tips.values())
    stats.update(nodes=len(names), tips=len(tips))
    return validate(children, tips), stats


def fold(g):
    """Optional exact signature quotient. Compare topology counts before/after."""
    classes, representatives, cover, slots = {}, {}, {}, {}
    for v, rows in g.slots.items():
        key = tuple((s, tuple(sorted({representatives[c] for c in ch}))) for s, ch in rows.items())
        rep = classes.setdefault((g.cover[v], key), v)
        representatives[v] = rep
        if rep == v:
            cover[v] = g.cover[v]
            slots[v] = dict(key)
    return Graph(representatives[g.root], cover, slots)


class Circuit:
    """The deterministic circuit gives each counted topology one derivation."""

    def __init__(self):
        self.inside = [1]
        self.ops = []
        self.mark = []

    def accumulate(self, a, b, multiply=False):
        if a is None:
            return b
        x, y = self.inside[a], self.inside[b]
        self.ops.append((a, b, multiply))
        self.inside.append(x * y if multiply else x + y)
        return len(self.ops)

    def evaluate(self, root):
        outside = [0] * len(self.inside)
        outside[root] = 1
        for k in range(len(self.ops), 0, -1):
            a, b, multiply = self.ops[k - 1]
            outside[a] += outside[k] * (self.inside[b] if multiply else 1)
            outside[b] += outside[k] * (self.inside[a] if multiply else 1)
        marked = Counter()
        for mask, k in self.mark:
            marked[mask] += outside[k] * self.inside[k]
        total = self.inside[root]
        assert all(0 < n <= total for n in marked.values())
        return total, marked


def routes(g):
    gate = {}
    circuit = Circuit()
    for v, rows in g.slots.items():
        parent = None
        for children in rows.values():
            slot = None
            for c in children:
                slot = circuit.accumulate(slot, gate[c])
            parent = circuit.accumulate(parent, slot, True)
        gate[v] = 0 if parent is None else parent
        if rows and g.cover[v] != g.cover[g.root]:
            circuit.mark.append((g.cover[v], parent))
    return circuit.evaluate(gate[g.root])


def topologies(g):
    groups = defaultdict(lambda: defaultdict(list))
    for v, parts in g.slots.items():
        groups[0 if v == g.root else g.cover[v]][tuple(parts)].append(v)
    # index[v] names all completed states whose topology can occur at v.
    index = defaultdict(list)
    circuit = Circuit()
    stats = Counter()
    for mask in sorted(groups.keys() - {0}, key=lambda x: (x.bit_count(), x)) + [0]:
        for parts, nodes in groups[mask].items():
            stats["max_partition_nodes"] = max(stats["max_partition_nodes"], len(nodes))
            current = {(1 << len(nodes)) - 1: None}
            for part in parts:
                # Project a child topology class to its exact set of possible parents.
                owners = defaultdict(int)
                for i, v in enumerate(nodes):
                    for child in g.slots[v][part]:
                        for child_gate in index[child]:
                            owners[child_gate] |= 1 << i
                by_support = {}
                for k, s in owners.items():
                    by_support[s] = circuit.accumulate(by_support.get(s), k)
                stats["products"] += len(current) * len(by_support)
                assert stats["products"] <= 5_000_000
                joint = {}
                for left, a in current.items():
                    for right, b in by_support.items():
                        feasible = left & right
                        if feasible:
                            k = circuit.accumulate(a, b, True)
                            joint[feasible] = circuit.accumulate(joint.get(feasible), k)
                current = joint
                stats["max_prefix"] = max(stats["max_prefix"], len(joint))
            for subset, k in current.items():
                if not parts:
                    k = 0  # one possible tree on this particular singleton
                assert k is not None
                if parts and mask and mask != g.cover[g.root]:
                    circuit.mark.append((mask, k))
                while subset:
                    bit = subset & -subset
                    index[nodes[bit.bit_length() - 1]].append(k)
                    subset ^= bit
                if mask:
                    stats["states"] += 1
    assert all(index[v] for v in g.slots)
    (root,) = index[g.root]
    stats["gates"] = len(circuit.ops)
    return circuit.evaluate(root), stats, index


def overlap_pairs(g, index):
    # A common state is necessary and sufficient for an intersection.
    # Gates for distinct nontrivial completed states are distinct.
    blocks = defaultdict(list)
    for v, rows in g.slots.items():
        if v != g.root and rows:
            blocks[tuple(rows)].append(v)
    partial = set()
    for nodes in blocks.values():
        for u, v in combinations(nodes, 2):
            a, b = set(index[u]), set(index[v])
            if a & b and a - b and b - a:
                partial.add(tuple(sorted((u, v))))
    siblings = set()
    for rows in g.slots.values():
        for children in rows.values():
            if len(children) > 1:
                for pair in combinations(sorted(children), 2):
                    if pair in partial:
                        siblings.add(pair)
    return {"partial_pairs": len(partial), "partial_coslot_pairs": len(siblings)}


def support_comparison(shapes, paths):
    total, top = shapes
    denominator, counts = paths
    assert top.keys() == counts.keys() and total <= denominator
    diff = [top[c] * denominator - counts[c] * total for c in top]
    return {
        "routes": denominator,
        "route_digits": len(str(denominator)),
        "support_different": sum(x != 0 for x in diff),
        "support_topology_higher": sum(x > 0 for x in diff),
        "support_topology_lower": sum(x < 0 for x in diff),
        "max_abs_difference": str(Fraction(max(map(abs, diff), default=0), total * denominator)),
    }


def audit(tag, base):
    from oracle import enumerate_at, explicit, inclusion_exclusion, physical_routes

    loc, pin, identity = CASES[tag]
    g, inputs = read(base / loc, pin, identity)
    folded = fold(g)
    shapes, stats, index = topologies(g)
    other, _, idx = topologies(folded)
    assert shapes == other == inclusion_exclusion(folded)
    physical = routes(g)
    reduced = routes(folded)
    assert physical == physical_routes(g) and reduced == physical_routes(folded)
    evidence = {}
    if tag == "full":
        assert explicit(g) == (shapes, physical)
        evidence["explicit_displays"] = physical[0]
    else:
        parent, u, v = (2794, 2795, 2847) if tag == "merged" else (9520, 6531, 9521)
        assert any({u, v} <= set(row) for row in g.slots[parent].values())
        left, right = set(enumerate_at(g, u)), set(enumerate_at(g, v))
        assert left & right and left - right and right - left
        evidence["witness"] = {
            "parent": parent,
            "targets": [u, v],
            "leaves": g.cover[u].bit_count(),
            "left": len(left),
            "right": len(right),
            "intersection": len(left & right),
            "union": len(left | right),
        }
    total, marked = shapes
    rows = "".join(
        f"{mask:x}\t{marked[mask]}\t{physical[1][mask]}\t{reduced[1][mask]}\n"
        for mask in sorted(marked)
    )
    return {
        "file": loc,
        "sha256": pin,
        "tips_by": identity,
        **inputs,
        "distinct_topologies": total,
        "proper_clades": len(marked),
        "raw": {**support_comparison(shapes, physical), **overlap_pairs(g, index), **stats},
        "signature_fold": {
            "nodes_excluding_ua": len(folded.slots) - 1,
            **support_comparison(shapes, reduced),
            **overlap_pairs(folded, idx),
        },
        "support_rows_sha256": sha256(rows.encode()).hexdigest(),
        **evidence,
    }, rows


def main():
    if len(sys.argv) != 3 or not __debug__:
        sys.exit("usage: python3 -B experiment.py LARCH_DATA NEW_OUTPUT")
    base, out = map(Path, sys.argv[1:])
    out.mkdir()
    results = {}
    for tag in CASES:
        results[tag], rows = audit(tag, base)
        (out / f"{tag}.tsv").write_text(rows)
        print(tag, results[tag]["distinct_topologies"], flush=True)
    (out / "counts.json").write_text(json.dumps(results, indent=2) + "\n")


if __name__ == "__main__":
    main()
