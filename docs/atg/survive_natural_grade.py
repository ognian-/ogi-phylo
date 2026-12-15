"""Audit proof discovery in natural and previously observed generated cohorts.

This grader checks stored independent replay outputs. Use survive_natural.py to
launch new solves and replays. Only the two live-verified endpoints contribute
to each bracket. Post-hoc matched-receipt subsets are descriptive.
"""

import argparse
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

import frontier_natural as base
import survive_natural as study

require = base.require
read = base.read


def check_plan(folder):
    config = read(folder / "PLAN.json")
    expected = study.plan(
        folder, Path(config["install"]), Path(config["legacy"]), config["cpus"]
    )
    for k, t in expected["tasks"].items():
        for phase in ("replay", "legacy"):
            t[phase][0] = config["tasks"][k][phase][0]
    # The archived reader can also use its local byte-identical helper.
    if str(Path(base.__file__)) not in config["pins"]:
        (old,) = [
            name for name in config["pins"] if Path(name).name == "frontier_natural.py"
        ]
        expected["pins"][old] = expected["pins"].pop(str(Path(base.__file__)))
    require(config == expected, "plan or input changed")
    return config


def check_run(folder, task):
    for phase in ("solve", "replay", "legacy"):
        meta = read(folder / (phase + ".json"))
        require(meta["returncode"] in ((0, 3) if phase == "solve" else (0,)), meta)
        require(
            meta["argv"]
            == [
                "taskset",
                "-c",
                str(task["cpu"]),
                "timeout",
                "-k",
                "5",
                "480",
                *task[phase],
            ],
            meta,
        )
    r = read(folder / "run/RESULT.json")
    rp = read(folder / "replay.stdout")
    require(rp == read(folder / "legacy.stdout"), folder)
    require(
        rp["scope"] == "all_topologies"
        and rp["scoring"] == "unit_free_internal_fixed_reference_ua",
        folder,
    )
    require(rp["source_file_sha256"] == base.pin(Path(task["solve"][4])), folder)
    fields = (
        "status",
        "lower_bound",
        "upper_bound",
        "gap",
        "observations_sha256",
        "reference_sha256",
        "globally_optimal",
        "grammar",
    )
    require(all(rp[k] == r[k] for k in fields), folder)
    require(
        all(
            rp["best_checked"][k] == r["best_checked"][k]
            for k in ("literal_sha256", "TOTAL", "actual_UA")
        ),
        folder,
    )
    require(
        r["proofs"] == [p["dir"] for p in rp["evidence"]]
        and rp["proofs"] == len(r["proofs"]),
        folder,
    )
    require(r["settings"]["shared_grammar"], folder)
    for k in (
        "rounds",
        "slice_jobs",
        "seed",
        "proof_work",
        "proof_total_work",
        "verify_total_work",
    ):
        flag = "--" + k.replace("_", "-")
        require(
            r["settings"][k] == int(task["solve"][task["solve"].index(flag) + 1]),
            (folder, k),
        )
    for k in (
        "proof_reserve",
        "proof_refresh",
        "proof_compact",
        "proof_keep_guide",
        "proof_refresh_guide",
        "proof_discover",
        "proof_discover_ordinary",
    ):
        require(
            r["settings"].get(k, False)
            == ("--" + k.replace("_", "-") in task["solve"]),
            (folder, k),
        )
    return r, rp


