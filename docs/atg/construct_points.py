"""Alternate exact integer counterexamples with clique and tableau separation."""

import argparse
import json
import warnings
from collections import defaultdict
from fractions import Fraction
from functools import partial
from math import ceil
from pathlib import Path
from random import Random
from time import monotonic
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
from scipy.optimize import LinearConstraint, OptimizeWarning, milp
from scipy.sparse import coo_matrix

import adapt_pack as pack
import phase_points as points
import phase_points_cliques as cliques
import phase_points_complete as complete
import phase_points_tableau as tableau
from flow_records import require

ROOT = points.hybrid.ARCHIVE
PRIOR = ROOT / "atg-directed.LnrCh2No"
CASES = ("d1", "d3", "d4")


def recipe(row, order):
    """Replace receipt-local row references with semantic keys."""
    kind, i = row["kind"], row["index"]
    terms = tuple(
        tuple(map(int, t.split(":"))) for t in row.get("terms", "").split(",") if t
    )
    if kind == "q":
        i = tuple(r for _, r in terms[:i]), terms[i:]
    elif kind == "m":
        i = tuple(sorted(terms)), i
    elif kind == "g":
        i = i, tuple((order[u], w) for u, w in terms)
    else:
        require(kind in "wbc" and not terms, "unknown recipe")
    return kind, i


def describe(k):
    kind, i = k
    if kind == "m":
        labels, h = i
        groups = defaultdict(list)
        for block, rank in labels:
            groups[block].append(rank)
        i = [list(groups.items()), h]
    elif kind == "g":
        d, recipe = i
        i = [d, [[*describe(key), c] for key, c in recipe]]
    return kind, i


def restore(name):
    spec = points.specs(ROOT)[name]
    sites, base, hybrid, kind = points.basis(ROOT, spec)
    require(kind == "stored-v5", "need strongest hybrid start")
    rows = complete.augment(ROOT, spec, hybrid)
    proof = (ROOT / spec["lower_owner"] / "proof.txt").read_text()
    _, all_rows = points.receipt(proof)
    lower = int(spec["lower"])
    order, masses = [], {}
    for entry in all_rows["topology_certify_hybrid"]:
        j = entry["ordinal"]
        key = recipe(entry, order)
        require(j == len(order), "unordered rows")
        order.append(key)
        if key in rows:
            require(rows[key] == hybrid[j], "inconsistent overlap")
        rows[key] = hybrid[j]
        if entry["n"]:
            masses[key] = Fraction(entry["n"], entry["d"])
    source = (
        PRIOR / "points" / ("complete" if name == "d1" else "feasible") / f"{name}.json"
    )
    witness = json.loads(source.read_bytes())
    require(witness["receipt"] == spec["lower_proof_sha256"], "wrong start")
    p = points.decode(witness["points"][0])
    points.checked(sites, rows, base, lower, [p])
    return sites, base, lower, rows, masses, p


def pack_lp(rows, base):
    # HiGHS shares a scheduler between LP and integer solves in this process.
    lp = partial(pack.hs.linprog, options={"threads": 1})
    with warnings.catch_warnings(), patch.object(pack.hs, "linprog", lp):
        warnings.filterwarnings(
            "ignore",
            message="Unrecognized options detected.*",
            category=OptimizeWarning,
        )
        return pack.hs.propose(SimpleNamespace(base=base), rows)


def scaled(rows):
    result = {}
    for key, (a, b) in rows.items():
        d = points.hr.scaled(a, b)
        result[key] = {i: int(c * d) for i, c in a.items()}, int(b * d)
    return result


def slack(row, p):
    a, b = row
    return sum(c * p.get(k, 0) for k, c in a.items()) - b


def check(rows, goal, p):
    require(p.keys() <= {i for a, _ in rows.values() for i in a}, "alien variable")
    require(all(type(v) is int and v > 0 for v in p.values()), "invalid price")
    require(sum(v for i, v in p.items() if type(i) is int) == goal, "off target")
    require(all(slack(row, p) >= 0 for row in rows.values()), "failed substitution")


def repair(rows, goal, old, movable, limit):
    """Solve only over movable columns. A solver miss is never a certificate."""
    frozen = {i: c for i, c in old.items() if i not in movable}
    rhs = goal - sum(c for i, c in frozen.items() if type(i) is int)
    columns, lower, entries = {}, [], []
    for a, b in rows.values():
        u = b - sum(c * frozen.get(i, 0) for i, c in a.items())
        live = [(i, c) for i, c in a.items() if i in movable]
        if u <= 0 and all(c >= 0 for _, c in live):
            continue
        if not live:
            return "restricted-miss", None
        for i, c in live:
            entries.append((len(lower), columns.setdefault(i, len(columns)), c))
        lower.append(u)
    for k in sorted(i for i in movable if type(i) is int):
        entries.append((len(lower), columns.setdefault(k, len(columns)), 1))
    if not entries:
        return "restricted-miss", None
    i, j, v = zip(*entries, strict=True)
    matrix = coo_matrix((v, (i, j)), shape=(len(lower) + 1, len(columns))).tocsc()
    constraint = LinearConstraint(matrix, [*lower, rhs], [*[np.inf] * len(lower), rhs])
    with warnings.catch_warnings():
        warnings.filterwarnings(
            "ignore", message="Unrecognized options detected.*", category=RuntimeWarning
        )
        sol = milp(
            [0] * len(columns),
            integrality=1,
            constraints=constraint,
            options={"time_limit": limit, "threads": 1},
        )
    if sol.x is None:
        return {1: "timeout", 2: "numerical-infeasible"}.get(
            sol.status, "solver-miss"
        ), None
    p = frozen | {k: round(sol.x[j]) for k, j in columns.items() if sol.x[j] > 0.5}
    check(rows, goal, p)
    return "checked", p


