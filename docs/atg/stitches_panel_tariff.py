"""Exploratory test-010 replay applying measured forecast CPU at every purchase."""

import argparse
import math
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_native import allowances
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from response_schedule_lock import tariff
from stitches_panel_plan import ARMS, CAP, CASES, PREDICT_NS
from stitches_panel_probes import inputs
from stitches_panel_runs import Purchases, settle
from survive_predict import read_rows
from turns_panel_audit import itemize
from turns_panel_native import workers

CASE = "test-010"


def run(d, cpu, check):
    root = d / "panel/tariff"
    root.mkdir(exist_ok=True)
    links = [
        d / "panel/live/audit.json",
        d / "panel/live/lock.json",
        d / "race/gate.json",
        d / "panel/probe-start.json",
    ]
    for path in links:
        pin(path)
    seal(root / "lock.json", [*links, Path(__file__), d / "race/gate_cpu.json"], check)
    specs, fees, quotes, decisions = inputs(d)
    spec = next(r for r in specs if r["case"] == CASE)
    offers = {
        (r["case"], r["method"]): r for r in read_rows(d / "panel/paired/offers.tsv")
    }
    before = read(d / "panel/live" / CASE / "opening.json")
    cost = math.ceil(read(d / "race/gate_cpu.json")["total"] * 1e9 / len(CASES))
    require(
        cost * len(CASES) <= PREDICT_NS and not int(spec["trigger"]),
        "unavailable tariff",
    )
    base = fees[CASE]
    fee = {**base, "fee": tariff(int(base["menu_ns"]) + cost), "fit_ns": cost}
    buyer = Purchases(d, spec, offers, cpu, check, "tariff")
    buyer.root = root / "calls"
    trigger = before["initial"]
    room = CAP - fee["fee"] - trigger["work"]
    starts = []
    for arm in ARMS:
        suppress = int(quotes[CASE][arm]["opening"]) > room
        require(room >= 12_000_000, "cannot launch")
        result = buyer.buy(
            arm, "step0", trigger, room, allowances(room, "step0", suppress)
        )
        starts.append(result)
        room -= result["work"]
    after = {**before, "records": starts, "remaining": room, "fee": fee["fee"]}
    decision = decisions[CASE]["double"]
    usage, result = settle(
        buyer,
        after,
        decision,
        fee,
        quotes[CASE],
        "finish",
        "double",
        decision["continuation"].split(","),
    )
    original = next(
        x
        for x in read_rows(d / "panel/live/results.tsv")
        if x["case"] == CASE and x["method"] == "double"
    )
    old = {x["folder"]: x for x in read_rows(d / "panel/live/calls.tsv")}
    old_calls = {
        (b["arm"], b["step"]): old[b["folder"]]
        for b in read_rows(d / "panel/live/usages.tsv")
        if b["case"] == CASE and b["method"] == "double"
    }
    charged = []
    calls = [trigger, *buyer.cache.values()]
    for b, x in zip(usage, calls, strict=True):
        itemize({k: str(v) for k, v in x.items()}, spec, offers)
        require(
            b["folder"] == x["folder"]
            and int(b["bill"]) == x["work"]
            and int(b["after"]) <= CAP,
            "unpaid call",
        )
        original_call = old_calls.get((x["arm"], x["step"]))
        charged.append(
            {
                **b,
                "score": x["score"],
                "lower": x["lower"],
                "same_literal": int(original_call["literal"] == x["literal"])
                if original_call
                else "",
                "old_work": original_call["work"] if original_call else "",
            }
        )
    rows = [
        {
            k: r[k]
            for k in (
                "case",
                "fee",
                "fit_ns",
                "used",
                "room",
                "score",
                "lower",
                "stop",
                "jobs",
                "probe_count",
                "tail_count",
                "program",
                "witness",
                "proof",
            )
        }
        for r in (original, result)
    ]
    files = [root / "lock.json"]
    for tag, batch in [("receipts", calls), ("charges", charged), ("results", rows)]:
        path = root / (tag + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
        print(tag, digest(path))
    seal(root / "summary.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpu", type=int, default=1)
    args = p.parse_args()
    workers([args.q.resolve()], [args.cpu], lambda d, cpu: run(d, cpu, args.check))
