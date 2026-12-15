"""Small exact checks and a prefix-only numerical audit of the E2 filters."""

import argparse
import copy
import csv
import hashlib
import json
import sys
import time
import unittest
from itertools import combinations
from pathlib import Path

import geo_sheaf as g
import numpy as np
import realize_geometry as charts
from numpy.testing import assert_allclose
from scipy.linalg import expm


def tiny():
    """Three stages of optional prices with a cross-root bypass and two gaps."""
    x = {"groups": [tuple("abc"), tuple("def"), tuple("ghi")]}
    keys = {v: k for k, v in g.ft.names(x).items()}
    a, b, c, d = [keys[(r, s, 1)] for r, s in ((0, 0), (0, 1), (0, 2), (1, 0))]
    stages = []
    for t in range(3):
        names = [a, b, c] if t == 0 else [a, b, c, d]
        singles = {a: 1 + t, b: 2, c: 3, d: 4}
        prices = [100 - singles[k] for k in names]
        pairs = []
        for i, j in combinations(range(len(names)), 2):
            left, right = names[i], names[j]
            if t == 1 and (left, right) == (b, c):
                continue
            gain = (
                max(singles[left], singles[right])
                if right == d
                else singles[left] + singles[right] + int(left == a and right == b)
            )
            pairs.append([i, j, 100 - gain])
        roots = [
            {
                "root": root,
                "B": 100 + r,
                "single": [
                    v if k.startswith(root) else None
                    for k, v in zip(names, prices, strict=True)
                ],
            }
            for r, root in enumerate(g.ft.ROOTS)
        ]
        stages.append(
            {
                "contacts": names,
                "B": 100,
                "single": prices,
                "pairs": pairs,
                "roots": roots,
                "input": list(range(t + 2)),
            }
        )

    def donor(label, r=0, bits=0):
        return charts.Literal(r, bits, bytes([label]), (), 0)

    prefix = [donor(3), donor(4, 1), donor(1), donor(2, 1)]
    offers = {
        "hold": [],
        "anchor": [donor(5, bits=1)],
        "cross": [donor(5, bits=1), donor(6, 1, 1)],
    }
    marks = {"hold": [], "anchor": [a], "cross": [a, d]}
    for i, partner in enumerate([b, c, b]):
        bit = 2 if partner == b else 4
        for pack in ("packed", "split", "graft"):
            key = f"{i}-{pack}"
            marks[key] = [a, partner]
            offers[key] = (
                [donor(5, bits=1), donor(6, bits=bit)]
                if pack == "split"
                else [donor(3 if pack == "graft" else 5, bits=1 | bit)]
            )
    candidates = [{"id": key, "installed": v} for key, v in marks.items()]
    return {"stages": stages, "candidates": candidates}, x, prefix, offers


def by_hand(path):
    """Energy without B, and nullity by contiguous runs of paid identities."""
    total = 0.0
    starts = 0
    signal = path.signal
    for (t, a), q in path.ports.items():
        prev = path.ports.get((t - 1, a), {})
        if prev:
            total += (signal[q[None]] - signal[prev[None]]) ** 2
        else:
            starts += 1
        for b in q:
            if b is None:
                continue
            if a < b:
                starts += b not in prev
                total += (signal[q[b]] - signal[path.ports[t, b][a]]) ** 2
            if b in prev:
                total += (
                    0.5
                    * (
                        signal[q[None]]
                        + signal[q[b]]
                        - signal[prev[None]]
                        - signal[prev[b]]
                    )
                    ** 2
                )
    return total, starts


def reordered(row):
    altered = copy.deepcopy(row)
    for p in altered["stages"]:
        n = len(p["contacts"])
        for d in [p, *p["roots"]]:
            d["single"].reverse()
        p["contacts"].reverse()
        p["pairs"] = [[n - 1 - j, n - 1 - i, v] for i, j, v in reversed(p["pairs"])]
    altered["candidates"].reverse()
    return altered


