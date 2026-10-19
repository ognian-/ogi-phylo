#!/usr/bin/env python3
"""Campaign20: frozen wave-major collection and repeated-root collection controls.

All source-bound and bounded full-variant science precedes timing. The two
recipes have sixteen jobs but different local work, coverage and resulting DAGs.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import platform
import sys
import traceback

from anchor_collection_evidence import (COLLECTION, local_signature, prove_collection_exports,
                                        publication_for, read_publications)
from anchor_evidence import read_anchor_map, read_jobs
from anchor_schedule_evidence import REPEATED_ROOTS, check_frozen_map, validate_plan
from benchmark_anchor import (CONTROL_PROOF_SHA, CONTROL_SHA, FULL, check_proposals,
                              full_input_binding, scalar_stream)
from benchmark_anchor_collection import check_metrics as collection_metrics, observation, scientific_signature
from benchmark_anchor_session import CONTROL_ANCHORS, WAVE_FIELDS, ledger_from_metrics, read_waves
from benchmark_loaders import build_identity, source_identity
from benchmark_scored_spr import input_binding as control_input_binding, same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import Graph, compare
from scored_spr_evidence import tree_topology

SCHEMA = "ogi-phylo-anchored-schedule-measurement-v1"
CONFIGURATIONS = [{"root_mode": "scheduled", "policy": COLLECTION, "storage": pool, "workers": workers}
                  for pool in ("chain", "cdra") for workers in (1, 4)] + [
                  {"root_mode": "repeated_control", "policy": COLLECTION, "storage": pool, "workers": 4}
                  for pool in ("chain", "cdra")]
TINY_ROOTS = [2, 3, 2, 4, 4, 2, 3, 2, 3, 4, 2, 4, 2, 2, 4, 3]
REAL_ROOTS = CONTROL_ANCHORS + list(reversed(CONTROL_ANCHORS)) + CONTROL_ANCHORS[2:] + CONTROL_ANCHORS[:2] + CONTROL_ANCHORS[1:] + CONTROL_ANCHORS[:1]


def check_metrics(values, config, recipe, binding, roots, exported=False):
    scheduled = config["root_mode"] == "scheduled"
    expected = list(roots) if scheduled else list(roots) * 4
    signature = collection_metrics(values, config, recipe, binding, list(roots), exported=exported,
                                   expected_anchors=expected)
    if (int(values["anchor_requested_entries"]) != len(roots)
            or int(values["anchor_distinct_requested"]) != len(set(roots))):
        raise ValueError("requested root schedule/coverage counters differ")
    if scheduled:
        if values.get("anchor_root_mode") != "wave_major_schedule" or int(values.get("anchor_schedule_entries", 0)) != 16:
            raise ValueError("explicit wave-major schedule was not executed")
    elif "anchor_root_mode" in values or "anchor_schedule_entries" in values:
        raise ValueError("legacy repeated-root control report changed")
    return signature


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "verifier", "source-verifier", "larch2", "input-proof-manifest", "control-input",
                 "control-proof-manifest", "schedule-plan", "output", "evidence-directory"):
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

    def save():
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

    try:
        native, control_input = args.input.resolve(), args.control_input.resolve()
        evidence, executable, schedule_path = args.evidence_directory.resolve(), args.ogi.resolve(), args.schedule_plan.resolve()
        plan, plan_identity = json.loads(schedule_path.read_text()), identity(schedule_path)
        recipe = {"waves": 4, "width": 4, "count": 16, "scheduled_anchors": plan["roots"],
            "repeated_control_anchors": list(REPEATED_ROOTS), "tiny_anchors": TINY_ROOTS, "real10k_anchors": REAL_ROOTS,
            "seed": 1979, "generation": 1, "decoder_workers": 1, "max_attempts": 64, "tile_sites": 16,
            "max_active_sites": 1000000, "max_node_site_work": 1000000000, "min_leaves": 256, "max_leaves": 1024,
            "job_bytes": 128 << 20, "private_budgets_per_slot": 4, "merge_bytes": 2 << 30,
            "aggregate_bytes": 8 << 30, "address_space_bytes": 128 << 30, "timeout_seconds": 21600, "rounds": 3, "warmups": 1}
        paths = {"ogi": executable, "verifier": args.verifier.resolve(), "source_verifier": args.source_verifier.resolve(),
                 "larch2": args.larch2.resolve(), "runner": args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"}
        directories = {"ogi_phylo": args.source.resolve(), "libogi": args.libogi_source.resolve(), "larch2": args.larch2_source.resolve()}

        def roots_for(config):
            return plan["roots"] if config["root_mode"] == "scheduled" else list(REPEATED_ROOTS)

        def cli(config, input_path=native, prefix=None, roots=None):
            roots = roots_for(config) if roots is None else roots
            result = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", "shared", "--workers", "1",
                "--memory-bytes", str(recipe["aggregate_bytes"]),
                "--anchor-collect-scored" if config["policy"] == COLLECTION else "--anchored-spr-session",
                "--anchor-workers", str(config["workers"]), "--anchor-jobs", "4", "--anchor-waves", "4",
                "--anchor-generation", "1", "--anchor-seed", "1979", "--anchor-attempts", "64",
                "--anchor-job-bytes", str(recipe["job_bytes"]), "--anchor-merge-bytes", str(recipe["merge_bytes"]),
                "--anchor-tile-sites", "16", "--anchor-max-active-sites", "1000000", "--anchor-max-node-site-work", "1000000000",
                "--anchor-min-leaves", "256", "--anchor-max-leaves", "1024"]
            flag = "--anchor-schedule-node" if config["root_mode"] == "scheduled" else "--anchor-node"
            for node in roots:
                result += [flag, str(node)]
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
        validate_plan(plan, binding, recipe["generation"])
        if (control_binding["input_identity"]["sha256"] != CONTROL_SHA
                or control_binding["proof_manifest"]["sha256"] != CONTROL_PROOF_SHA
                or [row["anchor"] for row in plan["repeated_control_anchors"]] != list(REPEATED_ROOTS)):
            raise ValueError("bounded source or repeated control differs from retained canonical lineage")

        def recheck():
            if programs_now() != programs or not same_sources(sources_now(), sources):
                raise ValueError("frozen source/compiler/build/program identity changed")
            if (identity(schedule_path) != plan_identity or full_input_binding(native, args.input_proof_manifest.resolve()) != binding
                    or control_input_binding(control_input, args.control_proof_manifest.resolve()) != control_binding):
                raise ValueError("retained schedule/source/proof lineage changed")
            for proof in [*manifest["bounded_prevalidation"], *manifest["prevalidation"]]:
                for artifact in proof.get("artifacts", []):
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("prepared proof bytes changed")

        def proof_set(input_path, prefix, values, source_binding, config, native_proofs=False, frozen_metadata=None):
            rows = read_jobs(f"{prefix}.jobs.tsv")
            if rows != ledger_from_metrics(values, 0, 16):
                raise ValueError("actual jobs ledger differs from observations")
            artifacts = [identity(Path(f"{prefix}.{suffix}")) for suffix in ("jobs.tsv", "merged.pb", "waves.tsv")]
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
                if frozen_metadata is not None:
                    check_frozen_map(frozen_metadata[row["anchor"]], mapping, topology["leaves"])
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
                    return {path.name[len(Path(base).name):]: path for path in Path(prefix).parent.glob(Path(base).name + ".*")}
                left, right = files(left_prefix), files(right_prefix)
                if left.keys() != right.keys() or any(not files_equal(left[key], right[key]) for key in left):
                    raise ValueError("actual corresponding candidate/map/proposal bytes differ within one root recipe")

        def bounded(label, source, source_binding, roots):
            config = {"root_mode": "scheduled", "policy": COLLECTION, "storage": "chain", "workers": 4}
            prefix = evidence / label
            checked, raw_id = invoke(cli(config, source, prefix, roots), "prevalidation_bounded_collection", config, dataset=label)
            signature = check_metrics(checked["metrics"], config, recipe, source_binding, roots, exported=True)
            plain, plain_id = invoke(cli(config, source, roots=roots), "prevalidation_bounded_noexport", config, dataset=label)
            if check_metrics(plain["metrics"], config, recipe, source_binding, roots) != signature:
                raise ValueError("collection export/no-export deterministic work differs")
            proof = {"dataset": label, "configuration": config, "prefix": str(prefix), "raw_sequence": raw_id,
                "noexport_raw_sequence": plain_id, "work_signature": signature,
                **proof_set(source, prefix, checked["metrics"], source_binding, config, native_proofs=True)}
            variants_dir = evidence / f"{label}-published-variants"
            variants_dir.mkdir()
            local, variants = prove_collection_exports(source, prefix, variant_directory=variants_dir, exhaustive=label == "tiny")
            proof.update(python_local=local, published_variants=len(variants), noexport_signature_equal=True)
            proof["artifacts"].extend(identity(path) for path in variants)
            strict, strict_prefix = {**config, "policy": "strict_improvement"}, evidence / f"{label}-strict"
            control, control_id = invoke(cli(strict, source, strict_prefix, roots), "prevalidation_bounded_strict", strict, dataset=label)
            check_metrics(control["metrics"], strict, recipe, source_binding, roots, exported=True)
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
                schedule_plan=plan, schedule_plan_identity=plan_identity, commands={str(config): cli(config) for config in CONFIGURATIONS},
                proof_scope={"bounded": "independent local Sankoff/RNG and actual published full candidates; ordinary/larch SOURCE ONCE plus candidates; logical aggregate counts; no dumped per-record counts",
                    "full20B": "fresh sparse source inventory;16 scheduled and16 repeated-control canonical native source-bound proofs; frozen structural maps; bytes/science bind configurations of the SAME recipe; mandatory final-DAG semantics",
                    "not_claimed": "independent full20B whole-DAG larch equality, dumped per-record multiplicities, dense global Fitch, biological quality, represented tree count, evolving source, equal work between recipes"},
                comparison_policy="sixteen jobs/source once each; scheduled16distinct clades vs repeated4 collection controls; actual local work, coverage and final DAGs differ; no equivalent-work speedup claim",
                failure_policy="exclusive epoch; retain terminal raw record before checks; no redraw/restart/overwrite of failed outputs",
                timed_io_policy="no proof exports; mandatory runtime final-DAG checks retained; all preparation precedes timing",
                order="per backing scheduledP1,P4,repeatedP4 odd; reversed even; one warmup/configuration",
                cache_policy="ordinary warm cache on shared development host; no speed/host qualification gate")
            save()
            sys.path.insert(0, str(args.source.resolve() / "tests"))
            from test_anchored_campaign import write_fixture
            tiny = evidence / "tiny-source.pb"
            write_fixture(tiny)
            bounded("tiny", tiny, {"nodes": 10, "edges": 9, "leaves": 5}, TINY_ROOTS)
            manifest["bounded_prevalidation"][-1]["artifacts"].append(identity(tiny))
            bounded("real10k", control_input, control_binding, REAL_ROOTS)
            inventory, inventory_id = invoke([str(paths["source_verifier"]), "--storage", "chain", "--genomes", "shared",
                "--memory-bytes", str(recipe["aggregate_bytes"]), str(native), binding["inventory"]["path"]], "prevalidation_full_source_inventory")
            if inventory["metrics"].get("verified") != "exact" or any(int(inventory["metrics"][key]) != FULL[key] for key in ("nodes", "edges")):
                raise ValueError("fresh full-source inventory equality failed")
            manifest["source_prevalidation"] = {"raw_sequence": inventory_id, "metrics": inventory["metrics"]}
            canonical = {}
            for config in CONFIGURATIONS:
                mode = config["root_mode"]
                name = f"{mode}-{config['storage']}-workers-{config['workers']}"
                prefix = evidence / name
                proof = {"configuration": config, "status": "running", "prefix": str(prefix), "artifacts": []}
                manifest["prevalidation"].append(proof)
                save()
                checked, raw_id = invoke(cli(config, prefix=prefix), "prevalidation_full_session", config)
                signature = check_metrics(checked["metrics"], config, recipe, binding, roots_for(config), exported=True)
                metadata = {row["anchor"]: row for row in plan["anchors" if mode == "scheduled" else "repeated_control_anchors"]}
                proof.update(raw_sequence=raw_id, work_signature=signature, scientific_signature=scientific_signature(checked["metrics"]),
                    **proof_set(native, prefix, checked["metrics"], binding, config, native_proofs=mode not in canonical, frozen_metadata=metadata))
                if mode not in canonical:
                    canonical[mode] = proof
                else:
                    same_jobs(Path(canonical[mode]["prefix"]), prefix)
                    if proof["scientific_signature"] != canonical[mode]["scientific_signature"]:
                        raise ValueError("prepared backing/worker local science differs within one root recipe")
                proof["status"] = "exact_local_and_actual_candidate_bytes"
                save()
                print("prevalidated " + name, file=sys.stderr, flush=True)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=sequence,
                raw_preparation_identity=identity(raw_path), full_canonical_native_jobs=32,
                scheduled_canonical_native_jobs=16, repeated_control_canonical_native_jobs=16,
                full_independent_dag_equivalence=False, bounded_source_once_candidate_variants=True)
            save()
            return 0

        if (manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                or manifest["input_binding"] != binding or manifest["control_binding"] != control_binding
                or manifest["schedule_plan_identity"] != plan_identity or manifest["schedule_plan"] != plan
                or len(manifest["bounded_prevalidation"]) != 2
                or any(proof["status"] != "exact_source_once_candidate_variants" for proof in manifest["bounded_prevalidation"])
                or [proof["configuration"] for proof in manifest["prevalidation"]] != CONFIGURATIONS
                or any(proof["status"] != "exact_local_and_actual_candidate_bytes" for proof in manifest["prevalidation"])):
            raise ValueError("measurement differs from completed frozen science preparation")
        recheck()
        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat())
        save()

        def observe(config, phase, **order):
            proof = next(proof for proof in manifest["prevalidation"] if proof["configuration"] == config)
            checked, raw_id = invoke(cli(config), phase, config, **order)
            if check_metrics(checked["metrics"], config, recipe, binding, roots_for(config)) != proof["work_signature"]:
                raise ValueError("timed deterministic work differs from prepared candidate proofs")
            rows = ledger_from_metrics(checked["metrics"], 0, 16)
            coverage = {row["anchor"]: int(checked["metrics"][f"anchor_job_{row['id']}_extraction_leaves"]) for row in rows}
            return {**config, "raw_sequence": raw_id, **observation(checked, config),
                    "distinct_anchors": len(coverage), "distinct_anchor_leaves": sum(coverage.values())}

        for config in CONFIGURATIONS:
            observe(config, "warmup", warmup=1)
        rows = []
        for repetition in range(1, 4):
            ordered = []
            for pool in ("chain", "cdra"):
                within = [config for config in CONFIGURATIONS if config["storage"] == pool]
                ordered.extend(within if repetition % 2 else reversed(within))
            for order, config in enumerate(ordered, 1):
                values = observe(config, "measured", round=repetition, order=order)
                rows.append({"round": repetition, "order": order, "input_sha256": binding["identity"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "root_mode", "policy", "storage", "workers", "total_seconds", "process_wall_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as stream:
            writer = csv.DictWriter(stream, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(), measured_rows=18,
            scheduled_rows=12, repeated_control_rows=6, warmup_rows=6, measured_native_children=18,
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
        print(f"anchored schedule benchmark failed: {failure}", file=sys.stderr, flush=True)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
