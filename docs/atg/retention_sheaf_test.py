"""Run with python docs/atg/retention_sheaf_test.py from the checkout."""

import unittest
from itertools import combinations

import numpy as np
import retention_sheaf as r


def panel(nodes, pairs, tick=100):
    """Supply raw optional prices. The node records are mark, lineage, forced cost."""
    cost = {i: c for i, _, c in nodes}
    single = {i: min(c, 20) if c is not None else 20 for i, c in cost.items()}
    rights = []
    for i, key, c in nodes:
        gain = [
            single[a + b - i] - v
            for a, b, v in pairs
            if i in (a, b) and c == 20 and v < single[a + b - i]
        ]
        rights.append(
            {
                "mark": i,
                "hi": key,
                "lo": 111 * key,
                "cost": c,
                "single": single[i],
                "pair_sum": sum(gain),
                "pair_best": max(gain, default=0),
                "pair_count": len(gain),
                "triple_sum": 0,
                "triple_best": 0,
                "triple_count": 0,
            }
        )
    return {
        "version": 1,
        "baseline": 20,
        "tick": tick,
        "rights": rights,
        "eligible": sum(c == 20 for c in cost.values()),
        "pairs": [[a, b, single[a], single[b], v] for a, b, v in pairs],
    }


class GeometryTest(unittest.TestCase):
    def setUp(self):
        self.p = panel([(1, 1, 18), (2, 2, 16)], [(1, 2, 12)])
        self.q = panel([(9, 1, 18), (3, 2, 16)], [(9, 3, 15)], 2600)

    def test_exact_restrictions(self):
        # Columns are sA,sB,D,G_A,H_A followed by sB,sA,D,G_B,H_B.
        # The changed orientation swaps the two conditional coordinates.
        B = np.array(
            [
                [-1, 0, -1, 0, 1, 0, 0, 0, 0, 0],
                [0, -1, -1, 1, 0, 0, 0, 0, 0, 0],
                [0, 0, 0, 0, 0, -1, 0, -1, 0, 1],
                [0, 0, 0, 0, 0, 0, -1, -1, 1, 0],
                [0, 0, -1, 0, 0, 0, 0, 1, 0, 0],
                [0, 0, 0, 0, -1, 0, 0, 0, 1, 0],
                [0, 0, 0, -1, 0, 0, 0, 0, 0, 1],
            ]
        )
        t = r.geometry([self.p, self.q])
        self.assertEqual(t.values, (2, 4, 2, 6, 4, 4, 2, -1, 1, 3))
        np.testing.assert_array_equal(t.dense(), B)
        L = B.T @ B
        self.assertGreaterEqual(np.linalg.eigvalsh(L).min(), -1e-12)
        self.assertEqual(t.nullity, 3)
        self.assertEqual(t.energy(), 27)
        self.assertEqual(t.energy([2, 4, 2, 6, 4, 4, 2, 2, 4, 6]), 0)
        x = np.arange(10) ** 2
        np.testing.assert_array_equal(t.restrict(x), B @ x)
        np.testing.assert_array_equal(t.laplacian(x), L @ x)
        self.assertEqual(t.energy(x), x @ L @ x)
        directed = r.geometry([self.p, self.q], endpoints=False)
        np.testing.assert_array_equal(
            directed.dense(),
            np.column_stack((-np.eye(6)[[3, 4, 5, 0, 1, 2]], np.eye(6))),
        )
        self.assertEqual((directed.nullity, directed.energy()), (6, 54))

    def test_signed_direction_and_ema(self):
        a, b, c = r.replay([self.p, self.q, self.q], verify=False)
        self.assertEqual(
            a["features"][1],
            [2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0] + [0] * 3 + [1] + [0] * 12,
        )
        self.assertEqual(
            b["features"][9][12:], [1, 2, 1, 0, 0, 2048, 2, 0, 6, 0, 4, 0, 9, 0, 2, 0]
        )
        self.assertEqual(b["features"][3][20:24], [4, 0, 6, 0])
        self.assertEqual(b["motion"][9][3], (-3, -3, -3))
        self.assertEqual(
            (b["overlap"], b["sign_flips"], b["drift"], b["energy"]), (1, 1, 9, 27)
        )
        self.assertEqual(c["features"][9][24:], [0, 1, 1, 0])
        self.assertEqual(c["features"][9][18:24], [0, 1, 3, 0, 1, 0])
        # Unequal directional change when only one singleton price moves.
        q = panel([(9, 1, 19), (3, 2, 16)], [(3, 9, 12)])
        m = r.replay([self.p, q], verify=False)[1]["motion"]
        self.assertEqual(m, {9: {3: (1, 1, 0)}, 3: {9: (1, 0, 1)}})

    def test_unknown_zero_and_ambiguity(self):
        p = panel([(1, 1, 20), (2, 2, 16)], [(1, 2, 16)])
        q = panel([(1, 1, 20), (2, 2, 16)], [])
        a, b, c, d = r.replay([p, p, q, p], verify=False)
        self.assertEqual(a["eligible"], [1])
        self.assertEqual((b["unknown"], b["overlap"], b["features"][1][25]), (0, 1, 1))
        self.assertEqual((c["unknown"], c["overlap"], c["deaths"]), (1, 0, 1))
        self.assertEqual((d["births"], d["overlap"], d["motion"][1]), (1, 0, {}))
        # A splits across two physical marks, then merges. B remains unique.
        split = panel([(1, 1, 18), (2, 2, 16), (3, 1, 18)], [(1, 2, 12), (2, 3, 12)])
        _, b, c, d = r.replay([self.p, split, self.p, self.p], verify=False)
        self.assertEqual([x["overlap"] for x in (b, c, d)], [0, 0, 1])
        self.assertEqual(b["features"][2][14:17], [0, 2, 1])
        self.assertEqual(b["features"][2][26:], [2, 0])
        self.assertEqual(c["features"][1][12], 0)
        self.assertEqual(c["features"][2][12], 2)
        self.assertEqual(c["energy"], 0)

    def test_dense_multigraph(self):
        rng = np.random.default_rng(45)
        panels = []
        for i in range(5):
            marks = rng.permutation([1, 2, 3, 4]).tolist()
            nodes = [(j, k, 15 + k) for k, j in enumerate(marks)]
            pairs = [
                (a, b, int(rng.integers(10, 15)))
                for a, b in combinations(marks, 2)
                if rng.random() < 0.8
            ]
            panels.append(panel(nodes, pairs, i * 1000))
        reports = r.replay(panels, verify=False)
        for q in reports:
            self.assertEqual(sum(f[24] for f in q["features"].values()), 2 * q["drift"])
        for ends in (True, False):
            t = r.geometry(panels, endpoints=ends)
            self.assertEqual(
                t.energy(), sum(q["energy"] for q in reports) * (1 if ends else 2)
            )
            self.assertEqual(
                t.nullity, len(t.values) - np.linalg.matrix_rank(t.dense())
            )
            if ends:
                self.assertEqual(t.nullity, reports[-1]["nullity"])

    def test_predictive_ties_and_rank(self):
        p = panel(
            [(4, 4, 20), (3, 3, 20), (2, 2, 20), (1, 1, 16)],
            [(3, 1, 14), (4, 1, 15), (3, 4, 20), (2, 1, 16), (2, 3, 20), (2, 4, 20)],
        )
        p.update(order="predictive", rank=1, mark=4, skipped=False)
        p["rights"][2].update(triple_sum=1, triple_best=1, triple_count=1)
        f = r.replay([p], verify=False)[0]["features"]
        for row in p["rights"]:
            v = f[row["mark"]]
            row.update(features=v, temporal=str(r.temporal(v)), value="1")
        self.assertEqual(r.ordered_marks(p, order="direct"), [2, 3, 4])
        self.assertEqual(r.ordered_marks(p, order="pair"), [3, 4, 2])
        self.assertEqual(r.ordered_marks(p), [2, 3, 4])
        token = "v1,0,0,1" + ",0" * 26
        self.assertEqual(r.ordered_marks(p, token=token), [3, 4, 2])
        with self.assertRaisesRegex(ValueError, "selected rank"):
            r.replay([p])
        p["mark"] = 3
        r.replay([p])
        p.update(skipped=True, mark=None, rank=None)
        r.replay([p])

    def test_native_strings_and_input_checks(self):
        p = panel(
            [(1, 1, 20), (2, 2, None), (3, 3, 25)], [(1, 2, 19), (1, 3, 17), (2, 3, 20)]
        )
        f = r.replay([p], verify=False)[0]["features"]
        self.assertEqual(f[1][1:4], [4, 3, 2])
        self.assertEqual([f[i][7] for i in (1, 2, 3)], [0, r.CAP, 5])
        weights = [0] * 29
        weights[8] = -3
        token = "v1," + ",".join(map(str, weights))
        for row in p["rights"]:
            v = f[row["mark"]]
            row.update(
                features=v.copy(), value=str(-3 * v[7]), temporal=str(r.temporal(v))
            )
        self.assertEqual(r.replay([p], token=token)[0]["features"], f)
        self.assertEqual(r.temporal(f[1]), 1024 * (3 + 2 + 2))
        v = [0] * 28
        v[9], v[15] = 1, 3
        self.assertEqual(r.temporal(v), -341)
        p["rights"][0]["features"][1] += 1
        with self.assertRaisesRegex(ValueError, "feature mismatch"):
            r.replay([p])
        p["pairs"].append(p["pairs"][0])
        with self.assertRaisesRegex(ValueError, "pair endpoints"):
            r.replay([p], verify=False)


