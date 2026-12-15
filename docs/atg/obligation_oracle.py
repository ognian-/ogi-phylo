"""Cross-check a frozen small-grammar obligation study.

    python3 -B docs/atg/obligation_oracle.py STUDY --out FRESH_DIRECTORY

Recompute optional and unrestricted exchange prices with exhaustive coherent
grammars and four-state Sankoff. Verify post-request admissions and the
candidate, search and evidence timeline against the pinned receipts. This
uses existing external replay receipts. It does not derive new lower bounds.

All work columns are accounting units. Whole work adds the route, fresh
production including guidance, verification, intake, recovery, prices and
final cumulative session counters once each. Nested priority, chart extension
and screen counters stay within those charges. Timings are separate, in ns.
Controller residual time excludes measured search and proof cycles. Per-case
controls must agree through the first request before optional intervention.
"""

import argparse
import csv
import itertools
import json
from collections import Counter
from fractions import Fraction
from pathlib import Path

from directed_oracle import (
    Exact,
    audit,
    digest,
    fields,
    native,
    parse_tree,
    read,
    require,
)
from retention_frozen import mix

SESSION = (
    "chart_work",
    "membership_work",
    "producer_work",
    "publication_work",
    "trace_work",
)
ROUTED = ("route", "exchange", "root_repair", "access", "request", "condition")


def lines(path):
    return [json.loads(row) for row in path.read_bytes().splitlines()]


def select(obj, *names):
    return {k: obj[k] for k in names}


def profile_path(folder, profiles, index):
    rel = Path(profiles[index]["file"]).relative_to(Path(profiles[0]["file"]).parent)
    require(".." not in rel.parts, "foreign profile")
    return folder / rel


def check_commit(folder, event, last, totals):
    """Use cumulative deltas for the persistent session. Price hashes per file."""
    path = folder / event["snapshot"]
    records = lines(path / "LEDGER.jsonl")
    snap = records.pop()
    counters = (
        *SESSION,
        "generation",
        "nodes",
        "edges",
        "combinations",
        "states",
        "jobs",
        "rounds",
        "accepted",
        "exhausted",
        "trace_retained",
    )
    fields(
        snap,
        {
            "event": "plateau-snapshot",
            "exact": True,
            "pending": False,
            "previous_generation": last.get("generation", 0),
            **select(event, *counters),
        },
        "session receipt",
    )
    delta = {k: event[k] - last.get(k, 0) for k in SESSION}
    require(min(delta.values()) >= 0, "cumulative session meter regressed")
    jobs = [j for j in records if j["event"] == "enrichment-job"]
    require(len(jobs) == event["jobs"] - last.get("jobs", 0) <= 1, "slice jobs")
    fields(
        delta,
        {
            "producer_work": sum(x["work"] for x in jobs),
            "publication_work": sum(x["publication_work"] for x in jobs),
            "membership_work": sum(x.get("membership_work", 0) for x in records),
        },
        "session charges",
    )
    extension = sum(x.get("extension_work", 0) for x in records)
    require(extension <= delta["chart_work"], "unbilled extension")
    totals["extensions"] += extension
    totals["session_jobs"] += len(jobs)
    for k in ("source.pb", "witness.pb", "trace.jsonl"):
        f = path / k
        require(digest(f) == event[f.stem + "_sha256"], "commit hash")
        totals["snapshot_bytes"] += f.stat().st_size
    require(
        (path / "COMMIT.txt").read_text().splitlines()[-1] == event["commit_sha256"],
        "commit receipt hash",
    )
    if last:
        require(
            event["generation"] - last["generation"] == int(event["accepted"])
            and event["total"] <= last["total"],
            "nonadditive commit",
        )
    if event["donor"] is not None and event["accepted"]:
        require(
            event["offered_total"] - event["total"] == event["chart_below_offer"] >= 0,
            "accepted literal lost",
        )


