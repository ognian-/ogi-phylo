"""Restrict one finite integer search using both exact solutions to its fractional relaxation."""

import argparse
import json
import warnings
from collections import Counter
from fractions import Fraction as Q
from math import ceil
from pathlib import Path
from time import monotonic

import construct_counter_ceiling as prices
import construct_records_bank as banks
import construct_records_grade as arithmetic
import construct_records_pack as refit
import numpy as np
from resume_records import PREVIOUS, encode, frozen, inputs, read, require, sha, table
from scipy.optimize import Bounds, LinearConstraint, milp

CASES = ("d3-expanded", "d4-combined", "d4-expanded")
EARLIER = {
    "d3-expanded": "b5a5b2919220e73913b40ff23b9cb4662e13754ef4b8bc54b1e296d363d2d7d7",
    "d4-combined": "0b6de2954fc5038f269a026ba10a4a52a41820e38925dfc87c807f12e6c74f75",
    "d4-expanded": "d88721f657bc8b07f379faf15037df05fc654ce7009e22182ac04a199b10ccaa",
}


def packing_limits(path, bank, obj, goal):
    """Residual budget bounds each integer row slack and each unused resource."""
    keys, div = refit.names(path)
    indices = {k: j for j, k in enumerate(keys)}
    prices, value, paid = Counter(), Q(bank.base), Counter()
    for key, mass in arithmetic.projected(obj):
        require(key in indices and mass >= 0, "packing recipe")
        if not mass:
            continue
        j = indices[key]
        units = mass / div[j]
        paid[j] += units
        value += units * int(bank.rhs[j])
        lo, hi = bank.rows.indptr[j : j + 2]
        for col, w in zip(bank.rows.indices[lo:hi], bank.rows.data[lo:hi], strict=True):
            prices[int(col)] += units * int(w)
    require(value == Q(obj["total"]) <= goal, "packing value")
    room = goal - value
    col_caps = np.full(bank.columns, np.inf)
    for j in range(bank.columns):
        residual = Q(int(j < bank.sites)) - prices[j]
        require(residual >= 0, "packing overloaded")
        if residual:
            col_caps[j] = room // residual
    row_caps = np.full(len(bank.rhs), np.inf)
    for j, w in paid.items():
        row_caps[j] = int(bank.rhs[j]) + room // w
    return value, col_caps, row_caps


def exact_score(bank, point):
    """Unbounded integer substitution with original coordinates and signed coefficients."""
    x = [int(v) for v in point]
    require(
        len(x) == bank.columns and min(x) >= 0 and max(x) <= banks.WIRE_MAX, "point"
    )
    for rhs, row in prices.equations(bank):
        require(sum(x[c] * v for c, v in row) >= rhs, "invalid integer assignment")
    return bank.base + sum(x[: bank.sites])