def key(p):
    return tuple(sorted((i, c) for i, c in p.items() if type(i) is int))


def faces(rows, p, seed, size):
    """Move one unit between sites. Keep only distinct sets of tight rows."""
    columns = defaultdict(dict)
    rhs, gaps = [], []
    for r, row in enumerate(rows.values()):
        a, _ = row
        rhs.append(a)
        gaps.append(slack(row, p))
        for i, v in a.items():
            if type(i) is int:
                require(v > 0, "site coefficient")
                columns[i][r] = v
    result = [p]
    seen = {frozenset()}
    rng = Random(seed)
    donors = [i for i in p if type(i) is int]
    rng.shuffle(donors)
    for i in donors:
        needed = {r: v - gaps[r] for r, v in columns[i].items() if v > gaps[r]}
        possible = rhs[min(needed, key=lambda r: len(rhs[r]))] if needed else columns
        receivers = [j for j in possible if type(j) is int and j != i]
        rng.shuffle(receivers)
        for j in receivers:
            if len(result) >= size:
                return result
            if any(columns[j].get(r, 0) < v for r, v in needed.items()):
                continue
            changed = frozenset(
                r
                for r in columns[i].keys() | columns[j].keys()
                if (gaps[r] == 0)
                != (gaps[r] + columns[j].get(r, 0) - columns[i].get(r, 0) == 0)
            )
            if changed not in seen:
                seen.add(changed)
                q = p.copy()
                q[j] = q.get(j, 0) + 1
                q[i] -= 1
                if not q[i]:
                    del q[i]
                result.append(q)
                break
    return result


def regenerate(rows, extra, goal, panel, seed, size, seconds, diversify=False):
    """Reuse feasible points, then unlock successively larger neighborhoods."""
    survivors = [p for p in panel if all(slack(r, p) >= 0 for r in extra.values())]
    stats = {"carried": len(survivors), "attempts": []}
    by_key = {key(p): p for p in survivors}
    domain = {i for a, _ in rows.values() for i in a}
    touched = {i for a, _ in extra.values() for i in a if type(i) is int}
    frontier = {
        i
        for a, _ in rows.values()
        if touched.intersection(a)
        for i in a
        if type(i) is int
    }
    start = min(panel, key=lambda p: sum(max(0, -slack(r, p)) for r in extra.values()))
    support = {k for k in start if type(k) is int}
    for label, active, budget in (
        ("support", touched | support, min(2, seconds)),
        ("frontier", frontier | support, min(3, seconds)),
        ("full", domain, seconds),
    ):
        if by_key:
            break
        t = monotonic()
        status, p = repair(rows, goal, start, active, budget)
        stats["attempts"].append([label, len(active), status, monotonic() - t])
        if p:
            by_key[key(p)] = p
    if by_key and diversify and len(by_key) < size:
        for p in faces(rows, next(iter(by_key.values())), seed, size):
            by_key.setdefault(key(p), p)
            if len(by_key) >= size:
                break
    if by_key and len(by_key) < size:
        for p in points.orbit(rows, next(iter(by_key.values())), seed, size * 2):
            by_key.setdefault(key(p), p)
            if len(by_key) >= size:
                break
    result = list(by_key.values())
    stats["count"] = len(result)
    return result, stats


def batch(pool, prices, panel, size, seed):
    """Rank by fractional deficit and newly hit points, with seeded tie breaks."""
    rng = Random(seed)
    options = []
    for k, row in pool.items():
        a, b = row
        hits = sum(1 << i for i, p in enumerate(panel) if slack(row, p) < 0)
        gap = b - sum(c * prices.get(i, 0) for i, c in a.items())
        if hits:
            options.append((hits.bit_count(), gap, rng.random(), k, hits))
    winners = sorted(options, reverse=True)[:size]
    return {k: pool[k] for _, _, _, k, _ in winners}


def charge(rows, base, masses):
    z, *state = pack.hybrid.exact(base, {k: (*rows[k], v) for k, v in masses.items()})
    charges = {}
    bonus, prime = Fraction(0), 0
    for p in (2, 3, 5):
        try:
            v = pack.hybrid.mod_extra(*state, p, cap=4096)[0]
            charges[p] = str(v)
            if v > bonus:
                bonus, prime = v, p
        except OverflowError:
            charges[p] = "cap"
    return {
        "total": str(z),
        "terms": [
            [*describe(k), v.numerator, v.denominator] for k, v in masses.items()
        ],
        "charges": charges,
        "bonus": str(bonus),
        "prime": prime,
        "endpoint": ceil(z + bonus),
    }


