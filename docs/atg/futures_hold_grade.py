"""Confirm frozen post-probe steering, conditional on paid observations."""

import argparse
from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

import numpy as np
import repairs_rights as old
from alternatives_rights import read_rows, verify_pins
from frontier_actions import ledger, require
from futures_hold_open import FIELDS
from futures_hold_start import SEED
from futures_rights import RESERVE, cost
from futures_tail_fit import MODES, probe
from futures_tail_grade import decision, quotes
from futures_tail_paths import neighbors, packed, snapshot
from stitches_rights import collection, fee, owner, save


def path(start, price):
    scores = [price(start)]
    cur = start
    for _ in range(4):
        best, t = min(((price(v), v) for v in neighbors(cur)), key=lambda r: r[0])
        if best < scores[-1]:
            cur = t
        scores.append(min(best, scores[-1]))
    return scores


def projections(run, pair, x):
    prices = []
    for i, local in enumerate(pair):
        events = ledger(run / f"search-{i:06d}")
        move = [e for e in events if e["event"] == "cursor"][-1]
        file = Path(move["path"])
        require(file.parent in (run, run / f"search-{i:06d}"), "invalid cursor path")
        tree, _, literal = snapshot(file)
        scores = path(tree, packed(x))
        require(scores[0] == local[0] == literal == move["after"], "wrong price")
        prices.append(scores)
    return {f"greedy{j}": prices[0][j] - prices[1][j] for j in (1, 2, 4)}


def acquire(study, check):
    root = study / "hold"
    verify_pins(root / "launch.json")
    models = {r["name"]: r["token"] for r in read_rows(study / "tail/models.tsv")}
    menu = collection(root / "race", "decisions")
    trial = read_rows(root / "live.tsv")
    trials = {(*owner(r), r["policy"]): r for r in trial}
    require(len(trial) == len(trials) == 240, "missing trial")
    choices = []
    timing = []
    for key in menu:
        g, c = key
        first, second = [trials[*key, p] for p in MODES]
        tic = process_time_ns()
        pair = probe(first["folder"])
        scores = quotes(pair, models, key)
        with patch.object(old, "SEED", SEED):
            x = old.inputs(c, g == "multi")
        bids = projections(Path(first["folder"]) / "run", pair, x)
        timing.append({"group": g, "case": c, "work": fee(process_time_ns() - tic)})
        require(pair == probe(second["folder"]), "unmatched pair")
        choices.append(
            {
                "group": g,
                "case": c,
                **{k: decision(pair, v) for k, v in (scores | bids).items()},
            }
        )
    save(root / "choices.tsv", choices, check)
    if not check and not (root / "timing.tsv").exists():
        save(root / "timing.tsv", timing, False)
    times = collection(root, "timing")
    fees = collection(root / "rights", "entry/timing")
    # Forecasting was prepaid in aggregate at 1.25M per case on the preceding
    # run. Reuse its token directly. Menu refusal pays the menu in the reserve.
    max_decline = max(cost(e) for e in fees.values())
    peak = max(int(r["work"]) for r in times.values())
    require(max(peak, max_decline) + 1250000 <= RESERVE, "forecast budget")
    print("worst after probe", peak, "menu decline", max_decline)
    return trials, menu, choices


def run(study, check):
    trials, menu, choices = acquire(study, check)
    results = []
    for g, n in (("base", 64), ("multi", 16)):
        rows = [r for r in choices if r["group"] == g]
        require(len(rows) == n, "coverage")
        draw = np.random.default_rng(SEED).integers(0, n, (5000, n))

        def pick(r, method, buy):
            route = menu[owner(r)]
            yes = buy == "always" or (buy != "never" and int(route["buy_" + buy]))
            return trials[*owner(r), MODES[r[method]] if yes else "tbr24"]

        def field(policy, k):
            return np.array([int(r[k]) for r in policy])

        incumbent = [pick(r, "price", "never") for r in rows]
        cheaper = [pick(r, "price", "always") for r in rows]
        for buy in ("never", "always", *FIELDS):
            for method in (
                "price",
                "greedy1",
                "greedy2",
                "greedy4",
                "forecast",
                "local",
            ):
                if buy == "never" and method != "price":
                    continue
                chosen = [pick(r, method, buy) for r in rows]
                direct = [pick(r, "price", buy) for r in rows]
                item = {
                    "group": g,
                    "gate": buy,
                    "method": method,
                    **{
                        k: int(field(chosen, k).sum())
                        for k in ("price", "floor", "total", "jobs")
                    },
                }
                for name, control in (
                    ("vs_long", incumbent),
                    ("vs_price", cheaper),
                    ("vs_same", direct),
                ):
                    d = field(control, "price") - field(chosen, "price")
                    a, b = np.quantile(d[draw].sum(axis=1), [0.025, 0.975])
                    item.update(
                        {
                            name: int(d.sum()),
                            name + "_low": a,
                            name + "_high": b,
                            name + "_wins": int(sum(d > 0)),
                            name + "_losses": int(sum(d < 0)),
                            name + "_changed": sum(
                                x["policy"] != y["policy"]
                                for x, y in zip(control, chosen, strict=True)
                            ),
                        }
                    )
                results.append(item)
                if method in ("price", "greedy4"):
                    print(
                        g, buy, method, item["price"], item["vs_long"], item["vs_same"]
                    )
    save(study / "hold/summary.tsv", results, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), args.check)
