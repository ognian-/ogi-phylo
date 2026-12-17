"""Pay the sparse minimum-debt label intervention on the same initial two-job clock."""

import argparse
import sys
from pathlib import Path

from bundles_paired import digest, native, read_rows, require, table
from bundles_panel_prefix import install
from construct_panel_donors import call, lanes, seal
from frontier_actions import ledger, read
from reach_policy_language import grammar

METER = (
    "chart_work",
    "trace_work",
    "producer_work",
    "membership_work",
    "publication_work",
)


def verify_pins(path):
    require(
        all(digest(Path(p)) == h for p, h in read(path).items()), ("stale pin", path)
    )


def command(archive, case, exe, folder):
    reference = archive / "panel/branches" / case / "shared/step0"
    args = read(reference / "solve.json")["argv"]
    before = args[args.index("joint") :]
    require(
        before[-4::2] == ["--donor", "--donor"]
        and before[before.index("--path-work") + 1] == "5000000"
        and before[before.index("--rounds") + 1] == "1",
        "unexpected baseline",
    )
    prefix = [exe, *before[:-4]]
    prefix[prefix.index("--out") + 1] = folder / "run"
    return prefix


def evaluate(install, folder, cmd, owner, cpu, check):
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    run = folder / "run"
    paid = call(folder, cmd, cpu, "solve", (0, 3), check)
    validation = call(
        folder,
        [sys.executable, "-B", replay, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    result = read(run / "RESULT.json")
    audit = read(folder / "check.stdout")
    events = ledger(run)
    steps = [e for e in events if e["event"] == "commit"]
    require(
        result["observations_sha256"] == owner["alignment"]
        and result["reference_sha256"] == owner["reference"],
        "wrong alignment",
    )
    require(
        result["best_checked"]["TOTAL"]
        == steps[-1]["total"]
        == audit["best_checked"]["TOTAL"],
        "witness",
    )
    require(
        max((v["lower_bound"] for v in audit["evidence"]), default=None)
        == result["lower_bound"],
        "proof",
    )
    require(
        len(steps) == 4
        and steps[-1]["jobs"] == 2
        and steps[0]["total"] == int(owner["admission"]),
        "missing jobs",
    )
    require(steps[1]["accepted"] and steps[2]["accepted"], "rejected")
    grammar2 = run / steps[2]["snapshot"]
    require(read(grammar2 / "RESULT.json")["terminal_chart_exact"], "inexact opening")
    total = sum(steps[-1][f] for f in METER) + sum(
        result[f]
        for f in ("profile_work", "fresh_proof_work", "fresh_verify_work", "price_work")
    )
    return (
        {
            "case": owner["case"],
            "before": steps[0]["total"],
            "first": steps[1]["total"],
            "admission": steps[2]["total"],
            "paths": grammar(native(grammar2 / "source.pb")).paths,
            "job2": steps[-1]["total"],
            "lower": result["lower_bound"],
            "retained": max(result["lower_bound"] or 0, int(owner["floor"] or 0)) or "",
            "proofs": len(audit["evidence"]),
            "work": total,
            "producer": steps[-1]["producer_work"],
            "verify": result["fresh_verify_work"],
            "paid_cpu": paid["cpu_s"],
            "replay_cpu": validation["cpu_s"],
            "peak_kib": max(paid["rss_kib"], validation["rss_kib"]),
            "receipt": digest(folder / "check.stdout"),
        },
        steps,
        events,
    )


def run(archive, cpus, check):
    root = archive / "paired/cuts"
    prefix = archive / "panel"
    previous = install(archive)
    exe = previous / "bin/larch3"
    replay = previous / "share/larch3/larch3_joint_replay.py"
    verify_pins(root / "lock.json")
    verify_pins(root.parent / "lock.json")
    rows = read_rows(prefix / "roster.tsv")
    expected = {r["case"]: r for r in read_rows(root / "antichains.tsv")}
    commands = [
        prefix / "branches" / r["case"] / "shared/step0/solve.json" for r in rows
    ]
    seal(
        root / "dispatch.json",
        [
            Path(__file__).resolve(),
            root / "lock.json",
            exe,
            replay,
            prefix / "prefix.tsv",
            *commands,
        ],
        check,
    )

    def pay(row, cpu):
        c = row["case"]
        folder = root / "continuation" / c
        donors = [root / c / f"{i}.pb" for i in [1, 2]]
        cmd = command(archive, c, exe, folder) + [
            "--donor",
            donors[0],
            "--donor",
            donors[1],
        ]
        response, _, _ = evaluate(previous, folder, cmd, row, cpu, check)
        require(
            response["paths"] == 1 + int(expected[c]["actual"])
            and response["admission"] == int(expected[c]["admission"]),
            "different opening",
        )
        for i, path in enumerate(donors):
            require(
                digest(folder / f"run/donor-{i:06d}.pb") == digest(path), "donor bytes"
            )
        print(c, response["admission"], response["job2"], flush=True)
        return response

    data = lanes(rows, cpus, pay)
    output = root / "native.tsv"
    table(output, data, check=check or output.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="14")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
