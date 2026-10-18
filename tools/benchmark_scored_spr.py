#!/usr/bin/env python3
"""Frozen Campaign15 one-round scored-SPR proofs and matched observations.

Prepare BOTH retained datasets before measuring either. Measurement requires
the peer's completed preparation, frozen sources/binaries/builds and all actual
proof bytes. Native exports and independent proofs are never timed; every
timed process still performs the complete in-memory scientific checks.
"""
import argparse
import csv
from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import platform
import struct
import sys

from benchmark_fitch import input_binding as sampling_input_binding
from benchmark_loaders import build_identity, source_identity
from benchmark_spr import files_equal, identity, run_command
from compare_loaders import ComparisonError
from scored_spr_evidence import check_scored_spr, prove_exports, tree_topology


SCHEMA = "ogi-phylo-scored-spr-measurement-v1"
FROZEN = {
    256: {"label": "tied-256", "sha256": "e40ed61da04eb84077a2c822fa53b2ac0aeddd192facc5f5deaea7b110a4288e",
          "nodes": 512, "edges": 511, "score": 0, "ua_score": 0,
          "pairs": [[277, 263], [160, 40], [27, 291], [71, 56]], "attempts": [1, 1, 1, 2]},
    9984: {"label": "10k", "sha256": "4638ee43db342523fc55d98cd2ab720cb59e449c78457331cd9ccda5f9a65c74",
           "nodes": 13311, "edges": 13310, "score": 17211, "ua_score": 32,
           "pairs": [[6198, 7444], [7905, 6304], [11514, 6516], [3266, 1689]], "attempts": [1, 1, 1, 1]},
}


def input_binding(native, proof_path):
    """Bind complete C14 actual outputs and recursively retained C13/DAG science."""
    native, proof_path = Path(native), Path(proof_path)
    proof = json.loads(proof_path.read_text())
    if proof.get("schema") != "ogi-phylo-fitch-measurement-v1" or proof.get("status") != "complete":
        raise ValueError("source Fitch manifest is not a complete Campaign14 proof")
    upstream = proof["input_binding"]
    upstream_paths = [Path(item["identity"]["path"]) for item in upstream["inputs"]]
    upstream_proof = Path(upstream["proof_manifest"]["path"])
    if sampling_input_binding(upstream_paths, upstream_proof) != upstream:
        raise ValueError("complete C14-to-C13/DAG scientific lineage differs")
    if proof["recipe"]["count"] != 4 or len(proof["prevalidation"]) != 8:
        raise ValueError("retained C14 matrix is incomplete")
    artifacts = []
    canonical = []
    for row in proof["prevalidation"]:
        if row["status"] != "exact" or len(row["artifacts"]) != 8 or len(row["independent_verification"]) != 4:
            raise ValueError("retained C14 actual-byte proofs are incomplete")
        for artifact in row["artifacts"]:
            if identity(Path(artifact["path"])) != artifact:
                raise ValueError("an actual retained C14 native/map artifact changed")
            artifacts.append(artifact)
        for logical_id, checked in enumerate(row["independent_verification"]):
            if (checked["returncode"] or checked["timed_out"]
                    or checked["metrics"].get("verified") != "exact_fitch_sankoff"):
                raise ValueError("retained C14 independent Sankoff proof failed")
            for field in ("nodes", "edges", "leaves", "score", "ua_score", "active_sites", "source_score", "source_ua_score"):
                if int(checked["metrics"][field]) != int(row["work_signature"][f"fitch_{logical_id}_{field}"]):
                    raise ValueError("retained C14 independent science and complete work signature differ")
        if row["configuration"] == {"storage": "chain", "genomes": "shared", "fitch_workers": 1}:
            canonical.append(row)
    if len(canonical) != 1:
        raise ValueError("retained C14 canonical chain/shared/P1 proof is missing or duplicated")
    canonical = canonical[0]
    original, provenance = canonical["artifacts"][:2]
    if original["path"] != str(native) or identity(native) != original:
        raise ValueError("requested input is not the actual retained canonical C14 Fitch logical ID0")
    mapping = Path(provenance["path"]).read_bytes()
    if len(mapping) < 48 or mapping[:8] != b"OGIFMAP1":
        raise ValueError("retained C14 Fitch map header is invalid")
    logical_id, source_nodes, source_edges, nodes, edges = struct.unpack_from("<QQQQQ", mapping, 8)
    if (logical_id or nodes != source_nodes or edges != source_edges or nodes != edges + 1
            or len(mapping) != 48 + 8 * (nodes + edges)):
        raise ValueError("retained C14 map identity, dimensions or span differ")
    for i, (value,) in enumerate(struct.iter_unpack("<Q", mapping[48:])):
        if value != (i if i < nodes else i - nodes):
            raise ValueError("retained C14 Fitch map is not the required runtime identity map")
    checked = canonical["independent_verification"][0]
    topology = tree_topology(native)
    science = {field: int(checked["metrics"][field]) for field in ("nodes", "edges", "leaves", "score", "ua_score")}
    if any(topology[field] != science[field] for field in ("nodes", "edges", "leaves")):
        raise ValueError("actual retained source topology differs from complete C14 science")
    return {"proof_manifest": identity(proof_path), "input_identity": original, "provenance": provenance,
            "canonical_configuration": canonical["configuration"], "retained_c14_artifacts": artifacts,
            "retained_independent_verification": checked, "sampling_binding": upstream,
            "topology": topology, **science}


