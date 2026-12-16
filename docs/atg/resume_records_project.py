"""Reconstruct active projection witnesses and issue an exact Larch3 receipt."""

import argparse
import json
from collections import Counter
from itertools import combinations, product
from pathlib import Path

import construct_points_check as checker
import construct_records_bank as banks
import construct_records_pack as refit
import numpy as np
from resume_bridge import columns
from resume_records import PREVIOUS, encode, history, inputs, require, sha
from shift_points import wire


def materialize(obs, ref, seq, factors, rhs, cache):
    words = [seq[i] for i in sorted(set(factors))]

    def candidates():
        if len(words) == 2:
            cells = words[0] * 4 + words[1]
            reps = [int(np.flatnonzero(cells == v)[0]) for v in np.unique(cells) if v]
            for n in range(3, min(7, len(reps)) + 1):
                yield from combinations(reps, n)
            return
        require(len(words) == 3, "arity")
        for values in product(*(range(1, int(s.max()) + 1) for s in words)):
            valid = np.ones(len(obs), bool)
            code = np.zeros(len(obs), dtype=np.uint8)
            for j, (s, v) in enumerate(zip(words, values, strict=True)):
                valid &= (s == 0) | (s == v)
                code += (s == v).astype(np.uint8) << j
            yield [
                int(np.flatnonzero(valid & (code == v))[0])
                for v in np.unique(code[valid])
                if v
            ]

    for tips in candidates():
        names = set(tips)
        while len(names) < 4:
            names.add(next(j for j in range(len(obs)) if j not in names))
        key = ("q", (tuple(sorted(names)), tuple(sorted(Counter(factors).items()))))
        try:
            a, b = checker.price(key, obs, ref, cache)
        except ValueError:
            continue
        if b == rhs:
            return key, (a, b)
    raise ValueError((factors, rhs))


def append(path, rows):
    raw = path.read_bytes().splitlines()
    header = raw[0].split()
    n, k = map(int, header[-2:])
    header[-2] = str(n + len(rows)).encode()
    records = raw[1 : 1 + n + k]
    recipes = raw[1 + n + k :]

    def lines(tag, data):
        return tag.encode() + b" " + b" ".join(str(x).encode() for x in data)

    added, keys = [], []
    for (_, (tips, factors)), (_, rhs) in rows.items():
        added.append(
            lines(
                "R",
                [rhs, 1, len(factors), *(u for i, w in factors for u in (i - 1, w))],
            )
        )
        keys.append(
            lines(
                "P",
                [
                    4,
                    len(tips),
                    len(tips) + len(factors),
                    *(u for t in tips for u in (0, t)),
                    *(u for row in factors for u in row),
                ],
            )
        )
    return (
        n,
        k,
        b"\n".join(
            [
                b" ".join(header),
                *records[:n],
                *added,
                *records[n:],
                *recipes[:n],
                *keys,
                *recipes[n:],
                b"",
            ]
        ),
    )


def recover(root, study, name, binary, out, stem, check, source):
    dst = out / name
    if not check:
        dst.mkdir(parents=True)
        (out / "logs").mkdir(exist_ok=True)
        (out / "verify.l3").write_text(history.SCRIPT)

    def save(filename, blob):
        if not check:
            (dst / filename).write_bytes(blob)
        require((dst / filename).read_bytes() == blob, filename)

    path = study / "pool" / name / "union.txt"
    spec = inputs(root)[name]
    if check or source:
        origin = source / name if source else dst
        raw = (origin / "pricing.json").read_bytes()
        model = (origin / "prices.npz").read_bytes()
    else:
        raw = path.with_suffix(f".{stem}.json").read_bytes()
        model = path.with_suffix(f".{stem}.npz").read_bytes()
    save("prices.npz", model)
    save("pricing.json", raw)
    prices = json.loads(raw)
    stars = {tuple(k): tuple(v) for k, v in prices.get("stars", [])}
    require(prices["steps"][-1]["status"] == 7, "unsolved snapshot")
    y = np.load(dst / "prices.npz")["y"]
    bank = banks.load(path)
    require(len(bank.rhs) + len(prices["rows"]) == len(y), "dimensions")
    obs, ref = checker.observations(name)
    seq = dict(zip(*columns(name), strict=True))
    cache, rows, weights = {}, {}, []
    for (factors, debit), mass in zip(prices["rows"], y[len(bank.rhs) :], strict=True):
        if mass <= 1e-10:
            continue
        if tuple(factors) in stars:
            key = ("q", (stars[tuple(factors)], tuple((i, 1) for i in factors)))
            value = checker.price(key, obs, ref, cache)
            require(value[1] == debit, "star mismatch")
        else:
            key, value = materialize(obs, ref, seq, factors, debit, cache)
        require(key not in rows, "duplicate projection")
        rows[key] = value
        weights.append(mass)
    save("pool.txt", wire(rows, bank.sites))
    n, k, joined = append(path, rows)
    file = dst / "bank.txt"
    save("bank.txt", joined)
    solution = refit.charge(file, banks.load(file), np.r_[y[:n], weights, y[n : n + k]])
    save("solution.json", encode(solution))
    summary = {
        "case": name,
        "prior": int(spec["lower"]),
        "bank": sha(path.read_bytes()),
        "rows": len(rows),
        "price": prices["steps"][-1],
        **{k: solution[k] for k in ("method", "total", "bonus", "endpoint")},
    }
    print(summary, flush=True)
    if solution["endpoint"] > int(spec["lower"]):
        if check:
            summary["receipt"] = sha((dst / "proof.txt").read_bytes())
        else:
            result = refit.publish(root, out, binary, spec, name, solution)
            summary["receipt"] = result["proof_sha256"]
    save("summary.json", encode(summary))
    print(summary, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("case")
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--snapshot", type=Path)
    cli.add_argument("--stem", choices=["tri", "star"], default="tri")
    args = cli.parse_args()
    root = args.study.resolve().parents[1]
    core = (
        args.binary.resolve()
        if args.binary
        else root / PREVIOUS / "final/install/bin/larch3"
    )
    recover(
        root,
        args.study.resolve(),
        args.case,
        core,
        args.out.resolve(),
        args.stem,
        args.check,
        args.snapshot,
    )
