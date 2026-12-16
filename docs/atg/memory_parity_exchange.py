"""Grow a projection bank by exchanging sites in paid terminal partitions.

Only the native cold refit and ordinary replay confer arithmetic credit.
Prices, deletion order and support selection here are advisory.
"""

import argparse
import tempfile
from collections import Counter, defaultdict
from pathlib import Path

import memory_parity_merge as wire
import numpy as np
import reach_records as rr
from scipy.optimize._highspy._core import _Highs


def encode(header, primitives, cuts):
    head = "BANK1 " + " ".join(map(str, (*header, len(primitives), len(cuts))))
    rows, recipes = zip(*(primitives + cuts), strict=True)
    return b"\n".join([head.encode(), *rows, *recipes, b""])


def reduce_bank(base, src):
    """Reuse the full original prefix plus paid rows and their ingredients."""
    h0, prefix, known = wire.parse(base)
    h, rows, cuts = wire.parse(src)
    wire.require(
        h == h0 and rows[: len(prefix)] == prefix and cuts[: len(known)] == known,
        "changed original bank",
    )
    bank = rr.banks.load(src)
    value, _, price = rr.solve(bank)
    print("merged", len(rows), len(cuts), value, flush=True)
    keep = set(range(len(prefix)))
    keep.update(map(int, np.flatnonzero(price[: len(rows)] > 1.0e-9)))
    selected = []
    for i in np.flatnonzero(price[len(rows) :] > 1.0e-9):
        if i < len(known):
            continue
        row, recipe = cuts[i]
        keep.update(map(int, recipe.split()[3::2]))
        selected.append((row, recipe))
    order = {i: j for j, i in enumerate(sorted(keep))}
    for row, recipe in selected:
        known.append((row, wire.remap(recipe, order)))
    return encode(h, [rows[i] for i in order], known)


class Exchange:
    def __init__(self, codes):
        self.codes = codes
        self.groups = defaultdict(list)
        for i, col in enumerate(codes):
            if len(col) - max(Counter(col).values()) > max(col):
                self.groups[col].append(i)
        wire.require(
            self.groups and max(map(max, codes)) < 4,
            "expected informative nucleotide patterns",
        )
        self.states = np.array(codes, dtype=np.uint64)
        self.bits = np.ascontiguousarray(
            1 << np.array(list(self.groups), dtype=np.uint8).T
        )
        self.cost = np.array(list(map(max, codes)), dtype=int)

    def near(self, x, paid):
        """For each deletion core, count all extension states in every cell."""
        chosen = np.array([min(J, key=lambda j: x[j]) for J in self.groups.values()])
        weight = x[: len(self.cost)] + self.cost
        known = set()
        out = {}
        for sites in paid:
            wire.require(
                2 <= len(sites) <= 32 and sites == tuple(sorted(set(sites))),
                "invalid seed",
            )
            # Pack a nucleotide word exactly into at most 64 bits.
            vals = np.zeros(len(self.bits), dtype=np.uint64)
            for j, i in enumerate(sites):
                vals |= self.states[i] << (2 * j)
            for j in range(len(sites) + 1):
                kept = sites[:j] + sites[j + 1 :]
                if kept in known or len(kept) > 31:
                    continue
                known.add(kept)
                sub = (
                    vals ^ (self.states[sites[j]] << (2 * j))
                    if j < len(sites)
                    else vals
                )
                perm = np.argsort(sub)
                bounds = np.r_[0, np.flatnonzero(np.diff(sub[perm])) + 1]
                masks = np.bitwise_or.reduceat(self.bits[perm], bounds, axis=0)
                score = np.bitwise_count(masks).sum(axis=0).astype(float) - 1
                score -= sum(weight[i] for i in kept) + weight[chosen]
                for k in np.flatnonzero(score > 1e-6):
                    # An already present name leaves the deletion
                    # core unchanged. That candidate has paid for the
                    # repeated name twice in the screen. The exact
                    # recount below always charges each name once.
                    row = tuple(sorted(set(kept) | {int(chosen[k])}))
                    if len(row) < 2 or row in out:
                        continue
                    rhs = rr.debit(self.codes, row)
                    if rhs > sum(x[i] for i in row) + 1e-6:
                        out[row] = rhs
        return out


