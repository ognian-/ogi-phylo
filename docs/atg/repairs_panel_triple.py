"""Exploratory paired dispatch after the primary readout, keeping one or both challengers."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from reach_panel_runs import pin
from repairs_panel_audit import audit
from repairs_panel_final import Purchases, steps
from repairs_panel_plan import CASES, CHAMPION, SHORT
from repairs_panel_stream import policy
from survive_predict import read_rows
from turns_panel_audit import itemize
from turns_panel_native import workers


def ranking(d, specs):
    old = {
        x["case"]: x
        for x in read_rows(d / "race/decisions.tsv")
        if x["method"] == CHAMPION
    }
    candidates = defaultdict(list)
    for x in read_rows(d / "race/forecasts.tsv"):
        candidates[x["case"]].append(x)
    for c in CASES:
        fixed = old[c]
        ranked = sorted(candidates[c], key=lambda x: -float(x["linear"]))
        for method, k in (("double", 1), ("triple", 2)):
            if int(specs[c]["trigger"]):
                require(not ranked, "rank used on trigger")
                yield {**fixed, "method": method}
            else:
                require(
                    len(ranked) == 2
                    and all(r["leader"] == fixed["incumbent"] for r in ranked),
                    "rank drift",
                )
                names = ",".join(x["parent"] for x in ranked[:k])
                yield {
                    **fixed,
                    "method": method,
                    "parent": names,
                    "continuation": fixed["incumbent"] + "," + names,
                }


def pay(d, spec, fees, orders, quotes, cpu, check):
    c = spec["case"]
    buyer = Purchases(d, spec, {}, cpu, check, "triple")
    live = d / "panel/live" / c
    opened = read(live / "opening.json")
    for row in read(live / "paid.json"):
        p = read(Path(row["folder"]) / "request.json")
        buyer.cache[p["arm"], p["step"], p["owner"], p["limit"], tuple(p["purse"])] = (
            row
        )
    n = len(buyer.cache)
    records = []
    for mode in ("double", "triple"):
        records.append(
            policy(buyer, opened, orders[c, mode], fees, quotes, "combined", True)
        )
        if mode == "double":
            require(n == len(buyer.cache), "missing forced comparison")
    charged = {x["folder"] for route, _ in records for x in route}
    all_rows = [opened["initial"], *opened["records"], *buyer.cache.values()]
    calls = [x for x in all_rows if x["folder"] in charged]
    require(len(calls) == len(charged), "repeated charge")
    print(c, len(calls), len(buyer.cache) - n, flush=True)
    return calls, [x for route, _ in records for x in route], [y for _, y in records]


def run(d, cpus, check):
    panel = d / "panel"
    t = panel / "triple"
    t.mkdir(exist_ok=True)
    pins = [
        d / "race/lock.json",
        panel / "live/audit.json",
        panel / "live/summary.json",
        panel / "live/lock.json",
    ]
    for path in pins:
        pin(path)
    specs = {r["case"]: r for r in read_rows(panel / "roster.tsv")}
    fees = {r["case"]: r for r in read_rows(panel / "fees.tsv")}
    menu = {
        r["case"]: int(r["process_ns"]) for r in read_rows(panel / "paired/cost.tsv")
    }
    offers = {
        (r["case"], r["method"]): r for r in read_rows(panel / "paired/offers.tsv")
    }
    quotes = defaultdict(dict)
    for x in read_rows(d / "race/entries.tsv") + read_rows(d / "race/expenses.tsv"):
        quotes[x["case"], x["arm"]].update(x)
    decisions = list(ranking(d, specs))
    file = t / "decisions.tsv"
    table(file, decisions, check=check or file.exists())
    seal(t / "lock.json", [*pins, file, Path(__file__)], check)
    orders = {(r["case"], r["method"]): r for r in decisions}
    batches = workers(
        CASES,
        cpus,
        lambda c, cpu: pay(
            d,
            specs[c],
            fees[c],
            orders,
            {a: r for (k, a), r in quotes.items() if k == c},
            cpu,
            check,
        ),
    )
    files = [t / "lock.json"]

    def write(name, data):
        path = t / (name + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
        print(name, len(data), digest(path), flush=True)
        return read_rows(path)

    calls, usages, results = (
        write(label, [x for batch in batches for x in batch[i]])
        for i, label in enumerate(("calls", "usages", "results"))
    )
    lookup = {r["folder"]: r for r in calls}
    requests = {}
    for folder, row in lookup.items():
        requests[folder], _ = itemize(row, specs[row["case"]], offers)
        if row["step"] == "terminal":
            steps(ledger(Path(folder) / "run"), SHORT)
    charges = defaultdict(list)
    for b in usages:
        charges[b["case"], b["method"]].append(b)
    require(
        set(charges) == set(orders) == {(r["case"], r["method"]) for r in results}
        and len(results) == 2 * len(CASES),
        "missing routes",
    )
    owners = []
    for r in results:
        c = r["case"]
        owners.append(
            audit(
                r,
                specs[c],
                orders,
                quotes,
                charges[c, r["method"]],
                lookup,
                requests,
                menu[c],
                True,
            )
        )
    write("owners", owners)
    seal(t / "summary.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="0,1,2,3")
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