def receipt(run, e, profile, certs):
    dest = run / e["dir"]
    file = dest / "proof.txt"
    h = {}
    if file.exists():
        with file.open() as stream:
            h = base.fields(stream.readline())
    require(e["verified"] == (e["dir"] in certs), e)
    if e["verified"]:
        c = certs[e["dir"]]
        require(
            c["proof_sha256"] == base.pin(file)
            and c["source_file_sha256"] == base.pin(dest / "source.pb"),
            e,
        )
        require(c["witness_file_sha256"] == base.pin(dest / "witness.pb"), e)
        require(
            all(
                h[k] == profile[k] for k in ("observations_sha256", "reference_sha256")
            ),
            e,
        )
        require(
            all(int(h[k]) == e[k] == c[k] for k in ("lower_bound", "upper_bound")), e
        )
        # A diverse second witness can lose to its source chart. Bind both
        # the submitted witness pin and whichever upper actually prevailed.
        if h["incumbent"] == "source":
            require(
                h["source_total_available"] == "1"
                and int(h["source_total"]) == e["upper_bound"] <= profile["total"],
                e,
            )
            require(
                h["source_ua_available"] == "1"
                and int(h["source_actual_ua"]) == e["actual_ua"],
                e,
            )
        else:
            require(
                h["incumbent"] == "witness"
                and e["upper_bound"] == profile["total"]
                and e["actual_ua"] == profile["actual_ua"],
                e,
            )
        require(h["witness_sha256"] == profile["literal_sha256"], e)
        if e.get("refresh"):
            require(h["phase"] == "witness" and h["lower_phase"] == "intake", e)
        if e.get("compact_cover"):
            require(
                int(h["distinct_floor"]) + int(h["cover_floor"])
                == int(h["lower_bound"]),
                e,
            )
    else:
        require(e["lower_bound"] is None and e["upper_bound"] is None, e)
    return {
        "receipt_bytes": file.stat().st_size if file.exists() else 0,
        "phase": h.get("phase"),
        "leaves": h.get("leaves"),
        "active_sites": h.get("active_sites"),
        "multiblock_rows": h.get("multiblock_rows"),
        "incumbent": h.get("incumbent"),
        "header_limit": h.get("work_limit"),
        "lower_phase": h.get("lower_phase"),
        "limited_phase": h.get("limited_phase"),
        "multiblock_trials": h.get("multiblock_trials"),
        "multiblock_lower": h.get("multiblock_lower"),
        "weighted_lower": h.get("weighted_lower"),
        "structural_lower": h.get("structural_lower"),
        "header_work": h.get("work"),
    }