def attempt(bank, reps, anchor, earlier, col_caps, row_caps, target, phase, seconds):
    active = anchor > 0
    if phase == "union":
        active |= earlier > 0
    cols = reps[active & (col_caps[reps] > 0)]
    lo = np.zeros(len(cols))
    hi = col_caps[cols]
    if phase == "round":
        base = anchor[active & (col_caps[reps] > 0)]
        lo = np.array([v.numerator // v.denominator for v in base], dtype=float)
        hi = np.minimum(hi, [ceil(v) for v in base])
    stats = {"phase": phase, "columns": len(cols), "fixed": int(np.sum(lo == hi))}
    if np.any(hi < lo):
        return None, dict(stats, status="empty box")
    objective = (cols < bank.sites).astype(float)
    goal = target - bank.base
    start = monotonic()
    with warnings.catch_warnings():
        warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
        result = milp(
            np.zeros(len(cols)),
            integrality=1,
            bounds=Bounds(lo, hi),
            constraints=[
                LinearConstraint(bank.rows[:, cols], bank.rhs, row_caps),
                LinearConstraint(objective, goal, goal),
            ],
            options={"threads": 1, "time_limit": seconds},
        )
    stats.update(status=int(result.status), seconds=monotonic() - start)
    if result.x is None:
        return None, stats
    p = np.zeros((1, bank.columns), dtype=np.int64)
    p[0, cols] = np.rint(result.x).astype(np.int64)
    require(exact_score(bank, p[0]) == target, "bad objective")
    return p, stats


def run(root, out, label, seconds, check):
    name, mode = label.split("-")
    path = frozen(root, f"{name}/{mode}/bank.txt")
    bank = banks.load(path)
    folder = f"{name}/refit/" + ("cells" if mode == "expanded" else mode)
    solution = json.loads(frozen(root, folder + "/solution.json").read_bytes())
    cover = json.loads(frozen(root, folder + "/cover.json").read_bytes())
    target = int(inputs(root)[name]["lower"])
    value, col_caps, row_caps = packing_limits(path, bank, solution, target)
    require(prices.validate(bank, cover["d"], cover["values"]) == value, "LP mismatch")
    initial = read(root / PREVIOUS / "records-caps" / (label + ".txt"), EARLIER[label])
    old = banks.decode(initial, b"POINTS2")[0]
    start_score = exact_score(bank, old)
    groups = banks.groups(bank)
    reps = np.array([g[0] for g in groups])
    x = dict(cover["values"])
    anchor = np.array([Q(sum(x.get(j, 0) for j in g), cover["d"]) for g in groups])
    earlier = np.array([int(old[g].sum()) for g in groups])
    file = out / (label + ".txt")
    log = out / (label + ".json")
    if not check:
        attempts = []
        for phase in ("round", "active", "union"):
            p, stats = attempt(
                bank, reps, anchor, earlier, col_caps, row_caps, target, phase, seconds
            )
            attempts.append(stats)
            print(label, stats, flush=True)
            if p is not None:
                file.write_bytes(banks.wire(p))
                break
        require(p is not None, "search unresolved")
        log.write_bytes(encode({"attempts": attempts, "point": sha(file.read_bytes())}))
    data = json.loads(log.read_bytes())
    point = banks.decode(read(file, data["point"]), b"POINTS2")
    require(
        len(point) == 1
        and exact_score(bank, point[0]) == target
        and bank.verify(point)[0] == target,
        "ceiling witness",
    )
    last = data["attempts"][-1]
    require(last["phase"] in ("round", "active", "union"), "phase")
    allowed = set()
    for i, j in enumerate(reps):
        if (anchor[i] or (last["phase"] == "union" and earlier[i])) and col_caps[j] > 0:
            allowed.add(j)
        if last["phase"] == "round":
            require(anchor[i] // 1 <= point[0, j] <= ceil(anchor[i]), "rounding box")
    require(
        set(np.flatnonzero(point[0])) <= allowed and len(allowed) == last["columns"],
        "restricted support",
    )
    require(
        np.all(point[0] <= col_caps) and np.all(bank.rows @ point[0] <= row_caps),
        "budget",
    )
    record = {
        "case": name,
        "bank": mode,
        "rows": len(bank.rhs),
        "columns": bank.columns,
        "classes": len(reps),
        "lp": str(value),
        "slack": str(target - value),
        "zero_caps": int((col_caps[reps] == 0).sum()),
        "exact_rows": int((row_caps == bank.rhs).sum()),
        "old_assignment": start_score,
        "search": last["phase"],
        "variables": last["columns"],
        "fixed": last["fixed"],
        "integer": target,
        "bank_sha256": sha(path.read_bytes()),
        "point_sha256": data["point"],
    }
    print(label, target, record["point_sha256"], flush=True)
    return record


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--seconds", type=float, default=30)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    if not args.check:
        args.out.mkdir(parents=True)
    rows = [
        run(args.archive.resolve(), args.out, label, args.seconds, args.check)
        for label in CASES
    ]
    if args.check:
        import csv

        with (args.out / "summary.tsv").open() as stream:
            require(
                list(csv.DictReader(stream, delimiter="\t"))
                == [{k: str(v) for k, v in row.items()} for row in rows],
                "summary",
            )
    else:
        table(args.out / "summary.tsv", rows)
