#!/usr/bin/env python3
"""Exact-prevalidated seeded SPR observations, optionally paired with a baseline.

Small matrices compare the actual exported alternatives with actual larch2
merge. Full-size matrices never materialize a graph text dump: they require
source-inventory evidence, independent complete move replay for every emitted
tree, the runtime's complete merged-DAG validation, and byte-exact exports
across the requested allocator/genome policies. That is deliberately not a
claim of a full-size independent larch2 merge comparison.

With --baseline, every requested policy runs both frozen and current programs.
Accepted move logs and every native export must match byte-for-byte before
timing; rounds interleave implementations within each policy. Older programs
need not emit newly added work metrics: their missing TSV cells remain empty.
"""

import argparse
import csv
import gc
import hashlib
import json
import os
from pathlib import Path
import platform
import resource
import signal
import subprocess
import sys
import tempfile
import time
from datetime import datetime, timezone

from benchmark_loaders import build_identity, file_sha256, source_identity
from compare_loaders import ComparisonError, Graph, compare


OUTPUT_SIGNATURE_KEYS = (
    "nodes", "edges", "leaves", "baseline_nodes", "baseline_edges", "baseline_leaves",
    "spr_final_rng_state", "spr_moves_attempted", "spr_moves_accepted", "spr_moves_rejected",
    "spr_live_nodes", "spr_live_edges", "spr_node_slots", "spr_edge_slots", "spr_ancestor_steps",
    "merge_graphs_added",
)


def emission_steps(moves, every):
    return list(range(every, moves, every)) + [moves] if every else [moves]


def files_equal(left, right):
    if left.stat().st_size != right.stat().st_size:
        return False
    with left.open("rb") as a, right.open("rb") as b:
        while block := a.read(65536):
            if block != b.read(len(block)):
                return False
        return not b.read(1)


def identity(path):
    return {"path": str(path), "bytes": path.stat().st_size, "sha256": file_sha256(path)}


def run_command(command, runner, timeout, address_space):
    """Return failures too, so each attempted child survives in the raw JSONL."""
    def cap():
        resource.setrlimit(resource.RLIMIT_AS, (address_space, address_space))

    with tempfile.TemporaryFile(mode="w+t") as measurements:
        start = time.monotonic()
        try:
            child = subprocess.Popen([str(runner), "--metrics-fd", str(measurements.fileno()), *command],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                pass_fds=(measurements.fileno(),), start_new_session=True, preexec_fn=cap)
        except OSError as failure:
            return {"command": command, "returncode": 127, "timed_out": False,
                    "stdout": "", "stderr": str(failure), "native_measurements": {},
                    "driver_seconds": time.monotonic() - start, "metrics": {}, "startup_error": True}
        timed_out = False
        try:
            stdout, stderr = child.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            os.killpg(child.pid, signal.SIGTERM)
            try:
                stdout, stderr = child.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(child.pid, signal.SIGKILL)
                stdout, stderr = child.communicate()
        measurements.seek(0)
        native = dict(line.rstrip("\n").split("\t", 1) for line in measurements if "\t" in line)
    return {"command": command, "returncode": child.returncode, "timed_out": timed_out,
            "stdout": stdout, "stderr": stderr, "native_measurements": native,
            "driver_seconds": time.monotonic() - start,
            "metrics": dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)}


