"""Exploratory live timing control. Leave 1M replay units available after the first attempt."""

from pathlib import Path
from unittest.mock import patch

import preserve_guard as guard
import preserve_live as live
import preserve_fit
import preserve_online
from construct_panel_donors import call, seal
from foundry_panel_audit import clock, trace
from frontier_actions import digest, ledger, read, require
from geo_actions_grade import replay
from realize_actions import SESSION
from shift_policy_audit import charges

FIRST = guard.PURSE - 1_000_000


def reserve(folder, args, cpu, name, codes, check):
    if name == "solve":
        args = [*args, "--verify-total-work", guard.PURSE]
        args[args.index("--verify-work") + 1] = FIRST
    return call(folder, args, cpu, name, codes, check)


def audit(folder, spec, snap):
    """Use actual replay charges through each publication, including unsuccessful attempts."""
    run = folder / "run"
    result = read(run / "RESULT.json")
    receipt = read(folder / "check.stdout")
    config = result["settings"]
    events = ledger(run)
    by = lambda kind: [e for e in events if e["event"] == kind]
    commits = by("commit")
    proofs = replay(run, events, commits, result, receipt)
    require(
        config["verify_work"] == FIRST
        and config["verify_total_work"] == guard.PURSE
        and config["proof_preflight"]
        and config["proof_work"] == config["proof_total_work"] == 3000000
        and result["fresh_verify_work"] <= guard.PURSE
        and not result["pending"]
        and all(p["verify_work"] <= FIRST for p in proofs)
        and not by("construct"),
        "incorrect replay budget",
    )
    require(
        digest(run / "source.pb") == spec["source_sha"]
        and digest(run / "import/COMMIT.txt") == digest(snap / "COMMIT.txt")
        and digest(run / "import/witness.pb") == digest(snap / "witness.pb")
        and receipt["scope"] == "all_topologies"
        and receipt["reference_sha256"] == spec["reference"]
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["best_checked"]["TOTAL"] == commits[-1]["total"]
        and commits[0]["total"] == int(spec["admission"]),
        "owner mismatch",
    )
    costs = charges(run, events, commits, result, proofs)
    marks, jobs = [], []
    admission = None
    n = 0
    before = commits[0]["total"]
    for c, price in zip(commits, costs, strict=True):
        child = run / c["snapshot"]
        if c["reason"] == "search":
            s = by("search")[n]
            require(
                s["dir"] == c["snapshot"]
                and s["seed"] == 788039 + n
                and s["exact"]
                and not s["guided"],
                "unexpected search",
            )
            n += 1
            jobs += trace(child, c, before, len(jobs), n)
        else:
            require(not n, "late admission")
            admission = c["total"]
        require(
            c["total"] <= before
            and c["jobs"] == len(jobs)
            and all(
                c[key] == sum(j[field] for j in jobs)
                for key, field in (
                    ("producer_work", "work"),
                    ("publication_work", "publication_work"),
                )
            ),
            "job charge",
        )
        before = c["total"]
        marks.append(
            {
                **{k: c[k] for k in ("snapshot", "reason", "nodes", "edges", "jobs")},
                "price": before,
                "work": price,
                "sha": c["commit_sha256"],
            }
        )
    clock(config["paths_after"], jobs)
    require(n == len(by("search")) == config["rounds"], "unmatched rounds")
    return (
        {
            "before": commits[0]["total"],
            "admission": admission,
            "score": before,
            "proofs": receipt["proofs"],
            "lower": receipt["lower_bound"],
            "work": costs[-1],
            "proof_work": result["fresh_proof_work"],
            "verify_work": result["fresh_verify_work"],
            "profile_work": result["profile_work"],
            **{k: commits[-1][k] for k in SESSION},
        },
        marks,
        jobs,
        child,
    )


def main():
    def pin(lock, files, check):
        seal(
            lock,
            [
                *files,
                *[
                    Path(m.__file__).resolve()
                    for m in (guard, preserve_online, preserve_fit)
                ],
                Path(__file__).resolve(),
            ],
            check,
        )

    simple = live.policy

    def choose(t, case, cap, method, paid, bootstrap, train):
        if method in ("fixed", "price"):
            return simple(t, case, cap, method, paid, bootstrap, [])
        return guard.policy(t, case, cap, method, paid, bootstrap, train)

    with (
        patch.object(live, "policy", choose),
        patch.object(live, "training", guard.controller),
        patch.object(live, "call", reserve),
        patch.object(live, "seal", pin),
        patch.object(live, "audit", audit),
    ):
        live.main()


if __name__ == "__main__":
    main()
