"""Acquire only paid starts, with locked pre-entry quotes and a protected terminal purse."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_native import MINIMUM, allowances
from frontier_actions import digest, require, table
from futures_panel_native import Cashier
from futures_panel_plan import ARMS, CAP, cases
from geo_actions import affinity
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows
from turns_panel_native import initial, workers


def run(d, cpus, check):
    root = d / "panel"
    locks = [
        d / "race/opening.json",
        root / "fees.json",
        root / "paired/lock.json",
        root / "registration.json",
    ]
    for path in locks:
        pin(path)
    files = [
        *locks,
        d / "race/entries.tsv",
        Path(__file__),
        Path(__file__).with_name("turns_panel_native.py"),
        Path(__file__).with_name("futures_panel_native.py"),
        Path(__file__).with_name("cursors_panel_native.py"),
    ]
    seal(root / "opening-start.json", files, check)
    specs = read_rows(root / "roster.tsv")
    offers = {
        (r["case"], r["method"]): r for r in read_rows(root / "paired/offers.tsv")
    }
    fees = {r["case"]: int(r["fee"]) for r in read_rows(root / "fees.tsv")}
    quote = {
        (r["case"], r["arm"]): int(r["opening"])
        for r in read_rows(d / "race/entries.tsv")
    }
    require([s["case"] for s in specs] == list(cases(d)), "coverage")

    def start(spec, cpu):
        c = spec["case"]
        buyer = Cashier(d, spec, offers, cpu, check, "starts")
        first = initial(spec, buyer.basis)
        defer = bool(first["unresolved"])
        reserve = 5_000_000 if defer else 0
        room = CAP - fees[c] - first["work"] - reserve
        records = []
        stopped = ""
        for a in ARMS:
            need = 12_000_000 if defer else quote[c, a]
            suppress = defer or need > room
            if room < MINIMUM or (suppress and not defer and not first["lower"]):
                stopped = f"guard/{a}/step0"
                break
            row = buyer.buy(
                a, "step0", first, room, allowances(room, "step0", suppress)
            )
            records.append(row)
            room -= row["work"]
            if not row["complete"]:
                stopped = f"partial/{a}/step0"
                break
        require(room >= 0, "prepaid")
        body = {
            "initial": first,
            "records": records,
            "stop": stopped,
            "reserve": reserve,
            "fee": fees[c],
            "remaining": room,
        }
        p = root / "live" / c / "opening.json"
        p.parent.mkdir(parents=True, exist_ok=True)
        save(p, body, check)
        return body

    data = workers(specs, cpus, start)
    paths = []
    for tag, rows in [
        ("bootstrap", [b["initial"] for b in data]),
        ("prefix", [r for b in data for r in b["records"]]),
    ]:
        path = root / (tag + ".tsv")
        if not check and not path.exists():
            tmp = path.with_suffix(".tmp")
            table(tmp, rows)
            tmp.replace(path)
        table(path, rows, check=True)
        paths.append(path)
        print(tag, len(rows), digest(path))
    seal(
        root / "prefix.json",
        [
            root / "opening-start.json",
            *paths,
            *(root / "live" / c / "opening.json" for c in cases(d)),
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
