"""Price physical grammar admissions and the donor-only union, including compensation."""

import argparse
from pathlib import Path
from time import perf_counter

import numpy as np

from active_shared import MEMORY, solve
from active_shared_expand import closure
from directed_oracle import native
from frontier_actions import digest, require, table
from memory_shared_blocks import REACH, Oracle, prepare, save, upper
from memory_shared_diagram import panel
from reach_policy_sites import observations, sankoff
from survive_predict import read_rows


def cohort(archive, case, active, k):
    folder = archive.parent / MEMORY / "shared" / case
    if k == 2:
        return panel(len(active), 2)
    require(
        np.array_equal(np.load(folder / "sites.npz")["active"], active),
        "active set mismatch",
    )
    if k == 4 and case == "d4":
        data = np.load(folder / "target.npz")
        indices = data["indices"]
        rows = indices[panel(len(indices), 4)]
    else:
        data = np.load(folder / f"block{k}.npz")
        rows = panel(len(active), k)
    return rows[data["base"] > data["release"]]


def proposals(archive, case, ref, tips):
    folder = archive.parent / REACH / "policy/dag/main"
    out = []
    for r in read_rows(folder / "offers.tsv"):
        if r["case"] != case or r["arm"] != "release" or r["admitted"] != "1":
            continue
        donor = Path(r["file"])
        require(digest(donor) == r["sha"], "changed donor")
        tree = native(donor)
        basis, leaves, score = observations(tree)
        require(
            np.array_equal(ref, basis)
            and set(tips) == set(leaves)
            and all(np.array_equal(tips[t], leaves[t]) for t in tips),
            "donor basis",
        )
        p = sankoff(tree, ref, tips)
        require(int(p.sum()) <= score == int(r["score"]), "donor price")
        out.append(p)
    return out


def evaluate(archive, graph, ref, tips, active, lo):
    oracle = Oracle(
        archive.parent / MEMORY / "shared/block.so", graph, ref, tips, active
    )
    model = solve(oracle, int(lo.sum() - lo[active].sum()))
    require(np.array_equal([r[0] for r in model.terms], lo[active]), "singletons")
    return oracle, model


def literal_union(base, donors, active, rows, full):
    out = base.copy()
    for values in donors:
        d = values[active][rows].sum(axis=1)
        whole = int(values.sum()) - full
        require(whole >= 0, "better imported tree")
        b, q, r = out.T
        best = b + r
        if not whole:
            best = np.minimum(d, best)
        q[:] = np.where(d < b, whole, np.where(d == b, np.minimum(q, whole), q))
        b[:] = np.minimum(b, d)
        r[:] = best - b
    return out


def report(case, k, x, y, label):
    b, q, r = x.T
    a, p, s = y.T
    hard = b > a
    kept = p == 0
    better = b + r > a + s
    require(np.all(b >= a) and np.all(b + r >= a + s), "not nested")
    return {
        "case": case,
        "order": k,
        "comparison": label,
        "rows": len(x),
        "drop": hard.sum(),
        "compatible": (hard & kept).sum(),
        "costly": (hard & ~kept).sum(),
        "peak_penalty": int(p[hard].max(initial=0)),
        "full_tied_drop": better.sum(),
        "full_tied_flat": (better & ~hard).sum(),
        "full_tied_savings": (b + r - a - s).sum(),
        "drop_without_tied_gain": (hard & ~better).sum(),
        "easier_flat": ((q > p) & ~hard).sum(),
    }


def run(archive, case, check):
    start = perf_counter()
    folder = archive / "shared" / case
    folder.mkdir(parents=True, exist_ok=True)
    ref, tips, graphs, active, lo, _hi, literal = prepare(archive, case)
    offers = proposals(archive, case, ref, tips)
    owners = {}
    metrics = []
    for arm, graph in [*graphs.items(), ("projected", closure(graphs["release"]))]:
        positions, lower = active, lo
        if arm == "projected":
            lower = sankoff(graph, ref, tips)
            positions = np.flatnonzero(upper(graph, ref, tips) > lower)
        _, m = evaluate(archive, graph, ref, tips, positions, lower)
        metrics.append(
            {
                "case": case,
                "arm": arm,
                "donors": len(offers),
                "width": len(ref),
                "active": len(positions),
                "independent": lower.sum(),
                "full": m.full,
                "incumbent": literal.sum(),
                "nodes": len(m.rank) - 1,
                "sum_states": len(m.sums),
            }
        )
        print(metrics[-1], perf_counter() - start, flush=True)
        if arm != "projected":
            owners[arm] = m
        require(
            m.full == int(literal.sum()), "strict improvement or lost owner, inspect"
        )
    report_file = folder / "models.tsv"
    table(report_file, metrics, check=check or report_file.exists())
    reports = []
    for k in [2, 3, 4] if case in ("d3", "d4") else [2]:
        rows = cohort(archive, case, active, k)
        old, new = [m.batch(rows) for m in owners.values()]
        union = literal_union(old, offers, active, rows, int(literal.sum()))
        data = {
            "positions": active[rows] + 1,
            "literal": literal[active][rows].sum(axis=1),
            "singleton": lo[active][rows].sum(axis=1),
            "base": old,
            "union": union,
            "merged": new,
        }
        save(folder / f"block{k}.npz", data, check)
        for label, x in (("base", old), ("union", union)):
            reports.append(report(case, k, x, new, label))
            print(reports[-1], perf_counter() - start, flush=True)
    table(
        folder / "summary.tsv",
        reports,
        check=check or (folder / "summary.tsv").exists(),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.case, args.check)
