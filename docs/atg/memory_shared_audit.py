"""Audit support, recovered full scores and concentration of the changed pair graph."""

import argparse
from pathlib import Path

import numpy as np

from frontier_actions import require, table
from memory_shared_blocks import Oracle, prepare
from memory_shared_diagram import panel
from reach_policy_language import grammar
from survive_predict import read_rows


def audit(root, case, check):
    folder = root / "shared" / case
    ref, tips, graphs, active, lo, _hi, literal = prepare(root, case)
    pair = np.load(folder / "block2.npz")
    mod = pair["base"] > pair["release"]
    rows = panel(len(active), 2)
    endpoints = rows[mod]
    degree = np.bincount(endpoints.ravel(), minlength=len(active))
    chosen = (
        np.random.default_rng(77341).choice(len(active), 100, replace=False)
        if case == "d4"
        else np.arange(len(active))
    )
    donor = np.load(folder / "donor.npz")["score"]
    concentration = {
        "case": case,
        "donor_changes": int(np.sum(literal != donor)),
        "donor_gain": int(np.maximum(0, literal - donor).sum()),
        "endpoints": int(np.count_nonzero(degree)),
        "hub": int(active[np.argmax(degree)] + 1),
        "degree": int(degree.max()),
        "panel_edges": int(np.isin(endpoints, chosen).all(axis=1).sum()),
    }
    print(concentration, flush=True)
    file = folder / "support.tsv"
    table(file, [concentration], check=check or file.exists())
    archive = np.load(folder / "crosscheck.npz")
    evidence = []
    old = grammar(graphs["base"]).edges
    g = grammar(graphs["release"])
    keys = list(g.slots)
    oracle = Oracle(root / "shared/block.so", graphs["release"], ref, tips, active)
    owner = np.repeat(np.arange(len(keys)), np.diff(oracle.node))
    edges = set()
    for r in read_rows(folder / "trials.tsv"):
        key = f"{r['order']}_{r['row']}_release"
        selected = archive[key + "_selection"]
        vector = archive[key + "_scores"]
        full = lo.sum() - lo[active].sum() + vector.sum()
        require(
            np.all(vector >= lo[active]) and full >= literal.sum(),
            "possible improvement, recheck witness",
        )
        # Slot order is the exported postorder. Walk downward from the UA.
        pending = [len(keys) - 1]
        visited = set()
        fresh = set()
        while pending:
            p = pending.pop()
            require(p not in visited, "repeated child")
            visited.add(p)
            for s in range(oracle.node[p], oracle.node[p + 1]):
                child = selected[s]
                require(
                    child in oracle.child[oracle.slot[s] : oracle.slot[s + 1]],
                    "invalid physical edge",
                )
                edge = (g.rules[keys[p]], g.rules[keys[child]])
                if edge not in old:
                    fresh.add(edge)
                pending.append(child)
        require(
            np.count_nonzero(oracle.tip[list(visited)] >= 0) == len(tips)
            and np.array_equal(np.isin(owner, list(visited)), selected >= 0),
            "incomplete witness",
        )
        strict = int(r["release"]) < min(int(r["base"]), int(r["donor"]))
        if strict:
            edges.update(fresh)
        evidence.append(
            {
                **r,
                "better_than_union": int(strict),
                "new_connections": len(fresh),
                "full_score": full,
                "incumbent": literal.sum(),
            }
        )
    file = folder / "witness.tsv"
    table(file, evidence, check=check or file.exists())
    strict = [r for r in evidence if r["better_than_union"]]
    print(
        case,
        "strict",
        len(strict),
        "new_edges",
        len(edges),
        "rows_without",
        sum(not r["new_connections"] for r in strict),
        "full",
        min(r["full_score"] for r in strict),
        max(r["full_score"] for r in strict),
        flush=True,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("case", choices=("d3", "d4"))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    audit(args.archive.resolve(), args.case, args.check)
