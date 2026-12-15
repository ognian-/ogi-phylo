"""E3 spatial operators. Tests require no archived files or held labels."""

import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

import flow_panel
import flow_spatial as sp
import geo_stars_test as oracle
import numpy as np
from numpy.testing import assert_allclose


def fixture():
    row, x, prefix, offers = oracle.physical_fixture()
    labels = {}

    def emit(tag, trees):
        paths = []
        for i, v in enumerate(trees):
            k = f"{tag}/{i}"
            labels[k] = [None, v.r, v.bits, v.genome.hex(), [], v.cost]
            paths.append(k)
        return paths

    row["prefix"] = emit("p", prefix)
    for item in row["candidates"]:
        item["paths"] = emit(item["id"], offers[item["id"]])
    return {"row": row, "data": x, "literals": labels}


def permutation(stage, p):
    z = deepcopy(stage)
    z["contacts"] = [stage["contacts"][i] for i in p]
    inverse = np.argsort(p)
    for root in z["roots"]:
        root["single"] = [root["single"][i] for i in p]
        root["pairs"] = [
            [*sorted((inverse[a], inverse[b])), v] for a, b, v in root["pairs"]
        ]
    return z


def price():
    # The first contact alone saves two, the second is flat and the
    # last saves one. A rival one point cheaper hides part of each.
    return SimpleNamespace(
        gain=np.array([2, 0, 1.0]),
        visible=np.array([1.0, 0, 0]),
        interaction=np.array([[0, 1, -1], [1, 0, 3], [-1, 3, 0.0]]),
    )


