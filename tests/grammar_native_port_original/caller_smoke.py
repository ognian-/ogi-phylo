#!/usr/bin/env python3
"""Strict-JSON CLI regression on the fixed eight-leaf 7-to-6 fixture."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile


class DuplicateKey(ValueError):
    pass


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise DuplicateKey(f"duplicate JSON key {key!r}")
        result[key] = value
    return result


def reject_constant(value):
    raise ValueError(f"non-JSON numeric constant {value}")


def require(condition, *detail):
    if not condition:
        raise AssertionError(detail)


def read_report(path):
    rows = []
    for number, line in enumerate(path.read_text().splitlines(), 1):
        require(line.strip(), "empty report row", str(path), number)
        try:
            row = json.loads(line, object_pairs_hook=unique_object, parse_constant=reject_constant)
        except ValueError as problem:
            raise AssertionError(("invalid or duplicate-key JSON", str(path), number, str(problem))) from problem
        require(isinstance(row, dict) and type(row.get("kind")) is str,
                "every report row needs a string kind", str(path), number, row)
        rows.append(row)
    require(rows, "empty report", str(path))
    return rows


def run(command, stem, directory, timeout):
    stdout, stderr = directory / (stem + ".stdout"), directory / (stem + ".stderr")
    with stdout.open("w") as out, stderr.open("w") as err:
        result = subprocess.run(command, stdout=out, stderr=err, text=True,
                                timeout=timeout, check=False)
    out_text, err_text = stdout.read_text(), stderr.read_text()
    require(result.returncode == 0, "subprocess failure", stem, result.returncode, out_text, err_text)
    require(not any(marker in err_text.casefold() for marker in
                    ("addresssanitizer", "leaksanitizer", "undefinedbehaviorsanitizer", "runtime error:")),
            "subprocess sanitizer finding", stem, err_text)
    return result


def one(rows, kind):
    selected = [row for row in rows if row["kind"] == kind]
    require(len(selected) == 1, "expected one report row", kind, selected)
    return selected[0]


def integer(value):
    return type(value) is int and value >= 0


def common(rows):
    baseline = one(rows, "baseline_witness")
    require(type(baseline.get("total")) is int and baseline["total"] == 7,
            "baseline whole score", baseline)
    require(baseline.get("original_observations_verified") is True and baseline.get("whole_verified") is True,
            "baseline observation/whole verification", baseline)
    port = one(rows, "port")
    keys = ("parent", "clade", "root", "leaves", "witness_carrier")
    require(all(integer(port.get(k)) for k in keys) and port["leaves"] == 4
            and port.get("exact_witness_clade") is True, "selected displayed port", port)
    retired = one(rows, "retirement")
    require(retired.get("execute_succeeded") is True and retired.get("all_owned_roles_retired") is True,
            "caller ownership retirement", retired)
    return tuple(port[k] for k in keys)


def direct_checks(rows):
    summary = one(rows, "summary")
    for flag in ("complete", "final_repair_exact", "selected_context_verified"):
        require(summary.get(flag) is True, "direct completion/verification", flag, summary)
    require(summary.get("baseline") == 7 and summary.get("final_exact_value") == 6
            and summary.get("selected_context_total") == 6
            and summary.get("exact_repair_comparisons") == 3,
            "direct exact 7-to-6 result and repair comparisons", summary)
    comparisons = [row for row in rows if row["kind"] == "comparison"]
    require(len(comparisons) == 3, "three exact repair comparisons", comparisons)
    proposals = set()
    for row in comparisons:
        require(all(row.get(flag) is True for flag in
                    ("outside_exact_for_accumulated_bank", "repair_exact", "equal")),
                "exact outside/repair agreement", row)
        require(integer(row.get("proposal")) and row["proposal"] not in proposals,
                "distinct compared production", row)
        proposals.add(row["proposal"])
        require(integer(row.get("predicted_root_upper")) and integer(row.get("repaired_root"))
                and row["predicted_root_upper"] == row["repaired_root"],
                "predicted/repaired whole value", row)


def spr_checks(rows):
    result = one(rows, "spr_control")
    require(all(result.get(flag) is True for flag in ("attempted", "published", "whole_verified"))
            and result.get("score") == 6 and result.get("target_leaves") == 4,
            "SPR checked whole result", result)
    starts = [row for row in rows if row["kind"] == "spr_start"]
    require(starts, "SPR start metadata missing")
    for row in starts:
        require("start_kind" in row and type(row["start_kind"]) in (int, str),
                "separate start_kind metadata", row)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--caller", required=True, type=Path)
    parser.add_argument("--exporter", required=True, type=Path)
    parser.add_argument("--timeout-seconds", type=int, default=60)
    args = parser.parse_args()
    require(1 <= args.timeout_seconds <= 180, "finite subprocess timeout")
    work = Path(tempfile.mkdtemp(prefix="grammar-native-caller-smoke-"))
    try:
        fixture = work / "fixture"
        run([str(args.exporter.resolve()), str(fixture)], "exporter", work, args.timeout_seconds)
        source, witness = fixture / "SOURCE.pb", fixture / "WITNESS.pb"
        require(source.is_file() and witness.is_file(), "exported Source/witness missing")
        base = [str(args.caller.resolve()), str(source), str(witness)]
        options = ["--expected-score", "7", "--min-leaves", "4", "--max-leaves", "4", "--bank", "4"]
        reports = []
        for mode in ("direct", "spr"):
            report = work / (mode + ".jsonl")
            command = base + [str(report)] + options + ["--output-prefix", str(work / (mode + "-output"))]
            if mode == "spr":
                command.append("--spr-control-only")
            run(command, mode, work, args.timeout_seconds)
            reports.append(read_report(report))
        direct_port, spr_port = (common(rows) for rows in reports)
        require(direct_port == spr_port, "direct/SPR selected port changed", direct_port, spr_port)
        direct_checks(reports[0])
        spr_checks(reports[1])
    except Exception:
        print(f"caller smoke failure artifacts retained: {work}", flush=True)
        raise
    shutil.rmtree(work)
    print("grammar native caller smoke passed: strict JSON, direct6/three comparisons, checked SPR6")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
