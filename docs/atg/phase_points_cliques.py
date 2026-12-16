"""Price incompatible cliques against an ensemble of integer obstructions."""

import argparse
import json
from itertools import combinations
from math import ceil
from pathlib import Path
from random import Random

import numpy as np

import adapt_pack as pack
import adapt_pack_union as union
from flow_records import require
from flow_shape_check import forest
from response_records import encode

PRIOR = pack.hybrid.ARCHIVE / "atg-adapt.WyorJsxv"


def load(name, folder):
    x, rows, _ = pack.bank.load(name, folder)
    rows.update(union.collect(PRIOR / "separate", name, 2))
    pack.bank.add(rows, json.loads((PRIOR / "face" / name / "shapes.json").read_text()))
    for d in ("t1", "long-" + name):
        for p in sorted((PRIOR / "pack" / d / name).glob("round-*.json")):
            union.add_support(x, rows, json.loads(p.read_bytes()))
    native = pack.Native(name, PRIOR / "separate/runner")
    return x, rows, native


def graph(native):
    # The reference belongs to all default cells. Every conflict requires
    # at least one named taxon differing from the reference at both sites.
    masks = pack.masks(native)
    seen = [0] * native.leaves
    neighbors = {i: 0 for i in masks}
    for i, pairs in masks.items():
        candidates = 0
        parts = list(map(int, native.static[i - 1][1].split()))
        for j in parts[::2]:
            candidates |= seen[j]
            seen[j] |= 1 << i
        while candidates:
            low = candidates & -candidates
            j = low.bit_length() - 1
            if any(
                a & c and b & c and a & d and b & d
                for a, b in pairs
                for c, d in masks[j]
            ):
                neighbors[i] |= low
                neighbors[j] |= 1 << i
            candidates ^= low
    return masks, neighbors


def bits(x):
    while x:
        k = x & -x
        yield k.bit_length() - 1
        x ^= k


def panel(masks, sites, leaves):
    # For each edge preserve one four-gamete conflict. The fixed reference
    # already covers cells that contain it. Use a named leaf in as many
    # remaining cells as possible.
    named = (1 << leaves) - 1
    cells = set()
    for i, j in combinations(sites, 2):
        hit = False
        for a, b in masks[i]:
            for c, d in masks[j]:
                if a & c and b & c and a & d and b & d:
                    cells.update(v for v in (a & c, b & c, a & d, b & d) if v <= named)
                    hit = True
                    break
            if hit:
                break
        require(hit, "missing conflict")
    chosen = 0
    while cells and chosen.bit_count() < 7:
        # Bit-parallel thresholding within the rarest outstanding cell.
        domain = min(cells, key=lambda x: (x.bit_count(), x))
        counts = [domain]
        for c in cells:
            if c & domain:
                counts.append(0)
                for k in range(len(counts) - 1, 0, -1):
                    counts[k] |= counts[k - 1] & c
                if not counts[-1]:
                    counts.pop()
        p = counts[-1] & -counts[-1]
        chosen |= p
        cells = {v for v in cells if not v & p}
    while chosen.bit_count() < 4:
        chosen |= (chosen + 1) & ~chosen
    return tuple(bits(chosen))


def codes(native):
    x = []
    for head, tail in native.static:
        ref, _ = map(int, head.split())
        row = [ref] * (native.leaves + 1)
        fields = list(map(int, tail.split()))
        for i, v in zip(fields[::2], fields[1::2], strict=True):
            row[i] = v
        x.append(row)
    return x


def fitch(word):
    n = len(word) - 1
    _, joins = forest(n)
    v = np.empty((2 * n - 1, len(joins)), dtype=np.uint8)
    v[:n] = np.array(word[:-1])[:, None]
    score = np.zeros(len(joins), dtype=np.int8)
    t = np.arange(len(joins))
    for k in range(n - 1):
        a, b = v[joins[:, k, 0], t], v[joins[:, k, 1], t]
        both = a & b
        score += both == 0
        v[n + k] = np.where(both, both, a | b)
    score += (v[-1] & word[-1]) == 0
    score -= len(set(word)) - 1
    return score


