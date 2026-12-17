"""Cross d7 discovery histories with retention rules on fixed native catalogues."""

import argparse
import json
import warnings
from collections import Counter
from dataclasses import replace
from fractions import Fraction
from pathlib import Path

import active_growth as history
import construct_counter_ceiling as caps
import construct_records_bank as banks
import construct_records_pack as refit
import numpy as np
from construct_records import encode, require, sha
from scipy.optimize import linprog

PRIOR = "atg-active.yHXtlBEJ"
PINS = {
    "pure": "a6fcb237bd830cb1ff06f1816c3f3702ebbc4b34e423f6ca8bf6484744164474",
    "bridge": "999841f5fa2f1a9c81c3c9a09bf5f86b3384d9b2426c9a11a28851f7c0762a1e",
    "probe": "d2cbd1779dce1a2bb946a25ebf1c251d74501b961bfa9e6407f1b604e2d7dcfb",
    "wider": "0c0f295ef9efaa8154ba0e60e7f58980b74c6c916218fea43a063bf51f7c016a",
    "finish": "3c2e5fb37959a943d8f05729a51087014e709805d868301cbd7c486f8aea6dff",
    "parity": "973b0ff074132f8368b618014334aceece88eed31222a12ab1c5f7815e6a38e7",
    "polish": "959021c0fa71f3300e428f3479980d1fcf07cdf49e8c733ff2028e4e46315f51",
}
POINT = "c9bb3bf604ceaad1f2dbe0f3fe5ac0112def3e948b10c98c76fe43937a56511c"


def prior(root):
    return root.resolve().parents[1] / PRIOR / "growth"


def read(path, pin):
    raw = path.read_bytes()
    require(sha(raw) == pin, str(path))
    return raw


def decode(raw):
    head, *lines = raw.splitlines()
    tag, *values = head.split()
    sites, cols, base, p, c = map(int, values)
    require(
        tag == b"BANK1"
        and (sites, cols, base) == (15585, 21832, 3076)
        and len(lines) == 2 * (p + c),
        "bank header",
    )
    rows = list(zip(lines[: p + c], lines[p + c :], strict=True))
    return rows[:p], rows[p:]


def wire(primitives, cuts):
    head = f"BANK1 15585 21832 3076 {len(primitives)} {len(cuts)}".encode()
    rows, recipes = zip(*primitives, *cuts, strict=True)
    return b"\n".join((head, *rows, *recipes, b""))


def active_wire(raw, idx):
    n = sum(map(int, raw.split(b"\n", 1)[0].split()[-2:]))
    require(all(0 <= i < n for i in idx), "out-of-range active ordinal")
    return (
        f"ACTIVE1 {sha(raw)} {n} {len(idx)}\n"
        + "".join(f"A {i}\n" for i in sorted(idx))
    ).encode()


def fetch(root, tag):
    folder = prior(root) / tag
    raw = read(folder / "bank.txt", PINS[tag])
    history.compact_index(folder)
    idx = {
        int(line.split()[1])
        for line in (folder / "compact.txt").read_text().splitlines()[1:]
    }
    primitives, cuts = decode(raw)
    require(raw == wire(primitives, cuts), "bank mismatch")
    return primitives, cuts, idx


def save(path, data, check):
    if not check:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    require(path.read_bytes() == data, str(path))


