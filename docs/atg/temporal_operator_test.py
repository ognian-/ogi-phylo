"""Run with python3 -B docs/atg/temporal_operator_test.py using NumPy."""

import json
import unittest

import numpy as np
import temporal_operator as op
from numpy.testing import assert_allclose, assert_array_equal


def reference_ridge(a, y, w, alpha, r=None):
    """Independent Cholesky implementation for well-conditioned controls."""
    w = w[:, None] / w.sum()
    center = np.sum(w * a, axis=0)
    mean = np.sum(w * y, axis=0)
    sigma = np.sqrt(np.sum(w * (a - center) ** 2, axis=0))
    z = (a - center) / sigma
    chol = np.linalg.cholesky(z.T @ (w * z) + alpha * np.eye(a.shape[1]))
    cross = np.linalg.solve(chol, z.T @ (w * (y - mean)))
    if r is not None:
        u, s, v = np.linalg.svd(cross, full_matrices=False)
        cross = (u[:, :r] * s[:r]) @ v[:r]
    coef = np.linalg.solve(chol.T, cross) / sigma[:, None]
    return mean - center @ coef, coef


class OperatorTest(unittest.TestCase):
    def setUp(self):
        rng = np.random.default_rng(413)
        self.rng = rng
        self.g = np.repeat(np.arange(8), 6)
        self.w = rng.uniform(0.1, 2.0, len(self.g))
        self.d = rng.normal(size=(len(self.g), 4)) + 2
        self.x = self.d @ rng.normal(size=(4, 9)) + rng.normal(size=(len(self.g), 9))
        self.y = self.x @ rng.normal(size=(9, 4)) + rng.normal(size=(len(self.g), 4))

    def test_group_disjoint_and_train_only(self):
        d, g, w = self.d, self.g, self.w
        labels = np.column_stack((self.y, self.x))
        folds = op._folds(g)
        self.assertEqual(len(set(folds)), 5)
        for group in set(g):
            self.assertEqual(len(set(folds[g == group])), 1)
        res = op._crossfit(d, labels, g, w, 0.1)
        for k in set(folds):
            test = folds == k
            bias, coef = reference_ridge(d[~test], labels[~test], w[~test], 0.1)
            assert_allclose(labels[test] - res[test], bias + d[test] @ coef, atol=1e-10)
            # Held targets, rich inputs and weights cannot affect either
            # nuisance prediction in their own fold.
            changed = labels.copy()
            changed[test] += 100
            altered = op._crossfit(d, changed, g, w + test * 1000, 0.1)
            assert_allclose(altered[test] - res[test], 100, atol=1e-10)

    def test_reduced_rank_against_cholesky(self):
        d, x, y, g, w = self.d, self.x, self.y, self.g, self.w
        folds = op._folds(g)
        res = []
        for t in (x, y):
            errors = np.zeros_like(t)
            for k in set(folds):
                held = folds == k
                b, a = reference_ridge(d[~held], t[~held], w[~held], 0.3)
                errors[held] = t[held] - b - d[held] @ a
            res.append(errors)
        dt, xt = self.rng.normal(size=(5, 4)), self.rng.normal(size=(5, 9))
        by, ay = reference_ridge(d, y, w, 0.3)
        bx, ax = reference_ridge(d, x, w, 0.3)
        for rank in [0, 1, 2, 4, 99, None]:
            model = op.fit(d, x, y, g, weights=w, rank=rank, ridge=0.3)
            _, extra = reference_ridge(*res, w, 0.3, rank)
            expected = by + dt @ ay + (xt - bx - dt @ ax) @ extra
            actual = op.predict(model, dt, xt)
            assert_allclose(actual, expected, rtol=1e-10, atol=1e-10)
            assert_allclose(model.coef[4:], extra, atol=1e-10)
            assert_allclose(
                np.average(op.predict(model, d, x), axis=0, weights=w),
                np.average(y, axis=0, weights=w),
                atol=1e-10,
            )
            if rank is not None:
                self.assertLessEqual(np.linalg.matrix_rank(model.coef[4:]), rank)
        model = op.fit_ridge(d, x, y, g, weights=w, ridge=0.3)
        b, c = reference_ridge(np.column_stack((d, x)), y, w, 0.3)
        assert_allclose(model.intercept, b, atol=1e-10)
        assert_allclose(model.coef, c, atol=1e-10)

    def test_zero_exposure_scale_and_row_order(self):
        d, x, y, g, w = self.d, self.x, self.y, self.g, self.w
        m = op.fit(d, x, y, g, weights=w)
        perm = self.rng.permutation(len(g))
        other = op.fit(d[perm], x[perm], y[perm], g[perm], weights=32 * w[perm])
        assert_allclose(m.coef, other.coef, atol=1e-10)
        assert_allclose(m.intercept, other.intercept, atol=1e-10)
        extra = op.fit(
            np.vstack((d, 1e8 * d[:1])),
            np.vstack((x, 1e8 * x[:1])),
            np.vstack((y, -1e8 * y[:1])),
            np.r_[g, 100],
            weights=np.r_[w, 0],
        )
        assert_array_equal(m.coef, extra.coef)
        assert_array_equal(m.intercept, extra.intercept)

    def test_rank_deficiency(self):
        d, x, y, g = self.d, self.x, self.y, self.g
        wide = np.column_stack([x] * 8 + [np.ones(len(g))])
        duplicate = np.column_stack((d, d[:, 0], np.zeros(len(g))))
        for rank in [0, 1, 2, None]:
            m = op.fit(duplicate, wide, y, g, ridge=0, rank=rank)
            self.assertTrue(np.isfinite(op.predict(m, duplicate, wide)).all())
            self.assertTrue((m.coef[[-1, 5]] == 0).all())
        m = op.fit(d, duplicate, y, g, ridge=0)
        assert_array_equal(m.coef[4:], 0)
        zeros = op.fit(d, x, np.zeros((len(g), 3)), g)
        assert_array_equal(op.predict(zeros, d, x), 0)
        # Exact singular-value tie is resolved by horizon order.
        assert_array_equal(op._project(np.eye(3), 2), np.diag([1, 1, 0]))

    def test_intercept_only_and_single_response(self):
        a = np.empty((2, 0))
        m = op.fit(a, a, [1, 5], ["a", "a"], weights=[1, 3])
        restored = op.from_dict(json.loads(json.dumps(m.to_dict(), allow_nan=False)))
        assert_allclose(op.predict(restored, a, a), [[4], [4]])
        self.assertEqual(restored.coef.shape, (0, 1))

    def test_native_export(self):
        d, x = (
            self.rng.integers(-20, 21, size=(48, 12)),
            self.rng.integers(-20, 21, size=(48, 16)),
        )
        m = op.fit(d, x, self.y, self.g, weights=self.w)
        restored = op.from_dict(json.loads(json.dumps(m.to_dict(), allow_nan=False)))
        z = np.column_stack((np.ones(len(d)), d, x))
        for horizon in [0, 1, 2, 3, -1]:
            token = op.export_model(restored, horizon)
            self.assertEqual(token, op.export_model(m, horizon))
            version, *raw = token.split(",")
            self.assertEqual(version, "v1")
            self.assertEqual(len(raw), 29)
            q = np.array(list(map(int, raw)), dtype=np.int64)
            self.assertEqual(np.abs(q).max(), 10**9)
            scale = (
                np.max(np.abs(np.r_[m.intercept[horizon], m.coef[:, horizon]])) / 1e9
            )
            p = op.predict(m, d, x)[:, horizon]
            self.assertTrue(
                (
                    np.abs(z @ q * scale - p)
                    <= 0.5 * scale * np.abs(z).sum(axis=1) + 1e-12
                ).all()
            )
        zero = op.Model(12, np.zeros(1), np.zeros((28, 1)))
        self.assertEqual(op.export_model(zero), "v1" + ",0" * 29)
        marker = op.Model(12, np.array([-2.0]), np.eye(28, 1))
        self.assertEqual(
            op.export_model(marker), "v1,-1000000000,500000000" + ",0" * 27
        )

    def test_reject_invalid(self):
        d, x, y, g = self.d, self.x, self.y, self.g
        for kwargs in [
            {"weights": -self.w},
            {"weights": self.w[:1]},
            {"weights": self.w * 0},
            {"weights": self.w * np.nan},
            {"rank": -1},
            {"rank": 1.5},
            {"ridge": np.inf},
            {"ridge": -1},
        ]:
            with self.assertRaises(ValueError):
                op.fit(d, x, y, g, **kwargs)
        for groups in [g[:2], np.ones_like(g), [float("nan")] * len(g)]:
            with self.assertRaises(ValueError):
                op.fit(d, x, y, groups)
        with self.assertRaises(ValueError):
            op.fit(d, x, y * np.nan, g)
        m = op.fit(d, x, y, g)
        with self.assertRaises(ValueError):
            op.predict(m, x, d)
        with self.assertRaises(ValueError):
            op.export_model(m)
        b, c = np.zeros(2), np.zeros((28, 2))
        for model in [
            op.Model(11, b, c),
            op.Model(12, b, c[:27]),
            op.Model(12, b[:1], c),
            op.Model(12, b * np.nan, c),
            op.Model(12, b, np.full(c.shape, np.inf)),
        ]:
            with self.assertRaises(ValueError):
                op.export_model(model)
        for horizon in [2, -3, 1.0, True]:
            with self.assertRaises(ValueError):
                op.export_model(op.Model(12, b, c), horizon)


if __name__ == "__main__":
    unittest.main()
