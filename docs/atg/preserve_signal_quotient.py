"""Small-panel audit of two additional quotients for prices only, never production rights."""

import argparse
from collections import defaultdict
from functools import cache
from pathlib import Path

import numpy as np
from bundles_probe import compressed
from preserve_signal import (
    TEST,
    TRAIN,
    ft,
    ledger,
    native,
    prior,
    require,
    rights,
    table,
)
from preserve_signal_delta import Delta
from preserve_signal_real import fresh


def language(edges):
    """Nested tuples preserve full rooted topology and leaf identities."""
    slots = defaultdict(lambda: defaultdict(set))
    for u, k, v in edges:
        slots[u][k].add(v)

    @cache
    def visit(u):
        if isinstance(u, int):
            return {u}
        frontier = {()}
        for k in sorted(slots[u]):
            children = set.union(*(visit(v) for v in slots[u][k]))
            frontier = {p + (v,) for p in frontier for v in children}
        return frontier

    return {r[0] for r in visit(None)}


def sequence_key(t, aliases):
    if isinstance(t, int):
        return aliases[t]
    return tuple(sorted((sequence_key(v, aliases) for v in t), key=repr))


def prices(keys, tips, weights):
    @cache
    def message(t):
        if isinstance(t, int):
            return tips[t][0]
        vec = sum(message(c) for c in t)
        return np.minimum(vec, vec[:, ::-1] + 1)

    return [int(message(t)[:, 0] @ weights) for t in keys]


def audit(root, training):
    seed = TRAIN if training else TEST
    rows = prior(root) if training else fresh(root)
    for r in rows:
        case, arm = r["case"], r["arm"]
        x = ft.data(f"literal-{seed}/{case}")
        tips, msg, weights = compressed(x)
        representatives = {}
        aliases = {
            v: representatives.setdefault(x["leaves"][name], v)
            for name, v in tips.items()
        }
        current = rights(native(Path(r["snapshot"]) / "source.pb"), tips)
        optimum = int(r["admission"])

        def coloured(items, aliases=aliases):
            return {sequence_key(t, aliases) for t in items}

        paths = [Path(r["folder"]) / "search-000000"]
        if not training:
            paths.extend(
                root / "rights" / d / case / arm / "run" / f"search-{j:06d}"
                for d, j in [("step2", 0), ("tail4", 0), ("tail4", 1)]
            )
        for horizon, path in enumerate(paths, 1):
            for i, event in enumerate(ledger(path)):
                if event["event"] != "enrichment-offer" or not event.get("settled"):
                    continue
                require(event["start_TOTAL"] == optimum, "cached value drift")
                new = rights(native(Path(event["path"])), tips)
                mixed = Delta(current, new).mixed
                cached = min(optimum, event["TOTAL"])
                fresh_names = set()
                fresh_keys = set()
                if mixed:
                    old = language(current) | language(new)
                    fresh_names = language(current | new) - old
                    fresh_keys = coloured(fresh_names) - coloured(old)
                cost = prices(fresh_keys, msg, weights)
                optimum = min([cached, *cost])
                current |= new
                require(optimum == event["settled_TOTAL"], "quotient price drift")
                require(len(fresh_keys) <= len(fresh_names) <= mixed, "quotient grew")
                yield {
                    "case": case,
                    "arm": arm,
                    "horizon": horizon * 2,
                    "event": i,
                    "mixed": mixed,
                    "named": len(fresh_names),
                    "sequences": len(fresh_keys),
                    "better": sum(n < cached for n in cost),
                    "surplus": cached - optimum,
                }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for train, label in [(True, "old"), (False, "fresh")]:
        data = list(audit(args.root.resolve(), train))
        dst = args.root / "signal" / f"quotient-{label}.tsv"
        table(dst, data, check=args.check or dst.exists())
        for h in sorted({r["horizon"] for r in data}):
            rr = [r for r in data if r["horizon"] == h]
            print(
                label,
                h,
                len(rr),
                *[
                    sum(r[k] for r in rr)
                    for k in ("mixed", "named", "sequences", "better", "surplus")
                ],
                flush=True,
            )
