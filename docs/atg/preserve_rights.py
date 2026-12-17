"""Generate two physically nested openings with equal debt and fixed incumbent."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

import numpy as np

from bundles_paired import (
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
from bundles_paired_cuts import Pair, rotate, template
from bundles_paired_live import verify_pins
from construct_panel_donors import seal
from foundry_policy_common import Landscape, layout
from preserve_rights_panel import SEED


def agreements(pair, masks):
    """Trace all masks in parallel. Compute actual label equalities after joint pricing."""
    rows = {}

    def visit(s, a, b):
        if isinstance(s, int):
            x, y = pair.private(a), pair.private(b)
            return (x[:, :, None] + y[:, None, :]).reshape(1, -1, 4)
        v = sum(visit(k, x, y) for k, x, y in zip(s, a, b, strict=True))
        if len(v) == 1 and len(masks) > 1:
            v = np.repeat(v, len(masks), axis=0)
        forced = ((masks >> pair.ids[s]) & 1).astype(np.int16)
        v[:, :, 1:3] += 100 * forced[:, None, None]
        rows[s] = v
        for bit in (1, 2):
            v = np.minimum(v, v[:, :, np.arange(4) ^ bit] + 1)
        return v

    totals = visit(pair.scheme, *pair.trees)[:, :, 0].sum(axis=1) - pair.free
    actual = np.zeros_like(masks)

    def trace(s, prev):
        if isinstance(s, int):
            return
        values = rows[s] + pair.distance[prev]
        selected = np.take_along_axis(values, prev[:, :, None], axis=2)[:, :, 0]
        state = np.where(selected == values.min(axis=2), prev, values.argmin(axis=2))
        matched = ((state == 0) | (state == 3)).all(axis=1)
        actual[matched] |= 1 << pair.ids[s]
        for k in s:
            trace(k, state)

    trace(pair.scheme, np.zeros((len(masks), len(pair.col)), dtype=np.int16))
    require(
        ((actual & masks) == masks).all() and (totals[actual] == totals).all(),
        "closure costs",
    )
    return totals, actual


def select(debt, closure, allowed, optimal):
    """Lexicographic primary contrast with deterministic non-exposure fallback."""
    if len(allowed) != len(debt):
        raise ValueError("mask universe mismatch")
    unique = {}
    for mask, gate in enumerate(closure):
        unique.setdefault(int(gate), mask)
    ids = np.array(list(unique.values()))
    realized = allowed[closure[ids]]
    count = realized.sum(axis=1)
    winners = realized[:, optimal]
    bits = [int.from_bytes(b, "little") for b in np.packbits(realized, axis=1)]
    tied = [int.from_bytes(b, "little") for b in np.packbits(winners, axis=1)]
    layer = {}
    for j, k in enumerate(ids):
        layer.setdefault((int(debt[k]), tied[j]), []).append(j)
    best = None
    for (delta, w), group in layer.items():
        for i in group:
            for j in group:
                if bits[i] & bits[j] != bits[i]:
                    continue
                rank = (
                    count[i] == count[j],
                    w.bit_count() != 1,
                    delta,
                    int(count[i] - count[j]),
                    int(count[i]),
                    int(ids[i]),
                    int(ids[j]),
                )
                if best is None or rank < best:
                    best = rank
    return best[-2:]


def worker(args):
    archive, row, lab, check = args
    start = process_time_ns()
    case = row["case"]
    x = ft.data(f"literal-{SEED}/{case}")
    src = Path(row["snapshot"]) / "source.pb"
    _, basis, initial = snapshot(src)
    scheme = template(json.loads(lab["scaffold"]))
    anchor = int(lab["anchor"])
    graph = Landscape(x)
    costs = np.array(
        [graph.score(layout(scheme, ft.tree(x, anchor, k))) for k in range(256)]
    )
    target = int(np.argmin(costs))
    require(costs[target] == int(lab["admission"]) < initial, "wrong template")
    x = rotate(x, target, anchor)
    model = Pair(x, scheme)
    masks = np.arange(512)
    debt, closure = agreements(model, masks)
    allowed = model.support(masks)
    optimal = costs[np.arange(256) ^ target] == costs[target]
    thin, broad = select(debt, closure, allowed, optimal)
    chosen = process_time_ns()
    h = Blocks(x, src)
    first = Chart(h, rights(native(src), h.tips))
    scorer = Supports(x, h)
    out = []
    for arm, k in [("thin", thin), ("broad", broad)]:
        path = archive / "rights/files" / case / arm
        if not check:
            path.mkdir(parents=True, exist_ok=True)
        assignment, states = model.solve(np.array([k]), trace=True)
        require(assignment == model.free + debt[k], "scalar traceback")
        chart = first
        charged = []
        for i, (tree, vals) in enumerate(
            zip(model.trees, states, strict=True), start=1
        ):
            file = path / f"{i}.pb"
            if not check:
                encode_source(file, x["reference"].encode(), [(tree, vals)])
            shape, obs, price = snapshot(file)
            require(obs == basis and shape == rooted(tree), "donor changed")
            charged.append(price)
            chart = Chart(h, rights(native(file), h.tips), chart)
        physical = scorer.evaluate(chart)
        support = allowed[closure[k]]
        require(
            assignment == sum(charged)
            and chart.derivations == 1 + int(support.sum())
            and physical["best"] == costs[target],
            "physical verification",
        )
        require(
            physical["whole_ties"] == int((support & optimal).sum()), "winner count"
        )
        out.append(
            {
                "case": case,
                "arm": arm,
                "first": str(path / "1.pb"),
                "second": str(path / "2.pb"),
                "source": row["source"],
                "debt": debt[k],
                "admission": physical["best"],
                "paths": chart.derivations,
                "target": target,
                "orientation": target,
                "anchor": anchor,
                "scaffold": lab["scaffold"],
                "mask": k,
                "matched": closure[k],
                "template": lab["template"],
                "original": lab["orientation"],
                "before": initial,
                "free": model.free,
                "first_assigned": charged[0],
                "second_assigned": charged[1],
                "optima": physical["whole_ties"],
                "candidates": len(set(closure.tolist())),
                "exposed": int(thin != broad),
                "sha1": digest(path / "1.pb"),
                "sha2": digest(path / "2.pb"),
            }
        )
    print(
        case,
        thin,
        broad,
        out[0]["debt"],
        out[0]["paths"],
        out[1]["paths"],
        out[0]["optima"],
        flush=True,
    )
    return out, {
        "case": case,
        "selection_ns": chosen - start,
        "total_ns": process_time_ns() - start,
    }


def run(archive, check):
    root = archive / "rights"
    verify_pins(archive / "paired/lock.json")
    rows = read_rows(archive / "panel/roster.tsv")
    labels = {
        r["case"]: r
        for r in read_rows(archive / "paired/labels.tsv")
        if r["method"] == "shared"
    }
    with ProcessPoolExecutor(2) as pool:
        results = list(
            pool.map(
                worker, [(archive, row, labels[row["case"]], check) for row in rows]
            )
        )
    menu = root / "menu.tsv"
    table(
        menu,
        [item for records, _ in results for item in records],
        check=check or menu.exists(),
    )
    timings = root / "timings.tsv"
    if not check and not timings.exists():
        table(timings, [v for _, v in results])
    script = Path(__file__).resolve()
    seal(
        root / "lock.json",
        [
            script,
            script.with_name("foundry_policy_subsets.py"),
            script.with_name("bundles_paired_cuts.py"),
            archive / "paired/lock.json",
            root / "plan.json",
            menu,
            timings,
            *sorted(root.glob("files/*/*/*.pb")),
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
