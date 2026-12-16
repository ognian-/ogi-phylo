"""Replay exploratory crossed-pair donors selected by beating the strict price."""

import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import construct_five_radii as radii
import geo_panel as ep
import phase_refine as study
from construct_panel_admit import PROOF, VERIFY, costs
from construct_panel_donors import call
from construct_panel_snapshots import tree
from directed_geometry import check
from frontier_actions import digest, ledger, read
from geo_actions_grade import checked_tree, replay

sys.path.insert(0, str(study.ft.TESTS))
from repl import load_fixture


def donor(row, proposed, folder, verify):
    path = Path(proposed["snapshot"]) / "witness.pb"
    check(digest(path) == proposed["sha256"], "snapshot changed")
    x = study.ft.data("literal-7719313/" + row["case"])
    score = study.score_function(x)
    origin, basis, start, _, _ = tree(path)
    check(start == int(row["start"]) == score(origin), "origin price")
    choosing = list(radii.crossings(origin))
    best = min(choosing, key=score)
    price = score(best)
    check(len(choosing) == int(row["cross_count"]), "menu changed")
    check(price == int(row["cross"]) < int(proposed["terminal"]), "wrong selection")
    with tempfile.TemporaryDirectory() as tmp:
        path = load_fixture(
            Path(tmp) / "donor.pb",
            x["reference"].encode(),
            {k: v.encode() for k, v in x["leaves"].items()},
            [best],
        )
        saved = folder / "donor.pb"
        ep.publish(folder, {"donor.pb": path.read_bytes()}, verify or saved.exists())
    _, new_basis, total, _, kind = tree(saved)
    check(basis == new_basis and total == price and kind == "binary", "wrong encoding")
    return saved, basis


def admit(q, row, proposed, verify):
    case, action = row["case"], row["action"]
    folder = q / "five/admissions" / case / action
    run = folder / "run"
    exe = q / "final/install/bin/larch3"
    helper = q / "final/install/share/larch3/larch3_joint_replay.py"
    source, snapshot = Path(proposed["source"]), Path(proposed["snapshot"])
    saved, basis = donor(row, proposed, folder, verify)
    cpu = max(os.sched_getaffinity(0))
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--grammar-snapshot",
        snapshot,
        "--out",
        run,
        "--unguided",
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--donor",
        saved,
        "--seconds",
        "60",
        "--proof-work",
        PROOF,
        "--verify-work",
        VERIFY,
    ]
    solve = call(folder, cmd, cpu, "solve", (0, 3), verify)
    args = [sys.executable, "-B", helper, run, "--larch3", exe]
    external = call(folder, args, cpu, "check", (0,), verify)
    receipt = read(folder / "check.stdout")
    if verify:
        check(json.loads(subprocess.check_output(args)) == receipt, "replay drift")
    result, events = read(run / "RESULT.json"), ledger(run)
    commits = [ev for ev in events if ev["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    check(
        [c["reason"] for c in commits] == ["bootstrap", "donor"]
        and not result["pending"]
        and not result["deferred_donors"]
        and not result["searches"]
        and commits[0]["total"] == int(row["start"])
        and commits[1]["accepted"]
        and commits[1]["offered_total"] == int(row["cross"]),
        "changed admission",
    )
    for name in ("source.pb", "witness.pb", "trace.jsonl", "COMMIT.txt"):
        check(digest(run / "import" / name) == digest(snapshot / name), "wrong import")
    check(digest(run / "source.pb") == digest(source), "wrong source")
    check(digest(run / "donor-000000.pb") == digest(saved), "wrong donor")
    total = receipt["best_checked"]["TOTAL"]
    check(total == commits[-1]["total"] <= int(row["cross"]), "wrong grammar score")
    checked_tree(run / "witness.pb", basis, total, receipt["best_checked"]["actual_UA"])
    cost = costs(
        run,
        {"work": 0, "elapsed_ns": 0, "peak_bytes": 0},
        result,
        events,
        commits,
        proofs,
    )
    return {
        "case": case,
        "action": action,
        "start": row["start"],
        "wide_quote": row["wide"],
        "cross_quote": row["cross"],
        "score": total,
        "floor": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "proofs": receipt["proofs"],
        "donor_sha256": digest(saved),
        "replay_sha256": digest(folder / "check.stdout"),
        "admission_work": cost["work"],
        "proof_work": cost["proof_work"],
        "verify_work": cost["verify_work"],
        "solve_cpu": solve["cpu_s"],
        "check_cpu": external["cpu_s"],
        "solve_rss_kib": solve["rss_kib"],
        "check_rss_kib": external["rss_kib"],
    }


def run(q, verify):
    panel = q / "panel"
    folder = q / "five"
    for path, sha in read(panel / "admit.json").items():
        check(digest(Path(path)) == sha, "admission lock")
    frozen = read(q / "spectral/freeze.json")
    check(
        frozen["inputs"][str(panel / "donors.tsv")] == digest(panel / "donors.tsv"),
        "menu",
    )
    chosen = radii.read(folder / "crossings.tsv")
    proposals = {
        (r["case"], r["candidate_id"]): r
        for r in radii.read(panel / "donors.tsv")
        if r["mode"] == "wide"
    }
    check(len(proposals) == len(chosen), "missing wide control")
    results = []
    for row in chosen:
        p = proposals[row["case"], row["action"]]
        check(p["terminal"] == row["wide"] and p["start"] == row["start"], "wide price")
        if int(row["cross"]) < int(row["wide"]):
            result = admit(q, row, p, verify)
            results.append(result)
            print(
                row["case"],
                row["action"],
                row["wide"],
                row["cross"],
                result["score"],
                flush=True,
            )
    file = "admissions.tsv"
    ep.publish(folder, {file: ep.tsv(results)}, verify or (folder / file).exists())
    if (panel / file).is_file():
        checked = {
            (r["case"], r["candidate_id"]): r
            for r in radii.read(panel / file)
            if r["mode"] == "wide"
        }
        check(len(checked) == len(proposals), "incomplete checked baseline")
        for r in results:
            other = checked[r["case"], r["action"]]
            r["wide_score"] = int(other["score"])
            r["wide_floor"] = int(other["floor"])
            r["gain"] = r["wide_score"] - r["score"]
        ep.publish(folder, {"compared.tsv": ep.tsv(results)}, verify)
    else:
        check(not verify, "missing baseline")
        print("Waiting on the wide admissions")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