def extend(src, extra):
    h, rows, cuts = wire.parse(src)
    for sites, debit in extra.items():
        record = rr.record(dict.fromkeys(sites, 1), debit).encode()
        key = f"P 5 {debit} {len(sites)} ".encode() + b" ".join(
            f"{j + 1} 1".encode() for j in sites
        )
        rows.append((record, key))
    return encode(h, rows, cuts)


def optimize(path, codes, rounds, target):
    """Fit in insertion order. Do not mix the bank order with the LP suffix."""
    bank = rr.banks.load(path)
    wire.require(bank.sites == len(codes), "wrong source")
    seeds = wire.parse(path)[1]
    model = _Highs()
    model.setOptionValue("threads", 1)
    model.setOptionValue("time_limit", 120.0)
    model.setOptionValue("output_flag", False)
    model.addCols(
        bank.columns,
        (np.arange(bank.columns) < bank.sites).astype(float),
        np.zeros(bank.columns),
        np.full(bank.columns, np.inf),
        0,
        [],
        [],
        [],
    )
    model.addRows(
        len(bank.rhs),
        bank.rhs,
        np.full(len(bank.rhs), np.inf),
        bank.rows.nnz,
        bank.rows.indptr,
        bank.rows.indices,
        bank.rows.data,
    )
    exchange = Exchange(codes)
    extra = {}
    for step in range(rounds + 1):
        model.run()
        wire.require(
            int(model.getModelStatus()) == 7,
            f"unresolved fit {step} {model.getModelStatus()}",
        )
        sol = model.getSolution()
        x, y = np.array(sol.col_value), np.array(sol.row_dual)
        value = bank.base + sum(x[: bank.sites])
        selected = {
            row: k
            for (row, k), w in zip(extra.items(), y[len(bank.rhs) :], strict=True)
            if w > 1.0e-9
        }
        print(step, value, len(extra), len(selected), flush=True)
        if value > target - 1 + 0.001 or step == rounds:
            break
        paid = [
            tuple(map(int, seeds[i][0].split()[4::2]))
            for i in np.flatnonzero(y[: len(seeds)] > 1.0e-9)
            if seeds[i][1].startswith(b"P 5 ")
        ]
        paid.extend(selected)
        more = {k: v for k, v in exchange.near(x, paid).items() if k not in extra}
        if not more:
            break
        offsets = []
        cols = []
        for row in more:
            offsets.append(len(cols))
            cols.extend(row)
        model.addRows(
            len(more),
            np.array(list(more.values())),
            np.full(len(more), np.inf),
            len(cols),
            offsets,
            cols,
            np.ones(len(cols)),
        )
        extra.update(more)
    return extra, selected


def run(study, case, out, rounds):
    prefix = "pool" if case == "d6" else "ten"
    seed = "d6-unfold" if case == "d6" else "d10-growth"
    paths = [study / "parity" / seed / "bank.txt"]
    paths.extend(
        study / "growth" / d / case / "bank.txt"
        for d in ("main", "multi", "extend", "polish")
    )
    origin = study.parent / "atg-shift.vh99z6DD" / "records" / case
    src = origin / "inputs/source.pb"
    codes = rr.columns(*rr.data(src))
    out.mkdir(parents=True, exist_ok=True)

    def write(suffix, body):
        path = out / (prefix + "." + suffix)
        with path.open("xb") as f:
            f.write(body)
        return path

    merged = write("bank", wire.merge(paths))
    mini = write("mini", reduce_bank(origin / "expanded/bank.txt", merged))
    extra, selected = optimize(mini, codes, rounds, 853 if case == "d6" else 629)
    write("selected", extend(mini, selected))
    write("all", extend(mini, extra))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("case", choices=("d6", "d10"))
    cli.add_argument("out", type=Path)
    cli.add_argument("--rounds", type=int, default=15)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    wire.require(args.rounds >= 0, "rounds")
    if args.check:
        with tempfile.TemporaryDirectory() as td:
            run(args.study, args.case, Path(td), args.rounds)
            for path in Path(td).iterdir():
                wire.require(
                    path.read_bytes() == (args.out / path.name).read_bytes(), path.name
                )
    else:
        run(args.study, args.case, args.out, args.rounds)
