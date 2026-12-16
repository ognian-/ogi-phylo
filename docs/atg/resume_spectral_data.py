"""Price reachable children before restart. Historical targets are paired with passive."""

import argparse
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
from frontier_actions import digest, read, require
from phase_tie_repair import snapshot
from resume_spectral_geometry import Screen
from survive_predict import read_rows

SEED = 7719316
BASE = "atg-shift.vh99z6DD"
ACTIVE = {"active-band": "band", "active": "propagate", "active-wide": "wide"}
MENU = ("neutral", "active-band", "active", "shift", "larger")
ALL = (*MENU, "active-wide")


def assemble(q, entries, seed, pins):
    def source(p):
        pins[str(p)] = digest(p)
        return read_rows(p)

    prefixes = {r["case"]: r for r in source(q / "panel/snapshots.tsv")}
    parents = source(q / "policy/roster.tsv")
    rows = []
    for spec in parents:
        case = spec["case"]
        witness = Path(spec["snapshot"]) / "witness.pb"
        pins[str(witness)] = digest(witness)
        t, basis, price = snapshot(witness)
        require(int(spec["admission"]) == price, "wrong baseline")
        x = ft.data(f"literal-{seed}/{case}")
        screen = Screen(x, t)
        family = entries[case]
        passive = family["neutral"]
        acquisition = [
            price,
            int(prefixes[case]["work"]) / 1e6,
            int(spec["work"]) / 1e6,
        ]
        for m, r in family.items():
            donor = Path(r["donor"])
            pins[str(donor)] = digest(donor)
            child, other, score = snapshot(donor)
            require(
                score == int(r["price"])
                and digest(donor) == r["sha"]
                and other == basis,
                "unmatched child",
            )
            used = t if m == "neutral" or score == price else child
            values = screen.difference(used)
            features = {
                "case": case,
                "method": m,
                "shape": ep.sha(ep.encode(used)),
                "context": acquisition,
                "gain": price - score,
                "diff": values,
                "proposal": (int(r["cost"]) - int(passive["cost"])) / 1e6,
            }
            if seed != SEED:
                a = passive["label"]
                b = r["label"]
                features["response"] = [
                    int(a["job8"]) - int(b["job8"]),
                    (int(b["work"]) - int(a["work"])) / 1e6,
                    int(b["lower"]) - int(a["lower"])
                    if b["lower"] and a["lower"]
                    else None,
                ]
            rows.append(features)
    require(len(parents) == 64, "coverage")
    return rows


def training(base, pins):
    path = base / "survival/rows.tsv"
    pins[str(path)] = digest(path)
    entries = {}
    for r in read_rows(path):
        c, m = r["case"], r["mode"]
        previous = base / "survival" / c / m
        donor = previous / "run/construct-000000.pb"
        receipt = previous / "check.stdout"
        pins[str(receipt)] = digest(receipt)
        require(
            read(receipt)["best_checked"]["TOTAL"] == int(r["job8"])
            and digest(receipt) == r["replay"]
            and r["quoted"] == r["arrival"],
            "historical labels",
        )
        entries.setdefault(c, {})[m] = {
            "donor": str(donor),
            "price": int(r["quoted"]),
            "cost": int(r["proposal_work"]),
            "sha": digest(donor),
            "label": r,
        }
    return assemble(base, entries, 7719314, pins)


def admission(q, pins):
    path = q / "spectral/donors.tsv"
    pins[str(path)] = digest(path)
    entries = {}
    for r in read_rows(path):
        entries.setdefault(r["case"], {})[r["method"]] = {**r, "cost": int(r["work"])}
    return assemble(q, entries, SEED, pins)


def capture(q, check, fresh):
    pins = {}
    if fresh:
        rows = admission(q, pins)
    else:
        rows = training(q.parent / BASE, pins)
    require(len(rows) == 64 * (len(ALL) if fresh else 4), "cohort")
    name = "fresh.json" if fresh else "history.json"
    files = {name: ep.encode({"inputs": pins, "rows": rows})}
    ep.publish(q / "spectral", files, check)
    print(name, len(rows), ep.sha(files[name]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--fresh", action="store_true")
    args = cli.parse_args()
    capture(args.archive.resolve(), args.check, args.fresh)
