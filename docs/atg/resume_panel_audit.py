"""Reconcile both neutral and strict admissions, including their incumbent and proof owners."""

import argparse
from itertools import pairwise
from pathlib import Path

from construct_panel_donors import seal
from construct_panel_snapshots import tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree, replay
from resume_panel import SEED, STUDY
from resume_panel_runs import CAP
from shift_policy_audit import charges, check_clock
from survive_predict import read_rows

FOLLOW = {"active": "propagate", "active-band": "band", "active-wide": "wide"}


def rules(mode):
    if mode == "ordinary":
        return []
    if mode in FOLLOW:
        return ["neutral", FOLLOW[mode]]
    return [mode]


def transitions(run, mode, quotes, offers, commits, basis):
    """Match actual invocations to the frozen literal chain, including source bytes."""
    expected = rules(mode)
    require(
        [e["policy"] for e in offers] == expected[: len(offers)]
        and bool(expected) == bool(offers),
        "unexpected consumer",
    )
    spent = 0
    installed = 0
    active = 0
    checkpoints = [0]
    for i, e in enumerate(offers):
        quoted = quotes["neutral" if not i and mode in FOLLOW else mode]
        source = run / ("construct-000000.pb" if i else "import/witness.pb")
        spent += e["work"]
        require(
            e["pass"] == i
            and e["imported"] == (i == 0)
            and e.get("requested", mode) == mode
            and e.get("active", False) == (i == 1)
            and e["snapshot"] == commits[i]["snapshot"]
            and e["literal"] == commits[0]["total"]
            and e["remaining"] == CAP - spent
            and digest(source) == digest(Path(quoted["source"]))
            and quoted["mode"] == e["policy"]
            and quoted["status"] == e["status"]
            and int(quoted["price"]) == e["terminal"]
            and int(quoted["single"]) == e["work"]
            and int(quoted["work"]) == spent,
            ("forecast mismatch", run, i),
        )
        if i:
            require(e["alternative"] == commits[i]["donor"], "wrong active history")
            active = 1
        p = run / f"construct-{i:06}.pb"
        if e["status"] != "offered":
            require(not p.exists() and i + 1 == len(offers), "unpaid donor")
            break
        c = commits[i + 1]
        _, obs, price, _, _ = tree(p)
        require(
            obs == basis
            and price == c["offered_total"] == e["terminal"]
            and (price == e["literal"]) == (e["policy"] == "neutral")
            and digest(p) == quoted["sha"] == digest(Path(quoted["donor"]))
            and digest(p) == digest(run / c["snapshot"] / "donor.pb")
            and c["reason"] == "construct"
            and c["total"] <= price,
            "proposal readback",
        )
        checkpoints.append(spent)
        installed += 1
    require(
        len(offers) == len(expected) or offers[-1]["status"] != "offered",
        "missing proposal",
    )
    # Include any unproductive final scan in all subsequent published prefixes.
    checkpoints[-1] = spent
    return installed, active, checkpoints


