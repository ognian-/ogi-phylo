"""Audit the first conditional rank probe against every named donor-grammar tree."""

import argparse
import json
import subprocess
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
from functools import cache
from itertools import combinations, product
from math import floor, prod
from pathlib import Path

import numpy as np
from expand_generated import (
    cover,
    digest,
    edges,
    native,
    ordered,
    parse_tree,
    partition,
    prices,
    require,
)
from retention_oracle import Oracle
from route_oracle import panels
from temporal_probes import ARCHIVE, table

PREVIOUS = ARCHIVE.parents[1] / "atg-route.tAtovJ2i/oracle"
COHORT = {
    "prior": [*range(24), 31, 57, 59, 60, 63, 85, 93, 95],
    "stress": range(8),
    "asym": range(8),
    "control": range(4),
}
KEYS = [f"{group}-{i:03}" for group, ids in COHORT.items() for i in ids]
CAP, BUDGET, PANEL = 3_000_000, 12_000_000, 8
FLAGS = [
    "--rounds",
    "1",
    "--slice-jobs",
    "1",
    "--proof-candidates",
    "0",
    "--proof-work",
    "5000",
    "--seed",
    "799403361",
    "--search-seconds",
    "16",
    "--seconds",
    "30",
    "--route",
    "abstain",
    "--route-work",
    str(BUDGET),
]
PROBE = ["--rank-work", str(CAP), "--rank-panel", str(PANEL)]


def fields(actual, expected, key):
    mismatch = {
        k: (actual.get(k), v)
        for k, v in expected.items()
        if k not in actual or actual[k] != v
    }
    require(not mismatch, (key, mismatch))


def read(path):
    return json.loads(path.read_bytes())


def save(path, data, check):
    if check:
        require(read(path) == data, path)
    else:
        path.write_text(json.dumps(data, sort_keys=True, indent=2) + "\n")


def physical(graph):
    """Expand actual DAG alternatives by slot. Check leaf states on every incoming path."""
    children = defaultdict(lambda: defaultdict(list))
    incoming = set()
    for a, slot, b, delta in graph.edges:
        children[a][slot].append((b, delta))
        incoming.add(b)
    (ua,) = set(graph.names) - incoming
    labelled = {}
    bases = b"ACGT"

    def visit(a, seq):
        if a in labelled:
            require(labelled[a] == seq, (a, "inconsistent edge labels"))
            return
        labelled[a] = seq
        for group in children[a].values():
            for b, delta in group:
                row = bytearray(seq)
                for pos, mask in delta:
                    row[pos - 1] = bases[mask.bit_length() - 1]
                visit(b, bytes(row))

    visit(ua, graph.reference)
    require(set(labelled) == set(graph.names), "disconnected input")
    leaves = {
        graph.names[u].decode(): seq for u, seq in labelled.items() if not children[u]
    }

    @cache
    def expand(a):
        if not children[a]:
            return (graph.names[a].decode(),)
        options = [
            tuple(t for b, _ in group for t in expand(b))
            for group in children[a].values()
        ]
        for group in options:
            require(len({cover(t) for t in group}) == 1, "slot cover mismatch")
        if a == ua:
            require(len(options) == 1, "UA arity")
            return options[0]
        require(len(options) > 1, "unary non-UA production")
        return tuple(ordered(t) for t in product(*options))

    roots = set(expand(ua))
    require(
        {cover(t) for t in roots} == {tuple(sorted(leaves))}, "named cover mismatch"
    )
    expand.cache_clear()
    return roots, leaves


