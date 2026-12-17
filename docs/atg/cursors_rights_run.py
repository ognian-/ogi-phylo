"""Pay all locked cursor controls with the same native binary and replay each call."""

import argparse
from pathlib import Path

from alternatives_rights import digest, invoke, read
from alternatives_rights_price import validate_owner, workers
from cursors_rights_plan import (
    arguments,
    owner,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)


def sources(archive):
    index = {}
    for group in ("prior", "fresh"):
        base = owner(archive, group)
        initial = {r["case"]: r for r in read_rows(base / "panel/roster.tsv")}
        for anchor in read_rows(base / "rights/roster.tsv"):
            case = anchor["case"]
            validate_owner(anchor)
            base_row = initial[case]
            folder = Path(base_row["snapshot"]).parent.parent
            index[group, case] = ({**base_row, "folder": str(folder)}, anchor)
    return index


def simulate(pre, root, row, rounds, source, cpu, check):
    anchor = source[1]
    require(
        anchor["snapshot"] == row["snapshot"] and anchor["source"] == row["source"],
        "stale opening",
    )
    folder = root / "runs" / row["group"] / row["case"] / row["method"]
    cmd = arguments(pre / "bin/larch3", row, folder, rounds)
    data, steps = invoke(pre, folder, cmd, source[0], cpu, check)
    run = folder / "run"
    result = read(run / "RESULT.json")
    limits = result["settings"]
    require(
        limits["verify_work"] == 59_000_000
        and limits["verify_total_work"] == 60_000_000
        and data["verify"] <= 60_000_000
        and result["fresh_proof_work"] <= 3_000_000,
        "budget",
    )
    require(
        len(steps) == 1 + len(row["admit"]) + rounds
        and steps[0]["total"] == int(row["admission"])
        and steps[-1]["jobs"] == 2 * rounds,
        "interrupted",
    )
    for idx, key in enumerate(row["admit"]):
        donor = steps[idx + 1]
        price = int(row["all4" if key == "a" else "incumbent"])
        require(
            digest(run / f"donor-{idx:06d}.pb") == digest(Path(row[key]))
            and donor["reason"] == "donor"
            and donor["offered_total"] == price
            and donor["total"] <= price,
            "wrong nomination",
        )
    delivery = steps[-rounds - 1]
    scores = {f"job{2 * (i + 1)}": s["total"] for i, s in enumerate(steps[-rounds:])}
    print(
        row["group"],
        row["case"],
        row["method"],
        delivery["total"],
        scores[f"job{2 * rounds}"],
        flush=True,
    )
    return {
        **row,
        "rounds": rounds,
        "delivery": delivery["total"],
        "accepted": sum(s["accepted"] for s in steps[1 : 1 + len(row["admit"])]),
        "opening": str(run / delivery["snapshot"]),
        **scores,
        "ledger": digest(run / "LEDGER.jsonl"),
        "proof_work": result["fresh_proof_work"],
        **data,
    }


def run(archive, cpus, pilot, check, install=None):
    rights = archive / "rights"
    pre = install or archive / "release/install"
    index = sources(archive)
    root = rights / "pilot" if pilot else rights
    root.mkdir(exist_ok=True)
    locks = [
        rights / "cursor-lock.json",
        rights / "candidates.json",
        rights / "produce.json",
    ]
    for file in locks:
        verify_pins(file)
    script = Path(__file__).resolve()
    files = [
        *locks,
        script,
        script.with_name("preserve_rights_open.py"),
        script.with_name("construct_panel_donors.py"),
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    rows = read_rows(rights / "schedule.tsv")
    if pilot:
        rows = [
            r
            for r in rows
            if r["group"] == "prior"
            and r["case"] == "test-020"
            and r["method"] in ("alternate", "merged", "pinned_b")
        ]
    else:
        rows.sort(key=lambda r: r["group"])  # Fresh first, stable within panel.
    seal(root / "dispatch.json", files, check)

    def pay(row, cpu):
        return simulate(pre, root, row, 4, index[row["group"], row["case"]], cpu, check)

    results = workers(rows, cpus, pay)
    output = root / "native.tsv"
    table(output, results, check=check or output.exists())
    seal(root / "finished.json", [root / "dispatch.json", output], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--install", type=Path)
    cli.add_argument("--cpus", default="5,6")
    cli.add_argument("--pilot", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        [int(x) for x in args.cpus.split(",")],
        args.pilot,
        args.check,
        args.install.resolve() if args.install else None,
    )
