#!/usr/bin/env python3
"""Check positive and negative clades in both native topology charts.

Run python3 -B tests/topology_family/constraints.py RESEARCH_BUILD_DIR
after building larch3. Only a temporary test executable is compiled.
"""

import json
import random
import shlex
import subprocess
import sys
from dataclasses import dataclass
from functools import lru_cache
from itertools import combinations, islice
from math import prod
from pathlib import Path
from tempfile import TemporaryDirectory

from factor_grammar import language
from grammar import Writer
from independent_cases import brute
from optimal import DNA, clades, trees

MAX = 2**64 - 1


def compile_driver(build, target):
    """Reuse the research build's compiler, defines, include paths and static libraries."""
    commands = json.loads((build / "compile_commands.json").read_bytes())
    entry = next(row for row in commands if Path(row["file"]).name == "topology_family_chart.cpp")
    args = shlex.split(entry["command"])
    del args[args.index("-o"):args.index("-o") + 2]
    args.remove("-c")
    args.remove(entry["file"])
    libraries = [build / "liblarch3_runtime.a", build / "liblarch3_core.a"]
    libraries += [build / f"libogi/common/libogi_{name}.a" for name in ("io", "memory", "natural")]
    subprocess.run([*args, Path(__file__).resolve().with_suffix(".cpp"), "-Wl,--gc-sections",
                    "-nodefaultlibs", *libraries, "-lgcc", "-lc", "-o", target],
                   check=True, cwd=entry["directory"])


@lru_cache(maxsize=256)
def displayed(n, operations):
    # Reconstruct the direct chart's grammar from just its edges. The
    # native checker separately validates the actual masks and disjointness.
    pins = ("reference", "observations")
    writer = Writer(n, pins)
    for token in operations:
        op, *ids = token.split(",")
        writer.add(op, *map(int, ids))
    return language(writer.text(), range(n), pins)


