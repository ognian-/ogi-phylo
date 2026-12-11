#!/usr/bin/env python3
"""Qualify ordinary topology_certify against a pinned, Source-only panel."""

import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from time import monotonic

from combined_archive import pinned_input
from repl import check_bracket, check_no_publication, pin, receipt, require


TARGETS = dict(zip((f"d{i}" for i in range(1, 11)), (10941, 484, 7750, 10521, 392, 833, 4183, 2205, 1770, 603)))
STARTMAT_TARGET = 48513
EXACT = {"d5", "d9"}
PROFILES = {
    "quick": (2_000_000_000, 256 << 20, 10_000),
    "qualification": (12_000_000_000, 1 << 30, 40_000),
    "startmat": (120_000_000_000, 4 << 30, 120_000),
}
VERIFIED = re.compile(r"VERIFIED checked_lower=(\d+|None) checked_upper=(\d+|None)\n?")


def load_manifest(path, datasets):
    manifest = json.loads(path.read_bytes())
    require(set(manifest) == {"version", "cases"} and manifest["version"] == 1,
            "unsupported automatic qualification manifest")
    indexed = {}
    for row in manifest["cases"]:
        require(set(row) == {"dataset", "source"}, "qualification manifest entries must supply only a Source")
        dataset = row["dataset"]
        require((dataset in TARGETS or dataset == "startmat") and dataset not in indexed, "unknown or duplicate dataset")
        require(set(row["source"]) == {"path", "bytes", "sha256"}, "qualification requires complete pinned Source identity")
        indexed[dataset] = pinned_input(row["source"], path.parent) if dataset in datasets else None
    require(set(datasets) <= indexed.keys(), "missing pinned Sources for selected datasets")
    return indexed


def capture(argv, owner, stem, timeout):
    stdout = owner / f"{stem}.stdout"
    stderr = owner / f"{stem}.stderr"
    started = monotonic()
    with stdout.open("wb") as out, stderr.open("wb") as err:
        try:
            run = subprocess.run(argv, cwd=owner, stdout=out, stderr=err, timeout=timeout, check=False)
            outcome = run.returncode
        except subprocess.TimeoutExpired:
            outcome = "timeout"
    return dict(argv=[str(arg) for arg in argv], cwd=str(owner), outcome=outcome,
                seconds=monotonic() - started, stdout=str(stdout), stderr=str(stderr))


def endpoint_decision(dataset, target, header, check):
    output = Path(check["stdout"]).read_text()
    verified = VERIFIED.fullmatch(output) if check["outcome"] == 0 else None
    lower = header["lower_bound"] if header["lower_available"] else None
    upper = header["upper_bound"] if header["upper_available"] else None
    decision = dict(checked_lower=None, checked_upper=None, actual_ua=None, target_shortfall=None)
    if not verified:
        outcome = check["outcome"]
        result = "replay_unresolved" if outcome == 3 else "replay_timeout" if outcome == "timeout" else "replay_failed"
        return dict(decision, decision=result, reason="the independent checker did not give a complete VERIFIED verdict")

    checked_lower, checked_upper = (None if item == "None" else int(item) for item in verified.groups())
    if upper != checked_upper or (lower is not None and (checked_lower is None or checked_lower < lower)):
        return dict(decision, decision="receipt_endpoint_mismatch", checked_lower=checked_lower, checked_upper=checked_upper,
                    reason="the verified endpoints do not support the native bracket")
    decision.update(checked_lower=checked_lower, checked_upper=checked_upper,
                    actual_ua=header["actual_ua"] if header["ua_available"] else None,
                    target_shortfall=None if lower is None else max(0, target - lower))
    if lower is None or lower < target:
        return dict(decision, decision="target_floor_miss", reason="the native unrestricted floor is missing or below target")
    if dataset in EXACT and (lower != target or checked_upper != target or not header["globally_optimal"]):
        return dict(decision, decision="exact_attainment_miss", reason="the receipt lacks checked exact closure at the target")
    return dict(decision, decision="verified_target", reason=None)


