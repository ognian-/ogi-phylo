"""Secondary frozen forecasts conditioned on a physically constructible continuation."""

import argparse
import time
from functools import cache
from pathlib import Path

import frontier_trials as ft
import numpy as np
from construct_spectral_graph import Landscape
from foundry_time import arrays, portfolio
from foundry_time_data import CLOCKS, OLD
from frontier_actions import digest, read, require, table, write
from next_paid_quartet import binary
from phase_tie_repair import snapshot
from survive_predict import read_rows


def refine(t, calc):
    if isinstance(t, str) or len(t) == 2:
        return t
    candidate = binary(t, calc)
    if candidate is not None:
        return candidate
    ordered = sorted(t, key=repr)
    out = ordered[0]
    for node in ordered[1:]:
        out = (out, node)
    return out


def attach(u, panel, prior):
    base = u.parent / OLD if prior else u
    seed = 7719319 if prior else 7719320
    roster = read_rows(base / ("policy/roster.tsv" if prior else "panel/roster.tsv"))
    sources = {r["case"]: Path(r["snapshot"]) / "witness.pb" for r in roster}
    offers = {
        (o["case"], o["parent"]): o
        for o in read_rows(
            base / ("temporal/fresh/parents.tsv" if prior else "policy/offers.tsv")
        )
    }
    for c, group in panel.items():
        g = Landscape(ft.data(f"literal-{seed}/{c}"))

        @cache
        def price(path, g=g):
            t, _, cost = snapshot(path)
            candidate = refine(t, g.calc)
            p = g.score(candidate)
            require(p <= cost, "binary resolution became dearer")
            moves = g.moves(candidate)
            best = max((v[0] for v in moves.values()), default=0)
            return p, p - best

        source = price(sources[c])
        for p, row in group["offers"].items():
            o = offers[c, p]
            options = [source, price(Path(o["neutral"])), price(Path(o["child"]))]
            row["base"] = source[1]
            row["resolve"] = min(row["price"], *(k[0] for k in options))
            row["proxy"] = min(row["price"], *(k[1] for k in options))
            row["deltas"] = [source[0] - row["resolve"], source[1] - row["proxy"]]
            if prior:
                for labels in row["labels"].values():
                    labels["target"][0] -= row["deltas"][1]
    return panel


def adjusted(training, test, s):
    source = arrays(training)
    held = arrays(test)
    labels = np.array([r["labels"][s]["target"][0] for r in source[1]])
    cap = np.quantile(abs(labels), 0.95)
    estimators = portfolio(source, held, s)
    for (c, p), row in zip(held[0], held[1], strict=True):
        yield {
            "case": c,
            "parent": p,
            "schedule": s,
            "method": "resolve",
            "gain": row["deltas"][0],
            "score": row["resolve"],
        }
        yield {
            "case": c,
            "parent": p,
            "schedule": s,
            "method": "one-step",
            "gain": row["deltas"][1],
            "score": row["proxy"],
        }
    for m, values in estimators.items():
        if m == "price":
            continue
        for (c, p), row, q in zip(held[0], held[1], values, strict=True):
            residual = float(np.clip(q[0], -cap, cap))
            score = min(row["price"], row["proxy"] - residual)
            yield {
                "case": c,
                "parent": p,
                "schedule": s,
                "method": "scaled-" + m,
                "gain": round(row["base"] - score, 7),
                "score": round(float(score), 7),
            }


def run(u, check):
    tic = time.process_time()
    root = u / "time"
    prior = attach(u, read(root / "prior.json"), True)
    fresh = attach(u, read(root / "fresh.json"), False)
    rows = []
    for s in CLOCKS:
        rows.extend(adjusted(prior, fresh, s))
    table(root / "scaled.tsv", rows, check)
    for name, panel in [("prior", prior), ("fresh", fresh)]:
        path = root / f"{name}-scaled.json"
        if check:
            require(read(path) == panel, "changed alternate features")
        else:
            write(path, panel)
    paths = [
        Path(__file__).resolve(),
        *(
            Path(__file__).with_name(k + ".py").resolve()
            for k in ("next_paid_quartet", "construct_spectral_graph")
        ),
        *(
            root / k
            for k in (
                "lock.json",
                "scaled-plan.json",
                "scaled.tsv",
                "prior-scaled.json",
                "fresh-scaled.json",
            )
        ),
    ]
    pins = {str(f): digest(f) for f in paths}
    target = root / "scaled-lock.json"
    if check:
        require(read(target) == pins, "alternate lock drift")
    else:
        write(target, pins)
    print(len(rows), digest(target), time.process_time() - tic)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("u", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.u.resolve(), args.check)
