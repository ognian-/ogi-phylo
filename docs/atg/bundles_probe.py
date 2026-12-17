"""Reprice fixed donor pairs after two paid jobs with provenance on each derivation."""

import argparse
import hashlib
import time
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
from pathlib import Path

import frontier_trials as ft
import numpy as np
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from memory_temporal_physical import native, rights
from phase_tie_repair import snapshot
from survive_predict import read_rows

SEED = 7719321
PLAN = {
    "seed": SEED,
    "population": "64 holdout founders at precisely the path-first no donor two-job snapshot. No donor score, proof or branch outcomes beyond this point used for selection.",
    "menu": "All four ordered paired.offers entries per founder. Supplemental enumerate all unique physical two-donor sets in their union, retaining published order for registered donors and lexicographic SHA for new sets.",
    "forecast": "Compute cheaper literal, exact founder joint chart, incumbent after two jobs. Cache estimate min(job2, founder joint). Guarantee requires founder production inclusion. Compare with cheaper founder singleton and fresh singleton oracles. Structural control counts new derivations using at least one new prefix and one new donor edge in the union, with a spectral overlap control. Measured secondary diagnostics.",
    "targets": "Exact offline physical scores for all paired, singleton and expanded paired overlays. Number and margin of strict gains and newly reachable combinations beating both incumbent and cached joint. Count complementary pairs strictly beating both singleton prices. Labels unavailable to policies.",
    "paid_sample": "Take best predicted strict cached joint per founder (tie parent ID), cap 16 by forecast headroom. Sample 12 registered exhausted offers by uniform deterministic hash (one per additional founder). Add representative unselected genuine new strict or complementary pairs, prioritizing largest new wins then strongest pair-only wins, cap 12. All chosen paired donors and both singletons from the same restart. Additional supplemental paid tests if affordable and labeled. Controls use identical matched no-donor two jobs and +2 +4 restarts.",
    "protocol": "Native foundry release install. Run two jobs then four restarted early paths 5M 788039, 3M proof 120M verifier and external replay. Charge fully matched common prefixes. Compare terminal scores and retained proof lower owner, work and case-matched controls. Costs use completed checkpoints only. If timing constrained reduce exhausted sample in fixed hash order. No timing filter based on outcomes.",
    "exploration_seed": SEED,
}


def compressed(x):
    labels = sorted(x["leaves"])
    tips = {v: 1 << i for i, v in enumerate(labels)}
    patterns = Counter()
    for i, base in enumerate(x["reference"]):
        column = [x["leaves"][k][i] for k in labels]
        require(len({base, *column}) <= 2, "only reference-biallelic observations")
        patterns[tuple(int(v != base) for v in column)] += 1
    matrix = np.array(list(patterns), np.int16)
    return (
        tips,
        {
            tips[k]: np.stack([v, 1 - v], axis=1)[None, :, :]
            for k, v in zip(labels, matrix.T, strict=True)
        },
        np.array(list(patterns.values()), np.int64),
    )


def marked(tip, weights, subgraphs):
    """Bit k means this complete derivation uses a right absent from subgraph k."""
    union = set.union(*subgraphs)
    slots = defaultdict(lambda: defaultdict(list))
    for edge in union:
        parent, key, child = edge
        code = sum((edge not in g) << k for k, g in enumerate(subgraphs))
        slots[parent][key].append((child, code))

    @cache
    def visit(node):
        if isinstance(node, int):
            return tip[node], np.zeros(1, np.uint8)
        mask = np.zeros(1, np.uint8)
        msg = np.zeros((1, len(weights), 2), np.int16)
        for group in slots[node].values():
            ys, ms = zip(
                *((visit(v)[0], visit(v)[1] | tag) for v, tag in group), strict=True
            )
            z = np.concatenate(ys, axis=0)
            q = np.concatenate(ms)
            require(len(q) * len(mask) <= 20000, "panel enumeration budget")
            msg = (msg[:, None] + z[None, :]).reshape(-1, len(weights), 2)
            mask = (mask[:, None] | q[None, :]).ravel()
        if node is not None:
            msg = np.minimum(msg, msg[:, :, ::-1] + 1)
        return msg, mask

    y, bits = visit(None)
    return y[:, :, 0] @ weights, bits


def overlap(before, after):
    """Normalized adjacency resolvent in the graph of compatible local choices."""
    edges = sorted(before | after, key=repr)
    n = len(edges)
    index = defaultdict(list)
    for i, (u, _, _) in enumerate(edges):
        index[u].append(i)
    a = np.zeros((n, n))
    for i, (u, k, v) in enumerate(edges):
        a[i, index[v]] = 1
        a[i, [j for j in index[u] if edges[j][1] != k]] = 1
    a = np.maximum(a, a.T)
    norm = np.sqrt(np.maximum(1, a.sum(axis=1)))
    matrix = np.eye(n) - 0.5 * a / norm[:, None] / norm
    left = np.array([e not in after for e in edges], float)
    right = np.array([e not in before for e in edges], float)
    rng = np.random.default_rng(SEED)
    perm = rng.permutation(n)
    u = np.stack([left, left[perm]], axis=1)
    v = np.stack([right, right[perm]], axis=1)
    denom = (np.linalg.norm(left) * np.linalg.norm(right)) or 1
    return (u * np.linalg.solve(matrix, v)).sum(axis=0) / denom


