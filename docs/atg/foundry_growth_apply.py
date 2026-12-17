"""Append violated all-tip occupancy rows to the d7 checkpoint under study."""

import argparse
import json
from pathlib import Path

import construct_records_bank as banks
import numpy as np
import reach_records as rr
from active_growth_caps import integer_cover
from construct_records import encode, require, sha
from foundry_growth import (
    PINS,
    POINT,
    active_wire,
    decode,
    fit,
    prior,
    read,
    save,
    verify,
    wire,
)


def build(root, tag, base, extra, check, pairs=False):
    parent = prior(root)
    src = parent / base if base in PINS else root / base
    primitives, cuts = decode((src / "bank.txt").read_bytes())
    active = {
        int(line.split()[1])
        for line in (src / "compact.txt").read_bytes().splitlines()[1:]
    }
    folder = root / tag
    codes = rr.columns(*rr.data(parent / "wider" / "source.pb"))
    rows = {}
    effects = []
    residual = []
    for point in ["", *extra]:
        path = (root / point).parent if point else root
        old = (
            (root / point).read_bytes() if point else read(parent / "joint.txt", POINT)
        )
        x = banks.decode(old, b"POINTS2")[0]
        proposals = (
            {"pairs": {"rows": json.loads((path / "pairs.json").read_bytes())}}
            if pairs
            else json.loads((path / "backbone.json").read_bytes())
        )
        if pairs:
            # Positive charges occur only on focal sites. A support with
            # one such site comes from the diagonal of the compound scan.
            offered = proposals["pairs"]["rows"]
            foci = [[j for j in cols if x[j]] for cols, _ in offered]
            single = {a[0] for a in foci if len(a) == 1}
            remaining = [
                r
                for r, a in zip(offered, foci, strict=True)
                if not single.intersection(a)
            ]
            effects.append(
                {
                    "point": point or "original",
                    "singles": [j + 1 for j in sorted(single)],
                    "offered": len(offered),
                    "residual": len(remaining),
                }
            )
            residual.append(remaining)
        for test in proposals.values():
            for cols, debit in test["rows"]:
                cols = tuple(cols)
                require(debit == rr.debit(codes, cols), "wrong debit")
                if debit <= sum(int(x[j]) for j in cols):
                    continue
                label = f"P 5 {debit} {len(cols)} " + " ".join(
                    f"{j + 1} 1" for j in cols
                )
                row = rr.record(dict.fromkeys(cols, 1), debit)
                rows[(row.encode(), label.encode())] = True
    orig = set(primitives)
    add = [r for r in rows if r not in orig]
    n = len(primitives)
    active = {j if j < n else j + len(add) for j in active}
    active.update(range(n, n + len(add)))
    raw = wire(primitives + add, cuts)
    save(folder / "bank.txt", raw, check)
    save(folder / "compact.txt", active_wire(raw, active), check)
    if pairs:
        # Distinguish the effect of this pair on the fresh challenger
        # from the other additions made earlier in the batch.
        challenger = banks.decode((root / extra[-1]).read_bytes(), b"POINTS2")
        bank = banks.load(folder / "bank.txt")
        misses = np.flatnonzero(bank.evaluate(challenger)[:, 0] < 0).tolist()
        require(
            bank.objective(challenger).tolist() == [4246] and len(misses) == 1,
            "pair ablation",
        )
        i = misses[0]
        require(
            i >= n and all(len(r) == 1 and r == residual[0] for r in residual),
            "unique residual",
        )
        cols, debit = residual[0][0]
        require(
            add[i - n][0] == rr.record(dict.fromkeys(cols, 1), debit).encode(),
            "unique rejection",
        )
        save(
            folder / "ablation.json",
            encode(
                {
                    "ordinal": i,
                    "rows": len(bank.rhs),
                    "debit": debit,
                    "sites": [j + 1 for j in cols],
                    "effects": effects,
                    "budget": 4246,
                    "bank": sha(raw),
                }
            ),
            check,
        )
    print("added", len(add), len(active), flush=True)
    return folder


def solve(folder, check):
    bank = banks.load(folder / "bank.txt")
    path = folder / "caps.json"
    rec = json.loads(path.read_bytes())["certificate"] if check else fit(bank)
    lo, hi = verify(bank, rec)
    save(
        path,
        encode(
            {
                "certificate": rec,
                "bank": sha((folder / "bank.txt").read_bytes()),
                "lo": str(lo),
                "hi": str(hi),
            }
        ),
        check,
    )
    print("range", float(lo), float(hi), flush=True)
    if (folder / "ablation.json").exists():
        ordinal = json.loads((folder / "ablation.json").read_bytes())["ordinal"]
        weights = {i: (n, d) for i, n, d in rec["multipliers"]}
        print("decisive weight", weights.get(ordinal), flush=True)
    if not check:
        integer_cover(folder, bank, rec["denominator"], rec["prices"])
    if (folder / "integer-cover.txt").exists():
        print(
            "integer",
            bank.verify(
                banks.decode((folder / "integer-cover.txt").read_bytes(), b"POINTS2")
            ),
            flush=True,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("tag")
    cli.add_argument("--base", default="wider")
    cli.add_argument("--extra", action="append", default=[])
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--pairs", action="store_true")
    cli.add_argument("--solve", action="store_true")
    args = cli.parse_args()
    folder = build(args.root, args.tag, args.base, args.extra, args.check, args.pairs)
    if args.solve:
        solve(folder, args.check)