def exact_exchange(folder, e, profiles, cache, counts):
    """Unrestricted grammar. Check every returned literal, even a non-improving tie."""
    owner = e["candidate"]
    inputs = [
        profile_path(folder, profiles, owner),
        folder / e["snapshot"] / "source.pb",
        *(
            profile_path(folder, profiles, i)
            for i in (1, 2)
            if i != owner and "duplicate" not in profiles[i]
        ),
    ]
    require(len(inputs) == e["inputs"], "exchange inputs")
    if not e["complete"]:
        require(not e["eligible"] and not e["verified"], "incomplete exchange")
        return
    token = tuple(map(digest, inputs))
    if token not in cache:
        cache[token] = Exact(inputs)
    o = cache[token]
    tree = native(folder / f"exchange-{e['id']:06d}.pb")
    leaves, _, _, total, ua = parse_tree(tree, literal=True)
    m = o.menu
    require(
        tree.reference == m.u.identity[1]
        and leaves
        == {
            name: tuple((i + 1, b) for i, b in sorted(m.u.states[p].items()))
            for p, name in m.u.leaves.items()
        },
        "exchange observations",
    )
    require(total == o.open, "exchange price")
    fields(
        e,
        {
            "total": total,
            "ua": ua,
            "eligible": total < e["incumbent"],
            "verified": True,
        },
        "unrestricted exchange",
    )
    counts.update(
        exchange_checks=1, exchange_trees=o.trees, exchange_strict=int(e["eligible"])
    )
    if e["id"] == 0:
        counts["exchange_first_gain"] = e["incumbent"] - total


def header(path):
    with path.open() as f:
        return dict(x.split("=", 1) for x in f.readline().split() if "=" in x)


def first_order(priority, trace):
    """Independently replay the first ordering using exact rational keys."""
    q = priority["obligation"]
    before = q["first_before"]
    order = q["first_order"]
    tiers = q["first_tiers"]
    require(
        sorted(order) == sorted(set(before))
        and len(order) == len(before) == len(tiers),
        "cut permutation",
    )
    require(
        not tiers
        or (
            tiers[0] == 0 and all(0 <= j - i <= 1 for i, j in itertools.pairwise(tiers))
        ),
        "priority tiers",
    )
    history = {}
    for row in trace:
        if row.get("channel") == "probe" and row["event"] == "case":
            history[row["cut"]] = (row["present_lower"], row["omitted_lower"])
    ranks = {}
    scale = 2**20
    keys = ("first_present", "first_omitted", "first_scores", "first_costs")
    for cut, p, a, v, cost in zip(order, *(q[k] for k in keys), strict=True):
        require((p, a) == history[cut] and cost > 0, "obligation observations")
        i, j = (max(0, q["first_target"] + 1 - x) for x in (p, a))
        require(
            v == 4 * scale // (1 + i + j) + scale // (1 + min(i, j)), "obligation score"
        )
        ranks[cut] = (
            mix(priority["seed"] ^ cut)
            if priority["mode"].endswith("shuffle")
            else -Fraction(v, cost)
        )
    groups = dict(zip(before, tiers, strict=True))
    require(
        order == sorted(before, key=lambda k: (groups[k], ranks[k])), "priority rank"
    )
    return len(order)


