"""Measure witness refresh, compact transmission and advisory guidance separately.

Each case uses a historical cold tree and 16 native shared slices. Capture runs
the installed replay tool independently, then replays with an earlier release.
Grade audits saved manifests, proof identities, work and trajectory differences.
"""

import argparse
import concurrent.futures
import os
import sys
from collections import Counter, defaultdict
from pathlib import Path

import frontier_natural as base

require = base.require
read = base.read
PRIMARY = ("ordinary", "reserve", "refresh")
COMPACT = ("compact", "keep", "compact-refresh", "keep-refresh")
CASES = ("d8", "d4", "d7", "d10", "d6", "d5", "d2", "d9")


def trials(supplement=False):
    if supplement:
        for case in ("d4", "d7", "d10", "d6", "d5", "d2", "d9", "d8"):
            yield "main", case, "reserve-refresh"
        return
    for case in ("d8", "d10"):
        for mode in PRIMARY:
            yield "main", case, mode
    for mode in ("compact", "keep", "keep-refresh"):
        yield "main", "d8", mode
    for case in ("d4", "d7", "d6", "d5", "d2", "d9"):
        for mode in PRIMARY:
            yield "main", case, mode
    yield "main", "d8", "compact-refresh"
    for mode in ("compact", "keep"):
        yield "main", "d5", mode
    for mode in ("ordinary", "compact", "keep", "compact-refresh", "keep-refresh"):
        yield "wide", "d7", mode
    for mode in (*PRIMARY, *COMPACT):
        yield "high", "d8", mode


def caps(group):
    if group == "wide":
        return 60_000_000, 190_000_000, base.VERIFY
    return base.PROOF, base.TOTAL, base.VERIFY_HI if group == "high" else base.VERIFY


def flags(mode):
    tokens = mode.split("-")
    f = []
    if "compact" in tokens or "keep" in tokens:
        f.append("--proof-compact")
    if "keep" in tokens:
        f.append("--proof-keep-guide")
    if "refresh" in tokens:
        f.append("--proof-refresh")
    if "reserve" in tokens:
        f.append("--proof-reserve")
    return f


def plan(folder, install, legacy, cpus, supplement=False):
    require(len(set(cpus)) == len(cpus) == 3, "three different CPUs required")
    binary = install / "bin/larch3"
    old = legacy / "bin/larch3"
    tool = install / "share/larch3/larch3_joint_replay.py"
    old_tool = legacy / "share/larch3/larch3_joint_replay.py"
    files = (binary, tool, old, old_tool, Path(base.__file__), *map(base.source, CASES))
    tasks = {}
    for i, (group, case, mode) in enumerate(trials(supplement)):
        key = f"{group}/{case}/{mode}"
        dest = folder / "runs" / key / "run"
        proof, total, verify = caps(group)
        cmd = [
            binary,
            "joint",
            "--shared-grammar",
            "--source",
            base.source(case),
            "--out",
            dest,
            "--rounds",
            base.ROUNDS,
            "--slice-jobs",
            1,
            "--search-seconds",
            16,
            "--seconds",
            420,
            "--seed",
            base.SEED,
            "--proof-candidates",
            0,
            "--proof-work",
            proof,
            "--proof-total-work",
            total,
            "--verify-work",
            base.VERIFY_HI,
            "--verify-total-work",
            verify,
            *flags(mode),
        ]

        def replay(script, exe, dest=dest):
            return list(
                map(
                    str,
                    [
                        sys.executable,
                        "-B",
                        script,
                        dest,
                        "--larch3",
                        exe,
                        "--millis",
                        180000,
                        "--work",
                        8_000_000_000,
                    ],
                )
            )

        tasks[key] = {
            "cpu": cpus[i % 3],
            "solve": list(map(str, cmd)),
            "replay": replay(tool, binary),
            "legacy": replay(old_tool, old),
        }
    return {
        "install": str(install),
        "legacy": str(legacy),
        "cpus": cpus,
        "pins": {str(x): base.pin(x) for x in files},
        "tasks": tasks,
    }


