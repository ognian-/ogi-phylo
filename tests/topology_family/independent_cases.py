#!/usr/bin/env python3
"""Exercise the hierarchy oracle against edge insertion on random tiny inputs."""

import random
from functools import cache

from independent import sankoff, solve
from optimal import check, clades, trees


def brute(n, columns, required):
    """Enumerate all named binary trees before restricting the candidate family."""
    bases = (1, 2, 4, 8)

    @cache
    def score(tree):
        if isinstance(tree, int):
            return [tuple(int(s != col[tree + 1]) for s in bases) for col in columns]
        result = []
        for left, right in zip(score(tree[0]), score(tree[1])):
            costs = [x + y for x, y in zip(left, right)]
            result.append(tuple(min(c + int(base != parent) for base, c in zip(bases, costs))
                                for parent in bases))
        return result

    costs = {}
    for t in trees(n):
        mask, key = clades(t)
        if set(required).issubset(key):
            check(mask == (1 << n) - 1 and key not in costs, "invalid insertion tree")
            costs[key] = sum(row[bases.index(col[0])] for row, col in zip(score(t), columns))
    score.cache_clear()
    return costs


def main():
    rng = random.Random(332764)
    trials = 160
    examined = tied = 0
    for case in range(trials):
        n = 2 + case % 5
        target = rng.choice(trees(n))
        whole, inner = clades(target)
        masks = [clade for clade in inner[:-1] if rng.randrange(3) == 0] + [whole]
        columns = []
        for _ in range(1 + case % 9):
            alphabet = [1, 2, 4, 8][:rng.randint(1, 4)]
            col = bytes(rng.choice(alphabet) for _ in range(n + 1))
            columns.extend([col] * rng.randint(1, 3))
        costs = brute(n, columns, masks)
        examined += len(costs)
        best = min(costs.values())
        expected = {key for key, value in costs.items() if value == best}
        tied += len(expected) > 1
        # Both a tight and a loose feasible upper must preserve exact ties.
        for upper in {best, max(costs.values())}:
            for literal in (False, True):
                actual, winners, _, _ = solve(n, columns, masks, upper, all_sites=literal)
                check((actual, winners) == (best, expected), f"independent chart mismatch in case {case}")
                sankoff(n, columns, masks, winners, actual)
    print(f"{trials} hierarchies matched edge insertion ({examined} refinements, {tied} cases with ties)")


if __name__ == "__main__":
    main()
