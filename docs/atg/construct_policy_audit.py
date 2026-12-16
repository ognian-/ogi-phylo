"""Reconcile each restored branch with its independent replay and original snapshot."""

import itertools
from pathlib import Path

from adapt_grade_branch import check_proofs
from construct_policy_run import files
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import checked_tree
from phase_tie_repair import snapshot
from response_work import SESSION, intake


def audit(q, row, method, calls):
    folder = files(q, row, method)
    run = folder / "run"
    result = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in commits if e["reason"] == "search"]
    expected = [e for e in commits if e["reason"] == "construct"]
    (offer,) = [e for e in events if e["event"] == "construct"]
    snapshots = {c["snapshot"]: c for c in commits}
    proofs = [e for e in events if e["event"] == "proof"]
    require(
        len(commits)
        == len(snapshots)
        == 1 + len(searches) + len(expected)
        == receipt["grammar_commits"]
        and len(searches) == result["searches"] <= 4
        and len(expected) <= 1
        and commits == [commits[0], *expected, *searches]
        and offer["policy"] == method,
        "invalid sequence",
    )
    require(
        digest(run / "source.pb") == row["source_sha"]
        and digest(run / "import/COMMIT.txt") == row["commit"]
        and digest(run / "import/witness.pb") == row["literal"]
        and commits[0]["total"] == int(row["four"]) == offer["literal"]
        and commits[0]["jobs"] == 0
        and offer["imported"],
        "restored snapshot",
    )
    arrival = commits[len(expected)]
    _, basis, four = snapshot(Path(row["snapshot"]) / "witness.pb")
    if expected:
        _, other, donor = snapshot(run / "construct-000000.pb")
        require(
            other == basis
            and donor == offer["terminal"] < four
            and arrival["total"] <= donor,
            "donor mismatch",
        )
    else:
        donor = four
    prices = [c["total"] for c in searches]
    best = receipt["best_checked"]
    total = best["TOTAL"]
    require(
        (prices or [arrival["total"]])[-1] == total == result["best_checked"]["TOTAL"]
        and digest(run / "witness.pb") == best["file_sha256"]
        and all(a["total"] >= b["total"] for a, b in itertools.pairwise(commits))
        and receipt["scope"] == "all_topologies",
        "witness",
    )
    for c in commits:
        checked_tree(run / c["snapshot"] / "witness.pb", basis, c["total"], c["ua"])
    # Restoration may re-emit an equally scoring witness on the same grammar.
    # Native preflight can keep the imported literal on ties. Require exact bytes
    # for that independently checked owner only on the bootstrap commit.
    owners = snapshots.copy()
    initial = commits[0]["snapshot"]
    for proof in receipt["evidence"]:
        if (
            proof["snapshot"] == initial
            and proof["witness_file_sha256"] == row["literal"]
        ):
            require(
                digest(run / proof["dir"] / "witness.pb") == row["literal"]
                and int(proof["upper_bound"]) == four,
                "imported incumbent",
            )
            owners[initial] = {**commits[0], "witness_sha256": row["literal"]}
    check_proofs(run, proofs, owners, receipt)
    first = [r for r in receipt["evidence"] if r["snapshot"] == arrival["snapshot"]]
    advance = first[0] if first else {}
    produced = sum(p["work"] + p["guide_work"] for p in proofs)
    verified = sum(p["verify_work"] for p in proofs)
    require(
        produced == result["fresh_proof_work"] <= 3000000
        and verified == result["fresh_verify_work"]
        and intake(run, events, commits)
        + sum(p.stat().st_size for p in (run / "import").iterdir())
        == result["profile_work"],
        "charge",
    )
    work = (
        produced
        + verified
        + offer["work"]
        + sum(commits[-1][k] for k in SESSION)
        + sum(result[k] for k in ("profile_work", "price_work", "recovery_work"))
    )
    return {
        "seed": row["seed"],
        "case": row["case"],
        "candidate_id": row["candidate_id"],
        "method": method,
        "four": four,
        "spread": row["spread"],
        "status": offer["status"],
        "gain6": four - offer["sixth"],
        "donor": donor,
        "arrival": arrival["total"],
        **{f"search{i + 1}": (prices + [total] * 4)[i] for i in range(4)},
        "score": total,
        "jobs": commits[-1]["jobs"],
        "rounds": len(prices),
        "floor": advance.get("lower_bound"),
        "upper": advance.get("upper_bound"),
        "best_lower": receipt["lower_bound"],
        "best_upper": receipt["upper_bound"],
        "admission": arrival["snapshot"],
        "commit": arrival["commit_sha256"],
        "alignment": receipt["observations_sha256"],
        "reference": receipt["reference_sha256"],
        "source_sha": arrival["source_sha256"],
        "witness_sha": arrival["witness_sha256"],
        "receipt": digest(folder / "check.stdout"),
        "terminal": best["file_sha256"],
        "work": work,
        "construct_work": offer["work"],
        "chart_work": commits[-1]["chart_work"],
        "producer_work": commits[-1]["producer_work"],
        "proof_work": produced,
        "verify_work": verified,
        "peak_bytes": offer["peak_bytes"],
        "construct_ns": offer["elapsed_ns"],
        "solve_cpu": calls[0]["cpu_s"],
        "check_cpu": calls[1]["cpu_s"],
        "rss_kib": max(c["rss_kib"] for c in calls),
    }
