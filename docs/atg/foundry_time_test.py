"""Small independent checks of incidence, forward forecasts and paid interpretation."""

import unittest
from copy import deepcopy
from itertools import combinations
from runpy import run_path

import frontier_trials as ft
import numpy as np
from construct_spectral_graph import Landscape
from foundry_time import directed, dmd, geometry, incidence, predict
from foundry_time_data import CLOCKS, Physical, stalk
from foundry_time_factors import dual, exact_pairs
from foundry_time_grade import metrics
from foundry_time_scaled import refine
from foundry_time_trace import summarize
from phase_tie_repair import rooted


def item(i):
    cells = np.zeros((3, 6, 4))
    cells[:, :, 0] = 2
    cells[1:, :2, 0] -= i % 2
    cells[2, 2, 1] = i % 3
    cells[2, 2, 3] = i % 3
    return {
        "before": 20,
        "price": 18,
        "raw": [i, 2, 3, 4, 2 + i % 2],
        "z": [2.0, 0, 1, 1, 1, 0, 0, 0],
        "cells": cells.tolist(),
        "new": [2, 1 + i],
        "strict": [10 + i % 2],
        "labels": {
            s: {
                "history": [[i + t, 2, 2, t, 1, t % 2, t % 3, 0] for t in range(5)],
                "target": [i, 1, 1, 0.5, 0.75, 0.9, 1, 2],
            }
            for s in CLOCKS
        },
    }


class Sheaf(unittest.TestCase):
    def test_pair_kernel(self):
        x = np.random.default_rng(77).normal(size=(14, 9))
        pair = np.column_stack(
            [x[:, i] * x[:, j] for i, j in combinations(range(9), 2)]
        )
        gram = exact_pairs(x, x[:7])
        np.testing.assert_allclose(
            gram, 24 * pair @ pair[:7].T / pair.shape[1], atol=1e-12
        )
        self.assertGreaterEqual(np.linalg.eigvalsh(gram[:7]).min(), -1e-10)

    def test_dual(self):
        rng = np.random.default_rng(730)
        x = rng.normal(size=(11, 4))
        w = np.arange(1, 8, dtype=float)
        w /= w.sum()
        y = rng.normal(size=7)
        q = x - w @ x[:7]
        g = q[:7].T @ (w[:, None] * q[:7])
        rhs = q[:7].T @ (w * (y - w @ y))
        coef = np.linalg.solve(g + 0.1 * g.trace() / 4 * np.eye(4), rhs)
        expect = q @ coef + w @ y
        np.testing.assert_allclose(dual(x @ x[:7].T, y, w, 4), expect, atol=1e-12)

    def test_constant_sections(self):
        for size in (1, 2, 4):
            a = [item(i) for i in range(size)]
            b = incidence(a)
            x = np.tile([2.0, 3.0, 1.0, 5.0], 1 + 2 * size)
            np.testing.assert_allclose(b @ x, 0, atol=1e-12)
            self.assertGreaterEqual(np.linalg.eigvalsh(b.T @ b).min(), -1e-10)
            self.assertEqual(np.linalg.matrix_rank(b), 8 * size)

    def test_shared_slots(self):
        a, b = item(1), item(2)
        b["new"] = [99]
        # Four chronology maps to start. New shared clades compare r and n.
        self.assertEqual(incidence([a, b]).shape, (16, 20))
        b["new"] = a["new"]
        op = incidence([a, b])
        self.assertEqual(op.shape, (18, 20))
        np.testing.assert_allclose(op[-2:, -4:], [[1, 1, 0, 0], [1, 0, 1, 0]])
        b["strict"] = a["strict"]
        np.testing.assert_allclose(
            incidence([a, b])[-2:, -4:], [[1, 0, 0, 0], [0, 0, 0, 1]]
        )

    def test_basis_invariance(self):
        x = [item(i) for i in (0, 1, 2, 4)]
        self.assertAlmostEqual(np.linalg.norm(geometry([x[0]])), 0)
        np.testing.assert_allclose(geometry(x[::-1])[::-1], geometry(x), atol=1e-10)
        pair = geometry([x[1], x[1]])
        np.testing.assert_allclose(pair[0], pair[1], atol=1e-10)

    def test_bad_block_summary(self):
        values = {k: "1,2,3,4,5,6" for k in ("block", "deficit", "near", "penalty")}
        self.assertEqual(stalk(values).shape, (6, 4))
        with self.assertRaises(ValueError):
            stalk({**values, "near": "2,2,3,4,5,6"})


