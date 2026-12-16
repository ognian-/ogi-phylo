"""Enumerate ambiguous polytomies separately from the locked forecast panel."""

import argparse
import json
import random
import subprocess
import tempfile
from functools import cache
from itertools import product
from pathlib import Path

import numpy as np

import frontier_trials as ft
import geo_panel as ep
import phase_temporal_batch as batch
import response_intervene_bits as packed
import survive_predict as sp
from directed_geometry import check

SEED = 193889
ALPHABET = "-ACMGRSVTWYHKDBN"


def binary_resolutions(children):
    # Every bipartition puts the earliest physical child on the left.
    if len(children) == 1:
        yield children[0]
        return
    for parts in range((1 << (len(children) - 1)) - 1):
        a, b = [children[0]], []
        for i, t in enumerate(children[1:]):
            (a if parts & (1 << i) else b).append(t)
        yield from product(binary_resolutions(a), binary_resolutions(b))


def expand(tree):
    if isinstance(tree, str):
        yield tree
        return
    for children in product(*(expand(c) for c in tree)):
        yield from binary_resolutions(children)


def reconstruct(x, code):
    """Retain unresolved stars after the fourth pure job."""
    original = ft.tree(x, *divmod(code, 256))
    calc = packed.packed(x)
    base = {1 << i: calc(k)[:2] for i, k in enumerate(original)}

    def order(t):
        if isinstance(t, str):
            return t, t
        (name, a), (_, b) = sorted(order(k) for k in t)
        return name, (a, b)

    words = {1 << i: order(k) for i, k in enumerate(original)}
    root = sum(base)
    tree = {root: sorted(base, key=words.get)}
    groups = set()
    for _ in range(4):
        _, new = packed.refine(base, groups)
        if not new:
            break
        for n, children in list(tree.items()):
            # Earlier refinements preserve the relative order of unchanged
            # children. Newly formed groups precede those children.
            keys = {}
            for g in new:
                members = tuple(i for i, c in enumerate(children) if c & g == c)
                if len(members) >= 2 and sum(children[i] for i in members) == g:
                    keys[g] = (len(members), members)
            if keys:
                for k in [n, *keys]:
                    tree[k] = []
                for item in sorted(keys, key=keys.get) + children:
                    candidates = (k for k in keys if k != item and k & item == item)
                    parent = min(candidates, key=int.bit_count, default=n)
                    tree[parent].append(item)
        groups.update(new)

    def visit(n):
        if n in words:
            return words[n][1]
        return tuple(visit(c) for c in tree[n])

    return visit(root)


def score_function(x):
    """Four explicit Sankoff prices per site, arbitrary vertex degrees."""

    def masks(row):
        codes = np.array([ALPHABET.index(c) for c in row])
        return (codes[:, None] & (1 << np.arange(4))) != 0

    leaves = {n: np.where(masks(row), 0, 100000) for n, row in x["leaves"].items()}
    reference = ~masks(x["reference"])

    @cache
    def costs(t):
        if isinstance(t, str):
            return leaves[t]
        return sum(
            np.minimum(c, c.min(axis=1, keepdims=True) + 1) for c in map(costs, t)
        )

    def score(t):
        return int((costs(t) + reference).min(axis=1).sum())

    return score


def neighbors(t):
    if isinstance(t, str):
        return
    for arm, exterior in (t, t[::-1]):
        if not isinstance(arm, str):
            a, b = arm
            yield a, (b, exterior)
            yield b, (a, exterior)
    a, b = t
    for subtree in neighbors(a):
        yield subtree, b
    for subtree in neighbors(b):
        yield a, subtree


def check_reachable(t, score, row):
    start, sixth = row["start"], row["sixth"]
    check(score(t) == start >= sixth >= row["terminal"], "wrong initial price")
    options = [v for v in neighbors(t) if score(v) == sixth] if row["ties"] else [t]
    check(len(options) >= row["ties"], "unreachable first move")
    last = {sixth} | {score(u) for v in options for u in neighbors(v)}
    check({row["terminal"], row["low"], row["high"]} <= last, "unreachable terminal")


