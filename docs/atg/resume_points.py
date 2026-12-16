"""Generate flat ROUNDED1 proposals on a BANK1 snapshot, without proof access."""

import argparse
import warnings
from collections import Counter
from pathlib import Path

import construct_records_bank as banks
import flow_bank
import numpy as np
import phase_points_tableau as tableau
from construct_records import encode, require, sha
from scipy.optimize import linprog
from scipy.sparse import csr_matrix


def extract(bank, index):
    lo, hi = bank.rows.indptr[index : index + 2]
    items = zip(bank.rows.indices[lo:hi], bank.rows.data[lo:hi], strict=True)
    return {int(i): int(v) for i, v in items}, int(bank.rhs[index])


def count(path):
    with path.open("rb") as stream:
        return int(stream.readline().split()[4])


def combine(bank, divisor, terms):
    """Primitive rows are already integer-scaled. Do not divide a second time."""
    require(2 <= divisor < 2**64 and terms, "divisor or empty support")
    total = Counter()
    debit = 0
    last = -1
    for i, multiplier in terms:
        require(last < i and 0 < multiplier < divisor, "noncanonical support")
        last = i
        row, rhs = extract(bank, i)
        for column, value in row.items():
            total[column] += value * multiplier
        debit += rhs * multiplier
    coeff = {i: -(-v // divisor) for i, v in total.items() if -(-v // divisor)}
    return coeff, -(-debit // divisor)


def pairs(items):
    return " ".join(f"{i} {v}" for i, v in items)


def wire(bank, primitives, requests):
    require(1 <= len(requests) <= 65536, "bad proposal count")
    result = [
        f"ROUNDED1 {bank.sites} {bank.columns} {bank.base} {primitives} {len(requests)}"
    ]
    for divisor, terms in requests:
        require(all(0 <= i < primitives for i, _ in terms), "nested proposal")
        row, rhs = combine(bank, divisor, terms)
        result.append(f"K {divisor} {len(terms)} {pairs(terms)}")
        result.append(f"R {rhs} 1 {len(row)} {pairs(sorted(row.items()))}")
    return ("\n".join(result) + "\n").encode()


def solve(bank, rows):
    indptr, columns, values, costs = [0], [], [], []
    for row, rhs in rows.values():
        columns.extend(row)
        values.extend(row.values())
        indptr.append(len(values))
        costs.append(rhs)
    a = csr_matrix((values, columns, indptr), shape=(len(rows), bank.columns))
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = linprog(
            np.arange(bank.columns) < bank.sites,
            A_ub=-a,
            b_ub=-np.array(costs),
            method="highs-ds",
            options={"threads": 1, "time_limit": 60},
        )
    require(result.success, result.message)
    return (
        bank.base + float(result.fun),
        dict(enumerate(result.x.tolist())),
        {k for k, v in zip(rows, result.ineqlin.marginals, strict=True) if v < -1e-8},
    )


def discover(path, rounds=6):
    bank = banks.load(path)
    primitives = count(path)
    rows = {
        ("p" if i < primitives else "g", i): extract(bank, i)
        for i in range(len(bank.rhs))
    }
    proposals = {}
    seen = {(tuple(sorted(r.items())), b) for r, b in rows.values()}
    progress = []
    for step in range(rounds + 1):
        charge, prices, support = solve(bank, rows)
        sparse = [key for key, tag in proposals.items() if tag in support]
        progress.append(
            {
                "step": step,
                "lp": charge,
                "proposed": len(proposals),
                "active": len(sparse),
            }
        )
        if step == rounds:
            break
        candidates = tableau.reduce(rows, prices, 510901 + step)
        trial = rows.copy()
        flow_bank.cuts(trial, prices, 740100 + step)
        candidates.update({k: r for k, r in trial.items() if k not in rows})
        for tag, proposed in candidates.items():
            _, (d, terms) = tag
            recipe = d, tuple(sorted((i, m) for (_, i), m in terms))
            coeff, rhs = combine(bank, *recipe)
            require((coeff, rhs) == proposed, "projection disagrees with integer sum")
            image = tuple(sorted(coeff.items())), rhs
            if image in seen:
                continue
            seen.add(image)
            rows[tag] = proposed
            proposals[recipe] = tag
    return bank, primitives, list(proposals), sparse, progress


def generate(path, out, rounds):
    out.mkdir(parents=True)
    bank, primitives, pool, active, trace = discover(path, rounds)
    result = {"bank": sha(path.read_bytes()), "trace": trace}
    for mode, recipes in (("pool", pool), ("active", active)):
        if recipes:
            body = wire(bank, primitives, recipes)
            (out / f"{mode}.txt").write_bytes(body)
            result[mode] = sha(body)
    (out / "generation.json").write_bytes(encode(result))
    print(path, trace, flush=True)


def parse(data, bank, primitives):
    _, *records = data.splitlines()
    result = []
    for line in records[::2]:
        tag, d, n, *fields = line.split()
        require(tag == b"K" and len(fields) == 2 * int(n), "ingredient count")
        terms = tuple(banks.pairs(list(map(int, fields)), int(n)))
        result.append((int(d), terms))
    require(wire(bank, primitives, result) == data, "proposal identity")
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bank", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--rounds", default=6, type=int)
    args = cli.parse_args()
    generate(args.bank, args.out, args.rounds)
