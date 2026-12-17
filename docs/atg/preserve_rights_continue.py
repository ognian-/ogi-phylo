"""Purchase the next matched jobs only after the rights forecast is sealed."""

import argparse
from pathlib import Path

from preserve_rights_open import (
    command,
    digest,
    install,
    invoke,
    lanes,
    ledger,
    ordered,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)

STAGES = {
    2: ("roster.tsv", "search", "native.tsv", 1),
    4: ("native.tsv", "step2", "four.tsv", 1),
    8: ("four.tsv", "tail4", "eight.tsv", 2),
}


def run(archive, cpus, horizon, check):
    root = archive / "rights"
    base, name, output, rounds = STAGES[horizon]
    pre = install(archive)
    exe = pre / "bin/larch3"
    for lock in [
        root / "ready.json",
        root / "opening.json",
        root / "lock.json",
        archive / "signal/lock.json",
    ]:
        verify_pins(lock)
    code = Path(__file__).resolve()
    files = [
        code,
        code.with_name("preserve_rights_open.py"),
        root / "ready.json",
        archive / "signal/lock.json",
        root / base,
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    if horizon == 2 and (root / "pilot/dispatch-2.json").exists():
        files.extend(
            [root / "pilot/dispatch-2.json", root / "pilot/preserve_rights_continue.py"]
        )
    rows = read_rows(root / base)
    owners = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    if horizon == 2:
        rows = [r for r in rows if int(r["eligible"])]
    require(len(rows) == 2 * len({r["case"] for r in rows}), "missing partner")
    seal(root / f"dispatch-{horizon}.json", files, check)

    def pay(r, cpu):
        c = r["case"]
        owner = owners[c]
        folder = root / name / c / r["arm"]
        cmd = command(archive, c, exe, folder)
        restored = Path(r["snapshot"])
        require(
            digest(restored / "COMMIT.txt") == r["commit"]
            and digest(restored / "witness.pb") == r["sha256"]
            and digest(restored / "source.pb") == r["pin"],
            "prefix mismatch",
        )
        cmd[cmd.index("--grammar-snapshot") + 1] = restored
        cmd[cmd.index("--rounds") + 1] = str(rounds)
        data, steps = invoke(pre, folder, cmd, owner, cpu, check)
        require(
            len(steps) == rounds + 1 and steps[-1]["jobs"] == 2 * rounds, "interrupted"
        )
        run = folder / "run"
        restored_input = run / steps[0]["snapshot"] / "witness.pb"
        # A restore may choose a different equal-price optimum. Grade each
        # paired restored input independently of the earlier opening witness.
        same_incumbent = ordered(restored_input) == ordered(restored / "witness.pb")
        start = int(r["admission"] if horizon == 2 else r[f"job{horizon - 2 * rounds}"])
        require(steps[0]["total"] == start, "price drift")
        final = run / steps[-1]["snapshot"]
        result = {
            k: r[k]
            for k in (
                "case",
                "arm",
                "same_bytes",
                "exposed",
                "debt",
                "admission",
                "paths",
            )
        }
        if horizon == 2:
            floor = max(int(owner["floor"] or 0), int(r["lower"] or 0))
            before = int(owner["work"]) + int(r["work"])
        else:
            floor = int(r["retained"] or 0)
            before = int(r["cumulative"])
            for index in range(2, horizon - 2 * rounds + 1, 2):
                result[f"job{index}"] = r[f"job{index}"]
        for i, step in enumerate(steps[1:]):
            result[f"job{horizon - 2 * (rounds - 1 - i)}"] = step["total"]
        jobs = [
            q
            for i in range(rounds)
            for q in ledger(run / f"search-{i:06d}")
            if q["event"] == "enrichment-job"
        ]
        require(len(jobs) == 2 * rounds and jobs[0]["input_TOTAL"] == start, "cursor")
        print(c, r["arm"], start, steps[-1]["total"], flush=True)
        return {
            **result,
            **data,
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

    output_rows = lanes(rows, cpus, pay)
    dest = root / output
    table(dest, output_rows, check=check or dest.exists())
    print("complete", horizon, len(output_rows), digest(dest), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    cli.add_argument("--horizon", type=int, choices=(2, 4, 8), default=2)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        [int(x) for x in args.cpus.split(",")],
        args.horizon,
        args.check,
    )