def check_spr(record, moves, variants, merged):
    if record["returncode"] or record["timed_out"]:
        raise RuntimeError(f"SPR child failed: {record['command']}: {record['stderr']}")
    values = record["metrics"]
    # A missing value on both sides is not an established output signature.
    # Apply this check to prevalidation, warmups and measured observations alike.
    for key in OUTPUT_SIGNATURE_KEYS:
        if key not in values or not isinstance(values[key], str) or not values[key].strip():
            raise RuntimeError(f"SPR missing required output signature: {key}")
    expected = {"spr_moves_accepted": str(moves), "spr_variants_emitted": str(variants),
                "semantic_validation": "pass", "exact_snapshot_verification": "pass"}
    if merged:
        expected["merge_graphs_added"] = str(variants + 1)
    for key, value in expected.items():
        if values.get(key) != value:
            raise RuntimeError(f"SPR did not establish {key}={value}: {values.get(key)}")
    if any(int(values.get(key, "0")) for key in ("spr_budget_failures", "spr_exhausted")):
        raise RuntimeError("SPR reported budget failure or exhausted proposal attempts")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", type=Path, required=True)
    parser.add_argument("--baseline", type=Path, help="frozen executable for paired before/after observations")
    parser.add_argument("--baseline-source", type=Path, help="source checkout used to build --baseline")
    parser.add_argument("--verifier", type=Path, required=True)
    parser.add_argument("--larch2", type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--conversion-manifest", type=Path, required=True)
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="shared,copied")
    parser.add_argument("--seeds", default="1979,2718")
    parser.add_argument("--workers", type=int, default=1)
    parser.add_argument("--moves", type=int, default=32)
    parser.add_argument("--snapshot-every", type=int, default=16)
    parser.add_argument("--validate-every", type=int, default=16)
    parser.add_argument("--attempts", type=int, default=1000)
    parser.add_argument("--no-merge", action="store_true")
    parser.add_argument("--full-scale", action="store_true",
                        help="explicitly omit graph text/larch2 merge; retain exact independent full replay")
    parser.add_argument("--oracle-node-limit", type=int, default=25000)
    parser.add_argument("--memory-bytes", type=int, default=8 << 30)
    parser.add_argument("--address-space-bytes", type=int, default=32 << 30)
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--evidence-directory", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest, manifest_path, raw, owned = None, None, None, False
    try:
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        seeds = [int(value) for value in args.seeds.split(",")]
        if (not storages or any(value not in ("chain", "cdra") for value in storages)
                or not genomes or any(value not in ("shared", "copied") for value in genomes)
                or len(storages) != len(set(storages)) or len(genomes) != len(set(genomes))
                or not seeds or len(seeds) != len(set(seeds)) or any(not 0 <= value < 1 << 64 for value in seeds)):
            raise ValueError("invalid or duplicate policy/seed")
        if (not 1 <= args.workers <= 64 or args.moves < 0 or args.snapshot_every < 0 or args.validate_every < 0
                or args.rounds < 1 or args.warmups < 0
                or any(value < 1 for value in (args.attempts, args.memory_bytes, args.address_space_bytes,
                                               args.timeout, args.oracle_node_limit))):
            raise ValueError("invalid cadence, rounds or resource cap")
        if not args.full_scale and not args.larch2:
            raise ValueError("bounded small matrices require --larch2; use --full-scale explicitly otherwise")
        if bool(args.baseline) != bool(args.baseline_source):
            raise ValueError("--baseline and --baseline-source must be provided together")
        ogi, verifier, native = args.ogi.resolve(), args.verifier.resolve(), args.input.resolve()
        baseline = args.baseline.resolve() if args.baseline else None
        larch2 = args.larch2.resolve() if args.larch2 else None
        runner = args.runner.resolve() if args.runner else ogi.parent / "ogi_phylo_measure"
        conversion_path = args.conversion_manifest.resolve()
        conversion = json.loads(conversion_path.read_text())
        if conversion.get("status") != "verified":
            raise ValueError("conversion manifest does not establish exact source verification")
        original = conversion["output_identities"]["native"]
        if native.stat().st_size != original["bytes"] or file_sha256(native) != original["sha256"]:
            raise ValueError("native input differs from exactly source-verified conversion")
        inventory_original = conversion["output_identities"]["inventory"]
        inventory = Path(inventory_original["path"]).resolve()
        if inventory.stat().st_size != inventory_original["bytes"] or file_sha256(inventory) != inventory_original["sha256"]:
            raise ValueError("scientific inventory differs from independent source preparation")
        if not conversion.get("verification") or any(item.get("metrics", {}).get("verified") != "exact"
                                                       for item in conversion["verification"]):
            raise ValueError("conversion lacks successful complete scientific inventory verification")
        if not args.full_scale and int(conversion["conversion"]["metrics"]["nodes"]) > args.oracle_node_limit:
            raise ValueError("small actual-larch2 oracle node cap exceeded; select explicit --full-scale")
        output = args.output.resolve()
        manifest_path = Path(str(output) + ".manifest.json")
        raw_path = Path(str(output) + ".runs.jsonl")
        failure_path = Path(str(output) + ".failure.json")
        evidence = args.evidence_directory.resolve()
        if any(path.exists() for path in (output, manifest_path, raw_path, failure_path, evidence)):
            raise ValueError("measurement/evidence outputs already exist")
        if not output.parent.is_dir():
            raise ValueError("measurement parent directory is missing")
        evidence.mkdir(parents=True)
        executables = {ogi, verifier, runner} | ({larch2} if larch2 else set()) | ({baseline} if baseline else set())
        identities = {str(path): identity(path) | {"build": build_identity(path)} for path in executables}
        programs = {"baseline": baseline, "current": ogi} if baseline else {"current": ogi}
        configurations = [{"storage": storage, "genomes": genome, "seed": seed, "workers": args.workers,
                           **({"implementation": implementation} if baseline else {})}
                          for seed in seeds for storage in storages for genome in genomes
                          for implementation in programs]
        steps = emission_steps(args.moves, args.snapshot_every)

        def executable_for(config):
            return programs[config.get("implementation", "current")]

        def configuration_key(config):
            return config.get("implementation", "current"), config["seed"], config["storage"], config["genomes"]

        def command_for(config):
            command = [str(executable_for(config)), "--format", "native", "--storage", config["storage"],
                "--genomes", config["genomes"], "--workers", str(config["workers"]),
                "--memory-bytes", str(args.memory_bytes), "--spr-moves", str(args.moves),
                "--spr-seed", str(config["seed"]), "--spr-attempts", str(args.attempts),
                "--spr-snapshot-every", str(args.snapshot_every),
                "--spr-validate-every", str(args.validate_every)]
            return command + ([] if args.no_merge else ["--spr-merge"]) + [str(native)]

        sources = {"ogi_phylo": source_identity(args.source), "libogi": source_identity(args.libogi_source),
                   "larch2": source_identity(args.larch2_source) if larch2 else None}
        if baseline:
            sources["baseline"] = source_identity(args.baseline_source)
        manifest = {"schema": "ogi-phylo-spr-measurement-v1", "status": "prevalidating",
            "started_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(),
            "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
            "sources": sources, "paired_baseline": bool(baseline),
            "implementations": {name: str(path) for name, path in programs.items()},
            "executables": identities, "input": identity(native), "conversion_manifest": identity(conversion_path),
            "scientific_inventory": identity(inventory), "current_source_inventory_verification": [],
            "preparation_policy": conversion["policy"], "full_scale": args.full_scale,
            "validation_policy": "exact source inventory; independent complete SPR replay for every emitted tree; "
                "full runtime final-graph validation; byte-exact exports across requested policies" +
                (" and frozen/current implementations" if baseline else "") +
                ("; actual independent larch2 merge on emitted alternatives" if not args.full_scale and not args.no_merge else ""),
            "not_claimed": "independent full-size larch2 merged-DAG equality" if args.full_scale else None,
            "resource_caps": {"owned_bytes": args.memory_bytes, "address_space_bytes": args.address_space_bytes,
                              "process_timeout_seconds": args.timeout},
            "moves": args.moves, "snapshot_every": args.snapshot_every, "validate_every": args.validate_every,
            "attempts_per_step": args.attempts, "merge": not args.no_merge, "emission_steps": steps,
            "rounds": args.rounds, "warmups_per_configuration": args.warmups,
            "rss_policy": "native helper fork/exec wait4; Python driver RSS history excluded",
            "order": "listed on odd rounds, reversed on even rounds; " +
                ("baseline/current interleaved per policy; " if baseline else "") + "fresh process per observation",
            "cache_policy": "warm process-independent file cache; no cache flushing",
            "timed_io_policy": "move logs and variant exports disabled; preparation and prevalidation are separate",
            "configurations": [config | {"command": command_for(config)} for config in configurations],
            "prevalidation": []}
        with manifest_path.open("x") as destination:
            json.dump(manifest, destination, indent=2, sort_keys=True)
            destination.write("\n")
        owned = True
        raw = raw_path.open("x")

        def invoke(command, phase, config, dump=False, sequence=None):
            record = run_command(command, runner, args.timeout, args.address_space_bytes)
            retained = record.copy()
            if dump:
                retained["stdout_bytes"] = len(record["stdout"].encode())
                retained["stdout_sha256"] = hashlib.sha256(record["stdout"].encode()).hexdigest()
                retained.pop("stdout")
                retained.pop("metrics")
            raw.write(json.dumps({"phase": phase, "configuration": config, **(sequence or {}), **retained}, sort_keys=True) + "\n")
            raw.flush()
            if record["returncode"] or record["timed_out"]:
                raise RuntimeError(f"{phase} child failed ({record['returncode']}): {command}: {record['stderr']}")
            if not {"process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds"} <= record["native_measurements"].keys():
                raise RuntimeError("successful child lacks required native-helper measurements")
            return record

        canonical, prevalidated_metrics, source_checked = {}, {}, set()
        for index, config in enumerate(configurations):
            policy = config["storage"], config["genomes"]
            if policy not in source_checked:
                source_proof = invoke([str(verifier), "--storage", config["storage"], "--genomes", config["genomes"],
                    "--memory-bytes", str(args.memory_bytes), str(native), str(inventory)],
                    "prevalidation_source_inventory", config)
                if source_proof["metrics"].get("verified") != "exact":
                    raise RuntimeError("current verifier did not establish exact source scientific equality")
                manifest["current_source_inventory_verification"].append({"storage": config["storage"],
                    "genomes": config["genomes"], "run": source_proof})
                source_checked.add(policy)
            name = f"seed-{config['seed']}-{config['storage']}-{config['genomes']}"
            if baseline:
                name = config["implementation"] + "-" + name
            prefix, log = evidence / name, evidence / (name + ".moves.tsv")
            command = command_for(config)
            command[-1:-1] = ["--spr-move-log", str(log), "--spr-save-prefix", str(prefix)]
            record = invoke(command, "prevalidation_spr", config)
            variants = [Path(f"{prefix}.step-{step}.pb") for step in steps]
            exports = variants + ([] if args.no_merge else [Path(f"{prefix}.merged.pb")])
            proof = {"configuration": config, "status": "checking", "run": record, "independent_replay": [],
                     "output_signature": {key: record["metrics"][key] for key in OUTPUT_SIGNATURE_KEYS
                                          if key in record["metrics"]}}
            # Keep the attempted proof and already completed replay records even
            # if a later scientific or byte-exact comparison rejects it.
            manifest["prevalidation"].append(proof)
            proof["move_log"] = identity(log)
            proof["exports"] = [identity(path) for path in exports]
            check_spr(record, args.moves, len(steps), not args.no_merge)
            prevalidated_metrics[configuration_key(config)] = record["metrics"]
            for step, variant in zip(steps, variants):
                replay = invoke([str(verifier), "--storage", config["storage"], "--genomes", config["genomes"],
                    "--memory-bytes", str(args.memory_bytes), "--replay-log", str(log), "--replay-step", str(step),
                    str(native), str(variant)], "prevalidation_replay", config)
                if replay["metrics"].get("verified") != "exact_spr_replay":
                    raise RuntimeError("independent replay did not establish exact full scientific equality")
                proof["independent_replay"].append(replay)
            if config["seed"] in canonical:
                prior_log, prior_exports, prior_signature = canonical[config["seed"]]
                if not files_equal(log, prior_log) or any(not files_equal(a, b) for a, b in zip(exports, prior_exports)):
                    raise ComparisonError("same-seed policy/implementation outputs differ byte-for-byte")
                if proof["output_signature"] != prior_signature:
                    raise ComparisonError("same-seed policy/implementation output signatures differ")
                proof["byte_identical_first_policy"] = True
                if baseline and config["implementation"] == "current":
                    proof["byte_identical_frozen_baseline"] = True
            else:
                canonical[config["seed"]] = log, exports, proof["output_signature"]
                if not args.full_scale and not args.no_merge:
                    oracle_run = invoke([str(larch2), "--format", "native", "--merge", "--dump",
                        str(native), *map(str, variants)], "prevalidation_actual_larch2_merge", config, dump=True)
                    candidate_run = invoke([str(ogi), "--format", "native", "--memory-bytes", str(args.memory_bytes),
                        "--validate", "--dump", str(exports[-1])], "prevalidation_merged_dump", config, dump=True)
                    proof["independent_larch2_comparison"] = compare(Graph(candidate_run["stdout"]), Graph(oracle_run["stdout"]))
                    del oracle_run, candidate_run
                    gc.collect()
            proof["status"] = "exact"
            with manifest_path.open("w") as destination:
                json.dump(manifest, destination, indent=2, sort_keys=True)
                destination.write("\n")
            print(f"prevalidated {index + 1}/{len(configurations)}: {name}", file=sys.stderr)
        manifest["status"] = "measuring"
        rows = []

        def check_timed(record, config):
            check_spr(record, args.moves, len(steps), not args.no_merge)
            prior = prevalidated_metrics[configuration_key(config)]
            for key in OUTPUT_SIGNATURE_KEYS:
                if record["metrics"][key] != prior[key]:
                    raise RuntimeError(f"timed {key} differs from exactly prevalidated run")

        for config in configurations:
            for number in range(1, args.warmups + 1):
                record = invoke(command_for(config), "warmup", config, sequence={"warmup": number})
                check_timed(record, config)
        for number in range(1, args.rounds + 1):
            for order, config in enumerate(configurations if number % 2 else reversed(configurations), 1):
                record = invoke(command_for(config), "measured", config, sequence={"round": number, "order": order})
                check_timed(record, config)
                row = {"round": number, "order": order, "operation": "spr", **config,
                    "executable_sha256": identities[str(executable_for(config))]["sha256"], "input_sha256": original["sha256"],
                    **record["metrics"], **record["native_measurements"]}
                rows.append(row)
                print(f"round {number}: {config}: {row.get('total_seconds')}s {row.get('peak_rss_kib')} KiB", file=sys.stderr)
        for path in executables:
            if file_sha256(path) != identities[str(path)]["sha256"]:
                raise RuntimeError("an executable changed during acquisition")
        if file_sha256(native) != original["sha256"]:
            raise RuntimeError("native source input changed during acquisition")
        if file_sha256(inventory) != inventory_original["sha256"]:
            raise RuntimeError("scientific inventory changed during acquisition")
        leading = ["round", "order", "operation", "storage", "genomes", "workers", "seed", "executable_sha256",
                   "input_sha256", "process_wall_seconds", "total_seconds", "load_seconds", "spr_edit_seconds",
                   "merge_seconds", "snapshot_seconds", "owned_peak_bytes", "peak_rss_kib"]
        if baseline:
            leading.insert(3, "implementation")
        fields = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, fields, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(),
                        timed_rows=len(rows), warmup_rows=len(configurations) * args.warmups)
        with manifest_path.open("w") as destination:
            json.dump(manifest, destination, indent=2, sort_keys=True)
            destination.write("\n")
        return 0
    except (ComparisonError, MemoryError, OSError, RuntimeError, ValueError, KeyError) as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                            failed_utc=datetime.now(timezone.utc).isoformat())
            with manifest_path.open("w") as destination:
                json.dump(manifest, destination, indent=2, sort_keys=True)
                destination.write("\n")
            with Path(str(args.output.resolve()) + ".failure.json").open("x") as destination:
                json.dump(manifest, destination, indent=2, sort_keys=True)
                destination.write("\n")
        print(f"SPR benchmark failed: {failure}", file=sys.stderr)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