@dataclass
class Case:
    n: int
    columns: tuple = ()
    required: tuple = ()
    banned: tuple = ()
    upper: int = MAX
    score: int | None = None
    count: int = 0
    winners: set | None = None
    direct_status: str = ""
    multiset_status: str = ""
    budget: int = 500_000_000

    def wire(self):
        fields = [self.n, len(self.columns), len(self.required), len(self.banned), self.upper, self.budget]
        assert all(len(col) == self.n + 1 and set(col) <= set(DNA) for col in self.columns)
        fields.extend(self.columns)
        for mask in (*self.required, *self.banned):
            assert 0 <= mask < 1 << (64 * ((self.n + 63) // 64))
            fields.extend((mask >> i) & MAX for i in range(0, self.n, 64))
        return " ".join(map(str, fields))

    def verify(self, direct, multiset):
        # Exclusions that already cross a requirement are vacuous. All
        # others must survive as distinct named cells, even on equal rows.
        relevant = {b for b in self.banned if all(b & r in (0, b, r) for r in self.required)}
        if self.multiset_status or not self.count:
            assert multiset == (self.multiset_status or "empty"), multiset
        else:
            assert tuple(map(int, multiset.split())) == (self.score, self.count, len(relevant)), multiset
        if self.direct_status or not self.count:
            assert direct == (self.direct_status or "invalid"), direct
            return
        score, count, skipped, bypassed, *ops = direct.split()
        assert (int(score), int(count), int(skipped)) == (self.score, self.count, len(relevant))
        if not self.columns:
            parents = set(self.required) | {(1 << self.n) - 1}
            assert int(bypassed) == len({min(p for p in parents if b & p == b) for b in relevant})
        family = displayed(self.n, tuple(ops))
        assert family.total == self.count
        if self.winners is not None:
            assert family.keys == self.winners
        else:
            assert set(self.required) <= family.common
            assert all(family.count([b]) == 0 for b in self.banned)


def oracle(n, columns):
    # Edge insertion enumerates every labeled binary tree. Score all of
    # them by four-state Sankoff with the fixed UA before filtering.
    coded = [bytes(1 << DNA.index(base) for base in site) for site in columns]
    costs = brute(n, coded, ())
    assert len(costs) == prod(range(1, 2 * n - 2, 2))

    def constrained(required, banned, upper=MAX):
        candidates = {key[:-1]: value for key, value in costs.items()
                      if value <= upper and set(required) <= set(key) and set(banned).isdisjoint(key)}
        best = min(candidates.values(), default=None)
        winners = {k for k, score in candidates.items() if score == best}
        return Case(n, columns, required, banned, upper, best, len(winners), winners)

    return constrained


def subsets(items):
    for k in range(len(items) + 1):
        yield from combinations(items, k)


def exhaustive():
    # Visit every laminar requirement set crossed with every forbidden
    # subset. Include constant sites, repeated observations and tied optima.
    for n in (3, 4):
        keys = [clades(t)[1][:-1] for t in trees(n)]
        masks = sorted(set().union(*keys))
        sites = ("ACCA", "ACAC") if n == 3 else ("ACCAA", "ACACA", "ACCAA", "TAAAA")
        for solve in (oracle(n, ()), oracle(n, sites)):
            for required in sorted({r for key in keys for r in subsets(key)}):
                for forbidden in subsets(masks):
                    yield solve(required, forbidden)


def randomized():
    rng = random.Random(631109)
    for n in range(3, 8):
        masks = [k for k in range(1, (1 << n) - 1) if k.bit_count() > 1]
        for trial in range(7):
            columns = tuple("".join(rng.choices(DNA[:2 + trial % 3], k=n + 1))
                            for _ in range(1 + trial % 4))
            solve = oracle(n, columns)
            baseline = solve((), ())
            yield baseline
            for _ in range(9):
                key = clades(rng.choice(trees(n)))[1][:-1]
                required = tuple(rng.sample(key, rng.randrange(n - 1)))
                banned = rng.sample(masks, rng.randint(1, min(9, len(masks))))
                banned = tuple(banned + rng.choices(banned, k=2))
                case = solve(required, banned)
                yield case
                if case.count:
                    yield solve(required, banned, case.score)
                    if case.score:
                        yield solve(required, banned, case.score - 1)
            # Remove a genuine winner clade, including cases where every
            # optimum originally shared it and the best score must rise.
            yield solve((), (min(baseline.winners)[0],))


def identity():
    # Distinct named ranks with identical character rows appear both
    # inside and outside exclusions. Permuting ranks must commute with
    # scoring, tie counting and the entire set of displayed topologies.
    rng = random.Random(1903)
    columns = ("ACCCCCCC", "ACCAACCA", "AAAACCCC")
    base = oracle(7, columns)((7, 24), (3, 31, 31, 34))
    assert base.score == 6 and base.count == 14
    for _ in range(32):
        order = rng.sample(range(7), 7)

        def rekey(mask):
            return sum(1 << i for i, j in enumerate(order) if mask >> j & 1)

        moved = tuple(c[0] + "".join(c[j + 1] for j in order) for c in columns)
        winners = {tuple(sorted(map(rekey, key))) for key in base.winners}
        yield Case(7, moved, tuple(map(rekey, base.required)), tuple(map(rekey, base.banned)),
                   score=base.score, count=base.count, winners=winners)


def examples():
    # In unbounded mode a subset needed for recovering a larger mask
    # can be empty, either directly or after all its cherries disappear.
    for columns in ((), ("ACCAA",), ("AACCA",) * 65):
        solve = oracle(4, columns)
        yield solve((), (6,))
        yield solve((), (3, 5, 6))
        yield solve((7,), (3, 5, 6))
        yield solve((7,), (7,))
    # Two equal-profile blocks with independent local restrictions and
    # another exclusion at their parent. Named multiplicity matters.
    for columns in ((), ("ACCCAAA", "AAAACCC", "ACACACA")):
        solve = oracle(6, columns)
        yield solve((7, 24), (3, 5, 9, 31, 31))
    for ban in (0, 1, 15, 17):
        yield Case(4, banned=(ban,), direct_status="invalid", multiset_status="invalid")
    yield Case(65, banned=(1 << 64 | 1 << 65,), direct_status="invalid", multiset_status="invalid")
    yield Case(6, banned=(6,), budget=0, direct_status="work", multiset_status="work")


def wide():
    # The last three tips form a required subtree. The other tips are
    # identical free observations. Only the two highest ranks differ from
    # the UA. Banning their cherry forces two changes instead of one.
    for n in (63, 64, 65, 66, 100, 127, 129):
        a, b, c = (1 << (n - k) for k in (3, 2, 1))
        block = a | b | c
        required = (block, (1 << (n - 3)) - 1)
        ways = prod(range(1, 2 * (n - 3) - 2, 2))
        rows = ("A" * (n - 1) + "CC",)
        unsupported = "unsupported" if n > 127 else ""
        for columns, banned, score, ties in [
            ((), (a | b, b | c, b | c), 0, 1),
            (rows, (), 1, 1),
            (rows, (1 | c,), 1, 1),
            (rows, (b | c, 1 | c, b | c), 2, 2),
            (rows, (a | b, b | c), 2, 1),
        ]:
            yield Case(n, columns, required, banned, score, score, ways * ties, direct_status=unsupported)
        yield Case(n, rows, required, (b | c,), 1, direct_status=unsupported)
        yield Case(n, rows, required, (block,), direct_status=unsupported)
        # Collapse the all-A subtree to one terminal. It transmits the
        # same conditional costs on every resolution, so the four-unit
        # optimum is exact, with T(n-3) ways to restore the collapsed tree.
        rest = required[1]
        small = oracle(4, ("AAACC",))((), (3, 12, 6))
        yield Case(n, rows, (rest,), (rest | a, b | c, a | b),
                   score=small.score, count=ways * small.count, direct_status=unsupported)
        # One effective ban prevents the direct free-region shortcut and
        # exceeds its 16-unit table limit. Equal tips still admit a compact
        # multiset chart. Exactly T(n-1) trees contain this named cherry.
        total = prod(range(1, 2 * n - 2, 2))
        yield Case(n, banned=(1 | c,), score=0, count=total - total // (2 * n - 3),
                   direct_status=unsupported or "limit")


def run(driver):
    for generate in (examples, exhaustive, randomized, identity, wide):
        items = generate()
        count = 0
        while batch := list(islice(items, 256)):
            data = "".join(case.wire() + "\n" for case in batch)
            rows = subprocess.run([driver], input=data, text=True, capture_output=True,
                                  check=True, timeout=120).stdout.splitlines()
            assert len(rows) == 2 * len(batch)
            for i, case in enumerate(batch):
                try:
                    case.verify(*rows[2 * i:2 * i + 2])
                except Exception:
                    print("Failed constraint fixture", case.wire(), file=sys.stderr)
                    raise
            count += len(batch)
        print(f"{generate.__name__} checked {count} cases", flush=True)


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 2:
        sys.exit(__doc__)
    with TemporaryDirectory() as work:
        target = Path(work) / "constraints"
        compile_driver(Path(sys.argv[1]).resolve(strict=True), target)
        run(target)
