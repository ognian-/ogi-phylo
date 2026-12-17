"""Reprice d7 compound supports over their entire equivalent-site orbits."""

import argparse
import json
from collections import defaultdict
from dataclasses import replace
from itertools import product
from pathlib import Path

import construct_records_bank as banks
import numpy as np
import reach_records as rr
from construct_records import encode, require, sha
from foundry_growth import active_wire, decode, fit, prior, save, verify, wire


def extend(root, check):
    parent = root / "jointpairs"
    source = prior(root) / "wider" / "source.pb"
    codes = rr.columns(*rr.data(source))
    old = json.loads((parent / "caps.json").read_bytes())["certificate"]
    p, k = decode((parent / "bank.txt").read_bytes())
    original = len(p)
    classes = defaultdict(list)
    for j, c in enumerate(codes):
        classes[c].append(j)
    seen = set(p)
    for cols, b in json.loads((root / "joint" / "pairs.json").read_bytes()):
        for chosen in product(*(classes[codes[j]] for j in cols)):
            alt = tuple(sorted(chosen))
            require(rr.debit(codes, alt) == b, "alias debit")
            label = f"P 5 {b} {len(alt)} " + " ".join(f"{j + 1} 1" for j in alt)
            row = rr.record(dict.fromkeys(alt, 1), b)
            if (row.encode(), label.encode()) in seen:
                continue
            p.append((row.encode(), label.encode()))
            seen.add(p[-1])
    folder = root / "orbit"
    raw = wire(p, k)
    save(folder / "bank.txt", raw, check)
    print("extra", len(p) - original, flush=True)
    bank = banks.load(folder / "bank.txt")
    idx = {
        i if i < original else i + len(p) - original for i, n, d in old["multipliers"]
    }
    idx.update(range(original, len(p)))
    path = folder / "caps.json"
    if check:
        rec = json.loads(path.read_bytes())["certificate"]
    else:
        for iteration in range(32):
            rows = sorted(idx)
            part = replace(bank, rows=bank.rows[rows], rhs=bank.rhs[rows])
            rec = fit(part)
            lo, hi = verify(part, rec)
            print("round", iteration, len(rows), float(lo), float(hi), flush=True)
            x = np.zeros(bank.columns)
            for j, q in rec["prices"]:
                x[j] = q / rec["denominator"]
            slack = bank.rows @ x - bank.rhs
            bad = np.flatnonzero(slack < -1e-8)
            if lo > 4246 or not len(bad):
                rec["multipliers"] = [[rows[i], n, d] for i, n, d in rec["multipliers"]]
                rec["subset"] = rows
                break
            idx.update(bad[np.argsort(slack[bad], kind="stable")[:400]].tolist())
        else:
            raise RuntimeError("iteration limit")
    rows = rec["subset"]
    pos = {r: i for i, r in enumerate(rows)}
    part = replace(bank, rows=bank.rows[rows], rhs=bank.rhs[rows])
    lo, hi = verify(
        part, {**rec, "multipliers": [[pos[i], n, d] for i, n, d in rec["multipliers"]]}
    )
    print("checked", len(rows), float(lo), float(hi), flush=True)
    active = set(rows)
    for i in rows:
        if i >= len(p):
            active.update(map(int, k[i - len(p)][1].split()[3::2]))
    save(folder / "compact.txt", active_wire(raw, active), check)
    save(
        path,
        encode(
            {"certificate": rec, "bank": sha(raw), "lo": str(lo), "subset_hi": str(hi)}
        ),
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    extend(args.root, args.check)