def verify_cycle(folder, e, profile, settings, bill, totals):
    """Match per-call and cumulative caps including unresolved attempts."""
    metered = "proof_total_work" in settings or "verify_total_work" in settings
    production = settings.get("proof_total_work", 2**64 - 1) - bill["fresh_proof_work"]
    verification = (
        settings.get("verify_total_work", 2**64 - 1) - bill["fresh_verify_work"]
    )
    if min(production, verification) == 0:
        fields(
            e,
            {
                "event": "proof_skip",
                "stop": "proof_total_work" if not production else "verify_total_work",
                **select(bill, "fresh_proof_work", "fresh_verify_work"),
            },
            "exhausted proof budget",
        )
        bill["proof_skips"] += 1
        return
    fields(
        e, {"event": "proof", "dir": f"proof-{totals['attempts']:06d}"}, "proof attempt"
    )
    totals["attempts"] += 1
    p = folder / e["dir"]
    limits = {
        "proof_allowance": min(settings["proof_work"], production),
        "verify_allowance": min(settings["verify_work"], verification),
        "guide_allowance": min(2_000_000_000, production - e["work"]),
    }
    for cap, k in (
        ("proof_allowance", "work"),
        ("verify_allowance", "verify_work"),
        ("guide_allowance", "guide_work"),
    ):
        require(0 <= e[k] <= limits[cap], "proof budget exceeded")
    bill.update(
        fresh_proof_work=e["work"] + e["guide_work"], fresh_verify_work=e["verify_work"]
    )
    if metered:
        fields(
            e,
            {**limits, **select(bill, "fresh_proof_work", "fresh_verify_work")},
            "proof allocation",
        )
    for k in (
        "production_ns",
        "verification_ns",
        "guidance_ns",
        "guide_work",
        "grammar_work",
    ):
        totals[k] += e[k]
    if not e["verified"]:
        require(
            not e["guided"] and e["lower_bound"] is e["upper_bound"] is None,
            "unverified endpoint",
        )
        totals.update(
            unverified=1,
            failed_production=e["work"] + e["guide_work"],
            failed_verification=e["verify_work"],
        )
    if e["reason"] == "post_request":
        totals.update(
            post_proofs=1,
            post_production=e["work"] + e["guide_work"],
            post_verification=e["verify_work"],
        )
    require(
        digest(p / "source.pb") == digest(folder / e["snapshot"] / "source.pb")
        and digest(p / "witness.pb") == digest(profile),
        "proof inputs",
    )
    priority = e.get("proof_priority", {})
    require(priority.get("mode") == settings.get("proof_priority"), "priority mode")
    standalone = priority.get("work", 0)
    if (p / "proof.txt").exists():
        cert = header(p / "proof.txt")
        require(
            int(cert["work"]) + standalone == e["work"]
            and int(cert["work_limit"]) + standalone == limits["proof_allowance"],
            "certificate work",
        )
        verifier = header(p / "verify.stdout")
        require(
            int(verifier["work"]) == e["verify_work"]
            and (verifier["status"] == "verified") == e["verified"],
            "replay receipt",
        )
        require(
            f',"proof.txt",{limits["verify_allowance"]},'
            in (p / "verify.l3").read_text(),
            "replay budget",
        )
        if e["verified"]:
            for name in ("lower_bound", "upper_bound", "actual_ua"):
                if e[name] is not None:
                    require(int(verifier[name]) == e[name], "receipt value")
        with (p / "grammar.jsonl").open() as f:
            g = json.loads(f.readline())
        fields(
            g,
            {"production_work": e["work"], **select(e, "epoch", "generation")},
            "grammar budget",
        )
        require(
            sum(g[k] for k in ("nomination_work", "probe_work", "cutoff_work"))
            + standalone
            == e["grammar_work"]
            <= e["work"],
            "grammar work",
        )
        if priority:
            fields(
                g,
                {"proof_priority": priority["mode"], "priority_work": standalone},
                "priority header",
            )
            obs = priority["obligation"]
            totals["ranked_first"] += first_order(priority, lines(p / "grammar.jsonl"))
            require(obs["work"] <= e["grammar_work"], "obligation debit")
            totals.update(
                obligation_work=obs["work"],
                obligation_rounds=obs["rounds"],
                reordered=obs["reordered"],
            )
    else:
        require(not e["verified"], "missing verified proof")