def audit(q, spec, mode, quotes, hold, calls=None):
    case = spec["case"]
    folder = q / "active" / case / mode
    run = folder / "run"
    result, receipt = read(run / "RESULT.json"), read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    offers = [e for e in events if e["event"] == "construct"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(run, events, commits, result, receipt)
    if calls:
        require(
            digest(folder / "check.stdout") == calls["receipt"]
            and digest(run / "LEDGER.jsonl") == calls["ledger"],
            "call records",
        )
    _, basis, before, _, _ = tree(run / "import/witness.pb")
    require(
        before == commits[0]["total"] == int(spec["admission"])
        and digest(run / "import/witness.pb") == spec["literal"]
        and digest(run / "import/COMMIT.txt") == spec["commit"]
        and digest(run / "source.pb") == spec["source_sha"]
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["reference_sha256"] == spec["reference"],
        "wrong branch basis",
    )
    installed, active, proposal = transitions(run, mode, quotes, offers, commits, basis)
    start = commits[installed]
    later = commits[installed + 1 :]
    require(
        [c["reason"] for c in commits]
        == ["bootstrap"] + ["construct"] * installed + ["search"] * len(searches)
        and len(later) == len(searches) == result["searches"] <= 4
        and not result["pending"]
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"]
        and all(a["total"] >= b["total"] for a, b in pairwise(commits)),
        "changed schedule",
    )
    totals = charges(run, events, commits, result, proofs)
    work = [v + proposal[min(i, installed)] for i, v in enumerate(totals)]
    for c in commits:
        checked_tree(run / c["snapshot"] / "witness.pb", basis, c["total"], c["ua"])
    for proof in receipt["evidence"]:
        (owner,) = (c for c in commits if c["snapshot"] == proof["snapshot"])
        require(proof["commit_sha256"] == owner["commit_sha256"], "wrong proof owner")
    jobs = []
    stages = {"search0": start["total"], "work0": work[installed], "jobs0": 0}
    for i, (c, s) in enumerate(zip(later, searches, strict=True), start=1):
        block = [
            e for e in ledger(run / c["snapshot"]) if e["event"] == "enrichment-job"
        ]
        jobs.extend(block)
        require(
            s["seed"] == 788039 + i - 1
            and s["dir"] == c["snapshot"]
            and not s["guided"]
            and s["exact"]
            and len(block) <= 2
            and len(jobs) == c["jobs"]
            and sum(j["work"] for j in jobs) == c["producer_work"]
            and sum(j["publication_work"] for j in jobs) == c["publication_work"],
            "unreconciled jobs",
        )
        stages.update(
            {
                f"search{i}": c["total"],
                f"work{i}": work[installed + i],
                f"jobs{i}": c["jobs"],
            }
        )
    check_clock("ordinary", jobs)
    last = commits[-1]
    require(
        len(jobs) == 8 or result["globally_optimal"] or result["exhausted"],
        "unexplained truncation",
    )
    prior = [int(v) for v in (hold["floor"], spec["floor"]) if v]
    all_floors = prior + [r["lower_bound"] for r in receipt["evidence"]]
    require(
        not all_floors or max(all_floors) <= last["total"], "incompatible endpoints"
    )
    final = offers[-1] if offers else {}
    first = commits[1] if installed else commits[0]
    neutral = bool(offers and offers[0]["policy"] == "neutral" and installed)
    cpu = read(folder / "solve.json")
    external = read(folder / "check.json")
    return {
        "seed": SEED,
        "case": case,
        "method": mode,
        "before": before,
        "quoted": final.get("terminal", before),
        "arrival": start["total"],
        **stages,
        "score": last["total"],
        "jobs": len(jobs),
        "rounds": len(later),
        "status": final.get("status", "control"),
        "offered": installed,
        "accepted": sum(c["accepted"] for c in commits[1 : installed + 1]),
        "active": active,
        "neutral": int(neutral),
        "changed_neutral": int(
            neutral and first["witness_sha256"] != commits[0]["witness_sha256"]
        ),
        "first_edges": first["edges"] - commits[0]["edges"],
        "first_work": work[1] if installed else 0,
        "first_score": first["total"],
        "first_sha": first["source_sha256"],
        "admission_sha": start["witness_sha256"],
        "scans": final.get("scans", 0),
        "far_checks": final.get("far_checks", 0),
        "local_checks": final.get("local_checks", 0),
        "stable": final.get("stable", 0),
        "shifted": int(final.get("shifted", False)),
        "best_lower": receipt["lower_bound"],
        "best_upper": receipt["upper_bound"],
        "proofs": receipt["proofs"],
        "prior_lower": max(prior, default=None),
        "retained_lower": max(all_floors, default=None),
        "work": work[-1],
        "construct_work": proposal[-1],
        "producer_work": last["producer_work"],
        "chart_work": last["chart_work"],
        "profile_work": result["profile_work"],
        "proof_work": result["fresh_proof_work"],
        "verify_work": result["fresh_verify_work"],
        "common_work": int(spec["acquisition_work"]) + int(spec["work"]),
        "producers": ",".join(j["kind"] + str(j["depth"]) for j in jobs),
        "terminal": last["snapshot"],
        "witness_sha": last["witness_sha256"],
        "receipt": digest(folder / "check.stdout"),
        "solve_cpu": cpu["cpu_s"],
        "check_cpu": external["cpu_s"],
        "solve_wall_ns": cpu["wall_ns"],
        "check_wall_ns": external["wall_ns"],
        "rss_kib": max(cpu["rss_kib"], external["rss_kib"]),
    }


def inputs(q):
    root = q / "active"
    for path, code in read(root / "launch.json").items():
        require(digest(Path(path)) == code, ("changed input", path))
    lock = read(q / "spectral/freeze.json")
    for path in (q / "spectral/donors.tsv", q / "spectral/fresh.json"):
        require(lock["inputs"][str(path)] == digest(path), "different forecast cohort")
    path = q / "policy/roster.tsv"
    require(
        read(q / "spectral/fresh.json")["inputs"][str(path)] == digest(path),
        "source roster",
    )
    roster = read_rows(q / "policy/roster.tsv")
    hold = {r["case"]: r for r in read_rows(q / "panel/snapshots.tsv")}
    donors = read_rows(q / "spectral/donors.tsv")
    quotes = {
        case: {r["method"]: r for r in donors if r["case"] == case} for case in hold
    }
    require(
        len(hold) == len(roster) == 64
        and len(donors) == 384
        and all(set(qs) == set(STUDY["arms"]) - {"ordinary"} for qs in quotes.values()),
        "missing proposals",
    )
    return roster, hold, quotes


def main(q, check):
    root = q / "active"
    roster, hold, quotes = inputs(q)
    records = read_rows(root / "calls.tsv")
    calls = {(r["case"], r["method"]): r for r in records}
    require(
        len(records) == len(calls) == 64 * len(STUDY["arms"]), "incomplete dispatch"
    )
    rows = []
    for spec in roster:
        case = spec["case"]
        for mode in STUDY["arms"]:
            rows.append(
                audit(q, spec, mode, quotes[case], hold[case], calls[case, mode])
            )
    file = root / "history.tsv"
    table(file, rows, check=check or file.exists())
    seal(
        root / "audit.json",
        [Path(__file__), file, root / "launch.json", root / "calls.tsv"],
        check,
    )
    print(file, len(rows), digest(file))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