def build(root, check=False):
    base, cuts, _ = fetch(root, "pure")
    a, k, left = fetch(root, "bridge")
    b, l, right = fetch(root, "probe")
    m = len(base)
    require(a[:m] == b[:m] == base and k == l == cuts, "non-common origin")
    u, v = a[m:], b[m:]
    both = set(u) & set(v)
    require(len(set(u)) == len(u) and len(set(v)) == len(v), "repeated suffix")
    # Keep every common discovery. Split the remaining quota evenly,
    # ordering each branch by a hash of the literal recipe alone.
    room = min(len(u), len(v)) - len(both)

    def half(pool, quota):
        return sorted(set(pool) - both, key=lambda item: sha(item[1]))[:quota]

    mix = sorted(both) + half(u, room // 2) + half(v, room - room // 2)
    merged = u + [row for row in v if row not in both]

    def lift(index, old, pool):
        pos = {r: i + m for i, r in enumerate(pool)}
        out = set()
        for i in index:
            if i < m:
                out.add(i)
            elif i >= len(old):
                out.add(m + len(pool) + i - len(old))
            elif old[i] in pos:
                out.add(pos[old[i]])
        return out

    table = {}
    for name, pool in (("direct", u), ("probes", v), ("mix", mix), ("union", merged)):
        p = base + pool
        raw = wire(p, cuts)
        d = lift(left, a, pool)
        q = lift(right, b, pool)
        masks = {
            "direct": d,
            "probes": q,
            "either": d | q,
            "full": set(range(len(p) + len(cuts))),
        }
        folder = root / "frozen" / name
        save(folder / "bank.txt", raw, check)
        for key, idx in masks.items():
            save(folder / (key + ".txt"), active_wire(raw, idx), check)
        table[name] = {
            "new": len(pool),
            "shared": len(both),
            "digest": sha(raw),
            "masks": {k: len(x) for k, x in masks.items()},
        }
    save(root / "catalog.json", encode(table), check)
    print(table, flush=True)


def fit(bank):
    reps = np.array([group[0] for group in banks.groups(bank)])
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = linprog(
            (reps < bank.sites).astype(float),
            A_ub=-bank.rows[:, reps],
            b_ub=-bank.rhs,
            method="highs-ipm",
            options={"threads": 1, "time_limit": 120},
        )
    require(result.success, result.message)
    weights = refit.clip(*refit.active(bank, -result.ineqlin.marginals))
    d = 10**11
    x = [0] * bank.columns
    for j, w in zip(reps, result.x, strict=True):
        x[int(j)] = max(0, round(float(w) * d))
    # Repair positive occurrence-only deficits first. All remaining
    # deficits can be covered on nonnegative site coordinates.
    for sites in (False, True):
        for rhs, row in caps.equations(bank):
            if any(j < bank.sites for j, _ in row) != sites:
                continue
            deficit = d * rhs - sum(x[j] * v for j, v in row)
            if deficit > 0:
                v, j = max((v, j) for j, v in row if (j < bank.sites) == sites)
                require(v > 0, "unsatisfied constraint")
                x[j] += (deficit + v - 1) // v
    return {
        "prices": [[j, v] for j, v in enumerate(x) if v],
        "denominator": d,
        "multipliers": sorted(
            [j, v.numerator, v.denominator] for j, v in weights.items()
        ),
    }


def verify(bank, rec):
    hi = caps.validate(bank, rec["denominator"], rec["prices"])
    total = Fraction(bank.base)
    loads = Counter()
    last = -1
    for i, n, d in rec["multipliers"]:
        require(last < i < len(bank.rhs) and n > 0 and d > 0, "packing")
        last = i
        w = Fraction(n, d)
        total += int(bank.rhs[i]) * w
        a, b = bank.rows.indptr[i : i + 2]
        for j in range(a, b):
            loads[int(bank.rows.indices[j])] += w * int(bank.rows.data[j])
    require(
        all(value <= int(j < bank.sites) for j, value in loads.items()) and total <= hi,
        "packing load",
    )
    return total, hi


def solve(root, check=False):
    rows = []
    for name in ("direct", "probes", "mix", "union"):
        folder = root / "frozen" / name
        raw = (folder / "bank.txt").read_bytes()
        bank = banks.load(folder / "bank.txt")
        for rule in ("direct", "probes", "either", "full"):
            mask = (folder / (rule + ".txt")).read_bytes()
            idx = [int(line.split()[1]) for line in mask.splitlines()[1:]]
            require(mask == active_wire(raw, set(idx)), rule)
            selected = replace(bank, rows=bank.rows[idx], rhs=bank.rhs[idx])
            path = folder / (rule + ".json")
            rec = (
                json.loads(path.read_bytes())["certificate"] if check else fit(selected)
            )
            lo, hi = verify(selected, rec)
            item = {
                "bank": sha(raw),
                "mask": sha(mask),
                "rows": len(idx),
                "source": name,
                "retention": rule,
                "lower": str(lo),
                "upper": str(hi),
            }
            save(path, encode({**item, "certificate": rec}), check)
            rows.append(item)
            print(name, rule, len(idx), float(lo), float(hi), flush=True)
    save(root / "table.json", encode(rows), check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    build(args.root, args.check)
    solve(args.root, args.check)
