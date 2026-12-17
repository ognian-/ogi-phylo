"""Explore one exact SPR lookahead at the paid, held stop positions."""

import argparse
from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

import horizons_panel_start as cohort
from alternatives_rights import verify_pins
from frontier_actions import require
from futures_tail_paths import packed, snapshot
from horizons_guard_open import SEED
from horizons_race_birth import spr
from horizons_race_fast import price_function
from horizons_value_fit import history
from stitches_rights import collection, fee, save


def study(root, check):
    verify_pins(root / "bills.json")
    stops = collection(root, "decisions")
    half, review = (collection(root, k) for k in ("half", "review"))
    forecasts, timing = [], []
    for (g, c), row in stops.items():
        if row["stop"] != "1":
            continue
        tic = process_time_ns()
        mark = history(root / "live/half" / g / c, row["order"])[-1]
        with patch.object(cohort, "SEED", SEED):
            x = cohort.inputs(c, g == "multi")
        inputs = [snapshot(p)[0] for p in mark.paths]
        messages = price_function(x)
        prices = [list(messages(t)) for t in inputs]
        best = min(map(min, prices))
        work = fee(process_time_ns() - tic)
        # Compare *every* placement, independently, off the prediction clock.
        explicit = packed(x)
        for t, before, predicted in zip(inputs, mark.prices, prices, strict=True):
            require(
                explicit(t) == before and list(map(explicit, spr(t))) == predicted,
                "SPR message mismatch",
            )
        require(mark.total == int(row["chart"]), "wrong decision state")
        key = {"group": g, "case": c}
        forecasts.append(
            {
                **key,
                "chart": mark.total,
                "best": best,
                "placements": sum(map(len, prices)),
                "strict": sum(p < mark.total for ps in prices for p in ps),
                "veto": int(best < mark.total),
            }
        )
        timing.append({**key, "charge": work})

    if not check and not (root / "spr_timing.tsv").exists():
        save(root / "spr_timing.tsv", timing, False)
    timed = collection(root, "spr_timing")
    save(root / "spr_forecast.tsv", forecasts, check)
    choices = []
    for r in forecasts:
        key = (r["group"], r["case"])
        gain = int(half[key]["price"]) - int(review[key]["price"])
        choices.append(
            {
                **r,
                "charge": int(timed[key]["charge"]),
                "actual": gain,
                "cost_of_stop": gain if not r["veto"] else 0,
                "saved_work": 0
                if r["veto"]
                else int(review[key]["total"]) - int(half[key]["total"]),
            }
        )
    save(root / "spr_review.tsv", choices, check)
    for g in ("base", "multi"):
        rows = [r for r in choices if r["group"] == g]
        print(
            g,
            len(rows),
            max(r["charge"] for r in rows),
            {
                field: sum(r[field] for r in rows)
                for field in (
                    "placements",
                    "strict",
                    "veto",
                    "cost_of_stop",
                    "saved_work",
                )
            },
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study(args.archive.resolve() / "guard", args.check)
