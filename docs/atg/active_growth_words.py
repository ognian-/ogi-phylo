"""Recount connector-enhanced all-terminal projections from the named leaves."""

import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import product
from pathlib import Path

import reach_records as rr
from construct_records import require


def tiny_fitch(words):
    """Enumerate all binary root splits on up to five distinct terminals."""

    @cache
    def visit(mask):
        if not (mask & (mask - 1)):
            return {(tuple(1 << j for j in words[mask.bit_length() - 1]), 0)}
        out = set()
        part = (mask - 1) & mask
        while part:
            other = mask ^ part
            if part < other:
                for (a, x), (b, y) in product(visit(part), visit(other)):
                    inter = tuple(u & v for u, v in zip(a, b, strict=True))
                    joined = tuple(
                        i or (u | v) for u, v, i in zip(a, b, inter, strict=True)
                    )
                    out.add((joined, x + y + inter.count(0)))
            part = (part - 1) & mask
        return out

    return min(score for _, score in visit((1 << len(words)) - 1))


def components(words):
    """Components under one changed site, then contacts of each unseen word."""
    seen = set(words)
    pending = set(seen)
    boundary = defaultdict(int)
    groups = []
    for seed in words:
        if seed not in pending:
            continue
        pending.remove(seed)
        members = [seed]
        bit = 1 << len(groups)
        for word in members:
            for i, c in enumerate(word):
                for allele in range(4):
                    if c == allele:
                        continue
                    w = word[:i] + (allele,) + word[i + 1 :]
                    if w in pending:
                        pending.remove(w)
                        members.append(w)
                    elif w not in seen:
                        boundary[w] |= bit
        groups.append(members)
    return groups, set(boundary.values())


def cover(count, masks):
    """Minimum number of unseen words contacting all components, for a small census."""
    if count > 16:
        widest = max(mask.bit_count() for mask in masks)
        return (count + widest - 1) // widest

    @cache
    def pay(remaining):
        if not remaining:
            return 0
        first = remaining & -remaining
        return 1 + min(pay(remaining & ~mask) for mask in masks if first & mask)

    return pay((1 << count) - 1)


def shells(groups):
    n = len(groups)
    distances = [[0] * n for _ in range(n)]
    for i, words in enumerate(groups):
        for j, others in enumerate(groups[:i]):
            dist = min(
                sum(u != v for u, v in zip(a, b, strict=True))
                for a, b in product(words, others)
            )
            distances[i][j] = distances[j][i] = dist
    if n == 2:
        return distances[0][1] - 1
    if n == 3:
        # Either one observed component joins the other two directly or
        # a branch word minimizes the three pairwise arms site by site.
        direct = min(map(sum, distances))
        median = min(
            sum(len(set(col)) - 1 for col in zip(*triple, strict=True))
            for triple in product(*groups)
        )
        return min(direct, median) - 2
    radii = [min(v for v in row if v) - 1 for row in distances]
    overlap = [
        sum(i != j and v <= radii[i] + radii[j] for j, v in enumerate(row))
        for i, row in enumerate(distances)
    ]
    best = 0
    for use_overlap in (False, True):
        for sign in (-1, 1):
            order = sorted(
                range(n),
                key=lambda j: (
                    overlap[j] if use_overlap else 0,
                    sign * radii[j],
                    -sign * j,
                ),
            )
            for first in [
                None,
                *(range(n) if n <= 32 and sign == -1 and not use_overlap else []),
            ]:
                kept = {}
                for j in ([first] if first is not None else []) + order:
                    radius = radii[j]
                    for i, r in kept.items():
                        radius = min(radius, distances[i][j] - r - 1)
                    if radius > 0:
                        kept[j] = radius
                best = max(best, sum(kept.values()))
    return best


def connector(words):
    if len(words) <= 5:
        return tiny_fitch(words) - len(words) + 1
    groups, masks = components(words)
    if len(groups) == 1:
        return 0
    return max(cover(len(groups), masks), shells(groups))


def audit(bank, source):
    obs, ref = rr.data(source)
    raw = [
        tuple(mask.bit_length() - 1 for mask in [v, *(r.get(j + 1, v) for r in obs)])
        for j, v in enumerate(ref)
    ]
    costs = [len(set(code)) - 1 for code in raw]
    payload = bank.read_bytes().splitlines()
    p, c = map(int, payload[0].split()[-2:])
    n = p + c
    require(len(payload) == 2 * n + 1, "bank records")
    deltas = Counter()
    for i, line in enumerate(payload[n + 1 : n + 1 + p]):
        if not line.startswith(b"P 6 "):
            continue
        _, _, debit, width, *labels = line.split()
        columns = tuple(int(c) - 1 for c in labels[::2])
        require(
            2 <= len(columns) <= 32
            and len(columns) == int(width)
            and 2 * len(columns) == len(labels)
            and set(labels[1::2]) == {b"1"}
            and tuple(sorted(set(columns))) == columns
            and 0 <= columns[0] <= columns[-1] < len(raw),
            "recipe",
        )
        words = sorted(
            set(zip(*(raw[c] for c in columns), strict=True)), key=lambda w: w[::-1]
        )
        delta = int(debit) - (len(words) - 1 - sum(costs[c] for c in columns))
        # A previous sampled diversity row can rise to the full occupancy
        # count without requiring a positive connector term.
        require(0 <= delta <= connector(words), (i, columns, delta))
        require(
            payload[i + 1].decode() == rr.record(dict.fromkeys(columns, 1), int(debit)),
            "matrix",
        )
        deltas[delta] += 1
    return dict(deltas)


def self_test():
    require(connector([(0, 0), (1, 1)]) == 1, "two words")
    require(
        connector([(0, 0, 0), (0, 1, 1), (1, 0, 1), (1, 1, 0)]) == 2,
        "three incompatible sites",
    )

    # Components are pairs joined by a single change at the last site.
    def joined(prefixes):
        return [(*p, b) for p in prefixes for b in (0, 1)]

    three = joined([(0, 0, 0, 0, 0), (1, 1, 1, 0, 0), (0, 0, 0, 1, 1)])
    require(connector(three) == 3, "three distant pairs")
    four = joined([(0, 0, 0, 0), (0, 0, 1, 1), (1, 1, 0, 0), (1, 1, 1, 1)])
    groups, masks = components(four)
    require(
        cover(len(groups), masks) == shells(groups) == connector(four) == 2,
        "four paired components",
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folders", nargs="+", type=Path)
    self_test()
    for folder in cli.parse_args().folders:
        print(folder, audit(folder / "bank.txt", folder / "source.pb"))