def price(engine, folder, x, trees):
    path = folder / "test.txt"
    path.write_bytes(batch.encode(x, trees))
    output = subprocess.check_output([engine, "joint", "--forecast", path, "--deeper"])
    lines = output.decode().splitlines()
    check(len(lines) == len(trees) + 1, "incomplete CLI response")
    result = []
    for i, line in enumerate(lines):
        tag, *parts = line.split()
        record = {k: int(v) for k, v in (p.split("=") for p in parts)}
        if i < len(trees):
            check(tag == "forecast_tree" and record["index"] == i, "price order")
            result.append(record)
        else:
            check(tag == "forecast_stop" and record["trees"] == i, "batch size")
            return result, record
    raise AssertionError("missing summary")


def orders(tree):
    """Expand one ternary in all physical orders, fixing existing binary nodes."""
    if isinstance(tree, str):
        yield tree
        return
    if len(tree) == 2:
        yield from product(*(orders(c) for c in tree))
        return
    check(len(tree) == 3, "expected ternary")
    for a, b in binary_resolutions(tree):
        # The two new binary nodes each have two possible child orders.
        flipped = (a, b[::-1]) if b not in tree else (a[::-1], b)
        yield from ((a, b), (b, a), flipped, flipped[::-1])


def unresolved(engine, folder, q):
    out = []
    base = q / "temporal"
    files = json.loads((base / "freeze.json").read_bytes())["files"]
    ep.require_pins(base, files)
    ids = sp.read_rows(base / "held/cases.tsv")
    with np.load(base / "prices.npz") as data:
        for i, item in enumerate(ids):
            bad = data["nonbinary"][i]
            codes = data["codes"][i]
            for code in np.unique(codes[bad]):
                x = ft.data("literal-" + item["uid"])
                score = score_function(x)
                tree = reconstruct(x, int(code))
                choices = list(orders(tree))
                check(len(set(choices)) == 12, "expected one ternary")
                check(choices[::4] == list(expand(tree)), "refinement mismatch")
                quotes, _ = price(engine, folder, x, choices)
                mask = codes == code
                check(bad[mask].all(), "inconsistent nonbinary mark")
                pure = score(tree)
                check((data["pure"][i][mask][:, 4] == pure).all(), "pure mismatch")
                for t, r in zip(choices, quotes, strict=True):
                    check_reachable(t, score, r)
                    check(r["start"] <= pure, "refinement lost a state assignment")
                    out.append(
                        {
                            "uid": item["uid"],
                            "code": int(code),
                            "uses": int(mask.sum()),
                            "star": pure,
                            "shape": r["index"] // 4,
                            "order": r["index"] % 4,
                            **r,
                        }
                    )
    check(len(out) == 24, "incomplete unresolved cases")
    return out


def mirror(tree):
    if isinstance(tree, str):
        return tree
    return tuple(mirror(c) for c in reversed(tree))


def canonical(tree):
    if isinstance(tree, str):
        return tree, tree
    (first, a), (_, b) = sorted(canonical(c) for c in tree)
    return first, (a, b)


def universe():
    star = tuple("abcdef")
    trees = list(expand(star))
    ids = {t: i for i, t in enumerate(trees)}
    check(len(ids) == len(trees) == 945, "six-tip binary classes")
    adjacent = np.array([[ids[canonical(t)[1]] for t in neighbors(s)] for s in trees])
    check(adjacent.shape == (945, 8), "number of NNI neighbors")
    return star, trees, adjacent


