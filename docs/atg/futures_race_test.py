"""Small independent checks on the physical views, conditioning and selector tariff."""

import itertools
import unittest
from collections import Counter

import numpy as np
from futures_race_grade import CAP, FEE, comparison, price
from futures_race_metrics import auc, chance, residual, uniform
from futures_race_model import METHODS, predict, product, response, train, votes
from futures_race_profile import differences, profile
from futures_race_simple import bootstrap_delta, values
from repairs_rights_chart import DNA


def swaps(t):
    if isinstance(t, int):
        return
    for a, b in (t, t[::-1]):
        if not isinstance(a, int):
            yield ((a[0], b), a[1])
            yield ((a[1], b), a[0])
            for new in swaps(a):
                yield (new, b)


def brute(t, seq):
    """Enumerate all internal states at each column with an extra fixed reference edge."""

    def visit(u):
        if isinstance(u, int):
            return u, []
        a, x = visit(u[0])
        b, y = visit(u[1])
        return a + b, x + y + [(a, a + b), (b, a + b)]

    root, edges = visit(t)
    edges.append((root, 0))
    clades = {p for _, p in edges if p}
    scores = []
    for bases in zip(*seq.values(), strict=True):
        costs = []
        for states in itertools.product("ACGT", repeat=len(clades)):
            assignments = dict(zip(seq, bases, strict=True))
            assignments.update(zip(sorted(clades), states, strict=True))
            costs.append(sum(assignments[a] != assignments[b] for a, b in edges))
        scores.append(min(costs))
    return clades, np.array(scores)


class Physical(unittest.TestCase):
    def setUp(self):
        self.obs = {
            0: "AACCGT",
            1: "CCGGTA",
            2: "AACTGC",
            4: "CCGGAG",
            8: "AACTGC",
            16: "TTCCAG",
        }
        self.dna = DNA(
            {
                "reference": self.obs[0],
                "leaves": {str(i): self.obs[2**i] for i in range(5)},
            }
        )
        self.t = (((1, 2), 4), (8, 16))
        self.base = int(brute(self.t, self.obs)[1].sum())

    def test_patterns_and_rights(self):
        self.assertEqual(self.dna.alleles, 4)
        self.assertLess(len(self.dna.weights), 6)
        for t in (self.t, *swaps(self.t)):
            groups, base = brute(t, self.obs)
            p = profile(self.dna, t, base.sum())
            self.assertEqual(groups, p["splits"])
            gains = []
            rights = set()
            envelope = np.zeros_like(base)
            for s in swaps(t):
                changes, other = brute(s, self.obs)
                gain = base.sum() - other.sum()
                gains.append(gain)
                if gain > 0:
                    rights.update(changes - groups)
                    envelope = np.maximum(envelope, base - other)
            self.assertEqual(p["rights"], rights)
            g = max([0, *gains])
            self.assertEqual(
                p["data"][:6],
                [
                    len(rights),
                    sum(max(0, x) for x in gains),
                    g,
                    envelope.sum(),
                    envelope.sum() - g,
                    gains.count(0),
                ],
            )

    def test_compensation_swap(self):
        x = profile(self.dna, self.t, self.base)
        y = profile(self.dna, self.t[::-1], self.base)
        delta = differences(x, y, self.dna)
        self.assertEqual(delta[:5], [0, 0, 0, len(x["rights"]), 0])
        self.assertEqual(delta[-1], 0)

    def test_reject_price_drift(self):
        with self.assertRaises(ValueError):
            profile(self.dna, self.t, self.base + 1)


