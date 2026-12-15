"""Audit proof origins, guide consumers and paired native intervals for realize_reguide."""

from collections import Counter, defaultdict
from pathlib import Path

import frontier_natural as base

require = base.require


def checked(folder, task):
    r, audit = base.check_run(folder, task)
    old = base.read(folder / "legacy.json")
    require(
        old["returncode"] == 0 and base.read(folder / "legacy.stdout") == audit, folder
    )
    require(
        old["argv"]
        == [
            "taskset",
            "-c",
            str(task["cpu"]),
            "timeout",
            "-k",
            "5",
            "480",
            *task["legacy"],
        ],
        folder,
    )
    require(audit["scope"] == "all_topologies", folder)
    return r, {z["dir"]: z for z in audit["evidence"]}


def slice_row(run, e, proofs, commit):
    path = run / e["dir"]
    settings = base.read(path / "RESULT.json")["settings"]
    guide = proofs[e["guide_proof"]] if e["guided"] else {}
    require((settings.get("guide_sites", 0) > 0) == e["guided"], e)
    require(
        commit["snapshot"] == e["dir"] and e["total"] == commit["total"] and e["exact"],
        e,
    )
    if guide:
        require(
            guide["verified"]
            and guide["guided"]
            and guide["upper_bound"] == e["start_total"],
            e,
        )
    jobs = [
        j for j in base.lines(path / "LEDGER.jsonl") if j["event"] == "enrichment-job"
    ]
    require(len(jobs) == 1, path)
    job = jobs[0]
    fields = (
        "kind",
        "depth",
        "work",
        "carrier",
        "method",
        "path_nominated",
        "first_path_site",
        "first_path_priority",
        "offered_TOTAL",
        "guide_sites",
        "guided_paths",
        "guided_seeds",
        "guided_targets",
        "moved_targets",
        "attempted_targets",
    )
    active = any(
        job.get(k, 0) for k in ("guided_paths", "guided_seeds", "guided_targets")
    )
    require(
        not active or (e["guided"] and job["guide_sites"] == settings["guide_sites"]), e
    )
    return {
        **e,
        "source": commit["source_sha256"],
        "witness": commit["witness_sha256"],
        "guide_method": guide.get("guide_method"),
        "reguided": guide.get("refreshed_guide", False),
        "positive_use": active,
        **{k: job.get(k) for k in fields},
    }


def check_attempt(run, e, certs, proofs, profile, commit, lo, hi, enabled):
    path = run / e["dir"]
    require(e["dir"] not in proofs and (e["dir"] in certs) == e["verified"], e)
    require(
        e["snapshot"] == commit["snapshot"] and e["generation"] == commit["generation"],
        e,
    )
    if e["refresh"]:
        owner = proofs[e["previous_lower_proof"]]
        require(owner["verified"] and owner["lower_bound"] == lo and lo is not None, e)
        require(hi is None or profile["total"] < hi, e)
        require(not e["grammar_work"] and not (path / "grammar.jsonl").exists(), e)
    if enabled:
        require(e["guide_cache_work"] <= e["guide_work"], e)
        if e["guide_cached"]:
            require(
                not e["refresh"]
                and e["verified"]
                and e["guide_method"] == "structure"
                and e["guide_cache_work"] > 0
                and e["guide_cache_bytes"] > 0,
                e,
            )
        if e["refreshed_guide"]:
            origin = proofs[e["guide_origin"]]
            require(origin["guide_cached"] and origin["verified"] and e["refresh"], e)
            require(
                e["guided"]
                and e["guide_method"] == "structure"
                and e["groups"] == origin["groups"]
                and e["guide_cache_bytes"] == origin["guide_cache_bytes"]
                and e["guide_work"] > 0,
                e,
            )
        else:
            require("guide_origin" not in e, e)
    else:
        require(not e.get("refreshed_guide") and not e.get("guide_cached"), e)
    if not e["verified"]:
        require(
            not e["guided"] and e["lower_bound"] is None and e["upper_bound"] is None, e
        )
        return lo, hi
    c = certs[e["dir"]]
    require(c["source_file_sha256"] == commit["source_sha256"], e)
    require(c["witness_file_sha256"] == base.pin(path / "witness.pb"), e)
    require(c["proof_sha256"] == base.pin(path / "proof.txt"), e)
    with (path / "proof.txt").open() as stream:
        h = base.fields(next(stream))
    for k in ("observations_sha256", "reference_sha256"):
        require(profile[k] == h[k], e)
    for k in ("lower_bound", "upper_bound"):
        require(int(h[k]) == c[k] == e[k], e)
    require(
        e["upper_bound"] == profile["total"] and e["actual_ua"] == profile["actual_ua"],
        e,
    )
    if e["refresh"]:
        require(e["guided"] == e.get("refreshed_guide", False), e)
        require(
            h["witness_sha256"] == profile["literal_sha256"]
            and h["proof_version"] == "2",
            e,
        )
        require(h["lower_bound"] == h["distinct_floor"], e)
        require(
            all(
                h[k] == "0"
                for k in (
                    "stage_rows",
                    "structural_rows",
                    "weight_rows",
                    "structural_clause_rows",
                    "reprice_rows",
                    "pair_count",
                    "chart_work",
                    "cover_floor",
                )
            ),
            e,
        )
    return max(lo or 0, e["lower_bound"]), min(
        hi if hi is not None else e["upper_bound"], e["upper_bound"]
    )


