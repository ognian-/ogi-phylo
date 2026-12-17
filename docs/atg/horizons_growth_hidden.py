"""Synchronize one-hidden-word domains on every common projected support."""

import json
from argparse import ArgumentParser
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path
from time import monotonic

import numpy as np
from horizons_growth_verify import extract, require
from reversals_growth import observations
from stitches_growth_cuts import completions, edges, parts


@dataclass
class Domain:
    name: tuple
    mask: int
    allowed: dict
    active: int


def cross(a, b, seen):
    """Match the common word sets. None represents no unobserved shared word."""
    coords = sorted(set(a.name).intersection(b.name))
    if len(coords) < 2:
        return
    mask = a.mask & b.mask

    def tag(word):
        if word is None:
            return None
        match = -1
        for s in coords:
            match &= seen[s][(word >> (2 * s)) & 3]
            if not match:
                return word & mask
        return None

    left = {word: tag(word) for word in a.allowed}
    right = {word: tag(word) for word in b.allowed}
    if set(left.values()) == set(right.values()) == {None}:
        return
    return left, right


def remove(a, b, left, right):
    available = {}
    for word, label in right.items():
        available[label] = available.get(label, 0) | b.allowed[word]
    deleted = 0
    for word, label in left.items():
        before = a.allowed[word]
        after = before & (~b.active | available.get(label, 0))
        a.allowed[word] = after
        deleted += (before ^ after).bit_count()
    return deleted


def choices(bag):
    return sum(v.bit_count() for a in bag for v in a.allowed.values())


def synchronize(bag, seen):
    constraints = []
    for a, b in combinations(bag, 2):
        if not (a.active & b.active) or a.mask & b.mask == 0:
            continue
        if None in a.allowed and None in b.allowed:
            continue
        maps = cross(a, b, seen)
        if maps:
            constraints.append((a, b, *maps))
    rounds = []
    while True:
        eliminated = 0
        for a, b, left, right in constraints:
            eliminated += remove(a, b, left, right)
            eliminated += remove(b, a, right, left)
        rounds.append(eliminated)
        if not eliminated:
            break
    return len(constraints), rounds


def domains(raw, supports, cost):
    for sites in supports:
        limits = cost[:, sites].sum(axis=1)
        patterns = sorted(set(zip(*(raw[s] for s in sites), strict=True)))
        n = len(patterns)
        if limits.min() > n:
            continue
        words = [
            sum(a << (2 * i) for i, a in enumerate(pattern)) for pattern in patterns
        ]
        extra = int(len(parts(words, edges(words))) > 1)
        active = sum(1 << int(i) for i in np.flatnonzero(limits == n - 1 + extra))
        require(limits.min() >= n - 1 + extra, "immediate word deficiency")
        if not active:
            continue
        mask = sum(3 << (2 * s) for s in sites)
        if not extra:
            yield Domain(sites, mask, {None: active}, active)
            continue

        def expand(z, sites=sites):
            return sum(((z >> (2 * j)) & 3) << (2 * s) for j, s in enumerate(sites))

        options = {expand(w[-1]): active for w, _ in completions(words, len(sites), 1)}
        yield Domain(sites, mask, options, active)


def run(a):
    t = monotonic()
    raw = observations(a.source / "source.pb").tolist()
    d = np.load(a.layer)
    require(np.array_equal(raw, d["raw"]), "terminals")
    seen = [
        [sum(1 << j for j, v in enumerate(row) if v == a) for a in range(4)]
        for row in raw
    ]
    bag = list(domains(raw, extract([a.source]), d["cost"]))
    hidden = [k for k in bag if None not in k.allowed]
    print(
        "supports",
        len(bag),
        "hidden",
        len(hidden),
        "choices",
        choices(hidden),
        flush=True,
    )
    stats = {
        "supports": len(bag),
        "joint": sum(542 in k.name and 611 in k.name for k in bag),
        "single": sum(542 in k.name or 611 in k.name for k in bag),
        "hidden": len(hidden),
        "instances": sum(k.active.bit_count() for k in hidden),
        "before": choices(hidden),
    }
    checks, rounds = synchronize(bag, seen)
    killed = 0
    for k in bag:
        viable = 0
        for v in k.allowed.values():
            viable |= v
        killed |= k.active & ~viable
    no_completion = [int(i) for j, i in enumerate(d["ids"]) if killed >> j & 1]
    stats.update(
        after=choices(hidden), checks=checks, removed=rounds, excluded=no_completion
    )
    a.out.write_text(json.dumps(stats) + "\n")
    print(stats, round(monotonic() - t, 1))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["source", "layer", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
