"""Compare conditional window prices with exhaustive, uncompressed Sankoff."""

from functools import cache
from random import Random
from unittest import TestCase

from construct_windows import compress, lower, optimum


@cache
def trees(labels):
    if len(labels) == 1:
        return labels
    return tuple(
        (left, right)
        for mask in range(1, 1 << (len(labels) - 1))
        for left in trees(tuple(k for j, k in enumerate(labels) if (mask >> j) & 1))
        for right in trees(
            tuple(k for j, k in enumerate(labels) if not (mask >> j) & 1)
        )
    )


def sankoff(t, site):
    def up(t):
        if isinstance(t, int):
            return [int(not site[t] & (1 << s)) for s in range(4)]
        x, y = map(up, t)
        costs = [a + b for a, b in zip(x, y, strict=True)]
        return [min(c, 1 + min(costs)) for c in costs]

    return min(up(t))


def data(sites):
    arms = [
        tuple(
            sum(1 << j for j, m in enumerate(column) if m & (1 << s)) for s in range(4)
        )
        for column in zip(*sites, strict=True)
    ]
    return arms, (1 << len(sites)) - 1


class WindowTest(TestCase):
    def test_constants(self):
        sites = [[7, 3, 5, 1], [1, 2, 1, 5], [1, 1, 2, 2], [1, 2, 4, 8]]
        arms, full = data(sites)
        self.assertEqual(compress(arms, full), (*data(sites[2:]), 1))
        self.assertEqual(lower(arms, full), 5)

    def test_all_shapes(self):
        rng = Random(87854016)
        for n in range(3, 7):
            shapes = [(t, n - 1) for t in trees(tuple(range(n - 1)))]
            self.assertEqual(len(shapes), [1, 3, 15, 105][n - 3])
            for _ in range(12):
                sites = [[rng.randrange(1, 16) for _ in range(n)] for _ in range(8)]
                arms, full = data(sites)

                def score(t, sites=sites):
                    return sum(sankoff(t, row) for row in sites)

                expected = min(map(score, shapes))
                independent = sum(
                    min(
                        k.bit_count() - 1
                        for k in range(1, 16)
                        if all(k & v for v in row)
                    )
                    for row in sites
                )
                self.assertEqual(lower(arms, full), independent)
                self.assertLessEqual(independent, expected)
                self.assertEqual(optimum(arms, full, expected), (expected, None))
                best, choice = optimum(arms, full, expected + 1)
                self.assertEqual(best, expected)
                self.assertEqual(score(choice), expected)
