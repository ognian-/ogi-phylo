"""Known interval modules, changes of basis and observed-prefix checks."""

import argparse
import csv
import hashlib
import json
import random
import sys
import time
import unittest
from collections import Counter
from itertools import combinations, pairwise
from pathlib import Path

import flow_zigzag as z
import geo_panel
import numpy as np


def graph(n, edges=(), faces=()):
    return z.Complex(frozenset(range(n)), frozenset(edges), frozenset(faces))


def module(intervals, arrows, seed):
    """Mix known interval summands at every vertex using invertible shears."""
    indices = [
        [i for i, (l, r) in enumerate(intervals) if l <= t <= r]
        for t in range(len(arrows) + 1)
    ]
    arrows = [(i, i + 1) if d else (i + 1, i) for i, d in enumerate(arrows)]
    matrices = []
    for u, v in arrows:
        m = np.zeros((len(indices[v]), len(indices[u])), np.uint8)
        for k in set(indices[v]) & set(indices[u]):
            m[indices[v].index(k), indices[u].index(k)] = 1
        matrices.append(m)
    rng = random.Random(seed)
    for t, basis in enumerate(indices):
        if len(basis) < 2:
            continue
        for _ in range(3 * len(basis)):
            i, j = rng.sample(range(len(basis)), 2)
            for (u, v), m in zip(arrows, matrices, strict=True):
                if v == t:
                    m[i] ^= m[j]
                if u == t:
                    m[:, j] ^= m[:, i]
    maps = []
    for (u, v), m in zip(arrows, matrices, strict=True):
        cols = tuple(sum(int(x) << i for i, x in enumerate(col)) for col in m.T)
        maps.append((u, v, cols))
    return list(map(len, indices)), maps


def betti(k):
    """Count components by merging sets, then dense F2 elimination on faces."""
    parts = [{v} for v in k.vertices]
    edges = sorted(k.edges)
    for a, b in edges:
        left = next(q for q in parts if a in q)
        right = next(q for q in parts if b in q)
        if left is not right:
            parts.remove(right)
            left.update(right)
    rows = np.zeros((len(k.faces), len(edges)), np.uint8)
    for i, face in enumerate(k.faces):
        for e in combinations(face, 2):
            rows[i, edges.index(e)] = 1
    rank = 0
    for j in range(len(edges)):
        nz = np.flatnonzero(rows[rank:, j])
        if not len(nz):
            continue
        pivot = rank + int(nz[0])
        rows[[rank, pivot]] = rows[[pivot, rank]]
        rows[rank + 1 :] ^= rows[rank + 1 :, j : j + 1] * rows[rank]
        rank += 1
    return len(parts), len(edges) - len(k.vertices) + len(parts) - rank


def audit_bars(path):
    expanded = [path[0]]
    for a, b in pairwise(path):
        expanded.extend((a.intersection(b), b))
    bars = z.barcode(path)
    for t, k in enumerate(expanded):
        for observed, expected in zip(bars, betti(k), strict=True):
            z.check(
                sum(n for (i, j), n in observed.items() if i <= t <= j) == expected,
                "interval sum",
            )
    return bars


class Checks(unittest.TestCase):
    def test_synthetic_modules(self):
        for seed in range(40):
            rng = random.Random(seed)
            arrows = [rng.randrange(2) for _ in range(4)]
            intervals = [
                (a, b)
                for a in range(5)
                for b in range(a, 5)
                for _ in range(rng.randrange(3))
            ]
            dims, maps = module(intervals, arrows, seed)
            self.assertEqual(z.persistence(dims, maps), Counter(intervals))

    def test_face_death_rebirth(self):
        loop = graph(3, combinations(range(3), 2))
        disk = graph(3, loop.edges, [(0, 1, 2)])
        zero, one = audit_bars([loop, disk, loop])
        self.assertEqual(zero, {(0, 4): 1})
        self.assertEqual(one, {(0, 1): 1, (3, 4): 1})
        self.assertEqual(audit_bars([disk, loop, disk])[1], {(1, 3): 1})

    def test_change_cycle_representatives(self):
        square = graph(4, [(0, 1), (1, 2), (2, 3), (0, 3)])
        left = graph(4, square.edges | {(0, 2)}, [(0, 1, 2)])
        right = graph(4, square.edges | {(1, 3)}, [(1, 2, 3)])
        self.assertEqual(audit_bars([left, right, left])[1], {(0, 4): 1})
        removed = left.restrict({0, 1, 3})
        self.assertFalse(removed.faces)
        self.assertEqual(betti(removed), (1, 0))

    def test_same_snapshots_different_path(self):
        a = graph(6, combinations(range(3), 2))
        b = graph(6, combinations(range(3, 6), 2))
        self.assertEqual(betti(a), betti(b))
        self.assertEqual(audit_bars([a, a, a])[1], {(0, 4): 1})
        self.assertEqual(audit_bars([a, b, a])[1], {(0, 0): 1, (2, 2): 1, (4, 4): 1})

    def test_component_changes(self):
        split = graph(2)
        merged = graph(2, [(0, 1)])
        self.assertEqual(
            audit_bars([split, merged, split])[0], {(0, 1): 1, (0, 4): 1, (3, 4): 1}
        )
        self.assertEqual(audit_bars([graph(0), graph(0), graph(0)]), [{}, {}])
        gap = graph(1)
        self.assertEqual(audit_bars([gap, graph(0), gap])[0], {(0, 0): 1, (4, 4): 1})

    def test_nonclosed_rejected(self):
        with self.assertRaises((AssertionError, ValueError, RuntimeError)):
            z.homology(graph(3, [(0, 1), (1, 2)], [(0, 1, 2)]))


