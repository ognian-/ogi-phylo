"""Small independent checks for the finite source and attachment operators."""

import unittest
from itertools import product
from pathlib import Path
from random import Random
from subprocess import run
from tempfile import TemporaryDirectory

from alternatives_signal import encode_source
from cursors_signal import Forest, catalogue, cuts, gains
from cursors_signal_attach import scan


def merge(x, y):
    p, q = x[0], y[0]
    return (p & q or p | q, x[1] + y[1] + int(not p & q))


def mask(x):
    return tuple((x >> i) & 1 for i in range(4))


def walk(t):
    yield t
    if isinstance(t, tuple):
        for c in t:
            yield from walk(c)


def replace(t, old, new):
    if t == old:
        return new
    if isinstance(t, tuple):
        return tuple(replace(c, old, new) for c in t)
    return t


def regrafts(t):
    for p in walk(t):
        if isinstance(p, tuple):
            for cut, sibling in (p, p[::-1]):
                remaining = replace(t, p, sibling)
                for edge in walk(remaining):
                    if edge != sibling:
                        yield replace(remaining, edge, (edge, cut))


def cost(t, seqs):
    def site(u, i):
        if isinstance(u, str):
            return 1 << seqs[u][i], 0
        return merge(*(site(v, i) for v in u))

    return sum(merge((1, 0), site(t, k))[1] for k in range(len(seqs["a"])))


def fixture(path, length):
    rng = Random(82)
    sequences = {k: [rng.randrange(4) for _ in range(length)] for k in "abcdefgh"}
    options = [
        ((("a", "b"), "c"), (("d", "e"), ("f", ("g", "h")))),
        (("a", ("c", "b")), (("d", "e"), ("f", ("g", "h")))),
        (("f", "b"), ("g", "h"), "c", ("a", ("d", "e"))),
    ]
    supplied = []
    for t in options + [options[0]]:
        states = dict(sequences)
        for u in walk(t):
            if isinstance(u, tuple):
                states[u] = [rng.randrange(4) for _ in range(length)]
        supplied.append((t, states))
    encode_source(path / "source.pb", b"A" * length, supplied)
    encode_source(path / "witness.pb", b"A" * length, supplied[:1])
    return sequences


class LocalTests(unittest.TestCase):
    def test_quartet(self):
        for masks in product(range(1, 16), repeat=4):
            a, b, c, d = [(i, 0) for i in masks]
            center = merge(merge(a, b), merge(c, d))[1]
            first = merge(merge(a, c), merge(b, d))[1]
            second = merge(merge(a, d), merge(b, c))[1]
            self.assertEqual(
                gains(*map(mask, masks)), (center - first, center - second)
            )

    def test_paths(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            seqs = fixture(folder, 72)
            for fan in (False, True):
                g = Forest(folder, fan)
                raw = catalogue(g, "prefix", 128, fan)
                self.assertEqual(len(raw), 4)
                for rule in ("assigned", "near"):

                    def key(r, rule=rule):
                        return r[:2] if rule == "assigned" else r[1::-1]

                    expected = sorted(raw, key=key)
                    unique = {}
                    for row in expected:
                        unique.setdefault(row[2], row)
                    self.assertEqual(len(unique), 3)
                    for k in range(1, 5):
                        self.assertEqual(catalogue(g, rule, k, fan), expected[:k])
                        self.assertEqual(
                            catalogue(g, rule, k, fan, True), list(unique.values())[:k]
                        )
                if not fan:
                    self.assertEqual(len(cuts(g, 128)), 3)
                for _, _, t in raw:
                    baseline = cost(g.display(t), seqs)
                    self.assertEqual(g.score(t), baseline)
                    for pos in g.positions(t):
                        x, y, z, exterior, _, _ = pos
                        prices = gains(g.msg(x), g.msg(y), g.msg(z), exterior)
                        for j, diff in enumerate(prices):
                            actual = cost(g.display(g.swap(pos, j)), seqs)
                            self.assertEqual(baseline - actual, diff)

    def test_regrafts(self):
        with TemporaryDirectory() as work:
            folder = Path(work)
            exe = folder / "test"
            src = Path(__file__).with_name("cursors_signal_spr.cpp")
            run(["g++", "-std=c++20", "-O2", src, "-o", exe], check=True)
            for length in (1, 67, 129):
                seqs = fixture(folder, length)
                g = Forest(folder)
                trees = [r[2] for r in catalogue(g, "near", 4, unique=True)]
                rows, _, _ = scan(exe, g, trees, 1, 8, folder / str(length), False)
                for row, t in zip(rows, trees, strict=True):
                    alternatives = [cost(v, seqs) for v in regrafts(g.display(t))]
                    baseline = g.score(t)
                    self.assertEqual(row["best"], min(baseline, min(alternatives)))
                    self.assertEqual(row["queries"], len(alternatives))
                    self.assertEqual(
                        row["strict"], sum(c < baseline for c in alternatives)
                    )
                    self.assertEqual(row["ties"], alternatives.count(baseline))


if __name__ == "__main__":
    unittest.main()
