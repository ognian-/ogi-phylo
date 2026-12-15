"""Price and invariance checks for the E4.2 partner panel."""

import unittest
from itertools import product
from pathlib import Path

import diverge_spectrum as ds
import flow_panel
import geo_panel
import numpy as np
from geo_stars_test import physical_fixture
from numpy.testing import assert_allclose


def amounts(tree_set, bank):
    """Enumerate the choices in each slot without using any bitmask unions."""
    options = {}
    for d in tree_set:
        slots = options.setdefault(d.key, [set() for _ in range(8)])
        for i in range(8):
            slots[i].add((d.bits >> i) & 1)

    def supports(key, z=None):
        data = [set(s) for s in options[key]]
        if z is not None:
            r, s, v = bank.labels[z]
            assert r == key[0]
            data[s].add(v)
        return {
            key[0] * 256 + sum(v << j for j, v in enumerate(bits))
            for bits in product(*data)
        }

    base = set().union(*(supports(k) for k in options))
    return base, supports


def sequence(row, x, prefix, offers):
    bank = ds.Bank(x)
    return [
        ds.stage(bank, s, [prefix[i] for i in s["input"]], offers)
        for s in row["stages"]
    ]


class SpectrumTest(unittest.TestCase):
    def test_explicit_choices(self):
        row, x, prefix, offers = physical_fixture()
        bank = ds.Bank(x)
        s = row["stages"][-1]
        panel = ds.stage(bank, s, prefix, offers)

        def price(group):
            return min(int(bank.prices[i]) for i in group)

        baseline = []
        for a, name in enumerate(ds.sp.ALL):
            base, choices = amounts(prefix + offers[name], bank)
            b = price(base)
            self.assertEqual(panel.costs[a], b)
            for j, (key, z) in enumerate(panel.keys):
                augmented = choices(key, z)
                joint = price(base | augmented)
                near = len([i for i in augmented - base if bank.prices[i] <= joint + 1])
                assert_allclose(
                    panel.data[[1, 3, 4], a, j],
                    [
                        b - joint,
                        price(choices(key)) - price(augmented) - (b - joint),
                        np.log1p(near),
                    ],
                )
            baseline.append([price(base | choices(k, z)) for k, z in panel.keys])
        reverse = np.array(baseline[-1]) - np.array(baseline)
        assert_allclose(panel.data[2], reverse)
        assert_allclose(
            panel.data[0], reverse - (panel.costs[-1] - panel.costs)[:, None]
        )
        assert_allclose(panel.data[:1, -1], 0)

    def test_turnover(self):
        # A reappearing partner must never inherit across an unknown step.
        key = (0, b"0")

        def panel(labels, z):
            data = np.broadcast_to(z, (5, 12, len(labels))).copy()
            return ds.Panel(tuple((key, s) for s in labels), data, np.ones(12))

        seq = [
            panel("ab", [1.0, 4.0]),
            panel("bc", [8.0, 3.0]),
            panel("ca", [7.0, 5.0]),
        ]
        mat, move, turn = ds.histories(seq)
        self.assertEqual(mat.shape, (5, 12, 8))
        assert_allclose(move, 8)
        assert_allclose(turn, 1 + 3 + 8 + 5)
        self.assertAlmostEqual(mat[0, 0, -1], 4 * np.sqrt(2))
        with self.assertRaisesRegex(ValueError, "duplicate"):
            ds.histories([panel("aa", [1, 2])])

    def test_filter(self):
        rng = np.random.default_rng(42)
        response = rng.normal(size=(5, 12, 16))
        response[:, 1] = response[:, 0]
        response[0] = 0
        g, k = ds.kernels(response)
        assert_allclose(k, np.linalg.solve(g + np.eye(12), g), atol=2e-12)
        _, pairs = ds.readout(k, rng.normal(size=12))
        assert_allclose(pairs[0, ::2], 0, atol=1e-12)
        for t, (a, b) in enumerate(zip(*np.triu_indices(12, 1), strict=True)):
            v = np.eye(12)[a] - np.eye(12)[b]
            assert_allclose(pairs[t, ::2], v @ k @ v, atol=2e-12)
        p = np.linalg.qr(rng.normal(size=(16, 16)))[0]
        assert_allclose(ds.kernels(response @ p)[1], k, atol=2e-12)
        perm = rng.permutation(12)
        assert_allclose(
            ds.kernels(response[:, perm])[1], k[:, perm][:, :, perm], atol=2e-12
        )

    def test_alignment(self):
        seq = sequence(*physical_fixture())
        # Two aliases of a common active profile and one of hold.
        for panel in seq:
            panel.data[:, 1, :] = panel.data[:, 0, :]
            panel.data[:, 2, :] = panel.data[:, -1, :]
        unchanged = [p.data.copy() for p in seq]
        perm = ds.permute(seq)
        for before, panel, shifted in zip(unchanged, seq, perm, strict=True):
            assert_allclose(before, panel.data)
            assert_allclose(shifted.data[:, 0, :], shifted.data[:, 1, :])
            assert_allclose(shifted.data[:, 2, :], panel.data[:, -1, :])
        a, m, t = ds.histories(seq)
        pa, pm, pt = ds.histories(perm)
        assert_allclose(np.sum(a**2, axis=-1), np.sum(pa**2, axis=-1))
        assert_allclose(m, pm)
        assert_allclose(t, pt)
        for old, new in zip(seq, perm, strict=True):
            self.assertEqual(old.keys, new.keys)
            assert_allclose(old.data[:, -1], new.data[:, -1])
            for key in {k for k, _ in old.keys}:
                cols = [i for i, (k, _) in enumerate(old.keys) if k == key]
                assert_allclose(
                    np.sort(old.data[:, :, cols]), np.sort(new.data[:, :, cols])
                )

    def test_schema_and_leakage(self):
        row, x, prefix, offers = physical_fixture()
        actual = ds.features(row, x, prefix, offers)
        row["case"] = object()
        row["continuation"] = object()
        for stage in row["stages"]:
            stage["contacts"].reverse()
        row["candidates"].reverse()
        changed = ds.features(row, x, prefix, offers)
        self.assertEqual(set(actual), set(ds.NAMES))
        for k, v in actual.items():
            self.assertEqual(
                v.shape, (66 if k.endswith("distance") else 12, len(ds.NAMES[k]))
            )
            assert_allclose(v, changed[k], atol=1e-12)
        row["candidates"][0]["physical"]["after"] += 1
        with self.assertRaisesRegex(ValueError, "installation"):
            ds.features(row, x, prefix, offers)


def coverage(path):
    rows = []
    for record in flow_panel.records(Path(path)):
        panel = ds.features(*geo_panel.decode(record))
        values = {"uid": record["uid"]}
        for k in ("raw_distance", "distance", "shuffle_distance"):
            nonzero = panel[k][:, ::2] > 1e-8
            if k == "raw_distance":
                distinctive = nonzero.any(1)
            else:
                np.testing.assert_array_equal(nonzero.any(1), distinctive)
            values[k] = int(nonzero.any(1).sum())
            values.update(
                {
                    k + "_" + z: int(v)
                    for z, v in zip(ds.ROLES, nonzero.sum(0), strict=True)
                }
            )
        a = panel["partners"]
        for k in ("enables", "suppresses", "observed_change", "turnover_load"):
            values[k] = int((a[:, ds.NAMES["partners"].index(k)] > 0).sum())
        rows.append(values)
    return geo_panel.tsv(rows)


if __name__ == "__main__":
    unittest.main()
