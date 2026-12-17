"""Reconstruct the exact parity obstruction on a d7 packing and its v5 receipt."""

import argparse
import json
from collections import Counter
from fractions import Fraction
from math import ceil
from pathlib import Path
from unittest.mock import patch

import response_proof
from construct_records import encode, require, sha
from foundry_growth import active_wire, decode, save, wire


def parity(total, prices, slacks, cols, target):
    """Build a dual row combination over GF(2), then check all coordinates."""
    gap = ceil(total) - total
    cheap = [k for k, w in prices.items() if w <= gap]
    require(
        min(prices.values()) >= 0 and all(w > 0 for _, w in slacks), "negative price"
    )
    system = [v % 2 for i, v in sorted(target.items())]
    for j, k in enumerate(cheap, 1):
        for i, v in cols[k].items():
            if v % 2:
                system[i] |= 1 << j
    pivots = {}
    for i, (_, cost) in sorted(enumerate(slacks), key=lambda t: -t[1][1]):
        if cost <= gap:
            continue
        row = system[i]
        chosen = 1 << i
        while row > 1:
            bit = row.bit_length()
            if bit not in pivots:
                pivots[bit] = row, chosen
                break
            v, other = pivots[bit]
            row ^= v
            chosen ^= other
        if row == 1:
            break
    else:
        raise ValueError("span has no threshold obstruction")
    selected = [i for i in target if (chosen >> i) & 1]
    require(sum(target[i] for i in selected) % 2 == 1, "even total")
    eligible = [w for w in prices.values() if w > gap]
    eligible.extend(w for _, w in slacks if w > gap)
    minimum = min(eligible)
    # Verify an ordinary integer dot product on every original column.
    # The elimination order and transient GF(2) basis are immaterial.
    actual = []
    for col, w in [*((cols[k], w) for k, w in prices.items()), *slacks]:
        if sum(v for i, v in col.items() if chosen >> i & 1) % 2:
            require(w >= minimum, "cheap odd coefficient")
            actual.append(w)
    require(minimum > gap and ceil(total + minimum) == 4247, "endpoint")
    return {
        "selected": selected,
        "rows": len(slacks),
        "free": len(cheap),
        "total": str(total),
        "gap": str(gap),
        "extra": str(minimum),
        "odd_min": str(min(actual)),
        "lower": ceil(total + minimum),
    }


def arithmetic(primitives, cuts, weights):
    loads = Counter()
    cols = {}
    target = {}
    slacks = []
    total = Fraction(3076)
    rows = primitives + cuts
    for i, (r, n, d) in enumerate(weights):
        value = Fraction(n, d)
        rhs, _, count, *terms = map(int, rows[r][0].split()[1:])
        require(value > 0 and len(terms) == 2 * count, "invalid mass")
        slacks.append(({i: -1}, value))
        target[i] = rhs
        total += value * rhs
        for j, c in zip(terms[::2], terms[1::2], strict=True):
            loads[j] += value * c
            cols.setdefault(j, {})[i] = c
    prices = {j: int(j < 15585) - v for j, v in loads.items()}
    return parity(total, prices, slacks, cols, target)


def prepare(root, source, tag, check):
    parent = root / source
    p, k = decode((parent / "bank.txt").read_bytes())
    rec = json.loads((parent / "caps.json").read_bytes())
    require(rec["bank"] == sha((parent / "bank.txt").read_bytes()), "source")
    q = rec["certificate"]["multipliers"]
    used = {i for i, n, d in q if i < len(p)}
    cuts = {i - len(p) for i, n, d in q if i >= len(p)}
    for j in cuts:
        used.update(map(int, k[j][1].split()[3::2]))
    kept = sorted(used | set(range(19474)))
    remap = {r: i for i, r in enumerate(kept)}
    prim = [p[i] for i in kept]
    cut = []
    for j in sorted(cuts | set(range(510))):
        remap[len(p) + j] = len(prim) + len(cut)
        r, a = k[j]
        code, d, n, *tail = a.split()
        for i in range(0, len(tail), 2):
            tail[i] = str(remap[int(tail[i])]).encode()
        cut.append((r, b" ".join((code, d, n, *tail))))
    masses = [[remap[i], n, d] for i, n, d in q]
    summary = arithmetic(prim, cut, masses)
    dest = root / tag
    raw = wire(prim, cut)
    save(dest / "bank.txt", raw, check)
    active = {remap[i] for i in used} | {remap[len(p) + j] for j in cuts}
    save(dest / "compact.txt", active_wire(raw, active), check)
    save(
        dest / "caps.json",
        encode(
            {
                "bank": sha(raw),
                "certificate": {"multipliers": masses},
                "threshold": summary,
            }
        ),
        check,
    )
    print(
        tag,
        "selected",
        len(summary["selected"]),
        {k: v for k, v in summary.items() if k != "selected"},
        flush=True,
    )


def audit(source, proof):
    """Reuse the existing independent parser with the threshold evaluator scoped to this call."""
    details = {}

    def evaluate(prices, slacks, cols, target, p, cap):
        require(p == 2 and cap > 0, "modulus")
        total = sum(w * target[i] for i, (_, w) in enumerate(slacks)) + Fraction(3076)
        details.update(parity(total, prices, slacks, cols, target))
        return Fraction(details["extra"]), len(slacks)

    with patch.object(response_proof.hybrid, "mod_extra", evaluate):
        result = response_proof.audit(source, proof)
    require(
        result["lower"] == details["lower"] and result["total"] == details["total"],
        "v5 threshold",
    )
    return {**result, "parity": details}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("source")
    cli.add_argument("tag")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    prepare(args.root, args.source, args.tag, args.check)