def same_sources(left, right):
    return left.keys() == right.keys() and all(
        all(left[name][field] == right[name][field] for field in ("commit", "source_sha256")) for name in left)


def validate_native_measurements(record):
    if record["returncode"] or record["timed_out"]:
        raise RuntimeError(f"child failed ({record['returncode']}): {record['command']}: {record['stderr']}")
    values = record["native_measurements"]
    for field in ("process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds"):
        if field not in values or not math.isfinite(float(values[field])) or float(values[field]) < 0:
            raise ValueError(f"missing or invalid native wait4 observation: {field}")


def check_frozen_proposals(proof, expected_leaves):
    outcomes = proof["proposal_selection"]["outcomes"]
    frozen = FROZEN[expected_leaves]
    if (len(outcomes) != 4 or any(row["status"] != "scored" for row in outcomes)
            or [[row["src"], row["dst"]] for row in outcomes] != frozen["pairs"]
            or [row["attempted"] for row in outcomes] != frozen["attempts"]):
        raise ValueError("prescribed frozen proposal pairs/attempts changed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--fitch-verifier", required=True, type=Path)
    parser.add_argument("--spr-verifier", required=True, type=Path)
    parser.add_argument("--sampling-verifier", required=True, type=Path)
    parser.add_argument("--larch2", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--input-proof-manifest", required=True, type=Path)
    parser.add_argument("--peer-prepared-manifest", type=Path,
                        help="required in measure phase: the OTHER dataset's prepared/complete C15 manifest")
    parser.add_argument("--expected-leaves", required=True, type=int, choices=(256, 9984))
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="copied,shared")
    parser.add_argument("--scored-spr-workers", default="1,4")
    parser.add_argument("--seed", type=int, default=1979)
    parser.add_argument("--max-attempts", type=int, default=64)
    parser.add_argument("--tile-sites", type=int, default=16)
    parser.add_argument("--max-active-sites", type=int, default=1000000)
    parser.add_argument("--max-node-site-work", type=int, default=1000000000)
    parser.add_argument("--memory-bytes", type=int, default=8 << 30)
    parser.add_argument("--job-bytes", type=int, default=512 << 20)
    parser.add_argument("--address-space-bytes", type=int, default=96 << 30)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--proof-timeout", type=int, default=21600)
    parser.add_argument("--phase", choices=("prepare", "measure"), required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--evidence-directory", required=True, type=Path)
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    manifest = raw = None
    owned = False
    output = args.output.resolve()
    manifest_path = Path(str(output) + ".manifest.json")
    raw_path = Path(str(output) + ".runs.jsonl")
    failure_path = Path(str(output) + ".failure.json")
    try:
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        workers = [int(value) for value in args.scored_spr_workers.split(",")]
        if (storages != ["chain", "cdra"] or genomes != ["copied", "shared"] or workers != [1, 4]
                or (args.seed, args.max_attempts, args.tile_sites, args.max_active_sites, args.max_node_site_work,
                    args.memory_bytes, args.job_bytes, args.address_space_bytes, args.rounds, args.warmups)
                != (1979, 64, 16, 1000000, 1000000000, 8 << 30, 512 << 20, 96 << 30, 3, 1)
                or args.proof_timeout < 1):
            raise ValueError("this Campaign15 harness requires the exact frozen matrix and checked resource recipe")
        source_directory = args.source.resolve()
        frozen = FROZEN[args.expected_leaves]
        native = args.input.resolve()
        expected_native = source_directory / f"build/workloads/campaign14/proof-{frozen['label']}/chain-shared-workers-1.fitch-0.pb"
        if native != expected_native or identity(native)["sha256"] != frozen["sha256"]:
            raise ValueError("input path/bytes differ from the frozen retained Campaign14 dataset")
        executable = args.ogi.resolve()
        runner = args.runner.resolve() if args.runner else executable.parent / "ogi_phylo_measure"
        executables = {"ogi": executable, "fitch_verifier": args.fitch_verifier.resolve(),
                       "spr_verifier": args.spr_verifier.resolve(), "sampling_verifier": args.sampling_verifier.resolve(),
                       "larch2": args.larch2.resolve(), "runner": runner}
        programs = {name: identity(path) | {"build": build_identity(path)} for name, path in executables.items()}
        source_directories = {"ogi_phylo": source_directory, "libogi": args.libogi_source.resolve(),
                              "larch2": args.larch2_source.resolve()}
        sources = {name: source_identity(directory) for name, directory in source_directories.items()}
        binding = input_binding(native, args.input_proof_manifest.resolve())
        if any(binding[field] != frozen[field] for field in ("nodes", "edges", "score", "ua_score")) or binding["leaves"] != args.expected_leaves:
            raise ValueError("retained actual source science differs from the frozen bounded dataset")
        evidence = args.evidence_directory.resolve()
        configurations = [{"storage": storage, "genomes": genome, "scored_spr_workers": count}
                          for storage in storages for genome in genomes for count in workers]
        recipe = {"count": 4, "decoder_workers": 1, "seed": args.seed, "max_attempts": args.max_attempts,
                  "tile_sites": args.tile_sites, "max_active_sites": args.max_active_sites,
                  "max_node_site_work": args.max_node_site_work, "normalization_bytes": args.job_bytes,
                  "job_bytes": args.job_bytes, "aggregate_bytes": args.memory_bytes,
                  "address_space_bytes": args.address_space_bytes, "expected_leaves": args.expected_leaves,
                  "rounds": args.rounds, "warmups": args.warmups}

        def command_for(config, prefix=None):
            command = [str(executable), "--format", "native", "--storage", config["storage"], "--genomes", config["genomes"],
                       "--workers", "1", "--memory-bytes", str(args.memory_bytes), "--scored-spr",
                       "--scored-spr-workers", str(config["scored_spr_workers"]), "--scored-spr-candidates", "4",
                       "--scored-spr-job-bytes", str(args.job_bytes), "--scored-spr-seed", str(args.seed),
                       "--scored-spr-max-attempts", str(args.max_attempts), "--scored-spr-tile-sites", str(args.tile_sites),
                       "--scored-spr-max-active-sites", str(args.max_active_sites),
                       "--scored-spr-max-node-site-work", str(args.max_node_site_work)]
            if prefix is not None:
                command += ["--scored-spr-save-prefix", str(prefix)]
            return command + [str(native)]

        def save_manifest():
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")

        raw_sequence = 0

        def retain(record):
            nonlocal raw_sequence
            raw_sequence += 1
            raw.write(json.dumps({"raw_sequence": raw_sequence, **record}, sort_keys=True) + "\n")
            raw.flush()
            return raw_sequence

        def recheck_frozen():
            if {name: identity(path) | {"build": build_identity(path)} for name, path in executables.items()} != programs:
                raise ValueError("frozen program/compiler/build identity changed during acquisition")
            if not same_sources(sources, {name: source_identity(directory) for name, directory in source_directories.items()}):
                raise ValueError("source changed during acquisition")
            if input_binding(native, args.input_proof_manifest.resolve()) != binding:
                raise ValueError("actual input/map or complete retained scientific lineage changed during acquisition")
            for proof in manifest["prevalidation"]:
                for artifact in proof.get("artifacts", []) + proof.get("independent_stdout_artifacts", []):
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("actual prepared proof artifact bytes changed")

        if args.phase == "measure":
            if output.exists() or failure_path.exists():
                raise ValueError("measurement or retained failure output already exists")
            manifest = json.loads(manifest_path.read_text())
            if (manifest.get("schema") != SCHEMA or manifest["status"] != "prepared" or manifest["recipe"] != recipe
                    or manifest["configurations"] != configurations or manifest["input_binding"] != binding
                    or manifest["executables"] != programs or not same_sources(manifest["sources"], sources)
                    or len(manifest["prevalidation"]) != len(configurations)
                    or any(row["status"] != "exact" for row in manifest["prevalidation"])
                    or (manifest["proof_pairs"], manifest["spr_replays"], manifest["merged_comparisons"]) != (40, 32, 8)):
                raise ValueError("measurement does not match a fresh complete frozen preparation")
            if not args.peer_prepared_manifest:
                raise ValueError("BOTH datasets must be prepared: --peer-prepared-manifest is required before any timing")
            peer_path = args.peer_prepared_manifest.resolve()
            if peer_path == manifest_path:
                raise ValueError("peer preparation must be the OTHER dataset")
            peer = json.loads(peer_path.read_text())
            peer_recipe = dict(peer.get("recipe", {}))
            own_recipe = dict(recipe)
            peer_leaves, own_leaves = peer_recipe.pop("expected_leaves", None), own_recipe.pop("expected_leaves")
            if (peer.get("schema") != SCHEMA or peer.get("status") not in ("prepared", "complete")
                    or {peer_leaves, own_leaves} != {256, 9984} or peer_recipe != own_recipe
                    or peer.get("configurations") != configurations or peer.get("executables") != programs
                    or not same_sources(peer["sources"], sources)
                    or len(peer.get("prevalidation", [])) != len(configurations)
                    or any(row["status"] != "exact" for row in peer["prevalidation"])):
                raise ValueError("OTHER dataset lacks complete matching frozen preparation before timing")
            if (peer["proof_pairs"], peer["spr_replays"], peer["merged_comparisons"]) != (40, 32, 8):
                raise ValueError("OTHER dataset's preparation omits prescribed actual proofs")
            if peer["status"] == "complete" and peer["measuring_utc"] < manifest["prepared_utc"]:
                raise ValueError("OTHER dataset was measured before this dataset finished preparation")
            peer_binding = peer["input_binding"]
            if input_binding(Path(peer_binding["input_identity"]["path"]), Path(peer_binding["proof_manifest"]["path"])) != peer_binding:
                raise ValueError("OTHER dataset's actual input/map/retained lineage changed")
            for proof in peer["prevalidation"]:
                for artifact in proof["artifacts"] + proof.get("independent_stdout_artifacts", []):
                    if identity(Path(artifact["path"])) != artifact:
                        raise ValueError("OTHER dataset's prepared actual proof bytes changed")
            # Keep immutable preparation facts, not a hash of a peer manifest
            # that legitimately advances from prepared to measuring/complete.
            manifest["peer_preparation"] = {"path": str(peer_path), "prepared_utc": peer["prepared_utc"],
                "expected_leaves": peer_leaves, "input_identity": peer["input_binding"]["input_identity"],
                "proof_pairs": peer["proof_pairs"], "status_when_checked": peer["status"]}
            recheck_frozen()
            previous_records = [json.loads(line) for line in raw_path.read_text().splitlines() if line]
            if any(row["phase"] in ("warmup", "measured") for row in previous_records):
                raise ValueError("prepared raw epoch already contains timing; do not restart an acquisition")
            raw_sequence = len(previous_records)
            owned = True
            raw = raw_path.open("a")
        else:
            if any(path.exists() for path in (manifest_path, raw_path, output, failure_path, evidence)):
                raise ValueError("measurement/proof destination already exists; retain old attempts and choose a new epoch")
            evidence.mkdir(parents=True)
            manifest = {"schema": SCHEMA, "status": "prevalidating", "started_utc": datetime.now(timezone.utc).isoformat(),
                        "platform": platform.platform(), "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
                        "sources": sources, "executables": programs, "input_binding": binding,
                        "recipe": recipe, "configurations": configurations, "commands": [command_for(c) for c in configurations],
                        "source_prevalidation": [], "prevalidation": [],
                        "order": "policy pairs adjacent; listed worker order in odd rounds, reversed worker order in even rounds",
                        "baseline_policy": "same complete four-candidate round at P1/P4; no old scored-search timing baseline",
                        "validation_policy": "fresh actual C13 source embedding and C14 Sankoff source proof; all normalization/candidate "
                            "actual-native/maps, every RNG attempt/rejection, complete SPR replay, Sankoff states/leaves/canonical mutations, "
                            "strict selection and actual independent larch2 final merge proofs precede ALL timing",
                        "lifetime_policy": "one frozen normalized incumbent, four independent one-move jobs; all snapshots and outputs retained "
                            "at P1/P4; each working owner dies before its Fitch pass; selected-only serial merge adds incumbent once",
                        "peak_policy": "actual retained live is a budget-current sum; summed independent peaks are a conservative envelope, "
                            "not observed simultaneous high-water; private caps/admission are not allocations",
                        "virtual_bytes_policy": "acquired history includes released working-owner and runtime arena spans; checked live-stage "
                            "envelope distinguishes those from retained source/normalization/snapshot/output/merge-owner/final arenas",
                        "copy_policy": "actual budget tracked-copy sums counted once; descriptive logical payload-copy fields are not added again",
                        "work_policy": "one-pass N*active-sites admission, two reassignment DP passes and one verification pass per scored tree; "
                            "per-job durations sum work, not disjoint batch wall-time components",
                        "rss_policy": "native fork/exec wait4 measurements exclude Python driver RSS history",
                        "address_cap_policy": "each child/helper inherits explicit hard/soft 96 GiB RLIMIT_AS; driver is outside child accounting",
                        "cache_policy": "warm process-independent file cache; no cache flushing",
                        "timed_io_policy": "proof/native/map/ledger exports and independent oracle I/O only before timing",
                        "failure_policy": "retain every child attempt/raw failure and partial proof files; never redraw errors or restart a running epoch"}
            with manifest_path.open("x") as destination:
                destination.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            owned = True
            raw = raw_path.open("x")
            upstream = binding["sampling_binding"]
            sample = upstream["inputs"][0]
            source_commands = [
                ("source_embedding", [str(executables["sampling_verifier"]), "--source", upstream["upstream_binding"]["identity"]["path"],
                    "--candidate", sample["identity"]["path"], "--map", sample["provenance"]["path"],
                    "--seed", str(upstream["sampling_seed"]), "--id", "0", "--memory-bytes", str(args.memory_bytes)]),
                ("source_fitch", [str(executables["fitch_verifier"]), "--source", sample["identity"]["path"], "--candidate", str(native),
                    "--map", binding["provenance"]["path"], "--id", "0", "--memory-bytes", str(args.memory_bytes)])]
            for phase, command in source_commands:
                record = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                retain({"phase": "prevalidation_" + phase, **record})
                manifest["source_prevalidation"].append({"phase": phase, **record})
                save_manifest()
                validate_native_measurements(record)
                expected = "exact" if phase == "source_embedding" else "exact_fitch_sankoff"
                if record["metrics"].get("verified") != expected:
                    raise ValueError("fresh source proof did not establish exact actual-byte science")
                if any(int(record["metrics"][field]) != binding[field] for field in ("nodes", "edges")):
                    raise ValueError("fresh source proof topology differs from retained source binding")
                if phase == "source_fitch" and any(int(record["metrics"][field]) != binding[field] for field in ("leaves", "score", "ua_score")):
                    raise ValueError("fresh source Sankoff optimum/leaf inventory differs")
            canonical = {}
            for config in configurations:
                name = f"{config['storage']}-{config['genomes']}-workers-{config['scored_spr_workers']}"
                prefix = evidence / name
                proof = {"configuration": config, "prefix": str(prefix), "status": "running"}
                manifest["prevalidation"].append(proof)
                save_manifest()
                record = run_command(command_for(config, prefix), runner, args.proof_timeout, args.address_space_bytes)
                proof["raw_sequence"] = retain({"phase": "prevalidation_scored_spr", "configuration": config, **record})
                validate_native_measurements(record)
                signature = check_scored_spr(record["metrics"], config, recipe, binding)
                proof.update(status="checking", work_signature=signature)
                save_manifest()
                stdout_artifacts = []
                invocation = 0

                def invoke(command, phase, logical_id=None, dump=False):
                    nonlocal invocation
                    invocation += 1
                    checked = run_command(command, runner, args.proof_timeout, args.address_space_bytes)
                    retained = dict(checked)
                    if dump:
                        dump_path = Path(f"{prefix}.oracle-{invocation:02d}-{phase}.stdout.txt")
                        try:
                            with dump_path.open("x") as destination:
                                destination.write(checked["stdout"])
                        except OSError as failure:
                            retain({"phase": "prevalidation_" + phase, "configuration": config, "logical_id": logical_id,
                                    **checked, "stdout_retention_error": str(failure)})
                            raise
                        artifact = identity(dump_path)
                        stdout_artifacts.append(artifact)
                        retained.pop("stdout")
                        retained["stdout_artifact"] = artifact
                    retain({"phase": "prevalidation_" + phase, "configuration": config, "logical_id": logical_id, **retained})
                    return checked

                independent = prove_exports(native, prefix, record["metrics"], executables, invoke, recipe)
                check_frozen_proposals(independent, args.expected_leaves)
                proof.update(independent)
                proof["independent_stdout_artifacts"] = stdout_artifacts
                policy = config["storage"], config["genomes"]
                if policy in canonical:
                    previous = canonical[policy]
                    if (previous["work_signature"] != signature or len(previous["artifacts"]) != len(proof["artifacts"])
                            or any(not files_equal(Path(a["path"]), Path(b["path"]))
                                   for a, b in zip(previous["artifacts"], proof["artifacts"]))):
                        raise ValueError("P1/P4 changed actual scientific native/map/ledger bytes or complete deterministic work")
                    proof["byte_identical_first_worker_configuration"] = True
                else:
                    canonical[policy] = proof
                proof["status"] = "exact"
                save_manifest()
                print(f"prevalidated {name}: normalization + four complete SPR/Sankoff + strict selection + actual larch2 merge", file=sys.stderr)
            recheck_frozen()
            manifest.update(status="prepared", prepared_utc=datetime.now(timezone.utc).isoformat(),
                            proof_pairs=5 * len(configurations), spr_replays=4 * len(configurations),
                            merged_comparisons=len(configurations), raw_records=raw_sequence)
            save_manifest()
            return 0

        def measured(config, phase, **sequence):
            record = run_command(command_for(config), runner, args.proof_timeout, args.address_space_bytes)
            retain({"phase": phase, "configuration": config, **sequence, **record})
            validate_native_measurements(record)
            signature = check_scored_spr(record["metrics"], config, recipe, binding)
            proof = next(row for row in manifest["prevalidation"] if row["configuration"] == config)
            if signature != proof["work_signature"]:
                raise ValueError("complete timed science/proposals/work differ from independently verified actual outputs")
            return {**record["metrics"], **record["native_measurements"], "driver_wall_seconds": f"{record['driver_seconds']:.9f}"}

        manifest.update(status="measuring", measuring_utc=datetime.now(timezone.utc).isoformat())
        save_manifest()
        for config in configurations:
            for warmup in range(1, args.warmups + 1):
                measured(config, "warmup", warmup=warmup)
        rows = []
        for round_number in range(1, args.rounds + 1):
            ordered = [{"storage": storage, "genomes": genome, "scored_spr_workers": count}
                       for storage in storages for genome in genomes
                       for count in (workers if round_number % 2 else reversed(workers))]
            for order, config in enumerate(ordered, 1):
                values = measured(config, "measured", round=round_number, order=order)
                rows.append({"round": round_number, "order": order, **config, "count": recipe["count"],
                             "input_sha256": binding["input_identity"]["sha256"],
                             "input_proof_sha256": binding["proof_manifest"]["sha256"],
                             "executable_sha256": programs["ogi"]["sha256"], **values})
                print(f"round {round_number}: {config}: batch {values['scored_spr_batch_seconds']}s whole {values['total_seconds']}s", file=sys.stderr)
        recheck_frozen()
        leading = ["round", "order", "operation", "storage", "genomes", "scored_spr_workers", "count", "input_sha256",
                   "input_proof_sha256", "executable_sha256", "process_wall_seconds", "total_seconds", "load_seconds",
                   "source_stage_seconds", "scored_spr_dispatch_seconds", "scored_spr_batch_seconds",
                   "scored_spr_merge_seconds", "peak_rss_kib", "owned_live_bytes", "owned_peak_upper_bound_bytes"]
        columns = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, columns, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        manifest.update(status="complete", finished_utc=datetime.now(timezone.utc).isoformat(),
                        measured_rows=len(rows), warmup_rows=len(configurations) * args.warmups, raw_records=raw_sequence)
        save_manifest()
        return 0
    except (ComparisonError, OSError, RuntimeError, ValueError, KeyError, StopIteration, struct.error) as failure:
        if owned:
            manifest.update(status="failed", error=str(failure), error_type=type(failure).__name__,
                            failed_utc=datetime.now(timezone.utc).isoformat(), raw_records=raw_sequence)
            manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
            with failure_path.open("x") as destination:
                destination.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
        print(f"scored-SPR benchmark failed: {failure}", file=sys.stderr)
        return 1
    finally:
        if raw:
            raw.close()


if __name__ == "__main__":
    sys.exit(main())