def evaluate(tip, weights, founder, prefix, a, b):
    require(founder <= prefix, "lost cached rights")
    old = founder | a | b
    graphs = [prefix, old, prefix | a, prefix | b, founder | a, founder | b, founder]
    costs, masks = marked(tip, weights, graphs)
    values = {}
    for k, name in enumerate(
        ("job2", "cached", "left", "right", "old_left", "old_right", "initial")
    ):
        x = costs[(masks & (1 << k)) == 0]
        values[name] = int(x.min())
        values[name + "_paths"] = len(x)
    joined = costs[(masks & 3) == 3]
    triple = costs[(masks & 15) == 15]
    spec, shuf = overlap(prefix, old)
    score = int(costs.min())
    return {
        **values,
        "both": score,
        "both_paths": len(costs),
        "mixed": len(joined),
        "triple": len(triple),
        "best_mixed": int(joined.min()) if len(joined) else "",
        "mix_tie": int(np.any(joined == score)),
        "exclusive": int(np.any(triple == score)),
        "delayed_gain": values["job2"] - score,
        "cache_gain": max(0, values["job2"] - values["cached"]),
        "novel": min(values["job2"], values["cached"]) - score,
        "pair_only": min(values["left"], values["right"]) - score,
        "overlap": round(float(spec), 12),
        "shuffle": round(float(shuf), 12),
    }


def menu(candidates):
    files = {}
    seen = set()
    for r in candidates:
        a, b = r["neutral_sha"], r["child_sha"]
        for code, key in ((a, "neutral"), (b, "child")):
            path = Path(r[key])
            require(digest(path) == code, "stale donor")
            files[code] = path
        seen.add(frozenset((a, b)))
        yield (
            r["parent"],
            r["method"],
            Path(r["neutral"]),
            Path(r["child"]),
            int(r["admission"]),
        )
    for i, (a, b) in enumerate(combinations(sorted(files), 2)):
        if frozenset((a, b)) not in seen:
            yield f"x{i:03}", "cross", files[a], files[b], None


def prices(s, p, candidates):
    case = s["case"]
    x = ft.data(f"literal-{SEED}/{case}")
    tips, tip, weights = compressed(x)
    fpath = Path(s["snapshot"])
    path = Path(p["snapshot"])
    require(
        digest(path / "COMMIT.txt") == p["end_pin"]
        and digest(path / "witness.pb") == p["literal"]
        and digest(fpath / "COMMIT.txt") == s["commit"],
        "stale prefix",
    )
    founder = rights(native(fpath / "source.pb"), tips)
    prefix = rights(native(path / "source.pb"), tips)
    _, basis, _ = snapshot(fpath / "witness.pb")

    @cache
    def donor(v):
        _, obs, plain = snapshot(v)
        require(obs == basis, "unmatched literal")
        return rights(native(v), tips), plain

    for parent, method, left, right, expected in menu(candidates):
        a, cost1 = donor(left)
        b, cost2 = donor(right)
        result = evaluate(tip, weights, founder, prefix, a, b)
        require(
            result["initial"] == int(s["admission"])
            and result["job2"] == int(p["score"])
            and (expected is None or expected == result["cached"]),
            ("chart mismatch", case, parent, result, expected),
        )
        yield {
            "case": case,
            "parent": parent,
            "method": method,
            "file1": str(left),
            "file2": str(right),
            "sha1": digest(left),
            "sha2": digest(right),
            "literal1": cost1,
            "literal2": cost2,
            "literal_gain": max(0, result["job2"] - min(cost1, cost2)),
            **result,
        }


def choose(rows):
    primary = [r for r in rows if r["method"] != "cross"]
    known = sorted(
        (r for r in primary if r["cache_gain"] > 0),
        key=lambda r: (-r["cache_gain"], r["case"], r["parent"]),
    )
    exhausted = sorted(
        (r for r in primary if r["cache_gain"] == 0),
        key=lambda r: hashlib.sha256(
            f"{SEED}/{r['case']}/{r['parent']}".encode()
        ).digest(),
    )
    out = []
    seen = set()
    for pool, label, cap in ((known, "cached", 16), (exhausted, "exhausted", 12)):
        n = 0
        for r in pool:
            if r["case"] not in seen and n < cap:
                seen.add(r["case"])
                out.append({**r, "stratum": label})
                n += 1
    paid = {(r["case"], r["parent"]) for r in out}
    special = sorted(
        (
            r
            for r in rows
            if (r["case"], r["parent"]) not in paid
            and (r["novel"] > 0 or r["pair_only"] > 0)
        ),
        key=lambda r: (-r["novel"], -r["pair_only"], r["case"], r["parent"]),
    )
    return out + [{**r, "stratum": "diagnostic"} for r in special[:12]]


def run(root, check=False):
    started = time.process_time()
    out = root / "probe"
    require(PLAN == read(out / "plan.json"), "plan drift")
    inputs = [
        out / "plan.json",
        root / "panel/roster.tsv",
        root / "panel/none.tsv",
        root / "paired/lock.json",
        root / "paired/offers.tsv",
        Path(__file__),
    ]
    specs = read_rows(inputs[1])
    paid = {p["case"]: p for p in read_rows(inputs[2])}
    proposals = read_rows(inputs[4])
    require(len(specs) == len(paid) == 64 and len(proposals) == 256, "incomplete menu")
    rows = []
    for s in specs:
        case = s["case"]
        rows.extend(prices(s, paid[case], [r for r in proposals if r["case"] == case]))
        print(case, len(rows), round(time.process_time() - started, 4), flush=True)
    for name, records in (("prices", rows), ("selected", choose(rows))):
        dst = out / f"{name}.tsv"
        table(dst, records, check=check or dst.exists())
        inputs.append(dst)
    seal(out / "freeze.json", inputs, check)
    print(len(rows), len(choose(rows)), time.process_time() - started, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.check)
