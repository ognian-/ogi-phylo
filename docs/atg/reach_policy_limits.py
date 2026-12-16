"""Recompute native reserves at every transfer, search, job and settlement."""

from itertools import pairwise

from frontier_actions import ledger, require
from reach_policy_plan import PANELS, PLAN
from response_work import SESSION
from resume_policy_run import PROOF, VERIFY

DENOMINATORS = {
    "intake": 6,
    "chart": 12,
    "membership": 24,
    "publication": 48,
    "trace": 96,
}
POOL = ("intake", "producer")


def partition(work):
    out = {k: work // d for k, d in DENOMINATORS.items()}
    out["producer"] = work - sum(out.values()) - PROOF - VERIFY
    require(out["producer"] > 0, "invalid initial reserve")
    return out


def caps(settings, arm, work):
    limits = partition(work)
    require(
        settings.get("online_regions", False) == (arm != "base")
        and settings.get("online_release", False) == (arm == "release")
        and settings["online_work"] == work
        and settings["producer_limit"] == limits["producer"]
        and all(settings[k + "_reserve"] == limits[k] for k in DENOMINATORS)
        and settings["proof_work"] == settings["proof_total_work"] == PROOF
        and settings["verify_work"] == settings["verify_total_work"] == VERIFY,
        "unexpected native schedule",
    )
    return limits


def intake_target(limits, used, last, planned):
    reclaim = (limits["producer"] - used["producer"]) // 2
    return min(limits["intake"] + reclaim, used["intake"] + last * (planned + 1))


def transfer(limits, event, used, last, planned):
    require(
        last > 0 and planned > 0 and last == event["last_intake"],
        "wrong transfer origin",
    )
    moved = {
        **limits,
        "producer": event["producer_limit"],
        "intake": event["intake_reserve"],
    }
    require(
        moved["intake"] == intake_target(limits, used, last, planned)
        and moved["intake"] != limits["intake"]
        and sum(moved.values()) == sum(limits.values())
        and all(moved[k] >= used[k] for k in POOL),
        "overspent transfer",
    )
    return moved


def history(run, key, events, result, states, jobs, checkpoints, *, budget=None):
    """Check all zero-job stops as well as running calls, including a final transfer."""
    arm, panel = key["arm"], key["panel"]
    spec = PANELS[panel]
    work = spec["cap"] if budget is None else budget
    limits = caps(result["settings"], arm, work)
    attempts = 0
    trace = []
    requested = set()
    used = {k: 0 for k in limits}
    last = None
    inflight = 0
    settled = 0
    require(
        all(all(b[k] >= a[k] for k in SESSION) for a, b in pairwise(states)),
        "decreasing counter",
    )
    for e in events:
        if e["event"] == "profile":
            used["intake"] += e["work"]
            if e["kind"] != "founder":
                inflight += e["work"]
        if e["event"] == "online-transfer":
            require(
                arm == "release"
                and settled > 0
                and e["searches"] == settled - 1
                and e["jobs"] == attempts
                and not inflight,
                "transfer without commit",
            )
            before = limits
            limits = transfer(limits, e, used, last, spec["rounds"] + 1 - settled)
            trace.append(
                {
                    **key,
                    "after": settled - 1,
                    "jobs": attempts,
                    "last_intake": last,
                    "paid_intake": used["intake"],
                    "paid_producer": used["producer"],
                    "old_intake": before["intake"],
                    "old_producer": before["producer"],
                    "new_intake": limits["intake"],
                    "new_producer": limits["producer"],
                    "to_producer": limits["producer"] - before["producer"],
                }
            )
        if e["event"] not in ("commit", "pending"):
            continue
        folder = run / e["snapshot"]
        if e["event"] == "commit":
            files = sum(
                (folder / name).stat().st_size
                for name in ("source.pb", "witness.pb", "trace.jsonl")
            )
            used["intake"] += files
            inflight += files
        last = inflight
        inflight = 0
        if settled:
            for j in ledger(folder):
                if j["event"] != "enrichment-job":
                    continue
                actual = jobs[attempts]
                attempts += 1
                left = limits["producer"] - used["producer"]
                grant = allowance(
                    left,
                    j["kind"],
                    j["depth"],
                    j.get("wide", False),
                    states[0]["nodes"] > 12000,
                )
                require(j["allowance"] == grant, "unexpected producer grant")
                require(
                    actual["kind"] == j["kind"]
                    and actual["barrier"] == settled
                    and actual["work"] == j["work"]
                    and 0 <= actual["work"] <= grant,
                    "producer overrun",
                )
                if j["kind"] in ("regional", "exchange"):
                    require(arm != "base", "unauthorized advanced job")
                require(
                    j.get("chart_work", 0) <= j["work"],
                    "uncharged regional chart",
                )
                actual.update(
                    remaining=left,
                    grant=grant,
                    selected=j["selected"],
                    trials=j["trials"],
                    attempted=j["attempted_targets"],
                    regional_chart=j.get("chart_work", ""),
                    exchange_inputs=j.get("exchange_inputs", ""),
                    exchange_duplicates=j.get("exchange_duplicates", ""),
                    complete=int(j["complete"]),
                    wall_ns=j["wall_ns"],
                    bytes_written=j["bytes_written"],
                )
                used["producer"] += j["work"]
                used["publication"] += j["publication_work"]
        require(
            e["jobs"] == attempts
            and used["producer"] == e["producer_work"]
            and used["publication"] == e["publication_work"],
            "unmatched jobs",
        )
        for meter in ("chart", "membership", "trace"):
            used[meter] = e[meter + "_work"]
        require(
            all(0 <= used[k] <= limits[k] for k in limits),
            ("work overflow", key, used, limits),
        )
        checkpoints[settled].update(
            intake_work=used["intake"],
            intake_cap=limits["intake"],
            producer_cap=limits["producer"],
            last_intake=last,
            **{k: e[k] for k in SESSION},
        )
        if (
            arm == "release"
            and settled + 1 < len(states)
            and intake_target(limits, used, last, spec["rounds"] - settled)
            != limits["intake"]
        ):
            requested.add(settled)
        settled += 1
    require(
        settled == len(checkpoints)
        and attempts == len(jobs)
        and used["intake"] == result["profile_work"]
        and result["online_used"]
        == sum(used.values()) + result["fresh_proof_work"] + result["fresh_verify_work"]
        <= work,
        "work not reconciled",
    )
    actual = [e["after"] for e in trace]
    require(
        len(actual) == len(set(actual)) and requested <= set(actual),
        "missing transferred reserve",
    )
    return trace


def allowance(left, kind, depth=0, wide=False, deep=False):
    if kind == "regional":
        return left // 2
    if kind == "exchange":
        return min(left, 60_000_000_000)
    if kind == "paths":
        return min(left, PLAN["schedule"][1])
    return min(left, 120_000_000 if depth == 3 and (wide or deep) else 40_000_000)