def basis(dest, inputs, key):
    """Follow the first route back to its own prefix, ignoring the eventual best."""
    ledger = [
        json.loads(line) for line in (dest / "LEDGER.jsonl").read_text().splitlines()
    ]
    result = read(dest / "RESULT.json")
    (route,) = (r for r in ledger if r["event"] == "route")
    prefix = ledger[: ledger.index(route)]
    commit = [r for r in prefix if r["event"] == "commit"][-1]
    require(not any(r["event"] == "pending" for r in prefix), key)
    fields(route, {k: commit[k] for k in ("snapshot", "generation", "epoch")}, key)
    fields(route, {"id": 0, "searches": 0, "scope": "advisory", "budget": BUDGET}, key)
    profiles = {r["index"]: r for r in prefix if r["event"] == "profile"}
    owner = route["candidate"]
    require(
        profiles[owner]["tree"] and profiles[owner]["total"] == route["incumbent"], key
    )
    snap = dest / route["snapshot"]
    for field, name in (
        ("source", "source.pb"),
        ("witness", "witness.pb"),
        ("trace", "trace.jsonl"),
    ):
        require(commit[field + "_sha256"] == digest(snap / name), key)

    def staged(i):
        # A moved run still has its original absolute paths in the ledger.
        rel = Path(profiles[i]["file"]).relative_to(Path(profiles[0]["file"]).parent)
        require(".." not in rel.parts, key)
        return dest / rel

    for i, original in enumerate(inputs):
        require(digest(original) == digest(staged(i)), key)
    donors = [
        i
        for i in range(1, len(inputs))
        if i != owner and "duplicate" not in profiles[i]
    ]
    paths = [staged(owner), snap / "source.pb", *map(staged, donors)]
    founder = native(staged(0))
    _, observations = physical(founder)
    context = []
    for i, path in enumerate(paths):
        g = native(path)
        require(
            (g.reference, g.reference_id) == (founder.reference, founder.reference_id),
            key,
        )
        trees, leaves = physical(g)
        require(leaves == observations, key)
        if i == 1:
            fields(commit, {"nodes": len(g.names), "edges": len(g.edges)}, key)
        else:
            require(len(trees) == 1, key)
            if i == 0:
                _, _, _, score, ua = parse_tree(g, literal=True)
                fields(profiles[owner], {"total": score, "actual_ua": ua}, key)
        context.append(trees)
    require(context[0] <= context[1] and commit["total"] == route["incumbent"], key)
    trees = sorted(set.union(*context), key=repr)
    case = {"trees": trees, "leaves": observations, "id": key}
    lookup = prices(trees, observations, founder.reference)
    return (
        paths,
        route,
        result,
        case,
        Oracle(case, lookup),
        {
            "snapshot": snap.name,
            "owner": owner,
            "donors": ",".join(map(str, donors)),
            "grammar": len(context[1]),
            "roots_input": len(trees),
            "trees": len(lookup),
            "source_sha256": commit["source_sha256"],
            "basis": ",".join(map(digest, paths)),
        },
    )


def structure(o):
    """Count distinct rooted subtrees directly, including subtrees in several trees."""
    slots, local, marked = defaultdict(set), defaultdict(set), set()
    derivations = defaultdict(dict)
    roots = set()

    @cache
    def visit(t):
        if isinstance(t, str):
            return 0
        p = partition(t)
        support = 0
        for i, kid in enumerate(t):
            q = None if isinstance(kid, str) else partition(kid)
            slots[p, i].add(q)
            if (p, i, q) in absent:
                marked.add((p, i))
                support += 1
            support += visit(kid)
        derivations[p][t] = support
        local[p].add(tuple(None if isinstance(k, str) else partition(k) for k in t))
        return support

    absent = {e for t, (_, m, _, _) in o.lookup.items() if m for e in edges(t)}
    absent -= {e for t, (_, m, _, _) in o.lookup.items() if not m for e in edges(t)}
    require(len(absent) == len(o.marks), "history")
    for t, (_, m, _, _) in o.lookup.items():
        roots.add(partition(t))
        require(visit(t) == len(m), "support count")

    @cache
    def height(t):
        return 0 if isinstance(t, str) else max(map(height, t)) + 1

    counts = {
        "slots": len(slots),
        "branching": sum(len(s) > 1 for s in slots.values()),
        "marked_slots": len(marked),
        "max_arity": max(map(len, derivations)),
        "max_fan": max(map(len, slots.values())),
        "height": max(map(height, o.lookup)),
        "local_products": sum(map(len, local.values())),
        "local_wide": sum(len(v) > 128 for v in local.values()),
        "exchange_wide": sum(len(v) > 128 for v in derivations.values()),
    }
    for p in local:
        require(len(local[p]) == prod(len(slots[p, i]) for i in range(len(p))), p)
    for name, d in (
        ("observed", 0),
        ("degree2", 2),
        ("wide", 4),
        ("exchange", len(absent)),
    ):
        values = {p: sum(k <= d for k in v.values()) for p, v in derivations.items()}
        count = sum(values[p] for p in roots)
        counts[name + "_width"] = count if name == "exchange" else max(values.values())
        counts[name + "_products"] = sum(values.values())
        counts[name + "_bits"] = count.bit_length()
    counts["work"] = (
        3 * (len(derivations) + len(cover(next(iter(o.lookup)))))
        + 40 * len(slots)
        + 8 * sum(map(len, slots.values()))
        + 18 * len(derivations)
        + 8 * len(roots)
        + 12
    )
    height.cache_clear()
    visit.cache_clear()
    return counts


