"""Keep a cheap verified owner while measuring successive and crossed proof allowances."""

import argparse
from itertools import product
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_owners import verify_call
from frontier_actions import digest, require, table
from geo_actions import affinity
from preserve_panel_owners import credential
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows
from turns_panel_native import Cashier, workers
from turns_panel_plan import CAP, LADDER

EXTRA = tuple(
    p
    for p in product(*(sorted(set(k)) for k in zip(*LADDER, strict=True)))
    if p not in LADDER
)


def spend(d, root, spec, winner, first, r, cpu, check):
    c = spec["case"]
    buyer = Cashier(d, spec, {}, cpu, check, "levels")
    amount = int(r["used"]) - int(first["work"])
    folder = root / c
    folder.mkdir(exist_ok=True)
    save(
        folder / "plan.json",
        {
            "case": c,
            "winner": winner["literal"],
            "starts": amount,
            "primary": [list(x) for x in LADDER],
            "extra": [list(x) for x in EXTRA],
        },
        check,
    )
    kept = 0
    proof = ""
    out = []
    best = {**winner, "score": int(winner["score"])}
    for stage, (p, v) in enumerate(LADDER + EXTRA, 1):
        room = CAP - amount
        if room < max(2 * (p + v), 5_000_000):
            require(stage > len(LADDER), "insufficient primary allowance")
            break
        if stage == 1:
            row = dict(first)
            for k in (
                "lower",
                "score",
                "cap",
                "purse",
                "first",
                "work",
                "verified",
                "limit",
            ):
                row[k] = int(row[k])
            require(
                row["limit"] == 5_000_000 and row["lower"] == int(r["lower"]),
                "lost initial proof",
            )
        else:
            row = buyer.buy(best["arm"], "terminal", best, room, (p, v, v))
        require(
            row["source"] == best["witness"]
            and row["score"] == best["score"]
            and row["cap"] == p
            and row["purse"] == row["first"] == v,
            "changed quote",
        )
        request = verify_call(row, spec, {})
        require(
            request["owner"] == best["commit"] and request["purse"] == [p, v, v],
            "unpaid source",
        )
        if row["lower"] > kept:
            kept, proof = row["lower"], row["proof"]
        if proof:
            value, _ = credential(Path(proof), spec["alignment"], spec["reference"])
            require(value == kept, "lost evidence")
        amount += row["work"]
        require(
            amount <= CAP and kept <= best["score"], "overspent or inconsistent proof"
        )
        out.append(
            {
                "stage": stage,
                "primary": int(stage <= len(LADDER)),
                "spent": amount,
                "retained": kept,
                "owner": proof,
                **row,
            }
        )
    return out


def run(d, cpus, check):
    live = d / "panel/live"
    root = d / "panel/ladder"
    root.mkdir(exist_ok=True)
    lock = live / "summary.json"
    pin(lock)
    seal(
        root / "lock.json",
        [
            lock,
            Path(__file__),
            Path(__file__).with_name("turns_panel_native.py"),
            Path(__file__).with_name("cursors_panel_owners.py"),
        ],
        check,
    )
    specs = {r["case"]: r for r in read_rows(d / "panel/roster.tsv")}
    cases = {c for c, r in specs.items() if int(r["trigger"])}
    outcomes = read_rows(live / "results.tsv")
    rows = [r for r in outcomes if r["method"] == "linear" and int(r["defer"])]
    require(cases == {r["case"] for r in rows}, "wrong population")
    for r in rows:
        require(
            all(
                (x["witness"], x["proof"], x["used"])
                == (r["witness"], r["proof"], r["used"])
                for x in outcomes
                if x["case"] == r["case"]
            ),
            "trigger inconsistent across rankers",
        )
    calls = read_rows(live / "calls.tsv")
    by = {r["witness"]: r for r in calls}
    first = {
        r["case"]: r for r in calls if r["step"] == "terminal" and r["case"] in cases
    }
    batches = workers(
        rows,
        cpus,
        lambda r, cpu: spend(
            d, root, specs[r["case"]], by[r["witness"]], first[r["case"]], r, cpu, check
        ),
    )
    data = [r for batch in batches for r in batch]
    totals = []
    for i, (p, v) in enumerate(LADDER + EXTRA, 1):
        level = [r for r in data if r["stage"] == i]
        totals.append(
            {
                "stage": i,
                "cap": p,
                "purse": v,
                "n": len(level),
                "peak": max((int(r["spent"]) for r in level), default=0),
                **{
                    k: sum(int(r[k]) for r in level)
                    for k in (
                        "verified",
                        "work",
                        "proof_work",
                        "verify_work",
                        "lower",
                        "retained",
                        "spent",
                    )
                },
            }
        )
    files = []
    for name, batch in (("results", data), ("totals", totals)):
        path = root / (name + ".tsv")
        if not check and not path.exists():
            temp = path.with_suffix(".tmp")
            table(temp, batch)
            temp.replace(path)
        table(path, batch, check=True)
        files.append(path)
    seal(
        root / "summary.json",
        [root / "lock.json", *files, *(root / c / "plan.json" for c in sorted(cases))],
        check,
    )
    print("ladder", len(data), digest(root / "results.tsv"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="0,1")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