def execute(folder, key, task):
    dest = folder / "runs" / key
    dest.mkdir(exist_ok=True, parents=True)
    for phase in ("solve", "replay", "legacy"):
        meta = dest / (phase + ".json")
        if not meta.exists():
            base.store(meta, base.invoke(dest, phase, task))
        status = read(meta)["returncode"]
        if status not in ((0, 3) if phase == "solve" else (0,)):
            print(key, phase, "failed", status, flush=True)
            if phase == "solve":
                return
    r = read(dest / "run/RESULT.json")
    print(
        key,
        r["status"],
        r["searches"],
        r["lower_bound"],
        r["upper_bound"],
        r["best_checked"]["TOTAL"],
        r["attempts"],
        r["fresh_proof_work"],
        r["fresh_verify_work"],
        flush=True,
    )


def run(folder, install, legacy, cpus, supplement=False, lanes=None):
    require(set(lanes or cpus) <= os.sched_getaffinity(0), "unavailable lane")
    folder.mkdir(exist_ok=True, parents=True)
    config = plan(folder, install, legacy, cpus, supplement)
    base.store(folder / "PLAN.json", config)

    def lane(cpu):
        for key, task in config["tasks"].items():
            if task["cpu"] == cpu:
                execute(folder, key, task)

    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        list(pool.map(lane, lanes or cpus))


def check_settings(config, key, result):
    group, _, mode = key.split("/")
    settings = result["settings"]
    proof, total, verify = caps(group)
    require(
        (
            settings["proof_work"],
            settings["proof_total_work"],
            settings["verify_total_work"],
        )
        == (proof, total, verify),
        key,
    )
    for name in ("proof_reserve", "proof_compact", "proof_keep_guide", "proof_refresh"):
        require(
            settings.get(name, False) == ("--" + name.replace("_", "-") in flags(mode)),
            key,
        )
    require(
        settings["rounds"] == base.ROUNDS
        and settings["seed"] == base.SEED
        and settings["shared_grammar"],
        key,
    )
    require(set(flags(mode)) <= set(config["tasks"][key]["solve"]), key)


def check_replays(root, task):
    native, rp = base.check_run(root, task)
    old = read(root / "legacy.json")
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
        root,
    )
    require(old["returncode"] == 0 and read(root / "legacy.stdout") == rp, root)
    require(
        rp["scope"] == "all_topologies"
        and rp["scoring"] == "unit_free_internal_fixed_reference_ua",
        root,
    )
    return native, rp


