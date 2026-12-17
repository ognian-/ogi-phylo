"""Pay the eight selected NNI contrasts from identical broad snapshots."""

import argparse
from pathlib import Path

from preserve_rights_open import (
    command,
    digest,
    install,
    invoke,
    lanes,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)


def run(archive, cpus, check):
    root = archive / "rights"
    base = root / "nni"
    verify_pins(base / "lock.json")
    pre = install(archive)
    exe = pre / "bin/larch3"
    owners = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    broad = {
        r["case"]: r for r in read_rows(root / "roster.tsv") if r["arm"] == "broad"
    }
    prices = {(r["case"], r["arm"]): r for r in read_rows(base / "summary.tsv")}
    arms = ("incumbent", "broad")
    cases = [
        c
        for c in broad
        if int(prices[c, "broad"]["best"]) < int(prices[c, "incumbent"]["best"])
    ]
    require(len(cases) == 8, "unexpected contrast")
    files = [
        Path(__file__).resolve(),
        base / "lock.json",
        root / "ready.json",
        root / "eight.tsv",
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
    ]
    seal(base / "dispatch.json", files, check)

    def pay(job, cpu):
        c, arm = job
        row = broad[c]
        proposal = prices[job]
        folder = base / "paid" / c / arm
        cmd = command(archive, c, exe, folder)
        restored = Path(row["snapshot"])
        require(
            digest(restored / "COMMIT.txt") == row["commit"]
            and digest(restored / "witness.pb") == row["sha256"],
            "different owner",
        )
        cmd[cmd.index("--grammar-snapshot") + 1] = restored
        donor = base / c / (arm + ".pb")
        cmd.extend(["--donor", donor])
        data, steps = invoke(pre, folder, cmd, owners[c], cpu, check)
        require(
            len(steps) == 3
            and steps[-1]["jobs"] == 2
            and steps[0]["total"] == int(row["admission"]),
            "missing jobs",
        )
        require(
            steps[1]["accepted"]
            and steps[1]["offered_total"] == int(proposal["best"])
            and steps[1]["total"] <= int(proposal["best"]),
            "admission",
        )
        require(
            digest(folder / "run/donor-000000.pb") == proposal["sha256"], "proposal"
        )
        print(
            c, arm, proposal["best"], steps[1]["total"], steps[-1]["total"], flush=True
        )
        return {
            **proposal,
            **data,
            "received": steps[1]["total"],
            "job2": steps[-1]["total"],
            "start": steps[0]["witness_sha256"],
        }

    output = lanes([(c, a) for c in cases for a in arms], cpus, pay)
    dest = base / "native.tsv"
    table(dest, output, check=check or dest.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
