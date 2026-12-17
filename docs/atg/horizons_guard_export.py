"""Does offering the best rooted SPR help at incumbent and challenger endpoints?"""

from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

import horizons_panel_start as cohort
from alternatives_rights import verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from futures_tail_paths import snapshot
from horizons_guard_open import SEED, install
from horizons_race_birth import spr
from horizons_race_fast import price_function
from phase_tie_repair import rooted
from repl import load_fixture
from stitches_rights import MINIMUM, collection, fee, owner, purchase, save

METHODS = ("half", "review", "tbr24")


def published(folder, row, check):
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    file = folder / "proposal.pb"
    tic = process_time_ns()
    tree, _, literal = snapshot(Path(row["checkpoint"]) / "witness.pb")
    g, c = owner(row)
    with patch.object(cohort, "SEED", SEED):
        x = cohort.inputs(c, g == "multi")
    best, pos = min((value, i) for i, value in enumerate(price_function(x)(tree)))
    require(best <= literal == int(row["price"]), "witness price")
    if best < literal:
        proposal = next(t for j, t in enumerate(spr(tree)) if j == pos)
        if not check and not file.exists():
            load_fixture(
                file,
                x["reference"].encode(),
                {k: v.encode() for k, v in x["leaves"].items()},
                [proposal],
            )
        charge = fee(process_time_ns() - tic)
        actual, _, value = snapshot(file)
        require(value == best and actual == rooted(proposal), "donor price")
        pin = digest(file)
    else:
        charge = fee(process_time_ns() - tic)
        require(not file.exists(), "spurious donor")
        pin = ""
    return {"target": best, "proposal": pin}, charge


def run(study, cpus, check):
    root = study / "guard"
    verify_pins(root / "bills.json")
    verify_pins(root / "offer_plan.json")
    routes = {mode: collection(root, mode) for mode in METHODS}
    prior = collection(root, "proposals")
    fees = collection(root, "offer_fees")
    pre = install(root)
    folder = root / "export"
    plans, times = [], []
    for mode in (*METHODS, "positions"):
        for (g, c), row in sorted(
            routes["half" if mode == "positions" else mode].items()
        ):
            key = {"mode": mode, "group": g, "case": c}
            if mode == "positions":
                prediction = prior.get((g, c), {})
                charge = int(fees.get((g, c), {}).get("charge", 0))
                quote = {
                    "proposal": prediction.get("proposal", ""),
                    "target": int(prediction.get("best", row["price"])),
                }
            else:
                quote, charge = published(folder / mode / g / c, row, check)
            plans.append({**key, **quote})
            times.append({**key, "charge": charge})
    if not check and not (root / "export_fees.tsv").exists():
        save(root / "export_fees.tsv", times, False)
    from alternatives_rights import read_rows

    plan = []
    for p, r in zip(plans, read_rows(root / "export_fees.tsv"), strict=True):
        require((p["mode"], owner(p)) == (r["mode"], owner(r)), "timing")
        plan.append({**p, "over": max(0, int(r["charge"]) - 4_000_000)})
    save(root / "export_plan.tsv", plan, check)
    lock = root / "export.json"
    seal(
        lock,
        [
            Path(__file__).resolve(),
            root / "bills.json",
            root / "offer_plan.json",
            root / "export_plan.tsv",
            root / "export_fees.tsv",
        ],
        check or lock.exists(),
    )

    def buy(r, cpu):
        mode = r["mode"]
        g, c = k = owner(r)
        row = routes["half" if mode == "positions" else mode][k]
        paid = int(row["total"]) + r["over"]
        work, price, floor = 0, int(row["price"]), int(row["floor"])
        score = price
        receipt = ""
        if r["proposal"]:
            base = folder / mode / g / c
            source = Path(row["folder"]) / "run/source.pb"
            start = Path(row["checkpoint"])
            donor = (
                root / "offer" / g / c if mode == "positions" else base
            ) / "proposal.pb"
            room = 56_000_000 - paid
            require(
                room >= 2_256_000 and digest(donor) == r["proposal"],
                "donor and reserve",
            )
            cmd = cohort.command(
                pre, base, source, start, 0, max(MINIMUM, room), [donor]
            )
            cmd[cmd.index("--online-work") + 1] = room
            cmd[cmd.index("--proof-work") :] = ["--final-proofs", "128000/1000000"]
            data, _ = purchase(pre, base, cmd, cpu, check, row)
            work, score, receipt = data["work"], data["price"], data["receipt"]
            floor = max(floor, int(data["lower"] or 0))
            require(
                data["jobs"] == 0
                and digest(base / "run/import/COMMIT.txt")
                == digest(start / "COMMIT.txt")
                and digest(base / "run/donor-000000.pb") == r["proposal"],
                "wrong offer",
            )
        require(
            floor <= score <= r["target"] <= price and paid + work <= 56_000_000,
            "score or cap",
        )
        return {
            **r,
            "price": score,
            "gain": price - score,
            "recombination": r["target"] - score,
            "floor": floor,
            "total": paid + work,
            "work": work,
            "receipt": receipt,
        }

    results = lanes(plan, cpus, buy)
    save(root / "exports.tsv", results, check)
    for group in ("base", "multi"):
        for mode in (*METHODS, "positions"):
            rows = [r for r in results if r["group"] == group and r["mode"] == mode]
            print(
                group,
                mode,
                len(rows),
                sum(bool(r["proposal"]) for r in rows),
                {
                    f: sum(r[f] for r in rows)
                    for f in (
                        "price",
                        "gain",
                        "recombination",
                        "floor",
                        "total",
                        "work",
                        "over",
                    )
                },
            )


if __name__ == "__main__":
    a = cohort.parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
