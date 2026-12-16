"""A useful measurement must separate actions whose optimal replies differ."""

import unittest

import numpy as np

from next_uncertainty import dispersion, information, largest


class ForecastTests(unittest.TestCase):
    def setUp(self):
        self.w = np.array([0.75, 0.25])
        # Pilot costs 7 in both scenarios. The arrival score reveals which
        # of the other two actions costs 6 instead of 12.
        self.p = np.array(
            [
                [[9, 8, 7, 7], [12, 12, 12, 6], [12, 12, 12, 12]],
                [[10, 8, 7, 7], [12, 12, 12, 12], [12, 12, 12, 6]],
            ]
        )

    def test_pilot(self):
        self.assertEqual(information(self.w, self.p, self.p[1], 0), (0.25, 7, 6))
        self.p[:, 0, 0] = 9
        self.assertEqual(information(self.w, self.p, self.p[1], 0), (0, 7, 7))

    def test_common_donor(self):
        var, err = dispersion(self.w, self.p, self.p[1])
        np.testing.assert_allclose(var, [6.75, 27])
        np.testing.assert_allclose(err, [20.25, 81])
        self.assertEqual(list(largest(np.array([1.0, 3.0, 1.0, 2.0]))), [1, 3, 0])
