#!/usr/bin/env python3
"""Frozen deterministic sampling observations using existing measurement tools.

Use --phase prepare for every input before --phase measure for any input. The
retained native/map files establish complete independent source embedding;
warmups and measured observations disable export and still execute the complete
in-memory embedding check and full semantic validation for every logical ID.
There is no baseline: the older implementation has no sampling workload.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import platform
import resource
import sys

from benchmark_loaders import build_identity, file_sha256, measure, source_identity
from benchmark_spr import files_equal, identity, run_command

WORK_FIELDS = (
    "selected_nodes", "selected_edges", "selected_mutations", "selected_alleles", "clades", "choice_groups",
    "rng_draws", "source_edges_examined", "selection_signature", "workspace_bytes", "payload_copied_bytes",
    "validation_nodes", "validation_edges", "validation_clades", "validation_leaves",
    "validation_genome_branch_visits", "validation_genome_leaf_visits",
    "validation_genome_shared_subtrees_skipped", "validation_genome_shared_entries_skipped",
)


def work_signature(values, start, count):
    return {f"sample_{i}_{field}": values[f"sample_{i}_{field}"]
            for i in range(start, start + count) for field in WORK_FIELDS}


def check_virtual_reservations(values, config, recipe):
    # libogi queue::requirements reports virtual_bytes == backing_bytes for
    # its borrowed work-ring span. thread_pool::requirements composes that
    # field; the batch adds it to the source/output CDRA graph arenas. It is
    # therefore present for chain graphs too, and is not another CDRA arena.
    queue_bytes = int(values["sampling_queue_bytes"])
    if queue_bytes <= 0 or int(values["sampling_queue_capacity"]) != queue_bytes:
        raise ValueError("executor queue byte capacity/backing differs")
    graph_arenas = (recipe["count"] + 1) * (4 << 30) if config["storage"] == "cdra" else 0
    if int(values["virtual_arena_bytes"]) != graph_arenas + queue_bytes:
        raise ValueError("source/output graph arenas plus executor queue virtual span differ")


def check_sampling(values, config, recipe):
    if values["operation"] != "sampling":
        raise ValueError("child did not execute sampling")
    exact = {"sampling_seed": recipe["seed"], "sampling_start": recipe["start"], "sampling_count": recipe["count"],
             "sampling_job_budget_bytes": recipe["job_bytes"], "sampling_aggregate_budget_bytes": recipe["aggregate_bytes"],
             "workers_requested": 1, "workers_used": 1, "sample_workers_requested": config["sample_workers"],
             "sample_workers_used": config["sample_workers"], "sampling_submitted": recipe["count"],
             "sampling_succeeded": recipe["count"], "sampling_failed": 0, "sampling_cancelled": 0}
    for field, expected in exact.items():
        if int(values[field]) != expected:
            raise ValueError(f"sampling {field} differs: {values[field]} != {expected}")
    private_live = private_peaks = nodes = edges = leaves = 0
    for i in range(recipe["start"], recipe["start"] + recipe["count"]):
        prefix = f"sample_{i}_"
        n, e = int(values[prefix + "selected_nodes"]), int(values[prefix + "selected_edges"])
        leaf_count = int(values[prefix + "validation_leaves"])
        if n != e + 1 or n != int(values[prefix + "validation_nodes"]) or e != int(values[prefix + "validation_edges"]):
            raise ValueError("sample topology and complete verification counts differ")
        if leaf_count != recipe["expected_leaves"]:
            raise ValueError("sample does not contain every source runtime leaf")
        live, peak = int(values[prefix + "owned_live_bytes"]), int(values[prefix + "owned_peak_bytes"])
        if not 0 < live <= peak <= recipe["job_bytes"]:
            raise ValueError("sample violates its private owned-memory budget")
        private_live += live
        private_peaks += peak
        nodes += n
        edges += e
        leaves += leaf_count
    if int(values["nodes"]) != nodes or int(values["edges"]) != edges or int(values["leaves"]) != leaves:
        raise ValueError("aggregate output counts differ from per-ID output counts")
    if not recipe["count"] * recipe["job_bytes"] <= int(values["aggregate_reserved_bytes"]) <= recipe["aggregate_bytes"]:
        raise ValueError("aggregate admission reservation is inconsistent with private caps")
    if not private_live <= int(values["owned_live_bytes"]) <= int(values["owned_peak_upper_bound_bytes"]):
        raise ValueError("aggregate actual owned live sum is inconsistent")
    if private_peaks > int(values["owned_peak_upper_bound_bytes"]):
        raise ValueError("conservative peak envelope omits private peaks")
    check_virtual_reservations(values, config, recipe)
    for key, value in values.items():
        if key.endswith("_seconds"):
            seconds = float(value)
            if not math.isfinite(seconds) or seconds < 0:
                raise ValueError(f"invalid duration {key}")
    if float(values["sampling_executor_prepare_seconds"]) + float(values["sampling_batch_seconds"]) > float(values["sampling_dispatch_seconds"]) + 2e-8:
        raise ValueError("executor/batch time exceeds dispatch wall time")
    return work_signature(values, recipe["start"], recipe["count"])


def input_binding(path, proof_path):
    actual, proof = identity(path), json.loads(proof_path.read_text())
    if proof.get("schema") == "ogi-phylo-spr-measurement-v1":
        if proof.get("status") != "complete":
            raise ValueError("retained SPR source proof is incomplete")
        for item in proof["prevalidation"]:
            matching = [entry for entry in item["exports"] if entry["path"] == str(path)]
            if not matching:
                continue
            if item["status"] != "exact" or not item["independent_replay"] or any(
                    row["metrics"].get("verified") != "exact_spr_replay" for row in item["independent_replay"]):
                raise ValueError("matching source export lacks complete retained independent replay proof")
            if any(matching[0][field] != actual[field] for field in ("bytes", "sha256")):
                raise ValueError("input bytes differ from retained exact source export")
            return {"identity": actual, "proof_manifest": identity(proof_path), "proof_configuration": item["configuration"],
                    "source_validation_policy": proof["validation_policy"], "source_not_claimed": proof.get("not_claimed"),
                    "expected_nodes": int(item["run"]["metrics"]["nodes"]),
                    "expected_edges": int(item["run"]["metrics"]["edges"])}
    elif proof.get("schema") == "ogi-phylo-frozen-frontier-measurement-v1":
        if not proof.get("independent_larch2_validation") or not proof.get("validation"):
            raise ValueError("retained tied source proof lacks independent larch2 comparison")
        matching = [entry for entry in proof["input_identities"] if entry["path"] == str(path)]
        if matching and all(matching[0][field] == actual[field] for field in ("bytes", "sha256")):
            return {"identity": actual, "proof_manifest": identity(proof_path),
                    "source_validation_policy": proof["validation_policy"], "source_not_claimed": None,
                    "independent_larch2_validation": proof["independent_larch2_validation"]}
    raise ValueError("requested input is not bound to retained independent source evidence")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--input-proof-manifest", required=True, type=Path)
    parser.add_argument("--expected-leaves", required=True, type=int)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="copied,shared")
    parser.add_argument("--sample-workers", default="1,4")
    parser.add_argument("--seed", type=int, default=1979)
    parser.add_argument("--start", type=int, default=0)
    parser.add_argument("--count", type=int, default=4)
    parser.add_argument("--memory-bytes", type=int, default=4 << 30)
    parser.add_argument("--job-bytes", type=int, default=512 << 20)
    parser.add_argument("--address-space-bytes", type=int, default=64 << 30)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--proof-timeout", type=int, default=21600)
    parser.add_argument("--full-scale", action="store_true")
    parser.add_argument("--phase", choices=("prepare", "measure", "all"), default="all")
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--evidence-directory", required=True, type=Path)
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    manifest_path = Path(str(args.output.resolve()) + ".manifest.json")
    raw_path = Path(str(args.output.resolve()) + ".runs.jsonl")
    failure_path = Path(str(args.output.resolve()) + ".failure.json")
    owned = False
    try:
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        workers = [int(value) for value in args.sample_workers.split(",")]
        if (any(value not in ("chain", "cdra") for value in storages) or any(value not in ("copied", "shared") for value in genomes)
                or any(value < 1 or value > 64 for value in workers) or any(len(v) != len(set(v)) for v in (storages, genomes, workers))):
            raise ValueError("invalid/duplicate pool, genome policy or worker count")
        if (args.expected_leaves < 1 or args.rounds < 1 or args.warmups < 0 or args.count < 1 or args.start < 0
                or args.start + args.count > 1 << 64 or not 0 <= args.seed < 1 << 64
                or min(args.memory_bytes, args.job_bytes, args.address_space_bytes, args.proof_timeout) < 1):
            raise ValueError("invalid recipe/resource limit")
        if args.full_scale and (genomes != ["shared"] or args.expected_leaves != 588825):
            raise ValueError("campaign13 full input requires shared genomes and all 588825 samples")
        executable, verifier, native = args.ogi.resolve(), args.verifier.resolve(), args.input.resolve()
        runner = args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"
        output, evidence = args.output.resolve(), args.evidence_directory.resolve()
        configurations = [{"storage": storage, "genomes": genome, "sample_workers": count}
                          for storage in storages for genome in genomes for count in workers]
        recipe = {"seed": args.seed, "start": args.start, "count": args.count, "decoder_workers": 1,
                  "job_bytes": args.job_bytes, "aggregate_bytes": args.memory_bytes,
                  "address_space_bytes": args.address_space_bytes, "expected_leaves": args.expected_leaves,
                  "rounds": args.rounds, "warmups": args.warmups, "full_scale": args.full_scale}

        def command_for(config, prefix=None):
            command = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", config["genomes"],
                "--workers", "1", "--memory-bytes", str(args.memory_bytes), "--sample-trees", str(args.count),
                "--sample-seed", str(args.seed), "--sample-start", str(args.start), "--sample-workers", str(config["sample_workers"]),
                "--sample-job-bytes", str(args.job_bytes)]
            if prefix is not None:
                command += ["--sample-save-prefix", str(prefix)]
            return command + [str(native)]

        def save_manifest():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

        def retain(record):
            raw.write(json.dumps(record, sort_keys=True) + "\n")
            raw.flush()

        sources = {"ogi_phylo": source_identity(args.source), "libogi": source_identity(args.libogi_source)}
        programs = {str(path): identity(path) | {"build": build_identity(path)} for path in (executable, verifier, runner)}
        binding = input_binding(native, args.input_proof_manifest.resolve())
        if args.phase == "measure":
            manifest = json.loads(manifest_path.read_text())
            if manifest["status"] != "prepared" or manifest["recipe"] != recipe or manifest["configurations"] != configurations:
                raise ValueError("measurement does not match a fresh completed preparation")
            owned = True
            if manifest["input_binding"] != binding or manifest["executables"] != programs:
                raise ValueError("input evidence or frozen executable/build identity changed")
            for name, current in sources.items():
                if any(current[field] != manifest["sources"][name][field] for field in ("commit", "source_sha256")):
                    raise ValueError("source changed after independent prevalidation")
            for proof in manifest["prevalidation"]:
                for artifact in proof["artifacts"]:
                    path = Path(artifact["path"])
                    if identity(path) != artifact:
                        raise ValueError("prepared actual native/map evidence changed")
            if output.exists() or failure_path.exists():
                raise ValueError("measurement/failure output already exists")
            raw = raw_path.open("a")
        else:
            if any(path.exists() for path in (manifest_path, raw_path, output, failure_path, evidence)):
                raise ValueError("measurement or proof destination already exists")
            evidence.mkdir(parents=True)
            manifest = {"schema": "ogi-phylo-sampling-measurement-v1", "status": "prevalidating",
                "started_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(), "python": sys.version,
                "cpu_affinity": sorted(os.sched_getaffinity(0)), "sources": sources, "executables": programs,
                "input_binding": binding, "recipe": recipe, "configurations": configurations,
                "commands": [command_for(config) for config in configurations], "prevalidation": [],
                "order": "policy pairs adjacent; listed worker order in odd rounds and reverse worker order in even rounds",
                "baseline_policy": "no old baseline exists for sampling; current implementation only",
                "validation_policy": "retained source science bound by actual bytes; independent complete actual native/map/source embedding "
                    "with every node genome, edge/clade/mutation/sample; every timed ID executes in-memory exact embedding and full semantic validation",
                "lifetime_policy": "all four outputs retained through join/reduction for every worker count",
                "peak_policy": "owned live is an actual sum; SUM of private budget peaks is a conservative envelope, not observed simultaneous high-water",
                "virtual_bytes_policy": "source/output CDRA arenas (4 GiB per graph) plus the executor planner's borrowed queue virtual span; "
                    "queue span equals sampling_queue_bytes, including for chain graphs",
                "copy_policy": "initial sampler copies full source strings/sample/annotation tables per output",
                "rss_policy": "existing native helper fork/exec wait4; Python driver RSS history excluded",
                "address_cap_policy": "temporary parent soft RLIMIT_AS inherited across helper and child; restored after each existing measure call",
                "cache_policy": "warm process-independent file cache; no cache flushing",
                "timed_io_policy": "no native/map exports; requested prevalidation exports and proof checks occur before timing",
                "parallel_time_policy": "per-job extraction/verification SUM is work; never added as disjoint wall-time components"}
            with manifest_path.open("x") as destination:
                destination.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True
            raw = raw_path.open("x")
            canonical = {}
            for config in configurations:
                name = f"{config['storage']}-{config['genomes']}-workers-{config['sample_workers']}"
                prefix = evidence / name
                record = run_command(command_for(config, prefix), runner, args.proof_timeout, args.address_space_bytes)
                retain({"phase": "prevalidation_sampling", "configuration": config, **record})
                if record["returncode"] or record["timed_out"]:
                    raise RuntimeError(f"prevalidation child failed: {record['stderr']}")
                signature = check_sampling(record["metrics"], config, recipe)
                if "expected_nodes" in binding and (int(record["metrics"]["baseline_nodes"]) != binding["expected_nodes"]
                        or int(record["metrics"]["baseline_edges"]) != binding["expected_edges"]):
                    raise ValueError("prepared sampling source counts differ from retained source-export evidence")
                proof = {"configuration": config, "status": "checking", "work_signature": signature,
                         "artifacts": [], "independent_verification": []}
                manifest["prevalidation"].append(proof)
                for sample_id in range(args.start, args.start + args.count):
                    native_output = Path(f"{prefix}.sample-{sample_id}.pb")
                    source_map = Path(f"{prefix}.sample-{sample_id}.map")
                    proof["artifacts"] += [identity(native_output), identity(source_map)]
                    command = [str(verifier), "--source", str(native), "--candidate", str(native_output), "--map", str(source_map),
                               "--seed", str(args.seed), "--id", str(sample_id), "--memory-bytes", str(args.memory_bytes)]
                    checked = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                    retain({"phase": "prevalidation_independent_embedding", "configuration": config, "logical_id": sample_id, **checked})
                    proof["independent_verification"].append(checked)
                    if checked["returncode"] or checked["timed_out"] or checked["metrics"].get("verified") != "exact":
                        raise RuntimeError(f"independent actual-byte embedding rejected: {checked['stderr']}")
                policy = config["storage"], config["genomes"]
                if policy in canonical:
                    previous = canonical[policy]
                    if previous["work_signature"] != signature or any(not files_equal(Path(a["path"]), Path(b["path"]))
                            for a, b in zip(previous["artifacts"], proof["artifacts"])):
                        raise ValueError("worker counts changed actual native/map bytes or deterministic scientific work")
                    proof["byte_identical_first_worker_configuration"] = True
                else:
                    canonical[policy] = proof
                proof["status"] = "exact"
                save_manifest()
                print(f"prevalidated {name}: {args.count} actual native/map embeddings", file=sys.stderr)
            manifest["status"] = "prepared"
            manifest["prepared_utc"] = datetime.now(timezone.utc).isoformat()
            manifest["proof_pairs"] = len(configurations) * args.count
            save_manifest()
            if args.phase == "prepare":
                return 0

        def measured(config, phase, **sequence):
            command = command_for(config)
            previous = resource.getrlimit(resource.RLIMIT_AS)
            try:
                resource.setrlimit(resource.RLIMIT_AS, (args.address_space_bytes, previous[1]))
                elapsed, usage, values = measure(command, runner)
            except (OSError, RuntimeError, ValueError) as failure:
                retain({"phase": phase, "configuration": config, **sequence, "command": command,
                        "returncode": None, "error": str(failure), "error_type": type(failure).__name__})
                raise
            finally:
                resource.setrlimit(resource.RLIMIT_AS, previous)
            native_measurements = {"process_wall_seconds": f"{elapsed:.9f}", "peak_rss_kib": str(usage.ru_maxrss),
                                   "user_seconds": f"{usage.ru_utime:.6f}", "system_seconds": f"{usage.ru_stime:.6f}"}
            retain({"phase": phase, "configuration": config, **sequence, "command": command, "returncode": 0,
                    "metrics": values, "native_measurements": native_measurements})
            signature = check_sampling(values, config, recipe)
            proof = next(item for item in manifest["prevalidation"] if item["configuration"] == config)
            if signature != proof["work_signature"]:
                raise ValueError("complete timed scientific work differs from independently verified output")
            return {**values, **native_measurements}

        manifest["status"] = "measuring"
        save_manifest()
        for config in configurations:
            for warmup in range(1, args.warmups + 1):
                measured(config, "warmup", warmup=warmup)
        rows = []
        for round_number in range(1, args.rounds + 1):
            ordered = [{"storage": storage, "genomes": genome, "sample_workers": count}
                       for storage in storages for genome in genomes
                       for count in (workers if round_number % 2 else reversed(workers))]
            for order, config in enumerate(ordered, 1):
                values = measured(config, "measured", round=round_number, order=order)
                row = {"round": round_number, "order": order, **config, "seed": args.seed, "start": args.start, "count": args.count,
                       "input_sha256": binding["identity"]["sha256"], "executable_sha256": programs[str(executable)]["sha256"], **values}
                rows.append(row)
                print(f"round {round_number}: {config}: batch {values['sampling_batch_seconds']}s whole {values['total_seconds']}s", file=sys.stderr)
        for path in (executable, verifier, runner):
            if file_sha256(path) != programs[str(path)]["sha256"]:
                raise ValueError("frozen executable changed during acquisition")
        if identity(native) != binding["identity"]:
            raise ValueError("frozen source bytes changed during acquisition")
        for name, before in sources.items():
            current = source_identity(args.source if name == "ogi_phylo" else args.libogi_source)
            if any(current[field] != before[field] for field in ("commit", "source_sha256")):
                raise ValueError("source changed during acquisition")
        leading = ["round", "order", "operation", "storage", "genomes", "sample_workers", "seed", "start", "count",
                   "input_sha256", "executable_sha256", "process_wall_seconds", "total_seconds", "load_seconds",
                   "sampling_source_prepare_seconds", "sampling_executor_prepare_seconds", "sampling_batch_seconds",
                   "peak_rss_kib", "owned_live_bytes", "owned_peak_upper_bound_bytes", "virtual_arena_bytes"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(),
                        measured_rows=len(rows), warmup_rows=len(configurations) * args.warmups)
        save_manifest()
        return 0
    except (OSError, RuntimeError, ValueError, KeyError, StopIteration) as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                            failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            with failure_path.open("x") as destination:
                destination.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"sampling benchmark failed: {failure}", file=sys.stderr)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
