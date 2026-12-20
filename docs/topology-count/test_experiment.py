"""Small graph tests that check every display against both algorithms."""

import json
import random
import unittest
from pathlib import Path

from experiment import fold, overlap_pairs, routes, topologies, validate
from oracle import explicit, inclusion_exclusion


def rectangles(pairs):
    """Two three-tip regions. Each has three cherry choices and a star."""
    tips = {i: i for i in range(6)}
    nodes = {i: () for i in tips}
    choices = []

    def add(*slots):
        v = len(nodes)
        nodes[v] = slots
        return v

    for start in (0, 3):
        a, b, c = start, start + 1, start + 2
        options = [add((a,), (b,), (c,))]
        for i, j, k in ((a, b, c), (a, c, b), (b, c, a)):
            options.append(add((add((i,), (j,)),), (k,)))
        choices.append(options)

    roots = []
    for pair in pairs:
        roots.append(
            add(*(tuple(row[k] for k in subset) for row, subset in zip(choices, pair, strict=True)))
        )
    ua = add(tuple(roots))
    keep = {}
    todo = [ua]
    while todo:
        v = todo.pop()
        if v not in keep:
            keep[v] = nodes[v]
            todo.extend(c for row in keep[v] for c in row)
    return validate(keep, tips)


class Check(unittest.TestCase):
    def compare(self, g):
        t, r = explicit(g)
        self.assertEqual(routes(g), r)
        for rep in [g, fold(g)]:
            self.assertEqual(topologies(rep)[0], t)
            self.assertEqual(inclusion_exclusion(rep), t)
        return t[0], r[0]

    def test_correlated(self):
        # Pooling the slots across the two parents would invent two trees.
        self.assertEqual(self.compare(rectangles([([0], [0]), ([1], [1])])), (2, 2))

    def test_joint_cover(self):
        g = rectangles([([0, 1], [0]), ([0], [0]), ([1], [0])])
        self.assertEqual(self.compare(g), (2, 4))
        self.assertEqual(overlap_pairs(g, topologies(g)[2])["partial_pairs"], 0)

    def test_cross(self):
        g = rectangles([([0, 1], [0]), ([1, 2], [0])])
        self.assertEqual(self.compare(g), (3, 4))
        self.assertEqual(overlap_pairs(g, topologies(g)[2])["partial_pairs"], 1)

    def test_random(self):
        rng = random.Random(137)
        for _ in range(200):
            pairs = [
                [rng.sample(range(4), rng.randint(1, 4)) for _ in range(2)]
                for _ in range(rng.randint(1, 6))
            ]
            self.compare(rectangles(pairs))

    def test_invalid(self):
        for rows in [
            ((0, 1),),
            ((0,), (0, 1)),
            ((0,), (0,), (1,)),
            ((0, 0), (1,)),
            ((0,), (), (1,)),
        ]:
            with self.assertRaises((ValueError, AssertionError)):
                validate({0: (), 1: (), 2: rows, 3: ((2,),)}, {0: 0, 1: 1})

    def test_previous_d9(self):
        path = Path(__file__).resolve().parents[1] / "optimal-topologies/results/d9.json"
        dag = json.loads(path.read_text())
        nodes, tips, targets = {}, {}, []
        for row in dag["nodes"]:
            if "taxon" in row:
                v = len(nodes)
                tips[v] = row["taxon"]
                nodes[v] = ()
                targets.append((v,))
            else:
                ids = []
                for a, b in row["choices"]:
                    v = len(nodes)
                    nodes[v] = (targets[a], targets[b])
                    ids.append(v)
                targets.append(tuple(ids))
        nodes[len(nodes)] = (targets[dag["root"]],)
        self.assertEqual(self.compare(validate(nodes, tips)), (3, 3))


if __name__ == "__main__":
    unittest.main()
