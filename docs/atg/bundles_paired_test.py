"""Independent finite checks for complementary interventions and the cut oracle."""

import json
import unittest
from itertools import product
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory

import numpy as np

from bundles_paired import SEED, assign, ft, menu, record
from bundles_paired_cuts import (
    Pair,
    check_coverage,
    covers,
    rotate,
    sparse,
)
from bundles_paired_debt import interactions, transform
from bundles_paired_native import launch
from foundry_policy_common import (
    Landscape,
    encode_source,
    layout,
    pair_assignment,
    scaffold,
)


def catalog(tree, ids, mask, n):
    """Enumerate all role choices from the top instead of deriving masks."""

    def walk(t, who):
        if isinstance(t, int):
            yield (who << t) if t < n else 0
            return
        roles = (0, 1) if mask >> ids[t] & 1 else (who,)
        for i, j in product(roles, repeat=2):
            for left, right in product(walk(t[0], i), walk(t[1], j)):
                yield left | right

    return set(walk(tree, 0)) | set(walk(tree, 1))


class TestPair(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.x = ft.data(f"literal-{SEED}/test-000")

    def test_antichains(self):
        random = Random(319)
        for n in range(2, 7):
            parts = list(range(n + 1))
            ids = {}
            while len(parts) > 1:
                random.shuffle(parts)
                k = parts.pop(), parts.pop()
                ids[k] = len(ids)
                parts.append(k)
            tree = parts[0]
            paths = [catalog(tree, ids, j, n) for j in range(1 << len(ids))]
            for i in range(1 << n):
                for targets in [[i], [i, (2 * i) % (1 << n), i ^ 1]]:
                    ok = [bool(v.intersection(targets)) for v in paths]
                    check_coverage(covers(tree, ids, targets, n), np.array(ok))

    def test_relative_masks_keep_anchors(self):
        for k, a in [(0, 0), (255, 1), (160, 1), (230, 0)]:
            x = rotate(self.x, k, a)
            for role in [0, 55, 255]:
                self.assertEqual(ft.tree(x, 0, role), ft.tree(self.x, a, k ^ role))

    def test_oracle(self):
        x = rotate(self.x, 137, 1)
        g = Landscape(x)
        s = scaffold(x, g)
        model = Pair(x, s)
        trees, _, free, joint = pair_assignment(x, s, model.stars, "shared")
        self.assertEqual(trees, model.trees)
        masks = np.arange(512)
        debt = model.solve(masks) - model.free
        support = model.support(masks)
        self.assertEqual(model.free, sum(free))
        self.assertEqual(debt[-1], joint - model.free)
        costs = np.array([g.score(layout(s, ft.tree(x, 0, k))) for k in range(256)])
        for targets in [
            [0],
            [1, 21, 36],
            [92, 93],
            np.flatnonzero(costs == costs.min()),
        ]:
            cut, best, mask = sparse(model, targets)
            valid = support[:, targets].any(axis=1)
            check_coverage(cut, valid)
            self.assertEqual(best, debt[valid].min())
            self.assertEqual(debt[mask], best)

    def test_mobius(self):
        coeff = np.array([0, 2, 7, -1, 1, 1, 2, -1])
        values = np.array(
            [sum(coeff[j] for j in range(8) if j & i == j) for i in range(8)]
        )
        np.testing.assert_array_equal(transform(values, -1), coeff)
        np.testing.assert_array_equal(transform(coeff, 1), values)
        self.assertEqual(interactions(values, [3, 5, 6])[-1]["excess"], 0)
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            transform([0, 1, 3], 1)

    def test_files(self):
        x = self.x
        star = ft.tree(x, 0, 0)
        states, price = assign(x, star)
        with TemporaryDirectory() as temp:
            root = Path(temp)
            encode_source(root / "source.pb", x["reference"].encode(), [(star, states)])
            row = {"case": "test-000", "snapshot": str(root), "admission": price}
            a = record(row, root, False)
            b = record(row, root, True)
            self.assertEqual(a[:-1], b[:-1])
            self.assertEqual(a[0][2]["price"], a[0][3]["price"])
            self.assertLessEqual(a[0][3]["admission"], a[0][2]["admission"])
            self.assertEqual(a[5][1]["paths"], 257)
            self.assertEqual(len(menu(x, price, "test-000")), 10)

    def test_launch(self):
        with TemporaryDirectory() as d:
            root = Path(d)
            ref = root / "panel/branches/sample/shared/step0"
            ref.mkdir(parents=True)
            params = [
                "joint",
                "--out",
                "old",
                "--path-work",
                "5000000",
                "--rounds",
                "1",
                "--donor",
                "x",
                "--donor",
                "y",
            ]
            (ref / "solve.json").write_text(json.dumps({"argv": params}))
            for mode, count in [("complement", 1), ("shared", 2)]:
                cmd = launch(root, root, root / "trial", "sample", mode)
                self.assertEqual(cmd.count("--donor"), count)
                self.assertEqual(cmd[cmd.index("--coordinate-donors") + 1], mode)
                self.assertEqual(cmd[cmd.index("--out") + 1], root / "trial/run")
                self.assertNotIn("old", cmd)
                self.assertNotIn("x", cmd)


if __name__ == "__main__":
    unittest.main()
