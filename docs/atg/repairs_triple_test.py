"""Small center controls for routine study replays."""

import unittest

from cursors_cover_triples import nullity
from response_proof import center_bonus


class Center(unittest.TestCase):
    disjoint = (
        (0, 0, 0),
        (0, 1, 2),
        (1, 0, 0),
        (1, 1, 0),
        (2, 2, 1),
        (2, 2, 3),
        (3, 2, 1),
        (3, 3, 3),
    )

    def test_strictly_beyond_joint_rank(self):
        points = self.disjoint
        self.assertEqual(center_bonus(*zip(*points, strict=True)), 2)
        self.assertEqual(
            nullity((1 << x) | (1 << (4 + y)) | (1 << (8 + z)) for x, y, z in points), 0
        )

    def test_common_cycle_not_paid_twice(self):
        points = [(i, j, j) for i in range(2) for j in range(2)]
        self.assertEqual(center_bonus(*zip(*points, strict=True)), 0)

    def test_duplicate_and_partner_order(self):
        a, b, c = zip(*self.disjoint, strict=True)
        self.assertEqual(center_bonus(a + a, c + c, b + b), 2)

    def test_second_orientation(self):
        points = [
            (0, 0, 0),
            (0, 1, 1),
            (1, 0, 0),
            (1, 1, 1),
            (2, 2, 2),
            (2, 3, 2),
            (3, 2, 3),
            (3, 3, 3),
        ]
        self.assertEqual(center_bonus(*zip(*points, strict=True)), 2)


if __name__ == "__main__":
    unittest.main()
