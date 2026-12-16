"""Pay the remaining conditional queries only while witness bounds stay open."""

import argparse
from pathlib import Path
from time import perf_counter

import numpy as np

from active_shared_cover import profile
from active_shared_run import evaluate
from frontier_actions import require, table
from memory_shared_blocks import prepare, save


def refine(archive, case, check):
    start = perf_counter()
    folder = archive / "shared" / case
    ref, tips, graphs, active, lo, _hi, _literal = prepare(archive, case)
    _, m = evaluate(archive, graphs["release"], ref, tips, active, lo)
    offset = int(lo.sum() - lo[active].sum())
    evidence = {}
    reports = []
    for policy in ("lexical", "width"):
        extra = np.empty((len(active), 64), dtype=np.int32)
        count = 0
        for k in (3, 4):
            data = np.load(folder / f"block{k}.npz")
            bounds = np.load(folder / f"cover{k}.npz")
            rows = np.searchsorted(active + 1, data["positions"])
            upper = bounds["merged_upper"]
            lower = bounds["merged_lower"]
            order = np.flatnonzero(upper > lower)
            if policy == "width":
                width = upper - lower
                order = order[np.argsort(-width[order], kind="stable")]
            calls = []
            result = upper.copy()
            first = count
            for i in order:
                row = rows[i]
                if count:
                    result[i] = min(result[i], extra[row, :count].sum(axis=0).min())
                if lower[i] == result[i]:
                    continue
                floor, b = m.total([m.terms[t] for t in row])
                actual = floor + m.gap(b, m.root)
                calls.append(i)
                if actual < result[i]:
                    v = profile(m, b, offset)
                    require(v[row].sum() == actual, "incorrect optimal witness")
                    if count == extra.shape[1]:
                        extra = np.pad(extra, ((0, 0), (0, count)))
                    extra[:, count] = v
                    count += 1
                result[i] = actual
            price, _, loss = data["merged"].T
            require(np.array_equal(result, price + loss), "conditional price mismatch")
            evidence[f"{policy}_{k}"] = np.array(calls)
            reports.append(
                {
                    "case": case,
                    "order": k,
                    "policy": policy,
                    "all": len(rows),
                    "unresolved": len(order),
                    "queries": len(calls),
                    "added": count - first,
                    "carried": first,
                }
            )
            print(reports[-1], perf_counter() - start, flush=True)
        evidence[policy + "_extra"] = extra[:, :count]
    save(folder / "refine.npz", evidence, check)
    path = folder / "refine.tsv"
    table(path, reports, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("d3", "d4"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    refine(args.archive.resolve(), args.case, args.check)
