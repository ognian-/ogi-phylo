"""One prospective allocation, with its own solver, ledger and external replay.

Before launching, reserve CAP. Native hard caps apply to proof production
and internal verification. Other work is measured at completion and checked
against the reservation. An overrun invalidates the run. There is no
truncation, borrowing or replacement of a costly observed action. Charge the
actual full native cost after release. The independent replayer uses a
separate process tree with a separate CPU counter.
"""

import sys
from itertools import pairwise
from pathlib import Path

from directed_oracle import fields, native, parse_tree
from frontier_actions import command, digest, invoke, ledger, read, require
from geo_actions import SETTINGS
from geo_actions_grade import checked_tree, replay
from realize_actions import SESSION

CAP = 16_000_000
PRODUCTION = 1_250_000
VERIFICATION = 7_000_000


def secondary(settings):
    """Four invocations with two jobs apiece, permitting a paid move."""
    result = list(settings)
    result[result.index("--slice-jobs") + 1] = "2"
    return result


def commands(base, plan, key, cap):
    require(cap == CAP, "fixed native reservation")
    require(
        plan["settings"] in (SETTINGS, secondary(SETTINGS)), "unplanned intervention"
    )
    job = plan["jobs"][key]
    require(key == job["case"] + "/" + job["candidate_id"], "misidentified action")
    for path in (
        plan["exe"],
        plan["helper"],
        *job["prefix"],
        *job["actions"],
        job["next"],
    ):
        require(digest(Path(path)) == plan["pins"][path], ("changed input", path))
    options = [
        *plan["settings"],
        "--proof-total-work",
        str(PRODUCTION),
        "--verify-total-work",
        str(VERIFICATION),
    ]
    solve = command(base, {**plan, "settings": options}, job)
    check = [
        sys.executable,
        "-B",
        plan["helper"],
        base / "run",
        "--larch3",
        plan["exe"],
    ]
    return list(map(str, solve)), list(map(str, check))


def run(base, plan, key, cpu, cap=CAP):
    base = Path(base).resolve()
    solve, check = commands(base, plan, key, cap)
    base.mkdir(parents=True)
    invoke(base, solve, cpu, "solve", (0, 3))
    invoke(base, check, cpu, "check", (0,))
    return readback(base, plan, key, cap)


def intake(folder, events, commits):
    total = sum(e["work"] for e in events if e["event"] == "profile")
    for c in commits:
        directory = folder / c["snapshot"]
        for filename, tag in (
            ("witness.pb", "witness"),
            ("source.pb", "source"),
            ("trace.jsonl", "trace"),
        ):
            f = directory / filename
            require(digest(f) == c[tag + "_sha256"], ("snapshot pin", f))
            total += f.stat().st_size
    return total


def account(events, commits, result, proofs, cap):
    for a, b in pairwise(commits):
        require(a["total"] >= b["total"], "dropped an incumbent")
        require(all(a[k] <= b[k] for k in SESSION), "reset session counter")
    require(
        not any(result[k] for k in ("requests", "request_work", "conditional_work")),
        "unexpected producer",
    )
    require(
        all(p["work"] <= 250_000 and not p["guide_work"] for p in proofs), "guidance"
    )
    produced = sum(p["work"] for p in proofs)
    verified = sum(p["verify_work"] for p in proofs)
    require(produced <= PRODUCTION and verified <= VERIFICATION, "proof overrun")
    fields(
        result,
        {
            "fresh_proof_work": produced,
            "fresh_verify_work": verified,
            "proof_skips": sum(e["event"] == "proof_skip" for e in events),
        },
        "proof counters",
    )
    counters = {
        **{k: commits[-1][k] for k in SESSION},
        **{k: result[k] for k in ("profile_work", "price_work", "recovery_work")},
        "proof_work": produced,
        "verify_work": verified,
    }
    require(all(type(v) is int and v >= 0 for v in counters.values()), "invalid charge")
    cost = sum(counters.values())
    require(0 < cost <= cap, ("branch exceeds reservation", cost, cap))
    return {"work": cost, **counters}


