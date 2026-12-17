"""Run held coordinated-label and control arms from the identical original snapshot."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from foundry_policy_common import RULES
from frontier_actions import digest, ledger, native, read, require, table
from reach_policy_language import grammar
from survive_predict import read_rows

PREVIOUS = "atg-active.yHXtlBEJ"


def command(exe, row, folder, donors):
    return [
        exe,
        "joint",
        "--shared-grammar",
        "--grammar-snapshot",
        row["snapshot"],
        "--source",
        row["source"],
        "--donor",
        donors / "1.pb",
        "--donor",
        donors / "2.pb",
        "--out",
        folder / "run",
        "--rounds",
        2,
        "--slice-jobs",
        2,
        "--paths-after",
        0,
        "--path-work",
        1000000,
        "--seed",
        788039,
        "--proof-candidates",
        0,
        "--proof-work",
        3000000,
        "--proof-total-work",
        3000000,
        "--proof-preflight",
        "--verify-work",
        120000000,
        "--seconds",
        300,
        "--search-seconds",
        90,
        "--unguided",
    ]


def run(archive, cpus, check):
    root = archive / "policy/common"
    pre = archive.parent / PREVIOUS / "release/install"
    exe = pre / "bin/larch3"
    replay = pre / "share/larch3/larch3_joint_replay.py"
    inputs = read(root / "lock.json")
    require(all(digest(Path(p)) == h for p, h in inputs.items()), "stale menu")
    rows = {r["case"]: r for r in read_rows(archive / "panel/roster.tsv")}
    menu = [r for r in read_rows(root / "menu.tsv") if int(r["case"][5:]) >= 48]
    require(len(menu) == 16 * len(RULES), "held menu")
    seal(
        root / "dispatch-v2.json",
        [
            root / "lock.json",
            root / "dispatch.json",
            root / "live-v1.py",
            Path(__file__).resolve(),
            exe,
            replay,
        ],
        check,
    )

    def job(r, cpu):
        c, arm = r["case"], r["rule"]
        row = rows[c]
        donors = root / "files" / c / arm
        folder = root / "runs" / c / arm
        run = folder / "run"
        pay = call(
            folder, command(exe, row, folder, donors), cpu, "solve", (0, 3), check
        )
        validation = call(
            folder,
            [sys.executable, "-B", replay, run, "--larch3", exe],
            cpu,
            "check",
            (0,),
            check,
        )
        owner = read(run / "RESULT.json")
        audit = read(folder / "check.stdout")
        events = ledger(run)
        timeline = [e for e in events if e["event"] == "commit"]
        require(
            owner["observations_sha256"] == row["alignment"]
            and owner["reference_sha256"] == row["reference"],
            "wrong alignment",
        )
        require(
            audit["best_checked"]["TOTAL"]
            == owner["best_checked"]["TOTAL"]
            == timeline[-1]["total"],
            "different witness",
        )
        require(
            max([v["lower_bound"] for v in audit["evidence"]], default=None)
            == owner["lower_bound"],
            "proof owner",
        )
        for i in (0, 1):
            require(
                digest(run / f"donor-{i:06d}.pb") == r[f"sha{i + 1}"], "input bytes"
            )
        require(
            len(timeline) >= 3 and timeline[0]["total"] == int(row["admission"]),
            "no bootstrap",
        )
        g = grammar(native(run / timeline[2]["snapshot"] / "source.pb"))
        checked = read(run / timeline[2]["snapshot"] / "RESULT.json")[
            "terminal_chart_exact"
        ]
        total = (
            owner["profile_work"]
            + owner["price_work"]
            + owner["fresh_proof_work"]
            + owner["fresh_verify_work"]
            + sum(
                timeline[-1][f]
                for f in (
                    "chart_work",
                    "trace_work",
                    "producer_work",
                    "membership_work",
                    "publication_work",
                )
            )
        )
        result = {
            "case": c,
            "rule": arm,
            "debt": r["debt"],
            "plain": min(int(r["plain1"]), int(r["plain2"])),
            "predicted": r["best2"],
            "count": r["count2"],
            "actual": timeline[2]["total"],
            "paths": g.paths,
            "exact": int(checked),
            "first": timeline[1]["total"],
            "accepted": int(timeline[1]["accepted"]) + int(timeline[2]["accepted"]),
            "match1": int(timeline[1]["total"] == int(r["best1"])),
            "match2": int(timeline[2]["total"] == int(r["best2"])),
            "count_match": int(g.paths == int(r["count2"])),
            "jobs": timeline[-1]["jobs"],
            "job2": timeline[3]["total"] if len(timeline) > 3 else "",
            "job4": timeline[-1]["total"],
            "lower": owner["lower_bound"],
            "retained": max(owner["lower_bound"] or 0, int(row["floor"] or 0)),
            "proofs": len(audit["evidence"]),
            "producer": timeline[-1]["producer_work"],
            "chart": timeline[-1]["chart_work"],
            "verify": owner["fresh_verify_work"],
            "work": total,
            "paid_cpu": pay["cpu_s"],
            "replay_cpu": validation["cpu_s"],
            "wall_ns": pay["wall_ns"],
            "peak_kib": pay["rss_kib"],
            "receipt": digest(folder / "check.stdout"),
        }
        print(
            c,
            arm,
            result["actual"],
            result["job4"],
            result["match2"],
            result["count_match"],
            flush=True,
        )
        return result

    output = lanes(menu, cpus, job)
    path = root / "native.tsv"
    table(path, output, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="6,7")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), [int(x) for x in args.cpus.split(",")], args.check)
