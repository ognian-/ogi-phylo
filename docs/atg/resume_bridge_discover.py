"""Price candidate panels from scratch. Write only independently repriced proposals."""

import argparse
import ctypes
import itertools
from collections import Counter
from pathlib import Path

import construct_points_check as checker
import construct_records_bank as banks
import numpy as np
from frontier_actions import require
from resume_bridge import columns, generator, ptr
from resume_bridge_cap import paths
from shift_points import wire
from shift_records_cells import fit


def pair_prices(library, sites, seq):
    # Local research interface, bounded to the archived input sizes.
    n, tips = seq.shape
    require(0 < n <= 8192 and 0 < tips <= 4096 and seq.max() < 4, "pair dimensions")
    offers = np.empty((n * (n - 1) // 2, 4), dtype=np.int32)
    count = ctypes.CDLL(str(library.resolve())).pairs(tips, n, ptr(seq), ptr(offers))
    i, j, debit, masks = offers[:count].T
    x, y = sites[i], sites[j]

    def price(p):
        gap = debit - p[x - 1] - p[y - 1]
        ids = np.flatnonzero(gap > 1e-6)
        ids = ids[np.argsort(-gap[ids], kind="stable")]
        anchors = np.unique(
            np.r_[
                np.unique(x[ids], return_index=True)[1],
                np.unique(y[ids], return_index=True)[1],
            ]
        )
        return {(int(x[k]), int(y[k])): int(debit[k]) for k in ids[anchors]}

    def ranks(key):
        a, b = key
        k = int(np.flatnonzero((x == a) & (y == b))[0])
        word = seq[i[k]] * 4 + seq[j[k]]
        return [
            int(np.flatnonzero(word == h)[0])
            for h in range(1, 16)
            if masks[k] & (1 << h)
        ]

    return price, ranks


def triple_ranks(key, columns):
    digits = [columns[k] for k in sorted(set(key))]
    for combo in itertools.product(*(range(1, int(s.max()) + 1) for s in digits)):
        valid = np.ones(len(digits[0]), bool)
        word = np.zeros(len(valid), np.uint8)
        for i, (s, v) in enumerate(zip(digits, combo, strict=True)):
            valid &= (s == 0) | (s == v)
            word += (s == v).astype(np.uint8) << i
        yield [
            int(np.flatnonzero(valid & (word == h))[0])
            for h in range(1, 8)
            if np.any(valid & (word == h))
        ]


def materialize(name, paid, rows, columns, ranks, stars):
    obs, ref = checker.observations(name)
    support, cache = {}, {}
    for key in sorted(paid):
        if len(key) == 2:
            choices = [ranks(key)]
        elif len(set(key)) == 4:
            choices = [stars[key]]
        else:
            choices = triple_ranks(key, columns)
        for choice in choices:
            selected = set(choice)
            for i in range(len(obs)):
                if len(selected) >= 4:
                    break
                selected.add(i)
            q = ("q", (tuple(sorted(selected)), tuple(sorted(Counter(key).items()))))
            try:
                a, h = checker.price(q, obs, ref, cache)
            except ValueError:
                continue
            if h >= rows[key]:
                support[q] = a, h
                break
        else:
            raise ValueError(f"unverified offer {key}")
    require(support, "no paid proposal")
    return wire(support, len(ref))


def run(args):
    folder, _ = paths(args.archive.resolve(), args.name)
    bank = banks.load(folder / "bank.txt")
    ids, seq = columns(args.name)
    lookup = dict(zip(ids, seq, strict=True))
    pair, ranks = pair_prices(args.library, ids, seq)
    triple = generator(args.name, args.library)
    rows, stars = {}, {}
    score, p, paid = fit(bank, rows, args.seconds)
    for mode, count in zip(("pairs", "triples", "mixed"), args.rounds, strict=True):
        if mode == "mixed" and count:
            rows = {k: rows[k] for k in paid}
        for step in range(count):
            if mode != "triples":
                rows.update(pair(p))
            if mode == "triples" or (mode == "mixed" and step % 3 == 2):
                rows.update(triple(p))
            if mode == "mixed":
                extra = triple.stars(p)
                rows.update({k: 3 for k in extra})
                stars.update(extra)
            result = fit(bank, rows, args.seconds)
            if result is None:
                print(mode, step, "LP limit", flush=True)
                break
            score, p, paid = result
            print(mode, step, len(rows), score, len(paid), flush=True)
    data = materialize(args.name, paid, rows, lookup, ranks, stars)
    with args.output.open("xb") as stream:
        stream.write(data)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("name", choices=("d1", "d7", "d8"))
    cli.add_argument("output", type=Path)
    cli.add_argument("--rounds", type=int, nargs=3, default=[4, 7, 1])
    cli.add_argument("--seconds", type=int, default=100)
    run(cli.parse_args())