def schedule(folder, searches, commits, source, jobs):
    """Reconstruct witness scores and reconcile actual work at each barrier."""
    trail = commits[-5:]
    kinds = []
    for c in trail:
        checked_tree(folder / c["snapshot"] / "witness.pb", source, c["total"], c["ua"])
    for i, (search, (a, b)) in enumerate(zip(searches, pairwise(trail), strict=True)):
        fields(
            search,
            {
                "dir": b["snapshot"],
                "guided": False,
                "exact": True,
                "seed": 788039 + i,
                "start_total": a["total"],
                "total": b["total"],
                "actual_ua": b["ua"],
            },
            "continuation",
        )
        rows = [
            e for e in ledger(folder / b["snapshot"]) if e["event"] == "enrichment-job"
        ]
        require(
            len(rows) == b["jobs"] - a["jobs"] == jobs
            and rows[0]["input_TOTAL"] == a["total"]
            and sum(r["work"] for r in rows) == b["producer_work"] - a["producer_work"],
            ("unmatched producer work", folder, i),
        )
        kinds.extend(r["kind"] for r in rows)
    return {
        "paid": kinds.count("paid"),
        "pure": kinds.count("pure"),
        "producers": ",".join(kinds),
        "arrival": trail[0]["total"],
        **{f"search{i}": c["total"] for i, c in enumerate(trail[1:], 1)},
    }


def readback(base, plan, key, cap=CAP):
    base = Path(base).resolve()
    solve, check = commands(base, plan, key, cap)
    job = plan["jobs"][key]
    solved, checked = (read(base / name) for name in ("solve.json", "check.json"))
    require(
        solved["returncode"] in (0, 3) and solved["argv"][-len(solve) :] == solve,
        "solver command",
    )
    require(
        checked["returncode"] == 0 and checked["argv"][-5:] == check[-5:],
        "external replay",
    )
    folder = base / "run"
    result, receipt = read(folder / "RESULT.json"), read(base / "check.stdout")
    events = ledger(folder)
    commits = [e for e in events if e["event"] == "commit"]
    searches = [e for e in events if e["event"] == "search"]
    proofs = replay(folder, events, commits, result, receipt)
    jobs = 1 if plan["settings"] == SETTINGS else 2
    fields(
        result["settings"],
        {
            "unguided": True,
            "shared_grammar": True,
            "rounds": 4,
            "slice_jobs": jobs,
            "seed": 788039,
            "proof_candidates": 0,
            "proof_work": 250000,
            "proof_total_work": PRODUCTION,
            "verify_total_work": VERIFICATION,
        },
        "schedule",
    )
    inputs = [*job["prefix"], *job["actions"], job["next"]]
    for i, src in enumerate(inputs):
        f = folder / ("source.pb" if not i else f"donor-{i - 1:06}.pb")
        require(digest(f) == plan["pins"][src], ("wrong donor", key, i))
    require(
        not result["pending"]
        and not result["deferred_donors"]
        and not result.get("route_work", 0)
        and len(searches) == result["searches"] == 4
        and [c["reason"] for c in commits]
        == ["bootstrap"] + ["donor"] * (len(inputs) - 1) + ["search"] * 4
        and [c["donor"] for c in commits[1 : len(inputs)]]
        == list(range(1, len(inputs)))
        and len(job["prefix"]) == 4
        and commits[-5]["jobs"] == 0,
        ("schedule mismatch", key),
    )
    require(
        result["profile_work"] == intake(folder, events, commits), "profile mismatch"
    )
    owner = native(folder / "source.pb")
    source = owner.reference, parse_tree(owner, literal=True)[0]
    best = receipt["best_checked"]
    checked_tree(folder / "witness.pb", source, best["TOTAL"], best["actual_UA"])
    score = best["TOTAL"]
    upper, floor = receipt["upper_bound"], receipt["lower_bound"]
    require(
        score == commits[-1]["total"]
        and (floor is None or floor <= score)
        and (upper is None or score <= upper),
        "invalid bracket",
    )
    return {
        "score": score,
        "literal": score,
        "ua": best["actual_UA"],
        "floor": floor,
        "upper": upper,
        "proofs": receipt["proofs"],
        "attempts": len(proofs),
        "skips": result["proof_skips"],
        "prefix": commits[3]["total"],
        "prefix_sha": commits[3]["source_sha256"],
        "action": commits[-6]["total"],
        "arrival_sha": commits[-5]["witness_sha256"],
        "output_sha": best["literal_sha256"],
        **schedule(folder, searches, commits, source, jobs),
        **account(events, commits, result, proofs, cap),
        "solve_cpu": solved["cpu_s"],
        "check_cpu": checked["cpu_s"],
    }