def stars(engine, folder):
    star, trees, adjacent = universe()
    both = trees + [mirror(t) for t in trees]
    trial = []
    rng = random.Random(SEED)
    for basis in ("AC", "ACGT", ALPHABET[1:]):
        for n in (13, 31, 65, 129):

            def seq(basis=basis, n=n):
                return "".join(rng.choices(basis, k=n))

            x = {"reference": seq(), "leaves": {k: seq() for k in star}}
            score = score_function(x)
            fixed = np.array([score(t) for t in trees])
            near = np.minimum(fixed, fixed[adjacent].min(axis=1))
            optimum = np.minimum(near, near[adjacent].min(axis=1))

            def constrained(allowed, near=near, fixed=fixed):
                alt = np.where(allowed, near[adjacent], fixed[:, None])
                return np.minimum(fixed, alt.min(axis=1))

            strict = constrained(fixed[adjacent] < fixed[:, None])
            nonincreasing = constrained(fixed[adjacent] <= fixed[:, None])
            rows, summary = price(engine, folder, x, both)

            def field(k, rows=rows):
                return np.array([r[k] for r in rows]).reshape(2, len(trees))

            first, final = field("sixth"), field("terminal")
            check(np.all(field("start") == fixed), "star score disagreement")
            check(
                np.all(first >= near) and np.all(final >= optimum), "unreachable price"
            )
            best_tie = field("low")[0]
            check(np.all(best_tie >= strict), "infeasible gain from first tie")
            for t, row in zip(both, rows, strict=True):
                check_reachable(t, score, row)

            # Same ordered subset as one batch and as separate invocations.
            sample = trees[::30]
            warm, total = price(engine, folder, x, sample)
            cold_work = cold_all = 0
            for t, row in zip(sample, warm, strict=True):
                (cold,), single = price(engine, folder, x, [t])
                check(
                    all(
                        cold[k] == row[k]
                        for k in (
                            "start",
                            "sixth",
                            "terminal",
                            "low",
                            "high",
                            "sum",
                            "offers",
                            "ties",
                            "deep_gain",
                        )
                    ),
                    "cache affected prediction",
                )
                cold_work += cold["work"]
                cold_all += single["work"]
            trial.append(
                {
                    "alphabet": basis,
                    "sites": n,
                    "star": score(star),
                    "best": int(fixed.min()),
                    "classes": len(trees),
                    "eligible": int((optimum < fixed).sum()),
                    "gains": int((final[0] < fixed).sum()),
                    "exact": int((final[0] == optimum).sum()),
                    "regret": int((final[0] - optimum).sum()),
                    "available": int((fixed - optimum).sum()),
                    "tie_loss": int((final[0] - best_tie).sum()),
                    "other_strict": int((best_tie - strict).sum()),
                    "neutral": int((strict - nonincreasing).sum()),
                    "uphill": int((nonincreasing - optimum).sum()),
                    "changed_mirror": int((final[0] != final[1]).sum()),
                    "tied": int((field("ties")[0] > 1).sum()),
                    "nonconstant": int((field("low")[0] != field("high")[0]).sum()),
                    "deeper": int((field("deep_gain")[0] > 0).sum()),
                    "sample": len(sample),
                    "cold_kernel": cold_work,
                    "warm_kernel": sum(r["work"] for r in warm),
                    "cold_all": cold_all,
                    "warm_all": total["work"],
                    **summary,
                }
            )
    return trial


def run(q, engine, verify):
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        tables = {
            "unresolved.tsv": ep.tsv(unresolved(engine, folder, q)),
            "stars.tsv": ep.tsv(stars(engine, folder)),
        }
    tables["manifest.json"] = ep.encode(
        {
            "engine": ep.sha(engine.read_bytes()),
            "seed": SEED,
            "forecast": ep.sha((q / "temporal/freeze.json").read_bytes()),
            "sources": ep.pins(
                ep.SOURCE,
                [
                    "phase_refine.py",
                    "phase_temporal_batch.py",
                    "response_intervene_bits.py",
                    "frontier_trials.py",
                ],
            ),
            "outputs": {k: ep.sha(v) for k, v in tables.items()},
        }
    )
    ep.publish(q / "refine", tables, verify)
    for data in tables.values():
        print(data.decode(), end="")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.binary.resolve(strict=True), args.check)
