"""Small independent controls for hidden-domain completeness and price arithmetic."""

import unittest
from copy import deepcopy
from itertools import combinations, product

from reversals_growth_check import domain, unique, validate, weighted_tree


def sample():
    return {
        "schema": "fixed-ua-cost-v1",
        "source": "fixture",
        "rules": [
            {
                "sites": [0, 1],
                "bound": 2,
                "branches": [
                    {"words": ["AC"], "terms": [0, 0], "minimum": 2},
                    {"words": ["CA"], "terms": [1], "minimum": 1},
                ],
            }
        ],
    }


def reject(data, obs=("AA", "CC")):
    return validate(data, obs, "fixture")


class CheckerTests(unittest.TestCase):
    def test_forced_site_components(self):
        from reversals_growth_partition import forced

        # The two A endpoints need distinct components despite equal states.
        obs = ["AAA", "CAA", "CCA", "CCC", "ACC"]
        got = forced(obs, [0, 1, 2], [2, 1, 1], 0)
        self.assertEqual(len(set(got)), 3)
        self.assertEqual(len(set(got[1:4])), 1)
        self.assertNotEqual(got[0], got[-1])
        with self.assertRaises(ValueError):
            forced(obs, [0, 1, 2], [3, 1, 1], 0)
        merged = forced(["AA", "CC"], [0, 1], [1, 1], 0)
        self.assertNotEqual(*merged)

    def test_domain_and_dependency(self):
        proof = reject(sample())
        self.assertEqual(proof.floors, (1, 1))
        self.assertEqual(proof([0, 0]), [])
        self.assertEqual(proof([5, 6]), [])
        with self.assertRaises(ValueError):
            proof([0, -1])
        with self.assertRaises(ValueError):
            proof([0.0, 0.0])
        with self.assertRaises(ValueError):
            validate(sample(), ("AA", "CC"), "different")
        with self.assertRaises(ValueError):
            reject(sample(), ("AA", "AC", "CC"))
        with self.assertRaises(ValueError):
            reject(sample(), ("AA", "GG"))
        with self.assertRaises(ValueError):
            unique([("x", 1), ("x", 2)])

    def test_malformed(self):
        mutations = [
            lambda q: q.update(sites=[1, 0]),
            lambda q: q.update(sites=[0, 0]),
            lambda q: q.update(sites=[0, 2]),
            lambda q: q.update(bound=3),
            lambda q: q.update(bound=2.0),
            lambda q: q.update(bound=True),
            lambda q: q.update(unknown=3),
            lambda q: q["branches"].pop(),
            lambda q: q["branches"][0].update(words=["AA"]),
            lambda q: q["branches"][0].update(words=["CA"]),
            lambda q: q["branches"][0].update(words=["CA", "CA"]),
            lambda q: q["branches"][0].update(words=["AG"]),
            lambda q: q["branches"][1].update(terms=[False]),
            lambda q: q["branches"][1].update(terms=[2]),
            lambda q: q["branches"][1].update(terms=[1, 1, 1]),
            lambda q: q["branches"][1].update(minimum=2),
            lambda q: q["branches"][1].update(minimum=True),
        ]
        for i, op in enumerate(mutations):
            data = sample()
            op(data["rules"][0])
            with self.subTest(index=i), self.assertRaises(ValueError):
                reject(data)

    def test_full_alphabet(self):
        # Exhaustively insert every DNA word into all disconnected subsets
        # of size two or three on two sites. Compare actual connected graphs.
        words = ["".join(t) for t in product("ACGT", repeat=2)]
        for size in (2, 3):
            for obs in combinations(words, size):
                if weighted_tree(obs, [1, 1]) is not None:
                    continue
                connected = {
                    w
                    for w in words
                    if w not in obs and weighted_tree((*obs, w), [1, 1]) is not None
                }
                self.assertEqual(set(domain(set(obs))), connected)

    def test_joint_minimum(self):
        obs = [
            "".join("AC"[(w >> i) & 1] for i in range(4)) for w in (0, 1, 2, 5, 10, 12)
        ]
        hidden = domain(set(obs))
        row = sample()
        row["rules"][0] = {
            "sites": list(range(4)),
            "bound": 6,
            "branches": [{"words": hidden, "terms": [0, 2, 2, 3], "minimum": 6}],
        }
        self.assertEqual(len(hidden), 4)
        proof = reject(row, obs)
        self.assertEqual(proof([0, 2, 0, 0]), [0])
        self.assertEqual(proof([0, 3, 0, 0]), [])
        self.assertEqual(proof([0, 1, 1, 0]), [])
        for w in hidden:
            self.assertGreaterEqual(weighted_tree([*obs, w], [1, 0, 2, 1]), 6)
        broken = deepcopy(row)
        broken["rules"][0]["branches"][0]["minimum"] += 1
        with self.assertRaises(ValueError):
            reject(broken, obs)


if __name__ == "__main__":
    unittest.main()
