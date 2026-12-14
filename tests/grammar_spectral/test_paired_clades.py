"""Check donor reductions against exhaustive weighted small parent problems."""

import sys
import unittest
from itertools import product
from pathlib import Path
from random import Random

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "docs" / "atg"))
from paired_clades import reduce_pool, stabilize

BASES = (1, 2, 4, 8)


def conditional_costs(pools, ref, weights):
    """Minimize over complete child choices, then over each parent base."""
    outside = list(product(BASES, repeat=len(ref)))
    best = [float("inf")] * len(outside)
    for choice in product(*pools):
        inside = sum(c for _, c, _ in choice)
        masks = [dict(r) for r, _, _ in choice]
        tables = []
        for i, default in enumerate(ref):
            votes = [sum(not (b & row.get(i, default)) for row in masks) for b in BASES]
            tables.append(
                {
                    x: weights[i]
                    * min(loss + (x != b) for b, loss in zip(BASES, votes, strict=True))
                    for x in BASES
                }
            )
        for j, parent in enumerate(outside):
            best[j] = min(
                best[j], inside + sum(tables[i][b] for i, b in enumerate(parent))
            )
    return best


class PairedClades(unittest.TestCase):
    def test_pools_preserve_every_parent_price(self):
        rng = Random(2301)
        pruned = forced = 0
        for trial in range(120):
            ref = tuple(rng.choice(BASES) for _ in range(2))
            weights = {i: rng.randint(1, 5) for i in range(len(ref))}
            pools, kept = [], []
            for _ in range(rng.randint(2, 5)):
                rows = {}
                for j in range(rng.randint(1, 3)):
                    masks = [
                        rng.randint(1, 15) if rng.random() < 0.6 else b for b in ref
                    ]
                    row = tuple((i, m) for i, m in enumerate(masks) if m != ref[i])
                    rows[row] = rng.randrange(5), j
                survivors = reduce_pool(rows, ref, weights)
                pools.append([(row, *value) for row, value in rows.items()])
                kept.append([(row, *value) for row, value in survivors.items()])
                pruned += len(rows) - len(survivors)
            result = stabilize(kept, ref, weights)
            forced += sum(map(len, kept)) - sum(map(len, result))
            self.assertEqual(
                conditional_costs(result, ref, weights),
                conditional_costs(pools, ref, weights),
                trial,
            )
        self.assertGreater(pruned, 0)
        self.assertGreater(forced, 0)

    def test_tied_votes_keep_both_joint_choices(self):
        # Sign of the first child's preference depends on the second child.
        a = ((), 0, 0)
        b = (((0, 2),), 0, 1)
        pools = [[a, b], [a, b]]
        self.assertEqual(stabilize(pools, [1], {0: 3}), pools)
        self.assertEqual(conditional_costs(pools, [1], {0: 3}), [0, 0, 3, 3])