def inspect(folder, lock, cache):
    result = read(folder / "RESULT.json")
    s = result["settings"]
    ledger = lines(folder / "LEDGER.jsonl")
    replay = read(folder / "replay.json")
    solve = read(folder / "solve.json")
    external = read(folder / "check.json")
    mode = folder.name
    access = mode not in ("slots", "exchange")
    route = "discover" if mode.startswith("slots") else "exchange"
    fields(
        s,
        {
            "route": route,
            "slice_jobs": 1,
            "proof_candidates": 0,
            "shared_grammar": True,
        },
        "fixed schedule",
    )
    require(
        access == s.get("access_request_only", False) == s.get("access_screen", False),
        "access request isolation",
    )
    require(
        (mode.startswith("obligation") or mode.endswith("single"))
        == (s.get("post_request") == "single"),
        "repair schedule",
    )
    require(
        ("proof_total_work" in s) == ("verify_total_work" in s) == (not lock["pilot"]),
        "proof cap policy",
    )
    require(
        s.get("proof_priority") == (mode if mode.startswith("obligation") else None),
        "proof priority",
    )
    require(
        solve["argv"] == read(folder / "argv.json")
        and solve["returncode"] in (0, 3)
        and external["returncode"] == 0,
        "execution",
    )
    argv = solve["argv"]
    require(
        argv[argv.index("--seconds") :] == lock["settings"] + lock["options"][mode],
        "matched options",
    )
    for k in (
        "seconds",
        "search_seconds",
        "proof_work",
        "rounds",
        "route_work",
        "seed",
        "proof_total_work",
        "verify_total_work",
        "access_panel",
        "access_work",
        "access_rounds",
    ):
        if k in s:
            require(int(argv[argv.index("--" + k.replace("_", "-")) + 1]) == s[k], k)
    stats = audit(folder, cache, lock["pins"])
    fields(
        replay,
        select(result, "grammar", "status", "gap", "lower_bound", "upper_bound"),
        "sealed endpoints",
    )
    totals = Counter()
    bill = Counter()
    profiles = {}
    snap = {}
    previous = {}
    proved = {}
    lo = hi = None
    guide = None
    round_spend = last_cost = searches = 0
    before = quote = None
    requests = {}
    seen_access = False
    for e in ledger:
        kind = e["event"]
        if kind == "profile":
            require(e["index"] == len(profiles), "profile order")
            profiles[e["index"]] = e
            totals["profiling"] += e["work"]
        elif kind == "commit":
            check_commit(folder, e, snap, totals)
            if e["reason"] == "search":
                require(e["snapshot"] == f"search-{searches:06d}", "search order")
                if not searches:
                    totals["first_start"] = snap["total"]
            if e["reason"] == "post_request":
                require(
                    quote
                    and quote["eligible"]
                    and e["accepted"]
                    and e["access"] == quote["id"]
                    and e["request"] == quote["request"],
                    "admission lineage",
                )
                totals["chart_extra"] = e["chart_below_offer"]
            previous, snap = snap, e
        elif kind in ROUTED:
            funds = s["route_work"] - totals["route_work"]
            cost = e["work"]
            fields(e, select(snap, "snapshot", "generation", "epoch"), "charge owner")
            if "candidate" in e:
                require(
                    profiles[e["candidate"]]["total"] == snap["total"], "owner price"
                )
            if kind == "route":
                fields(
                    e,
                    {
                        "previous_cost": last_cost,
                        "searches": searches,
                        "budget": funds,
                        "policy": route,
                        "id": searches,
                    },
                    "route schedule",
                )
            else:
                cap = (
                    s["access_work"]
                    if kind == "access"
                    else s["request_work"]
                    if kind in ("condition", "request")
                    else funds
                )
                fields(
                    e,
                    {"route": searches, "allowance": min(funds, cap)},
                    "per-call allowance",
                )
            if kind == "exchange":
                exact_exchange(folder, e, profiles, cache, stats)
            elif kind == "request":
                require(e["proof"] in proved, "unverified request premise")
                requests[e["id"]] = e
                if e["id"] == 0:
                    before = (
                        snap["source_sha256"],
                        snap["total"],
                        e.get("cut"),
                        e["total"],
                        e["actual_ua"],
                    )
            elif kind == "access":
                require(
                    not seen_access
                    and not searches
                    and e["request"] == 0
                    and 0 in requests
                    and e["stage"] == "request",
                    "request-only quote",
                )
                fields(e, {"lower_bound": lo, "upper_bound": hi}, "quote bounds")
                seen_access = True
                quote = e
                if e["complete"]:
                    a0, a1, a2 = e["curve"]
                    totals.update(single_gain=a0 - a1, pair_extra=a1 - a2)
                    if e["eligible"]:
                        totals["post_gain"] = e["incumbent"] - e["total"]
            totals["route_work"] += cost
            round_spend += cost
        elif kind == "search":
            fields(
                e,
                {
                    "dir": snap["snapshot"],
                    "epoch": snap["epoch"],
                    "generation": snap["generation"],
                    "total": snap["total"],
                    "start_total": previous["total"],
                    "improved": snap["total"] < previous["total"],
                    "seed": s["seed"] + searches,
                    "exact": True,
                },
                "search schedule",
            )
            if e["guided"]:
                require(
                    e["guide_proof"] == guide and proved[guide]["guided"], "stale guide"
                )
            inner = read(folder / e["dir"] / "RESULT.json")
            require(inner["wall_ns"] <= e["elapsed_ns"], "nested search time")
            totals["search_ns"] += e["elapsed_ns"]
            searches += 1
            last_cost, round_spend = round_spend, 0
        elif kind in ("proof", "proof_skip"):
            owner = e["candidate"]
            require(profiles[owner]["total"] == snap["total"], "proof owner")
            verify_cycle(
                folder, e, profile_path(folder, profiles, owner), s, bill, totals
            )
            guide = None
            if kind == "proof_skip":
                continue
            fields(e, select(snap, "snapshot", "generation", "epoch"), "proof schedule")
            if e["reason"] == "post_request":
                require(
                    e["access"] == quote["id"]
                    and e["request"] == quote["request"]
                    and snap["reason"] == "post_request",
                    "post proof lineage",
                )
            if "previous_snapshot" in e:
                fields(e, {"previous_snapshot": previous["snapshot"]}, "prior snapshot")
            a, b = lo, hi
            if e["verified"]:
                proved[e["dir"]] = e
                if e["guided"]:
                    guide = e["dir"]
                if e["lower_bound"] is not None:
                    lo = max(lo or 0, e["lower_bound"])
                if e["upper_bound"] is not None:
                    hi = min(
                        hi if hi is not None else e["upper_bound"], e["upper_bound"]
                    )
            fields(
                e,
                {
                    "lower_gain": 0 if a is None else lo - a,
                    "upper_gain": 0 if b is None else b - hi,
                },
                "proof gains",
            )
    require(before, "missing request")
    require(bool(access) == seen_access, "missing intervention point")
    if quote and quote["eligible"]:
        require(
            totals["first_start"] == quote["total"] - totals["chart_extra"],
            "repair start",
        )
    require(
        searches == s["rounds"] == result["searches"]
        and result["attempts"] == totals["attempts"],
        "rounds",
    )
    fields(
        result,
        {
            "profile_work": totals["profiling"] + totals["snapshot_bytes"],
            "proofs": list(proved),
            "route_work": totals["route_work"],
            "lower_bound": lo,
            "upper_bound": hi,
            "gap": hi - lo,
        },
        "whole-run totals",
    )
    if not lock["pilot"]:
        fields(
            result,
            {
                k: bill[k]
                for k in ("fresh_proof_work", "fresh_verify_work", "proof_skips")
            },
            "fresh totals",
        )
    for receipt, e in zip(replay["evidence"], proved.values(), strict=True):
        fields(
            receipt,
            select(e, "dir", "snapshot", "lower_bound", "upper_bound"),
            "replay sequence",
        )
    literal = result["best_checked"]["TOTAL"]
    require(
        lo <= literal == snap["total"] == min(p["total"] for p in profiles.values()),
        "literal endpoint",
    )
    measured = sum(
        totals[k]
        for k in ("production_ns", "verification_ns", "guidance_ns", "search_ns")
    )
    require(0 < measured <= result["wall_ns"] <= solve["wall_ns"], "overlapping timers")
    totals.update(bill)
    totals.update(
        select(result, "profile_work", "wall_ns", "price_work", "recovery_work")
    )
    totals.update(select(snap, *SESSION))
    totals.update(stats)
    totals.update(
        residual_ns=result["wall_ns"] - measured,
        solve_ns=solve["wall_ns"],
        replay_ns=external["wall_ns"],
    )
    totals["whole_work"] = sum(
        totals[k]
        for k in (
            "profile_work",
            "fresh_proof_work",
            "fresh_verify_work",
            "route_work",
            "recovery_work",
            "price_work",
            *SESSION,
        )
    )
    return (
        before,
        quote,
        {
            "case": folder.parent.name,
            "arm": mode,
            "literal": literal,
            "lower": lo,
            "upper": hi,
            "unsealed": int(literal != hi),
            **totals,
        },
    )


