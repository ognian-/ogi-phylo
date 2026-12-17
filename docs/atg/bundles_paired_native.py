"""Cross-check native pair construction against independently optimized input pairs."""

import argparse
from pathlib import Path

from bundles_paired import (
    SEED,
    ft,
    native,
    read_rows,
    require,
    rights,
    snapshot,
    table,
)
from bundles_paired_live import command, evaluate, verify_pins
from construct_panel_donors import lanes, seal
from frontier_actions import digest, ledger, read


def launch(archive, install, folder, case, mode):
    args = command(archive, case, install / "bin/larch3", folder)
    bank = archive / "paired/files" / case / "natural"
    args.extend(["--coordinate-donors", mode, "--donor", bank / "1.pb"])
    if mode == "shared":
        args.extend(["--donor", bank / "2.pb"])
    return args


def trace(steps):
    return [
        tuple(
            step[k]
            for k in ("total", "nodes", "edges", "jobs", "producer_work", "chart_work")
        )
        for step in steps
    ]


def audit(archive, folder, row, label, mode, result, steps, events):
    case = row["case"]
    reference = archive / "panel/branches" / case / "shared/step0/run"
    history = [e for e in ledger(reference) if e["event"] == "commit"]
    report = read(reference / "RESULT.json")
    expected = archive / "paired/files" / case / "shared"
    x = ft.data(f"literal-{SEED}/{case}")
    tips = {name: 1 << j for j, name in enumerate(sorted(x["leaves"]))}
    actual = folder / "run"
    agreement = []
    for i in [0, 1]:
        a = actual / f"donor-{i:06d}.pb"
        b = expected / f"{i + 1}.pb"
        require(
            snapshot(a) == snapshot(b),
            ("donor cost or topology", case, mode, i, snapshot(a)[2], snapshot(b)[2]),
        )
        agreement.append(int(rights(native(a), tips) == rights(native(b), tips)))
    gate = rights(native(actual / steps[2]["snapshot"] / "source.pb"), tips)
    previous = rights(native(reference / history[2]["snapshot"] / "source.pb"), tips)
    [coordinate] = [e for e in events if e["event"] == "coordinate"]
    require(
        result["paths"] == 257 and result["admission"] == int(label["admission"]),
        "different price",
    )
    require(
        result["admission"] == history[2]["total"]
        and steps[1]["total"] == history[1]["total"],
        "reference admission",
    )
    require(
        coordinate["work"] > 0 and coordinate["peak_bytes"] > 0,
        "missing resource charge",
    )
    require(
        [coordinate["free0"], coordinate["free1"]]
        == [int(label["first"]), int(label["second"])],
        "coordination prices",
    )
    require(
        coordinate["mode"] == mode
        and coordinate["changes"] == (8 if mode == "complement" else 0)
        and coordinate["shared"] == 11,
        "unexpected matching",
    )
    require(
        coordinate["work"] == read(actual / "RESULT.json")["coordinate_work"],
        "coordinate accounting",
    )
    require(
        coordinate["literal0"] == int(label["assigned_first"])
        and coordinate["literal1"] == int(label["assigned_second"]),
        "literal assignments",
    )
    for n in range(1 if mode == "complement" else 2):
        require(
            digest(actual / f"unpaired-{n:06d}.pb")
            == digest(expected.parent / "natural" / f"{n + 1}.pb"),
            "wrong input",
        )
    return {
        "mode": mode,
        "work_with_pair": result["work"] + coordinate["work"],
        **result,
        "pair_work": coordinate["work"],
        "pair_peak": coordinate["peak_bytes"],
        "free0": coordinate["free0"],
        "free1": coordinate["free1"],
        "literal0": coordinate["literal0"],
        "literal1": coordinate["literal1"],
        "shared": coordinate["shared"],
        "changes": coordinate["changes"],
        "debt": label["debt"],
        "physical": sum(agreement),
        "grammar": int(gate == previous),
        "continuation": int(trace(steps) == trace(history)),
        "job2_reference": history[-1]["total"],
        "proof_match": int(result["lower"] == report["lower_bound"]),
        "score_match": int(steps[-1]["total"] == history[-1]["total"]),
        "same_witness": int(
            steps[-1]["witness_sha256"] == history[-1]["witness_sha256"]
        ),
        "same_terminal": int(
            steps[-1]["source_sha256"] == history[-1]["source_sha256"]
        ),
    }


def run(archive, install, out, cpus, pilot, check):
    root = archive / "paired"
    executable = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    verify_pins(root / "lock.json")
    targets = read_rows(archive / "panel/roster.tsv")
    if pilot:
        targets = targets[:1]
    expected = {
        r["case"]: r for r in read_rows(root / "labels.tsv") if r["method"] == "shared"
    }
    jobs = [(row, mode) for row in targets for mode in ("shared", "complement")]
    out.mkdir(parents=True, exist_ok=True)
    controls = [
        archive / "panel/branches" / r["case"] / "shared/step0" for r in targets
    ]
    files = [
        f / k
        for f in controls
        for k in ("solve.json", "check.stdout", "run/LEDGER.jsonl", "run/RESULT.json")
    ]
    code = Path(__file__).resolve()
    seal(
        out / "dispatch.json",
        [
            code,
            code.with_name("bundles_paired_live.py"),
            root / "lock.json",
            executable,
            replay,
            *files,
        ],
        check,
    )

    def pay(job, cpu):
        row, mode = job
        case = row["case"]
        folder = out / case / mode
        cmd = launch(archive, install, folder, case, mode)
        result, steps, events = evaluate(install, folder, cmd, row, cpu, check)
        record = audit(
            archive, folder, row, expected[case], mode, result, steps, events
        )
        print(
            case,
            mode,
            record["admission"],
            record["job2"],
            record["job2_reference"],
            record["grammar"],
            record["continuation"],
            flush=True,
        )
        return record

    output = lanes(jobs, cpus, pay)
    dest = out / "native.tsv"
    table(dest, output, check=check or dest.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("install", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--cpus", default="14")
    cli.add_argument("--pilot", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(
        args.archive.resolve(),
        args.install.resolve(),
        args.output.resolve(),
        [int(x) for x in args.cpus.split(",")],
        args.pilot,
        args.check,
    )
