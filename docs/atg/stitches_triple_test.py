"""Small regression cases for the coherent split verifier."""

import unittest
from fractions import Fraction

from cursors_cover_triples import nullity
from response_proof import center_bonus
from stitches_triple_audit import blocked, projection_fiber


class Fiber(unittest.TestCase):
    two = (
        (1, 1, 2),
        (0, 2, 2),
        (0, 0, 3),
        (1, 2, 0),
        (3, 2, 1),
        (2, 3, 1),
        (2, 1, 0),
        (3, 1, 0),
        (3, 1, 1),
    )
    three = (
        (3, 2, 1),
        (2, 0, 2),
        (1, 1, 0),
        (0, 3, 1),
        (2, 2, 1),
        (0, 3, 2),
        (2, 1, 2),
        (0, 0, 2),
        (2, 1, 0),
        (1, 1, 3),
        (1, 1, 1),
        (1, 0, 0),
    )

    def test_strictly_more_than_rank(self):
        a, b, c = zip(*self.two, strict=True)
        self.assertEqual(center_bonus(a, b, c), 0)
        self.assertEqual(
            nullity((1 << x) | (1 << (4 + y)) | (1 << (8 + z)) for x, y, z in self.two),
            0,
        )
        self.assertEqual(blocked(a, b, c), 2)

    def test_one_partition_can_resolve_both(self):
        z = [(i, j, j) for i in range(2) for j in range(2)]
        self.assertEqual(blocked(*zip(*z, strict=True)), 0)

    def test_repeated_observations_and_orientation(self):
        a, b, c = zip(*self.three, strict=True)
        self.assertEqual(blocked(a, b, c), 3)
        self.assertEqual(blocked(a + a, c + c, b + b), 3)

    def test_weighted_exposure(self):
        # Encode each of the three alphabets on a pair of unit sites.
        rows = [{"kind": 0, "ordinal": i} for i in range(3)]
        weights = [({2 * i + 1: 1, 2 * i + 2: 1}, Fraction(1)) for i in range(3)]
        words = [[int(x) for k in row for x in f"{k:02b}"] for row in self.three]
        obs = [dict(enumerate(w, 1)) for w in words]
        lhs, rhs = projection_fiber(obs, words[0], weights, rows, [(0, 1), (0, 2)], 3)
        self.assertEqual(rhs, 13)
        self.assertEqual(list(lhs.values()), [3, 3, 2, 2, 2, 2])

    def test_lifting_integer_minimum(self):
        # Given bounds AB>=1 and AC>=r, the rejected split is the only
        # integral configuration paying less than the published row.
        for r in range(1, 8):
            low = []
            for a in range(9):
                for b in range(9):
                    for c in range(9):
                        if a + b < 1 or a + c < r:
                            continue
                        if (
                            a + b + c < 2
                            if r == 1
                            else 3 * a + 2 * b + 2 * c < 2 * (1 + r)
                        ):
                            low.append((a, b, c))
            self.assertEqual(low, [(1, 0, r - 1)])


if __name__ == "__main__":
    unittest.main()
