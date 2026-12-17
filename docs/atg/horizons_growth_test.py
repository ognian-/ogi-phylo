"""Small exhaustive geometry and mutation tests for recursive path packing."""

import json
import unittest
from copy import deepcopy
from itertools import combinations, product

import numpy as np
from horizons_growth_hidden import Domain, synchronize
from horizons_growth_transfer import equalities
from horizons_growth_verify import partitions, replay, unique


def edges(seq):
    # The Prüfer code enumerates every labeled tree exactly once.
    left = set(range(len(seq) + 2))
    for k, j in enumerate(seq):
        i = min(left.difference(seq[k:]))
        left.remove(i)
        yield i, j
    yield tuple(sorted(left))


class PackTest(unittest.TestCase):
    def setUp(self):
        # C forces path 4--5 to avoid 0--1. At B, budget two, the
        # latter cannot contain a mutation. That newly established path
        # allows disjointness of two incompatible demands at A.
        self.raw = [[0, 1, 0, 1, 0, 1], [0, 0, 1, 1, 0, 1], [0, 0, 0, 0, 1, 1]]
        self.x = [0, 1, 0]
        self.labels = [self.raw[0], [0, 1, 2, 2, 4, 5], self.raw[2]]
        self.witness = [
            {
                "site": 1,
                "merge": True,
                "paths": [[4, 5], [0, 1]],
                "links": [[4, 5, 0, 1, [[2, 1]]]],
            },
            {
                "site": 0,
                "merge": False,
                "paths": [[0, 1], [2, 3]],
                "links": [[0, 1, 2, 3, [[1, 3]]]],
            },
        ]

    def check_proof(self):
        return replay(self.raw, self.x, self.labels.copy(), self.witness)

    def test_consumed_then_propagated(self):
        self.assertEqual(self.check_proof(), 2)
        with self.assertRaisesRegex(ValueError, "disjointness"):
            replay(self.raw, self.x, self.labels.copy(), self.witness[1:])
        # Each charged demand may be named using arbitrary representatives.
        # The link endpoints supply *different* verified disjoint paths.
        self.witness[-1]["paths"][1] = [0, 1]
        self.assertEqual(self.check_proof(), 2)

    def test_malformed(self):
        for edit in [
            lambda z: z[0].update(site=False),
            lambda z: z[0].update(merge=1),
            lambda z: z[1].update(links=[]),
            lambda z: z[1].update(merge=True),
            lambda z: z[1].update(paths=[[0, 0], [2, 3]]),
            lambda z: z[1].update(links=[[0, 1, 2, 3, [[1, 2]]]]),
            lambda z: z[1].update(links=[[0, 1, 2, 3, [[1, 5]]]]),
            lambda z: z[1].update(links=[[0, 1, 2, 3, [[1, -1]]]]),
            lambda z: z[0].update(links=[[4, 5, 0, 1, [[1, 1]]]]),
            lambda z: z[0].update(links=[[4, 5, 0, 2, [[2, 2]]]]),
            lambda z: z[0].update(links=[[4, 5, 0, 1, []]]),
            lambda z: z[1].update(extra=True),
            lambda z: z.reverse(),
            lambda z: z.clear(),
        ]:
            with self.subTest(line=edit.__code__.co_firstlineno):
                altered = deepcopy(self.witness)
                edit(altered)
                with self.assertRaises(ValueError):
                    replay(self.raw, self.x, self.labels.copy(), altered)
        for x in ([0, 0, 0], [0, 2, 0], [1, 1, 0]):
            with self.assertRaises(ValueError):
                replay(self.raw, x, self.labels.copy(), self.witness)
        with self.assertRaises(ValueError):
            json.loads('{"1": [], "1": []}', object_pairs_hook=unique)

    def test_all_five_vertex_trees_three_states(self):
        # Every target-coordinate changing-edge set is encoded as a bit mask.
        # Test all terminal substitutions inside equal-path classes and
        # the near-capacity merge rule even for three-state characters.
        V = range(5)
        for seq in product(V, repeat=3):
            tree = list(edges(seq))
            root = {0: 0}
            while len(root) < len(V):
                for i, (u, v) in enumerate(tree):
                    if v in root:
                        u, v = v, u
                    if u in root:
                        root[v] = root[u] ^ (1 << i)
            for raw in product(range(3), repeat=5):
                changes = sum((raw[a] != raw[b]) << i for i, (a, b) in enumerate(tree))
                target = [root[i] & changes for i in V]
                payments = {}
                for a, b in combinations(V, 2):
                    mask = target[a] ^ target[b]
                    if raw[a] == raw[b]:
                        # c-1 edges elsewhere force at most one payment here.
                        if (changes & ~mask).bit_count() >= changes.bit_count() - 1:
                            self.assertEqual(mask, 0)
                    else:
                        self.assertNotEqual(mask, 0)
                    u = next(i for i in V if target[i] == target[a])
                    v = next(i for i in V if target[i] == target[b])
                    key = tuple(sorted((u, v)))
                    self.assertEqual(mask, payments.setdefault(key, mask))

    def test_shared_hidden_words(self):
        # The two observed overlap words are 00 and 11. The left hidden
        # options project to 10 or 01. Right requires 10 on assignment zero,
        # and imposes no condition on assignment one.
        seen = [[1, 2, 0, 0], [1, 2, 0, 0], [3, 0, 0, 0]]
        left = Domain((0, 1, 2), 63, {1: 3, 4: 3}, 3)
        right = Domain((0, 1), 15, {1: 1}, 1)
        self.assertEqual(synchronize([left, right], seen), (1, [1, 0]))
        self.assertEqual(left.allowed, {1: 3, 4: 2})
        free = Domain((0, 1), 15, {None: 2}, 2)
        self.assertEqual(synchronize([left, free], seen)[1], [3, 0])
        self.assertEqual(left.allowed, {1: 1, 4: 0})

    def test_profile_cache(self):
        # Several assignments share conditional edges, including a partial
        # byte. Cached and ordinary unions must give identical partitions.
        raw = self.raw
        X = list(map(list, product(range(3), repeat=3)))
        keys = {(0, 1): 0, (1, 2): 0, (0, 1, 2): 0}
        new = equalities(raw, keys, np.asarray(X), set(range(3)))
        for p, q in zip(partitions(raw, keys, X), new, strict=True):
            for s in range(3):
                for a, b in combinations(range(6), 2):
                    self.assertEqual(p[s][a] == p[s][b], q[s][a] == q[s][b])


if __name__ == "__main__":
    unittest.main()
