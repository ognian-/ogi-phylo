"""Small algebra tests for bank export and counterexample refresh."""

import json
import tempfile
import unittest
from pathlib import Path

import construct_records_bank as banks
import construct_records_pack as refit
import numpy as np

# Two interchangeable site columns supply occurrences of a two-block circuit.
BANK = b"""BANK1 2 4 3 3 0
R 1 1 2 2 1 3 1
R 0 1 3 0 1 1 1 2 -1
R 0 1 3 0 1 1 1 3 -1
P 3 1 2 17 2 19 3
P 2 17 0
P 2 19 0
"""


class Refresh(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)
        self.file = self.folder / "bank"
        self.file.write_bytes(BANK)
        self.bank = banks.load(self.file)

    def test_roundtrip(self):
        (self.folder / "labels.json").write_text(json.dumps([[17, 2, 1]]))
        (self.folder / "points.txt").write_text("POINTS1 16 2\n" + "0 1\n" * 16)
        p = banks.seed(self.bank, self.folder, 4)
        np.testing.assert_array_equal(p, banks.decode(banks.wire(p), b"POINTS2"))
        self.assertEqual(self.bank.labels, {(17, 2): 2, (19, 3): 3})
        self.assertTrue(np.all(self.bank.verify(p) == 4))
        p[7, 2] = 0
        self.assertEqual(np.count_nonzero(self.bank.evaluate(p) < 0), 1)

    def test_regeneration(self):
        old = np.zeros((1, 4), dtype=np.int64)
        self.assertEqual(banks.groups(self.bank), [[0, 1], [2], [3]])
        replacement, meta = banks.regenerate(self.bank, 4, old, 231)
        self.assertEqual(meta["kind"], "regenerated")
        self.assertEqual(len(replacement), 2)
        self.assertTrue(np.all(self.bank.verify(replacement) == 4))
        same, meta = banks.regenerate(self.bank, 4, replacement, 230)
        self.assertEqual(meta["kind"], "survived")
        self.assertTrue(np.all(self.bank.verify(same) == 4))

    def test_higher_cost_is_unresolved(self):
        old = np.zeros((1, 4), dtype=np.int64)
        points, meta = banks.regenerate(self.bank, 3, old, 12)
        self.assertEqual(meta["target_status"], "unresolved")
        self.assertEqual(meta["objective"], 4)
        self.assertTrue(np.all(self.bank.verify(points) == 4))

    def test_rational_fit(self):
        diag, weights = refit.solve(self.bank, 1)
        self.assertEqual(diag["value"], 3.5)
        obj = refit.charge(self.file, self.bank, weights)
        self.assertEqual(obj["total"], "7/2")
        self.assertEqual(obj["endpoint"], 4)


if __name__ == "__main__":
    unittest.main()
