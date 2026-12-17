"""Explore exact SPR donors in the paid chart after a half-point stop."""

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
from horizons_value_fit import history
from repl import load_fixture
from stitches_rights import MINIMUM, collection, fee, owner, purchase, save


def construct(root, g, c, order, check):
    pre = root / "offer" / g / c
    if not check:
        pre.mkdir(parents=True, exist_ok=True)
    file = pre / "proposal.pb"
    tic = process_time_ns()
    mark = history(root / "live/half" / g / c, order)[-1]
    with patch.object(cohort, "SEED", SEED):
        x = cohort.inputs(c, g == "multi")
    inputs = [snapshot(p)[0] for p in mark.paths]
    message = price_function(x)
    best, arm, pos = min(
        (cost, arm, j)
        for arm, t in enumerate(inputs)
        for j, cost in enumerate(message(t))
    )
    if best < mark.total:
        tree = next(t for j, t in enumerate(spr(inputs[arm])) if j == pos)
        leaves = {k: v.encode() for k, v in x["leaves"].items()}
        if not check and not file.exists():
            load_fixture(file, x["reference"].encode(), leaves, [tree])
        work = fee(process_time_ns() - tic)
        from phase_tie_repair import rooted

        literal, _, score = snapshot(file)
        require(literal == rooted(tree) and score == best, "unrealized proposal")
        pin = digest(file)
    else:
        work = fee(process_time_ns() - tic)
        require(not file.exists(), "spurious proposal")
        pin = ""
    return {
        "group": g,
        "case": c,
        "chart": mark.total,
        "best": best,
        "arm": arm,
        "position": pos,
        "proposal": pin,
    }, work


def run(study, cpus, check):
    root = study / "guard"
    verify_pins(root / "bills.json")
    half, review, spr_rows = (
        collection(root, k) for k in ("half", "review", "spr_forecast")
    )
    proposals, timing = [], []
    for (g, c), row in sorted(half.items()):
        if row["stopped"] == "1":
            prediction, charge = construct(root, g, c, row["order"], check)
            require(prediction["best"] == int(spr_rows[g, c]["best"]), "price drift")
            proposals.append(prediction)
            timing.append({"group": g, "case": c, "charge": charge})
    if not check and not (root / "offer_fees.tsv").exists():
        save(root / "offer_fees.tsv", timing, False)
    fees = collection(root, "offer_fees")
    save(root / "proposals.tsv", proposals, check)
    require(
        len(proposals) == len(fees) == 21
        and max(int(r["charge"]) for r in fees.values()) <= 4_000_000,
        "planning allowance",
    )
    plan = root / "offer_plan.json"
    seal(
        plan,
        [
            Path(__file__).resolve(),
            root / "bills.json",
            root / "proposals.tsv",
            root / "offer_fees.tsv",
        ],
        check or plan.exists(),
    )
    pre = install(root)

    def pay(row, cpu):
        g, c = k = owner(row)
        before = half[k]
        source = Path(before["folder"]) / "run/source.pb"
        start = Path(before["checkpoint"])
        mode = row["mode"]
        folder = root / "offer" / g / c / mode
        donors = [folder.parent / "proposal.pb"] if mode == "insert" else []
        room = 56_000_000 - int(before["total"])
        require(room >= 8_000_000, "proof reserve")
        args = cohort.command(pre, folder, source, start, 0, max(MINIMUM, room), donors)
        args[args.index("--online-work") + 1] = room
        args[args.index("--proof-work") :] = ["--final-proofs", "3000000/1000000"]
        data, _ = purchase(pre, folder, args, cpu, check, before)
        target = row["best"] if donors else row["chart"]
        require(
            data["jobs"] == 0
            and data["price"] <= target
            and data["work"] <= room
            and digest(folder / "run/import/COMMIT.txt") == digest(start / "COMMIT.txt")
            and (
                not donors or digest(folder / "run/donor-000000.pb") == row["proposal"]
            ),
            "wrong offer or work",
        )
        floor = max(int(before["floor"]), int(data["lower"] or 0))
        require(floor <= data["price"], "inconsistent proof")
        return {
            **row,
            "target": target,
            "retained": floor,
            "total": int(before["total"]) + data["work"],
            "gain": int(before["price"]) - data["price"],
            "additional": target - data["price"],
            "vs_review": int(review[k]["price"]) - data["price"],
            "proof_gain": floor - int(before["floor"]),
            **data,
        }

    tasks = [
        {**p, "mode": name}
        for p in proposals
        if p["proposal"]
        for name in ("restore", "insert")
    ]
    results = lanes(tasks, cpus, pay)
    save(root / "offers.tsv", results, check)
    for group in ("base", "multi"):
        for mode in ("restore", "insert"):
            rows = [r for r in results if r["group"] == group and r["mode"] == mode]
            print(
                group,
                mode,
                len(rows),
                {
                    f: sum(r[f] for r in rows)
                    for f in (
                        "gain",
                        "additional",
                        "vs_review",
                        "proof_gain",
                        "work",
                        "proofs",
                    )
                },
            )


if __name__ == "__main__":
    a = cohort.parser().parse_args()
    run(a.archive.resolve(), list(map(int, a.cpus.split(","))), a.check)
