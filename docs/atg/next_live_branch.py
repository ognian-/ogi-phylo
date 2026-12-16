"""Reconstruct each paid branch from the installed files and fresh replay."""

from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require
from frontier_trials import data
from geo_actions_grade import checked_tree, replay
from next_policy_prefix import observation
from next_slots import slot_signal
from realize_geometry import literal, pool
from response_work import CAP, account, intake, schedule

TRACK = ("arrival", "search1", "search2", "search3", "search4")
KEYS = ("score", "ua", "floor", "upper", "proofs", "output_sha", "arrival_sha", *TRACK)


def fingerprint(job, seed):
    """Independently decode the missing rights at the incoming top label."""
    state = data(f"literal-{seed}/{job['case']}")

    def decode(path):
        return literal(Path(path).read_bytes(), state)

    prior = pool([decode(path) for path in [*job["prefix"], *job["actions"]]])
    donor = decode(job["next"])
    mask = observation(prior, donor.r, donor.bits, donor.genome)
    return slot_signal(state, donor.r, [i for i in range(8) if mask & (1 << i)])


def inspect(run, record, job, pins):
    result = read(run / "RESULT.json")
    receipt = read(record)
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(run, events, commits, result, receipt)
    inputs = [*job["prefix"], *job["actions"], job["next"]]
    require(
        [c["reason"] for c in commits]
        == ["bootstrap"] + ["donor"] * (len(inputs) - 1) + ["search"] * 4
        and [c["donor"] for c in commits[1 : len(inputs)]]
        == list(range(1, len(inputs)))
        and not result["pending"]
        and not result["deferred_donors"]
        and not result.get("route_work", 0)
        and len(searches) == result["searches"] == 4
        and commits[-5]["jobs"] == 0,
        ("wrong continuation", run),
    )
    for i, src in enumerate(inputs):
        copied = run / ("source.pb" if not i else f"donor-{i - 1:06}.pb")
        require(digest(copied) == pins[src], ("wrong input", run, i))
    require(
        result["profile_work"] == intake(run, events, commits), ("profile work", run)
    )
    owner = native(run / "source.pb")
    source = owner.reference, parse_tree(owner, literal=True)[0]
    best = receipt["best_checked"]
    checked_tree(run / "witness.pb", source, best["TOTAL"], best["actual_UA"])
    require(best["TOTAL"] == commits[-1]["total"], ("unsettled tree", run))
    return {
        "score": best["TOTAL"],
        "ua": best["actual_UA"],
        "floor": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "proofs": receipt["proofs"],
        "attempts": len(proofs),
        "output_sha": best["literal_sha256"],
        "witness_sha": best["file_sha256"],
        "arrival_sha": commits[-5]["witness_sha256"],
        **schedule(run, searches, commits, source, 2),
        **account(events, commits, result, proofs, CAP),
    }