class TestGeometry(unittest.TestCase):
    def setUp(self):
        self.example = tiny()
        self.out, self.path, self.op = g.evaluate(*self.example)

    def test_energy_and_nullity(self):
        expected, starts = by_hand(self.path)
        self.assertAlmostEqual(
            expected, float(self.path.signal @ self.op.lap @ self.path.signal)
        )
        self.assertEqual(len(self.path.signal) - self.op.rank, starts)
        self.assertGreater(expected, 0)
        # A paid pair which disappears for one step cannot jump the gap.
        _, b, c = self.example[0]["stages"][0]["contacts"]
        self.assertNotIn(c, self.path.ports[1, b])
        self.assertFalse(
            any(
                self.path.ports[0, b][c] in edge and self.path.ports[2, b][c] in edge
                for edge in self.path.edges
            )
        )
        # Noncommuting restrictions couple partners through a singleton.
        a = self.example[0]["stages"][0]["contacts"][0]
        u = self.path.ports[2, a]
        self.assertNotEqual(self.op.lap[u[None], u[b]], 0)
        self.assertAlmostEqual(self.op.lap[u[b], u[c]], 0)

    def test_heat_and_resolvent(self):
        op = self.op
        scale = op.lap / op.scale
        eye = np.eye(len(scale))
        assert_allclose(op.heat, expm(-scale), atol=2e-13)
        assert_allclose(op.resolvent, np.linalg.solve(eye + scale, eye), atol=2e-13)
        assert_allclose(op.heat @ np.ones(len(scale)), 1, atol=1e-13)
        for key in g.BLOCKS:
            out = self.out[key]
            self.assertEqual(out.shape, (11, len(g.NAMES[key])))
            self.assertTrue((out[:, 0] <= 1 + 1e-12).all())
            self.assertTrue((out[:, 0] >= out[:, 1] - 1e-12).all())
            self.assertTrue((out[:, -1] >= 0).all())

    def test_rotation_and_empty(self):
        lam = np.array([0.0, 0.0, 1.0, 1.0, 2.0, 2.0])
        q = np.kron(np.eye(3), np.array([[0.6, 0.8], [-0.8, 0.6]]))
        a = g.filter_matrix(lam, q)
        b = g.filter_matrix(lam, np.eye(6))
        assert_allclose(a[:2], b[:2], atol=1e-14)
        empty = g.operator(3, ())
        self.assertEqual(empty.rank, 0)
        assert_allclose(empty.heat, np.eye(3))
        assert_allclose(empty.resolvent, np.eye(3))

    def test_matched_controls(self):
        p = self.path
        shuffled = g.operator(len(p.owner), p.shuffled)
        self.assertGreater(np.linalg.norm(self.op.lap - shuffled.lap), 0.1)
        for vertex in range(len(p.vertices)):
            idx = p.owner == vertex
            assert_allclose(
                self.op.lap[np.ix_(idx, idx)], shuffled.lap[np.ix_(idx, idx)]
            )
        self.assertTrue(any(len(e) == 4 for e in p.edges))
        self.assertEqual(len(p.edges), len(p.scalar))
        self.assertGreater(np.linalg.norm(self.out["heat"] - self.out["shuffle"]), 0.01)

    def test_permutation_and_prefix(self):
        row, x, prefix, offers = self.example
        altered = reordered(row)
        altered["future"] = {"winner": 42}
        for item in altered["candidates"]:
            item.update(physical={"after": -1}, features={"literal": np.inf})
        compare = g.features(altered, x, prefix, offers)
        for name, value in self.out.items():
            assert_allclose(value, compare[name], atol=1e-13)
        self.assertFalse(np.allclose(self.out["heat"][0], self.out["heat"][2]))
        self.assertFalse(np.allclose(self.out["heat"][0], self.out["heat"][1]))

    def test_lag_and_missingness(self):
        row, x, prefix, offers = self.example
        changed = copy.deepcopy(row)
        changed["stages"][0]["pairs"][0][2] -= 3
        compare = g.features(changed, x, prefix, offers)
        self.assertGreater(np.linalg.norm(self.out["heat"] - compare["heat"]), 1e-6)
        for key in ("current", "return", "spread", "far_mass"):
            i = g.READOUT.index(key)
            assert_allclose(self.out["heat"][:, i], compare["heat"][:, i])
        # The opposite-root contact is absent in the oldest panel.
        self.assertEqual(
            self.out["raw"][-1, g.NAMES["raw"].index("lag2_coverage")], 0.5
        )


