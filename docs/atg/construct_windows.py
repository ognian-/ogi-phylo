"""Enumerate connected binary-tree windows using exact conditional Fitch masks."""

import argparse
import json
from functools import cache
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, require, table
from survive_predict import read_rows


def encode(graph):
    obs, children, root, score, _ = parse_tree(graph, literal=True)
    full = (1 << len(graph.reference)) - 1
    ref = [0] * 4
    for i, c in enumerate(graph.reference):
        ref[b"ACGT".index(c)] |= 1 << i
    base = {root: tuple(ref)}
    edges = {i: set() for i in children}
    fresh = max(children) + 1

    def connect(i, j):
        edges[i].add(j)
        edges[j].add(i)

    for i, ch in children.items():
        if not ch:
            row = ref.copy()
            for s, m in obs[graph.names[i]]:
                require(m in (1, 2, 4, 8), "nonliteral tip")
                bit = 1 << (s - 1)
                row[b"ACGT".index(graph.reference[s - 1])] &= ~bit
                row[m.bit_length() - 1] |= bit
            base[i] = tuple(row)
            continue
        while len(ch) > 2:
            edges[fresh] = set()
            connect(fresh, ch[0])
            connect(fresh, ch[1])
            ch = [fresh, *ch[2:]]
            fresh += 1
        for j in ch:
            connect(i, j)
    require(
        all(len(s) == (1 if i in base else 3) for i, s in edges.items()),
        "binary completion",
    )
    return score, base, edges, full


def join(a, b, full):
    u, v, w, x = a
    j, k, l, m = b
    i0, i1, i2, i3 = u & j, v & k, w & l, x & m
    d = full ^ (i0 | i1 | i2 | i3)
    return (
        i0 | ((u | j) & d),
        i1 | ((v | k) & d),
        i2 | ((w | l) & d),
        i3 | ((x | m) & d),
    ), d.bit_count()


def lower(arms, full):
    # Minimum number of distinct states hitting every arm, minus one.
    a = b = c = d = full
    for i, j, k, l in arms:
        a &= i
        b &= j
        c &= k
        d &= l
    different = full ^ (a | b | c | d)
    if not different:
        return 0
    two = 0
    for i, j in ((0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3)):
        bits = different
        for v in arms:
            bits &= v[i] | v[j]
        two |= bits
        if two == different:
            return different.bit_count()
    higher = different ^ two
    four = higher
    for i in range(4):
        forced = 0
        for v in arms:
            forced |= higher & ~(v[(i + 1) % 4] | v[(i + 2) % 4] | v[(i + 3) % 4])
        four &= forced
    return different.bit_count() + higher.bit_count() + four.bit_count()


def compress(arms, full):
    # If a state is allowed by all but one arm, the cost is fixed
    # on every topology. Its unique exceptional arm can pay one edge.
    keep, constant = full, 0
    for i in range(4):
        seen = twice = 0
        for arm in arms:
            absent = full ^ arm[i]
            twice |= seen & absent
            seen |= absent
        keep &= twice
        constant |= full ^ seen
    offset = (full ^ (keep | constant)).bit_count()
    bits = []
    while keep:
        bits.append(keep & -keep)
        keep ^= bits[-1]

    def select(mask):
        return sum(1 << i for i, bit in enumerate(bits) if mask & bit)

    return [tuple(map(select, arm)) for arm in arms], (1 << len(bits)) - 1, offset


def optimum(arms, full, limit):
    # Place the root at one distinguished arm. Equal conditional masks
    # are interchangeable with every future attachment on that boundary.
    arms, full, offset = compress(arms, full)
    if limit <= offset:
        return limit, None
    limit -= offset

    def parts(bits):
        a = (bits - 1) & bits
        while a:
            b = bits ^ a
            if a > b:
                yield a, b
            a = (a - 1) & bits

    @cache
    def chart(bits):
        if not bits & (bits - 1):
            index = bits.bit_length() - 1
            return {arms[index]: (0, index)}
        states = {}
        for i, j in parts(bits):
            for a, (l, x) in chart(i).items():
                for b, (r, y) in chart(j).items():
                    if l + r >= limit:
                        continue
                    v, extra = join(a, b, full)
                    price = l + r + extra
                    if price < limit and (v not in states or price < states[v][0]):
                        states[v] = price, (x, y)
        return states

    n = len(arms) - 1
    best, choice = limit, None
    for a, (price, t) in chart((1 << n) - 1).items():
        value = price + join(a, arms[n], full)[1]
        if value < best:
            best, choice = value, (t, n)
    chart.cache_clear()
    return best + offset, choice


def audit(source, size):
    score, base, edges, full = encode(native(source))

    @cache
    def msg(i, parent):
        if i in base:
            return base[i], 0
        (a, l), (b, r) = (msg(j, i) for j in sorted(edges[i] - {parent}))
        v, d = join(a, b, full)
        return v, l + r + d

    root = next(iter(base))
    v, cost = msg(next(iter(edges[root])), root)
    require(cost + join(base[root], v, full)[1] == score, "source price")
    internal = edges.keys() - base.keys()
    windows = {frozenset([i]) for i in internal}
    for _ in range(size - 1):
        windows = {s | {j} for s in windows for i in s for j in edges[i] & internal - s}
    win = dp = 0
    saving = 0
    winner = None
    for s in sorted(map(sorted, windows)):
        ext = [(j, i) for i in s for j in sorted(edges[i] - set(s))]
        require(len(ext) == size + 2, "boundary")
        arms, values = zip(*(msg(j, i) for j, i in ext), strict=True)
        target = score - sum(values)
        bound = lower(arms, full)
        require(0 <= bound <= target, "conditional floor")
        if bound == target:
            continue
        dp += 1
        result, choice = optimum(arms, full, target)
        require(bound <= result <= target, "window price")
        if result < target:
            win += 1
            if target - result > saving:
                saving = target - result
                winner = {"vertices": s, "boundary": ext, "choice": choice}
    msg.cache_clear()
    return {
        "windows": len(windows),
        "dp": dp,
        "wins": win,
        "start": score,
        "saving": saving,
        "winner": json.dumps(winner),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--size", type=int, choices=range(3, 8), default=4)
    args = cli.parse_args()
    q = args.archive.resolve() / "natural"
    summary = []
    for row in read_rows(q / "results.tsv"):
        src = q / row["case"] / "run/witness.pb"
        require(digest(src) == row["witness"], "witness")
        result = {"case": row["case"], **audit(src, args.size)}
        summary.append(result)
        print(result, flush=True)
    dest = q / f"windows-{args.size}.tsv"
    table(dest, summary, check=dest.exists())
