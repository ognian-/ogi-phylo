"""Fresh broad-only physical opening acquisition for the prospective NNI panel."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from unittest.mock import patch

import preserve_rights as old
from alternatives_panel_prefix import SEED, install
from preserve_rights_open import (
    digest,
    ft,
    grammar,
    identify,
    invoke,
    lanes,
    native,
    ordered,
    read,
    read_rows,
    require,
    seal,
    table,
    verify_pins,
)

SEED_JOBS = 788039


def propose(job):
    # Apply the seed in each child process as well as the coordinator.
    with patch.object(old, "SEED", SEED):
        return old.worker(job)


def generate(archive, check):
    root = archive / "rights"
    verify_pins(archive / "paired/lock.json")
    rows = read_rows(archive / "panel/roster.tsv")
    require(len(rows) == 64 and all(r["seed"] == str(SEED) for r in rows), "cohort")
    labels = {
        r["case"]: r
        for r in read_rows(archive / "paired/labels.tsv")
        if r["method"] == "shared"
    }
    with ProcessPoolExecutor(2) as pool:
        results = list(
            pool.map(
                propose, [(archive, row, labels[row["case"]], check) for row in rows]
            )
        )
    menu = root / "menu.tsv"
    table(
        menu,
        [item for records, _ in results for item in records],
        check=check or menu.exists(),
    )
    timings = root / "timings.tsv"
    if not check and not timings.exists():
        table(timings, [v for _, v in results])
    script = Path(__file__).resolve()
    seal(
        root / "lock.json",
        [
            script,
            script.with_name("preserve_rights.py"),
            script.with_name("foundry_policy_subsets.py"),
            script.with_name("bundles_paired_cuts.py"),
            archive / "paired/lock.json",
            root / "plan.json",
            menu,
            timings,
            *sorted(root.glob("files/*/*/*.pb")),
        ],
        check,
    )


def command(exe, row, snapshot, folder, rounds):
    args = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        row["source"],
        "--grammar-snapshot",
        snapshot,
        "--out",
        folder / "run",
        "--unguided",
        "--rounds",
        rounds,
        "--slice-jobs",
        2,
        "--seed",
        SEED_JOBS,
        "--proof-candidates",
        0,
        "--seconds",
        300,
        "--search-seconds",
        60,
        "--proof-work",
        3000000,
        "--proof-total-work",
        3000000,
        "--verify-work",
        120000000,
        "--proof-preflight",
    ]
    if rounds:
        args.extend(["--paths-after", 0, "--path-work", 5000000])
    return args


def run(archive, cpus, check):
    root = archive / "rights"
    verify_pins(root / "lock.json")
    pre = install(archive)
    exe = pre / "bin/larch3"
    owners = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    menu = [r for r in read_rows(root / "menu.tsv") if r["arm"] == "broad"]
    require(len(menu) == 64, "broad roster")
    files = [
        Path(__file__).resolve(),
        root / "lock.json",
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
        Path(__file__).with_name("preserve_rights_open.py"),
    ]
    seal(root / "opening.json", files, check)

    def pay(r, cpu):
        c = r["case"]
        folder = root / "open" / c / r["arm"]
        cmd = command(exe, r, owners[c]["snapshot"], folder, 0)
        cmd.extend(["--donor", r["first"], "--donor", r["second"]])
        data, steps = invoke(pre, folder, cmd, owners[c], cpu, check)
        require(
            len(steps) == 3
            and steps[0]["total"] == int(r["before"])
            and steps[2]["total"] == int(r["admission"]),
            "different opening",
        )
        require(
            steps[1]["accepted"] and steps[2]["accepted"] and not steps[2]["jobs"],
            "rejected",
        )
        path = folder / "run" / steps[2]["snapshot"]
        for i in [0, 1]:
            require(
                digest(folder / f"run/donor-{i:06d}.pb") == r[f"sha{i + 1}"],
                "different donor",
            )
        count = grammar(native(path / "source.pb")).paths
        require(
            count == int(r["paths"])
            and read(path / "RESULT.json")["terminal_chart_exact"],
            "incidence",
        )
        witness = path / "witness.pb"
        tree, value = ordered(witness)
        _, a, k = identify(ft.data(f"literal-{SEED}/{c}"), tree)
        require(
            a == int(r["anchor"]) and value == int(r["admission"]), "different optimum"
        )
        print(c, r["arm"], k, r["target"], count, flush=True)
        return {
            **r,
            "snapshot": str(path),
            "witness": str(witness),
            "winner": k,
            "sha256": digest(witness),
            "commit": digest(path / "COMMIT.txt"),
            "pin": digest(path / "source.pb"),
            **data,
        }

    rows = lanes(menu, cpus, pay)
    path = root / "roster.tsv"
    table(path, rows, check=check or path.exists())
    seal(root / "ready.json", [root / "opening.json", path], check)
    print("ready", len(rows), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="13,14")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    generate(args.archive.resolve(), args.check)
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
