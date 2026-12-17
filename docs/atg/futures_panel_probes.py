"""Pay all priced fourth jobs before releasing any observations to the tail model."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from futures_panel_native import Cashier as Purchases
from futures_panel_plan import CAP, cases
from geo_actions import affinity
from reach_panel_runs import pin
from response_schedule import save
from stitches_panel_plan import INITIAL
from stitches_panel_runs import settle
from survive_predict import read_rows
from turns_panel_native import workers


def inputs(d):
    root = d / "panel"
    specs = read_rows(root / "roster.tsv")
    require([r["case"] for r in specs] == list(cases(d)), "missing founder")
    fees = {r["case"]: r for r in read_rows(root / "fees.tsv")}
    quotes = defaultdict(dict)
    for r in read_rows(d / "race/entries.tsv") + read_rows(d / "race/expenses.tsv"):
        quotes[r["case"]].setdefault(r["arm"], {}).update(r)
    decisions = defaultdict(dict)
    for r in read_rows(d / "race/decisions.tsv"):
        require(
            int(r["cap"]) * 1_000_000 == CAP
            and r["method"] not in decisions[r["case"]],
            "bad cap or duplicate",
        )
        decisions[r["case"]][r["method"]] = r
    require(
        all(set(decisions[c]) == set(INITIAL) for c in cases(d)),
        "missing initial policy",
    )
    return specs, fees, quotes, decisions


def publish(p, batch, check):
    if not check and not p.exists():
        tmp = p.with_suffix(".tmp")
        table(tmp, batch)
        tmp.replace(p)
    table(p, batch, check=True)
    print(p.name, len(batch), digest(p), flush=True)


def run(d, cpus, check):
    root = d / "panel"
    locks = [
        d / "race/lock.json",
        root / "opening-start.json",
        root / "prefix.json",
        root / "fees.json",
    ]
    for path in locks:
        pin(path)
    seal(
        root / "probe-start.json",
        [
            *locks,
            Path(__file__),
            *(
                Path(__file__).with_name(k + ".py")
                for k in (
                    "stitches_panel_runs",
                    "futures_panel_native",
                    "repairs_panel_final",
                    "turns_panel_stream",
                    "turns_panel_native",
                    "cursors_panel_native",
                )
            ),
            d / "race/decisions.tsv",
            d / "race/expenses.tsv",
        ],
        check,
    )
    specs, fees, quotes, decisions = inputs(d)

    def pay(spec, cpu):
        c = spec["case"]
        opened = read(root / "live" / c / "opening.json")
        buyer = Purchases(d, spec, {}, cpu, check, "probes")
        records, r = settle(
            buyer,
            opened,
            decisions[c]["double"],
            fees[c],
            quotes[c],
            "finish",
            "triple",
            [],
            True,
        )
        save(root / "live" / c / "probes.json", records, check)
        room = int(opened["remaining"])
        charged = []
        for x in records:
            room -= x["work"]
            charged.append({**x, "remaining": room})
        require(room == r["remaining"] and room >= 0, "unpaid probes")
        return charged, r

    batches = workers(specs, cpus, pay)
    publish(root / "probe.tsv", [r for _, r in batches], check)
    publish(root / "four.tsv", [r for b, _ in batches for r in b], check)
    seal(
        root / "four.json",
        [
            root / "probe-start.json",
            root / "probe.tsv",
            root / "four.tsv",
            *(root / "live" / c / "probes.json" for c in cases(d)),
        ],
        check,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="12,13,14")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
