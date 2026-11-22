#!/usr/bin/env python3
"""Public replay parity with many noops and a real changed request."""
import argparse
from pathlib import Path
import shutil
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grammar_native_port_original"))
from caller_smoke import integer, one, read_report, require, run


def decisions(rows, mode, many=True):
    result, seen = [], set()
    for row in rows:
        if row["kind"] != "screen_decision" or row.get("mode") != mode:
            continue
        require(row.get("complete") is True and row.get("decision") in
                ("changed", "represented", "unsupported"), "complete structural decision", row)
        fields = ("raw_recipe", "parent", "clade", "root", "nested_edge", "variant")
        require(all(integer(row.get(k)) for k in fields) and row["variant"] in (0, 1)
                and integer(row.get("rejection_code")), "typed raw tuple", row)
        require(row["parent"] == 1 and row["clade"] == 1, "registered replay port", row)
        key = tuple(row[k] for k in fields)
        require(key not in seen, "duplicate raw tuple", row)
        seen.add(key)
        require(row.get("build_called") is (mode == "materialize" or row["decision"] == "changed"),
                "only changed preflight requests may materialize", row)
        result.append((key, (row["decision"], row["rejection_code"])))
    require(result, "nonempty ordered stream", mode)
    if many:
        require(sum(v[1][0] == "represented" for v in result) >= 8
                and any(v[1][0] == "changed" for v in result), "many noops and a real change", result)
    return result


def arm(rows, mode):
    events = [r for r in rows if r["kind"] == "screen_decision" and r.get("mode") == mode]
    summaries = [r for r in rows if r["kind"] == "screen_arm" and r.get("mode") == mode]
    require(len(summaries) == 1, "one arm per mode", mode, summaries)
    r = summaries[0]
    expected = {"raw_attempts": len(events), "changed": sum(e["decision"] == "changed" for e in events),
                "represented": sum(e["decision"] == "represented" for e in events),
                "unsupported": sum(e["decision"] == "unsupported" for e in events),
                "build_calls": sum(e["build_called"] for e in events),
                "clone_outputs": sum(e["build_called"] and e["decision"] != "unsupported" for e in events)}
    require(r.get("complete") is True and all(integer(r.get(k)) and r[k] == v for k, v in expected.items()),
            "arm counters reconcile with actual ordered rows", mode, r, expected)
    require(all(integer(r.get(k)) for k in ("work", "copy_bytes", "initialization_work")), "typed cost counters", r)
    return r


def two_raw_replay(args, work):
    fixture, report = work / "two-raw-fixture", work / "two-raw.jsonl"
    run([str(args.exporter.resolve()), str(fixture), "--two-raw"], "two-raw-export", work, args.timeout_seconds)
    run([str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"), str(report),
         "--expected-score", "5", "--scan-seconds", "30", "--screen-only", "--screen-mode", "paired",
         "--replay-port", "1:1"], "two-raw-caller", work, args.timeout_seconds)
    rows = read_report(report)
    reference, fast = decisions(rows, "materialize", False), decisions(rows, "preflight", False)
    require(len(reference) == 2 and reference == fast, "two-raw explicit replay remains audited", reference, fast)
    arm(rows, "materialize")
    arm(rows, "preflight")
    parity, retired, summary = one(rows, "screen_mode_comparison"), one(rows, "retirement"), one(rows, "summary")
    require(parity.get("complete") is True and parity.get("equal") is True
            and retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
            "two-raw complete parity/retirement", parity, retired)
    require(summary.get("qualified") is False and summary.get("stop") == "no_qualifying_port",
            "two-raw honest no qualification", summary)