def audit_choices(tag, r, attempts, discoveries, tables):
    # Reconstruct the switch using the last successful full basis and the
    # discovery controls. The distance ordering itself is internal to native.
    if not discoveries:
        return
    settings = r["settings"]
    first = discoveries[0]
    best = r["best_checked"]
    require(
        attempts[-len(discoveries) :] == discoveries
        and first["before_U"] == best["TOTAL"],
        first,
    )
    basis = None
    for t in attempts[: -len(discoveries)]:
        if (
            t["verified"]
            and not t.get("refresh")
            and (basis is None or t["lower_gain"])
        ):
            basis = t
    require(basis is not None, first)
    require(
        first["after_search"] == r["searches"]
        and first["candidate"] == best["candidate"],
        first,
    )
    if int(basis["leaves"]) > 4096:
        method = "complement"
    elif not first["basis_blocks"]:
        method = "witness_blocks"
    elif basis["candidate"] == best["candidate"]:
        method = "support_blocks"
    else:
        method = "ordinary"
    methods = [method]
    if (
        method == "witness_blocks"
        and first["lower_gain"] == 0
        and basis["lower_phase"] != "blocks"
    ):
        methods.append("cover")
    else:
        methods.append(
            "witness_blocks"
            if method in ("support_blocks", "complement")
            else "support_blocks"
        )
    if tag["arm"] == "repeat":
        methods = ["ordinary", "ordinary"]
    for i, rec in enumerate(discoveries):
        require(
            rec["basis_blocks"] == first["basis_blocks"]
            and rec["discovery_method"] == methods[i],
            rec,
        )
        if i:
            require(first["verified"], rec)
        if tag["arm"] == "repeat" and i:
            require(rec["discovery_work"] <= 1 + rec["proof_allowance"] // 100, rec)
        else:
            require(
                rec["candidate"] == best["candidate"] and rec["discovery_work"] == 1,
                rec,
            )
        require(
            rec["proof_allowance"]
            == min(
                settings["proof_work"],
                settings["proof_total_work"] - rec["before_prod"],
            ),
            rec,
        )
        require(
            rec["verify_allowance"]
            == min(
                settings["verify_work"],
                settings["verify_total_work"] - rec["before_verify"],
            ),
            rec,
        )
    if len(discoveries) == 2:
        second = discoveries[1]
        tables["switches"].append(
            {
                **tag,
                "first": first["discovery_method"],
                "second": second["discovery_method"],
                "same_source": first["source"] == second["source"],
                "same_literal": first["literal"] == second["literal"],
                "same_net_cap": first["header_limit"] == second["header_limit"],
                "both_verified": first["verified"] and second["verified"],
                "L0": first["before_L"],
                "L1": first["lower_bound"],
                "L2": second["lower_bound"],
                "gain1": first["lower_gain"],
                "gain2": second["lower_gain"],
                "debit1": first["work"] + first["verify_work"],
                "debit2": second["work"] + second["verify_work"],
                "incumbent2": second["incumbent"],
            }
        )


def audit(folder, key, task, tables):
    dest = folder / "runs" / key
    r, rp = check_run(dest, task)
    run = dest / "run"
    settings = r["settings"]
    family, case, arm = key.split("/")
    tag = {"family": family, "case": case, "arm": arm}
    certs = {p["dir"]: p for p in rp["evidence"]}
    events = base.lines(run / "LEDGER.jsonl")
    counts = Counter(e["event"] for e in events)
    profiles = {}
    commits = []
    searches = []
    attempts = {}
    prod = verify = 0
    lo = hi = None
    for e in events:
        k = e["event"]
        if k == "profile":
            profiles[e["index"]] = e
        elif k == "commit":
            commits.append(e)
            tables["commits"].append({**tag, **e})
        elif k in ("proof", "proof_defer", "proof_skip"):
            profile = profiles[e["candidate"]]
            current = commits[-1]
            context = {
                **tag,
                "after_search": len(searches),
                "source": current["source_sha256"],
                "literal": profile["literal_sha256"],
                "price": profile["total"],
                "before_L": lo,
                "before_U": hi,
                "before_prod": prod,
                "before_verify": verify,
            }
            if k != "proof":
                tables["skips"].append({**context, **e})
                require(
                    (prod, verify) == (e["fresh_proof_work"], e["fresh_verify_work"]), e
                )
                continue
            require(
                e["snapshot"] == current["snapshot"] and e["dir"] not in attempts, e
            )
            detail = receipt(run, e, profile, certs)
            if e.get("refresh"):
                old = attempts[e["previous_lower_proof"]]
                require(
                    old["verified"]
                    and old["lower_bound"] == lo
                    and profile["total"] < hi,
                    e,
                )
            if e["reason"] == "discovery":
                require(
                    not e.get("refresh")
                    and lo is not None
                    and hi is not None
                    and lo < hi,
                    e,
                )
                require(e["discovery_work"] <= e["work"] and not e["guided"], e)
                require(
                    e["previous_lower_proof"] in certs
                    and certs[e["previous_lower_proof"]]["lower_bound"] == lo,
                    e,
                )
                require(
                    arm in ("repeat", "discover")
                    and (arm != "repeat" or e["discovery_method"] == "ordinary"),
                    e,
                )
                if detail["header_work"] is not None:
                    require(
                        int(detail["header_work"]) + e["discovery_work"] == e["work"], e
                    )
                    require(
                        int(detail["header_limit"]) + e["discovery_work"]
                        == e["proof_allowance"],
                        e,
                    )

            require(e["work"] <= e["proof_allowance"] <= settings["proof_work"], e)
            require(
                e["guide_work"] <= e["guide_allowance"]
                and e["verify_work"] <= e["verify_allowance"],
                e,
            )
            prod += e["work"] + e["guide_work"]
            verify += e["verify_work"]
            require(
                (prod, verify) == (e["fresh_proof_work"], e["fresh_verify_work"]), e
            )
            if e["verified"]:
                lo = max(lo if lo is not None else 0, e["lower_bound"])
                hi = min(hi if hi is not None else e["upper_bound"], e["upper_bound"])
            require(
                e["upper_gain"]
                == (context["before_U"] - hi if context["before_U"] is not None else 0),
                e,
            )
            require(
                e["lower_gain"]
                == (lo - context["before_L"] if context["before_L"] is not None else 0),
                e,
            )
            row = {**context, **e, **detail, "L": lo, "U": hi}
            attempts[e["dir"]] = row
            tables["attempts"].append(row)
        elif k == "search":
            snap = commits[-1]
            require(
                e["dir"] == snap["snapshot"]
                and e["generation"] == snap["generation"]
                and e["total"] == snap["total"],
                e,
            )
            require(e["seed"] == settings["seed"] + len(searches), e)
            guide = attempts.get(e.get("guide_proof"), {})
            require(e["guided"] == guide.get("guided", False), e)
            search = {
                **tag,
                "round": len(searches) + 1,
                **e,
                "source": snap["source_sha256"],
                "witness": snap["witness_sha256"],
                "L": lo,
                "U": hi,
                "method": guide.get("guide_method"),
                "positive_sites": guide.get("positive_sites"),
            }
            searches.append(search)
            tables["searches"].append(search)
        elif "discover" in k:
            tables["decisions"].append({**tag, "after_search": len(searches), **e})
    require((lo, hi) == (r["lower_bound"], r["upper_bound"]), key)
    require(r["proofs"] == [k for k, v in attempts.items() if v["verified"]], key)
    require(
        len(searches) == r["searches"] and len(commits) == rp["grammar_commits"], key
    )
    require((prod, verify) == (r["fresh_proof_work"], r["fresh_verify_work"]), key)
    require(
        prod <= settings["proof_total_work"]
        and verify <= settings["verify_total_work"],
        key,
    )
    require(
        (len(attempts), counts["proof_skip"], counts["proof_defer"])
        == (r["attempts"], r["proof_skips"], r.get("proof_deferrals", 0)),
        key,
    )
    if lo is not None:
        require(attempts[r["lower_proof"]]["lower_bound"] == lo, key)
    if hi is not None:
        require(attempts[r["upper_proof"]]["upper_bound"] == hi, key)
    a = list(attempts.values())
    discoveries = [t for t in a if t["reason"] == "discovery"]
    accepted = sum(t["verified"] for t in discoveries)
    gain = sum(t["lower_gain"] for t in discoveries)
    selection = sum(t["discovery_work"] for t in discoveries)
    require(
        (len(discoveries), accepted, gain, selection)
        == tuple(
            r.get(k, 0)
            for k in (
                "proof_discoveries",
                "verified_discoveries",
                "discovery_gain",
                "discovery_work",
            )
        ),
        key,
    )
    require(len(discoveries) <= 2, key)
    discovery_prod = sum(t["work"] + t["guide_work"] for t in discoveries)
    discovery_verify = sum(t["verify_work"] for t in discoveries)
    audit_choices(tag, r, a, discoveries, tables)
    checked = r["best_checked"]
    row = {
        **tag,
        "status": r["status"],
        "stop": r["stop"],
        "initial_L": a[0]["lower_bound"],
        "initial_U": a[0]["upper_bound"],
        "L": lo,
        "U": hi,
        "gap": r["gap"],
        "checked": checked["TOTAL"],
        "lag": hi - checked["TOTAL"] if hi is not None else None,
        "attempts": len(a),
        "verified": len(certs),
        "refreshes": r.get("proof_refreshes", 0),
        "verified_refreshes": r.get("verified_refreshes", 0),
        "compact": sum(t.get("compact_cover", False) for t in a),
        "discoveries": len(discoveries),
        "verified_discoveries": accepted,
        "gain": gain,
        "other_gain": sum(t["lower_gain"] for t in a) - gain,
        "selection": selection,
        "discovery_prod": discovery_prod,
        "discovery_verify": discovery_verify,
        "discovery_total": discovery_prod + discovery_verify,
        "proof_work": prod,
        "verify_work": verify,
        "proof_plus_verify": prod + verify,
        "guide_work": sum(t["guide_work"] for t in a),
        "prod_left": settings["proof_total_work"] - prod,
        "verify_left": settings["verify_total_work"] - verify,
        "requests": r["requests"],
        "searches": len(searches),
        "guided_searches": sum(t["guided"] for t in searches),
        "skips": counts["proof_skip"],
        "defer": counts["proof_defer"],
        "route_work": r.get("route_work", 0),
        "access_work": r.get("access_work", 0),
        "request_work": r["request_work"],
        "conditional_work": r["conditional_work"],
        "profile_work": r["profile_work"],
        "cpu_s": read(dest / "solve.json")["cpu_s"],
        "wall_ns": read(dest / "solve.json")["wall_ns"],
        "replay_cpu_s": read(dest / "replay.json")["cpu_s"],
        "legacy_cpu_s": read(dest / "legacy.json")["cpu_s"],
        "lower_proof": r.get("lower_proof"),
        "upper_proof": r.get("upper_proof"),
        "first_hash": commits[0]["source_sha256"],
        "source": commits[-1]["source_sha256"],
        "literal": checked["literal_sha256"],
    }
    tables["summary"].append(row)
    return row, searches, discoveries


def compare(before, after, matches):
    a, x, m = before
    b, y, n = after
    require(
        a["case"] == b["case"]
        and a["family"] == b["family"]
        and a["first_hash"] == b["first_hash"],
        b,
    )

    def first(k):
        return next(
            (v["round"] for v, w in zip(x, y, strict=False) if v[k] != w[k]), None
        )

    compare_fields = (
        "L",
        "U",
        "gap",
        "checked",
        "lag",
        "proof_work",
        "verify_work",
        "proof_plus_verify",
        "selection",
        "cpu_s",
        "route_work",
        "access_work",
        "guided_searches",
        "requests",
    )
    delta = {
        k + "_delta": b[k] - a[k] if None not in (b[k], a[k]) else None
        for k in compare_fields
    }
    if delta["gap_delta"] is not None:
        require(
            delta["gap_delta"]
            == delta["checked_delta"] + delta["lag_delta"] - delta["L_delta"],
            delta,
        )
    if a["arm"] == "repeat" and b["arm"] == "discover":
        for i, (p, q) in enumerate(zip(m, n, strict=False)):
            matched = all(
                p[k] == q[k] for k in ("source", "literal", "before_L", "before_U")
            )
            matches.append(
                {
                    "family": a["family"],
                    "case": a["case"],
                    "attempt": i + 1,
                    "matched": matched,
                    "same_source": p["source"] == q["source"],
                    "same_literal": p["literal"] == q["literal"],
                    "method": q["discovery_method"],
                    "repeat_verified": p["verified"],
                    "discover_verified": q["verified"],
                    "repeat_L": p["before_L"],
                    "discover_L": q["before_L"],
                    "repeat_receipt_L": p["lower_bound"],
                    "discover_receipt_L": q["lower_bound"],
                    "repeat_gain": p["lower_gain"],
                    "discover_gain": q["lower_gain"],
                    "repeat_spend": p["work"] + p["guide_work"] + p["verify_work"],
                    "discover_spend": q["work"] + q["guide_work"] + q["verify_work"],
                }
            )
    return {
        "family": a["family"],
        "case": a["case"],
        "before": a["arm"],
        "after": b["arm"],
        **delta,
        "same_first_L": a["initial_L"] == b["initial_L"],
        "first_method_diff": first("method"),
        "first_total_diff": first("total"),
        "first_source_diff": first("source"),
        "first_witness_diff": first("witness"),
        "same_final_source": a["source"] == b["source"],
        "same_final_literal": a["literal"] == b["literal"],
    }


def summarize(tables):
    for family in dict.fromkeys(t["family"] for t in tables["summary"]):
        rows = [r for r in tables["summary"] if r["family"] == family]
        for arm in study.ARMS:
            samples = [r for r in rows if r["arm"] == arm]
            keys = (
                "attempts",
                "verified",
                "refreshes",
                "verified_refreshes",
                "discoveries",
                "verified_discoveries",
                "gain",
                "other_gain",
                "selection",
                "discovery_prod",
                "discovery_verify",
                "discovery_total",
                "proof_work",
                "verify_work",
                "proof_plus_verify",
                "guided_searches",
                "requests",
                "cpu_s",
                "replay_cpu_s",
                "legacy_cpu_s",
            )
            tables["totals"].append(
                {
                    "family": family,
                    "arm": arm,
                    "n": len(samples),
                    "resolved": sum(
                        r["L"] is not None and r["U"] is not None for r in samples
                    ),
                    "active": sum(r["discoveries"] > 0 for r in samples),
                    "raised": sum(r["gain"] > 0 for r in samples),
                    **{k: sum(r[k] for r in samples) for k in keys},
                }
            )
    for method in dict.fromkeys(
        r["discovery_method"] for r in tables["attempts"] if r["reason"] == "discovery"
    ):
        for family in ("natural", "generated"):
            samples = [
                r
                for r in tables["attempts"]
                if r["reason"] == "discovery"
                and r["discovery_method"] == method
                and (r["family"] in study.GENERATED) == (family == "generated")
            ]
            if not samples:
                continue
            tables["methods"].append(
                {
                    "cohort": family,
                    "method": method,
                    "attempts": len(samples),
                    "verified": sum(r["verified"] for r in samples),
                    "raised": sum(r["lower_gain"] > 0 for r in samples),
                    "gain": sum(r["lower_gain"] for r in samples),
                    "selection": sum(r["discovery_work"] for r in samples),
                    "proof_work": sum(r["work"] + r["guide_work"] for r in samples),
                    "verify_work": sum(r["verify_work"] for r in samples),
                }
            )
    for before, after in combinations(study.ARMS, 2):
        pairs = [
            r for r in tables["paired"] if r["before"] == before and r["after"] == after
        ]
        for cohort in ("series", "generated", "compact", "high"):
            samples = [
                r
                for r in pairs
                if r["family"] == cohort
                or (cohort == "generated" and r["family"] in study.GENERATED)
            ]
            resolved = [r for r in samples if r["gap_delta"] is not None]
            groups = defaultdict(list)
            for x in resolved:
                groups[x["case"]].append(x)
            totals = {
                "cohort": cohort,
                "before": before,
                "after": after,
                "pairs": len(samples),
                "resolved": len(resolved),
                "founders": len(groups),
                "first_L_diff": sum(not r["same_first_L"] for r in samples),
                "source_diff": sum(not r["same_final_source"] for r in samples),
                "proof_plus_verify_delta": sum(
                    r["proof_plus_verify_delta"] for r in samples
                ),
            }
            for key, sign in (("L", 1), ("U", -1), ("gap", -1), ("checked", -1)):
                values = [
                    sum(sign * v[key + "_delta"] for v in group)
                    for group in groups.values()
                ]
                totals.update(
                    {
                        key + "_better": sum(v > 0 for v in values),
                        key + "_same": values.count(0),
                        key + "_worse": sum(v < 0 for v in values),
                        key + "_improvement": sum(values),
                    }
                )
            tables["contrasts"].append(totals)


def prefix_analysis(tables):
    # These are observed completion thresholds. Truncating a replay confers
    # no additional credit and we do not simulate rerunning at a smaller cap.
    rows = {(r["family"], r["case"], r["arm"]): r for r in tables["summary"]}
    proofs = defaultdict(list)
    for r in tables["attempts"]:
        if r["reason"] == "discovery":
            proofs[r["family"], r["case"], r["arm"]].append(r)
    for group in ("series", "generated", "compact", "high"):
        cohort = []
        for family, case in study.scenarios():
            if family != group and not (
                group == "generated" and family in study.GENERATED
            ):
                continue
            base_row = rows[family, case, "refresh"]
            if base_row["gap"] is None:
                continue
            schedules = {}
            for arm in ("repeat", "discover"):
                trial = rows[family, case, arm]
                receipts = proofs[family, case, arm]
                start = receipts[0]["before_L"] if receipts else trial["L"]
                start_U = receipts[0]["before_U"] if receipts else trial["U"]
                require(
                    (start, start_U, trial["source"], trial["literal"])
                    == (
                        base_row["L"],
                        base_row["U"],
                        base_row["source"],
                        base_row["literal"],
                    ),
                    (family, case, arm),
                )
                schedules[arm] = receipts
            cohort.append((case, schedules))
        for cap in (
            5_000_000,
            10_000_000,
            15_000_000,
            20_000_000,
            30_000_000,
            50_000_000,
            100_000_000,
        ):
            for arm in ("repeat", "discover"):
                gains = Counter()
                num = spent = partial = 0
                for case, schedules in cohort:
                    debit = 0
                    gains[case] += 0
                    for t in schedules[arm]:
                        debit += t["work"] + t["guide_work"] + t["verify_work"]
                        if debit > cap:
                            partial += 1
                            break
                        num += 1
                        gains[case] += t["lower_gain"]
                    spent += min(debit, cap)
                tables["prefix"].append(
                    {
                        "cohort": group,
                        "cap_per_slate": cap,
                        "arm": arm,
                        "slates": len(cohort),
                        "founders": len(gains),
                        "attempts_within_cap": num,
                        "clipped": partial,
                        "spend_including_partial": spent,
                        "founders_raised": sum(v > 0 for v in gains.values()),
                        "gain": sum(gains.values()),
                    }
                )


def grade(folder):
    config = check_plan(folder)
    tables = defaultdict(list)
    for family, case in study.scenarios():
        rows = {}
        for arm in study.ARMS:
            key = f"{family}/{case}/{arm}"
            rows[arm] = audit(folder, key, config["tasks"][key], tables)
        for before, after in combinations(study.ARMS, 2):
            tables["paired"].append(
                compare(rows[before], rows[after], tables["matched"])
            )
    summarize(tables)
    prefix_analysis(tables)
    for name, rows in tables.items():
        if rows:
            base.table(folder / (name + ".tsv"), rows)
    print(
        "runs",
        len(tables["summary"]),
        "replayed twice, receipts",
        sum(r["verified"] for r in tables["summary"]),
        "discovery attempts",
        sum(r["discoveries"] for r in tables["summary"]),
        "verified",
        sum(r["verified_discoveries"] for r in tables["summary"]),
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    grade(parser.parse_args().folder.resolve())