def cohort(folder, lock):
    """Compare matched controls up to the first point they may legitimately differ."""
    cache = {}
    controls = {}
    quotes = {}
    for mode in lock["arms"]:
        try:
            prefix, q, metrics = inspect(folder / mode, lock, cache)
            if not mode.startswith("obligation"):
                family = mode.split("-")[0]
                require(
                    prefix == controls.setdefault(family, prefix),
                    "control divergence before request",
                )
                if q:
                    record = select(
                        q,
                        "incumbent",
                        "snapshot",
                        "generation",
                        "epoch",
                        "curve",
                        "marks",
                        "roots",
                    )
                    require(
                        record == quotes.setdefault(family, record),
                        "matched quote changed",
                    )
            yield metrics
        except Exception as exc:
            raise RuntimeError(f"{folder.name}/{mode}: {exc}") from exc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument(
        "--available", action="store_true", help="only complete case blocks"
    )
    args = parser.parse_args()
    plan = args.study / "PLAN.json"
    lock = read(plan)
    rows = []
    for case in lock["cases"]:
        folder = args.study / "runs" / case
        if args.available and not all(
            (folder / a / "replay.json").exists() for a in lock["arms"]
        ):
            continue
        rows.extend(cohort(folder, lock))
        print(case, len(rows), flush=True)
    require(rows, "no cases")
    args.out.mkdir(exist_ok=False)
    cols = sorted(set().union(*(row.keys() for row in rows)) - {"case", "arm"})
    table = args.out / "audit.tsv"
    with table.open("x") as f:
        writer = csv.DictWriter(
            f, ["case", "arm", *cols], delimiter="\t", restval=0, lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)
    summary = {
        "plan": digest(plan),
        "audit": digest(table),
        "oracle": digest(Path(__file__)),
        "cases": len(rows) // len(lock["arms"]),
        "planned": len(lock["cases"]),
        "sums": {k: sum(r.get(k, 0) for r in rows) for k in cols},
    }
    (args.out / "SUMMARY.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