class SpatialTest(unittest.TestCase):
    def test_sheaf(self):
        y = price()
        target = np.array([[1, 1, 0], [1, 1, 0], [1, 0, 0]], bool)
        q = sp._sheaf(y, target, np.array([True, False, True]), False)
        self.assertEqual(q.inputs[0].sum(), 4)
        self.assertEqual(q.inputs[1].sum(), 2)
        # Reconstruct the restriction on every measured pair directly
        # from a joint price. Each endpoint yields the same number.
        prices = np.array([[2, 3, 2], [3, 0, 4], [2, 4, 1]])
        b = []
        for i, j in [(0, 1), (0, 2), (1, 2)]:
            v = np.zeros(9)
            d = prices[i, j] - prices[i, i] - prices[j, j]
            v[4 * i] = 1
            v[4 * j] = -1
            v[i * 3 + j] = np.sign(d)
            v[j * 3 + i] = -np.sign(d)
            b.append(v * np.sqrt((1 + abs(d)) / 2))
        b = np.array(b)
        assert_allclose(b @ q.loads[:, 0], 0, atol=1e-12)
        scale = np.median(np.linalg.eigvalsh(b @ b.T))
        ref = np.linalg.inv(np.eye(9) + (b.T @ b) / scale)
        assert_allclose(q.filters["resolvent"], ref, atol=1e-12)
        for f in q.filters.values():
            assert_allclose(f @ q.loads[:, 0], q.loads[:, 0], atol=1e-12)

    def test_both_sheets(self):
        g = np.array([[0, 1, 0, 0], [0, 0, -1, 0], [0, 0, 0, 1], [0, 0, 0, 0]], np.int8)
        stages = [oracle.snapshot(range(4), g), oracle.snapshot((), np.empty((0, 0)))]
        arcs = [g, np.empty((0, 0))]
        system = sp.geo_stars.assemble(stages, arcs)
        h, r, c, _, deck = oracle.dense_oracle(system, stages, arcs)
        ev = np.linalg.eigvalsh(h)
        scale = np.median(ev[ev > 1e-10])
        _, _, _, local, glued = sp._stars(4, g.tobytes())
        assert_allclose(
            local,
            deck.T @ r.T @ np.linalg.inv(np.eye(len(h)) + h / scale) @ r @ deck,
            atol=1e-12,
        )
        assert_allclose(
            glued, deck.T @ np.linalg.inv(np.eye(len(c)) + c / scale) @ deck, atol=1e-12
        )
        self.assertEqual(local[0, -1], 0)
        self.assertGreater(abs(glued[0, -1]), 1e-5)

    def test_orientation_gauge_and_split(self):
        target = np.array([[1, 1, 0], [0, 0, 1], [0, 1, 1]], bool)
        for build in (sp._sheaf, sp._star):
            p = build(price(), target, np.array([True, False, True]), False)
            d = np.where(np.arange(p.inputs.shape[1]) % 2, 1, -1)
            flipped = sp.Ports(
                p.inputs * d,
                p.outputs * d,
                p.local,
                p.loads * d[:, None],
                {k: o * np.outer(d, d) for k, o in p.filters.items()},
            )
            raw = sp.compress([p], target.sum(1))
            other = sp.compress([flipped], target.sum(1))
            for k in raw:
                for a, b in zip(raw[k], other[k], strict=True):
                    assert_allclose(a, b, atol=1e-12)
            for k, f in p.filters.items():
                a, c = raw[k, "local"]
                b, d = raw[k, "transfer"]
                y = sp.normalize(p.inputs) @ f
                assert_allclose(c + d, y @ sp.normalize(p.outputs).T, atol=1e-12)
                assert_allclose(a[:, 2] + b[:, 0], (y**2).sum(1), atol=1e-12)
                assert_allclose(np.diag(d), 0, atol=1e-12)

    def test_permutation_and_skeleton(self):
        stages, marks, together = sp._context(fixture())
        stage = stages[-1]
        rng = np.random.default_rng(945)
        reordered = permutation(stage, rng.permutation(len(stage["contacts"])))
        all_flat = deepcopy(stage)
        for p in all_flat["roots"]:
            p["single"] = [p["B"] if s is not None else None for s in p["single"]]
            p["pairs"] = [[a, b, p["B"]] for a, b, _ in p["pairs"]]
        for control in (False, True):
            q = sp._stage(stage, marks, together, control)
            r = sp._stage(reordered, marks, together, control)
            baseline = sp._stage(all_flat, marks, together, control)
            for k in q:
                for a, b, z in zip(q[k], r[k], baseline[k], strict=True):
                    assert_allclose(a, b, atol=2e-12)
                    if control:
                        assert_allclose(a, z, atol=2e-12)
                if not control and k[0] == "star":
                    assert_allclose(baseline[k][1], 0)

    def test_explicit_readout(self):
        rec = fixture()
        cache = sp.prepare([rec])
        rng = np.random.default_rng(234)
        x = rng.normal(size=(1, 3, 11, 7))
        rotation = np.linalg.qr(rng.normal(size=(7, 7)))[0]
        for control in (False, True):
            values = sp.readouts(cache, x, skeleton=control)
            rotated = sp.readouts(cache, x @ rotation, skeleton=control)
            self.assertEqual(len(values), 8)
            for key, arr in values.items():
                self.assertEqual(arr.shape, (1, 3, 11, 8))
                assert_allclose(arr, rotated[key], atol=1e-11)
                h = cache[control, *key][1]
                mixed = h @ x
                ref = np.stack(
                    (
                        (x * x).sum(-1) * (h * h).sum(-1),
                        (x * mixed).sum(-1),
                        (mixed * mixed).sum(-1),
                        (
                            abs(h)
                            * ((x[..., None, :, :] - x[..., None, :]) ** 2).sum(-1)
                        ).sum(-1),
                    ),
                    -1,
                )
                assert_allclose(arr[..., 4:], ref, atol=1e-12)
        with self.assertRaises(ValueError):
            sp.readouts(cache, x[:, :2])


def coverage(archive):
    """Audit the offer coupling matrices before introducing selected views."""
    cache = sp.prepare(flow_panel.records(Path(archive)))
    rows = []
    for control in (False, True):
        for context in ("local", "transfer"):
            for family, keys in sp.FAMILIES.items():
                b, e = (cache[control, family, k, context][1] for k in keys)
                change = np.max(abs(b - e), axis=-1) > 1e-10
                active = np.max(abs(b), axis=-1) > 1e-10
                for t in range(3):
                    rows.append(
                        {
                            "skeleton": int(control),
                            "readout": context,
                            "carrier": family,
                            "prefix": t,
                            "offers": change[:, t].size,
                            "active_first": int(active[:, t].sum()),
                            "changed": int(change[:, t].sum()),
                            "founders": int(change[:, t].any(axis=1).sum()),
                        }
                    )
    return sp.geo_panel.tsv(rows)


if __name__ == "__main__":
    unittest.main()
