#!/usr/bin/env python3
"""Brute-force A9 pair coverage on all named rooted binary trees through seven tips.

Run python3 -B tests/topology_family/pair_residual_tiny.py
"""

from random import Random

from optimal import check, clades, trees
from pair_residual import survivors


def main():
    rng = Random(17054)
    cases = tested = 0
    for n, trials in enumerate((300, 300, 300, 80, 15), 3):
        masks = [m for m in range(1, (1 << n) - 1) if m.bit_count() > 1]
        resolved = [frozenset(clades(t)[1][:-1]) for t in trees(n)]
        for _ in range(trials):
            # Start with a feasible hierarchy. The pair clauses may eliminate every tree.
            basis = rng.choice(resolved)
            need = set(rng.sample(sorted(basis), rng.randrange(n - 1)))
            ban = set(rng.sample(masks, rng.randrange(min(6, len(masks))))) - basis
            clauses = {frozenset(rng.choice((1, -1)) * m for m in rng.sample(masks, 2))
                       for _ in range(rng.randrange(15))}
            boxes = list(survivors(n, need, ban, clauses))
            counts = [0] * len(boxes)
            cases += 1
            for tree in resolved:
                # Evaluate each literal directly on the tree's set of proper clades.
                allowed = (need <= tree and not ban & tree and
                           all(any((m > 0) == (abs(m) in tree) for m in c) for c in clauses))
                hits = 0
                for i, (required, forbidden, _) in enumerate(boxes):
                    if required <= tree and not forbidden & tree:
                        counts[i] += 1
                        hits += 1
                check(hits == allowed, f"case {cases}, tree {sorted(tree)} has {hits} matches")
                tested += 1
            check(counts == [size for _, _, size in boxes], f"case {cases} has wrong box counts")
    print(f"Verified {cases} cases and {tested} tree memberships")


if __name__ == "__main__":
    main()
