"""Small independent checks on the advisory component implementation."""

import itertools
import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import active_parity_survivor as survivor
import construct_records_bank as banks
import numpy as np
from active_parity_project import price, trials


def brute(words):
    """Enumerate all missing binary vertices, including one-contact vertices."""

    def distance(x, y):
        return sum(i != j for i, j in zip(x, y, strict=True))

    unseen = set(words)
    components = []
    while unseen:
        group = {unseen.pop()}
        fringe = list(group)
        while fringe:
            u = fringe.pop()
            reached = {v for v in unseen if distance(u, v) == 1}
            group.update(reached)
            unseen.difference_update(reached)
            fringe.extend(reached)
        components.append(group)
    if len(components) == 1:
        return len(words), 1, 0
    if len(components) == 2:
        return (
            len(words),
            2,
            min(distance(a, b) for a, b in itertools.product(*components)) - 1,
        )
    full = (1 << len(components)) - 1
    cost = {0: 0}
    for v in itertools.product(range(2), repeat=3):
        if v in words:
            continue
        mask = sum(
            1 << j
            for j, group in enumerate(components)
            if any(distance(v, t) == 1 for t in group)
        )
        for prev, num in list(cost.items()):
            cost[prev | mask] = min(cost.get(prev | mask, 100), num + 1)
    return len(words), len(components), cost[full]


class Check(unittest.TestCase):
    def test_cube(self):
        with tempfile.TemporaryDirectory() as d:
            lib = Path(d) / "price.so"
            subprocess.run(
                [
                    "g++",
                    "-std=c++20",
                    "-shared",
                    "-fPIC",
                    str(Path(__file__).with_name("active_parity.cpp")),
                    "-o",
                    lib,
                ],
                check=True,
            )
            cube = list(itertools.product(range(2), repeat=3))
            for n in range(2, 9):
                for words in itertools.combinations(cube, n):
                    raw = np.array(words, dtype=np.uint8).T
                    self.assertEqual(
                        tuple(price(lib, raw, [(0, 1, 2)])[0]), brute(words)
                    )
            with self.assertRaises(ValueError):
                price(lib, raw, [(1, 1)])

    def test_lifted_cut(self):
        # A signed aggregate of (-1,3) divided by 2 rounds up to (0,2).
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "bank.txt"
            path.write_bytes(
                b"BANK1 2 2 0 1 1\nR 3 1 2 0 -1 1 3\nR 2 1 1 1 2\nP 0 0 0\nK 2 1 0 1\n"
            )
            bank = banks.load(path)
            s = SimpleNamespace(path=path, bank=bank, B=np.array([5, 2]))
            with patch.object(survivor, "occurrence_labels", return_value=({}, {})):
                survivor.strengthen(s)
                self.assertEqual(s.B.tolist(), [5, 3])
                bank.rows.data[-1] = 1
                with self.assertRaises(ValueError):
                    survivor.strengthen(s)

    def test_exchange(self):
        codes = [(0, 0, 1), (0, 1, 0), (0, 1, 1), (0, 0, 1), (0, 0, 0)]
        paid = [(1, 2)]
        self.assertEqual(
            set(trials(codes, paid, [1, 0, 0, 0, 0], False)), {(1, 2), (1, 2, 3)}
        )
        self.assertIn((0, 2), set(trials(codes, paid, [0, 0, 0, 0, 0], True)))


if __name__ == "__main__":
    unittest.main()