class Selector(unittest.TestCase):
    def setUp(self):
        self.rows = [
            {
                "group": g,
                "case": str(c).zfill(3),
                "stage": "early",
                "direct": [c, 1],
                "temporal": [c, 1, c % 3, c**2],
                "target": [1.0] * 6,
            }
            for g, k in (("base", 64), ("multi", 16))
            for c in range(k)
        ]

    def test_product_without_diagonal(self):
        z = np.random.default_rng(42).normal(size=(9, 7))
        y = np.array([a * b for a, b in itertools.combinations(z.T, 2)]).T
        np.testing.assert_allclose(y[:3] @ y[3:].T, product(z[:3], z[3:]), atol=1e-12)

    def test_centered_kernel_and_quota(self):
        model = train(self.rows)
        self.assertGreater(model["eigen"].min(), -1e-10)
        self.assertAlmostEqual(model["w"][0] * 2, model["w"][32])
        scores = list(predict(model, self.rows))
        for r in scores:
            self.assertAlmostEqual(r["spectral_gain"], 1.0)
            self.assertAlmostEqual(r["shuffle_gain"], 1.0)
        rows = list(votes(scores))
        for m in METHODS:
            self.assertEqual(
                sum(r["buy"] for r in rows if r["method"] == m),
                {"positive": 80, "always": 80, "never": 0}.get(m, 20),
            )
        self.assertEqual(rows, list(votes(scores[::-1])))
        with self.assertRaises(ValueError):
            list(votes(scores[1:]))

    def test_residual_energy(self):
        rows = [
            {"case": str(i), "temporal_gain": i, "quarter_gain": i - 1, "gain": i % 3}
            for i in range(6)
        ]
        reduction = sum(
            (r["temporal_gain"] - r["gain"]) ** 2 - (r["quarter_gain"] - r["gain"]) ** 2
            for r in rows
        )
        self.assertEqual(residual(rows, "quarter", "gain")["reduction"], reduction)

    def test_quota_reference(self):
        v = [-4, -4, -1, 0, 3, 7]
        for k in range(7):
            exact = Counter(map(sum, itertools.combinations(v, k)))
            self.assertEqual(uniform(v, k), exact)
        self.assertEqual(chance(Counter({-1: 2, 0: 4, 1: 2}), 0), 0.75)

    def test_outcome_timing(self):
        x = {"job4": 30, "job6": 28, "job8": 25, "total": 8_000_000, "floor": 17}
        y = {
            "job4": 28,
            "job6": 30,
            "job8": 27,
            "total": 10_000_000,
            "floor": 18,
            "order": "tlll",
        }
        self.assertEqual(response(x, y), [-2, 1, 2, -2, 1, 2])
        self.assertEqual(auc([0, 1, 1], [0, 1, 0]), 0.75)
        self.assertEqual(auc([0, 1], [1, 1]), "")

    def test_menu_once(self):
        x = {"mode": "tbr8", "total": 21}
        self.assertEqual(price(x, 9, "menu"), FEE + 30)
        self.assertEqual(price(x, 9, "early"), FEE + 21)
        self.assertEqual(price(x | {"mode": "race"}, 9, "menu"), FEE + 21)
        with self.assertRaises(ValueError):
            price(x | {"total": CAP - FEE}, 9, "menu")

    def test_comparison_tied_auc(self):
        q = bootstrap_delta([1, 1, 1, 1], [0, 0, 0, 0], [1, 1, 0, 0])
        self.assertEqual(set(q.values()), {0.0})
        r = bootstrap_delta([1, 1, 0, 0], [0, 0, 1, 1], [1, 1, 0, 0])
        self.assertEqual(set(r.values()), {1.0})

    def test_quote_offset(self):
        x = [0] * 66
        x[10] = -2
        x[25] = 1
        x[43] = 5
        x[58] = 2
        preds = {
            k + "_survive": 0.0 for k in ("direct", "temporal", "quarter", "incidence")
        }
        d = {"direct": x[:16], "temporal": x}
        self.assertEqual(values(d, preds)["next"], 2)
        x[58] = 1
        with self.assertRaises(ValueError):
            values(d, preds)

    def test_owner_pairing(self):
        q = {
            "group": "base",
            "case": "a",
            "lower": 3,
            "score": 7,
            "jobs": 8,
            "work": 10,
        }
        with self.assertRaises(ValueError):
            comparison([q], [q | {"case": "b"}])
        r = comparison([q], [q | {"lower": 2, "score": 5}])
        self.assertEqual((r["saving"], r["lb_saving"]), (-2, 1))


if __name__ == "__main__":
    unittest.main()