def audit(archives, out, panel=None):
    out.mkdir(exist_ok=True, parents=True)
    records = []
    blocks = []
    g.operator.cache_clear()
    for name, seed, files in (
        ("atg-realize.tKbsBRi2", 7719301, ["train.jsonl", "test.jsonl"]),
        ("atg-survive.CYM2Q0qV", 7719302, ["test.jsonl"]),
    ):
        folder = archives / name / "physical"
        for filename in files:

            def decode(path, x, folder=folder):
                return charts.literal((folder / path).read_bytes(), x)

            with (folder / filename).open() as source:
                for line in source:
                    row = json.loads(line)
                    x = g.ft.data(f"literal-{seed}/{row['case']}")
                    prefix = [decode(p, x) for p in row["prefix"]]
                    offers = {
                        action["id"]: [decode(p, x) for p in action["paths"]]
                        for action in row["candidates"]
                    }
                    start = time.process_time()
                    features, path, op = g.evaluate(row, x, prefix, offers)
                    cpu = time.process_time() - start
                    energy, nullity = by_hand(path)
                    g.check(op.rank + nullity == len(path.owner), "structural rank")
                    assert_allclose(
                        (path.signal @ op.lap) @ path.signal, energy, atol=1e-9
                    )
                    shuffled = g.operator(len(path.owner), path.shuffled)
                    assert_allclose(np.diag(op.lap), np.diag(shuffled.lap))
                    against = g.features(reordered(row), x, prefix, offers)
                    for k, v in features.items():
                        assert_allclose(v, against[k], atol=1e-12, rtol=0)
                    fingerprint = hashlib.sha256()
                    for k in g.NAMES:
                        fingerprint.update(
                            np.rint(features[k] * 1e8).astype("<i8").tobytes()
                        )
                    records.append(
                        {
                            "archive": name,
                            "case": row["case"],
                            "vertices": len(path.vertices),
                            "coordinates": len(path.owner),
                            "equations": len(path.edges),
                            "rank": op.rank,
                            "nullity": nullity,
                            "single_links": sum(
                                (t - 1, a) in path.ports for t, a in path.vertices
                            ),
                            "pair_links": sum(len(e) == 4 for e in path.edges),
                            "shuffled_rank": shuffled.rank,
                            "shuffled_scale": shuffled.scale,
                            "scalar_rank": g.operator(
                                len(path.vertices), path.scalar
                            ).rank,
                            "scalar_scale": g.operator(
                                len(path.vertices), path.scalar
                            ).scale,
                            "fingerprint": fingerprint.hexdigest(),
                            "scale": op.scale,
                            "energy": energy,
                            "shifted": sum(
                                x != y
                                for x, y in zip(path.edges, path.shuffled, strict=True)
                            ),
                            "cpu_s": cpu,
                        }
                    )
                    blocks.append(features)
    stats = {}
    for k in g.NAMES:
        a = np.array([b[k] for b in blocks])
        stats[k] = {
            "shape": a.shape,
            "min": float(a.min()),
            "max": float(a.max()),
            "within_menu_nonconstant": int((np.ptp(a, axis=1).max(0) > 1e-10).sum()),
        }
    if panel is not None:
        # The independent panel writer rounds to eight decimal places.
        with np.load(panel / "sheaf.npz") as frozen:
            for k in g.NAMES:
                a = np.array([b[k] for b in blocks])
                np.testing.assert_array_equal(np.round(a, 8), frozen[k][: len(records)])
    table = out / "prefix.tsv"
    with table.open("w") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(records[0]), delimiter="\t")
        writer.writeheader()
        writer.writerows(records)
    result = {
        "cases": len(records),
        "exact_panel_rows_after_rounding": len(records) * g.forecast.H
        if panel is not None
        else None,
        "prefix_sha256": hashlib.sha256(table.read_bytes()).hexdigest(),
        "feature_sha256": hashlib.sha256(
            "".join(row["fingerprint"] for row in records).encode()
        ).hexdigest(),
        "solver_sha256": hashlib.sha256(Path(g.__file__).read_bytes()).hexdigest(),
        "cpu_s": sum(r["cpu_s"] for r in records),
        "energy_nonzero": sum(int(r["energy"] > 0) for r in records),
        "affected_rows": {
            k: int(
                sum(
                    np.count_nonzero(np.max(abs(b[k] - b[c]), axis=1) > 1e-10)
                    for b in blocks
                )
            )
            for k, c in [("heat", "shuffle"), ("resolvent", "shuffle_resolvent")]
        },
        "max_abs_heat_shuffle": max(
            float(np.max(abs(b["heat"] - b["shuffle"]))) for b in blocks
        ),
        "cache": g.operator.cache_info()._asdict(),
        "blocks": stats,
    }
    (out / "summary.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    if "--audit" in sys.argv:
        parser = argparse.ArgumentParser()
        parser.add_argument("--audit", type=Path, required=True, metavar="ARCHIVES")
        parser.add_argument("--out", type=Path, required=True)
        parser.add_argument("--panel", type=Path)
        args = parser.parse_args()
        audit(args.audit, args.out, args.panel)
    else:
        unittest.main()