def audit(panel, out, all_prior=False, frozen=None):
    out.mkdir(exist_ok=True, parents=True)
    records = [r for r in geo_panel.panel(panel) if all_prior or r["role"] == "train"]
    z.check(len(records) == (260 if all_prior else 200), "development cohort")
    if frozen:
        with np.load(frozen / "zigzag.npz") as pin:
            reference = {k: pin[k][: len(records)] for k in z.NAMES}
        with (frozen / "zigzag-time.tsv").open() as f:
            names = [a["uid"] for a in csv.DictReader(f, delimiter="\t")]
        z.check([r["uid"] for r in records] == names[: len(records)], "prefix order")
    metrics = []
    totals = Counter()
    for index, rec in enumerate(records):
        row, x, prefix, offers = geo_panel.decode(rec)
        start = time.process_time()
        blocks = z.features(row, x, prefix, offers)
        elapsed = time.process_time() - start
        check_row = {
            "stages": row["stages"],
            "candidates": [
                {"id": a["id"], "installed": a["installed"]}
                for a in reversed(row["candidates"])
            ],
        }
        sanitized = z.features(check_row, x, None, None)
        for k, v in blocks.items():
            z.check(
                v.shape == (11, len(z.NAMES[k])) and np.isfinite(v).all(), "dimensions"
            )
            np.testing.assert_array_equal(v, sanitized[k])
            if frozen:
                np.testing.assert_array_equal(v, reference[k][index])
            for i in range(0, 9, 3):
                np.testing.assert_array_equal(v[i : i + 3], np.tile(v[i], (3, 1)))
        panels, ids = z.snapshots(row, x)
        graph_path = tuple(s.graph for s in panels)
        bars = audit_bars(graph_path)
        audit_bars(tuple(s.all_pairs for s in panels))
        digest = hashlib.sha256()
        for v in blocks.values():
            digest.update(v.astype("<i8").tobytes())
        for action in ("anchor", "cross", "0-graft", "1-graft", "2-graft"):
            i = z.forecast.IDS.index(action)
            item = next(a for a in row["candidates"] if a["id"] == action)
            marks = frozenset(ids[k] for k in item["installed"])
            subpath = tuple(k.components(marks) for k in graph_path)
            drop = tuple(k.restrict(k.vertices - marks) for k in graph_path)
            for k, change in (("age", subpath), ("deletion", drop)):
                local = audit_bars(change)
                for d in (0, 1):
                    final = betti(change[-1])[d]
                    expect = final if k == "age" else betti(graph_path[-1])[d] - final
                    z.check(
                        blocks[k][i, d * 5 : d * 5 + 5].sum() == expect,
                        "terminal Betti change",
                    )
                    for birth in range(5):
                        count = local[d].get((birth, 4), 0)
                        expected = (
                            count if k == "age" else bars[d].get((birth, 4), 0) - count
                        )
                        z.check(
                            blocks[k][i, 5 * d + birth] == expected, "action intervals"
                        )
        for t, p in enumerate(panels):
            g = p.graph
            cliques = sum(
                set(combinations(triple, 2)) <= g.edges for triple in p.triples
            )
            totals.update(
                cliques=cliques,
                vertices=len(g.vertices),
                paid=len(p.measured),
                coherent=len(p.signed),
                retained=len(g.edges),
                triple_probes=len(p.triples),
                qualified=len(p.all_pairs.faces),
                retained_faces=len(g.faces),
            )
            if t == 2:
                totals.update(
                    current_loops=betti(g)[1],
                    current_components=betti(g)[0],
                    old_loops=bars[1].get((0, 4), 0),
                )
        metrics.append(
            {
                "uid": rec["uid"],
                "cpu_s": elapsed,
                "age_varies": int(np.ptp(blocks["age"], axis=0).any()),
                "deletion_varies": int(np.ptp(blocks["deletion"], axis=0).any()),
                "loop_age": int(blocks["age"][:, 5:].any()),
                "loop_drop": int(blocks["deletion"][:, 5:].any()),
                "bars_0": str(sorted(bars[0].items())),
                "bars_1": str(sorted(bars[1].items())),
                "sha256": digest.hexdigest(),
            }
        )
    with (out / "prefix.tsv").open("w") as f:
        writer = csv.DictWriter(f, fieldnames=metrics[0], delimiter="\t")
        writer.writeheader()
        writer.writerows(metrics)
    result = {
        "cases": len(metrics),
        "counts": dict(totals),
        "exact_panel_rows": len(metrics) * 11 if frozen else None,
        "code": hashlib.sha256(Path(z.__file__).read_bytes()).hexdigest(),
        "founder_sums": {
            k: sum(r[k] for r in metrics)
            for k in ("cpu_s", "age_varies", "deletion_varies", "loop_age", "loop_drop")
        },
    }
    text = json.dumps(result, indent=2)
    print(text)
    (out / "summary.json").write_text(text + "\n")


if __name__ == "__main__":
    if "--panel" in sys.argv:
        parser = argparse.ArgumentParser()
        parser.add_argument("--panel", type=Path, required=True)
        parser.add_argument("--out", type=Path, required=True)
        parser.add_argument("--all-prior", action="store_true")
        parser.add_argument("--frozen", type=Path)
        args = parser.parse_args()
        audit(args.panel, args.out, args.all_prior, args.frozen)
    else:
        unittest.main()