def qualified_flow(args, work):
    fixture = work / "qualified-fixture"
    run([str(args.rich_exporter.resolve()), str(fixture)], "qualified-export", work, args.timeout_seconds)
    for mode in ("preflight", "paired"):
        report, prefix = work / ("qualified-" + mode + ".jsonl"), work / ("qualified-" + mode)
        run([str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"),
             str(report), "--expected-score", "7", "--scan-seconds", "30", "--screen-mode", mode,
             "--output-prefix", str(prefix)], "qualified-" + mode, work, args.timeout_seconds)
        rows = read_report(report)
        screen_modes = {r.get("mode") for r in rows if r["kind"] == "screen_arm"}
        require(screen_modes == ({"preflight"} if mode == "preflight" else {"materialize", "preflight"}),
                "explicit qualified screening mode", mode, screen_modes)
        if mode == "paired":
            audits = [r for r in rows if r["kind"] == "screen_mode_comparison"]
            require(audits and all(r.get("complete") is True and r.get("equal") is True for r in audits),
                    "qualified paired structural audit", audits)
        baseline, summary, retired = one(rows, "baseline_witness"), one(rows, "summary"), one(rows, "retirement")
        require(baseline.get("total") == 7 and baseline.get("whole_verified") is True, "qualified baseline7", baseline)
        require(all(summary.get(k) is True for k in ("qualified", "complete", "selected_context_verified", "final_repair_exact"))
                and retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
                "qualified full completion and retirement", summary, retired)
        count = summary.get("bank")
        comparisons = [r for r in rows if r["kind"] == "comparison"]
        profiles = [r for r in rows if r["kind"] == "profile_comparison"]
        patches = [r for r in rows if r["kind"] == "patch_comparison"]
        require(integer(count) and count >= 4 and len(comparisons) == len(profiles) == count
                and len(patches) == 2 * count, "complete qualified bank", count)
        proposals = {r.get("proposal") for r in comparisons}
        require(len(proposals) == count and all(integer(i) for i in proposals), "distinct qualified proposals")
        for proposal in proposals:
            pair = [r for r in patches if r.get("proposal") == proposal]
            require({r.get("direction") for r in pair} == {0, 1}
                    and all(all(r.get(f) is True for f in ("complete", "observations_preserved", "productions_preserved")) for r in pair),
                    "qualified bidirectional patch parity", pair)
            profile = [r for r in profiles if r.get("proposal") == proposal]
            require(len(profile) == 1 and profile[0].get("complete") is True and profile[0].get("equal") is True,
                    "qualified full profile equality", profile)
        for r in comparisons:
            require(all(r.get(f) is True for f in ("repair_exact", "outside_exact_for_accumulated_bank", "equal"))
                    and integer(r.get("repaired_root")) and r.get("predicted_root_upper") == r["repaired_root"],
                    "qualified outside/full-root equality", r)
        require(comparisons[-1]["repaired_root"] == 6, "independent qualified final6", comparisons)
        require(Path(str(prefix) + ".family.pb").is_file() and Path(str(prefix) + ".context.pb").is_file(),
                "qualified owned publications")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--caller", type=Path, required=True)
    p.add_argument("--exporter", type=Path, required=True)
    p.add_argument("--rich-exporter", type=Path, required=True)
    p.add_argument("--timeout-seconds", type=int, default=60)
    args = p.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite timeout")
    work = Path(tempfile.mkdtemp(prefix="grammar-native-preflight-smoke-"))
    try:
        fixture = work / "fixture"
        run([str(args.exporter.resolve()), str(fixture)], "export", work, args.timeout_seconds)
        reports = {}
        for mode in ("materialize", "preflight", "paired"):
            report = work / (mode + ".jsonl")
            run([str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"),
                 str(report), "--expected-score", "4", "--scan-seconds", "30", "--screen-only",
                 "--screen-mode", mode, "--replay-port", "1:1"], mode, work, args.timeout_seconds)
            rows = read_report(report)
            retired = one(rows, "retirement")
            require(retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
                    "caller ownership retirement", retired)
            baseline = one(rows, "baseline_witness")
            require(baseline.get("total") == 4 and baseline.get("whole_verified") is True,
                    "independent raw baseline4", baseline)
            reports[mode] = rows
        reference = decisions(reports["materialize"], "materialize")
        cached = decisions(reports["preflight"], "preflight")
        arm(reports["materialize"], "materialize")
        arm(reports["preflight"], "preflight")
        require(reference == cached, "standalone mode tuple/decision parity", reference, cached)
        require(decisions(reports["paired"], "materialize") == reference
                and decisions(reports["paired"], "preflight") == reference, "paired mode tuple/decision parity")
        parity = one(reports["paired"], "screen_mode_comparison")
        require(parity.get("complete") is True and parity.get("equal") is True, "complete paired audit", parity)
        embeddings = [r for r in reports["paired"] if r["kind"] == "screen_source_comparison"]
        require({r.get("direction") for r in embeddings} == {0, 1}
                and all(all(r.get(f) is True for f in ("complete", "equal", "observations_preserved", "productions_preserved"))
                        for r in embeddings), "bidirectional final private grammar parity", embeddings)
        arms = [r for r in reports["paired"] if r["kind"] == "screen_arm"]
        require(len(arms) == 2 and all(r.get("complete") is True for r in arms), "complete two arms", arms)
        by_mode = {r["mode"]: r for r in arms}
        ref, fast = arm(reports["paired"], "materialize"), arm(reports["paired"], "preflight")
        require(ref["raw_attempts"] == fast["raw_attempts"] and ref["changed"] == fast["changed"]
                and ref["represented"] == fast["represented"] and ref["unsupported"] == fast["unsupported"]
                and fast["build_calls"] == fast["changed"] >= 1
                and fast["clone_outputs"] == fast["changed"]
                and ref["build_calls"] > fast["build_calls"]
                and ref["clone_outputs"] > fast["clone_outputs"], "skip noop/unsupported materialization", arms)
        two_raw_replay(args, work)
        qualified_flow(args, work)
    except Exception:
        print(f"preflight smoke failure artifacts retained: {work}", flush=True)
        raise
    shutil.rmtree(work)
    print("grammar preflight caller smoke passed: paired decisions/source parity, many clones skipped")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