def check_costs(e, group, mode, spent, verified_work, predict, estimate):
    per_proof, prod, verify = caps(group)
    left = prod - spent
    remaining = verify - verified_work
    if "reserve" in mode and e.get("refresh") and left and remaining:
        hold = predict and e["reason"] != "final"
        p, v = (per_proof, predict) if hold else (0, 0)
        require((e["production_reserve"], e["verification_reserve"]) == (p, v), e)
        short_production = hold and left - p < estimate[0]
        short_replay = hold and remaining - v < estimate[1]
        if short_production or short_replay:
            require(
                e["event"] == "proof_defer"
                and e["stop"]
                == (
                    "production_reserve" if short_production else "verification_reserve"
                ),
                e,
            )
        else:
            require(
                e["event"] == "proof"
                and e["work"] <= e["proof_allowance"] == min(left - p, per_proof),
                e,
            )
            require(
                e["verify_work"]
                <= e["verify_allowance"]
                == min(remaining - v, base.VERIFY_HI),
                e,
            )
            require(e["guide_work"] == e["guide_allowance"] == 0, e)
    elif "reserve" in mode:
        base.check_budget(e, True, left, remaining, predict)
    elif not left or not remaining:
        require(
            e["event"] == "proof_skip"
            and e["stop"] == ("proof_total_work" if not left else "verify_total_work"),
            e,
        )
    else:
        require(e["event"] == "proof", e)
        require(e["work"] <= e["proof_allowance"] == min(left, per_proof), e)
        require(
            e["verify_work"] <= e["verify_allowance"] == min(remaining, base.VERIFY_HI),
            e,
        )
        require(
            e["guide_work"]
            <= e["guide_allowance"]
            == (0 if e.get("refresh") else left - e["work"]),
            e,
        )
    if e["event"] == "proof":
        spent += e["work"] + e["guide_work"]
        verified_work += e["verify_work"]
        predict = max(
            predict, min(base.VERIFY_HI, max(1, (5 * e["verify_work"] + 3) // 4))
        )
    require(
        (e["fresh_proof_work"], e["fresh_verify_work"]) == (spent, verified_work), e
    )
    return spent, verified_work, predict


def check_proof(run, e, profile, certified, active, lo, hi, prior, mode):
    dest = run / e["dir"]
    with (dest / "proof.txt").open() as stream:
        h = base.fields(stream.readline())
    valid = e["verified"]
    fresh = e.get("refresh", False)
    compact = e.get("compact_cover", False)
    require(
        e["snapshot"] == active["snapshot"] and e["generation"] == active["generation"],
        e,
    )
    require(e["dir"] not in prior and (e["dir"] in certified) == valid, e)
    if fresh:
        previous = e["previous_lower_proof"]
        require(
            previous in prior
            and prior[previous]["verified"]
            and prior[previous]["lower_bound"] == lo,
            e,
        )
        require(lo is not None and (hi is None or profile["total"] < hi), e)
        require(
            not compact
            and not e["guided"]
            and not e["grammar_work"]
            and not e["guide_work"],
            e,
        )
        require(not (dest / "grammar.jsonl").exists(), e)
    if e.get("kept_guide"):
        require("keep" in mode and e["guided"] and compact, e)
    if compact:
        require(
            h["proof_version"] == "2"
            and int(h["cover_floor"]) == e["cover_credit"] > 0,
            e,
        )
        require(
            int(h["distinct_floor"]) + int(h["cover_floor"]) == int(h["lower_bound"]), e
        )
        require(
            all(
                int(h[k]) == 0
                for k in ("weight_rows", "structural_clause_rows", "reprice_rows")
            ),
            e,
        )
    if valid:
        c = certified[e["dir"]]
        require(
            c["proof_sha256"] == base.pin(dest / "proof.txt")
            and c["source_file_sha256"] == active["source_sha256"],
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
        require(
            e["upper_bound"] == profile["total"]
            and e["actual_ua"] == profile["actual_ua"],
            e,
        )
        if fresh:
            require(
                h["phase"] == "witness"
                and h["lower_phase"] == "intake"
                and e["version"] == 2,
                e,
            )
            require(h["witness_sha256"] == profile["literal_sha256"], e)
            require(
                all(
                    int(h[x]) == 0
                    for x in (
                        "weight_rows",
                        "structural_clause_rows",
                        "reprice_rows",
                        "pair_rows",
                        "chart_work",
                        "stage_rows",
                    )
                ),
                e,
            )
    return {
        "receipt_bytes": (dest / "proof.txt").stat().st_size,
        "phase": h["phase"],
        "lower_phase": h["lower_phase"],
        "receipt_L": int(h["lower_bound"]) if h["lower_available"] == "1" else None,
        "receipt_U": int(h["upper_bound"]) if h["upper_available"] == "1" else None,
    }


def audit(folder, key, config, tables, patched=False):
    dest = folder / "runs" / key
    run = dest / "run"
    result, rp = check_replays(dest, config["tasks"][key])
    check_settings(config, key, result)
    group, case, mode = key.split("/")
    tag = {"group": group, "case": case, "mode": mode}
    certs = {t["dir"]: t for t in rp["evidence"]}
    events = base.lines(run / "LEDGER.jsonl")
    counts = Counter(e["event"] for e in events)
    profiles = {}
    commits = []
    searches = []
    attempts = {}
    requests = []
    costs = (0, 0, 0)
    estimate = (1, 1)
    lo = hi = None
    for e in events:
        kind = e["event"]
        if kind == "profile":
            profiles[e["index"]] = e
        elif kind == "commit":
            commits.append(e)
            tables["commits"].append({**tag, **e})
        elif kind.startswith("proof"):
            costs = check_costs(e, group, mode, *costs, estimate)
            profile = profiles[e["candidate"]]
            current = commits[-1]
            context = {
                **tag,
                "after_search": len(searches),
                "candidate_total": profile["total"],
                "previous_L": lo,
                "previous_U": hi,
                "source": current["source_sha256"],
                "literal": profile["literal_sha256"],
            }
            if kind != "proof":
                tables["skips"].append({**context, **e})
                continue
            detail = check_proof(
                run, e, profile, certs, current, lo, hi, attempts, mode
            )
            if e["verified"]:
                if patched and e.get("refresh"):
                    estimate = (e["work"], e["verify_work"])
                lo = max(lo if lo is not None else 0, e["lower_bound"])
                hi = min(hi if hi is not None else e["upper_bound"], e["upper_bound"])
            require(
                e["upper_gain"]
                == (
                    context["previous_U"] - hi
                    if context["previous_U"] is not None
                    else 0
                ),
                e,
            )
            require(
                e["lower_gain"]
                == (
                    lo - context["previous_L"]
                    if context["previous_L"] is not None
                    else 0
                ),
                e,
            )
            row = {**context, **e, **detail, "L": lo, "U": hi}
            attempts[e["dir"]] = row
            tables["attempts"].append(row)
        elif kind == "request":
            req = {**tag, "after_search": len(searches), **e}
            require(e["proof"] in certs and e["proof"] in attempts, e)
            req["from_refresh"] = attempts[e["proof"]].get("refresh", False)
            requests.append(req)
            tables["requests"].append(req)
        elif kind == "search":
            snap = commits[-1]
            require(
                e["dir"] == snap["snapshot"]
                and e["total"] == snap["total"]
                and e["generation"] == snap["generation"],
                e,
            )
            require(e["seed"] == base.SEED + len(searches) and e["exact"], e)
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
                "kept": guide.get("kept_guide", False),
                "guide_source": guide.get("source"),
            }
            searches.append(search)
            tables["searches"].append(search)
    require((lo, hi) == (result["lower_bound"], result["upper_bound"]), key)
    require(result["proofs"] == [k for k, v in attempts.items() if v["verified"]], key)
    require(len(searches) == base.ROUNDS and len(commits) == rp["grammar_commits"], key)
    require(costs[:2] == (result["fresh_proof_work"], result["fresh_verify_work"]), key)
    require(
        (len(attempts), counts["proof_skip"], counts["proof_defer"])
        == (
            result["attempts"],
            result["proof_skips"],
            result.get("proof_deferrals", 0),
        ),
        key,
    )
    checked = result["best_checked"]
    a = list(attempts.values())
    f = [t for t in a if t.get("refresh")]
    good = [t for t in f if t["verified"]]
    keep = sum(t.get("kept_guide", False) for t in a)
    require(
        (len(f), len(good), keep)
        == (
            result.get("proof_refreshes", 0),
            result.get("verified_refreshes", 0),
            result.get("kept_guides", 0),
        ),
        key,
    )
    if lo is not None:
        require(attempts[result["lower_proof"]]["lower_bound"] == lo, key)
    if hi is not None:
        require(attempts[result["upper_proof"]]["upper_bound"] == hi, key)
    row = {
        **tag,
        "L": lo,
        "U": hi,
        "gap": result["gap"],
        "checked": checked["TOTAL"],
        "lag": hi - checked["TOTAL"] if hi is not None else None,
        "seed_total": commits[0]["total"],
        "seed_L": a[0]["lower_bound"],
        "attempts": len(a),
        "verified": len(certs),
        "refreshes": len(f),
        "refresh_verified": len(good),
        "refresh_gain": sum(t["upper_gain"] for t in f),
        "compact": sum(t.get("compact_cover", False) for t in a),
        "kept_guides": keep,
        "guided_searches": sum(t["guided"] for t in searches),
        "kept_searches": sum(t["kept"] for t in searches),
        "requests": len(requests),
        "refresh_requests": sum(t["from_refresh"] for t in requests),
        "proof_work": costs[0],
        "verify_work": costs[1],
        "total_work": sum(costs[:2]),
        "refresh_work": sum(t["work"] for t in f),
        "refresh_verify": sum(t["verify_work"] for t in f),
        "guidance_work": sum(t["guide_work"] for t in a),
        "upper_proof": result.get("upper_proof"),
        "lower_proof": result.get("lower_proof"),
        "deferred": counts["proof_defer"],
        "skips": counts["proof_skip"],
        "receipt_bytes": sum(t["receipt_bytes"] for t in a),
        "nodes": commits[-1]["nodes"],
        "edges": commits[-1]["edges"],
        "generation": commits[-1]["generation"],
        "source": commits[-1]["source_sha256"],
        "literal": checked["literal_sha256"],
        "first_hash": commits[0]["source_sha256"],
        "request_work": result["request_work"],
        "conditional_work": result["conditional_work"],
        "cpu_s": read(dest / "solve.json")["cpu_s"],
        "wall_ns": read(dest / "solve.json")["wall_ns"],
    }
    tables["summary"].append(row)
    return row, searches, requests


def compare(before, after):
    a, x, m = before
    b, y, n = after
    require(a["case"] == b["case"] and a["first_hash"] == b["first_hash"], b)

    def first(field):
        return next(
            (v["round"] for v, w in zip(x, y, strict=True) if v[field] != w[field]),
            None,
        )

    def requests(rows):
        return [
            tuple(
                t.get(k)
                for k in (
                    "after_search",
                    "cut",
                    "status",
                    "site",
                    "other_site",
                    "eligible",
                    "total",
                    "represented",
                )
            )
            for t in rows
        ]

    fields = (
        "L",
        "U",
        "gap",
        "checked",
        "lag",
        "proof_work",
        "verify_work",
        "total_work",
        "guided_searches",
        "requests",
    )
    changes = {
        k + "_delta": b[k] - a[k] if None not in (a[k], b[k]) else None for k in fields
    }
    if changes["gap_delta"] is not None:
        require(
            changes["gap_delta"]
            == changes["checked_delta"] + changes["lag_delta"] - changes["L_delta"],
            changes,
        )
    return {
        "group": a["group"],
        "case": a["case"],
        "before": a["mode"],
        "after": b["mode"],
        **changes,
        "first_method_diff": first("method"),
        "first_guided_diff": first("guided"),
        "first_total_diff": first("total"),
        "first_source_diff": first("source"),
        "first_witness_diff": first("witness"),
        "same_request_sequence": requests(m) == requests(n),
        "same_final_source": a["source"] == b["source"],
        "same_final_literal": a["literal"] == b["literal"],
    }


def contrast(outcomes, tables):
    pairs = (
        ("ordinary", "refresh"),
        ("ordinary", "reserve"),
        ("reserve", "refresh"),
        ("ordinary", "reserve-refresh"),
        ("refresh", "reserve-refresh"),
        ("reserve", "reserve-refresh"),
        ("ordinary", "compact"),
        ("ordinary", "keep"),
        ("compact", "keep"),
        ("compact", "compact-refresh"),
        ("keep", "keep-refresh"),
        ("compact-refresh", "keep-refresh"),
    )
    for (group, case), series in outcomes.items():
        subset = [
            r for r in tables["attempts"] if r["group"] == group and r["case"] == case
        ]
        for first, second in pairs:
            if first not in series or second not in series:
                continue
            tables["paired"].append(compare(series[first], series[second]))

            def by_input(mode, subset=subset):
                return {
                    (r["source"], r["literal"]): r for r in subset if r["mode"] == mode
                }

            raw = by_input(first)
            for identity, f in by_input(second).items():
                if identity not in raw:
                    continue
                g = raw[identity]
                a = g["work"] + g["guide_work"] + g["verify_work"]
                b = f["work"] + f["guide_work"] + f["verify_work"]
                tables["matched"].append(
                    {
                        "group": group,
                        "case": case,
                        "before": first,
                        "after": second,
                        "before_dir": g["dir"],
                        "after_dir": f["dir"],
                        "refresh": f.get("refresh", False),
                        "before_verified": g["verified"],
                        "after_verified": f["verified"],
                        "before_work": a,
                        "after_work": b,
                        "delta": b - a,
                        "before_method": g["guide_method"],
                        "after_method": f["guide_method"],
                        "before_L": g["lower_bound"],
                        "after_L": f["lower_bound"],
                        "before_U": g["upper_bound"],
                        "after_U": f["upper_bound"],
                        "previous_L": f["previous_L"],
                        "literal": f["literal"],
                        "source": f["source"],
                    }
                )


def check_plan(parent, extra):
    config = read(parent / "PLAN.json")
    expected = plan(
        parent,
        Path(config["install"]),
        Path(config["legacy"]),
        config["cpus"],
        extra,
    )
    for k, t in expected["tasks"].items():
        for phase in ("replay", "legacy"):
            t[phase][0] = config["tasks"][k][phase][0]
    if str(Path(base.__file__)) not in config["pins"]:
        (old,) = [
            name for name in config["pins"] if Path(name).name == "frontier_natural.py"
        ]
        expected["pins"][old] = expected["pins"].pop(str(Path(base.__file__)))
    require(config == expected, "plan, file pin or command changed")
    return config


def check_patch(folder, original):
    config = check_plan(folder, True)
    tables = defaultdict(list)
    for group, case, mode in trials(True):
        key = f"{group}/{case}/{mode}"
        trial = audit(folder, key, config, tables, patched=True)
        for policy in ("ordinary", "reserve", "refresh", "reserve-refresh"):
            baseline = original[group, case][policy]
            tables["paired"].append({**compare(baseline, trial), "after": "patched"})
    for name, rows in tables.items():
        base.table(folder / (name + ".tsv"), rows)
    print(
        "patched",
        len(tables["summary"]),
        "runs, receipts",
        sum(r["verified"] for r in tables["summary"]),
    )


def grade(folder):
    tables = defaultdict(list)
    outcomes = defaultdict(dict)
    for extra in (False, True):
        parent = folder / "reserved" if extra else folder
        config = check_plan(parent, extra)
        for group, case, mode in trials(extra):
            key = f"{group}/{case}/{mode}"
            outcomes[group, case][mode] = audit(parent, key, config, tables)
    contrast(outcomes, tables)
    if (folder / "patched/PLAN.json").exists():
        check_patch(folder / "patched", outcomes)
    for name, rows in tables.items():
        base.table(folder / (name + ".tsv"), rows)
    print(
        "runs",
        len(tables["summary"]),
        "replayed twice, receipts",
        sum(r["verified"] for r in tables["summary"]),
        "refreshes",
        sum(r["refreshes"] for r in tables["summary"]),
        "verified",
        sum(r["refresh_verified"] for r in tables["summary"]),
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("run", "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--legacy", type=Path)
    parser.add_argument("--cpus", default="0,1,2")
    parser.add_argument("--supplement", action="store_true")
    parser.add_argument("--lanes")
    args = parser.parse_args()
    if args.command == "run":
        require(args.install and args.legacy, "supply --install and --legacy prefixes")
        run(
            args.out.resolve(),
            args.install.resolve(),
            args.legacy.resolve(),
            list(map(int, args.cpus.split(","))),
            args.supplement,
            list(map(int, args.lanes.split(","))) if args.lanes else None,
        )
    else:
        grade(args.out.resolve())


if __name__ == "__main__":
    main()
