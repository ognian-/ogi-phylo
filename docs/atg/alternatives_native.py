"""Reissue integrated ranked NNI on each held broad grammar and d1–d10 with refinement."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from foundry_schedule import request
from foundry_schedule_grade import account
from frontier_actions import digest, ledger, read, require, table
from survive_predict import read_rows


def measure(t, task, cpu, check):
    cohort, row = task
    name = row["case"]
    root = t / "integrated" / name
    exe = t / "release/final/bin/larch3"
    replay = exe.parent.parent / "share/larch3/larch3_joint_replay.py"
    run = root / "run"
    old = t.parent / "atg-preserve.NpNf9xFy/history"
    if cohort == "history":
        # Identical donor, mode, bootstrapping and path/proof budgets.
        src = t.parent / "atg-foundry.uqqJNBeF/history/inputs" / (name + ".pb")
        donor = old / name / "complement/run/grammar-000000/witness.pb"
        cmd = request(exe, src, root, "early5", None)
        cmd.extend(
            [
                "--coordinate-donors",
                "complement",
                "--donor",
                donor,
                "--coordinate-work",
                2_000_000_000,
                "--nni-mode",
                "refine",
                "--nni-sources",
                128,
            ]
        )
    else:
        src = t / "panel/fresh/physical/inputs" / name / "0.pb"
        cmd = [
            exe,
            "joint",
            "--source",
            src,
            "--out",
            run,
            "--grammar-snapshot",
            row["snapshot"],
            "--shared-grammar",
            "--unguided",
            "--rounds",
            0,
            "--proof-candidates",
            0,
            "--proof-work",
            3000000,
            "--proof-total-work",
            3000000,
            "--proof-preflight",
            "--verify-work",
            59000000,
            "--verify-total-work",
            60000000,
            "--seed",
            788039,
        ]
    cmd.extend(["--construct", "alternatives"])
    bill = call(root, cmd, cpu, "solve", (0, 3), check)
    call(
        root,
        [sys.executable, "-B", replay, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    result = read(run / "RESULT.json")
    receipt = read(root / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    (proposal,) = [e for e in events if e["event"] == "construct"]
    prior = next(e for e in commits if e["snapshot"] == proposal["snapshot"])
    admitted = next((e for e in commits if e["reason"] == "construct"), prior)
    require(
        proposal["status"] in ("offered", "skip")
        and proposal["imported"] == (cohort == "fresh"),
        "incomplete proposal",
    )
    require(
        prior["total"] == proposal["literal"]
        and (proposal["status"] == "offered") == (admitted is not prior)
        and admitted["total"] <= proposal["terminal"] <= proposal["literal"],
        "settlement",
    )
    require(
        receipt["best_checked"]["TOTAL"]
        == result["best_checked"]["TOTAL"]
        == commits[-1]["total"]
        and receipt["lower_bound"] == result["lower_bound"],
        "wrong receipt",
    )
    if cohort == "fresh":
        require(
            int(row["best"]) == proposal["terminal"]
            and int(row["start"]) == proposal["start"]
            and int(row["moves"]) == proposal["offers"]
            and int(row["source"]) == proposal["source_price"],
            (name, "different alternative"),
        )
        if admitted is not prior:
            require(
                digest(run / "construct-000000.pb") == row["sha256"], "different donor"
            )
    else:
        prev = old / name / "complement/run"
        for path in (
            "grammar-000002/source.pb",
            "grammar-000002/witness.pb",
            "donor-000001.pb",
        ):
            require(digest(run / path) == digest(prev / path), "different bootstrap")
        require(
            int(row["admission"]) == prior["total"] and commits[-1]["jobs"] == 4,
            "history shape",
        )
    work = (
        account(run, events, commits, result)[-1]
        + proposal["work"]
        + result.get("coordinate_work", 0)
    )
    out = {
        "case": name,
        "literal": prior["total"],
        "start": proposal["start"],
        "parent": proposal["source_price"],
        "best": proposal["terminal"],
        "admitted": admitted["total"],
        "total": commits[-1]["total"],
        "lower": receipt["lower_bound"],
        "previous": row.get("score", ""),
        "prior_work": row["work"],
        "work": work,
        "quote": proposal["work"],
        "cpu": bill["cpu_s"],
        **{
            k: proposal[k]
            for k in (
                "scanned",
                "unique",
                "eligible",
                "offers",
                "improving",
                "novel",
                "hits",
                "misses",
                "sites",
                "truncated",
                "peak_bytes",
            )
        },
        "receipt": digest(root / "check.stdout"),
    }
    print(name, out["literal"], out["best"], out["total"], out["work"], flush=True)
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("cohort", choices=("history", "fresh"))
    cli.add_argument("--cpus", default="0")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    t = args.study.resolve()
    out = t / "integrated"
    out.mkdir(exist_ok=True)
    prior = t.parent / "atg-preserve.NpNf9xFy/history/scores.tsv"
    panel = t / "rights/price.tsv"
    if args.cohort == "history":
        rows = [r for r in read_rows(prior) if r["mode"] == "complement"]
        require(len(rows) == 10, "d1–d10")
    else:
        rows = [r for r in read_rows(panel) if r["method"] == "ranked2"]
        require(len(rows) == 64, "fresh owners")
    seal(
        out / (args.cohort + ".json"),
        [prior, panel, t / "release/final/bin/larch3", Path(__file__).resolve()],
        args.check,
    )
    items = lanes(
        [(args.cohort, r) for r in rows],
        list(map(int, args.cpus.split(","))),
        lambda task, cpu: measure(t, task, cpu, args.check),
    )
    table(out / (args.cohort + ".tsv"), items, check=args.check)
