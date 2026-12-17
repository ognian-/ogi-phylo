"""Small independent checks for coherent two-level charges."""

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from futures_growth import audit, collect, prices
from futures_growth_edit import census
from futures_growth_select import margins


def fixture():
    raw = np.zeros((667, 298), np.uint8)
    for i in range(4):
        raw[i] = (np.resize([0, 1, 2, 5, 10, 12], 298) >> i) & 1
    x = np.zeros((1, 667))
    x[0, 1] = 2
    return raw, x


class Controls(unittest.TestCase):
    def test_excess(self):
        raw, x = fixture()
        row = [[0, 1, 2, 3], 2, [0, 2, 2, 3], 2]
        slack, gain = margins([row], x)
        self.assertEqual((slack.item(), gain.item()), (0, 2))
        hits, best = audit([row], raw, raw.max(1).astype(int), x)
        self.assertEqual((hits.item(), best.item()), (1, 2))
        row[-1] += 1
        with self.assertRaisesRegex(ValueError, "spanning tree"):
            audit([row], raw, raw.max(1).astype(int), x)

    @unittest.skipUnless(shutil.which("g++"), "C++ compiler unavailable")
    def test_native(self):
        with tempfile.TemporaryDirectory() as tmp:
            lib = Path(tmp) / "price.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-fPIC",
                    "-shared",
                    str(Path(__file__).with_name("futures_growth.cpp")),
                    "-o",
                    str(lib),
                ],
                check=True,
            )
            raw, x = fixture()
            rows, stats = census(lib, raw, [(0, 1, 2, 3)])
            self.assertEqual(stats[:, 0].tolist(), [6, 2, 1])
            base = raw.max(1).astype(int)
            q, info = prices(
                lib, raw, rows, np.array([2]), base, x, np.array([[0, -1]]), 24, 2
            )
            self.assertEqual(info.tolist(), [0, 4, 1, 1])
            self.assertTrue(q[0, 0, 1])
            self.assertFalse(q[0, 1].any())
            claims = collect(rows, [2], q)
            self.assertEqual(audit(claims, raw, base, x)[0].item(), 1)


if __name__ == "__main__":
    unittest.main()
