"""Small exact differential checks for the mutation menu and cut screen."""

import itertools
import tempfile
import unittest
from pathlib import Path
from subprocess import run

import numpy as np
from horizons_signal_backbone import hierarchy, soft
from horizons_signal_closure import kernel, price
from horizons_signal_covers import compatible, menu, satisfy


def trees(mask):
    if mask.bit_count() == 1:
        yield ()
        return
    a = (mask - 1) & mask
    while a:
        if a & (mask & -mask):
            for x in trees(a):
                for y in trees(mask ^ a):
                    yield (mask, *x, *y)
        a = (a - 1) & mask


class Structural(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.folder = Path(cls.temp.name)
        here = Path(__file__).parent
        for source, binary, opts in [
            ("horizons_signal.cpp", "split", []),
            ("horizons_signal_soft.cpp", "soft.so", ["-fPIC", "-shared"]),
            ("horizons_signal_radius.cpp", "radius", []),
        ]:
            run(
                [
                    "c++",
                    "-std=c++20",
                    "-O1",
                    *opts,
                    here / source,
                    "-o",
                    cls.folder / binary,
                ],
                check=True,
            )
        cls.lib = kernel(cls.folder / "soft.so")

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_soft(self):
        raw = np.array(list(itertools.product(range(3), repeat=5)), dtype=int)
        for required in [[], [6], [14], [6, 14]]:
            t = hierarchy(required, 5)
            v = price(self.lib, t, raw)
            self.assertTrue(np.array_equal(soft(t, raw)[0], v))
            expected = np.min(
                [
                    price(self.lib, hierarchy(m, 5), raw)
                    for m in trees(30)
                    if set(required) <= set(m)
                ],
                axis=0,
            )
            self.assertTrue(np.array_equal(v, expected))
        pins = lambda x: [0] * len(raw)
        self.assertTrue((price(self.lib, t, raw, pins) >= v).all())

    def test_cover(self):
        for letters in itertools.product(range(3), repeat=4):
            observed = {
                int(price(self.lib, hierarchy(t, 4), [letters])[0]) for t in trees(14)
            }
            for q in range(1, 4):
                opts, _ = menu([q, *range(4), *letters, *letters], range(2, 15, 2))
                if q <= min(observed):
                    self.assertEqual(bool(opts), q == min(observed))
                for f in opts:
                    self.assertTrue(compatible(f, f))
                    self.assertLessEqual(
                        price(self.lib, hierarchy(f, 4), [letters])[0], q
                    )
        self.assertIsNone(satisfy({1: [(6,)], 2: [(10,)]})[0])
        self.assertIsNotNone(satisfy({1: [(6,)], 2: [(10,), (14,)]})[0])

    def test_split(self):
        def row(cost, ids, colors):
            return " ".join(map(str, [cost, *ids, *colors, *colors]))

        a = [i % 4 for i in range(298)]
        b = [(i // 2) % 2 for i in range(298)]
        rows = [row(3, a, a), row(1, [2 * v for v in b], b)]
        out = run(
            [self.folder / "split"],
            input="\n".join(rows) + "\n",
            text=True,
            capture_output=True,
            check=True,
        )
        splits = list(map(int, out.stdout.splitlines()[0].split()[2:]))
        self.assertEqual(splits, [2, 4, 8, 12, 14])

    def test_radius(self):
        payload = "5 2 3\n0 0\n0 0\n1 0\n0 1\n1 1\n1 2\n3 4\n5 6\n7 0\n1 0\n0 1\n1 1\n"
        out = run(
            [self.folder / "radius"],
            input=payload,
            text=True,
            capture_output=True,
            check=True,
        )
        self.assertEqual(
            [int(r.split()[2]) for r in out.stdout.splitlines()], [1, 1, 2]
        )


if __name__ == "__main__":
    unittest.main()
