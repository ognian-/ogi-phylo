"""Pair focal labels, then price the best unit occupancy support on forced splits."""

import argparse
import subprocess
from collections import Counter
from math import comb
from pathlib import Path

import construct_records_bank as banks
import reach_records as rr
from construct_records import encode, require
from foundry_growth import POINT, prior, read, save
from foundry_growth_backbone import backbone


def run(root, extra):
    src = prior(root)
    codes = rr.columns(*rr.data(src / "wider" / "source.pb"))
    point = read(src / "joint.txt", POINT) if not extra else (root / extra).read_bytes()
    x = banks.decode(point, b"POINTS2")[0]
    out, tested, count = search(root / "pair", codes, x)
    folder = (root / extra).parent if extra else root
    save(folder / "pairs.json", encode(out), False)
    print(
        "uncapped",
        count,
        "checked",
        tested,
        "violations",
        len(out),
        out[:4],
        flush=True,
    )


def search(pair, codes, x, triples=False):
    tips = len(codes[0])
    blocks = backbone(codes, x)
    clades = sorted(blocks, key=lambda s: (s.bit_count(), s)) + [(1 << tips) - 1]
    focal = [
        j
        for j, c in enumerate(codes)
        if x[j] and tips - max(Counter(c).values()) > max(c)
    ]
    if not focal:
        return [], 0, 0
    text = [f"{tips} {len(focal)} {len(clades)}"]
    for s in clades:
        p = next(
            (k for k, t in enumerate(clades) if s != t and not s & ~t), len(clades)
        )
        text.append(f"{blocks.get(s, [-1])[0]} {p}")
    for t in range(tips):
        text.append(str(next(i for i, s in enumerate(clades) if s >> t & 1)))
    for j in focal:
        text.append(" ".join(map(str, [j, max(codes[j]) + int(x[j]), *codes[j]])))
    args = [pair, "--triples"] if triples else [pair]
    raw = subprocess.check_output(args, input=("\n".join(text) + "\n").encode())
    out = []
    for line in raw.splitlines():
        threshold, *indices = map(int, line.split())
        split = 3 if triples else 2
        keep = set(indices[:split])
        cols = tuple(sorted(set(indices)))
        if len(cols) > 32:
            continue
        debit = rr.debit(codes, cols)
        require(debit == threshold - sum(max(codes[j]) for j in keep), "DP score")
        require(debit > sum(int(x[j]) for j in cols), "cut")
        out.append([list(cols), debit])
    tested = comb(len(focal), 3) if triples else comb(len(focal) + 1, 2)
    return out, tested, len(raw.splitlines())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--extra")
    args = cli.parse_args()
    run(args.root, args.extra)
