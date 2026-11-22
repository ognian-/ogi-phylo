#!/usr/bin/env python3
"""Public reuse caller: old three-change rejection and rich four-change success."""
import argparse
from pathlib import Path
import shutil
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "grammar_native_port_original"))
from caller_smoke import integer, one, read_report, require, run


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--caller", required=True, type=Path)
    p.add_argument("--plain-exporter", required=True, type=Path)
    p.add_argument("--rich-exporter", required=True, type=Path)
    p.add_argument("--timeout-seconds", type=int, default=60)
    args = p.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite timeout")
    work = Path(tempfile.mkdtemp(prefix="grammar-native-reuse-smoke-"))
    try:
        for name, exporter in (("plain", args.plain_exporter), ("rich", args.rich_exporter)):
            fixture = work / name
            run([str(exporter.resolve()), str(fixture)], name + "-export", work, args.timeout_seconds)
            report, prefix = work / (name + ".jsonl"), work / (name + "-output")
            run([str(args.caller.resolve()), str(fixture / "SOURCE.pb"), str(fixture / "WITNESS.pb"),
                 str(report), "--expected-score", "7", "--scan-seconds", "30", "--output-prefix", str(prefix)],
                name + "-caller", work, args.timeout_seconds)
            rows = read_report(report)
            retired = one(rows, "retirement")
            require(retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
                    "reuse caller retirement", retired)
            summary, screen = one(rows, "summary"), one(rows, "screen_summary")
            comparisons = [r for r in rows if r["kind"] == "comparison"]
            profiles = [r for r in rows if r["kind"] == "profile_comparison"]
            patches = [r for r in rows if r["kind"] == "patch_comparison"]
            if name == "plain":
                require(screen.get("qualified") is False and summary.get("qualified") is False
                        and summary.get("stop") == "no_qualifying_port", "three-change no qualifier", summary)
                require(not comparisons and not profiles and not patches, "no pairs without qualifier")
                require(not Path(str(prefix) + ".family.pb").exists()
                        and not Path(str(prefix) + ".context.pb").exists(), "no artifacts without qualifier")
                continue
            require(screen.get("qualified") is True and summary.get("qualified") is True
                    and summary.get("complete") is True and summary.get("final_repair_exact") is True
                    and summary.get("selected_context_verified") is True, "complete rich qualifier", summary)
            bank = summary.get("bank")
            require(integer(bank) and bank >= 4 and len(comparisons) == len(profiles) == bank
                    and len(patches) == 2 * bank, "complete finite bank comparisons", bank)
            proposals = {r.get("proposal") for r in comparisons}
            require(len(proposals) == bank and all(integer(i) for i in proposals), "distinct bank proposals")
            for proposal in proposals:
                pair = [r for r in patches if r.get("proposal") == proposal]
                require({r.get("direction") for r in pair} == {0, 1}
                        and all(all(r.get(f) is True for f in ("complete", "observations_preserved", "productions_preserved")) for r in pair),
                        "bidirectional complete patch embedding", pair)
                profile = [r for r in profiles if r.get("proposal") == proposal]
                require(len(profile) == 1 and profile[0].get("complete") is True
                        and profile[0].get("equal") is True, "full profile function equality", profile)
            for r in comparisons:
                require(all(r.get(f) is True for f in ("repair_exact", "outside_exact_for_accumulated_bank", "equal"))
                        and integer(r.get("repaired_root")) and r.get("predicted_root_upper") == r["repaired_root"],
                        "exact root/outside equality", r)
            require(comparisons[-1]["repaired_root"] == 6, "independent rich fixture final6", comparisons)
            require(Path(str(prefix) + ".family.pb").is_file() and Path(str(prefix) + ".context.pb").is_file(),
                    "qualified owned outputs missing")
    except Exception:
        print(f"reuse smoke failure artifacts retained: {work}", flush=True)
        raise
    shutil.rmtree(work)
    print("grammar reuse caller smoke passed: plain no-qualifier; rich complete exact6")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