def candidates(native, masks, neighbors, prices, points, rng, limit):
    under = [i for i in masks if prices.get(i, 0) < 1 - 1e-8 and neighbors[i]]
    support = sum(1 << i for i in under)
    for turn in range(5):
        used = 0
        order = sorted(
            under,
            key=lambda i: (
                prices.get(i, 0) + 0.4 * bool(points[turn].get(i)) + rng.random() * 0.8
            ),
        )
        for i in order:
            if used >> i & 1:
                continue
            available = support & ~used & neighbors[i]
            sites = [i]
            while available and len(sites) < limit:
                j = next(k for k in order if (available >> k) & 1)
                sites.append(j)
                available &= neighbors[j]
            if len(sites) > 1:
                used |= sum(1 << k for k in sites)
                yield tuple(sorted(sites))


def separate(native, x, masks, neighbors, prices, points, rows, seed, cache):
    rng = Random(seed)
    before = len(rows)
    new = {}
    rng.shuffle(points)
    for sites in candidates(
        native, masks, neighbors, prices, points, rng, 5 + seed % 3
    ):
        if len(sites) < 3:
            if sum(prices.get(i, 0) for i in sites) < 1 - 1e-7:
                key = pack.edge(masks, native.leaves, *sites)
                rows[key] = dict.fromkeys(sites, 1), 1
            continue
        if sum(prices.get(i, 0) for i in sites) >= len(sites) - 1 - 1e-7:
            continue
        ranks = panel(masks, sites, native.leaves)
        key = "q", (ranks, tuple((i, 1) for i in sites))
        if key in rows or key in new:
            continue
        scores = []
        for i in sites:
            code = tuple(x[i - 1][r] for r in (*ranks, -1))
            ids = {}
            word = tuple(ids.setdefault(s, 1 << len(ids)) for s in code)
            if word not in cache:
                cache[word] = fitch(word)
            scores.append(cache[word])
        rhs = int(np.sum(scores, axis=0, dtype=np.int16).min())
        if rhs > sum(prices.get(i, 0) for i in sites) + 1e-7:
            new[key] = dict.fromkeys(sites, 1), rhs
    rows.update(new)
    return len(rows) - before, len(new)


def run(args, name):
    folder = args.out / name
    folder.mkdir()
    x, rows, native = load(name, folder)
    source = args.points / (name + ".json")
    points = [
        {k: v for k, v in point if type(k) is int}
        for point in json.loads(source.read_text())["points"]
    ]
    print(name, "loaded", len(rows), flush=True)
    masks, neighbors = graph(native)
    data = codes(native)
    cache = {}
    best = None
    for i in range(args.rounds + 1):
        z, m, prices = pack.hs.propose(x, rows)
        obj = pack.proposal(x, rows, m, z)
        print(name, i, str(z), float(z), ceil(z), len(m), flush=True)
        (folder / f"round-{i}.json").write_bytes(encode(obj))
        if best is None or z > best:
            best = z
            chosen = obj
        if i == args.rounds:
            break
        stats = separate(
            native, data, masks, neighbors, prices, points, rows, 701 + i, cache
        )
        print(name, i, "added", stats, "cache", len(cache), flush=True)
        if i % 2 == 1:
            pack.flow_bank.cuts(rows, prices, 711 + i)
    pack.publish(args, name, chosen, ceil(best))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("points", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--rounds", type=int, default=5)
    cli.add_argument(
        "--binary",
        type=Path,
        default=pack.hybrid.ARCHIVE
        / "atg-native-adapt.VO62Qkr5/final/install/bin/larch3",
    )
    cli.add_argument("--cases", nargs="+", default=["d1", "d3", "d4"])
    args = cli.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "logs").mkdir(exist_ok=True)
    for name in args.cases:
        run(args, name)


if __name__ == "__main__":
    main()
