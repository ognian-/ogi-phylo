"""Bounded fixed-exterior SPR and NNI proposals for the shared Source."""

import csv
import math
import os
from pathlib import Path
import re
import subprocess
from time import monotonic

from .worker import MIB, _score, fields, pin, tagged, validate_pin, write


_OUTCOME_TABLE = re.compile(r"run[.]target-([0-9]{3})[.]outcomes[.]tsv\Z")


def _outcome_rows(directory, regret_limit):
    candidates = []
    for path in sorted(directory.glob("run.target-*.outcomes.tsv")):
        match = _OUTCOME_TABLE.fullmatch(path.name)
        if not match:
            continue
        content = path.read_text().splitlines(keepends=True)
        if content and not content[-1].endswith("\n"):
            content.pop()
        for row in csv.DictReader(content, delimiter="\t"):
            if row.get("whole_verified") != "1":
                continue
            ordinal = int(match[1])
            index = int(row["index"])
            if not 0 <= index < 16:
                raise ValueError("context outcome index outside the native retention limit")
            score = _score(int(row["total"]), int(row["actual_ua"]))
            if score["TOTAL"] > regret_limit:
                continue
            suffix = ".endpoint.pb" if index == 0 else f".outcome-{index:03d}.pb"
            witness = path.with_name(path.name.removesuffix(".outcomes.tsv") + suffix)
            if not witness.is_file() or witness.stat().st_size != int(row["bytes"]):
                continue
            candidates.append((score["TOTAL"], ordinal, index, witness, score, path, row))
    return sorted(candidates, key=lambda row: row[:3])


