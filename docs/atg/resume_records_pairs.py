"""Check the unrestricted two-character packing ceiling on the merged historical banks."""

import argparse
import json
from fractions import Fraction as Q
from functools import cache
from pathlib import Path

import construct_counter_ceiling as prices
import construct_points_check as checker
import construct_records_bank as banks
import numpy as np
from resume_records import encode, frozen, read, require, sha
from resume_records_int import packing_limits
from shift_records import PREVIOUS, RUN


def union(paths):
    """Deduplicate identical primitive recipes, remapping the rounded-cut references."""
    main, cuts, loc = {}, {}, {}
    header = None
    for path in paths:
        lines = path.read_bytes().splitlines()
        tag, sites, cols, base, n, k = lines[0].split()
        if header is None:
            header = [tag, sites, cols, base]
        require(header == [tag, sites, cols, base] and tag == b"BANK1", "dimensions")
        n, k = int(n), int(k)
        rows = lines[1 : 1 + n + k]
        require(len(lines) == 1 + 2 * (n + k), "row count")
        remap = []
        for key, val in zip(lines[1 + n + k : 1 + 2 * n + k], rows[:n], strict=True):
            loc.setdefault(key, len(main))
            require(main.setdefault(key, val) == val, "primitive mismatch")
            remap.append(loc[key])
        for key, val in zip(lines[1 + 2 * n + k :], rows[n:], strict=True):
            u, d, count, *pairs = key.split()
            terms = sorted(
                (remap[int(i)], int(w))
                for i, w in zip(pairs[::2], pairs[1::2], strict=True)
            )
            new = b" ".join([u, d, count] + [str(v).encode() for t in terms for v in t])
            require(cuts.setdefault(new, val) == val, "cut mismatch")
    return b"\n".join(
        [
            b" ".join([*header, str(len(main)).encode(), str(len(cuts)).encode()]),
            *main.values(),
            *cuts.values(),
            *main,
            *cuts,
            b"",
        ]
    )


def merged(root, name):
    archive = root / PREVIOUS / "records"
    pins = json.loads(read(archive / "run.json", RUN))["files"]
    paths = [frozen(root, f"{name}/{mode}/bank.txt") for mode in ("all", "expanded")]
    for phase in ("third", "frozen"):
        key = f"{name}/{phase}/bank.txt"
        read(archive / key, pins[key])
        paths.append(archive / key)
    return union(paths)


def masks(obs, ref):
    """Only states appearing at least twice can lie on a cycle."""
    by = {}
    for j, row in enumerate(obs):
        for i, state in row.items():
            r = ref[i - 1]
            col = by.setdefault(i, {r: (1 << (len(obs) + 1)) - 1})
            col[r] ^= 1 << j
            col[state] = col.get(state, 0) | 1 << j
    keep = {}
    for i, col in by.items():
        labels = [v for v in col.values() if v.bit_count() >= 2]
        if len(labels) >= 2:
            keep[i - 1] = labels
    return keep


@cache
def cycles(words):
    """Scan all present gametes of a bipartite graph on at most eight vertices."""
    sets = [1 << i for i in range(8)]
    debit = 0
    for i, row in enumerate(words):
        for j in range(4):
            if row >> j & 1:
                if sets[i] == sets[4 + j]:
                    debit += 1
                else:
                    both = sets[i] | sets[4 + j]
                    sets = [both if s & both else s for s in sets]
    return debit


def check_pairs(obs, ref, d, x):
    states = masks(obs, ref)
    tested = positive = 0
    largest = 0
    items = list(states.items())
    for i, (a, left) in enumerate(items):
        for j in range(i):
            b, right = items[j]
            words = tuple(
                sum(1 << k for k, y in enumerate(right) if u & y) for u in left
            )
            debit = cycles(words)
            require(x[a] + x[b] >= debit * d, "uncovered pair")
            largest = max(largest, debit)
            tested += 1
            positive += int(debit > 0)
    return {
        "informative": len(items),
        "pairs": tested,
        "positive": positive,
        "largest": largest,
    }


def verify(root, study, name, check):
    path = study / "pool" / name / "union.txt"
    require(path.read_bytes() == merged(root, name), "changed merge")
    bank = banks.load(path)
    sol = json.loads(path.with_suffix(".json").read_bytes())
    lower = packing_limits(path, bank, sol, 7935 if name == "d3" else 11043)[0]
    target = path.with_suffix(".cover.json")
    if not check:
        if name == "d3":
            data = np.load(study / "cover3.npz")
            d, x = int(data["d"]), data["v"].tolist()
        else:
            d = 1744
            x = (
                np.rint(d * np.load(path.with_suffix(".full.prices.npz"))["x"])
                .astype(np.int64)
                .tolist()
            )
        witness = {"d": d, "values": [[j, v] for j, v in enumerate(x) if v]}
        target.write_bytes(encode(witness))
    witness = json.loads(target.read_bytes())
    d = witness["d"]
    x = [0] * bank.columns
    for j, v in witness["values"]:
        x[j] = v
    upper = prices.validate(bank, d, witness["values"])
    require(lower == upper == Q(sol["total"]), "exact LP")
    result = {
        "case": name,
        "bank": sha(path.read_bytes()),
        "rows": len(bank.rhs),
        "value": str(lower),
        "denominator": d,
        "witness": sha(target.read_bytes()),
        **check_pairs(*checker.observations(name), d, x),
    }
    dest = path.with_suffix(".audit.json")
    if not check:
        dest.write_bytes(encode(result))
    require(json.loads(dest.read_bytes()) == result, "pair verification")
    print(result, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cases", nargs="+", default=["d4", "d3"])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name in args.cases:
        verify(args.archive, args.study, name, args.check)
