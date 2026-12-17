"""Price minimal sets of scaffold equalities that make a target orientation accessible."""

import argparse
import json
from itertools import product
from pathlib import Path
from time import process_time_ns

import numpy as np

from bundles_paired import (
    SEED,
    Blocks,
    Chart,
    Supports,
    digest,
    encode_source,
    ft,
    native,
    read_rows,
    require,
    rights,
    rooted,
    snapshot,
    table,
)
from construct_panel_donors import seal
from foundry_policy_common import Landscape, layout
from foundry_policy_subsets import Pair


def minimal(masks):
    """Deduplicate and discard supersets. Order by size and break ties lexically."""
    result = []
    for mask in sorted(set(masks), key=lambda k: (int(k).bit_count(), k)):
        if not any((old & mask) == old for old in result):
            result.append(mask)
    return tuple(result)


def alternatives(tree, ids, requested, n=8):
    """Inclusion-minimal opening masks by incoming donor role and requested bits."""
    if isinstance(tree, int):
        if tree >= n:
            return (0,), (0,)
        return ((), (0,)) if (requested >> tree) & 1 else ((0,), ())
    left, right = [alternatives(k, ids, requested, n) for k in tree]
    accessible = minimal(left[0] + left[1]), minimal(right[0] + right[1])
    gate = 1 << ids[tree]
    joined = tuple(gate | a | b for a, b in product(*accessible))
    return tuple(
        minimal((*joined, *(a | b for a, b in product(left[i], right[i]))))
        for i in [0, 1]
    )


def covers(tree, ids, targets, n=8):
    return minimal(
        mask
        for k in targets
        for side in alternatives(tree, ids, int(k), n)
        for mask in side
    )


def template(raw):
    return raw if isinstance(raw, int) else tuple(map(template, raw))


def rotate(x, code, anchor):
    """Write all template bits relative to the chosen donor before reusing Pair."""
    return {
        **x,
        "groups": [
            (a, c, b) if (code >> i) & 1 else (a, b, c)
            for i, (a, b, c) in enumerate(x["groups"])
        ],
        "anchors": [x["anchors"][anchor], x["anchors"][1 - anchor]],
    }


def sparse(pair, targets):
    masks = np.array(covers(pair.scheme, pair.ids, targets), dtype=np.int32)
    debt = pair.solve(masks) - pair.free
    i = min(
        range(len(masks)), key=lambda i: (debt[i], int(masks[i]).bit_count(), masks[i])
    )
    return masks, int(debt[i]), int(masks[i])


def check_coverage(masks, permitted):
    """Check that the upward closure is exactly all successful masks."""
    integer = np.arange(len(permitted))
    covered = np.logical_or.reduce([(integer & k) == k for k in masks])
    require(np.array_equal(covered, permitted), "wrong antichain")
    require(tuple(masks) == minimal(masks), "not minimal")


def worker(archive, row, opening, check):
    root = archive / "paired/cuts"
    case = row["case"]
    template0 = template(json.loads(opening["scaffold"]))
    x = ft.data(f"literal-{SEED}/{case}")
    x = rotate(x, int(opening["orientation"]), int(opening["anchor"]))
    start = process_time_ns()
    model = Pair(x, template0)
    require(
        model.free == int(opening["first"]) + int(opening["second"]),
        "different templates",
    )
    graph = Landscape(x)
    costs = np.array(
        [graph.score(layout(template0, ft.tree(x, 0, k))) for k in range(256)]
    )
    targets = np.flatnonzero(costs == costs.min())
    require(costs.min() == int(opening["admission"]), "different minimum")
    selected = process_time_ns()
    one, d1, first = sparse(model, targets[:1])
    single = process_time_ns()
    masks, debt, best = sparse(model, targets)
    joint = process_time_ns()
    all_masks = np.arange(512)
    dues = model.solve(all_masks) - model.free
    support = model.support(all_masks)
    permitted = support[:, targets].any(axis=1)
    brute = process_time_ns()
    check_coverage(one, support[:, targets[0]])
    check_coverage(masks, permitted)
    require(
        dues[-1] == int(opening["debt"])
        and dues[permitted].min() == debt
        and dues[support[:, targets[0]]].min() == d1,
        "debt mismatch",
    )
    require(dues[best] == debt <= d1 == dues[first], "wrong assignment")
    sizes = support.sum(axis=1)
    broad = max(
        np.flatnonzero(permitted & (dues == debt)), key=lambda k: (sizes[k], -k)
    )
    trace, values = model.solve(np.array([best]), trace=True)
    require(trace - model.free == debt, "traceback")
    src = Path(row["snapshot"]) / "source.pb"
    _, basis, _ = snapshot(src)
    h = Blocks(x, src)
    chart = Chart(h, rights(native(src), h.tips))
    scorer = Supports(x, h)
    actual = 0
    directory = root / case
    if not check:
        directory.mkdir(parents=True, exist_ok=True)
    for i, (t, state) in enumerate(zip(model.trees, values, strict=True), start=1):
        donor = directory / f"{i}.pb"
        if not check:
            encode_source(donor, x["reference"].encode(), [(t, state)])
        shape, observed, cost = snapshot(donor)
        require(shape == rooted(t) and observed == basis, "misidentified donor")
        actual += cost
        chart = Chart(h, rights(native(donor), h.tips), chart)
    value = scorer.evaluate(chart)
    require(
        actual == trace and value["best"] == costs.min(),
        "trace misses requested target",
    )
    require(
        sizes[best] <= chart.derivations - 1 <= sizes[broad], "inconsistent support"
    )
    stop = process_time_ns()
    result = {
        "case": case,
        "targets": len(targets),
        "first_target": targets[0],
        "debt_one": d1,
        "count_one": len(one),
        "count_all": len(masks),
        "permitted": permitted.sum(),
        "witness_mask": best,
        "nodes": best.bit_count(),
        "target_witness": next(k for k in targets if support[best, k]),
        "debt": debt,
        "full_debt": dues[-1],
        "minimum_rights": sizes[best],
        "actual": chart.derivations - 1,
        "maximum_rights": sizes[broad],
        "admission": value["best"],
        "masks": ",".join(map(str, masks)),
    }
    times = {
        "case": case,
        "orientations_ns": selected - start,
        "one_ns": single - selected,
        "all_ns": joint - single,
        "exhaustive_ns": brute - joint,
        "checks_ns": stop - brute,
    }
    print(case, result["count_all"], debt, dues[-1], flush=True)
    return result, times


def run(archive, check):
    root = archive / "paired"
    require(
        all(
            digest(Path(p)) == h
            for p, h in json.loads((root / "lock.json").read_text()).items()
        ),
        "stale opening",
    )
    panel = read_rows(archive / "panel/roster.tsv")
    openings = {
        r["case"]: r for r in read_rows(root / "labels.tsv") if r["method"] == "shared"
    }
    jobs = [worker(archive, r, openings[r["case"]], check) for r in panel]
    base = root / "cuts"
    output = base / "antichains.tsv"
    table(output, [row for row, _ in jobs], check=check or output.exists())
    timings = base / "timings.tsv"
    if not check and not timings.exists():
        table(timings, [row for _, row in jobs])
    script = Path(__file__).resolve()
    seal(
        base / "lock.json",
        [
            script,
            script.with_name("foundry_policy_subsets.py"),
            root / "lock.json",
            output,
            timings,
            *sorted(base.glob("test-*/*.pb")),
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
