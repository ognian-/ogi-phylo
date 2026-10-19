#!/usr/bin/env python3
"""Frozen bounded anchored-clade proofs followed by the full20B P1/P4 matrix.

Prepare all science before measuring. Python reconstructs only bounded local
artifacts and the real10k control; full20B uses its retained sparse source
inventory and the independent native local oracle, never dense global Fitch or
a giant graph text comparison. Existing acquisition epochs are never restarted.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import platform
import sys
import traceback

from anchor_evidence import full_variant, parse_tree, prove_bounded_exports, read_anchor_map, read_jobs
from benchmark_loaders import build_identity, source_identity
from benchmark_scored_spr import input_binding as control_input_binding, same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import Graph, compare
from scored_spr_evidence import draw, keyed_seed, proposal_rejection, tree_topology

SCHEMA = "ogi-phylo-anchored-clade-measurement-v1"
FULL = {"bytes": 56181107, "sha256": "fafa1a337a5265cbef6e0d3d62821ba41aa2bcf4087e5af9d86932e9973a6925",
        "nodes": 772581, "edges": 772580, "leaves": 588825}
CONVERSION_SHA = "87f1dc8fcfe0d3c30087ae513a2e25d9194d73b4731e025163a3e793f60d2775"
INVENTORY_SHA = "39eaaffd9d462583a5b82e9f059f6d33365b60e6608377787bfaf4db101f46e8"
CONTROL_SHA = "4638ee43db342523fc55d98cd2ab720cb59e449c78457331cd9ccda5f9a65c74"
CONTROL_PROOF_SHA = "b975ddfdac7f4d25eed362992eb4830214772c7530a348345fb84f2929677dd2"
ANCHORS = [2770, 4163, 6936, 8212]
SCOUT = [{"anchor": anchor, "nodes": nodes, "leaves": leaves, "active_sites": sites}
         for anchor, nodes, leaves, sites in zip(ANCHORS, (648, 344, 507, 426), (465, 256, 380, 334), (981, 426, 725, 503))]
CONFIGURATIONS = [{"storage": pool, "genomes": "shared", "anchor_workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)]
BUDGET_FIELDS = ("limit_bytes", "owned_live_bytes", "owned_peak_bytes", "scratch_owned_peak_bytes", "allocation_count", "tracked_copy_bytes")
PRIVATE = ("fragment", "normalized", "snapshot", "output")


def scalar_stream(record):
    pairs = [line.split("\t") for line in record["stdout"].splitlines()]
    if (not pairs or any(len(p) != 2 or not p[0] for p in pairs)
            or len({p[0] for p in pairs}) != len(pairs) or dict(pairs) != record["metrics"]):
        raise ValueError("anchored CLI emitted duplicate or malformed scalar keys")


def full_input_binding(native, conversion_path):
    actual, converted = identity(native), identity(conversion_path)
    if any(actual[k] != FULL[k] for k in ("bytes", "sha256")) or converted["sha256"] != CONVERSION_SHA:
        raise ValueError("full20B original source/conversion differs from the retained C4 lineage")
    proof = json.loads(conversion_path.read_text())
    if proof.get("status") != "verified" or proof["output_identities"]["native"] != actual:
        raise ValueError("requested full20B file is not the original complete converted SOURCE tree")
    policy = proof["policy"]
    if any(policy[k] for k in ("binarize", "implicit_merge", "trim")) or policy["subtree_leaf_cap"] is not None:
        raise ValueError("C4 conversion was not the complete original source tree")
    inventory = proof["output_identities"]["inventory"]
    if inventory["sha256"] != INVENTORY_SHA or identity(Path(inventory["path"])) != inventory:
        raise ValueError("retained full20B scientific source inventory changed")
    upstream = {}
    for name, item in proof["original_inputs"].items():
        current = identity(Path(item["path"]))
        if any(current[k] != item[k] for k in ("path", "bytes", "sha256")):
            raise ValueError("original C4 MAT/reference bytes changed")
        upstream[name] = item
    raw_reference = proof["raw_reference"]
    if identity(Path(raw_reference["path"])) != raw_reference:
        raise ValueError("C4 decoded reference bytes changed")
    science = proof["conversion"]["metrics"]
    if any(int(science[k]) != FULL[k] for k in ("nodes", "edges", "leaves")):
        raise ValueError("retained complete-source science differs")
    return {"identity": actual, "proof_manifest": converted, "inventory": inventory,
            "original_inputs": upstream, "raw_reference": raw_reference,
            "nodes": FULL["nodes"], "edges": FULL["edges"], "leaves": FULL["leaves"],
            "source_policy": "original untrimmed source TREE; no later merged-DAG substitution"}


def work_signature(values):
    # Export charges and executor/controller differences are separate resource
    # scopes. Every deterministic local counter/proposal and merge/snapshot
    # counter remains in this signature, including private budget observations.
    prefixes = ("anchor_job_", "anchor_scored_spr_", "merge_", "snapshot_", "source_graph_", "final_graph_")
    fields = ("source_nodes", "source_edges", "source_leaves", "reference_length", "nodes", "edges", "leaves",
              "anchor_jobs", "anchor_distinct_requested", "anchor_generation", "anchor_seed", "anchor_attempts",
              "anchor_improved", "anchor_committed", "anchor_exhausted", "anchor_succeeded", "anchor_failed", "anchor_cancelled")
    return {k: v for k, v in values.items() if not k.endswith("_seconds") and (k in fields or k.startswith(prefixes))}


def ledger_from_metrics(values, count=4):
    rows = []
    for i in range(count):
        p, c = f"anchor_job_{i}_", f"anchor_scored_spr_{i}_"
        rows.append({"id": i, "anchor": int(values[p + "anchor"]), "generation": int(values[p + "generation"]),
            "status": values[p + "status"], "candidate_status": values[c + "status"],
            **{k: int(values[p + k]) for k in ("original_score", "normalized_score", "selected_score", "selected_candidate", "improved", "committed")},
            "candidate_score": int(values[c + "score"]),
            **{k: int(values[c + k]) for k in ("initial_state", "final_state", "attempted", "rejected", "accepted", "src", "dst")}})
    return rows


def check_fitch(values, prefix, n, e, leaves, sites, recipe):
    tiles = (sites + recipe["tile_sites"] - 1) // recipe["tile_sites"]
    expected = {"nodes": n, "edges": e, "leaves": leaves, "active_sites": sites, "dp_passes": 2,
        "tiles": 2 * tiles, "node_site_cells": 2 * n * sites, "edge_site_cells": 2 * e * sites,
        "leaf_lookups": 2 * leaves * sites, "validation_nodes": n, "validation_edges": e,
        "validation_leaves": leaves, "validation_active_sites": sites, "validation_tiles": tiles,
        "validation_node_site_cells": n * sites, "validation_edge_site_cells": e * sites,
        "validation_score": int(values[prefix + "score"]), "validation_ua_score": int(values[prefix + "ua_score"]),
        "mutations": int(values[prefix + "score"]), "alleles": int(values[prefix + "score"])}
    if sites > recipe["max_active_sites"] or n * sites > recipe["max_node_site_work"]:
        raise ValueError("anchored local node/site admission cap exceeded")
    if any(int(values[prefix + k]) != v for k, v in expected.items()):
        raise ValueError("complete local two-pass Fitch/validation work differs")


def check_metrics(values, config, recipe, binding, anchors=None, exported=False):
    if (values["operation"] != "anchored_spr" or values["storage"] != config["storage"] or values["genomes"] != "shared"):
        raise ValueError("child did not execute requested anchored source/policy")
    exact = {"source_nodes": binding["nodes"], "source_edges": binding["edges"], "source_leaves": binding["leaves"],
        "leaves": binding["leaves"], "anchor_jobs": 4, "anchor_workers_requested": config["anchor_workers"],
        "anchor_workers_used": config["anchor_workers"], "anchor_generation": recipe["generation"], "anchor_seed": recipe["seed"],
        "anchor_attempts": recipe["max_attempts"], "anchor_job_bytes": recipe["job_bytes"], "anchor_merge_bytes": recipe["merge_bytes"],
        "anchor_tile_sites": recipe["tile_sites"], "anchor_max_active_sites": recipe["max_active_sites"],
        "anchor_max_node_site_work": recipe["max_node_site_work"], "anchor_succeeded": 4, "anchor_failed": 0, "anchor_cancelled": 0,
        "anchor_controller_limit_bytes": recipe["aggregate_bytes"], "anchor_merge_limit_bytes": recipe["merge_bytes"],
        "anchor_aggregate_admission_bytes": recipe["aggregate_bytes"], "aggregate_reserved_bytes": recipe["aggregate_bytes"],
        "snapshot_calls": 1, "snapshot_failures": 0}
    if any(int(values[k]) != v for k, v in exact.items()):
        raise ValueError("anchored fixed recipe/source/success fields differ")
    for key, value in values.items():
        if key.endswith("_seconds") and (not math.isfinite(float(value)) or float(value) < 0):
            raise ValueError("invalid anchored phase duration: " + key)
    rows = ledger_from_metrics(values)
    if anchors is not None and [row["anchor"] for row in rows] != anchors:
        raise ValueError("actual source clades differ from frozen explicit anchors")
    private_prefixes = []
    working_virtual = local_nodes = local_edges = outside_nodes = outside_edges = logical_nodes = logical_edges = 0
    for row in rows:
        i, p, c = row["id"], f"anchor_job_{row['id']}_", f"anchor_scored_spr_{row['id']}_"
        if row["status"] != "succeeded" or row["candidate_status"] not in ("scored", "exhausted"):
            raise ValueError("anchored job did not finish with a usable result")
        if row["generation"] != recipe["generation"]:
            raise ValueError("anchored job generation differs")
        old, normal, candidate = row["original_score"], row["normalized_score"], row["candidate_score"]
        use_candidate = row["candidate_status"] == "scored" and candidate < normal
        selected = candidate if use_candidate else normal
        if (normal > old or row["selected_score"] != selected or row["selected_candidate"] != use_candidate
                or row["improved"] != (selected < old) or row["committed"] != row["improved"]):
            raise ValueError("anchored normalization/candidate strict selection differs")
        n, e, leaves = (int(values[p + "extraction_" + k]) for k in ("nodes", "edges", "leaves"))
        if n != e + 1 or int(values[p + "preorder_end"]) - int(values[p + "preorder_begin"]) != n - 1:
            raise ValueError("anchor closure interval/fragment geometry differs")
        if any(int(values[p + "fragment_" + k]) != v for k, v in (("nodes", n), ("edges", e))):
            raise ValueError("extracted owned graph geometry differs")
        sites = int(values[p + "normalization_active_sites"])
        check_fitch(values, p + "normalization_", n, e, leaves, sites, recipe)
        if int(values[p + "normalization_source_score"]) != old or int(values[p + "normalization_score"]) != normal:
            raise ValueError("normalization metrics do not bind original/normalized objectives")
        for kind in PRIVATE:
            prefix = p + kind + "_"
            private_prefixes.append(prefix)
            if int(values[prefix + "limit_bytes"]) != recipe["job_bytes"]:
                raise ValueError("one of FOUR private graph budgets differs")
        for a, b in ((p + "snapshot_", c + "work_"), (p + "output_", c + "output_")):
            if any(values[a + field] != values[b + field] for field in BUDGET_FIELDS[1:]):
                raise ValueError("duplicate candidate budget reports disagree")
        if row["candidate_status"] == "scored":
            cn, ce = int(values[p + "output_nodes"]), int(values[p + "output_edges"])
            check_fitch(values, c, cn, ce, leaves, int(values[c + "active_sites"]), recipe)
            if int(values[c + "source_score"]) < candidate or int(values[c + "error_code"]) or int(values[c + "error_offset"]):
                raise ValueError("anchored candidate optimum/error observations differ")
        else:
            cn, ce = n, e
            if row["attempted"] != recipe["max_attempts"] or row["accepted"] or row["candidate_score"]:
                raise ValueError("anchored explicit proposal exhaustion differs")
        if row["committed"]:
            chosen_n = int(values[p + ("output_nodes" if use_candidate else "normalized_nodes")])
            chosen_e = int(values[p + ("output_edges" if use_candidate else "normalized_edges")])
            local_nodes += chosen_n - 1
            local_edges += chosen_e
            outside_nodes += binding["nodes"] - (n - 1)
            outside_edges += binding["edges"] - (n - 1)
            logical_nodes += binding["nodes"] - (n - 1) + chosen_n - 1
            logical_edges += binding["edges"] - (n - 1) + chosen_e
        working_virtual += int(values[c + "working_virtual_bytes"])
        if float(values[p + "extraction_seconds"]) + float(values[p + "normalization_seconds"]) + float(values[c + "candidate_total_seconds"]) > float(values[p + "total_seconds"]) + 1e-7:
            raise ValueError("job phase work exceeds job wall time")
        if float(values[p + "total_seconds"]) > float(values["anchor_batch_seconds"]) + 1e-7:
            raise ValueError("one job exceeds joined batch wall time")
    committed = sum(row["committed"] for row in rows)
    counts = {"anchor_improved": committed, "anchor_committed": committed,
        "anchor_exhausted": sum(row["candidate_status"] == "exhausted" for row in rows),
        "merge_graphs_added": committed + 1, "merge_anchored_calls": committed, "merge_anchored_successes": committed,
        "merge_anchored_failures": 0, "merge_anchored_local_nodes": local_nodes, "merge_anchored_local_edges": local_edges,
        "merge_anchored_outside_node_scans": committed * binding["nodes"], "merge_anchored_outside_edge_scans": committed * binding["edges"],
        "merge_anchored_outside_nodes": outside_nodes, "merge_anchored_outside_edges": outside_edges,
        "merge_anchored_logical_nodes": logical_nodes, "merge_anchored_logical_edges": logical_edges,
        "merge_source_nodes": binding["nodes"] + logical_nodes, "merge_source_edges": binding["edges"] + logical_edges,
        "merge_anchored_projection_edges": local_nodes}
    if any(int(values[k]) != v for k, v in counts.items()):
        raise ValueError("local projection/eager exterior occurrence accounting differs")
    all_prefixes = ["anchor_controller_", "anchor_merge_", "anchor_final_", "anchor_export_", *private_prefixes]
    for prefix in all_prefixes:
        limit, live, peak, scratch = (int(values[prefix + k]) for k in BUDGET_FIELDS[:4])
        if not 0 <= live <= peak <= limit or not 0 <= scratch <= peak:
            raise ValueError("owned/scratch accounting exceeds its unique budget: " + prefix)
    sums = {"owned_live_bytes": "owned_live_bytes", "owned_peak_upper_bound_bytes": "owned_peak_bytes",
            "scratch_peak_upper_bound_bytes": "scratch_owned_peak_bytes", "allocation_count": "allocation_count", "tracked_copy_bytes": "tracked_copy_bytes"}
    if any(int(values[out]) != sum(int(values[p + field]) for p in all_prefixes) for out, field in sums.items()):
        raise ValueError("global once-per-budget resource accounting differs")
    live = int(values["owned_live_bytes"])
    if live > recipe["aggregate_bytes"]:
        raise ValueError("actual retained live charges exceed aggregate cap")
    controller = int(values["anchor_controller_owned_live_bytes"])
    admission = controller + 16 * recipe["job_bytes"] + int(values["anchor_control_bytes"])
    if int(values["anchor_batch_aggregate_reserved_bytes"]) != admission or admission + recipe["merge_bytes"] > recipe["aggregate_bytes"]:
        raise ValueError("source/atlas/controller counted once plus FOUR private quotas/job admission differs")
    before_final = controller + int(values["anchor_merge_owned_live_bytes"]) + sum(int(values[p + "owned_live_bytes"]) for p in private_prefixes)
    if int(values["anchor_final_limit_bytes"]) != recipe["aggregate_bytes"] - before_final:
        raise ValueError("final snapshot did not use remaining aggregate quota")
    export_limit = recipe["aggregate_bytes"] - live if exported else 0
    if int(values["anchor_export_limit_bytes"]) != export_limit:
        raise ValueError("export quota did not use its distinct remaining-budget scope")
    if not exported and any(int(values["anchor_export_" + k]) for k in BUDGET_FIELDS):
        raise ValueError("no-export observation retained export allocation/charges")
    queue = int(values["anchor_queue_bytes"])
    if queue <= 0 or int(values["anchor_queue_capacity"]) != queue:
        raise ValueError("planned queue byte capacity differs")
    graph_prefixes = ["source_graph_", "final_graph_", *private_prefixes]
    merger_virtual = 4 << 30 if config["storage"] == "cdra" else 0
    retained_virtual = merger_virtual + sum(int(values[p + "virtual_bytes"]) for p in graph_prefixes)
    if int(values["virtual_arena_bytes"]) != retained_virtual:
        raise ValueError("retained virtual arenas differ from distinct graph/merger owners")
    if int(values["acquired_virtual_arena_bytes"]) != retained_virtual + working_virtual + queue:
        raise ValueError("acquired virtual history omitted released working arenas/runtime queue")
    candidate_stage = retained_virtual - int(values["final_graph_virtual_bytes"]) + working_virtual + queue
    if int(values["virtual_arena_peak_upper_bound_bytes"]) != max(candidate_stage, retained_virtual):
        raise ValueError("candidate/final stage virtual upper bound differs")
    if float(values["anchor_prepare_seconds"]) + float(values["anchor_batch_seconds"]) > float(values["anchor_dispatch_seconds"]) + 1e-7:
        raise ValueError("executor preparation/batch exceed dispatch wall time")
    phases = ("source_stage_seconds", "anchor_dispatch_seconds", "anchor_commit_seconds", "anchor_final_snapshot_seconds", "anchor_final_validation_seconds", "export_seconds")
    if abs(sum(float(values[k]) for k in phases) - float(values["total_seconds"])) > 1e-7:
        raise ValueError("disjoint application phases do not cover total time")
    return work_signature(values)


def check_proposals(values, row, topology, recipe):
    prefix = f"anchor_scored_spr_{row['id']}_"
    state = keyed_seed(recipe["seed"], row["id"])
    if row["initial_state"] != state:
        raise ValueError("anchored logical-ID keyed seed differs")
    accepted = None
    for attempt in range(1, recipe["max_attempts"] + 1):
        before = state
        state, a = draw(state)
        state, b = draw(state)
        src, dst = a % topology["nodes"], b % topology["nodes"]
        code, offset = proposal_rejection(topology, src, dst)
        expected = {"state_before": before, "state_after": state, "src": src, "dst": dst,
                    "code": code, "offset": offset, "accepted": int(not code)}
        if any(int(values[f"{prefix}proposal_{attempt}_{k}"]) != v for k, v in expected.items()):
            raise ValueError("independent complete RNG/pair/rejection replay differs")
        if not code:
            accepted = src, dst
            break
    if (row["attempted"] != attempt or row["final_state"] != state or row["accepted"] != bool(accepted)
            or row["rejected"] != attempt - bool(accepted) or (accepted and accepted != (row["src"], row["dst"]))):
        raise ValueError("proposal reduction does not bind complete RNG replay")
    if row["candidate_status"] != ("scored" if accepted else "exhausted"):
        raise ValueError("candidate status differs from independent proposal replay")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "source-verifier", "larch2", "input-proof-manifest", "control-input", "control-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--anchors", required=True, help="four frozen source runtime node IDs, comma separated")
    parser.add_argument("--seed", type=int, default=1979)
    parser.add_argument("--generation", type=int, default=1)
    parser.add_argument("--max-attempts", type=int, default=64)
    parser.add_argument("--tile-sites", type=int, default=16)
    parser.add_argument("--max-active-sites", type=int, default=1000000)
    parser.add_argument("--max-node-site-work", type=int, default=1000000000)
    parser.add_argument("--min-leaves", type=int, default=256)
    parser.add_argument("--max-leaves", type=int, default=1024)
    parser.add_argument("--job-bytes", type=int, default=128 << 20)
    parser.add_argument("--merge-bytes", type=int, default=2 << 30)
    parser.add_argument("--memory-bytes", type=int, default=8 << 30)
    parser.add_argument("--address-space-bytes", type=int, default=128 << 30)
    parser.add_argument("--proof-timeout", type=int, default=21600)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--phase", required=True, choices=("prepare", "measure"))
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    owned, sequence = False, 0
    output = args.output.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    try:
        anchors = list(map(int, args.anchors.split(",")))
        if (anchors != ANCHORS
                or (args.rounds, args.warmups) != (3, 1) or not 0 <= args.seed < 1 << 64 or not 0 <= args.generation < 1 << 64
                or args.min_leaves < 2 or args.max_leaves < args.min_leaves
                or min(args.max_attempts, args.tile_sites, args.max_active_sites, args.max_node_site_work,
                       args.job_bytes, args.merge_bytes, args.memory_bytes, args.address_space_bytes, args.proof_timeout) < 1):
            raise ValueError("invalid frozen four-anchor recipe or required 12-row/4-warmup matrix")
        if (args.seed, args.generation, args.max_attempts, args.tile_sites, args.max_active_sites,
                args.max_node_site_work, args.min_leaves, args.max_leaves, args.job_bytes,
                args.merge_bytes, args.memory_bytes, args.address_space_bytes, args.proof_timeout) != (
                    1979, 1, 64, 16, 1000000, 1000000000, 256, 1024, 128 << 20, 2 << 30, 8 << 30, 128 << 30, 21600):
            raise ValueError("Campaign17 requires the explicit scouted anchors and frozen quota recipe")
        native, control_input = args.input.resolve(), args.control_input.resolve()
        evidence = args.evidence_directory.resolve()
        executable = args.ogi.resolve()
        paths = {"ogi": executable, "verifier": args.verifier.resolve(), "source_verifier": args.source_verifier.resolve(),
                 "larch2": args.larch2.resolve(), "runner": args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"}
        recipe = {"count": 4, "anchors": anchors, "scouted_clades": SCOUT, "seed": args.seed, "generation": args.generation, "decoder_workers": 1,
            "max_attempts": args.max_attempts, "tile_sites": args.tile_sites, "max_active_sites": args.max_active_sites,
            "max_node_site_work": args.max_node_site_work, "min_leaves": args.min_leaves, "max_leaves": args.max_leaves,
            "job_bytes": args.job_bytes, "private_budgets_per_job": 4, "merge_bytes": args.merge_bytes,
            "aggregate_bytes": args.memory_bytes, "address_space_bytes": args.address_space_bytes,
            "proof_timeout_seconds": args.proof_timeout, "rounds": 3, "warmups": 1}

        def cli(config, input_path=native, prefix=None, selected=anchors):
            result = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", "shared", "--workers", "1",
                "--memory-bytes", str(args.memory_bytes), "--anchored-spr", "--anchor-workers", str(config["anchor_workers"]), "--anchor-jobs", "4",
                "--anchor-generation", str(args.generation), "--anchor-seed", str(args.seed), "--anchor-attempts", str(args.max_attempts),
                "--anchor-job-bytes", str(args.job_bytes), "--anchor-merge-bytes", str(args.merge_bytes), "--anchor-tile-sites", str(args.tile_sites),
                "--anchor-max-active-sites", str(args.max_active_sites), "--anchor-max-node-site-work", str(args.max_node_site_work),
                "--anchor-min-leaves", str(args.min_leaves), "--anchor-max-leaves", str(args.max_leaves)]
            for node in selected or []:
                result += ["--anchor-node", str(node)]
            if prefix is not None:
                result += ["--anchor-save-prefix", str(prefix)]
            return [*result, str(input_path)]

        def retain(record):
            nonlocal sequence
            sequence += 1
            raw.write(json.dumps({"raw_sequence": sequence, "execution_limits": {
                "timeout_seconds": args.proof_timeout, "address_space_bytes": args.address_space_bytes}, **record}, sort_keys=True) + "\n")
            raw.flush()
            return sequence

        def invoke(command, phase, config=None, logical_id=None, scalars=True, **extra):
            checked = run_command(command, paths["runner"], args.proof_timeout, args.address_space_bytes)
            raw_id = retain({"phase": phase, "configuration": config, "logical_id": logical_id, **extra, **checked})
            validate_native_measurements(checked)
            if scalars:
                scalar_stream(checked)
            return checked, raw_id

        def programs_now():
            return {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}

        directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve(), "larch2": args.larch2_source.resolve()}

        def sources_now():
            return {name: source_identity(path) for name, path in directories.items()}

        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("destination exists; retain the epoch and choose exclusive new paths")
            output.parent.mkdir(parents=True, exist_ok=True)
            evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "prevalidation": [], "control_prevalidation": {}, "source_prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True
            raw = raw_path.open("x")
        else:
            if output.exists() or failure_path.exists():
                raise ValueError("completed/failed measurement destination exists; never restart an epoch")
            manifest = json.loads(manifest_path.read_text())
            if manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared" or manifest["recipe"] != recipe or manifest["configurations"] != CONFIGURATIONS:
                raise ValueError("measurement requires the exact completed frozen preparation")
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (len(previous) != manifest["raw_records"] or any(r["raw_sequence"] != i for i, r in enumerate(previous, 1))
                    or any(r["returncode"] or r["timed_out"] or r["phase"] in ("warmup", "measured") for r in previous)):
                raise ValueError("raw preparation is incomplete or timing has already started")
            if identity(raw_path) != manifest["raw_preparation_identity"]:
                raise ValueError("raw preparation command/stdout/stderr bytes changed")
            sequence, owned = len(previous), True
            raw = raw_path.open("a")
        programs, sources = programs_now(), sources_now()
        binding = full_input_binding(native, args.input_proof_manifest.resolve())
        control_binding = control_input_binding(control_input, args.control_proof_manifest.resolve())
        if (control_binding["input_identity"]["sha256"] != CONTROL_SHA or control_binding["proof_manifest"]["sha256"] != CONTROL_PROOF_SHA
                or any(control_binding[k] != v for k, v in (("nodes", 13311), ("edges", 13310), ("leaves", 9984)))):
            raise ValueError("bounded control must be the canonical retained real10k C14 logical-ID0 tree")

        def recheck():
            if programs_now() != programs or not same_sources(sources_now(), sources):
                raise ValueError("frozen source/compiler/build/executable identity changed")
            if full_input_binding(native, args.input_proof_manifest.resolve()) != binding or control_input_binding(control_input, args.control_proof_manifest.resolve()) != control_binding:
                raise ValueError("retained input/control/upstream identities changed")
            for proof in [manifest["control_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof.get("artifacts", []):
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("prepared proof bytes changed")

        def prove_native(input_path, prefix, values, source_binding, config):
            rows = read_jobs(f"{prefix}.jobs.tsv")
            if rows != ledger_from_metrics(values):
                raise ValueError("actual jobs ledger differs from complete CLI job observations")
            observations = []
            artifacts = [identity(Path(f"{prefix}.jobs.tsv")), identity(Path(f"{prefix}.merged.pb"))]
            for row in rows:
                cp = f"{prefix}.job-{row['id']}"
                mapping = read_anchor_map(cp + ".anchor.map")
                p, c = f"anchor_job_{row['id']}_", f"anchor_scored_spr_{row['id']}_"
                expected = {"id": row["id"], "generation": recipe["generation"], "source_nodes": source_binding["nodes"],
                    "source_edges": source_binding["edges"], "anchor": row["anchor"], "parent": int(values[p + "parent"]),
                    "edge": int(values[p + "edge"]), "begin": int(values[p + "preorder_begin"]), "end": int(values[p + "preorder_end"]),
                    "nodes": int(values[p + "extraction_nodes"]), "edges": int(values[p + "extraction_edges"])}
                if any(mapping[k] != v for k, v in expected.items()):
                    raise ValueError("actual anchor map does not bind the CLI/source attachment")
                topology = tree_topology(Path(cp + ".normalized.pb"))
                check_proposals(values, row, topology, recipe)
                command = [str(paths["verifier"]), "--source", str(input_path), "--anchor", str(row["anchor"]), "--fragment", cp + ".fragment.pb",
                    "--map", cp + ".anchor.map", "--normalized", cp + ".normalized.pb", "--id", str(row["id"]),
                    "--generation", str(recipe["generation"]), "--memory-bytes", str(args.memory_bytes)]
                suffixes = [".fragment.pb", ".anchor.map", ".normalized.pb"]
                if row["candidate_status"] == "scored":
                    command += ["--snapshot", cp + ".snapshot.pb", "--spr-log", cp + ".spr.tsv", "--candidate", cp + ".fitch.pb"]
                    suffixes += [".snapshot.pb", ".spr.tsv", ".fitch.pb"]
                elif any(Path(cp + suffix).exists() for suffix in (".snapshot.pb", ".spr.tsv", ".fitch.pb")):
                    raise ValueError("exhausted candidate has proof artifacts")
                checked, raw_id = invoke(command, "prevalidation_native_anchor", config, row["id"])
                oracle = checked["metrics"]
                expected_oracle = {k: row[k] for k in ("id", "generation", "anchor", "original_score", "normalized_score", "candidate_score", "selected_score", "improved")}
                expected_oracle.update(nodes=mapping["nodes"], edges=mapping["edges"], parent=mapping["parent"], leaves=topology["leaves"],
                    normalization_active_sites=int(values[p + "normalization_active_sites"]), candidate_active_sites=int(values[c + "active_sites"]))
                if oracle.get("verified") != "exact_anchored_sankoff" or any(int(oracle[k]) != v for k, v in expected_oracle.items()):
                    raise ValueError("independent source embedding/Sankoff observations differ")
                observations.append({"id": row["id"], "raw_sequence": raw_id, "metrics": oracle,
                    "map": mapping, "topology": topology})
                artifacts.extend(identity(Path(cp + suffix)) for suffix in suffixes)
            if {str(path) for path in prefix.parent.glob(prefix.name + ".*")} != {item["path"] for item in artifacts}:
                raise ValueError("proof corpus contains unexpected or omitted artifacts")
            return {"jobs": rows, "independent_local": observations, "artifacts": artifacts}

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=programs, sources=sources, input_binding=binding, control_binding=control_binding,
                commands=[cli(config) for config in CONFIGURATIONS],
                proof_scope={"full20B": "fresh retained sparse source-inventory equality; independent source-bound complete local embeddings, fixed-parent four-state Sankoff and SPR replay for every job; exact worker bytes; final DAG uses CLI full semantic validation",
                    "full20B_not_claimed": "independent whole merged-DAG equivalence or whole-tree optimality; no giant full20B text/larch comparison and no dense global Fitch",
                    "real10k_control": "independent Python local Sankoff/RNG; rehydrate EVERY selected full variant with exterior fixed even if uncommitted; ordinary ogi and actual larch2 merged equality uses ONLY published variants; actual improvement/publication counts recorded"},
                order="chain then CDRA; P1/P4 in odd repetitions, P4/P1 in even; one warmup each",
                lifetime_policy="four private graph budgets/job retained through join/proof/serial independent anchored additions; immutable original generation",
                resource_policy="controller/source/atlas shared budget counted once; four distinct private quotas/job; merge quota reserved separately; final/export use actual remaining aggregate quota; independent peaks are upper envelopes",
                virtual_policy="retained graph/merger arenas versus released working arenas and queue acquisition; stage upper bound is not RSS/process VA",
                timed_io_policy="all scientific preparations finish before timing; timed commands omit proof prefix and retain in-memory scientific checks",
                failure_policy="raw terminal child record precedes checking; exclusive epochs; no retry/restart/redraw",
                rss_policy="native fork/exec wait4 excludes Python driver RSS history", cache_policy="ordinary warm file cache; no host qualification")
            save()
            # Check the subtle no-export path on the bounded control before
            # entering ANY expensive full-source preparation.
            config = {"storage": "chain", "genomes": "shared", "anchor_workers": 4}
            prefix = evidence / "control-10k-chain-shared-workers-4"
            control = manifest["control_prevalidation"]
            control.update(status="running", configuration=config, prefix=str(prefix))
            save()
            checked, raw_id = invoke(cli(config, control_input, prefix, selected=None), "prevalidation_control_export", config)
            signature = check_metrics(checked["metrics"], config, recipe, control_binding, exported=True)
            control.update(raw_sequence=raw_id, work_signature=signature)
            noexport, raw_noexport = invoke(cli(config, control_input, selected=None), "prevalidation_control_noexport_regression", config)
            if check_metrics(noexport["metrics"], config, recipe, control_binding) != signature:
                raise ValueError("bounded export/no-export deterministic work differs; stop before full20B preparation")
            control["noexport_regression_raw_sequence"] = raw_noexport
            control.update(prove_native(control_input, prefix, checked["metrics"], control_binding, config))
            control["actual_anchors"] = [row["anchor"] for row in control["jobs"]]
            variant_directory = evidence / "control-full-variants"
            variant_directory.mkdir()
            local, variants = prove_bounded_exports(control_input, prefix, seed=args.seed, max_attempts=args.max_attempts,
                generation=args.generation, variant_directory=variant_directory)
            control.update(python_local_proof=local, independent_full_variants=[identity(path) for path in variants],
                           actual_improvements=len(variants), noexport_signature_equal=True)
            control["artifacts"].extend(identity(path) for path in variants)
            selected_directory = evidence / "control-every-selected-full-variant"
            selected_directory.mkdir()
            control_source = parse_tree(control_input)
            control["every_selected_full_variant"] = []
            for row in control["jobs"]:
                cp = f"{prefix}.job-{row['id']}"
                mapping = read_anchor_map(cp + ".anchor.map")
                parent = control_source["runtime_nodes"][mapping["parent"]]
                chosen = cp + (".fitch.pb" if row["selected_candidate"] else ".normalized.pb")
                replacement = parse_tree(chosen, control_source["genomes"][parent])
                destination = selected_directory / f"selected-{row['id']}.pb"
                full_variant(control_source, row["anchor"], replacement, destination)
                artifact = identity(destination)
                control["artifacts"].append(artifact)
                control["every_selected_full_variant"].append({"id": row["id"], "committed": row["committed"],
                    "artifact": artifact, "proof": "exact original exterior preserved; incoming edge plus local score decomposes whole fixed-exterior variant"})
            control["published_merge_input_count"] = 1 + len(variants)
            control["publication_scope"] = ("No real control replacement was published; actual-larch DAG comparison covers the unchanged source. Every selected replacement separately passed independent local and full-variant fixed-exterior checks."
                if not variants else "Actual-larch merged equality covers the source plus every strictly improved independent variant; all selected variants were independently rehydrated.")
            inputs = [str(control_input), *map(str, variants)]
            actual, actual_raw = invoke([str(executable), "--format", "native", "--genomes", "shared", "--dump", "--validate", f"{prefix}.merged.pb"], "prevalidation_control_local_dag", scalars=False)
            ordinary, ordinary_raw = invoke([str(executable), "--format", "native", "--genomes", "shared", "--merge", "--dump", *inputs], "prevalidation_control_full_variants", scalars=False)
            reference, reference_raw = invoke([str(paths["larch2"]), "--format", "native", "--merge", "--dump", *inputs], "prevalidation_control_larch2", scalars=False)
            control["ordinary_comparison"] = compare(Graph(actual["stdout"]), Graph(ordinary["stdout"]))
            control["larch2_comparison"] = compare(Graph(actual["stdout"]), Graph(reference["stdout"]))
            control["comparison_raw_sequences"] = [actual_raw, ordinary_raw, reference_raw]
            control["status"] = "exact"
            save()
            inventory, raw_id = invoke([str(paths["source_verifier"]), "--storage", "chain", "--genomes", "shared", "--memory-bytes", str(args.memory_bytes),
                str(native), binding["inventory"]["path"]], "prevalidation_full_source_inventory")
            if inventory["metrics"].get("verified") != "exact" or any(int(inventory["metrics"][k]) != FULL[k] for k in ("nodes", "edges")):
                raise ValueError("fresh full20B sparse source inventory equality failed")
            manifest["source_prevalidation"].append({"raw_sequence": raw_id, "metrics": inventory["metrics"]})
            canonical = {}
            for config in CONFIGURATIONS:
                name = f"{config['storage']}-shared-workers-{config['anchor_workers']}"
                prefix = evidence / name
                proof = {"configuration": config, "prefix": str(prefix), "status": "running"}
                manifest["prevalidation"].append(proof)
                save()
                checked, raw_id = invoke(cli(config, prefix=prefix), "prevalidation_full_anchor", config)
                signature = check_metrics(checked["metrics"], config, recipe, binding, anchors, exported=True)
                proof.update(raw_sequence=raw_id, work_signature=signature, **prove_native(native, prefix, checked["metrics"], binding, config))
                for row, scout in zip(proof["independent_local"], SCOUT):
                    if not args.min_leaves <= int(row["metrics"]["leaves"]) <= args.max_leaves:
                        raise ValueError("explicit frozen source clade outside bounded leaf recipe")
                    if any(int(row["metrics"][field]) != expected for field, expected in (
                            ("anchor", scout["anchor"]), ("nodes", scout["nodes"]), ("leaves", scout["leaves"]),
                            ("normalization_active_sites", scout["active_sites"]))):
                        raise ValueError("source-bound oracle differs from frozen selected-clade scout")
                if config["storage"] in canonical:
                    one = canonical[config["storage"]]
                    if one["work_signature"] != signature or len(one["artifacts"]) != len(proof["artifacts"]) or any(
                            not files_equal(Path(a["path"]), Path(b["path"])) for a, b in zip(one["artifacts"], proof["artifacts"])):
                        raise ValueError("actual P1/P4 local/map/ledger/final-DAG bytes or work differ")
                    proof["byte_identical_first_worker_configuration"] = True
                else:
                    canonical[config["storage"]] = proof
                proof["status"] = "exact_local_and_worker_bytes"
                save()
                print(f"prevalidated {name}: source-bound local science and final semantic runtime check", file=sys.stderr, flush=True)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), full_local_proof_jobs=16, bounded_control_jobs=4, full_independent_dag_equivalence=False)
            save()
            return 0

        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                or manifest["input_binding"] != binding or manifest["control_binding"] != control_binding
                or manifest["control_prevalidation"].get("status") != "exact"
                or [p["configuration"] for p in manifest["prevalidation"]] != CONFIGURATIONS
                or any(p["status"] != "exact_local_and_worker_bytes" for p in manifest["prevalidation"])):
            raise ValueError("measurement differs from frozen completed science preparation")
        recheck()
        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat())
        save()

        def measured(config, phase, **order):
            record, _ = invoke(cli(config), phase, config, **order)
            proof = next(p for p in manifest["prevalidation"] if p["configuration"] == config)
            if check_metrics(record["metrics"], config, recipe, binding, anchors) != proof["work_signature"]:
                raise ValueError("timed deterministic work differs from independently checked preparation")
            return {**record["metrics"], **record["native_measurements"], "driver_wall_seconds": f"{record['driver_seconds']:.9f}"}

        for config in CONFIGURATIONS:
            measured(config, "warmup", warmup=1)
        rows = []
        for repetition in range(1, 4):
            ordered = [{"storage": pool, "genomes": "shared", "anchor_workers": workers}
                       for pool in ("chain", "cdra") for workers in ((1, 4) if repetition % 2 else (4, 1))]
            for order, config in enumerate(ordered, 1):
                values = measured(config, "measured", round=repetition, order=order)
                rows.append({"round": repetition, "order": order, **config, "input_sha256": binding["identity"]["sha256"],
                    "input_proof_sha256": binding["proof_manifest"]["sha256"], "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "operation", "storage", "genomes", "anchor_workers", "input_sha256", "input_proof_sha256", "executable_sha256",
                   "process_wall_seconds", "total_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=12, warmup_rows=4,
            raw_records=sequence, raw_final_identity=identity(raw_path), output_identity=identity(output))
        save()
        return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"anchored benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