class Temporal(unittest.TestCase):
    def test_directed(self):
        h = np.zeros((20, 5, 8))
        h[:, 1:, 4] = 1
        z = np.zeros((1, 8))
        op = directed(h, z).reshape(4, 8)
        np.testing.assert_allclose(op.sum(1), 1)
        self.assertEqual(list(op.argmax(1)), [2] * 4)
        self.assertGreater(op[0, 2], 0.9)
        self.assertTrue((op >= 0).all())

    def test_rank_zero(self):
        h = np.full((10, 5, 8), 3.0)
        z = np.arange(24).reshape(3, 8)
        np.testing.assert_allclose(dmd(h, z), 3.0)

    def test_held_independence(self):
        train = {
            str(i): {"before": 20, "offers": {"p000": item(i), "p001": item(i + 1)}}
            for i in range(8)
        }
        test = {
            "held": {"before": 20, "offers": {"p000": item(2), "p001": item(3)}},
            "empty": {"before": 20, "offers": {}},
        }
        x, y = predict(train, test)
        blinded = deepcopy(test)
        for group in blinded.values():
            for r in group["offers"].values():
                del r["labels"]
        self.assertEqual((x, y), predict(train, blinded))
        self.assertEqual(len([r for r in y if r["parent"] == "ordinary"]), 40)
        self.assertTrue(
            all(
                0 <= r[k] <= 1
                for r in x
                for k in ("p_win", "p_reply", "p_paid", "p_paths", "protect")
            )
        )

    def test_price_and_swaps(self):
        x = ft.data("literal-7719320/test-000")
        g = Physical(x)
        star = rooted(ft.tree(x, 0, 0))
        self.assertEqual(g.price(star), 421)
        self.assertEqual(len(star), 10)
        graph = Landscape(x)
        tree = refine(star, graph.calc)
        self.assertLessEqual(g.price(tree), g.price(star))
        self.assertEqual(g.price(tree), graph.score(tree))
        self.assertEqual(g.swaps(tree), {k: v[0] for k, v in graph.moves(tree).items()})
        oracle = run_path(str(ft.TESTS / "repl.py"))["score_tree"]
        observations = {k: v.encode() for k, v in x["leaves"].items()}
        for shape in (tree, star):
            self.assertEqual(
                g.price(shape), oracle(shape, observations, x["reference"].encode())[0]
            )

    def test_named_response(self):
        a = {"strict": [3, 7, 9], "new": [3, 4], "price": 25, "before": 30}
        ref = [({7}, 21)] * 4
        jobs = [("paid", 25 - i, {i + 2}) for i in range(8)]
        stages = [({3, 7}, 23), ({7}, 21), ({3}, 19), ({4, 9}, 17)]
        row, trace = summarize(a, {7}, ref, {3}, jobs, stages)
        self.assertEqual(row["gain"], 4)
        self.assertEqual(row["protect"], 0.5)
        self.assertEqual(row["p_reply"], 1)
        self.assertEqual(row["outside"], 1)
        self.assertEqual(row["unique"], 1)
        self.assertEqual(sum(r["outside"] for r in trace), 1)

    def test_regret(self):
        actions = [
            (
                {"parent": str(i), "gain": -i, "score": 15},
                {"gain": i, "cap_gain": -i, "price": 18, "work": 1, "score": 15},
            )
            for i in (1, 3)
        ]
        row = metrics(actions)
        self.assertEqual(row["regret"], 2)
        self.assertEqual(row["cap_regret"], 0)
        self.assertEqual(row["abstain_gain"], 0)
        self.assertEqual(row["abstain_regret"], 3)
        self.assertEqual(row["accuracy"], 0)


if __name__ == "__main__":
    unittest.main()