def exact_rank(matrix):
    a = [list(map(Fraction, row)) for row in matrix]
    k = 0
    for j in range(len(a)):
        piv = next((i for i in range(k, len(a)) if a[i][j]), None)
        if piv is None:
            continue
        a[k], a[piv] = a[piv], a[k]
        for i in range(k + 1, len(a)):
            q = a[i][j] / a[k][j]
            a[i] = [x - q * y for x, y in zip(a[i], a[k], strict=True)]
        k += 1
    return k


def spectrum(matrix):
    if not matrix:
        return {
            "rank": 0,
            "modular": 0,
            "positive": 0,
            "negative": 0,
            "distinct": 0,
            "mass": 0,
            "participation_ppm": 0,
            "stable_ppm": 0,
            "largest_ppm": 0,
        }, []
    ev = np.linalg.eigvalsh(matrix)
    zero = np.abs(ev).max() * 1e-10
    eig = ev[abs(ev) > zero]
    e = eig**2

    def ppm(x):
        return floor(1e6 * x + 0.5)

    return {
        "rank": len(eig),
        "modular": exact_rank(matrix),
        "positive": int(sum(eig > 0)),
        "negative": int(sum(eig < 0)),
        "distinct": len(set(map(tuple, matrix))),
        "mass": sum(row[i] for i, row in enumerate(matrix)),
        "participation_ppm": ppm(e.sum() ** 2 / (e**2).sum()),
        "stable_ppm": ppm(e.sum() / e.max()),
        "largest_ppm": ppm(e.max() / e.sum()),
    }, ev.tolist()


def replies(o, s, q):
    """Bound live replies without assuming native traversal order or dominance pruning."""
    raw, mandatory = defaultdict(list), defaultdict(list)
    by_root = defaultdict(dict)
    for r, k, price, _ in o.lookup.values():
        if len(k) > 2:
            continue
        raw[r].append(price)
        row = by_root[r]
        t = tuple(k)
        row[t] = min(price, row.get(t, price))
    for root, values in by_root.items():
        for support, cost in values.items():
            if all(
                cost < values[t]
                for n in range(len(support))
                for t in combinations(support, n)
                if t in values
            ):
                mandatory[root].append(cost)

    def limits(chart):
        all_prices = [v for rates in chart.values() for v in rates]
        bounds = {
            "root_replies": len(all_prices),
            "root_width": max(map(len, chart.values())),
        }
        for prefix, plus in (("at", 0), ("near", 1)):
            for label in ("baseline", "incumbent", "cheapest"):
                bounds[prefix + "_" + label] = sum(
                    v <= s[label] + plus for v in all_prices
                )
        return bounds

    lo, hi = limits(mandatory), limits(raw)
    for k in lo:
        require(lo[k] <= q[k] <= hi[k], (k, lo[k], q[k], hi[k]))
    return lo, hi


def intervals(o):
    cheapest = min(v for m, v in o.exact.items() if len(m) <= 2)
    one = [o.cost(i) for i in o.marks]
    strict = [
        (i, j)
        for i, j in combinations(o.marks, 2)
        if o.cost(i, j) < min(one[i], one[j])
    ]
    return {
        "baseline": o.base,
        "cheapest": cheapest,
        "marks": len(o.marks),
        "root_gain": o.base - cheapest,
        "single_gain": o.base - min([o.base, *one]),
        "singles": sum(s < o.base for s in one),
        "strict": len(strict),
        "joint_only": sum(one[i] == one[j] == o.base for i, j in strict),
    }


