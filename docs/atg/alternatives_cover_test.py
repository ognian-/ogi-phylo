"""Exhaustive hidden-vertex checks without the packed solver."""

import argparse
import itertools
from pathlib import Path

import numpy as np
from alternatives_cover import chart, packed, require


def audit(lib, width, states):
    # Enumerate every terminal subset of the full product. Exact minimum
    # follows by adding each possible missing vertex until connected.
    words = list(itertools.product(range(states), repeat=width))
    graph = [
        sum(
            1 << j
            for j, y in enumerate(words)
            if sum(a != b for a, b in zip(x, y)) == 1
        )
        for x in words
    ]
    full = (1 << len(graph)) - 1
    optimum = [0] * (full + 1)
    panels = []
    truths = []
    for mask in range(full, 0, -1):
        m = 0
        unseen = mask
        while unseen:
            todo = unseen & -unseen
            while todo:
                bit = todo & -todo
                unseen ^= bit
                todo = (todo | graph[bit.bit_length() - 1]) & unseen
            m += 1
        if m == 1:
            continue
        optimum[mask] = 1 + min(
            optimum[mask | 1 << j] for j in range(len(words)) if not mask >> j & 1
        )
        if 3 <= m <= 8:
            vals = [w for j, w in enumerate(words) if mask >> j & 1]
            truths.append((len(vals), m, optimum[mask]))
            panels.append(vals + [vals[0]] * (len(words) - len(vals)))
    raw = np.array(panels, dtype=np.uint8).transpose(0, 2, 1).reshape(-1, len(words))
    keys = packed([range(i, i + width) for i in range(0, len(raw), width)])
    n, m, exact = np.array(truths).T
    for limit in [0, 1, 3, 10]:
        bounds = chart(lib, raw, keys, np.full(len(keys), limit), arity=8)
        require(
            np.array_equal(bounds[:, :2], np.stack([n, m], axis=1)), "component census"
        )
        value = bounds[:, 2]
        expect = np.minimum(limit + 1, exact)
        require(np.all(value <= expect), "invalid hidden count")
        require(np.all((m > 4) | (value == expect)), "inexact small panel")
    tiny = chart(lib, raw, keys, np.full(len(keys), 10), visits=1, arity=3)
    require(
        np.all(tiny[:, 2] <= exact) and tiny[:, 4].max() <= 1 and tiny[:, 3].any(),
        "budget fallback",
    )
    print(
        "states",
        states,
        "width",
        width,
        "subsets",
        full,
        "panels",
        len(keys),
        "small",
        sum(m <= 4),
        "tight",
        sum(value == exact),
        flush=True,
    )


def bad(lib):
    q = packed([[0, 1]])
    raw = np.array([[0, 0], [1, 1]])
    for r, s, k in [
        (raw + 4, q, [1]),
        (raw, q, [-1]),
        (raw, q, [11]),
        (raw, packed([[0, 2]]), [3]),
    ]:
        try:
            chart(lib, r, s, k)
        except (ValueError, RuntimeError, AssertionError):
            continue
        raise AssertionError("malformed input accepted")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    lib = parser.parse_args().library
    bad(lib)
    audit(lib, 4, 2)
    audit(lib, 2, 4)
