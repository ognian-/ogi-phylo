"""Physical grammar, common-index scoring and clock checks."""

import unittest
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
from memory_temporal import pool, target
from memory_temporal_grade import score_groups
from memory_temporal_physical import Chart, rights
from memory_temporal_profiles import Blocks
from memory_temporal_trace import exact, splits


def tiny(arms):
    x = {"reference": "AAA", "leaves": {"a": "ACA", "b": "CAA", "c": "CCA"}}
    ids = {5: b"a", 6: b"b", 7: b"c"}
    changes = {
        k: [(i + 1, 2) for i, a in enumerate(x["leaves"][v.decode()]) if a == "C"]
        for k, v in ids.items()
    }
    templates = (
        ((0, 0, 1), (1, 0, 5), (1, 1, 2), (2, 0, 6), (2, 1, 7)),
        ((0, 0, 3), (3, 0, 6), (3, 1, 4), (4, 0, 5), (4, 1, 7)),
    )
    edges = [(u, k, v, changes.get(v, [])) for i in arms for u, k, v in templates[i]]
    names = {n: ids.get(n, b"") for u, _, v, _ in edges for n in (u, v)}
    return x, SimpleNamespace(names=names, edges=edges, reference=b"AAA")


class TemporalTests(unittest.TestCase):
    def test_conflicting_columns(self):
        x, g = tiny([0, 1])
        with patch("memory_temporal_profiles.native", return_value=g):
            h = Blocks(x, None)
        self.assertEqual(tuple(a.tolist() for a in h.profile(h.base)), ([3], [2]))
        self.assertEqual(tuple(a.tolist() for a in exact(g, h)), ([3], [2]))
        a, b = (rights(tiny([i])[1], h.tips) for i in (0, 1))
        base = Chart(h, a)
        added = Chart(h, b, base)
        duplicate = Chart(h, a, added)
        self.assertEqual(
            (base.derivations, added.derivations, duplicate.derivations), (1, 2, 2)
        )
        self.assertEqual(duplicate.evals, 0)
        self.assertLess(added.evals, len(added.slots))
        np.testing.assert_array_equal(added.values, Chart(h, a | b).values)
        self.assertEqual((int(added.joint[0]), int(added.single[0])), (3, 2))

    def test_unique_named_splits(self):
        names = {"a": 1, "b": 2, "c": 4}
        self.assertEqual(splits((("a", "c"), "b"), names), {5, 7})
        self.assertEqual(splits(("b", ("c", "a")), names), {5, 7})

    def test_pool_keeps_named_work(self):
        x = {"case": "x", "symmetry": "q", "price": "7"}
        y = {**x, "price": "8"}
        a = np.array(
            [
                [1.0, 2.0, 3.0, 4.0, 5.0],
                [2.0, 3.0, 4.0, 5.0, 8.0],
                [1.0, 1.0, 1.0, 1.0, 1.0],
            ]
        )
        b = pool([x, x, y], a)
        np.testing.assert_array_equal(b[0, :4], b[1, :4])
        np.testing.assert_array_equal(a[:, -1], b[:, -1])
        np.testing.assert_array_equal(a[-1], b[-1])

    def test_incremental_forecasting(self):
        fields = ["arrival", "search1", "search2", "search3", "search4", "work"]
        self.assertEqual(
            target(dict(zip(fields, [11, 9, 9, 6, 5, 111], strict=True))),
            [2, 0, 3, 1, 111],
        )

    def test_group_errors(self):
        a, b, c, d = ({"score": v} for v in (1, 2, 3, 4))
        result = score_groups([[(a, b), (c, d)], [(b, d)]], "score")
        self.assertAlmostEqual(result["rmse"], np.sqrt(2.5))
        self.assertEqual(
            (result["within"], result["varying"], result["concordance"]), (0, 1, 1)
        )


if __name__ == "__main__":
    unittest.main()