def approximations(ids, matrix, actual):
    """Hold the singleton terms fixed and vary the interaction estimate."""
    names = ("solo", "psd", "signed1", "signed2", "full")
    if not ids:
        return {k: () for k in names}
    values, vectors = np.linalg.eigh(matrix)
    scale = np.abs(values)
    tol = 1e-10 * scale.max()
    index = {x: i for i, x in enumerate(ids)}

    def choose(active):
        approx = (vectors * (values * active)) @ vectors.T

        def score(t):
            rows = [index[i] for i in t]
            exact = sum(matrix[i][i] for i in rows)
            return exact - sum(approx[i, j] for i, j in combinations(rows, 2))

        q = {t: score(t) for t in actual}
        threshold = max(q.values()) - 1e-8
        return min(
            (t for t, v in q.items() if v >= threshold), key=lambda t: (len(t), t)
        )

    def leading(n):
        # Retain tied absolute-eigenvalue clusters together.
        cut = sorted(scale, reverse=True)[min(n, len(ids)) - 1]
        return (scale > tol) & (scale >= cut - tol)

    return {
        "solo": choose(False),
        "psd": choose(values > tol),
        "signed1": choose(leading(1)),
        "signed2": choose(leading(2)),
        "full": choose(True),
    }


def conditional(o, mode, limit):
    def priority(h):
        votes = []
        bonuses = []
        for i in o.marks:
            if i == h:
                continue
            gain = o.cost(h) - o.cost(h, i)
            if gain:
                votes.append((gain, i))
            if gain > o.base - o.cost(i):
                bonuses.append(gain + o.cost(i) - o.base)
        lift = sum(bonuses)
        rank = (
            lift if mode == "interaction" else 0,
            len(votes),
            sum(g for g, i in votes),
            -h,
        )
        return rank, lift, len(bonuses), sorted(votes, key=lambda t: (-t[0], t[1]))

    (_, nv, vg, neg), lift, complements, pool = max(
        map(priority, o.marks), default=((0, 0, 0, 0), 0, 0, [])
    )
    h = -neg if nv else None
    H = o.cost(h) if nv else o.base
    ids = [i for g, i in pool[:limit]]
    d = {i: g for g, i in pool[:limit]}

    def value(i, j):
        return d[i] if i == j else o.cost(h, i, j) - o.cost(h, i) - o.cost(h, j) + H

    matrix = [[value(i, j) for j in ids] for i in ids]
    spectral, ev = spectrum(matrix)
    picks = []
    predicted = []
    for _ in range(3):
        gain, neg = max(
            (
                (d[i] - sum(value(i, j) for j in picks), -i)
                for i in ids
                if i not in picks
            ),
            default=(0, 0),
        )
        if gain <= 0:
            break
        picks.append(-neg)
        predicted.append(gain)
    summary = dict(
        complete=True,
        stop="complete" if nv > 1 else "degenerate" if nv else "no_hub",
        hub=h,
        hub_cost=H if nv else None,
        votes=nv,
        vote_gain=vg,
        lift=lift,
        complements=complements,
        count=len(ids),
        ids=ids,
        gains=list(d.values()),
        matrix=[[str(x) for x in row] for row in matrix],
        picks=picks,
        predicted=predicted,
        chosen=len(picks),
        hub_policy=mode,
        **spectral,
    )

    def gain(selected):
        scope = tuple(sorted((h, *selected))) if h is not None else ()
        return H - min(
            o.exact[v]
            for size in range(len(scope) + 1)
            for v in combinations(scope, size)
            if v in o.exact
        )

    def quadratic(t):
        return sum(d[i] for i in t) - sum(value(i, j) for i, j in combinations(t, 2))

    estimates = {}
    actual = {}
    errors, closed = Counter(), Counter()
    for n in range(min(3, len(ids)) + 1):
        for t in combinations(sorted(ids), n):
            estimates[t] = quadratic(t)
            actual[t] = gain(t)
            err = estimates[t] - actual[t]
            if n == 3:
                errors[err] += 1
                floor_value = max(actual[u] for u in combinations(t, 2))
                adjusted = max(estimates[t], floor_value) - actual[t]
                require(abs(adjusted) <= abs(err), t)
                closed[adjusted] += 1
            else:
                require(not err, (t, err))
    chosen = tuple(sorted(picks))
    require(sum(predicted) == estimates[chosen], picks)
    greedy = actual[chosen]
    brute = min(estimates, key=lambda t: (-estimates[t], len(t), t))
    optimum = max(actual.values())
    any_support = min(
        v for m, v in o.exact.items() if len(m) <= 3 or (len(m) == 4 and h in m)
    )
    best4 = min(v for m, v in o.exact.items() if len(m) <= 4)
    require(
        best4 <= any_support <= H - optimum <= H - greedy,
        (H, greedy, any_support, best4),
    )
    offdiag = [value(i, j) for i, j in combinations(ids, 2)]
    metrics = {
        "positive_pairs": sum(x > 0 for x in offdiag),
        "negative_pairs": sum(x < 0 for x in offdiag),
        "zero_pairs": offdiag.count(0),
        "thirds": errors.total(),
        "over": sum(v for k, v in errors.items() if k > 0),
        "under": sum(v for k, v in errors.items() if k < 0),
        "err_mass": sum(abs(k) * v for k, v in errors.items()),
        "closed_errors": closed.total() - closed[0],
        "closed_mass": sum(abs(k) * v for k, v in closed.items()),
        "forecast": estimates[chosen],
        "actual": greedy,
        "quadratic": actual[brute],
        "panel_best": optimum,
        "greedy_regret": optimum - greedy,
        "quadratic_regret": optimum - actual[brute],
        "panel_loss": H - optimum - any_support,
        "hub_loss": (any_support - best4 if nv else 0),
        "best4": best4,
        "unrestricted_gap": H - greedy - o.best,
    }
    alternatives = approximations(ids, matrix, actual)
    require(alternatives["full"] == brute, (h, ids))
    metrics.update(
        {
            k + "_regret": optimum - actual[t]
            for k, t in alternatives.items()
            if k != "full"
        }
    )
    if not nv:
        metrics["panel_loss"] = 0
    detail = {
        "summary": summary,
        "alternatives": {k: list(t) for k, t in alternatives.items()},
        "adjusted": {str(k): v for k, v in closed.items()},
        "triples": {str(k): v for k, v in errors.items()},
        "quadratic": list(brute),
        "best": list(min(actual, key=lambda t: (-actual[t], len(t), t))),
        "conditional_total": H - greedy,
        "grammar_min": o.best,
    }
    return summary, ev, metrics, detail


