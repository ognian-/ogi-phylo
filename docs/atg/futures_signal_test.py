"""Small independent three-edit check with all physical edge deletions."""

import os
import unittest
from collections import Counter
from functools import cache
from pathlib import Path
from random import Random
from subprocess import run
from tempfile import TemporaryDirectory

from turns_signal_test import reconnect


def canon(t):
    if isinstance(t, str):
        return t
    a, b = map(canon, t)
    return (a, b) if repr(a) < repr(b) else (b, a)


def make(length, seed):
    leaves = "abcde"
    root = canon(((("a", "c"), "b"), ("d", "e")))
    rng = Random(seed)
    dna = {z: tuple(rng.randrange(4) for _ in range(length)) for z in leaves}
    dna["#"] = (0,) * length

    @cache
    def next_steps(t):
        return [canon(x) for x, _ in reconnect(t)]

    @cache
    def states(t):
        edges = []

        def walk(v):
            if isinstance(v, str):
                return
            for z in v:
                edges.append((v, z))
                walk(z)

        walk(t)
        edges.append(("#", t))
        adj = {v: [] for pair in edges for v in pair}
        for v, z in edges:
            adj[v].append(z)
            adj[z].append(v)

        @cache
        def inside(v, prev):
            if isinstance(v, str):
                return [(1 << i, 0) for i in dna[v]]
            x, y = [inside(z, v) for z in adj[v] if z != prev]
            return [
                (a & b or a | b, p + q + int(not a & b))
                for (a, p), (b, q) in zip(x, y, strict=True)
            ]

        clashes = []
        price = None
        for v, z in edges:
            values = tuple(
                (p + q, int(not a & b))
                for (a, p), (b, q) in zip(inside(v, z), inside(z, v), strict=True)
            )
            score = tuple(p + q for p, q in values)
            if price is None:
                price = score
            assert score == price
            clashes.append(tuple(q for _, q in values))
        return price, clashes

    start = sum(states(root)[0])
    children = {t for t in next_steps(root) if sum(states(t)[0]) == start}
    reached = Counter()
    for t in children:
        reached.update(s for s in next_steps(t) if sum(states(s)[0]) <= start)
    known = {root, *(t for t in next_steps(root) if sum(states(t)[0]) <= start)}
    fresh = set(reached) - known
    expected = (
        sum(n for t, n in reached.items() if t in known),
        sum(reached[t] - 1 for t in fresh),
        len(fresh),
        sum(sum(states(z)[0]) < start for t in fresh for z in next_steps(t)),
    )
    goals = sorted(
        {
            states(z)[0]
            for t in reached
            for z in next_steps(t)
            if sum(states(z)[0]) < start
        }
    )[:31]
    if not goals:
        goals = [tuple(max(0, x - 1) for x in states(root)[0])]
    groups = Counter()
    useful = 0
    witnesses = False
    for t, num in reached.items():
        score, clashes = states(t)
        support = 0
        for i, q in enumerate(goals):
            if any(
                all(
                    v - h <= w <= v - h + 1
                    for v, h, w in zip(score, old, q, strict=True)
                )
                for old in clashes
            ):
                support |= 1 << i
        if support:
            groups[support] += num
        v = any(states(z)[0] in goals for z in next_steps(t))
        if v:
            witnesses = True
        if v or score in goals:
            useful += num
    assert len(goals) <= 64 and children and groups
    joins = []

    def serial(t):
        if isinstance(t, str):
            return leaves.index(t)
        p, q = map(serial, t)
        joins.append((p, q))
        return len(leaves) + len(joins) - 1

    serial(root)
    lines = [f"5 {length} 1 1 1 {start} 0 1 {len(goals)}"]
    for z in "#" + leaves:
        lines.append("".join(map(str, dna[z])))
    lines.append(" ".join(str(i) for t in joins for i in t))
    lines.extend(" ".join(map(str, q)) for q in goals)
    return (
        "\n".join(lines) + "\n",
        start,
        len(children),
        sum(reached.values()),
        groups,
        useful,
        witnesses,
        expected,
    )


class Cases(unittest.TestCase):
    def test_exact(self):
        if "FUTURES_BIN" in os.environ:
            folder = Path(os.environ["FUTURES_BIN"])
        else:
            tmp = TemporaryDirectory()
            self.addCleanup(tmp.cleanup)
            folder = Path(tmp.name)
            for name, suffix in (
                ("scan", ""),
                ("query", "_screen"),
                ("audit", "_finish"),
            ):
                source = Path(__file__).with_name(f"futures_signal{suffix}.cpp")
                run(
                    ["g++", "-std=c++20", "-O2", source, "-o", folder / name],
                    check=True,
                )
        for length, seed in [(5, 455), (12, 181), (27, 190), (32, 408)]:
            data, start, parents, children, mask, count, win, expected = make(
                length, seed
            )

            def observed(stop, offset, start=start, data=data):
                result = run(
                    [
                        folder / "scan",
                        str(start),
                        str(start),
                        "0",
                        "0",
                        "1",
                        "8000",
                        str(stop),
                        str(offset),
                    ],
                    input=data,
                    text=True,
                    capture_output=True,
                    check=True,
                )
                return {
                    row[0]: list(map(int, row[1:]))
                    for row in map(str.split, result.stdout.splitlines())
                    if row[0] in {"initials", "second", "third"}
                }

            full = observed(0, 0)
            self.assertEqual(full["initials"][2], parents)
            self.assertEqual(full["second"][2], children)
            self.assertEqual((*full["second"][5:8], full["third"][2]), expected)
            # The physical first-parent domains partition exactly. Later
            # queries can repeat because each lane owns a new cache.
            left, right = observed(1, 0), observed(0, 1)
            for key, columns in [("initials", [2, 3]), ("second", range(6))]:
                for j in columns:
                    self.assertEqual(full[key][j], left[key][j] + right[key][j])
            args = [str(length), str(start), str(start)]
            for cold in ["0", "1"]:
                result = run(
                    [folder / "query", *args, "0", "0", cold],
                    input=data,
                    text=True,
                    capture_output=True,
                    check=True,
                )
                lines = [s.split() for s in result.stdout.splitlines()]
                actual = Counter(int(p[3]) for p in lines if p[0] == "hit")
                self.assertEqual(actual, mask)
                summary = next(p[1:] for p in lines if p[0] == "tested")
                self.assertEqual(int(summary[0]), parents)
                self.assertEqual(int(summary[4]), children)
                if cold == "0":
                    with TemporaryDirectory() as work:
                        path = Path(work) / "receipt"
                        path.write_text(result.stdout)
                        final = run(
                            [folder / "audit", *args, path, "0", "0"],
                            input=data,
                            text=True,
                            capture_output=True,
                            check=True,
                        )
                        record = final.stdout.splitlines()[-1].split()
                        self.assertEqual(record[0], "audit")
                        self.assertEqual(int(record[5]), count)
                        if win:
                            self.assertGreater(int(record[8]), 0)


if __name__ == "__main__":
    unittest.main()
