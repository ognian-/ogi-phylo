"""Price a focal character on the laminar backbone of perfect binary characters."""

import argparse
from collections import Counter, defaultdict
from functools import cache
from pathlib import Path
from random import Random

import construct_records_bank as banks
import reach_records as rr
from construct_records import encode, require
from foundry_growth import POINT, prior, read, save


@cache
def merge(masks):
    """Minimum branching cost and allowed root states for a soft polytomy."""
    choices = [i for i in range(1, 16) if all(i & m for m in masks)]
    width = min(i.bit_count() for i in choices)
    states = 0
    for i in choices:
        if i.bit_count() == width:
            states |= i
    return width - 1, states


def backbone(codes, x):
    groups = defaultdict(list)
    for j, c in enumerate(codes):
        if not x[j] and max(c) == 1 and min(Counter(c).values()) > 1:
            groups[c].append(j)
    clades = {
        sum(1 << t for t, allele in enumerate(code) if allele): cols
        for code, cols in groups.items()
    }
    for a in clades:
        for b in clades:
            require(not (a & b and a & ~b and b & ~a), "incompatible binary splits")
    return clades


def score(code, blocks):
    """Calculate optimal changes over all refinements of nested clades."""
    states = {1 << t: 1 << value for t, value in enumerate(code)}
    total = 0
    for block in [*blocks, (1 << len(code)) - 1]:
        children = [s for s in states if s & block]
        delta, mask = merge(frozenset(states.pop(s) for s in children))
        total += delta
        states[block] = mask
    return total


def price(codes, x, reps, seed):
    blocks = backbone(codes, x)
    pending = sorted(blocks, key=lambda s: (s.bit_count(), s))
    out = {}
    print("forced", sum(map(len, blocks.values())), "clades", len(blocks), flush=True)
    rng = Random(seed)
    for j, c in enumerate(codes):
        if not x[j]:
            continue
        goal = max(c) + int(x[j])
        minimum = score(c, pending)
        if minimum <= goal:
            continue
        print("rejected", j + 1, minimum, goal, flush=True)
        choices = {}
        order = pending.copy()
        for iteration in range(reps):
            if iteration:
                rng.shuffle(order)
            active = pending.copy()
            for b in order:
                test = [a for a in active if a != b]
                if score(c, test) > goal:
                    active = test
            require(score(c, active) > goal, "shrink")
            support = tuple(sorted([j] + [rng.choice(blocks[b]) for b in active]))
            choices[support] = rr.debit(codes, support)
        out[j] = {
            "score": minimum,
            "goal": goal,
            "rows": [[list(s), n] for s, n in sorted(choices.items())],
        }
        print(
            "witnesses",
            len(choices),
            Counter((len(s), n) for s, n in choices.items()),
            flush=True,
        )
    return out


def run(root, extra, reps, seed, check):
    src = prior(root)
    codes = rr.columns(*rr.data(src / "wider" / "source.pb"))
    point = read(src / "joint.txt", POINT) if not extra else (root / extra).read_bytes()
    x = banks.decode(point, b"POINTS2")
    folder = root / Path(extra).parent if extra else root
    save(folder / "backbone.json", encode(price(codes, x[0], reps, seed)), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--extra")
    cli.add_argument("--reps", type=int, default=3)
    cli.add_argument("--seed", type=int, default=0)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root, args.extra, args.reps, args.seed, args.check)
