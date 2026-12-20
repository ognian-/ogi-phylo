#!/usr/bin/env python3
"""Exhaustively check four pricing modes on synthetic constrained families.

Run python3 -B tests/topology_family/wide_tiny.py RESEARCH_BUILD_DIR
after building larch3. Only a temporary test executable is compiled.
"""

import json
import random
import shlex
import subprocess
import sys
from collections import Counter
from fractions import Fraction
from functools import cache
from pathlib import Path
from tempfile import TemporaryDirectory


def compile_driver(build, target):
    commands = json.loads((build / "compile_commands.json").read_bytes())
    entry = next(row for row in commands if Path(row["file"]).name == "topology_family_target.cpp")
    args = shlex.split(entry["command"])
    del args[args.index("-o"):args.index("-o") + 2]
    args.remove("-c")
    args.remove(entry["file"])
    libraries = [build / "liblarch3_runtime.a", build / "liblarch3_core.a"]
    libraries += [build / f"libogi/common/libogi_{name}.a" for name in ("io", "memory", "natural")]
    subprocess.run([*args, Path(__file__).resolve().with_suffix(".cpp"), "-Wl,--gc-sections",
                    "-nodefaultlibs", *libraries, "-lgcc", "-lc", "-o", target],
                   check=True, cwd=entry["directory"])


@cache
def trees(mask):
    """Enumerate each binary split once. Tip ranks start at one after the fixed UA."""
    if mask.bit_count() == 1:
        return [(frozenset(), mask.bit_length())]
    result = []
    left = (mask - 1) & mask
    while left > mask ^ left:
        for a, x in trees(left):
            for b, y in trees(mask ^ left):
                result.append((a | b | {mask}, (x, y)))
        left = (left - 1) & mask
    return result


@cache
def fitch(col, tree):
    if isinstance(tree, int):
        return col[tree], 0
    x, a = fitch(col, tree[0])
    y, b = fitch(col, tree[1])
    return x & y or x | y, a + b + (not (x & y))


def score(col, tree):
    root, cost = fitch(col, tree)
    return cost + (not (root & col[0]))


def fixtures():
    rng = random.Random(7754)
    for k, n in enumerate([5] * 25 + [6] * 35 + [7] * 28):
        full = (1 << n) - 1
        shapes = trees(full)
        witness, _ = rng.choice(shapes)
        other = [x for x in range(full) if x.bit_count() > 1 and x not in witness]
        ban = set(rng.sample(other, rng.randrange(2, len(other) // 2)))
        need = rng.randrange(1 if n == 7 else 0, n - 1)
        req = set(rng.sample(sorted(witness - {full}), need))
        if k >= 80:
            req.clear()  # Ensure some junctions exceed the exact arity cutoff.
        legal = [t for masks, t in shapes if req <= masks and not ban & masks]
        cols = [tuple(1 << rng.randrange(s) for _ in range(n + 1)) for s in (2, 2, 2, 2, 3, 3, 3, 4, 4, 4)]
        # Literal repeats, relabeled copies (including UA) and one group over the pooling cap.
        cols += cols[:4] + [tuple(1 << (x.bit_length() % 4) for x in c) for c in cols[1:4]] + [cols[0]] * 10
        weights = Counter(cols)
        optimum = min(sum(w * score(c, t) for c, w in weights.items()) for t in legal)
        fitch.cache_clear()
        fields = [n, len(req), len(ban), len(cols), optimum, *req, *ban, *(x for col in cols for x in col)]
        yield optimum, len(legal), " ".join(map(str, fields))


def run(target):
    cases = list(fixtures())
    data = "".join(line + "\n" for _, _, line in cases)
    lines = subprocess.run([target], input=data, text=True, capture_output=True,
                           check=True, timeout=120).stdout.splitlines()
    assert len(lines) == 10 * len(cases)
    triangles = selected = pooled = 0
    for k, (optimum, _, _) in enumerate(cases):
        bounds = []
        for mode in range(4):
            i = 10 * k + 2 * mode
            row = lines[i].split("\t")
            edges, count, num, den = map(int, lines[i + 1].split())
            assert len(row) == 12 and int(row[1]) == optimum and row[9] == "0"
            direct, packed = Fraction(*map(int, row[5:7])), Fraction(*map(int, row[7:9]))
            assert max(direct, packed) == Fraction(num, den) <= optimum, (k, mode, optimum)
            bounds.append(Fraction(num, den))
            uses = row[-1].count("g")
            heavy = sum(int(t.split("=")[1]) > int(row[8]) for t in row[-1].split(",") if t)
            assert uses <= count and (not count or (mode & 2 and edges >= 3))
            assert not heavy or mode & 1
            triangles += count
            selected += uses
            pooled += heavy
        winner = bounds.index(max(bounds))
        assert int(lines[10 * k + 9]) == winner
        # The shared pass charges work for all modes but emits the
        # identical integer packing of the first strongest solution.
        one = lines[10 * k + 2 * winner].split("\t")
        best = lines[10 * k + 8].split("\t")
        assert one[:10] == best[:10] and one[11:] == best[11:]
    assert selected and pooled
    print(f"{len(cases)} cases, {sum(n for _, n, _ in cases)} legal trees, four pricing modes, "
          f"{triangles} triangles, {selected} selected, {pooled} masses above one site capacity")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 2:
        sys.exit(__doc__)
    with TemporaryDirectory() as work:
        driver = Path(work) / "wide_tiny"
        compile_driver(Path(sys.argv[1]).resolve(strict=True), driver)
        run(driver)
