#!/usr/bin/env python3
"""Campaign27: bounded score-only working topology versus snapshot/Fitch.

Prepare tiny and real10k actual-byte proofs first, then time only real10k.
This deliberately binds the immediate C26 source/variant records, not an
ever-growing historical audit. No full20B dense scoring or speed gate.
"""
import argparse
import csv
from datetime import datetime, timezone
from itertools import product
import json
import os
from pathlib import Path
import platform
import sys
import traceback

from benchmark_anchor import scalar_stream
from benchmark_loaders import build_identity, source_identity
from benchmark_sampling_session import digest_signature, durations, require_ints
from benchmark_sampling_spr import logical_ids, STABLE_WORK, transcript
from benchmark_sampling_view import CONSUMER_FIELDS, SCIENCE_FIELDS
from benchmark_scored_spr import same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from benchmark_spr_merge import expected_move_log
from scored_spr_evidence import keyed_seed

SCHEMA = "ogi-phylo-working-fitch-measurement-v1"
CONFIGURATIONS = [{"mode": mode, "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)
                  for mode in ("snapshot", "direct")]


def fixed_recipe():
    return {"count": 4, "start": 12, "seed": 1979, "genomes": "shared",
            "moves": 4, "spr_seed": 2718, "attempts": 1000,
            "source_bytes": 512 << 20, "working_bytes": 128 << 20,
            "score_bytes": 512 << 20, "controller_bytes": 64 << 20,
            "aggregate_bytes": 4 << 30, "max_nodes": 100000, "max_leaves": 10000,
            "tile_sites": 16, "max_active_sites": 1000000,
            "max_node_site_work": 1000000000, "address_space_bytes": 256 << 30,
            "timeout_seconds": 3600, "warmups": 1, "rounds": 3}


def command_for(executable, source, config, recipe, prefix=None):
    result = [str(executable), "--mode", config["mode"], "--storage", config["storage"],
              "--genomes", recipe["genomes"], "--workers", str(config["workers"])]
    for name in ("source_bytes", "working_bytes", "score_bytes", "controller_bytes", "aggregate_bytes",
                 "max_nodes", "max_leaves", "tile_sites", "max_active_sites", "max_node_site_work"):
        result += ["--" + name.replace("_", "-"), str(recipe[name])]
    for name, flag in (("count", "samples"), ("start", "sample-start"), ("seed", "sample-seed"),
                       ("moves", "moves"), ("spr_seed", "spr-seed"), ("attempts", "attempts")):
        result += ["--" + flag, str(recipe[name])]
    if prefix is not None:
        result += ["--save-prefix", str(prefix)]
    return [*result, str(source)]


def immediate_binding(path):
    proof = json.loads(path.read_text())
    if proof.get("schema") != "ogi-phylo-spr-merge-measurement-v1" or proof.get("status") != "complete":
        raise ValueError("complete immediate C26 manifest required")
    result = {"proof_manifest": identity(path), "datasets": {}}
    for label in ("tiny", "real10k"):
        old = proof["input_binding"]["datasets"][label]
        if identity(Path(old["source"]["path"])) != old["source"]:
            raise ValueError("actual immediate source bytes changed")
        variants = []
        for item in old["variants"]:
            native = identity(Path(item["native"]["path"]))
            if native != {key: item["native"][key] for key in native}:
                raise ValueError("actual immediate SPR variant bytes changed")
            variants.append({"logical_id": item["logical_id"], "native": native, "transcript": item["transcript"]})
        if [item["logical_id"] for item in variants] != list(range(12, 16)):
            raise ValueError("immediate variant IDs differ from the fixed recipe")
        result["datasets"][label] = {"source": old["source"], "variants": variants,
            "common_signature": old["common_signature"], **{key: old[key] for key in ("nodes", "edges", "leaves")}}
    return result


def parse_sparse_tree(path, root_state=None):
    """Bounded sparse native reader: no N by reference-length genome matrix."""
    from test_sampling_campaign import fields
    nodes, edges, ref_id, reference = {}, [], b"", b""
    for key, value in fields(path.read_bytes()):
        if key == 1:
            record = {"mutations": []}
            for field, data in fields(value):
                if field == 5:
                    mutation = dict(fields(data)); alleles = mutation.get(3, b"")
                    if not isinstance(alleles, bytes) or any(base > 3 for base in alleles):
                        raise ValueError("nonconcrete native allele")
                    record["mutations"].append((mutation.get(1, 0), mutation.get(2, 0), tuple(alleles), mutation.get(5, b"")))
                else:
                    record[field] = data
            edges.append(record)
        elif key == 2:
            record = dict(fields(value)); node = record[1]
            if node in nodes:
                raise ValueError("duplicate native node")
            nodes[node] = record.get(2)
        elif key == 3:
            ref_id = value
        elif key == 4:
            reference = value
    if not 0 < len(nodes) <= 100000 or len(reference) > 100000 or len(edges) + 1 != len(nodes):
        raise ValueError("sparse proof tree/reference cap exceeded or not a tree")
    refs = tuple({65: 0, 67: 1, 71: 2, 84: 3}.get(base, 0) for base in reference.upper())
    outgoing, incoming = {node: [] for node in nodes}, {node: [] for node in nodes}
    for edge in edges:
        outgoing[edge[2]].append(edge); incoming[edge[4]].append(edge)
    roots = [node for node in nodes if not incoming[node]]
    if len(roots) != 1 or any(len(incoming[node]) != 1 for node in nodes if node != roots[0]):
        raise ValueError("proof topology is not singly rooted")
    initial = dict(root_state or {})
    if any(not 1 <= p <= len(refs) or not 0 <= b <= 3 or b == refs[p - 1] for p, b in initial.items()):
        raise ValueError("invalid explicit sparse proof root boundary")
    root = roots[0]; order = [root]; genomes = {root: initial}
    for node in order:
        for edge in outgoing[node]:
            child = edge[4]
            if child in genomes:
                raise ValueError("cycle or repeated child in proof tree")
            genome = genomes[node].copy()
            for position, _, alleles, _ in edge["mutations"]:
                if not 1 <= position <= len(refs):
                    raise ValueError("proof mutation outside reference")
                base = alleles[0] if alleles else 0
                if base == refs[position - 1]:
                    genome.pop(position, None)
                else:
                    genome[position] = base
            genomes[child] = genome; order.append(child)
    if len(order) != len(nodes):
        raise ValueError("unreachable proof node")
    return {"nodes": nodes, "edges": edges, "outgoing": outgoing, "incoming": incoming,
            "root": root, "order": order, "genomes": genomes, "reference": reference,
            "reference_id": ref_id, "refs": refs}


def tiny_sankoff(path, score=None, ua_score=None, candidate=None):
    """Full four-state costs plus exhaustive assignments, hard tiny caps."""
    tree = parse_sparse_tree(path)
    if len(tree["nodes"]) > 24 or len(tree["refs"]) > 8:
        raise ValueError("independent tiny Sankoff cap exceeded")
    inner = [node for node in tree["order"] if node != tree["root"] and tree["outgoing"][node]]
    if len(inner) > 8:
        raise ValueError("independent exhaustive assignment cap exceeded")
    chosen_states = {node: {} for node in tree["nodes"]}; total = ua = 0
    for position, reference in enumerate(tree["refs"], 1):
        costs, masks = {}, {}
        for node in reversed(tree["order"]):
            if not tree["outgoing"][node]:
                base = tree["genomes"][node].get(position, reference)
                costs[node] = [0 if state == base else 10**9 for state in range(4)]
            else:
                costs[node] = [sum(min(costs[edge[4]][child] + (state != child) for child in range(4))
                                   for edge in tree["outgoing"][node]) for state in range(4)]
            masks[node] = [state for state in range(4) if costs[node][state] == min(costs[node])]
        optimum = costs[tree["root"]][reference]
        exhaustive = 10**9
        for combination in product(range(4), repeat=len(inner)):
            assignment = dict(zip(inner, combination)); assignment[tree["root"]] = reference
            assignment.update((node, tree["genomes"][node].get(position, reference))
                              for node in tree["nodes"] if not tree["outgoing"][node])
            exhaustive = min(exhaustive, sum(assignment[edge[2]] != assignment[edge[4]] for edge in tree["edges"]))
        if optimum != exhaustive:
            raise ValueError("independent DP differs from exhaustive optimum")
        selected = {tree["root"]: reference}
        for node in tree["order"][1:]:
            parent = tree["incoming"][node][0][2]
            base = selected[parent] if selected[parent] in masks[node] else min(masks[node])
            selected[node] = base
        for node, base in selected.items():
            if base != reference:
                chosen_states[node][position] = base
        observed = sum(selected[edge[2]] != selected[edge[4]] for edge in tree["edges"])
        if observed != optimum:
            raise ValueError("deterministic tiny assignment is not optimal")
        total += optimum
        ua += sum(selected[edge[2]] != selected[edge[4]] for edge in tree["outgoing"][tree["root"]])
    if score is not None and (int(score) != total or int(ua_score) != ua):
        raise ValueError("score or fixed-UA component differs from exhaustive tiny science")
    if candidate is not None and parse_sparse_tree(candidate)["genomes"] != chosen_states:
        raise ValueError("actual tiny Fitch ancestral states differ from independent policy")
    return {"status": "exact_four_state_sankoff_and_exhaustive_assignments", "score": total, "ua_score": ua,
            "nodes": len(tree["nodes"]), "sites": len(tree["refs"]), "internal_variables": len(inner)}


def check_fitch_output(source_path, candidate_path, score, ua_score, root_state=None):
    """Actual sparse payload/leaf/topology checks, not a real10k optimum oracle."""
    source, candidate = parse_sparse_tree(source_path, root_state), parse_sparse_tree(candidate_path, root_state)
    for key in ("nodes", "reference", "reference_id", "root", "order"):
        if source[key] != candidate[key]:
            raise ValueError("Fitch output changed topology/sample/reference identity")
    for old, new in zip(source["edges"], candidate["edges"]):
        if any(old.get(field) != new.get(field) for field in (1, 2, 3, 4, 6)):
            raise ValueError("Fitch output changed edge ID/topology/clade/weight bits")
    count = ua = 0
    for node in source["nodes"]:
        if not source["outgoing"][node] and source["genomes"][node] != candidate["genomes"][node]:
            raise ValueError("actual Fitch leaf genome changed")
    for edge in candidate["edges"]:
        before, after = (candidate["genomes"][edge[field]] for field in (2, 4))
        expected = [(position, before.get(position, candidate["refs"][position - 1]),
                     (after.get(position, candidate["refs"][position - 1]),), b"")
                    for position in sorted(before.keys() | after.keys())
                    if before.get(position, candidate["refs"][position - 1]) != after.get(position, candidate["refs"][position - 1])]
        if expected != edge["mutations"]:
            raise ValueError("actual Fitch mutations are not exact sorted canonical endpoint differences")
        count += len(expected)
        if edge[2] == candidate["root"]:
            ua += len(expected)
    if (count, ua) != (int(score), int(ua_score)):
        raise ValueError("actual Fitch canonical mutation score/UA count differs")
    return {"status": "exact_sparse_topology_leaf_genomes_and_canonical_mutations", "score": count, "ua_score": ua}


def check_observation(record, config, recipe, binding):
    validate_native_measurements(record); scalar_stream(record)
    values = record["metrics"]; durations(values); p = "working_fitch_"
    for field in ("mode", "storage", "genomes"):
        wanted = recipe[field] if field == "genomes" else config[field]
        if values[p + field] != wanted:
            raise ValueError("requested working Fitch mode/backing was not executed")
    count = recipe["count"]
    exact = {"workers_requested": config["workers"], "workers_used": config["workers"],
        "samples": count, "sample_start": recipe["start"], "sample_seed": recipe["seed"],
        "moves_per_sample": recipe["moves"], "spr_seed": recipe["spr_seed"], "attempts": recipe["attempts"],
        "source_nodes": binding["nodes"], "source_edges": binding["edges"], "source_leaves": binding["leaves"],
        "source_preparations": 1, "executor_preparations": 1, "decoder_workers": 1,
        **{stage + "_" + status: count if status in ("submitted", "succeeded") else 0
           for stage in ("variant", "score") for status in ("submitted", "succeeded", "failed", "cancelled")},
        **{name.replace("_bytes", "_limit_bytes"): recipe[name]
           for name in ("source_bytes", "working_bytes", "score_bytes", "controller_bytes", "aggregate_bytes")},
        **{name: recipe[name] for name in ("max_nodes", "max_leaves", "tile_sites", "max_active_sites", "max_node_site_work")}}
    exact["aggregate_reserved_bytes"] = recipe["source_bytes"] + recipe["controller_bytes"] + count * (recipe["working_bytes"] + recipe["score_bytes"])
    require_ints(values, {p + key: wanted for key, wanted in exact.items()})
    if exact["aggregate_reserved_bytes"] > recipe["aggregate_bytes"]:
        raise ValueError("complete unique-owner quotas exceed aggregate admission")
    common = {}; total = ua = 0; score_job_times = []
    stage_sums = {stage: 0.0 for stage in ("score", "snapshot", "verification", "initialize")}
    initial = binding.get("common_signature", {})
    for logical in logical_ids(recipe):
        job = f"sample_{logical}_"
        for suffix in ("status", "spr_status", "fitch_status"):
            if values[job + suffix] != "succeeded":
                raise ValueError("sample/SPR/score sibling was not successfully joined")
        for suffix in (*SCIENCE_FIELDS, *("consumer_" + field for field in CONSUMER_FIELDS)):
            key = job + suffix
            if key in initial and values[key] != initial[key]:
                raise ValueError("same-ID initial sampled science differs from immediate source proof")
            common[key] = values[key]
        require_ints(values, {job + "spr_initial_rng_state": keyed_seed(recipe["spr_seed"], logical),
                             job + "spr_completed_moves": recipe["moves"]})
        for field in (*STABLE_WORK, "final_rng_state", "completed_moves", "initial_rng_state"):
            key = job + "spr_" + (field if field.endswith("rng_state") or field == "completed_moves" else "working_" + field)
            if key in initial and values[key] != initial[key]:
                raise ValueError("same-ID complete SPR work differs from immediate source proof")
            common[key] = values[key]
        accepted = transcript(values, logical, recipe["moves"])
        if "variants" in binding and accepted != next(item["transcript"] for item in binding["variants"] if item["logical_id"] == logical):
            raise ValueError("complete accepted SPR transcript differs from retained science")
        common[job + "moves"] = accepted
        for field in ("score", "ua_score", "nodes", "edges", "leaves"):
            key = job + "fitch_" + field
            common[key] = values[key]
        n, e, leaf, sites, score, component = (int(values[job + "fitch_" + field])
            for field in ("nodes", "edges", "leaves", "active_sites", "score", "ua_score"))
        if n != e + 1 or n > recipe["max_nodes"] or leaf != binding["leaves"] or leaf > recipe["max_leaves"]:
            raise ValueError("scoring input topology/leaf caps differ")
        if not 0 <= component <= score or sites > recipe["max_active_sites"] or n * sites > recipe["max_node_site_work"]:
            raise ValueError("scoring score/site/work caps differ")
        passes = 1 if config["mode"] == "direct" else 2
        require_ints(values, {job + "fitch_dp_passes": passes,
            job + "fitch_tiles": passes * ((sites + recipe["tile_sites"] - 1) // recipe["tile_sites"]),
            job + "fitch_node_site_cells": passes * n * sites,
            job + "fitch_edge_site_cells": passes * e * sites,
            job + "fitch_leaf_lookups": passes * leaf * sites})
        verified = {"nodes": n, "edges": e, "leaves": leaf, "active_sites": sites,
                    "score": score, "ua_score": component,
                    "tiles": (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"],
                    "node_site_cells": n * sites, "edge_site_cells": e * sites}
        require_ints(values, {job + "fitch_validation_" + field: value if config["mode"] == "snapshot" else 0
                             for field, value in verified.items()})
        job_times = {stage: float(values[job + "fitch_" + stage + "_seconds"]) for stage in stage_sums}
        job_total = float(values[job + "fitch_total_seconds"])
        if sum(job_times.values()) > job_total + 6e-9:
            raise ValueError("private score phases exceed private synchronous job time")
        for stage, duration in job_times.items():
            stage_sums[stage] += duration
        score_job_times.append(job_total)
        total += score; ua += component
    require_ints(values, {p + "score": total, p + "ua_score": ua})
    scoring_wall = float(values[p + "scoring_seconds"])
    if max(score_job_times) > scoring_wall + 2e-9 or sum(score_job_times) > config["workers"] * scoring_wall + (count + 1) * 1e-9:
        raise ValueError("summed private synchronous score work exceeds parallel wall envelope")
    for stage, actual_sum in stage_sums.items():
        if abs(actual_sum - float(values[p + stage + "_work_seconds"])) > (count + 1) * 1e-9:
            raise ValueError("summed private score phases differ from complete sibling journal")
    owners = {"source_budget": recipe["source_bytes"], "controller_budget": recipe["controller_bytes"],
              **{f"job_{logical}_working_budget": recipe["working_bytes"] for logical in logical_ids(recipe)},
              **{f"job_{logical}_score_budget": recipe["score_bytes"] for logical in logical_ids(recipe)}}
    for owner, limit in owners.items():
        require_ints(values, {p + owner + "_limit_bytes": limit})
        live, peak, scratch = (int(values[p + owner + "_" + field])
                              for field in ("owned_live_bytes", "owned_peak_bytes", "scratch_peak_bytes"))
        if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
            raise ValueError("unique owner live/peak/scratch exceeds its budget")
        if config["mode"] == "direct" and owner.endswith("_score_budget") and live:
            raise ValueError("direct score-only query retained scratch or hidden output")
    for summary, field in (("owned_live_bytes", "owned_live_bytes"), ("owned_peak_upper_bound_bytes", "owned_peak_bytes"),
                           ("scratch_peak_upper_bound_bytes", "scratch_peak_bytes"), ("allocation_count", "allocation_count"),
                           ("tracked_copy_bytes", "tracked_copy_bytes")):
        require_ints(values, {p + summary: sum(int(values[p + owner + "_" + field]) for owner in owners)})
    if not 0 < int(values[p + "owned_live_bytes"]) <= int(values[p + "owned_peak_upper_bound_bytes"]) <= exact["aggregate_reserved_bytes"]:
        raise ValueError("complete unique-owner current/peak/quota envelope differs")
    require_ints(values, {p + "runtime_virtual_bytes": int(values[p + "queue_bytes"])})
    if (int(values[p + "queue_bytes"]) <= 0 or int(values[p + "worker_stack_bytes"]) < config["workers"] * (256 << 10)
            or min(int(values[p + field]) for field in ("frame_bytes", "scope_bytes", "runtime_control_bytes")) <= 0):
        raise ValueError("prepared runtime omitted bounded queue/frame/scope/stack storage")
    for owner in ("source", "view", "working", "projection", "output"):
        planned, reserved = (int(values[p + owner + "_" + field]) for field in ("planned_bytes", "reserved_bytes"))
        if not 0 <= planned <= reserved:
            raise ValueError("logical planned bytes exceed allocator reservation")
    arena = 4 << 30 if config["storage"] == "cdra" else 0
    require_ints(values, {p + "source_virtual_bytes": arena, p + "view_virtual_bytes": count * arena,
                         p + "working_virtual_bytes": count * arena,
                         p + "projection_virtual_bytes": count * arena if config["mode"] == "snapshot" else 0,
                         p + "output_virtual_bytes": count * arena if config["mode"] == "snapshot" else 0})
    if config["mode"] == "direct":
        require_ints(values, {p + owner + "_" + field: 0 for owner in ("projection", "output")
                             for field in ("planned_bytes", "reserved_bytes", "index_bytes", "virtual_bytes")})
        if any(stage_sums[stage] for stage in ("snapshot", "verification", "initialize")):
            raise ValueError("direct score-only query reported snapshot/reassignment setup work")
    phases = ("source_load", "source_prepare", "runtime_prepare", "sampling", "variants", "scoring")
    if abs(sum(float(values[p + phase + "_seconds"]) for phase in phases) - float(values[p + "total_seconds"])) > 1e-8:
        raise ValueError("disjoint whole-pipeline phases do not partition wall time")
    # Exact within each configuration; direct leaf discovery and old Fitch's
    # expanded mutation discovery intentionally need not do identical work.
    stable = {key: value for key, value in values.items()
              if not key.endswith(("_seconds", "_rss_kib", "_faults", "_context_switches"))}
    return common, stable


def audit_artifacts(prefix, config, recipe, values, binding, tiny=False):
    artifacts, checks = [], []; expected = {Path(str(prefix) + ".moves.tsv")}
    moves = next(iter(expected))
    if moves.read_text() != expected_move_log(values, recipe):
        raise ValueError("actual combined complete move log differs from stdout")
    artifacts.append({"kind": "moves", **identity(moves)})
    for logical in logical_ids(recipe):
        source = Path(f"{prefix}.{logical}.working.pb"); expected.add(source)
        if "variants" in binding:
            retained = next(item["native"] for item in binding["variants"] if item["logical_id"] == logical)
            if not files_equal(source, Path(retained["path"])):
                raise ValueError("actual retained working snapshot differs from immediate SPR variant bytes")
        artifacts.append({"kind": "working", "logical_id": logical, **identity(source)})
        job = f"sample_{logical}_fitch_"; candidate = None
        if config["mode"] == "snapshot":
            candidate = Path(f"{prefix}.{logical}.fitch.pb"); expected.add(candidate)
            checks.append({"logical_id": logical, **check_fitch_output(source, candidate, values[job + "score"], values[job + "ua_score"])})
            artifacts.append({"kind": "fitch", "logical_id": logical, **identity(candidate)})
        if tiny:
            checks.append({"logical_id": logical, **tiny_sankoff(source, values[job + "score"], values[job + "ua_score"], candidate)})
    if set(prefix.parent.glob(prefix.name + ".*")) != expected:
        raise ValueError("missing or unexpected proof export")
    return artifacts, checks


def observation(record):
    result = {key: float(value) if key.endswith("_seconds") else int(value)
              for key, value in record["metrics"].items()
              if key.endswith(("_seconds", "_bytes", "_count", "_score", "_sites", "_cells"))}
    result.update({key: float(value) if key.endswith("_seconds") else int(value)
                   for key, value in record["native_measurements"].items()
                   if key in ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    result["total_seconds"] = float(record["metrics"]["working_fitch_total_seconds"])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("workload", "input-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    args = parser.parse_args(); recipe = fixed_recipe()
    output, evidence, prior = args.output.resolve(), args.evidence_directory.resolve(), args.input_proof_manifest.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    programs = {"workload": args.workload.resolve(), "runner": args.runner.resolve() if args.runner else args.workload.resolve().parent / "ogi_phylo_measure"}
    directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve()}
    manifest = raw = None; sequence = 0; owned = False

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    def invoke(command, phase, config, **extra):
        nonlocal sequence
        packet = run_command(command, programs["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
        sequence += 1
        raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
            "execution_limits": {key: recipe[key] for key in ("timeout_seconds", "address_space_bytes")}, **extra, **packet}, sort_keys=True) + "\n")
        raw.flush(); validate_native_measurements(packet); scalar_stream(packet)
        return packet, sequence

    def identities():
        return ({name: identity(path) | {"build": build_identity(path)} for name, path in programs.items()},
                {name: source_identity(path) for name, path in directories.items()}, immediate_binding(prior))

    try:
        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("exclusive epoch exists; retain it and choose new paths")
            output.parent.mkdir(parents=True, exist_ok=True); evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True; raw = raw_path.open("x")
        else:
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared"
                    or manifest.get("recipe") != recipe or manifest.get("configurations") != CONFIGURATIONS):
                raise ValueError("complete matching separate preparation required")
            if output.exists() or failure_path.exists() or identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("completed/failed/modified epoch cannot restart")
            sequence = manifest["raw_records"]; owned = True; raw = raw_path.open("a")
        executable_binding, source_binding, inputs = identities()
        sys.path.insert(0, str(args.source.resolve() / "tests"))

        def recheck():
            current_programs, current_sources, current_inputs = identities()
            if executable_binding != current_programs or not same_sources(source_binding, current_sources) or inputs != current_inputs:
                raise ValueError("frozen program/source/actual input changed")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    if identity(Path(artifact["path"])) != {key: artifact[key] for key in ("path", "bytes", "sha256")}:
                        raise ValueError("prepared actual proof artifact changed")

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=executable_binding, sources=source_binding, input_binding=inputs,
                comparison_policy="same source-view samples and keyed SPR edits; direct one-pass score versus snapshot plus old verified ancestral reassignment",
                proof_policy="complete retained input native bytes/transcripts; exhaustive tiny four-state optimum and deterministic UA; real10k old Fitch validation and actual sparse topology/leaf/canonical-output checks",
                timing_policy="no exports in timing children; input/source prep, sampling, retained SPR initialization/moves/validation, scoring included; final owner destruction excluded",
                failure_policy="append every terminal child before checking; retain all failures/outliers; no redraw or restart",
                order="snapshot/direct within each backing/P1/P4; reverse complete order on measured repetition2",
                cache_policy="ordinary warm filesystem cache, shared development host; no host/percentage/allocator-win gate",
                not_claimed="independent real10k global optimum oracle, full20B dense Fitch, scored search, cumulative source evolution, production qualification")
            save()
            for label, binding in inputs["datasets"].items():
                canonical_common = None; canonical_files = canonical_outputs = None
                for config in CONFIGURATIONS:
                    prefix = evidence / f"{label}-{config['storage']}-workers-{config['workers']}-{config['mode']}"
                    packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe, prefix), "prevalidation", config, dataset=label)
                    common, stable = check_observation(packet, config, recipe, binding)
                    if canonical_common is not None and common != canonical_common:
                        raise ValueError("same score/topology/SPR science differs across paths/backings/workers")
                    canonical_common = common
                    artifacts, checks = audit_artifacts(prefix, config, recipe, packet["metrics"], binding, label == "tiny")
                    actual_files = {item["logical_id"]: Path(item["path"]) for item in artifacts if item["kind"] == "working"}
                    if canonical_files is not None and any(not files_equal(actual_files[i], canonical_files[i]) for i in logical_ids(recipe)):
                        raise ValueError("complete working input native bytes differ across configurations")
                    canonical_files = actual_files
                    if config["mode"] == "snapshot":
                        actual_outputs = {item["logical_id"]: Path(item["path"]) for item in artifacts if item["kind"] == "fitch"}
                        if canonical_outputs is not None and any(not files_equal(actual_outputs[i], canonical_outputs[i]) for i in logical_ids(recipe)):
                            raise ValueError("complete old Fitch native output bytes differ across configurations")
                        canonical_outputs = actual_outputs
                    manifest["prevalidation"].append({"dataset": label, "configuration": config, "raw_sequence": raw_id,
                        "common_signature": common, "work_signature": stable,
                        "common_signature_sha256": digest_signature(common), "work_signature_sha256": digest_signature(stable),
                        "artifacts": artifacts, "actual_output_checks": checks})
                    save(); print("prevalidated " + prefix.name, file=sys.stderr, flush=True)
            recheck()
            if sequence != 16 or sum(len(item["artifacts"]) for item in manifest["prevalidation"]) != 112:
                raise ValueError("frozen preparation child/artifact coverage differs")
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), proof_artifacts=112)
            save(); return 0
        if (manifest["executables"] != executable_binding or not same_sources(manifest["sources"], source_binding)
                or manifest["input_binding"] != inputs or sequence != 16 or len(manifest["prevalidation"]) != 16):
            raise ValueError("measurement program/source/input/preparation coverage changed")
        recheck(); manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat()); save()
        binding = inputs["datasets"]["real10k"]

        def observe(config, phase, **order):
            packet, raw_id = invoke(command_for(programs["workload"], Path(binding["source"]["path"]), config, recipe), phase, config, **order)
            common, stable = check_observation(packet, config, recipe, binding)
            proof = next(item for item in manifest["prevalidation"] if item["dataset"] == "real10k" and item["configuration"] == config)
            if common != proof["common_signature"] or stable != proof["work_signature"]:
                raise ValueError("timed exact science/deterministic work differs from prepared proof")
            return {**config, "raw_sequence": raw_id, **observation(packet)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        measured = []
        for repetition in range(1, recipe["rounds"] + 1):
            ordered = CONFIGURATIONS if repetition % 2 else list(reversed(CONFIGURATIONS))
            for order, config in enumerate(ordered, 1):
                row = observe(config, "measured", round=repetition, order=order)
                measured.append({"round": repetition, "order": order, "input_sha256": binding["source"]["sha256"],
                    "executable_sha256": executable_binding["workload"]["sha256"], **row})
                print(f"repetition {repetition}: {config}: whole {row['total_seconds']:.6f}s", file=sys.stderr, flush=True)
        manifest.update(timing_finished_utc=datetime.now(timezone.utc).isoformat()); save(); recheck()
        leading = ["round", "order", "mode", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in measured)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n"); writer.writeheader(); writer.writerows(measured)
        if sequence != 48:
            raise ValueError("frozen complete native child coverage differs")
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=24,
            warmup_rows=8, raw_records=sequence, timed_artifacts=0, total_new_artifacts=112,
            raw_final_identity=identity(raw_path), output_identity=identity(output))
        save(); return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                traceback=traceback.format_exc(), failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"working Fitch benchmark failed: {failure}", file=sys.stderr, flush=True); return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
