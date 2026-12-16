"""Small regressions for paired probes, adverse pricing and named exchange histories."""

import tempfile
import unittest
from collections import Counter
from pathlib import Path
from unittest.mock import patch

import numpy as np
from active_spectral import BATCH, Exchange, Solver, adverse, incidence, menu, rr
from active_spectral_run import ARMS, choose, predict, train
from active_spectral_train import probe
from scipy.sparse import csr_matrix


def toy():
    bank = rr.banks.Bank(2, 0, csr_matrix([[1, 1]]), np.array([2]), {})
    model = Solver(bank)
    solution = model.solve(bank)
    return bank, model, solution


class ExchangeTest(unittest.TestCase):
    def test_face(self):
        bank, model, (v, _, _, _) = toy()
        normal = np.array([1.0, 0.0])
        p, _ = adverse(bank, model.h.getBasis(), v, normal, 1e-6)
        np.testing.assert_allclose(p, [2 + 1e-6, 0], atol=1e-7)
        s, _ = adverse(bank, model.h.getBasis(), v, normal, 0.02)
        np.testing.assert_allclose(s, [2.02, 0])
        self.assertAlmostEqual(model.solve(bank)[0], 2)

    def test_value_and_delay(self):
        bank, model, solution = toy()
        offers = {(0,): 1, (1,): 1, (0, 1): 3}
        standalone = probe(model, bank, solution, offers)
        np.testing.assert_allclose(standalone[:, 0], [0, 0, 1])
        np.testing.assert_allclose(standalone, probe(model, bank, solution, offers))
        after = rr.extend(bank, {(0,): 2})
        stage = Solver(after)
        marginal = probe(stage, after, stage.solve(after), {(1,): 1})
        self.assertEqual(marginal[0, 0], 1)
        self.assertEqual(marginal[0, 1], 1)

    def test_incidence(self):
        cols = incidence([(2, 3), (0, 1, 3)], 6)
        np.testing.assert_array_equal(
            cols @ np.array([0, 2, 4, 8, 1024, 256]), [12, 10]
        )

    def test_named(self):
        codes = [(0, 0, 1, 1), (0, 0, 1, 1), (0, 1, 1, 0), (0, 1, 1, 0)]
        gen = Exchange(codes)
        with patch("active_spectral.NCORE", 2):
            keys, meta, counts = menu(
                gen,
                {0: (0, 1)},
                np.array([0, 0, 3, 0]),
                np.array([1]),
                np.random.default_rng(42),
            )
        self.assertEqual(set(keys), {(0, 3), (1, 3)})
        self.assertEqual(counts[:2], [2, 4])
        for k, r in zip(keys, meta, strict=True):
            self.assertEqual(r[0], rr.debit(codes, k))
            self.assertEqual(r[2], 3)
            self.assertNotIn(r[1], k)

    def test_exploration(self):
        size = 2 * BATCH
        y = np.arange(size, 0, -1)
        rows = [(None, None, 0)] * BATCH + [(None, None, k + 1) for k in range(BATCH)]
        direct = choose(y, rows, 100, 2, "direct", Counter())
        greedy = choose(y, rows, 100, 2, "greedy", Counter())
        self.assertEqual(greedy, list(range(BATCH)))
        self.assertEqual(len(set(direct) - set(greedy)), BATCH // 8)
        self.assertEqual(len({rows[i][2] for i in direct}), 1 + BATCH // 8)
        for arm in ARMS:
            self.assertEqual(
                set(choose(y[:3], rows[:3], 100, 2, arm, Counter())), {0, 1, 2}
            )

    def test_leave_out(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for c in ("d2", "d8", "d10"):
                folder = root / "spectral/train" / c
                folder.mkdir(parents=True)
                xy = [
                    {
                        "case": c,
                        "X": [[1.0, 2.0], [3.0, 4.0]],
                        "immediate": [[1.0, 2.0, 3.0], [2.0, 4.0, 1.0]],
                        "delayed": [[0.0, 0.0, 1.0], [9.0, 9.0, 1.0]],
                    }
                ]
                (folder / "labels.json").write_bytes(rr.encode(xy))
            x, y, g = train(root, "d6")
            self.assertEqual(x.shape, (6, 2))
            self.assertEqual(len(set(g)), 3)
            self.assertEqual(y[0, 1], 0)
            self.assertEqual(y[1, 1], 0.5)

    def test_ablation(self):
        rng = np.random.default_rng(315)
        x = rng.normal(size=(36, 24))
        g = np.repeat(np.arange(3), 12)
        y = rng.normal(size=(36, 3))
        base = predict((x, y, g), x[:3, :13], "no_face", 17, 0)
        x[:, 13:] *= -10
        np.testing.assert_array_equal(
            base, predict((x, y, g), x[:3, :13], "no_face", 17, 0)
        )


if __name__ == "__main__":
    unittest.main()
