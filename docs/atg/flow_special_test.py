"""Orthogonal and indexing equivariances, exact barcodes and prefix coverage."""

import hashlib
import json
import sys
import unittest
from pathlib import Path

import flow_special as f
import flow_zigzag as z
import geometry_design as design
import numpy as np
from geo_stars_test import physical_fixture
from numpy.testing import assert_allclose


def complex_from(g):
    vertices = frozenset(np.nonzero(np.diagonal(g))[0].tolist())
    edges = frozenset(zip(*[q.tolist() for q in np.nonzero(np.triu(g, 1))]))
    return z.Complex(vertices, edges, frozenset())


def generic(g):
    bars = z.barcode([complex_from(s) for s in g])
    assert not bars[1].get((1, 4), 0) and not bars[1].get((3, 4), 0)
    return [
        h.get((i, 4), 0)
        for h, indices in zip(bars, (range(5), (0, 2, 4)))
        for i in indices
    ]


class Checks(unittest.TestCase):
    def test_graph_ages(self):
        rng = np.random.default_rng(42)
        g = rng.random((500, 3, 7, 7)) < 0.2
        g |= g.swapaxes(-1, -2)
        nodes = rng.random((500, 3, 7)) < 0.72
        g &= nodes[..., None] & nodes[..., None, :]
        g[..., np.arange(7), np.arange(7)] = nodes
        np.testing.assert_array_equal(f.ages(g), [generic(gs) for gs in g])
        # A merger splitting again produces a new bar in the intersection.
        split = np.eye(2, dtype=bool)
        merged = np.ones_like(split)
        self.assertEqual(
            f.ages(np.array([split, merged, split])).tolist(), [1, 0, 0, 1, 0, 0, 0, 0]
        )
        self.assertEqual(
            f.ages(np.array([merged, ~merged, merged])).tolist(),
            [0, 0, 0, 0, 1, 0, 0, 0],
        )

    def test_invariances(self):
        row = physical_fixture()[0]
        c = f.prepare([{"row": row}])
        rng = np.random.default_rng(21)
        x = rng.normal(size=(1, 3, len(f.IDS), 8))
        ref = f.readouts(c, x)
        registered = [r for r in design.rows() if r[1] in ("flow", "zigzag")]
        self.assertEqual(len(registered), 90)
        self.assertEqual(set(ref), {r[1:4] for r in registered})
        row["candidates"].reverse()
        row["future"] = object()
        for stage in row["stages"]:
            stage["roots"].reverse()
        prep = f.prepare([{"row": row}])
        node = rng.permutation(c.present.shape[-1])
        act = rng.permutation(len(f.IDS))
        shuffled = f.Cache(
            c.present[:, :, node],
            c.edges[:, :, node, :][:, :, :, node],
            c.gain[:, :, node],
            c.visible[:, :, node],
            c.bundle[:, act, :][:, :, node],
        )
        gauge = np.linalg.qr(rng.normal(size=(8, 8)))[0]
        pred = f.readouts(shuffled, x[:, :, act] @ gauge + 0.75)
        identity = f.readouts(prep, x)
        # A different final innovation cannot change earlier flow.
        y = x.copy()
        y[:, 2] *= 200
        other = f.readouts(c, y)
        for k, v in ref.items():
            self.assertEqual(v.shape, (1, 11, 8))
            assert_allclose(v, identity[k], atol=1e-12)
            assert_allclose(v[:, act], pred[k], atol=1e-12)
            if k[0] == "flow":
                assert_allclose(v[:, :, :4], other[k][:, :, :4], atol=1e-12)
            for i in (0, 3, 6):
                assert_allclose(v[:, i], v[:, i + 1])
                assert_allclose(v[:, i], v[:, i + 2])

    def test_reference_solve(self):
        c = f.prepare([{"row": physical_fixture()[0]}])
        n = c.present.shape[-1]
        x = np.random.default_rng(19).normal(size=(1, 3, len(f.IDS), 8))
        w, t = f.weights(c, x)
        got = f.flow(c, w, t)
        j = c.bundle[0].T / np.sqrt(c.bundle[0].sum(-1))
        lhs = np.zeros((3 * n, 3 * n))
        rhs = np.empty((3 * n, len(f.IDS)))
        for s in range(3):
            block = slice(s * n, (s + 1) * n)
            a = w[0, s]
            m = np.eye(n) - 0.5 * np.diag((1 + abs(a).sum(1)) ** -0.5) @ a @ np.diag(
                (1 + abs(a).sum(0)) ** -0.5
            )
            lhs[block, block] = m
            if s:
                lhs[block, slice((s - 1) * n, s * n)] = -0.5 * np.diag(t[0, s - 1])
            rhs[block] = (np.eye(n) + a) @ (c.present[0, s, :, None] * j)
        total = np.linalg.solve(lhs, rhs)

        def project(s, response):
            return np.stack(
                (
                    (response * j).sum(0),
                    np.linalg.norm(response, axis=0),
                    c.gain[0, s] @ response,
                    c.visible[0, s] @ response,
                ),
                axis=-1,
            )

        for s in (1, 2):
            block = slice(s * n, (s + 1) * n)
            first = slice((s - 1) * n, s * n)
            here = lhs[block, block]
            current = np.linalg.solve(here, rhs[block])
            old = total[block] - current
            p = t[0, s - 1, :, None]
            first_flow = p * np.linalg.solve(lhs[first, first], (p > 0) * j)
            second_flow = (p > 0) * np.linalg.solve(here, p * j)
            for op, kind, v in (
                ("squares", "transport", first_flow),
                ("squares", "defect", first_flow - second_flow),
                ("causal", "transport", old),
                ("causal", "defect", current - old),
            ):
                assert_allclose(
                    got["flow", op, kind][0, :, 4 * (s - 1) : 4 * s],
                    project(s, v),
                    atol=1e-12,
                )
        constant = np.repeat(w[:, 2:], 3, axis=1)
        q = f.flow(c, constant, np.ones_like(t))
        assert_allclose(q["flow", "squares", "defect"], 0, atol=1e-12)


