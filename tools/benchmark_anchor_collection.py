#!/usr/bin/env python3
"""Campaign19: actual scored-variant collection versus strict session controls.

Prepare independent bounded full variants and full20B source-bound local
proofs before timing. Both modes evaluate the same sixteen jobs; publication,
canonical growth and final-DAG validation deliberately differ.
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

from anchor_collection_evidence import COLLECTION, local_signature, prove_collection_exports, publication_for, read_publications
from anchor_evidence import read_anchor_map, read_jobs
from benchmark_anchor import (ANCHORS, CONTROL_PROOF_SHA, CONTROL_SHA, FULL, PRIVATE,
                              check_fitch, check_proposals, full_input_binding, scalar_stream)
from benchmark_anchor_session import (CONTROL_ANCHORS, WAVE_FIELDS, check_session_resources,
                                      ledger_from_metrics, local_signature as session_local_signature, read_waves)
from benchmark_loaders import build_identity, source_identity
from benchmark_scored_spr import input_binding as control_input_binding, same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import Graph, compare
from scored_spr_evidence import tree_topology

SCHEMA = "ogi-phylo-anchored-collection-measurement-v1"
CONFIGURATIONS = [{"policy": COLLECTION, "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)] + [
                  {"policy": "strict_improvement", "storage": pool, "workers": 4}
                  for pool in ("chain", "cdra")]
PUBLICATION_COUNTERS = ("publication_eligible", "published_better", "published_equal", "published_worse", "skipped_exhausted")


def scientific_signature(values):
    # Backing geometry legitimately differs. It is checked by the resource
    # algebra and each configuration's own frozen work signature, not treated
    # as a scientific equality requirement across chain and CDRA.
    return {k: v for k, v in local_signature(values).items()
            if not k.endswith(("_reserved_bytes", "_metadata_bytes", "_virtual_bytes"))}


def work_signature(values):
    counters = ("source_nodes", "source_edges", "source_leaves", "nodes", "edges", "leaves",
                "anchor_jobs", "anchor_generation", "anchor_seed", "anchor_attempts", "anchor_improved",
                "anchor_committed", "anchor_exhausted", "anchor_succeeded", "anchor_failed", "anchor_cancelled",
                "anchor_publication_policy", *("anchor_" + k for k in PUBLICATION_COUNTERS))
    return {**session_local_signature(values), **{k: v for k, v in values.items()
        if k in counters or (k.startswith(("merge_", "snapshot_")) and not k.endswith("_seconds"))}}


def check_metrics(values, config, recipe, binding, anchors, exported=False, expected_anchors=None):
    collection = config["policy"] == COLLECTION
    expected = {"source_nodes": binding["nodes"], "source_edges": binding["edges"], "source_leaves": binding["leaves"],
        "leaves": binding["leaves"], "anchor_jobs": 16, "anchor_workers_requested": config["workers"],
        "anchor_workers_used": config["workers"], "anchor_generation": recipe["generation"], "anchor_seed": recipe["seed"],
        "anchor_attempts": recipe["max_attempts"], "anchor_job_bytes": recipe["job_bytes"], "anchor_merge_bytes": recipe["merge_bytes"],
        "anchor_tile_sites": recipe["tile_sites"], "anchor_max_active_sites": recipe["max_active_sites"],
        "anchor_max_node_site_work": recipe["max_node_site_work"], "anchor_succeeded": 16, "anchor_failed": 0,
        "anchor_cancelled": 0, "aggregate_reserved_bytes": recipe["aggregate_bytes"], "snapshot_calls": 1, "snapshot_failures": 0,
        "session_waves": 4, "session_width": 4, "session_jobs": 16, "session_job_start": 0,
        "session_attempted_waves": 4, "session_completed_waves": 4, "session_evaluated_jobs": 16}
    if (values["operation"] != "anchored_spr_session" or values["storage"] != config["storage"]
            or values["genomes"] != "shared" or any(int(values[k]) != v for k, v in expected.items())):
        raise ValueError("collection/control differs from frozen source and bounded recipe")
    if ((collection and values.get("anchor_publication_policy") != COLLECTION)
            or (not collection and "anchor_publication_policy" in values)):
        raise ValueError("explicit collection policy or unchanged strict report differs")
    if any(not math.isfinite(float(v)) or float(v) < 0 for k, v in values.items() if k.endswith("_seconds")):
        raise ValueError("invalid application phase duration")
    rows = ledger_from_metrics(values, 0, 16)
    expected_roots = anchors * 4 if expected_anchors is None else expected_anchors
    if len(expected_roots) != 16 or [row["anchor"] for row in rows] != expected_roots:
        raise ValueError("actual complete clades differ from frozen roots")
    local_nodes = local_edges = outside_nodes = outside_edges = logical_nodes = logical_edges = 0
    scores = {"better": 0, "equal": 0, "worse": 0}
    for row in rows:
        p, c = f"anchor_job_{row['id']}_", f"anchor_scored_spr_{row['id']}_"
        if row["status"] != "succeeded" or row["candidate_status"] not in ("scored", "exhausted") or row["generation"] != recipe["generation"]:
            raise ValueError("a bounded local job did not complete")
        scored = row["candidate_status"] == "scored"
        old, normal, candidate = row["original_score"], row["normalized_score"], row["candidate_score"]
        selected_candidate = scored and candidate < normal
        selected = candidate if selected_candidate else normal
        if (normal > old or row["selected_score"] != selected or row["selected_candidate"] != selected_candidate
                or row["improved"] != (selected < old)):
            raise ValueError("unchanged strict optimizer selection differs")
        committed = scored if collection else bool(row["improved"])
        if row["committed"] != committed:
            raise ValueError("actual publication differs from independently derived policy")
        if collection:
            publication = publication_for(row)
            if (values[p + "publication_kind"] != publication["kind"]
                    or int(values[p + "publication_score"]) != publication["score"]):
                raise ValueError("published artifact kind/score differs from candidate policy")
        n, e, leaves = (int(values[p + "extraction_" + k]) for k in ("nodes", "edges", "leaves"))
        if n != e + 1 or int(values[p + "preorder_end"]) - int(values[p + "preorder_begin"]) != n - 1:
            raise ValueError("complete local closure dimensions differ")
        check_fitch(values, p + "normalization_", n, e, leaves, int(values[p + "normalization_active_sites"]), recipe)
        if (int(values[p + "normalization_source_score"]) != old or int(values[p + "normalization_score"]) != normal):
            raise ValueError("normalization does not bind the original fragment")
        if scored:
            cn, ce = int(values[p + "output_nodes"]), int(values[p + "output_edges"])
            check_fitch(values, c, cn, ce, leaves, int(values[c + "active_sites"]), recipe)
            if int(values[c + "source_score"]) < candidate or int(values[c + "error_code"]) or int(values[c + "error_offset"]):
                raise ValueError("candidate score/error differs")
        elif row["attempted"] != recipe["max_attempts"] or row["accepted"] or candidate:
            raise ValueError("explicit successful exhaustion differs")
        if committed:
            published_score = candidate if collection else selected
            scores["better" if published_score < old else "equal" if published_score == old else "worse"] += 1
            use_candidate = collection or selected_candidate
            cn = int(values[p + ("output_nodes" if use_candidate else "normalized_nodes")])
            ce = int(values[p + ("output_edges" if use_candidate else "normalized_edges")])
            local_nodes += cn - 1
            local_edges += ce
            outside_nodes += binding["nodes"] - (n - 1)
            outside_edges += binding["edges"] - (n - 1)
            logical_nodes += binding["nodes"] - (n - 1) + cn - 1
            logical_edges += binding["edges"] - (n - 1) + ce
    committed = sum(row["committed"] for row in rows)
    exhausted = sum(row["candidate_status"] == "exhausted" for row in rows)
    expected = {"anchor_improved": sum(row["improved"] for row in rows), "anchor_committed": committed,
        "anchor_exhausted": exhausted, "merge_graphs_added": committed + 1,
        "merge_anchored_calls": committed, "merge_anchored_successes": committed, "merge_anchored_failures": 0,
        "merge_anchored_local_nodes": local_nodes, "merge_anchored_local_edges": local_edges,
        "merge_anchored_outside_node_scans": committed * binding["nodes"],
        "merge_anchored_outside_edge_scans": committed * binding["edges"],
        "merge_anchored_outside_nodes": outside_nodes, "merge_anchored_outside_edges": outside_edges,
        "merge_anchored_logical_nodes": logical_nodes, "merge_anchored_logical_edges": logical_edges,
        "merge_source_nodes": binding["nodes"] + logical_nodes,
        "merge_source_edges": binding["edges"] + logical_edges, "merge_anchored_projection_edges": local_nodes}
    if collection:
        counts = {"publication_eligible": 16 - exhausted, "published_better": scores["better"],
                  "published_equal": scores["equal"], "published_worse": scores["worse"], "skipped_exhausted": exhausted}
        expected.update({prefix + k: v for prefix in ("anchor_", "session_") for k, v in counts.items()})
    if any(int(values[k]) != v for k, v in expected.items()):
        raise ValueError("independent publication/local/exterior logical occurrence accounting differs")
    check_session_resources(values, recipe, rows, exported)
    return work_signature(values)


def observation(record, config):
    values = record["metrics"]
    fields = ("total_seconds", "source_stage_seconds", "anchor_dispatch_seconds", "anchor_commit_seconds",
              "anchor_final_snapshot_seconds", "anchor_final_validation_seconds", "anchor_leaf_check_seconds",
              "export_seconds", "session_retirement_seconds", "session_waves_seconds", "controller_seconds",
              "nodes", "edges", "leaves", "anchor_improved", "anchor_committed", "anchor_exhausted",
              "merge_graphs_added", "merge_duplicate_nodes", "merge_duplicate_edges",
              "merge_anchored_outside_node_scans", "merge_anchored_outside_edge_scans",
              "merge_anchored_logical_nodes", "merge_anchored_logical_edges", "merge_anchored_count_seconds",
              "merge_anchored_statistics_seconds", "allocation_count", "tracked_copy_bytes", "owned_live_bytes",
              "owned_peak_upper_bound_bytes", "scratch_peak_upper_bound_bytes", "planned_bytes", "reserved_bytes",
              "metadata_bytes", "index_bytes", "acquired_index_bytes", "acquired_working_index_bytes",
              "virtual_arena_bytes", "virtual_arena_peak_upper_bound_bytes", "acquired_virtual_arena_bytes",
              "aggregate_reserved_bytes")
    result = {k: values[k] for k in fields}
    result.update({k: values["anchor_" + k] for k in PUBLICATION_COUNTERS if "anchor_" + k in values})
    result.update({k: record["native_measurements"][k] for k in
                   ("process_wall_seconds", "user_seconds", "system_seconds", "peak_rss_kib")})
    rows = ledger_from_metrics(values, 0, 16)
    result.update(process_count=1, local_jobs=16, source_ingestions=1, final_snapshots=1,
        published_variants=int(values["anchor_committed"]), ingested_inputs=int(values["merge_graphs_added"]),
        canonical_node_growth=int(values["nodes"]) - int(values["source_nodes"]),
        canonical_edge_growth=int(values["edges"]) - int(values["source_edges"]),
        scored_jobs=sum(row["candidate_status"] == "scored" for row in rows),
        candidate_minus_original=sum(row["candidate_score"] - row["original_score"] for row in rows if row["candidate_status"] == "scored"),
        local_job_work_seconds=f"{sum(float(values[f'anchor_job_{i}_total_seconds']) for i in range(16)):.9f}",
        joined_batch_seconds=f"{sum(float(values[f'session_wave_{w}_batch_seconds']) for w in range(4)):.9f}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "source-verifier", "larch2", "input-proof-manifest", "control-input", "control-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--phase", required=True, choices=("prepare", "measure"))
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    owned, sequence = False, 0
    output = args.output.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix) for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    recipe = {"waves": 4, "width": 4, "count": 16, "anchors": ANCHORS, "control_anchors": CONTROL_ANCHORS,
        "seed": 1979, "generation": 1, "decoder_workers": 1, "max_attempts": 64, "tile_sites": 16,
        "max_active_sites": 1000000, "max_node_site_work": 1000000000, "min_leaves": 256, "max_leaves": 1024,
        "job_bytes": 128 << 20, "private_budgets_per_slot": 4, "merge_bytes": 2 << 30,
        "aggregate_bytes": 8 << 30, "address_space_bytes": 128 << 30, "timeout_seconds": 21600, "rounds": 3, "warmups": 1}

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    try:
        native, control_input = args.input.resolve(), args.control_input.resolve()
        evidence, executable = args.evidence_directory.resolve(), args.ogi.resolve()
        paths = {"ogi": executable, "verifier": args.verifier.resolve(), "source_verifier": args.source_verifier.resolve(),
                 "larch2": args.larch2.resolve(), "runner": args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"}
        directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve(), "larch2": args.larch2_source.resolve()}

        def cli(config, input_path=native, prefix=None, anchors=ANCHORS):
            result = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", "shared", "--workers", "1",
                "--memory-bytes", str(recipe["aggregate_bytes"]),
                "--anchor-collect-scored" if config["policy"] == COLLECTION else "--anchored-spr-session",
                "--anchor-workers", str(config["workers"]), "--anchor-jobs", "4", "--anchor-waves", "4",
                "--anchor-generation", "1", "--anchor-seed", "1979", "--anchor-attempts", "64",
                "--anchor-job-bytes", str(recipe["job_bytes"]), "--anchor-merge-bytes", str(recipe["merge_bytes"]),
                "--anchor-tile-sites", "16", "--anchor-max-active-sites", "1000000", "--anchor-max-node-site-work", "1000000000",
                "--anchor-min-leaves", "256", "--anchor-max-leaves", "1024"]
            for node in anchors:
                result += ["--anchor-node", str(node)]
            if prefix is not None:
                result += ["--anchor-save-prefix", str(prefix)]
            return [*result, str(input_path)]

        def invoke(command, phase, config=None, scalars=True, **extra):
            nonlocal sequence
            checked = run_command(command, paths["runner"], recipe["timeout_seconds"], recipe["address_space_bytes"])
            sequence += 1
            raw.write(json.dumps({"raw_sequence": sequence, "phase": phase, "configuration": config,
                "execution_limits": {"timeout_seconds": recipe["timeout_seconds"], "address_space_bytes": recipe["address_space_bytes"]},
                **extra, **checked}, sort_keys=True) + "\n")
            raw.flush()
            validate_native_measurements(checked)
            if scalars:
                scalar_stream(checked)
            return checked, sequence

        def programs_now():
            return {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}

        def sources_now():
            return {name: source_identity(path) for name, path in directories.items()}

        if args.phase == "prepare":
            if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("destination exists; preserve this epoch and select exclusive new paths")
            output.parent.mkdir(parents=True, exist_ok=True)
            evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "initializing", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "recipe": recipe, "configurations": CONFIGURATIONS, "bounded_prevalidation": [], "prevalidation": []}
            with manifest_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned, raw = True, raw_path.open("x")
        else:
            if output.exists() or failure_path.exists():
                raise ValueError("completed/failed destination exists; never restart an epoch")
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared"
                    or manifest["recipe"] != recipe or manifest["configurations"] != CONFIGURATIONS):
                raise ValueError("measurement requires exact completed preparation")
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (len(previous) != manifest["raw_records"] or any(r["raw_sequence"] != i for i, r in enumerate(previous, 1))
                    or any(r["returncode"] or r["timed_out"] or r["phase"] in ("warmup", "measured") for r in previous)
                    or identity(raw_path) != manifest["raw_preparation_identity"]):
                raise ValueError("raw preparation changed, failed or already began timing")
            sequence, owned, raw = len(previous), True, raw_path.open("a")
        programs, sources = programs_now(), sources_now()
        binding = full_input_binding(native, args.input_proof_manifest.resolve())
        control_binding = control_input_binding(control_input, args.control_proof_manifest.resolve())
        if control_binding["input_identity"]["sha256"] != CONTROL_SHA or control_binding["proof_manifest"]["sha256"] != CONTROL_PROOF_SHA:
            raise ValueError("bounded source is not retained canonical C14 logical-ID0")

        def recheck():
            if programs_now() != programs or not same_sources(sources_now(), sources):
                raise ValueError("frozen source/compiler/build/program identity changed")
            if (full_input_binding(native, args.input_proof_manifest.resolve()) != binding
                    or control_input_binding(control_input, args.control_proof_manifest.resolve()) != control_binding):
                raise ValueError("retained source/proof lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof.get("artifacts", []):
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("prepared proof bytes changed")

        def proof_set(input_path, prefix, values, source_binding, config, native_proofs=False):
            rows = read_jobs(f"{prefix}.jobs.tsv")
            if rows != ledger_from_metrics(values, 0, 16):
                raise ValueError("actual jobs ledger differs from observations")
            artifacts = [identity(Path(f"{prefix}.jobs.tsv")), identity(Path(f"{prefix}.merged.pb")), identity(Path(f"{prefix}.waves.tsv"))]
            waves = read_waves(prefix)
            if len(waves) != 4 or any(wave != {"wave": index, **{k: int(values[f"session_wave_{index}_{k}"]) for k in WAVE_FIELDS if k != "wave"}}
                                      for index, wave in enumerate(waves)):
                raise ValueError("actual wave ledger differs from observations")
            publications = []
            if config["policy"] == COLLECTION:
                publications = read_publications(prefix)
                if publications != [publication_for(row) for row in rows]:
                    raise ValueError("actual publication ledger differs from candidate policy")
                artifacts.append(identity(Path(f"{prefix}.publications.tsv")))
            elif Path(f"{prefix}.publications.tsv").exists():
                raise ValueError("strict mode emitted a collection ledger")
            observations = []
            for row in rows:
                cp = f"{prefix}.job-{row['id']}"
                mapping = read_anchor_map(cp + ".anchor.map")
                p, c = f"anchor_job_{row['id']}_", f"anchor_scored_spr_{row['id']}_"
                expected = {"id": row["id"], "generation": 1, "source_nodes": source_binding["nodes"], "source_edges": source_binding["edges"],
                    "anchor": row["anchor"], "parent": int(values[p + "parent"]), "edge": int(values[p + "edge"]),
                    "begin": int(values[p + "preorder_begin"]), "end": int(values[p + "preorder_end"]),
                    "nodes": int(values[p + "extraction_nodes"]), "edges": int(values[p + "extraction_edges"])}
                if any(mapping[k] != v for k, v in expected.items()):
                    raise ValueError("actual source binding/attachment map differs")
                topology = tree_topology(Path(cp + ".normalized.pb"))
                check_proposals(values, row, topology, recipe)
                suffixes = [".fragment.pb", ".anchor.map", ".normalized.pb"]
                command = [str(paths["verifier"]), "--source", str(input_path), "--anchor", str(row["anchor"]),
                    "--fragment", cp + ".fragment.pb", "--map", cp + ".anchor.map", "--normalized", cp + ".normalized.pb",
                    "--id", str(row["id"]), "--generation", "1", "--memory-bytes", str(recipe["aggregate_bytes"])]
                if row["candidate_status"] == "scored":
                    suffixes += [".snapshot.pb", ".spr.tsv", ".fitch.pb"]
                    command += ["--snapshot", cp + ".snapshot.pb", "--spr-log", cp + ".spr.tsv", "--candidate", cp + ".fitch.pb"]
                elif any(Path(cp + suffix).exists() for suffix in (".snapshot.pb", ".spr.tsv", ".fitch.pb")):
                    raise ValueError("exhausted job exported scored artifacts")
                observation = {"id": row["id"], "map": mapping, "topology": topology}
                if native_proofs:
                    checked, raw_id = invoke(command, "prevalidation_native_anchor", config, logical_id=row["id"])
                    oracle = checked["metrics"]
                    exact = {k: row[k] for k in ("id", "generation", "anchor", "original_score", "normalized_score", "candidate_score", "selected_score", "improved")}
                    exact.update(nodes=mapping["nodes"], edges=mapping["edges"], parent=mapping["parent"], leaves=topology["leaves"],
                        normalization_active_sites=int(values[p + "normalization_active_sites"]), candidate_active_sites=int(values[c + "active_sites"]))
                    if oracle.get("verified") != "exact_anchored_sankoff" or any(int(oracle[k]) != v for k, v in exact.items()):
                        raise ValueError("independent source embedding/Sankoff/replay differs")
                    observation.update(raw_sequence=raw_id, metrics=oracle)
                observations.append(observation)
                artifacts.extend(identity(Path(cp + suffix)) for suffix in suffixes)
            if {str(path) for path in prefix.parent.glob(prefix.name + ".*")} != {item["path"] for item in artifacts}:
                raise ValueError("unexpected or omitted proof artifacts")
            return {"jobs": rows, "publications": publications, "local_proofs": observations, "artifacts": artifacts}

        def same_jobs(left_prefix, right_prefix):
            for ident in range(16):
                def files(prefix):
                    base = f"{prefix}.job-{ident}"
                    return {p.name[len(Path(base).name):]: p for p in Path(prefix).parent.glob(Path(base).name + ".*")}
                left, right = files(left_prefix), files(right_prefix)
                if left.keys() != right.keys() or any(not files_equal(left[k], right[k]) for k in left):
                    raise ValueError("actual corresponding candidate/map/proposal bytes differ")

        def bounded(label, source, source_binding, anchors):
            config = {"policy": COLLECTION, "storage": "chain", "workers": 4}
            prefix = evidence / label
            checked, raw_id = invoke(cli(config, source, prefix, anchors), "prevalidation_bounded_collection", config, dataset=label)
            signature = check_metrics(checked["metrics"], config, recipe, source_binding, anchors, exported=True)
            plain, plain_id = invoke(cli(config, source, anchors=anchors), "prevalidation_bounded_noexport", config, dataset=label)
            if check_metrics(plain["metrics"], config, recipe, source_binding, anchors) != signature:
                raise ValueError("collection export/no-export deterministic work differs")
            proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "raw_sequence": raw_id,
                "noexport_raw_sequence": plain_id, "work_signature": signature,
                **proof_set(source, prefix, checked["metrics"], source_binding, config, native_proofs=True)}
            variants_dir = evidence / f"{label}-published-variants"
            variants_dir.mkdir()
            local, variants = prove_collection_exports(source, prefix, variant_directory=variants_dir, exhaustive=label == "tiny")
            proof.update(python_local=local, published_variants=len(variants), noexport_signature_equal=True)
            proof["artifacts"].extend(identity(path) for path in variants)
            strict = {"policy": "strict_improvement", "storage": "chain", "workers": 4}
            strict_prefix = evidence / f"{label}-strict"
            control, control_id = invoke(cli(strict, source, strict_prefix, anchors), "prevalidation_bounded_strict", strict, dataset=label)
            check_metrics(control["metrics"], strict, recipe, source_binding, anchors, exported=True)
            control_proof = proof_set(source, strict_prefix, control["metrics"], source_binding, strict)
            same_jobs(prefix, strict_prefix)
            if local_signature(checked["metrics"]) != local_signature(control["metrics"]):
                raise ValueError("strict/collection local science differs")
            proof["artifacts"].extend(control_proof["artifacts"])
            inputs = [str(source), *map(str, variants)]
            actual, actual_id = invoke([str(executable), "--format", "native", "--genomes", "shared", "--dump", "--validate", f"{prefix}.merged.pb"], "prevalidation_bounded_local_dag", scalars=False, dataset=label)
            ordinary, ordinary_id = invoke([str(executable), "--format", "native", "--genomes", "shared", "--merge", "--dump", *inputs], "prevalidation_bounded_full_variants", scalars=False, dataset=label)
            reference, reference_id = invoke([str(paths["larch2"]), "--format", "native", "--merge", "--dump", *inputs], "prevalidation_bounded_larch2", scalars=False, dataset=label)
            proof.update(ordinary_comparison=compare(Graph(actual["stdout"]), Graph(ordinary["stdout"])),
                larch2_comparison=compare(Graph(actual["stdout"]), Graph(reference["stdout"])),
                comparison_raw_sequences=[actual_id, ordinary_id, reference_id], strict_raw_sequence=control_id,
                strict_local_bytes_and_work_equal=True, merge_input_count=1 + len(variants),
                count_scope="independent logical aggregate occurrence/scan algebra; exact per-record source_count checked in native fixtures, not these dumps",
                status="exact_source_once_candidate_variants")
            manifest["bounded_prevalidation"].append(proof)
            save()

        if args.phase == "prepare":
            manifest.update(status="prevalidating", executables=programs, sources=sources, input_binding=binding, control_binding=control_binding,
                commands={str(config): cli(config) for config in CONFIGURATIONS},
                proof_scope={"bounded": "independent local Sankoff/RNG and every actually published candidate full variant; actual ordinary/larch canonical equality SOURCE ONCE plus candidates; independent logical aggregate counts",
                    "full20B": "fresh sparse source inventory;16 canonical source-bound native candidate proofs; actual job bytes/work bind workers/backings/strict controls; mandatory runtime final-DAG semantics",
                    "not_claimed": "independent full20B whole-DAG larch equality, dumped per-record multiplicities, dense global Fitch, biological quality, represented tree count from input count, evolving source"},
                comparison_policy="same16global-ID local jobs and one source ingestion per process; collection publishes every scored candidate, strict controls only original-score winners; final DAG work intentionally differs",
                failure_policy="exclusive epoch; retain raw terminal record before checks; no redraw, restart or overwritten failed output",
                timed_io_policy="no proof exports; mandatory runtime scientific/final-DAG checks retained; all preparation precedes timing",
                order="per backing collectionP1,P4,strictP4 odd; strictP4,collectionP4,P1 even; one warmup/configuration",
                cache_policy="ordinary warm cache on shared development host; no speed/host qualification gate")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            from test_anchored_campaign import write_fixture
            tiny = evidence / "tiny-source.pb"
            write_fixture(tiny)
            bounded("tiny", tiny, {"nodes": 10, "edges": 9, "leaves": 5}, [2, 3, 2, 4])
            manifest["bounded_prevalidation"][-1]["artifacts"].append(identity(tiny))
            bounded("real10k", control_input, control_binding, CONTROL_ANCHORS)
            inventory, inventory_id = invoke([str(paths["source_verifier"]), "--storage", "chain", "--genomes", "shared",
                "--memory-bytes", str(recipe["aggregate_bytes"]), str(native), binding["inventory"]["path"]], "prevalidation_full_source_inventory")
            if inventory["metrics"].get("verified") != "exact" or any(int(inventory["metrics"][k]) != FULL[k] for k in ("nodes", "edges")):
                raise ValueError("fresh full-source inventory equality failed")
            manifest["source_prevalidation"] = {"raw_sequence": inventory_id, "metrics": inventory["metrics"]}
            canonical = None
            for config in CONFIGURATIONS:
                name = f"{config['policy']}-{config['storage']}-workers-{config['workers']}"
                prefix = evidence / name
                proof = {"configuration": config, "status": "running", "prefix": str(prefix), "artifacts": []}
                manifest["prevalidation"].append(proof)
                save()
                checked, raw_id = invoke(cli(config, prefix=prefix), "prevalidation_full_session", config)
                signature = check_metrics(checked["metrics"], config, recipe, binding, ANCHORS, exported=True)
                proof.update(raw_sequence=raw_id, work_signature=signature, local_signature=local_signature(checked["metrics"]),
                    scientific_signature=scientific_signature(checked["metrics"]),
                    **proof_set(native, prefix, checked["metrics"], binding, config, native_proofs=canonical is None))
                if canonical is None:
                    canonical = proof
                else:
                    same_jobs(Path(canonical["prefix"]), prefix)
                    if proof["scientific_signature"] != canonical["scientific_signature"]:
                        raise ValueError("prepared policy/backing/worker local science differs")
                proof["status"] = "exact_local_and_actual_candidate_bytes"
                save()
                print("prevalidated " + name, file=sys.stderr, flush=True)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), full_canonical_native_jobs=16,
                full_independent_dag_equivalence=False, bounded_source_once_candidate_variants=True)
            save()
            return 0

        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                or manifest["input_binding"] != binding or manifest["control_binding"] != control_binding
                or len(manifest["bounded_prevalidation"]) != 2
                or any(p["status"] != "exact_source_once_candidate_variants" for p in manifest["bounded_prevalidation"])
                or [p["configuration"] for p in manifest["prevalidation"]] != CONFIGURATIONS
                or any(p["status"] != "exact_local_and_actual_candidate_bytes" for p in manifest["prevalidation"])):
            raise ValueError("measurement differs from completed frozen science preparation")
        recheck()
        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat())
        save()

        def observe(config, phase, **order):
            proof = next(p for p in manifest["prevalidation"] if p["configuration"] == config)
            checked, raw_id = invoke(cli(config), phase, config, **order)
            signature = check_metrics(checked["metrics"], config, recipe, binding, ANCHORS)
            if signature != proof["work_signature"]:
                raise ValueError("timed deterministic work differs from prepared candidate proofs")
            return {**config, "raw_sequence": raw_id, **observation(checked, config)}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        rows = []
        for repetition in range(1, 4):
            ordered = []
            for pool in ("chain", "cdra"):
                within = [{"policy": COLLECTION, "storage": pool, "workers": w} for w in (1, 4)] + [{"policy": "strict_improvement", "storage": pool, "workers": 4}]
                ordered.extend(within if repetition % 2 else reversed(within))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                rows.append({"round": repetition, "order": order, "input_sha256": binding["identity"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "policy", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=18,
            collection_rows=12, strict_control_rows=6, warmup_rows=6, measured_native_children=18,
            warmup_native_children=6, raw_records=sequence, raw_final_identity=identity(raw_path), output_identity=identity(output))
        save()
        return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__, traceback=traceback.format_exc(),
                failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence)
            save()
            with failure_path.open("x") as stream:
                stream.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"anchored collection benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
