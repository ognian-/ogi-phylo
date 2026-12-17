"""Replay debt-free and minimum-debt subsets as exploratory interventions."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from foundry_policy_live import (
    PREVIOUS,
    command,
    digest,
    grammar,
    ledger,
    native,
    read,
    read_rows,
    require,
    table,
)


def run(archive, cpus, check):
    pre = archive.parent / PREVIOUS / "release/install"
    exe = pre / "bin/larch3"
    replay = pre / "share/larch3/larch3_joint_replay.py"
    root = archive / "policy/common/subsets"
    design = root / "counts.tsv"
    panel = archive / "panel/roster.tsv"
    rows = {r["case"]: r for r in read_rows(panel)}
    jobs = [
        r
        for r in read_rows(design)
        if r["case"] >= "test-048" and r["arm"] in ("broad", "least")
    ]
    require(len(jobs) == 32, "paired held cohort")
    code = Path(__file__).resolve()
    seal(
        root / "dispatch.json",
        [
            code,
            code.with_name("foundry_policy_subsets.py"),
            code.with_name("foundry_policy_live.py"),
            root.parent / "lock.json",
            root.parent / "native.tsv",
            panel,
            design,
            exe,
            replay,
            *sorted(root.glob("test-*/*.pb")),
            *sorted(root.glob("test-*/panel.npz")),
        ],
        check,
    )

    def pay(r, cpu):
        c, arm = r["case"], r["arm"]
        row = rows[c]
        folder = root / "runs" / c / arm
        run = folder / "run"
        donors = root / c
        paths = {donors / f"{i}.pb": donors / f"{arm}-{i}.pb" for i in [1, 2]}
        cmd = [paths.get(term, term) for term in command(exe, row, folder, donors)]
        paid = call(folder, cmd, cpu, "solve", (0, 3), check)
        validation = call(
            folder,
            [sys.executable, "-B", replay, run, "--larch3", exe],
            cpu,
            "check",
            (0,),
            check,
        )
        for i, path in enumerate(paths.values()):
            require(digest(run / f"donor-{i:06d}.pb") == digest(path), "donor changed")
        owner = read(run / "RESULT.json")
        audit = read(folder / "check.stdout")
        timeline = [e for e in ledger(run) if e["event"] == "commit"]
        require(
            owner["observations_sha256"] == row["alignment"]
            and owner["reference_sha256"] == row["reference"],
            "wrong alignment",
        )
        require(
            audit["best_checked"]["TOTAL"]
            == owner["best_checked"]["TOTAL"]
            == timeline[-1]["total"],
            "wrong witness",
        )
        require(
            max([v["lower_bound"] for v in audit["evidence"]], default=None)
            == owner["lower_bound"],
            "wrong proof",
        )
        require(
            len(timeline) == 5
            and timeline[0]["total"] == int(row["admission"])
            and timeline[-1]["jobs"] == 4,
            "incomplete timeline",
        )
        require(timeline[1]["accepted"] and timeline[2]["accepted"], "rejected")
        g = run / timeline[2]["snapshot"]
        count = grammar(native(g / "source.pb")).paths
        require(
            count == 1 + int(r["actual"])
            and timeline[2]["total"] == int(r["best"])
            and read(g / "RESULT.json")["terminal_chart_exact"],
            "wrong chart",
        )
        work = sum(
            owner[f]
            for f in (
                "profile_work",
                "price_work",
                "fresh_proof_work",
                "fresh_verify_work",
            )
        ) + sum(
            timeline[-1][f]
            for f in (
                "chart_work",
                "trace_work",
                "producer_work",
                "membership_work",
                "publication_work",
            )
        )
        print(c, arm, r["best"], timeline[-1]["total"], flush=True)
        return {
            "case": c,
            "rule": arm,
            "debt": r["debt"],
            "actual": r["best"],
            "paths": count,
            "job2": timeline[3]["total"],
            "job4": timeline[4]["total"],
            "lower": owner["lower_bound"],
            "retained": max(owner["lower_bound"] or 0, int(row["floor"] or 0)) or "",
            "proofs": len(audit["evidence"]),
            "work": work,
            "paid_cpu": paid["cpu_s"],
            "replay_cpu": validation["cpu_s"],
            "receipt": digest(folder / "check.stdout"),
        }

    output = lanes(jobs, cpus, pay)
    path = root / "native.tsv"
    table(path, output, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
