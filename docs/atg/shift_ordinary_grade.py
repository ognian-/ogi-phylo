"""Reconcile ordinary shared-grammar jobs and the historical lower and upper owners."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION
from response_work import intake
from shift_ordinary import INTERVALS
from survive_predict import read_rows


def job_rows(case, mode, run, commits, searches):
    out = []
    producer = elapsed = 0
    for i, (before, after, search) in enumerate(
        zip(commits[:-1], commits[1:], searches, strict=True)
    ):
        require(
            search["dir"] == after["snapshot"]
            and search["seed"] == 788039 + i
            and search["exact"]
            and not search["guided"]
            and search["start_total"] == before["total"]
            and search["total"] == after["total"],
            "wrong search",
        )
        jobs = [
            e for e in ledger(run / after["snapshot"]) if e["event"] == "enrichment-job"
        ]
        require(len(jobs) == after["jobs"] - before["jobs"], "different job count")
        for j, r in enumerate(jobs):
            producer += r["work"]
            elapsed += r["wall_ns"]
            score = jobs[j + 1]["input_TOTAL"] if j + 1 < len(jobs) else after["total"]
            require(
                (not j or out[-1]["total"] == r["input_TOTAL"])
                and (j or r["input_TOTAL"] == before["total"])
                and score <= r["input_TOTAL"],
                "unmatched prices",
            )
            out.append(
                {
                    "case": case,
                    "mode": mode,
                    "job": len(out) + 1,
                    "barrier": after["snapshot"] if j + 1 == len(jobs) else "",
                    "kind": r["kind"],
                    "depth": r["depth"],
                    "wide": int(r.get("wide", False)),
                    "start": r["input_TOTAL"],
                    "total": score,
                    "complete": int(r["complete"]),
                    "stop": r["stop"],
                    "offers": r["offers"],
                    "work": r["work"],
                    "prefix_work": producer,
                    "wall_ns": r["wall_ns"],
                    "prefix_wall_ns": elapsed,
                }
            )
        require(producer == after["producer_work"], "producer mismatch")
    return out


def grade(base, row, mode):
    case = row["case"]
    folder = base / case
    run = folder / "run"
    solve = read(folder / "solve.json")
    check = read(folder / "check.json")
    result, receipt = read(run / "RESULT.json"), read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(run, events, commits, result, receipt)
    require(
        result["profile_work"] == intake(run, events, commits)
        and result["searches"] == len(searches)
        and not result["pending"],
        "unreconciled restart",
    )
    source = native(run / "source.pb")
    obs, _, _, start, _ = parse_tree(source, literal=True)
    total = receipt["best_checked"]["TOTAL"]
    require(
        start == int(row["upper"]) == commits[0]["total"]
        and int(row["lower"]) <= total <= start,
        "historical bracket",
    )
    require(
        result["grammar"]["total"] == commits[-1]["total"] == total,
        "unpublished outcome",
    )
    checked_tree(
        run / "witness.pb",
        (source.reference, obs),
        total,
        receipt["best_checked"]["actual_UA"],
    )
    jobs = job_rows(case, mode, run, commits, searches)
    if mode == "long":
        require(
            not proofs
            and any(
                e["event"] == "proof_skip" and e["stop"] == "verify_preflight"
                for e in events
            ),
            "unplanned proof",
        )
    counters = {
        **{k: commits[-1][k] for k in SESSION},
        **{k: result[k] for k in ("profile_work", "price_work", "recovery_work")},
        "proof_work": sum(p["work"] for p in proofs),
        "verify_work": sum(p["verify_work"] for p in proofs),
    }
    floor = receipt["lower_bound"]
    retained = max(int(row["lower"]), floor if floor is not None else int(row["lower"]))
    require(retained <= total, "crossed bracket")
    return {
        "case": case,
        "mode": mode,
        "start": start,
        "total": total,
        "saving": start - total,
        "jobs": len(jobs),
        "complete_jobs": sum(r["complete"] for r in jobs),
        "stop": commits[-1]["stop"],
        "fresh_floor": floor,
        "retained_floor": retained,
        "proofs": receipt["proofs"],
        "proof_status": ",".join(p["stop"] for p in proofs),
        **counters,
        "total_work": sum(counters.values()),
        "job_ns": sum(r["wall_ns"] for r in jobs),
        "search_ns": sum(s["elapsed_ns"] for s in searches),
        "proof_ns": sum(p["production_ns"] for p in proofs),
        "verify_ns": sum(p["verification_ns"] for p in proofs),
        "solve_wall_ns": solve["wall_ns"],
        "solve_cpu_s": solve["cpu_s"],
        "check_cpu_s": check["cpu_s"],
        "check_wall_ns": check["wall_ns"],
        "solve_rss_kib": solve["rss_kib"],
        "check_rss_kib": check["rss_kib"],
        "witness_sha256": digest(run / "witness.pb"),
        "receipt": digest(folder / "check.stdout"),
    }, jobs


def matched(short, long):
    fields = (
        "case",
        "job",
        "kind",
        "depth",
        "wide",
        "start",
        "total",
        "complete",
        "stop",
        "offers",
        "work",
    )
    n = 0
    for a, b in zip(short, long, strict=False):
        if any(a[k] != b[k] for k in fields):
            break
        n += 1
    return n


def main(q, check):
    root = q / "ordinary"
    records = []
    jobs = []
    files = [Path(__file__)]
    source = read_rows(INTERVALS)
    for mode, base in (("short", root), ("long", root / "long")):
        path = base / "start.json"
        files.append(path)
        for name, value in read(path).items():
            require(digest(Path(name)) == value, "changed registration")
        for row in source:
            details, rows = grade(base, row, mode)
            records.append(details)
            jobs.extend(rows)
    for r in records:
        pair = [
            [j for j in jobs if j["case"] == r["case"] and j["mode"] == m]
            for m in ("short", "long")
        ]
        r["identical_prefix"] = matched(*pair)
    for name, rows in (("jobs", jobs), ("summary", records)):
        path = root / (name + ".tsv")
        table(path, rows, check=check or path.exists())
        files.append(path)
    seal(root / "grade.json", files, check)
    for r in records:
        print(
            *(
                r[k]
                for k in (
                    "case",
                    "mode",
                    "total",
                    "jobs",
                    "complete_jobs",
                    "producer_work",
                    "solve_cpu_s",
                    "identical_prefix",
                )
            )
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