class PredictorTest(unittest.TestCase):
    def setUp(self):
        rng = np.random.default_rng(27)
        self.f = rng.integers(0, 5, size=(60, 28))
        self.y = self.f[:, [0, 14, 25, 20]] - self.f[:, [10, 12, 23, 1]]
        self.g = np.repeat(np.arange(5), 12)
        self.forks = np.tile(np.repeat(np.arange(4), 3), 5)

    def test_controls_and_export(self):
        np.testing.assert_allclose(
            r.founder_weights(["a", "a", "b"], [1, 3, 1]), [0.25, 0.75, 1]
        )
        for control in r.CONTROLS:
            model = r.fit(self.f, self.y, self.g, control=control)
            self.assertEqual(model.coef.shape, (28, 4))
            scores = r.predict(model, self.f)
            self.assertEqual(scores.shape, (60, 4))
            self.assertTrue(np.isfinite(scores).all())
            if control in r.ABLATE:
                np.testing.assert_allclose(
                    model.coef[list(r.ABLATE[control])], 0, atol=1e-12
                )
            if control == "direct":
                np.testing.assert_array_equal(model.coef[12:], 0)
            token = r.export_model(model)
            w = np.r_[model.intercept[-1], model.coef[:, -1]]
            scale = 1e9 / np.max(np.abs(w))
            np.testing.assert_allclose(
                np.array(r.quantized_scores(token, self.f)) / scale,
                scores[:, -1],
                atol=60 / scale,
                rtol=0,
            )
        a, b = [r.fit(self.f, self.y, self.g, control="shuffled") for _ in range(2)]
        np.testing.assert_array_equal(a.coef, b.coef)

    def test_forks_and_isolation(self):
        f = self.f.copy()
        y = self.y.copy()
        # A positive constant training response makes first-in-fork selection explicit.
        y[:36] = 1
        y[36:] = 0
        y[36:48:3] = 4
        y[37:48:3] = 6
        y[48::3] = -2

        def score():
            return r.evaluate(f, y, self.g, self.forks, held={3, 4})

        model, result = score()
        self.assertEqual(result["chosen_rows"], list(range(36, 60, 3)))
        self.assertEqual(result["mean_gain"], [1] * 4)
        self.assertEqual(result["mean_oracle"], 3)
        self.assertEqual([result[k] for k in ("wins", "ties", "losses")], [4, 0, 4])
        y[36:] = -500
        f[36:] = 200
        other, _ = score()
        np.testing.assert_array_equal(other.coef, model.coef)
        np.testing.assert_array_equal(other.intercept, model.intercept)
        y[:36] = -1
        _, result = score()
        self.assertEqual(result["chosen_rows"], [None] * 8)
        self.assertEqual(result["ties"], 8)


if __name__ == "__main__":
    unittest.main()
