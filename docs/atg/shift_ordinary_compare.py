"""Reconcile neutral donors, grammar growth and ordinary four-job controls."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION
from response_work import intake
from shift_ordinary import INTERVALS
from shift_ordinary_grade import job_rows, matched
from survive_predict import read_rows


def arm(root, row, mode):
    case = row["case"]
    folder = root / mode / case
    run = folder / "run"
    result, receipt = read(run / "RESULT.json"), read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proposals = [e for e in events if e["event"] == "construct"]
    proofs = replay(run, events, commits, result, receipt)
    require(
        len(proposals) == int(mode == "neutral")
        and result["profile_work"] == intake(run, events, commits),
        "unreconciled restart",
    )
    proposal = proposals[0] if proposals else {}
    offered = proposal.get("status") == "offered"
    start = int(row["upper"])
    first = commits[0]
    applied = commits[int(offered)]
    expected = ["bootstrap"] + ["construct"] * int(offered) + ["search"] * len(searches)
    require(
        [e["reason"] for e in commits] == expected and first["total"] == start,
        "admission sequence",
    )
    graph = native(run / "source.pb")
    basis = graph.reference, parse_tree(graph, literal=True)[0]
    donor = run / "construct-000000.pb"
    require(donor.exists() == offered, "publication")
    if offered:
        _, _, _, price, ua = parse_tree(native(donor), literal=True)
        require(
            proposal["policy"] == "neutral"
            and price == proposal["terminal"] == applied["offered_total"] == start,
            "wrong neutral price",
        )
        checked_tree(donor, basis, start, ua)
        require(
            digest(donor) == digest(run / applied["snapshot"] / "donor.pb"),
            "changed donor",
        )
    for e in commits:
        checked_tree(run / e["snapshot"] / "witness.pb", basis, e["total"], e["ua"])
    best = receipt["best_checked"]
    total = best["TOTAL"]
    checked_tree(run / "witness.pb", basis, total, best["actual_UA"])
    require(
        result["grammar"]["total"] == total == commits[-1]["total"]
        and int(row["lower"]) <= total <= applied["total"] <= start,
        "score drift",
    )
    jobs = job_rows(case, mode, run, commits[int(offered) :], searches)
    solve = read(folder / "solve.json")
    external = read(folder / "check.json")
    work = {
        **{k: commits[-1][k] for k in SESSION},
        **{k: result[k] for k in ("profile_work", "price_work", "recovery_work")},
        "construct_work": proposal.get("work", 0),
        "proof_work": sum(p["work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
    }
    return {
        "case": case,
        "mode": mode,
        "status": proposal.get("status", "control"),
        "reason": proposal.get("reason", ""),
        "start": start,
        "donor": proposal.get("terminal", ""),
        "admission": applied["total"],
        "accepted": int(offered and applied["accepted"]),
        "total": total,
        "floor": receipt["lower_bound"],
        "proofs": receipt["proofs"],
        "jobs": len(jobs),
        "complete": sum(r["complete"] for r in jobs),
        "stop": commits[-1]["stop"],
        "edges": applied["edges"] - first["edges"],
        "nodes": applied["nodes"] - first["nodes"],
        "changed_witness": int(first["witness_sha256"] != applied["witness_sha256"]),
        **{
            k: proposal.get(k, 0)
            for k in (
                "windows",
                "offers",
                "equal",
                "different",
                "changed_sites",
                "peak_bytes",
            )
        },
        **work,
        "total_work": sum(work.values()),
        "construct_ns": proposal.get("elapsed_ns", 0),
        "producer_ns": sum(r["wall_ns"] for r in jobs),
        "search_ns": sum(r["elapsed_ns"] for r in searches),
        "proof_ns": sum(r["production_ns"] for r in proofs),
        "verify_ns": sum(r["verification_ns"] for r in proofs),
        "solve_cpu": solve["cpu_s"],
        "check_cpu": external["cpu_s"],
        "solve_wall_ns": solve["wall_ns"],
        "check_wall_ns": external["wall_ns"],
        "witness": best["file_sha256"],
        "receipt": digest(folder / "check.stdout"),
    }, jobs


def main(q, check):
    root = q / "ordinary/matched"
    for path, code in read(root / "start.json").items():
        require(digest(Path(path)) == code, "changed build")
    original = q / "ordinary/summary.tsv"
    prior = {r["case"]: r for r in read_rows(original) if r["mode"] == "short"}
    rows = []
    jobs = []
    for row in read_rows(INTERVALS):
        case = row["case"]
        c, cs = arm(root, row, "ordinary")
        n, ns = arm(root, row, "neutral")
        for r in (c, n):
            r["same_build_delta"] = c["total"] - r["total"]
            r["matched_prefix"] = matched(cs, ns)
            r["control_score_matches"] = int(c["total"] == int(prior[case]["total"]))
            r["control_work_matches"] = int(
                c["producer_work"] == int(prior[case]["producer_work"])
            )
            r["control_floor_matches"] = int(
                str(c["floor"] if c["floor"] is not None else "")
                == prior[case]["fresh_floor"]
            )
            rows.append(r)
        jobs.extend([*cs, *ns])
        print(
            case,
            n["status"],
            n["accepted"],
            n["admission"],
            n["total"],
            n["floor"],
            n["matched_prefix"],
            n["edges"],
            n["construct_work"],
        )
    files = [
        Path(__file__),
        Path(__file__).with_name("shift_ordinary_grade.py"),
        root / "start.json",
        original,
    ]
    for name, data in (("summary", rows), ("jobs", jobs)):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
    seal(root / "grade.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