def audit(folder, task, pair, arm, tables):
    out, certs = checked(folder, task)
    settings = out["settings"]
    enabled = arm == "reguide"
    require(
        settings.get("proof_refresh_guide", False) == enabled
        and settings["proof_refresh"],
        pair,
    )
    tag = {"pair": pair, "arm": arm, "seed": settings["seed"]}
    group = task["original"].split("/")[0]
    require(settings["seed"] == task.get("seed", base.SEED), tag)
    require(
        settings["proof_work"] == (60_000_000 if group == "wide" else base.PROOF), tag
    )
    require(
        settings["proof_total_work"]
        == (190_000_000 if group == "wide" else base.TOTAL),
        tag,
    )
    require(settings["verify_total_work"] == base.VERIFY, tag)
    require(settings["rounds"] == base.ROUNDS and settings["shared_grammar"], tag)
    for k in ("proof_keep_guide", "proof_compact"):
        require(
            settings.get(k, False) == ("--" + k.replace("_", "-") in task["solve"]), tag
        )
    run = folder / "run"
    lo = hi = None
    profiles = {}
    commits = []
    proofs = {}
    search = []
    requests = []
    prod = ver = boosts = 0
    for e in base.lines(run / "LEDGER.jsonl"):
        kind = e["event"]
        if kind == "profile":
            require(
                all(
                    e[k] == out[k] for k in ("observations_sha256", "reference_sha256")
                ),
                e,
            )
            profiles[e["index"]] = e
        elif kind == "commit":
            commits.append(e)
        elif kind == "proof":
            before = (lo, hi)
            profile = profiles[e["candidate"]]
            lo, hi = check_attempt(
                run, e, certs, proofs, profile, commits[-1], lo, hi, enabled
            )
            require(
                e["work"]
                <= e["proof_allowance"]
                == min(settings["proof_work"], settings["proof_total_work"] - prod),
                e,
            )
            require(
                e["verify_work"]
                <= e["verify_allowance"]
                == min(settings["verify_work"], settings["verify_total_work"] - ver),
                e,
            )
            require(
                e["guide_work"]
                <= e["guide_allowance"]
                <= settings["proof_total_work"] - prod - e["work"],
                e,
            )
            prod += e["work"] + e["guide_work"]
            ver += e["verify_work"]
            require((prod, ver) == (e["fresh_proof_work"], e["fresh_verify_work"]), e)
            proofs[e["dir"]] = e
            tables["attempts"].append(
                {
                    **tag,
                    "after": len(search),
                    "literal": profile["literal_sha256"],
                    "source": commits[-1]["source_sha256"],
                    "previous_L": before[0],
                    "previous_U": before[1],
                    **e,
                }
            )
        elif kind == "search":
            item = slice_row(run, e, proofs, commits[-1])
            require(e["seed"] == settings["seed"] + len(search), e)
            search.append(item)
            tables["slices"].append({**tag, "round": len(search), **item})
        elif kind == "request":
            requests.append(
                (e["status"], e.get("site"), e.get("other_site"), e.get("total"))
            )
        elif kind == "condition":
            boosts += e["boosted"]
    require(len(search) == base.ROUNDS and len(proofs) == out["attempts"], tag)
    require((lo, hi) == (out["lower_bound"], out["upper_bound"]), tag)
    require((prod, ver) == (out["fresh_proof_work"], out["fresh_verify_work"]), tag)
    require(out["proofs"] == [name for name, e in proofs.items() if e["verified"]], tag)
    a = list(proofs.values())
    refreshed = [p for p in a if p["refresh"]]
    got = [p for p in refreshed if p.get("refreshed_guide", False)]
    require(
        len(refreshed) == out["proof_refreshes"]
        and sum(p["verified"] for p in refreshed) == out["verified_refreshes"]
        and len(got) == out.get("refreshed_guides", 0),
        tag,
    )
    offered = [s for s in search if s["reguided"]]
    used = [s for s in offered if s["positive_use"]]
    checked_tree = out["best_checked"]
    row = {
        **tag,
        "L": lo,
        "U": hi,
        "gap": out["gap"],
        "checked": checked_tree["TOTAL"],
        "ua": checked_tree["actual_UA"],
        "first_method": a[0]["guide_method"],
        "cached": sum(p.get("guide_cached", False) for p in a),
        "refreshes": len(refreshed),
        "verified": out["verified_refreshes"],
        "repriced": len(got),
        "guided": sum(s["guided"] for s in search),
        "using": sum(s["positive_use"] for s in search),
        "repriced_slices": len(offered),
        "repriced_uses": len(used),
        "repriced_paths": sum(s["guided_paths"] or 0 for s in used),
        "repriced_seeds": sum(s["guided_seeds"] or 0 for s in used),
        "repriced_targets": sum(s["guided_targets"] or 0 for s in used),
        "moved_targets": sum(s["moved_targets"] or 0 for s in used),
        "requests": len(requests),
        "boosts": boosts,
        "production": prod,
        "verification": ver,
        "combined": prod + ver,
        "guidance": sum(p["guide_work"] for p in a),
        "reprice_work": sum(p["guide_work"] for p in refreshed),
        "cache_work": sum(p.get("guide_cache_work", 0) for p in a),
        "cache_bytes": max(p.get("guide_cache_bytes", 0) for p in a),
        "request_work": out["request_work"],
        "conditional_work": out["conditional_work"],
        "job_work": sum(s["work"] for s in search),
        "first": commits[0]["source_sha256"],
        "source": commits[-1]["source_sha256"],
        "literal": checked_tree["literal_sha256"],
        "cpu_s": base.read(folder / "solve.json")["cpu_s"],
    }
    tables["summary"].append(row)
    return row, search, requests


