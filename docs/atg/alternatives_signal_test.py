"""Small independent checks on whole-tree prices, signed transfer and bounds."""

import tempfile
import unittest
from itertools import product
from pathlib import Path

import numpy as np

from alternatives_signal import (
    Landscape,
    assign,
    encode_source,
    kernel,
    neighbors,
    physical,
    rooted,
    spectral,
    transfer,
    triplets,
)
from alternatives_signal_aligned import arrange
from alternatives_signal_oracle import Fitch, splitmix
from alternatives_signal_screen import solve
from alternatives_signal_transfer import bounds, perturbation


def trees():
    a = [((i, j), k) for i, j, k in ("abc", "acb", "bca")]
    b = [((i, j), k) for i, j, k in ("def", "dfe", "efd")]
    return list(product(a, b))


def flip(t):
    return t if isinstance(t, str) else tuple(map(flip, t[::-1]))


class AlternativeTest(unittest.TestCase):
    def setUp(self):
        # Exhaust the six-tip binary columns with unequal multiplicities.
        columns = list(product("AC", repeat=6))
        self.x = {
            "reference": "A" * sum(j % 3 + 1 for j in range(len(columns))),
            "leaves": {
                name: "".join(col[i] * (j % 3 + 1) for j, col in enumerate(columns))
                for i, name in enumerate("abcdef")
            },
        }
        self.g = Landscape(self.x)
        self.forms = trees()

    def test_signed_gains(self):
        for tree in self.forms:
            base = assign(self.x, tree)[1]
            self.assertEqual(self.g.score(tree), base)
            known = [base - assign(self.x, u)[1] for u in neighbors(tree)]
            actual = transfer(*triplets(tree, self.g, True))
            np.testing.assert_array_equal(actual, known)

    def test_all_exterior_bounds(self):
        for t, u in product(self.forms, repeat=2):
            pulses, e = triplets(t, self.g, True)
            q, other = triplets(u, self.g, True)
            delta = perturbation(t, u, self.g.calc)
            low, high = bounds(q, e, delta)
            exact = transfer(q, other)
            self.assertTrue(np.all((low <= exact) & (exact <= high)))
            for (a, b), (c, d), z in zip(e, other, delta, strict=True):
                self.assertEqual(((a ^ c) | (b ^ d)) & ~z, 0)
            if t == u:
                np.testing.assert_array_equal(low, high)
                np.testing.assert_array_equal(exact, transfer(pulses, e))

    def test_canonical_price(self):
        f = Fitch(self.x, True, False)
        for t in self.forms:
            value = f.price(t, False)
            n = f.misses
            self.assertEqual(f.price(flip(t), False), value)
            self.assertEqual(f.misses, n)
            self.assertEqual(arrange(t), arrange(flip(t)))
            self.assertEqual(value[3] + value[2].bit_count(), self.g.score(t))

    def test_prediction_invariance(self):
        for t in self.forms:
            p, e = triplets(t, self.g, True)
            K = kernel(p, len(self.x["reference"]))
            eig = np.linalg.eigvalsh(K)
            self.assertGreaterEqual(eig.min(), -1e-10)
            self.assertLessEqual(eig.max(), 1 + 1e-10)
            d = transfer(p, e)
            np.testing.assert_array_equal(spectral(d, d, K), d)

    def test_finite_owner(self):
        cohort = sorted(map(arrange, self.forms), key=self.g.score)
        for slack in (0, 1, 4, 999):
            raw = solve(self.x, cohort, slack, False)
            screened = solve(self.x, cohort, slack, True)
            self.assertEqual(raw[:3], screened[:3])
            self.assertEqual(
                raw[0][0],
                min(
                    [self.g.score(cohort[0])]
                    + [
                        self.g.score(u)
                        for t in cohort
                        if self.g.score(t) <= self.g.score(cohort[0]) + slack
                        for u in neighbors(t)
                    ]
                ),
            )

    def test_physical_binary_only(self):
        examples = [self.forms[0], self.forms[-1], tuple("abcdef")]
        records = [(t, assign(self.x, t)[0]) for t in examples]
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp) / "source.pb"
            encode_source(file, self.x["reference"].encode(), records)
            found = physical(file)
        self.assertEqual({rooted(v) for v in found}, {rooted(t) for t in examples[:2]})
        self.assertEqual(splitmix(0), 0xE220A8397B1DCDAF)


if __name__ == "__main__":
    unittest.main()