def run_regions(binary, stage, scope, out, *, cpu, deadline, memory_bytes, seed, context_binary=None):
    """Produce checked TREE offers without mutating the caller's resident chart.

    On the exact Source basis, pin_witness selects the attaining stage TREE
    for ranking and fixed exteriors. The cheaper witness basis fixes the
    stage TREE directly and still prices each exterior exactly.
    """
    target_count = scope.get("target_count", 8)
    low, high = scope.get("min_leaves", 8), scope.get("max_leaves", 150)
    basis = scope.get("basis", "source")
    pinned = scope.get("pin_witness", False)
    geometry = scope.get("geometry_plan", False)
    search_limits = {name: scope.get(name, default) for name, default in (
        ("small_starts", 8), ("large_starts", 5), ("full_sweeps", 20), ("inc_phases", 12),
        ("sample_destinations", 40))}
    scan_limit = scope.get("scan_seconds")
    max_trials, max_work = scope.get("max_trials", 3_000_000), scope.get("max_work", 60_000_000_000)
    offer_cap, neutral_cap, regret = scope.get("offers", 8), scope.get("neutrals", 1), scope.get("regret", 1)
    if (type(cpu) is not int or cpu not in os.sched_getaffinity(0) or not math.isfinite(deadline) or
            type(memory_bytes) is not int or memory_bytes <= 0 or type(seed) is not int or not 0 <= seed < 1 << 64 or
            not 1 <= target_count <= 64 or not 2 <= low <= high <= 100_000 or basis not in ("source", "witness") or
            type(pinned) is not bool or pinned and basis != "source" or type(geometry) is not bool or
            any(type(n) is not int or not 1 <= n <= (8 if name.endswith("starts") else 100_000)
                for name, n in search_limits.items()) or
            scan_limit is not None and (type(scan_limit) is not int or not 0 < scan_limit * 10**9 < 1 << 64) or
            min(max_trials, max_work, offer_cap) < 1 or not 0 <= neutral_cap <= offer_cap or regret < 0):
        raise ValueError("invalid regional scope or resource allowance")

    started = monotonic()
    out = Path(out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    score = _score(stage["score"]["TOTAL"], stage["score"]["actual_UA"])
    result = {"kind": "regional_spr_nni", "source": stage["source"], "witness": stage["witness"],
              "input_score": score, "scope": dict(scope), "basis": basis, "pinned_witness": pinned,
              "offers": [], "selected": 0, "skipped_incumbent_primary": 0,
              "attempted_targets": 0, "completed_targets": 0, "work": 0, "trials": 0,
              "registered_plan_complete": False, "memory_bytes": memory_bytes}

    def finish(status, **extra):
        result.update(status=status, elapsed_s=monotonic() - started, **extra)
        receipt = out / "REGIONS.json"
        write(receipt, result)
        return {**result, "receipt": pin(receipt)}

    companion = (Path(context_binary) if context_binary is not None else
                 Path(binary).resolve().with_name("larch3-context-search"))
    if not companion.is_file() or not os.access(companion, os.X_OK):
        return finish("unavailable", reason="larch3-context-search companion is not executable")

    retain_bytes = min(16 * MIB, memory_bytes // 32)
    managed_bytes = memory_bytes - 32 * MIB
    role_bytes = min(512 * MIB, (managed_bytes - retain_bytes) // 13)
    if retain_bytes < MIB or role_bytes < 4 * MIB:
        return finish("memory_budget", reason="native context roles do not fit their host lease")
    input_pin = stage["source"] if basis == "source" else stage["witness"]
    basis_path = validate_pin(input_pin)
    chosen_witness = validate_pin(stage["witness"]) if pinned else None
    seconds = deadline - monotonic()
    if seconds < 3:
        return finish("time_budget", reason="no regional preparation and search lease fits")
    execution_end = deadline - min(3, max(.3, seconds / 10))
    # Give a few fixed exteriors enough room to complete restarts. The outer
    # deadline bounds total coverage and preserves checked completed targets.
    scan_seconds = scan_limit or min(6, max(1, int((execution_end - monotonic() - 2) / min(4, target_count))))
    command = ["taskset", "-c", str(cpu), "prlimit", f"--as={memory_bytes}", "--",
               str(companion.resolve()), str(basis_path), str(out / "run"),
               "--basis", "exact" if basis == "source" else "seed", "--seed", str(seed),
               "--auto-min-leaves", str(low), "--auto-max-leaves", str(high), "--auto-targets", str(target_count),
               "--auto-hot-carriers", str(target_count), "--auto-coverage-targets", str(target_count // 2),
               "--scan-seconds", str(scan_seconds), "--max-trials", str(max_trials), "--max-work", str(max_work),
               "--retain", str(min(3, 1 + neutral_cap + int(offer_cap > 1))), "--retain-regret", str(regret),
               "--memory-bytes", str(role_bytes), "--retain-bytes", str(retain_bytes),
               "--aggregate-bytes", str(managed_bytes)]
    for name, value in search_limits.items():
        command.extend(("--" + name.replace("_", "-"), str(value)))
    if chosen_witness is not None:
        command.extend(("--witness", str(chosen_witness)))
    if geometry:
        command.append("--geometry-plan")
    plan = out / "PLAN.json"
    write(plan, {"argv": command, "binary": pin(companion), "basis": input_pin,
                 "pinned_witness": stage["witness"] if pinned else None,
                 "timeout_s": max(0, execution_end - monotonic()),
                 "deadline_monotonic": deadline, "native_scan_seconds_per_target": scan_seconds})
    stdout, stderr = out / "stdout", out / "stderr"
    timed_out = False
    returncode = None
    try:
        with stdout.open("xb") as output, stderr.open("xb") as errors:
            returncode = subprocess.run(command, cwd=out, stdout=output, stderr=errors,
                                        timeout=max(.01, execution_end - monotonic()), check=False).returncode
    except subprocess.TimeoutExpired:
        timed_out = True

    output = stdout.read_text(errors="replace")
    selected = tagged(output, "selection policy")
    contexts = [fields(line) for line in output.splitlines() if line.startswith("context actual ")]
    batch = tagged(output, "batch result")
    terminal = tagged(output, "run result")
    chart = tagged(output, "basis actual")
    chart_work = tagged(output, "chart actual").get("p.work", 0)
    tension_work = tagged(output, "tension actual").get("p.work", 0)
    geometry_work = tagged(output, "geometry actual").get("work", 0)
    shared = tagged(output, "context_shared actual")
    batches = [fields(line) for line in output.splitlines() if line.startswith("context_batch actual ")]
    outside_work = shared.get("p.work", 0) + sum(row.get("p.work", 0) for row in batches)
    baseline = tagged(output, "baseline verified")
    embedding = tagged(output, "embedding verified")
    map_work = embedding.get("preparation_work", 0) + embedding.get("mapping_work", 0)
    target_work = sum(row.get("p.work", 0) + row.get("p.publication_work", 0) for row in contexts)
    budgets = [fields(line) for line in output.splitlines() if line.startswith("budget ")]
    result.update(selected=selected.get("selected", 0), attempted_targets=len(contexts),
                  completed_targets=sum(row.get("p.completed") == 1 for row in contexts),
                  work=chart_work + tension_work + geometry_work + outside_work + map_work + target_work,
                  trials=sum(row.get("p.trials", 0) for row in contexts),
                  native={"plan": pin(plan), "stdout": pin(stdout), "stderr": pin(stderr), "returncode": returncode,
                          "timed_out": timed_out, "batch": batch, "terminal": terminal, "chart": chart,
                          "chart_work": chart_work, "tension_work": tension_work, "geometry_work": geometry_work,
                          "outside_preparation_work": outside_work, "shared_context": shared, "boundary_batches": batches,
                          "map_work": map_work,
                          "baseline": baseline, "targets": contexts,
                          "summed_role_peaks": sum(row.get("peak", 0) for row in budgets)})
    if (chart.get("succeeded") != 1 or chart.get("whole_witness_upper_bound_available") != 1 or
            (basis == "source" and chart.get("family_optimum_available") != 1) or
            (pinned and (embedding.get("pinned_witness") != 1 or baseline.get("pinned_witness") != 1)) or
            baseline.get("explicit_node_map_proven") != 1 or baseline.get("total") != score["TOTAL"]):
        return finish("time_budget" if timed_out else "basis_unverified")

    validate_pin(input_pin)
    if pinned:
        validate_pin(stage["witness"])
    seen = {stage["witness"]["sha256"]}
    neutral = 0
    for total, target, index, path, candidate_score, table, row in _outcome_rows(out, score["TOTAL"] + regret):
        if len(result["offers"]) >= offer_cap or monotonic() >= deadline:
            break
        # Native only replaces the primary topology on strict improvement.
        # Reassignment can change the bytes of its unchanged incumbent.
        if index == 0 and total == score["TOTAL"]:
            result["skipped_incumbent_primary"] += 1
            continue
        if total >= score["TOTAL"] and neutral >= neutral_cap:
            continue
        candidate = pin(path)
        if candidate["sha256"] in seen:
            continue
        seen.add(candidate["sha256"])
        neutral += total >= score["TOTAL"]
        result["offers"].append({"witness": candidate, "score": candidate_score, "verified": True,
                                 "producer": "regional_spr_nni", "native_target": target, "native_outcome": index,
                                 "evidence": {"table": pin(table), "whole_verified": True,
                                              "basis": input_pin, "target_stop": int(row["stop"]),
                                              "complete_neighborhood": row["complete_neighborhood"] == "1"}})
    result["registered_plan_complete"] = (not timed_out and returncode == 0 and terminal.get("completed") == 1 and
                                          terminal.get("retired") == 1 and batch.get("completed") == 1 and
                                          result["selected"] == len(contexts))
    if timed_out:
        return finish("time_budget")
    if not result["registered_plan_complete"]:
        return finish("incomplete")
    return finish("complete" if result["completed_targets"] == len(contexts) else "bounded_targets")
