"""Small exact controls and a prefix-only witness coverage audit."""

import argparse
import hashlib
import json
import sys
import time
import unittest
from itertools import combinations
from pathlib import Path
from unittest.mock import patch

import flow_witness as w
import numpy as np


def triangle(filled=False):
    edges = tuple(combinations("abc", 2))
    return w.Panel(
        tuple("abc"),
        edges,
        (tuple("abc"),) if filled else (),
        {"a": 7, "b": 8, "c": 9},
        dict(zip(edges, (6, 4, 5), strict=True)),
        3,
    )


def actions():
    return {
        i: set(a)
        for i, a in zip(
            w.forecast.IDS,
            ["a", "b", "c", "ab", "ac", "bc", "abc", "", "a", "d", "c"],
            strict=True,
        )
    }


def repeat(panel):
    kernel, spread, far, counts = w.geometry(panel, actions())
    return w.Cache(
        *(np.tile(p, (2, 3) + (1,) * np.ndim(p)) for p in (kernel, spread, far, counts))
    )


def close(x, y):
    np.testing.assert_allclose(x, y, atol=2e-12, rtol=2e-12)


class Checks(unittest.TestCase):
    def test_downward_closure_and_missing(self):
        x = {"groups": [["a", "b", str(i)] for i in range(w.ft.N)]}
        names = {v: k for k, v in w.ft.names(x).items()}
        contacts = [names[0, i, 1] for i in range(3)]
        installed = [names[0, i, 0] for i in range(w.ft.N)]
        root = {
            "root": w.ft.ROOTS[0],
            "B": 10,
            "single": [9, 10, 9],
            "pairs": [[0, 1, 8], [1, 2, 9], [0, 2, 9]],
        }
        stage = {"contacts": contacts, "installed": installed, "roots": [root]}
        # Exact-support buckets in binary order. AC costs 12 if both
        # are forced, 9 allowing bypass, 8 with the third grant.
        costs = [10, 9, 13, 8, 9, 12, 9, 8] + [11] * 248

        def panel():
            with patch.object(w.ft, "scores", return_value=[costs]):
                return w.panels({"stages": [stage] * 3}, x)[0]

        p = panel()
        self.assertEqual((len(p.faces), len(p.edges), p.raw_edges), (1, 3, 2))
        costs[7] = 9
        self.assertEqual((len(panel().faces), len(panel().edges)), (0, 2))
        costs[7] = 8
        root["pairs"].pop()
        self.assertEqual(len(panel().faces), 0)
        root["single"][0] += 1
        with self.assertRaisesRegex(ValueError, "singleton"):
            panel()

    def test_filling_and_clique_control(self):
        cycle = np.array([1.0, -1.0, 1.0])
        for filled, flag in ((False, False), (False, True), (True, False)):
            b1, b2 = w.boundary(triangle(filled), flag)
            g, c, h, r = w.operators(b1, b2)
            close(b1 @ b2, 0)
            for op in (g, c, h):
                close(op @ op, op)
                close(op, op.T)
            close(g @ c, 0)
            close(h @ c, 0)
            close(g + h + c, np.eye(3))
            close(g @ cycle, 0)
            close(c @ cycle, cycle if filled or flag else 0)
            close(h @ cycle, 0 if filled or flag else cycle)
            close((np.eye(3) + (b1.T @ b1 + b2 @ b2.T) / 3) @ r, np.eye(3))
            j, _ = w.probes(triangle(filled), actions(), unweighted=True)
            close(g @ j, j)
            self.assertGreater(
                np.linalg.norm((c + h) @ w.probes(triangle(filled), actions())[0]), 0.1
            )

    def test_gauge(self):
        p = triangle(True)
        b1, b2 = w.boundary(p)
        j, near = w.probes(p, actions())
        f = w.operators(b1, b2)
        rng = np.random.default_rng(42)
        for _ in range(16):
            s = np.diag(rng.choice([-1, 1], 3))[rng.permutation(3)]
            u = w.operators(b1[rng.permutation(3)] @ s.T, -s @ b2)
            close(u, s @ f @ s.T)
            close((s @ j).T @ u @ (s @ j), j.T @ f @ j)
            close(
                (((u @ s) @ j) ** 2 * (1 - abs(s) @ near)).sum(1),
                ((f @ j) ** 2 * ~near).sum(1),
            )

    def test_dense_tensor_and_action_symmetry(self):
        p = triangle(True)
        cache = repeat(p)
        rng = np.random.default_rng(2)
        x = rng.normal(size=(2, 3, 11, 7))
        y = x[0, 1]
        j, _ = w.probes(p, actions())
        yj = np.einsum("ea,ak->eka", j, y).reshape(21, 11)
        for i, op in enumerate(w.operators(*w.boundary(p))):
            close(yj.T @ np.kron(op, np.eye(7)) @ yj, cache.kernel[0, 1, i] * (y @ y.T))
        s = rng.permutation(11)
        perm = w.Cache(
            cache.kernel[..., s, :][..., s],
            cache.spread[..., s],
            cache.far[..., s],
            cache.counts,
        )
        basis = np.linalg.qr(rng.normal(size=(7, 7)))[0]
        transformed = w.readouts(perm, x[:, :, s, :] @ basis)
        for key, value in w.readouts(cache, x).items():
            close(value[:, :, s, :], transformed[key])
            close(value[:, :, 7], 0)
            close(value[:, :, 9], 0)

    def test_isolated(self):
        p = w.Panel(("a",), (), (), {"a": 1}, {}, 0)
        for v in w.skeleton(repeat(p)).values():
            close(v, 0)


