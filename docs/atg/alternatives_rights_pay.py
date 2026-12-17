"""Pay the distinct native admissions and suffixes after sealing every proposal."""

import argparse
from pathlib import Path

from alternatives_rights import (
    command,
    digest,
    invoke,
    ordered,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)
from alternatives_rights_price import validate_owner, workers
from preserve_rights_open import ledger

STAGES = {
    2: ("mapping.tsv", "step0", "two.tsv", 1),
    4: ("two.tsv", "step2", "four.tsv", 1),
    8: ("four.tsv", "tail4", "eight.tsv", 2),
}


def run(archive, cpus, horizon, check):
    root = archive / "rights"
    base, name, output, rounds = STAGES[horizon]
    pre = archive / "release/install"
    exe = pre / "bin/larch3"
    code = Path(__file__).resolve()
    locks = [
        root / "purchases.json",
        root / "quotes/dispatch.json",
        root / "ready.json",
        root / "opening.json",
        archive / "signal/lock.json",
    ]
    if horizon > 2:
        locks.append(root / f"dispatch-{horizon // 2}.json")
    for lock in locks:
        verify_pins(lock)
    files = [
        code,
        code.with_name("preserve_rights_open.py"),
        code.with_name("construct_panel_donors.py"),
        *locks,
        root / base,
        archive / "panel/roster.tsv",
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    rows = read_rows(root / base)
    owners = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    broad = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    if horizon == 2:
        rows = [r for r in rows if r["method"] == r["branch"]]
    require(len(rows) == len({(r["case"], r["branch"]) for r in rows}), "duplicate")
    require(len({r["case"] for r in rows}) == len(broad) == 64, "cohort")
    seal(root / f"dispatch-{horizon}.json", files, check)

    def pay(r, cpu):
        c = r["case"]
        owner = owners[c]
        anchor = broad[c]
        previous = anchor if horizon == 2 else r
        validate_owner(previous)
        folder = root / "runs" / c / r["branch"] / name
        restored = Path(previous["snapshot"])
        cmd = command(exe, anchor, restored, folder, rounds)
        donate = horizon == 2 and bool(r["donor"])
        if donate:
            cmd.extend(["--donor", r["donor"]])
        data, steps = invoke(pre, folder, cmd, owner, cpu, check)
        require(
            len(steps) == rounds + 1 + donate and steps[-1]["jobs"] == 2 * rounds,
            "interrupted",
        )
        run = folder / "run"
        if donate:
            require(
                digest(run / "donor-000000.pb") == r["sha256"]
                and steps[1]["accepted"]
                and steps[1]["reason"] == "donor"
                and steps[1]["offered_total"] == int(r["price"])
                and steps[1]["total"] <= int(r["price"]),
                "failed admission",
            )
        restored_input = run / steps[0]["snapshot"] / "witness.pb"
        same_incumbent = ordered(restored_input) == ordered(restored / "witness.pb")
        start = int(r["admission"] if horizon == 2 else r["score"])
        require(steps[0]["total"] == start, "price drift")
        final = run / steps[-1]["snapshot"]
        result = {k: r[k] for k in ("case", "branch", "admission", "price")}
        if horizon == 2:
            floor = max(int(owner["floor"] or 0), int(anchor["lower"] or 0))
            before = int(owner["work"]) + int(anchor["work"])
            result["delivery"] = steps[int(donate)]["total"]
        else:
            floor = int(r["retained"] or 0)
            before = int(r["cumulative"])
            result["delivery"] = r["delivery"]
            for index in range(2, horizon - 2 * rounds + 1, 2):
                result[f"job{index}"] = r[f"job{index}"]
        for i, step in enumerate(steps[-rounds:]):
            result[f"job{horizon - 2 * (rounds - 1 - i)}"] = step["total"]
        jobs = [
            q
            for i in range(rounds)
            for q in ledger(run / f"search-{i:06d}")
            if q["event"] == "enrichment-job"
        ]
        require(
            len(jobs) == 2 * rounds
            and jobs[0]["input_TOTAL"] == steps[int(donate)]["total"],
            "cursor",
        )
        print(c, r["branch"], start, steps[-1]["total"], flush=True)
        return {
            **result,
            **data,
            "score": steps[-1]["total"],
            "retained": max(floor, data["lower"] or 0) or "",
            "start": start,
            "cumulative": before + data["work"],
            "restored_literal": digest(restored_input),
            "stable_owner": int(same_incumbent),
            "first_job": jobs[1]["input_TOTAL"],
            "snapshot": str(final),
            "sha256": digest(final / "witness.pb"),
            "commit": digest(final / "COMMIT.txt"),
            "pin": digest(final / "source.pb"),
        }

    output_rows = workers(rows, cpus, pay)
    dest = root / output
    table(dest, output_rows, check=check or dest.exists())
    print("complete", horizon, len(output_rows), digest(dest), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="13,14")
    cli.add_argument("--horizon", type=int, choices=STAGES)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for stage in [args.horizon] if args.horizon else STAGES:
        run(
            args.archive.resolve(),
            [int(x) for x in args.cpus.split(",")],
            stage,
            args.check,
        )