def score(obj):
    return Fraction(obj["total"]) + Fraction(obj["bonus"])


def publish(args, name, obj):
    attach = pack.native_hybrid.attach

    def add(raw, proof):
        return attach(raw, proof, obj["prime"], Fraction(obj["bonus"]))

    with patch.object(pack.native_hybrid, "attach", add):
        pack.publish(args, name, obj, obj["endpoint"])


def rollout(args, name):
    start = monotonic()
    folder = args.out / name
    folder.mkdir()
    sites, base, lower, rows, masses, point = restore(name)
    bank = scaled(rows)
    best = charge(rows, base, masses)
    require(best["endpoint"] == lower, "strongest start")
    initial = faces(bank, point, 1775, args.count) if args.faces else []
    panel = list(
        {
            key(p): p for p in [*initial, *points.orbit(bank, point, 1775, args.count)]
        }.values()
    )[: args.count]
    for p in panel:
        check(bank, lower - base, p)
    native = pack.Native(name, cliques.PRIOR / "separate/runner")
    masks, graph = cliques.graph(native)
    code = cliques.codes(native)
    cache = {}
    first = {"start": lower, "sites": sites, "base": base, "rows": len(rows)}
    print(name, "start", first, flush=True)
    (folder / "start.json").write_bytes(
        pack.encode(
            {**first, "points": [list(p.items()) for p in panel], "proof": best}
        )
    )
    _, _, prices = pack_lp(rows, base)
    owner = "start"
    for i, size in enumerate(args.batches):
        pool = {}
        cliques.separate(
            native,
            code,
            masks,
            graph,
            prices,
            (panel * 5)[: args.count],
            pool,
            861278 + i,
            cache,
        )
        candidates = batch(pool, prices, panel, size, 79000 + i) if size else pool
        candidates = {k: row for k, row in candidates.items() if k not in rows}
        before = len(rows)
        rows.update(candidates)
        _, m, prices = pack_lp(rows, base)
        plain = charge(rows, base, m)
        if i >= args.tableau:
            cuts = tableau.reduce(rows, prices, 317700 + i)
            rows.update(cuts)
            if cuts:
                _, m, prices = pack_lp(rows, base)
            if args.mixed:
                pack.flow_bank.cuts(rows, prices, 661200 + i)
                _, m, prices = pack_lp(rows, base)
        joint = charge(rows, base, m)
        extra = {k: v for k, v in rows.items() if k not in bank}
        delta = scaled(extra)
        bank.update(delta)
        panel, stats = regenerate(
            bank,
            delta,
            lower - base,
            panel,
            82881 + i,
            args.count,
            args.seconds,
            args.faces,
        )
        for tag, obj in (("plain", plain), ("joint", joint)):
            if score(obj) > score(best):
                best, owner = obj, f"round-{i}/{tag}"
        record = {
            "round": i,
            "size": size,
            "pool": len(pool),
            "chosen": len(candidates),
            "cuts": len(rows) - before - len(candidates),
            "rows": len(rows),
            "elapsed": monotonic() - start,
            "repair": stats,
            "plain_total": plain["total"],
            "joint_total": joint["total"],
            "bonus": joint["bonus"],
            "endpoint": joint["endpoint"],
            "carried_proof": owner,
        }
        print(name, record, flush=True)
        for p in panel:
            check(bank, lower - base, p)
        payload = {
            **record,
            "points": [list(p.items()) for p in panel],
            "delta": [describe(k) for k in extra],
            "plain": plain,
            "joint": joint,
        }
        (folder / f"round-{i}.json").write_bytes(pack.encode(payload))
        if not panel:
            break
    (folder / "owner.txt").write_text(owner + "\n")
    publish(args, name, best)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path, default=PRIOR / "final/install/bin/larch3")
    cli.add_argument(
        "--batches", nargs="+", type=int, default=[8, 16, 32, 128, 512, 0, 0, 0]
    )
    cli.add_argument("--tableau", type=int, default=2)
    cli.add_argument("--mixed", action="store_true")
    cli.add_argument(
        "--faces",
        action="store_true",
        help="Prefer distinct tight-row sets before redistributing interchangeable sites",
    )
    cli.add_argument("--count", type=int, default=8, choices=range(5, 65))
    cli.add_argument("--cases", nargs="+", choices=CASES, default=CASES)
    cli.add_argument("--seconds", type=float, default=10)
    args = cli.parse_args()
    if args.seconds <= 0 or min(args.batches) < 0:
        cli.error("expected a positive time limit and nonnegative batch sizes")
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "logs").mkdir(exist_ok=True)
    for name in args.cases:
        rollout(args, name)


if __name__ == "__main__":
    main()
