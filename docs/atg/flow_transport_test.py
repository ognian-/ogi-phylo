"""E3 reference checks on exact partial maps, roles and temporal propagation."""

import unittest
from dataclasses import replace

import flow_transport as f
import numpy as np
from geo_stars_test import physical_fixture
from numpy.testing import assert_allclose


def sample(names="abc", rival=11):
    costs = np.array([[9, 6, 8], [6, 10, 7], [8, 7, 8]])
    return f.Slice.prices(names, 10, rival, [9, 10, 8], costs)


def reindex(s, p):
    return replace(
        s,
        names=tuple(s.names[i] for i in p),
        gain=s.gain[p],
        visible=s.visible[p],
        a=s.a[:, p][:, :, p],
        f=s.f[:, p][:, :, p],
    )


def link(old, new):
    return np.array([[float(x == y) for x in old.names] for y in new.names])


class TransportTest(unittest.TestCase):
    def test_signed_roles_and_rival(self):
        old = sample()
        rival = sample(rival=8)
        assert_allclose(old.gain, [1, 0, 2])
        assert_allclose(old.visible, [1, 0, 2])
        assert_allclose(rival.gain, old.gain)
        assert_allclose(rival.a, old.a)
        assert_allclose(rival.visible, 0)
        self.assertEqual(old.a[0, 1, 0], 6)
        self.assertEqual(old.a[0, 0, 1], 3)
        self.assertEqual(old.a[0, 0, 2], -2)
        assert_allclose(old.a[1], old.a[0].T)
        q = f.transport([old, rival, rival], {"a"}, 1)
        fields = dict(zip(f.LABELS["raw"], q["raw"], strict=True))
        self.assertEqual(fields["1_switch"], 1)
        self.assertEqual(fields["1_gain_down"], 0)
        self.assertEqual(fields["1_hidden"], 3)
        self.assertEqual(fields["1_behind"], 2)
        self.assertEqual(fields["1_in_pos"], 3)
        self.assertEqual(fields["1_out_pos"], 6)
        assert_allclose(q["square"].reshape(-1, 4)[:, :3], 0, atol=1e-14)
        # Directional conditional differences are a potential gradient alone.
        c = np.array([9, 10, 8])
        grad = c[:, None] - c[None, :]
        self.assertEqual(grad[0, 1] + grad[1, 2] + grad[2, 0], 0)

    def test_partial_square(self):
        old, now = sample("abc"), sample("bcd")
        i, j, perm = f.match(old, now, 1)
        t = link(old, now)
        np.testing.assert_array_equal(np.nonzero(t)[0], j)
        np.testing.assert_array_equal(np.nonzero(t)[1], i)
        self.assertEqual(sorted(perm), sorted(i))
        a = np.array([1.0, 0.0])
        for before, after in ((old.a, now.a), (old.f, now.f)):
            rows = []
            for b, d in zip(before, after, strict=True):
                z = (t @ b - d @ t)[np.ix_(j, i)] @ a
                rows.extend(
                    [
                        z @ a,
                        z @ z,
                        z @ now.visible[j],
                        ((t @ b)[np.ix_(j, i)] @ a) @ now.visible[j],
                    ]
                )
            got = f.square(
                before[:, i][:, :, i], after[:, j][:, :, j], a, now.visible[j]
            )
            assert_allclose(got, rows, atol=1e-12)

    def test_new_neighbor_changes_only_full_filter(self):
        old = sample()
        pair = f.Slice.prices("ab", 10, 11, [9, 10], np.array([[9, 6], [6, 10]]))
        q = f.transport([pair, old, old], {"a"}, 1)
        for k in ("difference", "common"):
            assert_allclose(q[k].reshape(-1, 4)[:, :3], 0, atol=1e-12)
        self.assertGreater(q["square"][1], 0)
        # No matched old endpoint means zero comparison, including transport.
        q = f.transport([sample("xyz"), old, old], {"a"}, 1)
        for k in f.SQUARE:
            assert_allclose(q[k][:8], 0, atol=1e-12)
        fields = dict(zip(f.LABELS["raw"], q["raw"], strict=True))
        self.assertEqual((fields["1_births"], fields["1_losses"]), (3, 3))

    def test_direct_triangular_solve(self):
        slices = [sample("abc"), sample("bcd"), sample("dba")]
        a = np.zeros((2, 9, 9))
        rhs = np.empty((2, 9, 2))
        u = np.zeros_like(rhs)
        state = None
        for t, s in enumerate(slices):
            k = slice(3 * t, 3 * t + 3)
            inj = np.array([x == "b" for x in s.names], float)
            u[:, k, 0] = s.a.sum(2)
            u[:, k, 1] = inj
            adj = s.a[0]
            din = np.diag((1 + abs(adj).sum(1)) ** -0.5)
            dout = np.diag((1 + abs(adj).sum(0)) ** -0.5)
            spatial = np.eye(3) - din @ adj @ dout / 2
            a[0, k, k] = spatial
            a[1, k, k] = spatial.T
            src = dest = np.array([], int)
            if t:
                m = link(slices[t - 1], s)
                a[:, k, 3 * (t - 1) : 3 * t] = -m / 2
                dest, src = np.nonzero(m)
            state = f.step(s.f, u[:, k, :], state, src, dest, 0.5)
            rhs[:, k] = state
        assert_allclose(rhs, np.linalg.solve(a, u), atol=1e-12)
        # No dependence on subsequent innovations, even with repeated names.
        u[:, -3:] = 100
        assert_allclose(rhs[:, :6], np.linalg.solve(a, u)[:, :6], atol=1e-12)
        seq = f.transport(slices, {"b"}, 1)
        z = rhs[:, -3:]
        assert_allclose(seq["causal"].reshape(2, 5)[:, 0], z[:, 1, 0])
        last = slices[-1]
        assert_allclose(
            seq["zero"].reshape(2, 5)[:, 0],
            (last.f @ last.a.sum(2)[:, :, None])[:, 1, 0],
        )
        self.assertFalse(np.allclose(seq["causal"], seq["shuffle"]))

    def test_current_only_and_alignment(self):
        old = sample()
        q = f.transport([old, old, old], {"a"}, 1)
        alt = f.transport([sample("xyz"), old, old], {"a"}, 1)
        assert_allclose(q["zero"], alt["zero"])
        self.assertFalse(np.allclose(q["causal"], alt["causal"]))
        assert_allclose(q["ema"].reshape(2, 5)[:, 0], 1.75 * old.a.sum(2)[:, 0])
        new = f.transport(
            [old, reindex(old, [2, 0, 1]), reindex(old, [1, 2, 0])], {"a"}, 1
        )
        for key in q:
            assert_allclose(new[key], q[key], atol=1e-12)
        with self.assertRaisesRegex(ValueError, "ambiguous"):
            sample("aba")
        with self.assertRaisesRegex(ValueError, "optional"):
            f.Slice.prices("ab", 10, 10, [9, 7], np.array([[9, 9], [9, 7]]))

    def test_physical_packages(self):
        row, x, prefix, offers = physical_fixture()
        q = f.features(row, x, prefix, offers)
        for k, v in q.items():
            self.assertEqual(v.shape, (11, len(f.NAMES[k])))
            self.assertTrue(np.all(np.isfinite(v)))
            for j in (0, 3, 6):
                root = v[j : j + 3, : v.shape[1] // 2]
                assert_allclose(root[0], root[1])
                assert_allclose(root[1], root[2])
        self.assertFalse(np.allclose(q["raw"][0], q["raw"][1]))
        row["future"] = object()
        row["case"] = object()
        row["candidates"].reverse()
        alt = f.features(row, x, prefix, offers)
        for k in q:
            assert_allclose(q[k], alt[k])
        row["candidates"][0]["physical"]["after"] += 1
        with self.assertRaisesRegex(ValueError, "installation"):
            f.features(row, x, prefix, offers)


if __name__ == "__main__":
    unittest.main()
