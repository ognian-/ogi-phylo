#!/usr/bin/env python3
"""Compare a frozen ogi-phylo baseline with the current frontier implementation.

Baseline/current commands differ only in executable paths. Exact graph equality
is checked before timing, optionally against the actual larch2 oracle as well.
Omitting --larch2 explicitly means frozen-baseline equivalence, not an independent
scientific oracle. All new/old metric keys survive in the union TSV columns.
"""

import argparse
import csv
import gc
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
from datetime import datetime, timezone

from benchmark_loaders import build_identity, file_sha256, measure, source_identity
from benchmark_merge import load_dump
from compare_loaders import ComparisonError, Graph, compare


def graph_dump(command):
    process = subprocess.run([*command, "--dump"], capture_output=True, check=False)
    if process.returncode:
        raise RuntimeError(f"validation failed ({process.returncode}): {' '.join(command)}\n"
                           f"{process.stderr.decode(errors='replace')}")
    return Graph(process.stdout.decode("ascii")), process.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", required=True, type=Path)
    parser.add_argument("--current", required=True, type=Path)
    parser.add_argument("--baseline-source", type=Path,
                        default=Path("/home/ogi-agent/github/ogi-phylo-baseline-campaign3"))
    parser.add_argument("--current-source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--larch2", type=Path, help="also validate against actual independent larch2 merge")
    parser.add_argument("--measure-reference", action="store_true", help="retain timed larch2 runs too")
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--operation", choices=("load", "merge"), default="merge")
    parser.add_argument("--format", required=True, choices=("native", "usher"))
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="shared")
    parser.add_argument("--workers", default="1")
    parser.add_argument("--snapshot-each", action="store_true")
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--warmups", type=int, default=1)
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("inputs", nargs="+", type=Path)
    args = parser.parse_args()
    failure_context = None
    failure_path = None
    try:
        workers = [int(value) for value in args.workers.split(",")]
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        if args.rounds < 1 or args.warmups < 0 or not workers or any(value < 1 or value > 64 for value in workers):
            raise ValueError("invalid rounds/warmups/workers")
        if not storages or any(value not in ("chain", "cdra") for value in storages):
            raise ValueError("invalid storage policies")
        if not genomes or any(value not in ("copied", "shared") for value in genomes):
            raise ValueError("invalid genome policies")
        if args.measure_reference and not args.larch2:
            raise ValueError("--measure-reference requires --larch2")
        if args.operation == "load" and (len(args.inputs) != 1 or args.snapshot_each):
            raise ValueError("load needs exactly one input and no intermediate snapshots")
        baseline, current = args.baseline.resolve(), args.current.resolve()
        larch2 = args.larch2.resolve() if args.larch2 else None
        runner = args.runner.resolve() if args.runner else current.parent / "ogi_phylo_measure"
        reference = args.reference.resolve() if args.reference else None
        inputs = [path.resolve() for path in args.inputs]
        output = args.output.resolve()
        manifest_path, raw_path = Path(str(output) + ".manifest.json"), Path(str(output) + ".runs.jsonl")
        failure_path = Path(str(output) + ".failure.json")
        if any(path.exists() for path in (output, manifest_path, raw_path, failure_path)):
            raise ValueError("measurement output, manifest or raw runs already exists")
        if not output.parent.is_dir() or not runner.is_file():
            raise ValueError("output directory or native measurement helper is missing")

        def command_for(executable, extra=()):
            command = [str(executable), "--format", args.format, *extra]
            if args.operation == "merge":
                command.append("--merge")
            if args.snapshot_each:
                command.append("--snapshot-each")
            if reference:
                command.extend(("--reference", str(reference)))
            return command + list(map(str, inputs))

        configurations = []
        if args.measure_reference:
            configurations.append({"implementation": "larch2", "storage": "reference", "genomes": "copied",
                                   "workers": "default", "executable": larch2, "options": []})
        for storage in storages:
            for genome in genomes:
                for count in workers:
                    extra = ["--storage", storage, "--genomes", genome, "--workers", str(count)]
                    for implementation, executable in (("baseline", baseline), ("current", current)):
                        configurations.append({"implementation": implementation, "storage": storage,
                            "genomes": genome, "workers": str(count), "executable": executable, "options": extra})
        executables = {baseline, current, runner} | ({larch2} if larch2 else set())
        hashes = {path: file_sha256(path) for path in executables}
        identities = [{"path": str(path), "bytes": path.stat().st_size, "sha256": file_sha256(path)} for path in inputs]
        reference_identity = {"path": str(reference), "sha256": file_sha256(reference)} if reference else None
        sources = {"baseline": source_identity(args.baseline_source), "current": source_identity(args.current_source),
                   "libogi": source_identity(args.libogi_source)}
        if larch2:
            sources["larch2"] = source_identity(args.larch2_source)
        failure_context = {"schema": "ogi-phylo-frozen-frontier-failure-v1",
            "started_utc": datetime.now(timezone.utc).isoformat(), "sources": sources,
            "input_identities": identities, "reference": reference_identity,
            "executables": {str(path): {"sha256": value, "build": build_identity(path)}
                for path, value in hashes.items()},
            "configurations": [{key: value for key, value in config.items() if key != "executable"}
                | {"executable": str(config["executable"]), "command": command_for(config["executable"], config["options"])}
                for config in configurations]}
        # Use the first baseline configuration for the frozen-equivalence oracle.
        primary = next(config for config in configurations if config["implementation"] == "baseline")
        oracle, oracle_dump = graph_dump(command_for(primary["executable"], primary["options"]))
        oracle_dump_hash = hashlib.sha256(oracle_dump).hexdigest()
        independent = None
        if larch2:
            independent = compare(oracle, load_dump(command_for(larch2)))
        validations = []
        for config in configurations:
            candidate, candidate_dump = graph_dump(command_for(config["executable"], config["options"]))
            checked = compare(candidate, oracle)
            if config["implementation"] != "larch2":
                if candidate_dump != oracle_dump:
                    raise ComparisonError("canonical frozen/current dumps differ byte-for-byte despite semantic equality")
                checked["byte_identical_baseline_dump"] = True
            del candidate, candidate_dump
            validations.append({key: config[key] for key in ("implementation", "storage", "genomes", "workers")} | checked)
            print(f"validated {config['implementation']}/{config['storage']}/{config['genomes']}/{config['workers']}: "
                  f"{checked}", file=sys.stderr)
        del oracle, oracle_dump
        gc.collect()
        manifest = {"schema": "ogi-phylo-frozen-frontier-measurement-v1",
            "started_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(),
            "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
            "operation": args.operation, "format": args.format, "snapshot_each": args.snapshot_each,
            "rounds": args.rounds, "warmups_per_configuration": args.warmups,
            "order": "listed on odd rounds, reversed on even rounds; baseline/current interleaved per policy",
            "cache_policy": "warm process-independent file cache; no cache flushing",
            "rss_policy": "native helper fork/exec wait4, excluding Python driver RSS history",
            "validation_policy": "exact larch2 oracle and frozen-baseline equivalence" if larch2 else
                                 "exact frozen-baseline equivalence; no independent larch2 run in this matrix",
            "independent_larch2_validation": independent,
            "baseline_dump_sha256": oracle_dump_hash,
            "input_identities": identities,
            "reference": reference_identity,
            "sources": sources, "validation": validations,
            "executables": {str(path): {"sha256": value, "build": build_identity(path)} for path, value in hashes.items()},
            "configurations": [{key: value for key, value in config.items() if key != "executable"}
                | {"executable": str(config["executable"]),
                   "command": command_for(config["executable"], config["options"])} for config in configurations]}
        with manifest_path.open("x") as destination:
            json.dump(manifest, destination, indent=2, sort_keys=True)
            destination.write("\n")
        rows = []
        with raw_path.open("x") as raw:
            for config in configurations:
                command = command_for(config["executable"], config["options"])
                for warmup in range(args.warmups):
                    wall, usage, metrics = measure(command, runner)
                    raw.write(json.dumps({"phase": "warmup", "number": warmup + 1, "command": command,
                        "process_wall_seconds": wall, "peak_rss_kib": usage.ru_maxrss, "metrics": metrics}, sort_keys=True) + "\n")
                    raw.flush()
            for number in range(1, args.rounds + 1):
                ordered = configurations if number % 2 else list(reversed(configurations))
                for order, config in enumerate(ordered, 1):
                    command = command_for(config["executable"], config["options"])
                    wall, usage, metrics = measure(command, runner)
                    row = {"round": number, "order": order, "operation": args.operation,
                        **{key: config[key] for key in ("implementation", "storage", "genomes", "workers")},
                        "format": args.format, "input_count": len(inputs),
                        "input_identities_json": json.dumps(identities, sort_keys=True, separators=(",", ":")),
                        "executable_sha256": hashes[config["executable"]], "process_wall_seconds": f"{wall:.9f}",
                        "peak_rss_kib": usage.ru_maxrss, "user_seconds": f"{usage.ru_utime:.9f}",
                        "system_seconds": f"{usage.ru_stime:.9f}"}
                    for key, value in metrics.items():
                        if key not in row:
                            row[key] = value
                    rows.append(row)
                    raw.write(json.dumps({"phase": "measured", "command": command, "row": row}, sort_keys=True) + "\n")
                    raw.flush()
                    print(f"round {number}: {config['implementation']}/{config['storage']}/{config['genomes']}/{config['workers']}: "
                          f"{wall:.6f}s {usage.ru_maxrss} KiB", file=sys.stderr)
        for path, expected in hashes.items():
            if file_sha256(path) != expected:
                raise RuntimeError(f"an executable changed during acquisition: {path}")
        for identity in identities + ([reference_identity] if reference_identity else []):
            if file_sha256(Path(identity["path"])) != identity["sha256"]:
                raise RuntimeError(f"an input changed during acquisition: {identity['path']}")
        leading = ["round", "order", "operation", "implementation", "storage", "genomes", "workers", "format",
                   "input_count", "input_identities_json", "executable_sha256", "process_wall_seconds", "load_seconds",
                   "merge_seconds", "snapshot_seconds", "total_seconds", "peak_rss_kib", "user_seconds", "system_seconds", "nodes", "edges"]
        fields = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, fields, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        return 0
    except (ComparisonError, MemoryError, OSError, RuntimeError, ValueError) as failure:
        if failure_context is not None and failure_path is not None:
            try:
                with failure_path.open("x") as destination:
                    json.dump(failure_context | {"error": str(failure), "error_type": type(failure).__name__,
                        "failed_utc": datetime.now(timezone.utc).isoformat()}, destination, indent=2, sort_keys=True)
                    destination.write("\n")
            except OSError as retention_failure:
                print(f"could not retain failure identity: {retention_failure}", file=sys.stderr)
        print(f"frontier benchmark failed: {failure}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
