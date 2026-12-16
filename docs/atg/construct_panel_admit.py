"""One checked constructive donor per replayable branch, then a fresh proof attempt."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import WORK, call, lanes, panels, seal
from construct_panel_snapshots import tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions import affinity
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION
from response_work import intake
from survive_predict import read_rows

PROOF = 12_000_000
VERIFY = 120_000_000


def costs(run, construct, result, events, commits, proofs):
    require(
        result["profile_work"]
        == intake(run, events, commits)
        + sum(p.stat().st_size for p in (run / "import").iterdir()),
        "unreconciled restart",
    )
    production = sum(p["work"] for p in proofs)
    verification = sum(p["verify_work"] for p in proofs)
    require(
        production <= PROOF
        and verification <= VERIFY
        and not any(p["guide_work"] for p in proofs),
        "proof budget",
    )
    counters = {
        **{k: commits[-1][k] for k in SESSION},
        **{k: result[k] for k in ("profile_work", "price_work", "recovery_work")},
        "construct_work": construct["work"],
        "proof_work": production,
        "verify_work": verification,
    }
    return {
        "work": sum(counters.values()),
        **counters,
        "construct_ns": construct["elapsed_ns"],
        "construct_peak": construct["peak_bytes"],
        "proof_peak": max((p["peak_bytes"] for p in proofs), default=0),
        "verify_peak": max((p["verify_peak"] for p in proofs), default=0),
    }


def verify(run, row, receipt):
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    (proposal,) = (e for e in events if e["event"] == "construct")
    (restored,) = (e for e in events if e["event"] == "restore")
    require(
        proposal["policy"] == row["mode"]
        and proposal["imported"]
        and proposal["pass"] == 0
        and proposal["ternary"] == (row["kind"] == "ternary")
        and proposal["work"] <= WORK,
        "changed policy",
    )
    for key in (
        "status",
        "reason",
        "literal",
        "start",
        "sixth",
        "terminal",
        "count",
        "offers",
        "ties",
        "selected",
        "low",
        "high",
        "refinement",
        "refinements",
        "second_offers",
        "debit",
        "work",
        "hits",
        "misses",
    ):
        require(row[key] == str(proposal[key]), ("different quote", run, key))
    snapshot = Path(row["snapshot"])
    for filename in ("COMMIT.txt", "source.pb", "witness.pb", "trace.jsonl"):
        require(
            digest(snapshot / filename) == digest(run / "import" / filename),
            ("import mismatch", filename),
        )
    require(
        digest(Path(row["source"])) == digest(run / "source.pb")
        and restored["witness_sha256"] == row["sha256"],
        "wrong input",
    )
    active = row["status"] == "offered"
    expected = ["bootstrap", "construct"] if active else ["bootstrap"]
    require(
        [c["reason"] for c in commits] == expected
        and not result["pending"]
        and not result["deferred_donors"]
        and not result["searches"]
        and commits[0]["total"] == int(row["start"]),
        ("schedule", run),
    )
    donor = run / "construct-000000.pb"
    require(donor.exists() == active, "wrong materialization")
    if active:
        require(
            digest(donor) == digest(Path(row["donor"])) == row["donor_sha256"]
            and commits[-1]["accepted"]
            and commits[-1]["offered_total"] == int(row["terminal"]),
            ("proposal drift", run),
        )
    basis = tree(snapshot / "witness.pb")[1]
    best = receipt["best_checked"]
    total, ua = best["TOTAL"], best["actual_UA"]
    checked_tree(run / "witness.pb", basis, total, ua)
    require(
        total
        == result["grammar"]["total"]
        == commits[-1]["total"]
        <= int(row["terminal"]),
        "missed offer",
    )
    return {
        **{
            k: row[k]
            for k in (
                "case",
                "candidate_id",
                "mode",
                "start",
                "sixth",
                "terminal",
                "status",
                "kind",
                "shape",
            )
        },
        "score": total,
        "ua": ua,
        "floor": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "proofs": receipt["proofs"],
        "run": str(run),
        "receipt": digest(run.parent / "check.stdout"),
        "output_sha": best["file_sha256"],
        "chart_gain": int(row["terminal"]) - total,
        "nodes_added": commits[-1]["nodes"] - commits[0]["nodes"],
        "edges_added": commits[-1]["edges"] - commits[0]["edges"],
        **costs(run, proposal, result, events, commits, proofs),
    }


def admit(row, base, install, cpu, check):
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    folder = base / row["case"] / row["candidate_id"] / row["mode"]
    run = folder / "run"
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        row["source"],
        "--grammar-snapshot",
        row["snapshot"],
        "--out",
        run,
        "--unguided",
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--construct",
        row["mode"],
        "--construct-work",
        WORK,
        "--seconds",
        "60",
        "--proof-work",
        PROOF,
        "--verify-work",
        VERIFY,
    ]
    solve = call(folder, cmd, cpu, "solve", (0, 3), check)
    external = call(
        folder,
        [sys.executable, "-B", helper, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    return {
        **verify(run, row, read(folder / "check.stdout")),
        **{
            f"{stage}_{stat}": entry[stat]
            for stage, entry in (("solve", solve), ("check", external))
            for stat in ("cpu_s", "wall_ns", "rss_kib")
        },
    }


def run(q, install, cpus, check):
    base = q / "panel"
    for lock in (q / "schedule/producer/start.json", base / "propose.json"):
        for path, code in read(lock).items():
            require(digest(Path(path)) == code, ("changed input pin", path))
    frozen = read(q / "spectral/freeze.json")
    tsv = base / "donors.tsv"
    require(
        frozen["inputs"][str(tsv)] == digest(tsv), "forecast lock for different menu"
    )
    for name, value in frozen["files"].items():
        require(digest(q / "spectral" / name) == value, ("changed forecast", name))
    files = [
        Path(__file__),
        Path(__file__).with_name("construct_panel_snapshots.py"),
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
        q / "spectral/freeze.json",
        q / "policy/freeze.json",
        base / "propose.json",
    ]
    prefixes = [p for p, _ in panels(base)]
    seal(
        base / "admit.json",
        [*files, *(base / (p + "donors.tsv") for p in prefixes)],
        check,
    )
    for prefix in prefixes:
        rows = read_rows(base / (prefix + "donors.tsv"))
        folder = base / (prefix + "admissions")
        results = lanes(
            rows,
            cpus,
            lambda row, cpu, folder=folder: admit(row, folder, install, cpu, check),
        )
        out = base / (prefix + "admissions.tsv")
        table(out, results, check=check or out.exists())
        print(out.name, len(rows), digest(out), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--install", required=True, type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.install.resolve(), affinity(args.cpus), args.check)