def run(binary, dest, files, mode, shared):
    if not binary:
        return
    args = [
        binary,
        "joint",
        "--source",
        files[0],
        "--out",
        dest,
        *PROBE,
        "--rank-hub",
        mode,
    ]
    args.extend(
        ["--shared-grammar", *FLAGS] if shared else ["--root-repair", "--seconds", "30"]
    )
    for f in files[1:]:
        args.extend(["--donor", f])
    process = subprocess.run(args, capture_output=True, check=False, timeout=60)
    require(
        process.returncode in ((0, 3) if shared else (0,)),
        (dest, process.returncode, process.stdout[:200], process.stderr[:400]),
    )


def verify(key, route, result, o, mode, limit):
    q = route["rank"]
    structure_counts = structure(o)
    x, ev, metrics, detail = conditional(o, mode, limit)
    sizes = intervals(o)
    sizes.update(
        incumbent=route["incumbent"],
        partitions=len(
            {partition(t) for t in o.lookup}
            | {c for t in o.lookup for _, _, c in edges(t)}
        ),
        roots=len({r for r, _, _, _ in o.lookup.values()}),
    )
    fields(q, {**x, **sizes, "structure": structure_counts, "allowance": CAP}, key)
    lo, hi = replies(o, sizes, q)
    components = ("structure", "collect", "index", "chart", "matrix", "spectrum")
    require(q["probe_work"] == sum(q[k + "_work"] for k in components), key)
    require(
        q["work"] <= CAP and q["prefix_work"] >= q["base_work"] + q["grammar_work"], key
    )
    require(
        q["work"]
        == q["prefix_work"] + q["probe_work"] + 256 + 3 * 48 + 2 * limit * limit,
        key,
    )
    require(q["work"] <= route["work"] == result["decision_work"], key)
    require(result["rank_work"] == q["work"], key)
    require(result["route_work"] + result["route_remaining"] == BUDGET, key)
    keys = (
        "marks partitions roots root_replies root_width at_incumbent near_incumbent "
        "near_cheapest root_gain single_gain branching max_fan local_products "
        "observed_products degree2_products wide_products exchange_products "
        "exchange_width exchange_bits exchange_wide singles strict joint_only votes vote_gain lift "
        "count mass distinct chosen modular positive negative participation_ppm stable_ppm largest_ppm"
    )
    expected = {**q, **structure_counts}
    features = route["features"] + [min(expected[k], 10_000_000) for k in keys.split()]
    fields(q, {"features": features}, key)
    detail.update(
        bounds=[lo, hi],
        structure=structure_counts,
        prices=sizes,
        eigenvalues=[round(float(v), 8) for v in ev],
    )
    return dict(
        case=key,
        mode=mode,
        **sizes,
        **metrics,
        **{
            k: q[k]
            for k in (
                "stop",
                "hub",
                "lift",
                "complements",
                "votes",
                "vote_gain",
                "count",
                "chosen",
                "rank",
                "positive",
                "negative",
                "modular",
                "distinct",
                "mass",
                "participation_ppm",
                "stable_ppm",
                "largest_ppm",
                "root_replies",
                "root_width",
                "work",
                "probe_work",
                "chart_work",
                "spectrum_work",
                "base_work",
            )
        },
        mandatory=lo["root_replies"],
        raw=hi["root_replies"],
        exchange_products=structure_counts["exchange_products"],
        degree2_products=structure_counts["degree2_products"],
    ), detail