def compare(x, y):
    a, s, p = x
    b, t, q = y
    require(
        a["pair"] == b["pair"] and a["seed"] == b["seed"] and a["first"] == b["first"],
        b,
    )

    def first(k):
        return next(
            (
                i
                for i, (l, r) in enumerate(zip(s, t, strict=True), start=1)
                if l[k] != r[k]
            ),
            None,
        )

    out = {
        "pair": a["pair"],
        "before": a["arm"],
        "after": b["arm"],
        "seed": a["seed"],
        "before_checked": a["checked"],
        "after_checked": b["checked"],
        "before_U": a["U"],
        "after_U": b["U"],
        "same_requests": p == q,
        "same_final_source": a["source"] == b["source"],
        "same_final_literal": a["literal"] == b["literal"],
    }
    for k in (
        "guided",
        "positive_use",
        "total",
        "source",
        "witness",
        "kind",
        "method",
        "carrier",
    ):
        out["first_" + k + "_diff"] = first(k)
    for k in (
        "checked",
        "U",
        "L",
        "gap",
        "combined",
        "production",
        "verification",
        "guidance",
        "request_work",
        "conditional_work",
        "job_work",
        "guided",
        "using",
        "requests",
        "boosts",
    ):
        out[k + "_delta"] = b[k] - a[k] if None not in (a[k], b[k]) else None
    return out


def grade(folder, config, pairs):
    tables = defaultdict(list)
    prior = Path(config["prior"])
    old = base.read(prior / "PLAN.json")
    d10 = {}
    for pair, key, _, seed in pairs:
        outcomes = []
        for arm in ("refresh", "reguide"):
            name = pair + "/" + arm
            outcomes.append(
                audit(folder / "runs" / name, config["tasks"][name], pair, arm, tables)
            )
        row = compare(*outcomes)
        tables["paired"].append(row)
        if key == "main/d10/refresh":
            for run, series, requests in outcomes:
                signature = tuple(
                    (s["source"], s["witness"], s["total"]) for s in series
                )
                previous = d10.setdefault(run["arm"], signature)
                tables["seeds"].append(
                    {
                        "seed": seed,
                        "arm": run["arm"],
                        "checked": run["checked"],
                        "upper": run["U"],
                        "same_16_snapshots": signature == previous,
                    }
                )
        if seed == base.SEED:
            historic = audit(
                prior / "runs" / key,
                old["tasks"][key] | {"original": key},
                pair,
                "archived",
                defaultdict(list),
            )
            tables["historical"].append(compare(historic, outcomes[0]))
            # Historical full proofs on the two paths where prioritization
            # changed the final score. This is diagnostic only.
            if pair in ("main/d10", "main/d6"):
                full = pair + "/ordinary"
                root = prior / "runs" / full
                result, _ = checked(root, old["tasks"][full])
                history = [
                    e
                    for e in base.lines(root / "run/LEDGER.jsonl")
                    if e["event"] == "commit" and e["snapshot"].startswith("search-")
                ]
                for series_run, series, _ in outcomes:
                    matches = [
                        c["source_sha256"] == s["source"]
                        and c["witness_sha256"] == s["witness"]
                        for c, s in zip(history, series, strict=True)
                    ]
                    tables["full"].append(
                        {
                            "pair": pair,
                            "arm": series_run["arm"],
                            "full_U": result["upper_bound"],
                            "full_checked": result["best_checked"]["TOTAL"],
                            "full_L": result["lower_bound"],
                            "full_combined": result["fresh_proof_work"]
                            + result["fresh_verify_work"],
                            "identical_snapshots": sum(matches),
                            "first_diff": next(
                                (i + 1 for i, b in enumerate(matches) if not b), None
                            ),
                        }
                    )
        print(
            pair,
            row["before_checked"],
            row["after_checked"],
            row["before_U"],
            row["after_U"],
            row["first_source_diff"],
            row["combined_delta"],
        )
    for key, rows in tables.items():
        base.table(folder / (key + ".tsv"), rows)
    print(
        "statuses",
        Counter(
            row["status"] if "status" in row else row["stop"]
            for row in tables["attempts"]
        ),
    )