def run_case(executable, profile, dataset, pinned_source, evidence, replay_work, replay_timeout):
    source, source_identity = pinned_source
    target = STARTMAT_TARGET if dataset == "startmat" else TARGETS[dataset]
    work, byte_limit, millis = PROFILES[profile]
    owner = Path(tempfile.mkdtemp(prefix="run-", dir=evidence))
    result = dict(dataset=dataset, profile=profile, target=target, exact_required=dataset in EXACT,
                  qualified=False, source=source_identity, work_limit=work, bytes_limit=byte_limit,
                  millis_limit=millis, replay_work_limit=replay_work, evidence=str(owner))
    renamed = owner / "input.pb"
    shutil.copyfile(source, renamed)
    receipt_input = pin(renamed)
    require(all(receipt_input[key] == source_identity[key] for key in ("bytes", "sha256")),
            "renamed Source differs from the original pin")
    result["renamed_source"] = receipt_input
    script = f'load(S,"input.pb");\nobjects;\ntopology_certify(S,{work},{byte_limit},{millis});\nobjects;\n'
    (owner / "certify.l3").write_text(script)
    result["script"] = script
    result["native"] = capture([executable, "--workers", "1", "--script-mode", "submission", "--script", "certify.l3"],
                               owner, "certify", millis / 1000 + 60)
    outcome = result["native"]["outcome"]
    if outcome != 0:
        return dict(result, decision="native_failed", reason=f"native process ended with {outcome}")

    proof_file = Path(result["native"]["stdout"])
    output = proof_file.read_text()
    try:
        header, rows = receipt(output)
        check_bracket(header, work, byte_limit)
        check_no_publication(output)
        require(header["proof_version"] == 2 and header["accepted"] and
                not header["plan_available"] and not header["witness_pin_available"] and header["incumbent"] != "witness",
                "the receipt differs from an accepted Source-only version-2 call")
        require((header["work_limit"], header["bytes_limit"], header["millis_limit"]) == (work, byte_limit, millis),
                "the receipt used different bounds than the qualification profile")
    except (AssertionError, KeyError, ValueError) as error:
        return dict(result, decision="native_receipt_invalid", reason=str(error))

    result.update(result=header, stages=rows["topology_certify_stage"], receipt=pin(proof_file),
                  cutoff_attempts=rows["topology_certify_reprice"], refinements=rows["topology_certify_refinement"],
                  remaining=dict(last_phase=header["phase"], terminal_stop=header["stop"],
                                 limited_phase=header["limited_phase"], stage_stop=header["stage_stop"]))
    checker = Path(__file__).with_name("replay.py").resolve()
    result["replay"] = capture([sys.executable, "-B", checker, proof_file, source, "--work", str(replay_work)],
                               owner, "replay", replay_timeout)
    result.update(endpoint_decision(dataset, target, header, result["replay"]))
    result["qualified"] = profile != "quick" and result["decision"] == "verified_target"
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("manifest", type=Path, help="version 1 Source identity manifest")
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--profile", choices=PROFILES, default="qualification")
    parser.add_argument("--case", action="append", help="select a dataset within the profile, may repeat")
    parser.add_argument("--replay-work", type=int, default=1_000_000_000, help="independent checker work per case")
    parser.add_argument("--replay-timeout", type=int, default=240, help="independent checker process timeout in seconds")
    args = parser.parse_args()
    if args.replay_work <= 0 or args.replay_timeout <= 0:
        parser.error("independent replay limits must be positive")
    panel = ("startmat",) if args.profile == "startmat" else tuple(TARGETS)
    if args.case and (len(args.case) != len(set(args.case)) or not set(args.case) <= set(panel)):
        parser.error("each selected dataset must appear once within the chosen profile")
    datasets = [dataset for dataset in panel if not args.case or dataset in args.case]
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    summary = evidence / f"{args.profile}-summary.json"
    require(not summary.exists(), f"a qualification summary already exists at {summary}. Use a fresh evidence directory")
    manifest = args.manifest.resolve(strict=True)
    inputs = load_manifest(manifest, datasets)
    executable = args.executable.resolve(strict=True)
    report = []
    summary_data = dict(profile=args.profile, manifest=pin(manifest), executable=pin(executable), cases=report)
    pending_summary = summary.with_suffix(".pending")
    for dataset in datasets:
        try:
            row = run_case(executable, args.profile, dataset, inputs[dataset], evidence,
                           args.replay_work, args.replay_timeout)
        except (AssertionError, OSError, ValueError) as error:
            row = dict(dataset=dataset, qualified=False, decision="runner_failed", reason=str(error))
        report.append(row)
        pending_summary.write_text(json.dumps(summary_data, indent=2) + "\n")
        pending_summary.replace(summary)
        print(json.dumps({key: row.get(key) for key in ("dataset", "decision", "qualified", "target", "target_shortfall",
                                                       "checked_lower", "checked_upper", "actual_ua", "remaining", "reason")}),
              flush=True)
    allowed = {"verified_target", "target_floor_miss", "exact_attainment_miss"} if args.profile == "quick" else {"verified_target"}
    return 0 if all(row["decision"] in allowed for row in report) else 1


if __name__ == "__main__":
    sys.exit(main())