def compare(folder, binary, entry):
    key, _, inputs, _ = entry
    root = folder / key
    if binary:
        root.mkdir()
    prior = None
    rows = []
    for mode in ("votes", "interaction"):
        dest = root / mode
        run(binary, dest, inputs, mode, True)
        paths, route, result, _case, o, rec = basis(dest, inputs, key)
        if prior is not None:
            require(rec == prior, key)
        prior = rec
        row, detail = verify(key, route, result, o, mode, PANEL)
        # Reconstruct the controller inputs in a second process. Direct
        # input paths refer to the committed prefix, never later restart trees.
        direct = root / (mode + "-direct")
        run(binary, direct, paths, mode, False)
        standalone = read(direct / "RESULT.json")
        q = route["rank"]
        side = standalone["rank"]
        require(not (direct / "witness.pb").exists(), direct)
        fields(side, {k: v for k, v in q.items() if k != "features"}, direct)
        # Store only integer diagnostics in reproducibility comparisons.
        ev = detail.pop("eigenvalues")
        cert = root / (mode + ".json")
        if not binary:
            old = read(cert)
            require(np.allclose(old.pop("eigenvalues"), ev, atol=1e-7, rtol=0.0), key)
            require(old == detail, key)
        else:
            save(cert, {**detail, "eigenvalues": ev}, False)
        rows.append(row)
    return dict(case=key, **prior), rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    opt = parser.add_mutually_exclusive_group(required=True)
    opt.add_argument("--binary", type=Path)
    opt.add_argument("--check", action="store_true")
    parser.add_argument("--workers", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    folder = args.out.resolve()
    binary = args.binary.resolve() if args.binary else None
    if binary:
        folder.mkdir(exist_ok=True)
    fixtures = {r[0]: r for r in panels(PREVIOUS) if r[0] in KEYS}
    entries = [fixtures[key] for key in KEYS]
    plan = folder / "plan.json"
    pin = digest(binary) if binary else read(plan)["binary"]
    save(
        plan,
        {
            "binary": pin,
            "driver": digest(Path(__file__)),
            "flags": FLAGS,
            "probe": PROBE,
            "files": {k: list(map(digest, fs)) for k, _, fs, _ in entries},
        },
        args.check,
    )
    rows = []
    sources = []
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        for i, (basis_row, records) in enumerate(
            executor.map(lambda e: compare(folder, binary, e), entries)
        ):
            sources.append(basis_row)
            rows.extend(records)
            if (i + 1) % 10 == 0:
                print(i + 1, "cases checked", flush=True)
    if binary:
        require(digest(binary) == pin, "changed binary")
    table(folder / "sources.tsv", sources, args.check)
    table(folder / "summary.tsv", rows, args.check)
    print(
        len(sources),
        "pools",
        len(rows),
        "conditional probes checked against enumeration and standalone",
    )


if __name__ == "__main__":
    main()
