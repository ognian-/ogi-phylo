#!/usr/bin/env python3
"""Run native v2 certification and cold replay against pinned inputs."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
from time import monotonic

from repl import check_bracket, check_no_publication, invoke, pin, quote, receipt, require


def pinned_input(entry, root):
    path = (root / entry["path"]).resolve()
    actual = pin(path)
    require(actual["sha256"] == entry["sha256"] and
            actual["bytes"] == entry.get("bytes", actual["bytes"]), f"input has changed {path}")
    return path, actual


def run_case(executable, case, root, evidence):
    source, source_identity = pinned_input(case["source"], root)
    witness = plan = None
    inputs = {"source": source_identity}
    if "witness" in case:
        witness, inputs["witness"] = pinned_input(case["witness"], root)
    if "plan" in case:
        plan, inputs["plan"] = pinned_input(case["plan"], root)
    name = case["name"]
    require(Path(name).name == name and name not in ("", ".", ".."), "invalid case output name")
    work, byte_limit, millis = case["work"], case["bytes"], case.get("millis", 0)
    require(type(work) is int and work > 0 and type(byte_limit) is int and byte_limit > 0 and
            type(millis) is int and millis >= 0, "invalid declared command budgets")
    command = [f"load(S,{quote(source)});"]
    if witness:
        command.append(f"load(W,{quote(witness)});")
    arguments = ["S", *(["W"] if witness else ()), str(work), str(byte_limit)]
    if millis:
        arguments.append(str(millis))
    if plan:
        arguments.append(quote(plan))
    command += ["objects;", "topology_certify(" + ",".join(arguments) + ");", "objects;"]
    started = monotonic()
    timeout = case.get("timeout", max(60, millis // 1000 + 30))
    run = invoke(executable, evidence, name, command, 0, timeout=timeout)
    elapsed = monotonic() - started
    header, rows = receipt(run.stdout)
    check_bracket(header, work, byte_limit)
    check_no_publication(run.stdout)
    require(header["proof_version"] == 2, "pinned replay requires the combined command")
    if "minimum_lower" in case:
        require(header["lower_available"] and header["lower_bound"] >= case["minimum_lower"],
                f"lower floor misses pinned control, got {header['lower_bound']}")
    if "upper" in case:
        require(header["upper_available"] and header["upper_bound"] == case["upper"], "attained score differs")
    if "actual_ua" in case:
        require(header["ua_available"] and header["actual_ua"] == case["actual_ua"], "actual UA differs")

    proof_file = evidence / f"{name}.stdout"
    checker = Path(__file__).with_name("replay.py")
    args = [sys.executable, "-B", checker, proof_file, source, "--work", str(case.get("replay_work", 100_000_000))]
    if witness:
        args += ["--witness", witness]
    if plan:
        args += ["--plan", plan]
    started = monotonic()
    check = subprocess.run(args, cwd=evidence, text=True, capture_output=True,
                           check=False, timeout=case.get("replay_timeout", 100))
    replay_elapsed = monotonic() - started
    (evidence / f"{name}.replay.stdout").write_text(check.stdout)
    (evidence / f"{name}.replay.stderr").write_text(check.stderr)
    allowed = (0, 3) if case.get("allow_unresolved", False) else (0,)
    require(check.returncode in allowed, (name, check.returncode, check.stdout, check.stderr))
    stages = rows["topology_certify_stage"]
    return dict(name=name, inputs=inputs, mode="pinned" if plan else "automatic", receipt=pin(proof_file),
                command_seconds=elapsed, replay_seconds=replay_elapsed, replay_code=check.returncode,
                result=header, stages=stages)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("manifest", type=Path, help="JSON with a cases array of pinned Source and budget records")
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--case", action="append", help="run only the named manifest entry")
    args = parser.parse_args()
    evidence = args.evidence.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    cases = json.loads(args.manifest.read_bytes())["cases"]
    names = [entry["name"] for entry in cases]
    require(len(names) == len(set(names)) and (not args.case or set(args.case) <= set(names)),
            "repeated manifest name or unknown selected case")
    report = []
    for entry in cases:
        name = entry["name"]
        if args.case and name not in args.case:
            continue
        try:
            result = run_case(args.executable.resolve(), entry, args.manifest.resolve().parent, evidence)
        except (AssertionError, OSError, subprocess.TimeoutExpired) as error:
            result = dict(name=name, error=str(error))
        report.append(result)
        print(json.dumps({key: value for key, value in result.items() if key != "stages"}, sort_keys=True), flush=True)
    (evidence / "combined-summary.json").write_text(json.dumps(report, indent=2) + "\n")
    return 1 if any("error" in result for result in report) else 0


if __name__ == "__main__":
    sys.exit(main())