def reverse(r):
    stages = []
    for p in r["row"]["stages"]:
        n = len(p["contacts"])
        roots = [
            {
                "root": q["root"],
                "B": q["B"],
                "single": q["single"][::-1],
                "pairs": [[n - 1 - j, n - 1 - i, c] for i, j, c in q["pairs"][::-1]],
            }
            for q in reversed(p["roots"])
        ]
        stages.append(
            {
                "installed": p["installed"],
                "contacts": p["contacts"][::-1],
                "roots": roots,
            }
        )
    candidates = [
        {"id": q["id"], "installed": q["installed"]}
        for q in reversed(r["row"]["candidates"])
    ]
    return {"data": r["data"], "row": {"stages": stages, "candidates": candidates}}


def audit(panel, out):
    content = (panel / "prefix.jsonl").read_bytes()
    pin = hashlib.sha256(content).hexdigest()
    w.check(
        pin
        == json.loads((panel / "manifest.json").read_bytes())["files"]["prefix.jsonl"],
        "prefix pin",
    )
    records = [json.loads(line) for line in content.splitlines()]
    before = time.process_time()
    cache = w.prepare(records)
    elapsed = time.process_time() - before
    rng = np.random.default_rng(8826)
    x = rng.normal(size=(*cache.far.shape[:2], w.forecast.H, 32))
    before = time.process_time()
    for _ in range(15):
        w.readouts(cache, x)
    readtime = time.process_time() - before
    reverse_cache = w.prepare([reverse(r) for r in records])
    for key in vars(cache):
        close(getattr(cache, key), getattr(reverse_cache, key))
    flag = w.prepare(records, flag=True)
    bare = w.prepare(records, unweighted=True)
    key = ("witness", "hodge", "local")
    diag = w.skeleton(cache)[key]
    close(w.skeleton(bare)[key][..., 1:], 0)
    close(diag.sum(-1).sum(-1), cache.counts[..., 8])
    close(cache.counts[..., 5:8].sum(-1), cache.counts[..., 3])
    close(cache.counts[..., :4], flag.counts[..., :4])
    w.check(
        (flag.counts[..., 7] <= cache.counts[..., 7]).all(), "clique filling created H1"
    )
    out.mkdir(parents=True, exist_ok=True)
    summary = {
        "prefix": pin,
        "code": hashlib.sha256(Path(w.__file__).read_bytes()).hexdigest(),
        "founders": len(records),
        "cpu_seconds_prepare": elapsed,
        "cpu_seconds_read15": readtime,
        "counts": [
            "vertices",
            "priced_pairs",
            "full_pairs",
            "edges",
            "faces",
            "gradient",
            "curl",
            "harmonic",
            "nonzero",
        ],
        "stages": cache.counts.sum(0).tolist(),
        "total": cache.counts.sum((0, 1)).tolist(),
        "cliques": flag.counts.sum((0, 1)).tolist(),
        "active": (diag > 1e-10).sum((0, 1, 2)).tolist(),
        "changed_h1": int((flag.counts[..., 7] != cache.counts[..., 7]).sum()),
        "positive_h1": int((cache.counts[..., 7] > 0).sum()),
    }
    result = json.dumps(summary, indent=2) + "\n"
    (out / "summary.json").write_text(result)
    print(result, end="")


if __name__ == "__main__":
    if "--panel" in sys.argv:
        a = argparse.ArgumentParser()
        a.add_argument("--panel", type=Path, required=True)
        a.add_argument("--out", type=Path, required=True)
        opts = a.parse_args()
        audit(opts.panel, opts.out)
    else:
        unittest.main()
