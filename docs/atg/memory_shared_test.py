"""Small executable controls for response forecasting and fixed-topology pricing."""

import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np

from memory_shared import MODES, history_features, scores
from memory_shared_blocks import Cover, Oracle, upper
from memory_shared_diagram import Diagram, panel, price
from memory_shared_grade import rank
from reach_policy_sites import sankoff
from reach_policy_test import example


class SharedResponses(unittest.TestCase):
    def setUp(self):
        rng = np.random.default_rng(42)
        self.x = rng.normal(size=(51, 28))
        self.held = rng.normal(size=(5, 28))
        self.y = rng.normal(size=(51, 4))
        self.g = np.arange(51) // 3

    def test_batch_and_mask(self):
        x, h, y = self.x, self.held, self.y
        for mode in MODES:
            baseline = scores(x, y, h, mode, groups=self.g)
            np.testing.assert_allclose(
                baseline[0], scores(x, y, h[:1], mode, groups=self.g)[0]
            )
            mask = np.array([True, False, True, False, False])
            result = scores(x, y, h, mode, groups=self.g, feasible=mask)
            np.testing.assert_allclose(baseline[mask], result[mask])
            self.assertTrue(np.all(result[~mask] == -np.inf))

    def test_direct_group_weights(self):
        x = np.ones((4, 2))
        pred = scores(x, [2, 3, 4, 7], x, "direct", groups=[1, 1, 1, 2])
        np.testing.assert_allclose(pred, 5)
        pred = scores(x, [2, 3, 4, 7], x, "direct", weights=[0, 0, 1, 1])
        np.testing.assert_allclose(pred, 5.5)

    def test_signed_history(self):
        s = np.array([[-2, 1, 0, 1, np.nan, 2]])
        z = history_features(s, np.isfinite(s))
        np.testing.assert_allclose(
            z[0, [0, 3, 4, 7, 8, 9, 10]],
            [5 / 6, 3 / 5, 1 / 5, 2 / 3, 1 / 3, 1 / 3, 1 / 3],
        )
        t = np.nan_to_num(s)
        a = scores(t, t, t, "direct", history=(t, t))
        np.testing.assert_allclose(a, t)

    def test_interaction(self):
        x = np.array([[-1, -1], [-1, 1], [1, -1], [1, 1]] * 30)
        y = x[:, 0] * x[:, 1]
        for mode in ("direct", "normalized"):
            np.testing.assert_allclose(scores(x, y, x, mode), 0, atol=1e-10)
        for mode in ("spectral", "residual"):
            self.assertLess(
                np.linalg.norm(scores(x, y, x, mode) - y), 0.1 * np.linalg.norm(y)
            )
        shuffled = scores(x, y, x, "shuffle", seed=828)
        self.assertGreater(np.linalg.norm(shuffled - y), 0.6 * np.linalg.norm(y))

    def test_shapes(self):
        with self.assertRaises(ValueError):
            scores(self.x, self.y, self.held, groups=self.g[:-1])
        with self.assertRaises(ValueError):
            scores(self.x, self.y, self.held, weights=-self.g)
        with self.assertRaises(ValueError):
            scores(self.x, self.y, self.held, feasible=[True])
        with self.assertRaises(ValueError):
            scores(self.x, self.y, self.held, mode="bad")

    def test_rank(self):
        for k in (2, 3):
            rows = panel(19, k)
            np.testing.assert_array_equal(rank(19, rows.T), np.arange(len(rows)))


class BlockTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.folder = Path(temp.name)
        for name in ("blocks", "diagram"):
            src = Path(__file__).with_name(f"memory_shared_{name}.cpp")
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-O2",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-shared",
                    "-fPIC",
                    str(src),
                    "-o",
                    str(cls.folder / f"{name}.so"),
                ],
                check=True,
            )
        cls.ref = np.ones(4, dtype=np.uint8)
        cls.leaves = {
            bytes([65 + i]): np.array(
                [
                    2 if i in (0, 1) else 1,
                    2 if i in (4, 5) else 1,
                    4 if i in (1, 2) else 1,
                    8 if i in (3, 4) else 1,
                ],
                dtype=np.uint8,
            )
            for i in range(6)
        }

    def model(self, g):
        g.reference = b"AAAA"
        return Oracle(self.folder / "blocks.so", g, self.ref, self.leaves, np.arange(4))

    def test_flat_singletons(self):
        for mode in ("paired", "duplicate", "full"):
            graph = example(mode)
            o = self.model(graph)
            lo = sankoff(graph, self.ref, self.leaves)
            hi = upper(graph, self.ref, self.leaves)
            np.testing.assert_array_equal(lo, [1] * 4)
            np.testing.assert_array_equal(hi, [2] * 4)
            expected = 2 if mode == "full" else 3
            self.assertEqual(o.solve((0, 1))[0], expected)
            self.assertEqual(o.solve((1, 0))[0], expected)
            c = Cover(o, lo)
            c.singles()
            pair = c.pairs()
            self.assertEqual(pair[0, 1], expected - 2)
            np.testing.assert_array_equal(c.triples(pair), [1, 1, 1, 1])

    def test_product_and_polytomies(self):
        star = SimpleNamespace(
            names={**{i: bytes([65 + i]) for i in range(6)}, 6: b"", 7: b""},
            edges=[(6, i, i, []) for i in range(6)] + [(7, 0, 6, [])],
        )
        for graph in (example("paired"), example("full"), star):
            o = self.model(graph)
            d = Diagram(o)
            data = d.export(d.compile())
            for k in (1, 2, 3, 4):
                rows = panel(4, k)
                blocks = [o.solve(r)[0] for r in rows]
                np.testing.assert_array_equal(
                    price(self.folder / "diagram.so", data, rows), blocks
                )


if __name__ == "__main__":
    unittest.main()
