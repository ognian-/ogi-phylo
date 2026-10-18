#!/usr/bin/env python3
"""Campaign16 bounded session evidence and matched one/four-worker timing.

Prepare BOTH inputs before measuring either. Search rounds and measurement
repetitions are separate bounds. Never overwrite/restart an acquisition epoch.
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

from benchmark_loaders import build_identity, source_identity
from benchmark_scored_spr import FROZEN, input_binding, same_sources, validate_native_measurements
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import ComparisonError
from session_evidence import check_session, prove_session_exports

SCHEMA = "ogi-phylo-scored-spr-session-measurement-v1"


def validate_scalar_stream(record):
    """CLI metrics are unique two-column scalars, not graph dump records."""
    pairs = [line.split("\t") for line in record["stdout"].splitlines()]
    if (not pairs or any(len(pair) != 2 or not pair[0] for pair in pairs)
            or len({pair[0] for pair in pairs}) != len(pairs)
            or dict(pairs) != record["metrics"]):
        raise ValueError("session CLI emitted duplicate/malformed scalar metrics")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ogi", "fitch-verifier", "spr-verifier", "sampling-verifier", "larch2",
                 "input-proof-manifest", "output", "evidence-directory"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--peer-prepared-manifest", type=Path)
    parser.add_argument("--expected-leaves", type=int, required=True, choices=(256, 9984))
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="copied")
    parser.add_argument("--scored-spr-workers", default="1,4")
    parser.add_argument("--search-rounds", type=int, default=3)
    parser.add_argument("--seed", type=int, default=1979)
    parser.add_argument("--max-attempts", type=int, default=64)
    parser.add_argument("--tile-sites", type=int, default=16)
    parser.add_argument("--max-active-sites", type=int, default=1000000)
    parser.add_argument("--max-node-site-work", type=int, default=1000000000)
    parser.add_argument("--memory-bytes", type=int, default=8 << 30)
    parser.add_argument("--job-bytes", type=int, default=512 << 20)
    parser.add_argument("--merge-bytes", type=int, default=512 << 20)
    parser.add_argument("--address-space-bytes", type=int, default=96 << 30)
    parser.add_argument("--rounds", type=int, default=3, help="measurement repetitions, NOT search rounds")
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--proof-timeout", type=int, default=21600)
    parser.add_argument("--phase", required=True, choices=("prepare", "measure"))
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    owned = False
    raw_sequence = 0
    output = args.output.resolve()
    manifest_path, raw_path, failure_path = (Path(str(output) + suffix)
        for suffix in (".manifest.json", ".runs.jsonl", ".failure.json"))
    try:
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        workers = list(map(int, args.scored_spr_workers.split(",")))
        actual_recipe = (args.search_rounds, args.seed, args.max_attempts, args.tile_sites,
            args.max_active_sites, args.max_node_site_work, args.memory_bytes, args.job_bytes,
            args.merge_bytes, args.address_space_bytes, args.rounds, args.warmups)
        if (storages != ["chain", "cdra"] or genomes != ["copied"] or workers != [1, 4]
                or actual_recipe != (3, 1979, 64, 16, 1000000, 1000000000,
                    8 << 30, 512 << 20, 512 << 20, 96 << 30, 3, 1)
                or args.proof_timeout <= 0):
            raise ValueError("Campaign16 requires its frozen bounded copied-genome recipe")
        root, native = args.source.resolve(), args.input.resolve()
        frozen = FROZEN[args.expected_leaves]
        expected = root / f"build/workloads/campaign14/proof-{frozen['label']}/chain-shared-workers-1.fitch-0.pb"
        if native != expected or identity(native)["sha256"] != frozen["sha256"]:
            raise ValueError("input is not the frozen retained Campaign14 canonical output")
        executable = args.ogi.resolve()
        runner = args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"
        paths = {"ogi": executable, "runner": runner, "fitch_verifier": args.fitch_verifier.resolve(),
            "spr_verifier": args.spr_verifier.resolve(), "sampling_verifier": args.sampling_verifier.resolve(),
            "larch2": args.larch2.resolve()}
        programs = {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}
        directories = {"ogi_phylo": root, "libogi": args.libogi_source.resolve(), "larch2": args.larch2_source.resolve()}
        sources = {name: source_identity(path) for name, path in directories.items()}
        binding = input_binding(native, args.input_proof_manifest.resolve())
        if any(binding[k] != frozen[k] for k in ("nodes", "edges", "score", "ua_score")) or binding["leaves"] != args.expected_leaves:
            raise ValueError("retained source science differs from the frozen dataset")
        evidence = args.evidence_directory.resolve()
        configurations = [{"storage": pool, "genomes": genome, "scored_spr_workers": count}
            for pool in storages for genome in genomes for count in workers]
        recipe = {"count": 4, "search_rounds": args.search_rounds, "decoder_workers": 1,
            "seed": args.seed, "max_attempts": args.max_attempts, "tile_sites": args.tile_sites,
            "max_active_sites": args.max_active_sites, "max_node_site_work": args.max_node_site_work,
            "normalization_bytes": args.job_bytes, "job_bytes": args.job_bytes, "merge_bytes": args.merge_bytes,
            "aggregate_bytes": args.memory_bytes, "address_space_bytes": args.address_space_bytes,
            "proof_timeout_seconds": args.proof_timeout,
            "expected_leaves": args.expected_leaves, "rounds": args.rounds, "warmups": args.warmups}

        def cli(config, prefix=None):
            command = [str(executable), "--format", "native", "--storage", config["storage"],
                "--genomes", config["genomes"], "--workers", "1", "--memory-bytes", str(args.memory_bytes),
                "--scored-spr-session", "--scored-spr-rounds", str(args.search_rounds),
                "--scored-spr-candidates", "4", "--scored-spr-workers", str(config["scored_spr_workers"]),
                "--scored-spr-job-bytes", str(args.job_bytes), "--scored-spr-merge-bytes", str(args.merge_bytes),
                "--scored-spr-seed", str(args.seed), "--scored-spr-max-attempts", str(args.max_attempts),
                "--scored-spr-tile-sites", str(args.tile_sites), "--scored-spr-max-active-sites", str(args.max_active_sites),
                "--scored-spr-max-node-site-work", str(args.max_node_site_work)]
            if prefix is not None:
                command += ["--scored-spr-save-prefix", str(prefix)]
            return command + [str(native)]

        def save():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

        def retain(record):
            nonlocal raw_sequence
            raw_sequence += 1
            raw.write(json.dumps({"raw_sequence": raw_sequence,
                "execution_limits": {"timeout_seconds": args.proof_timeout,
                    "address_space_bytes": args.address_space_bytes}, **record}, sort_keys=True) + "\n")
            raw.flush()
            return raw_sequence

        def check_artifacts(proof):
            for record in proof.get("artifacts", []) + proof.get("independent_stdout_artifacts", []):
                if identity(Path(record["path"])) != record:
                    raise ValueError("prepared actual proof bytes changed")

        def recheck():
            if programs != {name: identity(path) | {"build": build_identity(path)} for name, path in paths.items()}:
                raise ValueError("frozen program/compiler/build identity changed")
            if not same_sources(sources, {name: source_identity(path) for name, path in directories.items()}):
                raise ValueError("frozen source changed")
            if input_binding(native, args.input_proof_manifest.resolve()) != binding:
                raise ValueError("input/map/complete upstream lineage changed")
            for proof in manifest["prevalidation"]:
                check_artifacts(proof)

        if args.phase == "measure":
            if output.exists() or failure_path.exists():
                raise ValueError("measurement or retained failed epoch already exists")
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest.get("status") != "prepared"
                    or manifest["recipe"] != recipe or manifest["configurations"] != configurations
                    or manifest["input_binding"] != binding or manifest["executables"] != programs
                    or not same_sources(manifest["sources"], sources)
                    or [p["configuration"] for p in manifest["prevalidation"]] != configurations
                    or any(x["status"] != "exact" for x in manifest["prevalidation"])):
                raise ValueError("measurement does not match a complete frozen preparation")
            if not args.peer_prepared_manifest or args.peer_prepared_manifest.resolve() == manifest_path:
                raise ValueError("prepare BOTH datasets before timing; specify the OTHER prepared manifest")
            peer_path = args.peer_prepared_manifest.resolve()
            peer = json.loads(peer_path.read_text())
            peer_recipe, own_recipe = dict(peer["recipe"]), dict(recipe)
            other_leaves = peer_recipe.pop("expected_leaves")
            own_recipe.pop("expected_leaves")
            if (peer.get("schema") != SCHEMA or peer.get("status") not in ("prepared", "complete")
                    or {other_leaves, args.expected_leaves} != {256, 9984} or peer_recipe != own_recipe
                    or peer["configurations"] != configurations or peer["executables"] != programs
                    or not same_sources(peer["sources"], sources)
                    or [p["configuration"] for p in peer["prevalidation"]] != configurations
                    or any(x["status"] != "exact" for x in peer["prevalidation"])):
                raise ValueError("OTHER dataset has no matching complete preparation")
            if peer["status"] == "complete" and peer["measuring_utc"] < manifest["prepared_utc"]:
                raise ValueError("OTHER dataset was timed before both preparations finished")
            b = peer["input_binding"]
            if input_binding(Path(b["input_identity"]["path"]), Path(b["proof_manifest"]["path"])) != b:
                raise ValueError("OTHER prepared input lineage changed")
            for proof in peer["prevalidation"]:
                check_artifacts(proof)
            manifest["peer_preparation"] = {"path": str(peer_path), "prepared_utc": peer["prepared_utc"],
                "expected_leaves": other_leaves, "status_when_checked": peer["status"],
                "input_identity": peer["input_binding"]["input_identity"]}
            recheck()
            previous = [json.loads(line) for line in raw_path.read_text().splitlines()]
            if (len(previous) != manifest["raw_records"]
                    or any(x["raw_sequence"] != i for i, x in enumerate(previous, 1))
                    or any(x["returncode"] or x["timed_out"] for x in previous)
                    or any(x["phase"] in ("warmup", "measured") for x in previous)):
                raise ValueError("timing has already started; never restart the epoch")
            raw_sequence = len(previous)
            owned = True
            raw = raw_path.open("a")
        else:
            if any(p.exists() for p in (output, manifest_path, raw_path, failure_path, evidence)):
                raise ValueError("destination exists; preserve attempts and use a fresh epoch")
            evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "prevalidating", "started_utc": datetime.now(timezone.utc).isoformat(),
                "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                "sources": sources, "executables": programs, "input_binding": binding, "recipe": recipe,
                "configurations": configurations, "commands": [cli(x) for x in configurations],
                "source_prevalidation": [], "prevalidation": [],
                "order": "adjacent policies; P1/P4 on odd measurement repetitions, P4/P1 on even",
                "baseline_policy": "same bounded THREE-round session at one/four workers; no fabricated old session baseline",
                "validation_policy": "both complete actual normalization/every-round SPR/Sankoff/strict-promotion/final accumulated-DAG proofs before ANY timing",
                "lifetime_policy": "normalize once; immutable current incumbent per round; stable promotion; inspect/export before next round retires losers; serial merge initial plus each strict winner once",
                "peak_policy": "live unique budget-current sum versus conservative independent-peak envelope and quotas; never sum repeated batch owners",
                "copy_policy": "cumulative per-budget tracked copies once, not repeated input snapshots or logical-copy counters",
                "virtual_bytes_policy": "current retained/stage upper arenas distinct from cumulative acquired/released history and process VA cap",
                "rss_policy": "native fork/exec wait4, excluding Python driver RSS history",
                "cache_policy": "warm file cache; no special host qualification or confidence claims",
                "timed_io_policy": "no proof exports during timing; all in-memory scientific checks retained",
                "failure_policy": "retain every attempt; no discarded failure or automatic restart/redraw"}
            with manifest_path.open("x") as target:
                target.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True
            raw = raw_path.open("x")
            upstream = binding["sampling_binding"]
            sample = upstream["inputs"][0]
            commands = [("source_embedding", [str(paths["sampling_verifier"]), "--source", upstream["upstream_binding"]["identity"]["path"],
                "--candidate", sample["identity"]["path"], "--map", sample["provenance"]["path"], "--seed", str(upstream["sampling_seed"]),
                "--id", "0", "--memory-bytes", str(args.memory_bytes)]),
                ("source_fitch", [str(paths["fitch_verifier"]), "--source", sample["identity"]["path"], "--candidate", str(native),
                "--map", binding["provenance"]["path"], "--id", "0", "--memory-bytes", str(args.memory_bytes)])]
            for phase, command in commands:
                record = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                retain({"phase": "prevalidation_" + phase, **record})
                manifest["source_prevalidation"].append({"phase": phase, **record})
                save()
                validate_native_measurements(record)
                expected = "exact" if phase == "source_embedding" else "exact_fitch_sankoff"
                if record["metrics"].get("verified") != expected or any(int(record["metrics"][k]) != binding[k] for k in ("nodes", "edges")):
                    raise ValueError("fresh source proof differs from retained source science")
                if phase == "source_fitch" and any(int(record["metrics"][k]) != binding[k] for k in ("leaves", "score", "ua_score")):
                    raise ValueError("fresh source Sankoff score/leaves differ")
            canonical = {}
            for config in configurations:
                name = f"{config['storage']}-{config['genomes']}-workers-{config['scored_spr_workers']}"
                prefix = evidence / name
                proof = {"configuration": config, "prefix": str(prefix), "status": "running"}
                manifest["prevalidation"].append(proof)
                save()
                record = run_command(cli(config, prefix), runner, args.proof_timeout, args.address_space_bytes)
                proof["raw_sequence"] = retain({"phase": "prevalidation_session", "configuration": config, **record})
                validate_native_measurements(record)
                validate_scalar_stream(record)
                signature = check_session(record["metrics"], config, recipe, binding)
                proof.update(status="checking", work_signature=signature)
                save()
                stdout_artifacts = []
                invocation = 0

                def invoke(command, phase, logical_id=None, dump=False, round_index=None):
                    nonlocal invocation
                    invocation += 1
                    checked = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                    retained = dict(checked)
                    if dump:
                        dump_path = Path(f"{prefix}.oracle-{invocation:03d}-{phase}.stdout.txt")
                        try:
                            with dump_path.open("x") as target:
                                target.write(checked["stdout"])
                        except OSError as failure:
                            retain({"phase": "prevalidation_" + phase, "configuration": config,
                                "logical_id": logical_id, "round_index": round_index, **checked, "stdout_retention_error": str(failure)})
                            raise
                        artifact = identity(dump_path)
                        stdout_artifacts.append(artifact)
                        retained.pop("stdout")
                        retained["stdout_artifact"] = artifact
                    retain({"phase": "prevalidation_" + phase, "configuration": config,
                        "logical_id": logical_id, "round_index": round_index, **retained})
                    validate_native_measurements(checked)
                    return checked

                proof.update(prove_session_exports(native, prefix, record["metrics"], paths, invoke, recipe))
                proof["independent_stdout_artifacts"] = stdout_artifacts
                policy = config["storage"], config["genomes"]
                if policy in canonical:
                    one = canonical[policy]
                    if (one["work_signature"] != signature or len(one["artifacts"]) != len(proof["artifacts"])
                            or any(not files_equal(Path(a["path"]), Path(b["path"])) for a, b in zip(one["artifacts"], proof["artifacts"]))):
                        raise ValueError("P1/P4 differ in actual session native/map/journal bytes or deterministic work")
                    proof["byte_identical_first_worker_configuration"] = True
                else:
                    canonical[policy] = proof
                proof["status"] = "exact"
                save()
                print(f"prevalidated {name}: all search rounds and actual accumulated merge", file=sys.stderr, flush=True)
            recheck()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(), raw_records=raw_sequence,
                proof_pairs=sum(1 + sum(len(r["independent_fitch"]) for r in p["rounds"]) for p in manifest["prevalidation"]),
                spr_replays=sum(sum(len(r["independent_replay"]) for r in p["rounds"]) for p in manifest["prevalidation"]),
                merged_comparisons=len(configurations))
            save()
            return 0

        def measured(config, phase, **sequence):
            record = run_command(cli(config), runner, args.proof_timeout, args.address_space_bytes)
            retain({"phase": phase, "configuration": config, **sequence, **record})
            validate_native_measurements(record)
            validate_scalar_stream(record)
            proof = next(p for p in manifest["prevalidation"] if p["configuration"] == config)
            if check_session(record["metrics"], config, recipe, binding) != proof["work_signature"]:
                raise ValueError("complete timed session work differs from independently proved outputs")
            return {**record["metrics"], **record["native_measurements"], "driver_wall_seconds": f"{record['driver_seconds']:.9f}"}

        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat())
        save()
        for config in configurations:
            for warmup in range(1, args.warmups + 1):
                measured(config, "warmup", warmup=warmup)
        rows = []
        for repetition in range(1, args.rounds + 1):
            ordered = [{"storage": pool, "genomes": genome, "scored_spr_workers": count}
                for pool in storages for genome in genomes for count in (workers if repetition % 2 else reversed(workers))]
            for order, config in enumerate(ordered, 1):
                values = measured(config, "measured", round=repetition, order=order)
                rows.append({"round": repetition, "order": order, **config, "count": 4, "search_rounds": args.search_rounds,
                    "input_sha256": binding["input_identity"]["sha256"], "input_proof_sha256": binding["proof_manifest"]["sha256"],
                    "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"repetition {repetition}: {config}: whole {values['total_seconds']}s", file=sys.stderr, flush=True)
        recheck()
        leading = ["round", "order", "operation", "storage", "genomes", "scored_spr_workers", "count", "search_rounds",
            "input_sha256", "input_proof_sha256", "executable_sha256", "process_wall_seconds", "total_seconds", "peak_rss_kib"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as target:
            writer = csv.DictWriter(target, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(),
            measured_rows=len(rows), warmup_rows=len(configurations) * args.warmups, raw_records=raw_sequence)
        save()
        return 0
    except Exception as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                traceback=traceback.format_exc(), failed_utc=datetime.now(timezone.utc).isoformat(),
                raw_records=raw_sequence)
            save()
            with failure_path.open("x") as target:
                target.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"session benchmark failed: {failure}", file=sys.stderr)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
