"""Measure reuse of fixed class-packing certificates on a separate vector roster."""

import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from horizons_growth_verify import columns, data, extract, replay, require
from reversals_dual_verify import find, join
from stitches_growth_grade import chunks


def targets(recipes):
    used = set()
    for recipe in recipes:
        for step in recipe:
            used.add(step["site"])
            for *_, chain in step["links"]:
                used.update(s for s, _ in chain)
    return used


def equalities(raw, keys, x, needed):
    """Cache conditional partitions by their exact edge activation masks."""
    n = len(x)
    tips = len(raw[0])
    fixed = {s: list(range(tips)) for s in needed}
    pending = {s: [] for s in needed}
    single = {(s,): 0 for s in needed if max(raw[s]) > 0}
    for support, debit in {**single, **keys}.items():
        sites = needed.intersection(support)
        if not sites:
            continue
        charge = x[:, support].sum(axis=1)
        tight = charge == debit
        if not tight.any():
            continue
        seen = {}
        repeated = []
        for t, word in enumerate(zip(*(raw[s] for s in support), strict=True)):
            first = seen.setdefault(word, t)
            if first != t:
                repeated.append((first, t))
        if not repeated:
            continue
        if tight.all():
            for s in sites:
                p = fixed[s]
                for i, j in repeated:
                    join(p, i, j)
        else:
            bit = int.from_bytes(
                np.packbits(tight, bitorder="little").tobytes(), "little"
            )
            for s in sites:
                pending[s].append((bit, repeated))
    lookup = {}
    for s, base in fixed.items():
        p = [find(base, t) for t in range(tips)]
        mask = {}
        for bit, edges in pending[s]:
            for i, j in edges:
                if p[i] == p[j]:
                    continue
                edge = min(p[i], p[j]), max(p[i], p[j])
                mask[edge] = mask.get(edge, 0) | bit
        if not mask:
            lookup[s] = [p] * n
            continue
        grouped = {}
        for edge, bits in mask.items():
            grouped.setdefault(bits, []).append(edge)
        active = np.unpackbits(
            np.array(
                [list(bit.to_bytes((n + 7) // 8, "little")) for bit in grouped],
                dtype=np.uint8,
            ),
            axis=1,
            bitorder="little",
        )[:, :n].T
        unique, ids = np.unique(
            np.packbits(active, axis=1), axis=0, return_inverse=True
        )
        profiles = []
        groups = list(grouped.values())
        for one in np.unpackbits(unique, axis=1):
            labels = p.copy()
            for j in np.flatnonzero(one):
                for a, b in groups[j]:
                    join(labels, a, b)
            profiles.append([find(labels, t) for t in range(tips)])
        lookup[s] = [profiles[i] for i in ids.reshape(-1)]
    for i in range(n):
        yield {s: classes[i] for s, classes in lookup.items()}


def score(raw, x, labels, menu):
    for key, recipe in menu:
        try:
            replay(raw, x, labels.copy(), recipe)
        except ValueError:
            continue
        return key


def run(a):
    t = monotonic()
    raw = columns(*data(a.source / "source.pb"))
    x = chunks(a.points)[:, :667].astype(np.int32)
    require((x.sum(axis=1) == 253).all() and (x >= 0).all(), "d10 cost")
    pool = [json.loads(path.read_bytes()) for path in a.menus]
    needed = targets(proof for group in pool for proof in group.values())
    print("sites", len(needed), flush=True)
    keys = extract([a.source])
    unpaid = np.zeros(len(x), bool)
    for support, debit in keys.items():
        unpaid |= x[:, support].sum(axis=1) < debit
    print("unit-debit failures", int(unpaid.sum()), flush=True)
    results = [{} for _ in pool]
    for i, p in enumerate(equalities(raw, keys, x, needed)):
        for winners, group in zip(results, pool):
            if a.self_check:
                proof = group[str(i)]
                replay(raw, x[i].tolist(), p.copy(), proof)
                winners[i] = str(i)
            else:
                hit = score(raw, x[i].tolist(), p, group.items())
                if hit is not None:
                    winners[i] = hit
        if i % 100 == 0:
            print(i, [len(w) for w in results], round(monotonic() - t, 1), flush=True)
    present = set()
    for winners, file in zip(results, a.menus):
        present.update(winners)
        print(
            file.name,
            len(winners),
            len(present),
            "of",
            len(x),
            round(monotonic() - t, 1),
        )
    a.out.write_text(
        json.dumps({"unpaid": np.flatnonzero(unpaid).tolist(), "hits": results}) + "\n"
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["source", "points", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    cli.add_argument("--self-check", action="store_true")
    run(cli.parse_args())
