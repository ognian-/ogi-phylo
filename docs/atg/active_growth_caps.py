"""Price the complete and retained d7 checkpoints after discovery, separately."""

import argparse
import json
import warnings
from collections import Counter
from dataclasses import replace
from fractions import Fraction
from pathlib import Path

import construct_counter_ceiling as caps
import construct_records_pack as refit
import numpy as np
from active_growth import compact_index, lineage
from construct_records import encode, require, sha
from scipy.optimize import Bounds, LinearConstraint, milp


def dormant(path, bank, active, den, prices):
    """Challenge the saved full bank with one exact retained-system cover."""
    coords = dict(prices)
    payload = (path / "bank.txt").read_bytes().splitlines()[len(bank.rhs) + 1 :]
    tested = Counter()
    missed = Counter()
    misses = []
    for i, (rhs, terms) in enumerate(caps.equations(bank)):
        if i in active:
            continue
        prefix = payload[i].split()
        family = "K" if prefix[0] == b"K" else "P" + prefix[1].decode()
        tested[family] += 1
        gap = den * rhs - sum(coords.get(c, 0) * v for c, v in terms)
        if gap > 0:
            missed[family] += 1
            scale = max(1, max(abs(v) for _, v in terms))
            misses.append((Fraction(gap, den * scale), i))
    result = {
        "tested": dict(tested),
        "missed": dict(missed),
        "violations": len(misses),
        "above_tolerance": sum(g > Fraction(1, 10**8) for g, _ in misses),
        "highest": [
            [i, str(g)]
            for g, i in sorted(misses, key=lambda pair: (-pair[0], pair[1]))[:10]
        ],
    }
    print(
        path.name,
        "dormant",
        result["violations"],
        "above tolerance",
        result["above_tolerance"],
        result["missed"],
        flush=True,
    )
    (path / "dormant.json").write_bytes(encode(result))


def clip(path, name, bank, check, cap, d, prices):
    """Bracket an LP without exporting any weights to the native search."""
    dest = path / ("packing-" + name + ".json")
    if check:
        weights = json.loads(dest.read_bytes())["weights"]
    else:
        # A retained row may have a tiny slack after grid rounding. Limit
        # this diagnostic fit to the near-tight equations of the saved
        # rational cover. Check the final loads against the original bank.
        coords = dict(prices)
        rows = [
            i
            for i, (rhs, terms) in enumerate(caps.equations(bank))
            if (sum(coords.get(c, 0) * v for c, v in terms) - d * rhs) * 10**6 <= d
        ]
        small = replace(bank, rows=bank.rows[rows], rhs=bank.rhs[rows])
        info, values = refit.solve(small, 45)
        require(values is not None, info)
        picked = refit.clip(*refit.active(small, values))
        weights = sorted(
            [rows[i], w.numerator, w.denominator] for i, w in picked.items()
        )
    costs = Counter()
    value = Fraction(bank.base)
    last = -1
    for i, n, scale in weights:
        require(last < i < len(bank.rhs) and n > 0 and scale > 0, "invalid mass")
        last = i
        x = Fraction(n, scale)
        value += int(bank.rhs[i]) * x
        a, b = bank.rows.indptr[i : i + 2]
        for k in range(a, b):
            costs[int(bank.rows.indices[k])] += int(bank.rows.data[k]) * x
    require(
        all(v <= int(j < bank.sites) for j, v in costs.items()) and value <= cap,
        "packing",
    )
    payload = encode(
        {"scope": name, "value": str(value), "cap": str(cap), "weights": weights}
    )
    if not check:
        dest.write_bytes(payload)
    require(dest.read_bytes() == payload, "changed packing")
    print(path.name, name, "diagnostic feasible", float(value), flush=True)


def integer_cover(path, bank, d, prices):
    """Keep integral coordinates fixed and allow each fraction to round either way."""
    whole = np.zeros(bank.columns, dtype=np.int64)
    fractional = []
    for c, v in prices:
        whole[c] = v // d
        if v % d:
            fractional.append(c)
    if fractional:
        a = bank.rows[:, fractional]
        low = bank.rhs - bank.rows @ whole
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            fit = milp(
                (np.array(fractional) < bank.sites).astype(float),
                integrality=1,
                bounds=Bounds(0, 1),
                constraints=LinearConstraint(a, low, np.inf),
                options={"threads": 1, "time_limit": 5},
            )
        require(fit.x is not None, "no feasible rounding recovered")
        whole[fractional] += np.rint(fit.x).astype(np.int64)
    value = int(bank.verify(whole[None, :])[0])
    saved = path / "integer-cover.txt"
    saved.write_bytes(caps.banks.wire(whole[None, :]))
    print(path.name, "integer", len(fractional), value, flush=True)


def run(root, tag, check, pack, rounding):
    path = root / tag
    rows = list(lineage(root, tag))
    s = rows[0][1]
    bank = caps.banks.load(path / "bank.txt")
    views = {"full": bank}
    info = {
        "bank": sha((path / "bank.txt").read_bytes()),
        "native_raw": str(Fraction(s["pack_n"], s["pack_d"])),
    }
    if (path / "compact.txt").exists():
        compact_index(path)
        ordinals = [
            int(line.split()[1])
            for line in (path / "compact.txt").read_text().splitlines()[1:]
        ]
        views["compact"] = replace(
            bank, rows=bank.rows[ordinals], rhs=bank.rhs[ordinals]
        )
        info["compact"] = sha((path / "compact.txt").read_bytes())
    for name, b in views.items():
        dest = path / ("cap-" + name + ".json")
        retained = check or (pack and dest.exists())
        if retained:
            rec = json.loads(dest.read_bytes())
            d, prices = rec["denominator"], rec["prices"]
        else:
            d, prices = caps.primal(b, "highs-ipm")
        cap = caps.validate(b, d, prices)
        obj = {
            **info,
            "scope": name,
            "rows": len(b.rhs),
            "denominator": d,
            "prices": prices,
            "cap": str(cap),
        }
        if not retained:
            dest.write_bytes(encode(obj))
        require(dest.read_bytes() == encode(obj), "cap payload")
        print(tag, name, info["native_raw"], str(cap), float(cap), flush=True)
        if name == "compact":
            dormant(path, bank, set(ordinals), d, prices)
        if pack:
            clip(path, name, b, check, cap, d, prices)
        if rounding and name == "full":
            integer_cover(path, b, d, prices)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("tags", nargs="+")
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--pack", action="store_true")
    cli.add_argument("--round", action="store_true")
    args = cli.parse_args()
    for trial in args.tags:
        run(args.root, trial, args.check, args.pack, args.round)
