"""Small exact checks for advisory d10 projection pricing."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np
from bundles_connect import metric
from bundles_connect_fit import attach
from scipy.sparse import csr_matrix


def minimum(points, width):
    """Minimum missing vertices of a connected binary Hamming graph."""
    rest = sorted(set(range(1 << width)) - set(points))
    for k in range(len(rest) + 1):
        for chosen in itertools.combinations(rest, k):
            unseen = set(points) | set(chosen)
            pending = [unseen.pop()]
            while pending:
                node = pending.pop()
                near = {v for v in unseen if (v ^ node).bit_count() == 1}
                pending.extend(near)
                unseen -= near
            if not unseen:
                return k
    raise AssertionError("disconnected full cube")


class Connector(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.library = Path(cls.tmp.name) / "metric.so"
        subprocess.run(
            [
                "g++",
                "-std=c++20",
                "-shared",
                "-fPIC",
                Path(__file__).with_name("bundles_connect_metric.cpp"),
                "-o",
                cls.library,
            ],
            check=True,
        )

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def row(self, points, width):
        raw = np.array(
            [[(v >> j) & 1 for v in points] for j in range(width)], dtype=np.uint8
        )
        return metric(self.library, raw, [tuple(range(width))])[0].tolist()

    def test_binary_cube(self):
        rng = np.random.default_rng(411)
        seen = set()
        for k in range(120):
            words = rng.choice(16, 6 + k % 3, replace=False).tolist()
            n, m, c, r, flag = self.row(words, 4)
            self.assertEqual(n, len(words))
            self.assertLessEqual(max(c + flag, r), minimum(words, 4))
            seen.add(m)
        self.assertTrue({1, 2, 3, 4}.issubset(seen))

    def test_split_contact(self):
        packed = [68, 81, 256, 261, 272, 273, 325]
        words = [sum(((v >> (2 * j)) & 1) << j for j in range(5)) for v in packed]
        n, m, c, r, flag = self.row(words, 5)
        self.assertEqual((n, m, c), (7, 4, 2))
        self.assertEqual(max(c + flag, r), 3)
        self.assertEqual(minimum(words, 5), 3)

    def test_metric_gap(self):
        # Three separate two-vertex components. The metric charges for
        # empty space that a minimum component cover alone can ignore.
        words = [0, 1, 30, 31, 96, 97]
        n, m, c, r, _ = self.row(words, 7)
        self.assertEqual((n, m), (6, 3))
        self.assertGreater(r, c)

    def test_reject_duplicate(self):
        raw = np.array([[0, 1], [0, 1]], dtype=np.uint8)
        with self.assertRaises(ValueError):
            metric(self.library, raw, [(0, 0)])

    def test_attach_preserves_primitive_ordinals(self):
        fake = SimpleNamespace(
            A=csr_matrix(
                [[1, 1, 0, -1], [0, 1, 1, 0], [1, 0, 1, 0], [0, 1, 0, 0]],
                dtype=np.int64,
            ),
            B=np.ones(4, dtype=np.int64),
            cuts=[[0, 1, 2]],
        )
        self.assertEqual(attach(fake), 4)
        self.assertEqual(fake.A[-1:].toarray().tolist(), [[1, 1, 1, 0]])
        self.assertEqual(fake.B.tolist(), [1, 1, 1, 1, 2])
