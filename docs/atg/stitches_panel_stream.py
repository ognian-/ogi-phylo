"""Pay the frozen calendar. Share only exact purchases and reconstruct each full invoice."""

import argparse
import time
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require
from geo_actions import affinity
from reach_panel_runs import pin
from response_schedule import save
from stitches_panel_plan import CASES, METHODS, MODES, PREDICT_NS, VOTES
from stitches_panel_probes import inputs, publish
from stitches_panel_runs import Purchases, settle
from survive_predict import read_rows
from turns_panel_native import workers

PANEL = ("guarded", "double", "strict")


def routes(d):
    fixed = {}
    for x in read_rows(d / "race/tails.tsv"):
        key = x["case"], x["method"]
        require(key not in fixed, "duplicate vote")
        fixed[key] = x["continuation"]
    require(set(fixed) == {(c, m) for c in CASES for m in VOTES}, "missing vote")
    return fixed


def plan(policy, method, c, decisions, votes):
    root = decisions["triple" if method in VOTES else method]
    schedule = votes[c, method] if method in VOTES else root["continuation"]
    return {
        "method": method,
        "mode": policy,
        "start": root,
        "tail": schedule.split(",") if schedule else [],
    }


def founder(d, spec, fees, decisions, votes, expenses, primary, cpu, check):
    c = spec["case"]
    buyer = Purchases(d, spec, {}, cpu, check, "finish" if primary else "timing")
    live = d / "panel/live" / c
    opened = read(live / "opening.json")
    probes = read(live / "probes.json")
    if primary:
        buyer.reuse(probes)
    else:
        buyer.reuse(read(live / "paid.json"))
    runs = (
        [plan("finish", m, c, decisions, votes) for m in METHODS]
        if primary
        else [plan(mode, m, c, decisions, votes) for m in PANEL for mode in MODES]
    )
    save(
        live / ("orders.json" if primary else "control-orders.json"),
        {"orders": runs, "quotes": expenses},
        check,
    )
    policies = []
    for job in runs:
        mode = job["mode"]
        m = job["method"]
        usage, result = settle(
            buyer, opened, job["start"], fees, expenses, mode, m, job["tail"]
        )
        if m in VOTES or m == "triple":
            require(
                [r["folder"] for r in usage if r["step"] == "step2"]
                == [x["folder"] for x in probes],
                "voted on unpaid receipts",
            )
        policies.append((usage, result))
    held = {item["folder"] for usage, _ in policies for item in usage}
    if primary:
        save(live / "paid.json", list(buyer.cache.values()), check)
    calls = [
        r
        for r in [opened["initial"], *opened["records"], *buyer.cache.values()]
        if r["folder"] in held
    ]
    require(len(calls) == len(held), "missing purchase")
    print(c, len(calls), flush=True)
    return calls, [x for usage, _ in policies for x in usage], [r for _, r in policies]


def run(d, cpus, primary, check):
    root = d / "panel"
    target = root / ("live" if primary else "control")
    target.mkdir(exist_ok=True)
    locks = [
        d / "race/probe.json",
        d / "race/gate.json",
        root / "four.json",
        root / "probe-start.json",
        root / "prefix.json",
        root / "fees.json",
        root / "opening-start.json",
    ]
    if not primary:
        locks.append(root / "live/summary.json")
    for p in locks:
        pin(p)
    seal(
        target / "lock.json",
        [*locks, Path(__file__), d / "race/tails.tsv", d / "race/cost.json"],
        check,
    )
    require(
        read(d / "race/cost.json")["cpu_s"] * 1e9 <= PREDICT_NS,
        "forecast cost exceeded",
    )
    specs, fees, quotes, decisions = inputs(d)
    votes = routes(d)
    data = workers(
        specs,
        cpus,
        lambda s, cpu: founder(
            d,
            s,
            fees[s["case"]],
            decisions[s["case"]],
            votes,
            quotes[s["case"]],
            primary,
            cpu,
            check,
        ),
    )
    outputs = []
    for i, name in enumerate(("calls", "usages", "results")):
        path = target / (name + ".tsv")
        publish(path, [r for batch in data for r in batch[i]], check)
        outputs.append(path)
    extras = ("orders.json", "paid.json") if primary else ("control-orders.json",)
    seal(
        target / "summary.json",
        [
            target / "lock.json",
            *outputs,
            *(root / "live" / c / s for c in CASES for s in extras),
        ],
        check,
    )
    print(target.name, digest(target / "summary.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("stage", choices=["live", "control"])
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1,2,3")
    args = p.parse_args()
    if not args.check:
        start = time.monotonic()
        while not (args.q / "race/gate.json").is_file():
            require(time.monotonic() - start < 600, "missing supplementary policy seal")
            time.sleep(1)
    run(args.q.resolve(), affinity(args.cpus), args.stage == "live", args.check)
