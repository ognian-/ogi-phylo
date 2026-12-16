"""Measure the grammar-only independent-site relaxation after a neutral admission."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

from directed_oracle import native, parse_tree
from frontier_actions import digest, read, require, table
from reach_policy_language import grammar
from survive_predict import read_rows


def observations(tree):
    named, _, _, score, _ = parse_tree(tree, literal=True)
    ref = np.fromiter(
        (1 << b"ACGT".index(n) for n in tree.reference.upper()), dtype=np.uint8
    )
    leaves = {}
    for name, pairs in named.items():
        state = ref.copy()
        for site, mask in pairs:
            state[site - 1] = mask
        leaves[name] = state
    return ref, leaves, score


def sankoff(graph, ref, leaves):
    """Minimum unit mutation cost by site on the stored grammar, with fixed reference."""
    g = grammar(graph)
    require(len(leaves) < 65534 and tuple(sorted(leaves)) == g.tips, "leaf domain")
    bases = np.array([1, 2, 4, 8], dtype=np.uint8)[:, None]
    columns = np.flatnonzero(
        np.logical_or.reduce([ref != leaf for leaf in leaves.values()])
    )
    out = np.zeros(len(ref), dtype=np.int32)
    for start in range(0, len(columns), 1024):
        col = columns[start : start + 1024]
        messages = {}
        for v, slots in g.slots.items():
            if not slots:
                messages[v] = (bases != leaves[graph.names[v]][col]).astype(np.uint16)
                continue
            cost = np.zeros((4, len(col)), dtype=np.uint16)
            for alternatives in slots.values():
                kids = iter(alternatives)
                best = messages[next(kids)]
                for child in kids:
                    best = np.minimum(best, messages[child])
                cost += best
            if v == g.root:
                out[col] = cost[(bases == ref[col]).argmax(axis=0), np.arange(len(col))]
            else:
                messages[v] = np.minimum(cost, cost.min(axis=0) + 1)
    return out


def measure(job):
    root, case = job
    base = root / "runs" / case
    witness = native(base / "base/run/grammar-000000/witness.pb")
    ref, leaves, score = observations(witness)
    literal = sankoff(witness, ref, leaves)
    require(int(literal.sum()) == score, "initial tree not minimally labelled")
    cache = {}
    rows = []
    for arm in ("base", "regions", "release"):
        run = base / arm / "run"
        state = read(run / "RESULT.json")["grammar"]
        path = run / state["snapshot"] / "source.pb"
        sha = digest(path)
        require(
            sha == state["source_sha256"] and state["total"] == score,
            "invalid comparison",
        )
        if sha not in cache:
            graph = native(path)
            require(graph.reference == witness.reference, "reference mismatch")
            cache[sha] = sankoff(graph, ref, leaves)
        values = cache[sha]
        if arm == "base":
            old = values
        require(np.all(values <= old) and np.all(old <= literal), "lost old topology")
        delta = old - values
        rows.append(
            {
                "case": case,
                "arm": arm,
                "source_sha": sha,
                "score": score,
                "columns": len(ref),
                "active": int(np.count_nonzero(literal)),
                "independent": int(values.sum()),
                "response": int(delta.sum()),
                "affected": int(np.count_nonzero(delta)),
                "max_site": int(delta.max()),
                "disagreement": score - int(values.sum()),
            }
        )
    return rows


def execute(root, n, check):
    cases = [r["case"] for r in read_rows(root / "history.tsv") if r["arm"] == "base"]
    with ProcessPoolExecutor(max_workers=n) as pool:
        out = [
            r for rows in pool.map(measure, [(root, c) for c in cases]) for r in rows
        ]
    path = root / "sites.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), "independent site relaxations", digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("panel", type=Path)
    cli.add_argument("--jobs", type=int, default=2)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.panel.resolve(), args.jobs, args.check)