def coverage(folder):
    """Report label-free changes vs no attenuation and complete-case controls."""
    import flow_predict as fp

    source = (folder / "prefix.jsonl").read_bytes()
    records = [json.loads(line) for line in source.splitlines()]
    train = sum(rec["role"] == "train" for rec in records)
    assert [r["role"] for r in records] == ["train"] * train + ["test"] * (
        len(records) - train
    )
    c = f.prepare(records)
    views = {}
    for channel, key in zip(design.CHANNELS, fp.VIEWS, strict=True):
        module, name = key.split(".")
        info = json.loads((folder / (module + ".json")).read_bytes())
        assert info["prefix"] == hashlib.sha256(source).hexdigest()
        path = folder / (module + ".npz")
        assert info["digest"] == hashlib.sha256(path.read_bytes()).hexdigest()
        with np.load(path, allow_pickle=False) as dat:
            x = dat[name]
        views[channel] = fp.standardize(x, train) / np.sqrt(x.shape[-1])
    raw = f.zigzag(c, c.edges)
    active = np.triu(c.edges != 0, 1)
    common = c.present.all(1, keepdims=True)
    mask = c._replace(present=c.present & common)
    print(
        "founders",
        len(records),
        "training",
        train,
        "actions",
        len(records) * len(f.IDS),
        "interactions",
        int(active.sum()),
        "links",
        int((c.present[:, 1:] & c.present[:, :-1]).sum()),
    )
    print(
        "views\tattenuated\tweakened_links\tpruned\tage_change\tdeletion_change\tage_common_delta\tdeletion_common_delta"
    )
    labels = sorted({r[0] for r in design.rows() if r[1] == "flow"})
    for label in labels:
        w, t = f.weights(
            c, np.concatenate([views[key] for key in label.split("+")], -1)
        )
        full = f.zigzag(c, w)
        stable = f.zigzag(mask, w * common[..., None] * common[..., None, :])
        change = [
            int((v != ctl[k]).any(-1).sum())
            for ctl in (raw, stable)
            for k, v in full.items()
        ]
        edges = np.maximum(abs(w), abs(w.swapaxes(-1, -2)))
        assert all(np.isfinite(v).all() for v in f.flow(c, w, t).values())
        print(
            label,
            int((active & (abs(w - c.edges) > 1e-10)).sum()),
            int(((t > 0) & (t < 1 - 1e-10)).sum()),
            int((active & (edges < 0.75 - 1e-12)).sum()),
            *change,
            sep="\t",
        )


if __name__ == "__main__":
    if len(sys.argv) == 2 and Path(sys.argv[1]).is_dir():
        coverage(Path(sys.argv[1]))
    else:
        unittest.main()
