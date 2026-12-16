"""Small full-neighborhood tests against direct rewiring and Sankoff DP."""

import random
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np
from shift_spr import MOVE_FIELDS, apply_move, compile_driver, rows
from shift_spr_barrier import fingerprint


def tree(n, rng):
    # Grow a random unrooted tree by inserting each leaf on an existing edge.
    edges = [(n, i) for i in range(3)]
    for i in range(3, n):
        a, b = edges.pop(rng.randrange(len(edges)))
        edges.extend([(n + i - 2, j) for j in (a, b, i)])
    graph = [[] for _ in range(2 * n - 2)]
    for a, b in edges:
        graph[a].append(b)
        graph[b].append(a)
    for row in graph:
        rng.shuffle(row)
    return graph


def neighbors(g, n):
    # Cut an oriented branch, suppress its old degree-two parent, and
    # enumerate all edges in the residual tree. Duplicates are retained.
    for p in range(n, len(g)):
        for s in g[p]:
            edges = [set(v) for v in g]
            a, b = (j for j in g[p] if j != s)
            for u, v in ((a, b), (b, a)):
                edges[u].remove(p)
                edges[u].add(v)
            edges[p] = {s}
            visit = [(a, None)]
            while visit:
                x, last = visit.pop()
                for y in edges[x]:
                    if y == last:
                        continue
                    visit.append((y, x))
                    if {x, y} == {a, b}:
                        continue
                    result = [row.copy() for row in edges]
                    result[x].remove(y)
                    result[y].remove(x)
                    result[p].update((x, y))
                    result[x].add(p)
                    result[y].add(p)
                    yield [list(v) for v in result]


def sankoff(g, basis):
    # Four prices at every internal vertex. Leaf zero fixes the reference.
    def visit(v, parent):
        if v < len(basis):
            return np.where(basis[v, :, None] == np.arange(4), 0, 100)
        table = [visit(w, v) for w in g[v] if w != parent]
        return sum(np.minimum(t, t.min(axis=1, keepdims=True) + 1) for t in table)

    root = visit(g[0][0], 0)
    return int((root + (basis[0, :, None] != np.arange(4))).min(axis=1).sum())


def wire(g, x):
    n, sites = x.shape
    lines = [f"{n} {sites} {sankoff(g, x) + 11} 11"]
    lines.extend("".join("ACGT"[v] for v in row) for row in x)
    lines.extend(" ".join(map(str, row + [-1] * (3 - len(row)))) for row in g)
    return ("\n".join(lines) + "\n").encode()


class Neighborhood(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.exe = Path(cls.tmp.name) / "spr"
        compile_driver(cls.exe)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_exact(self):
        rng = random.Random(3107)
        random_sites = np.random.default_rng(1285)
        for n in range(4, 10):
            for sites in (1, 63, 64, 65, 129):
                g = tree(n, rng)
                x = random_sites.integers(0, 4, (n, sites))
                data = wire(g, x)
                answers = {}
                for candidate in neighbors(g, n):
                    k = fingerprint(candidate, n)
                    if k not in answers:
                        answers[k] = sankoff(candidate, x) + 11
                self.assertEqual(len(answers), 2 * (n - 3) * (2 * n - 7))
                self.assertNotIn(fingerprint(g, n), answers)
                raw = subprocess.check_output([self.exe, "0", "oracle"], input=data)
                found = set()
                for line in raw.splitlines():
                    tag, *parts = line.split()
                    if tag == b"raw":
                        m = dict(zip(MOVE_FIELDS, map(int, parts), strict=True))
                        k = fingerprint(apply_move(g, m), n)
                        self.assertNotIn(k, found)
                        self.assertEqual(answers[k], m["score"])
                        found.add(k)
                self.assertEqual(found, set(answers))
                scan = subprocess.check_output([self.exe, "0"], input=data)
                (entry,) = rows("test", scan)
                start = entry["start"]
                self.assertEqual(entry["best_score"], min(start, min(answers.values())))
                self.assertEqual(
                    entry["improved"], sum(v < start for v in answers.values())
                )
                self.assertEqual(
                    entry["neutral"], sum(v == start for v in answers.values())
                )

    def test_two_steps(self):
        rng = random.Random(3108)
        random_sites = np.random.default_rng(9940)
        for n in range(4, 8):
            g = tree(n, rng)
            x = random_sites.integers(0, 4, (n, 65))
            data = wire(g, x)
            raw = subprocess.check_output([self.exe, "1000", "full"], input=data)
            scans = list(rows("test", raw))
            self.assertEqual(len(scans) - 1, scans[0]["cases"])
            for r in scans[1:]:
                changed = apply_move(g, r)
                self.assertEqual(r["start"], sankoff(changed, x) + 11)
                best = min(sankoff(v, x) + 11 for v in neighbors(changed, n))
                self.assertEqual(r["best_score"], min(best, r["start"]))


if __name__ == "__main__":
    unittest.main()
