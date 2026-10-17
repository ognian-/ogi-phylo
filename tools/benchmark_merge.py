#!/usr/bin/env python3
"""Retain exact-validated copied/shared loads or incremental merge observations.

Every operation uses a fresh child process and identical ordered input paths.
The larch2 executable calls its actual merge code, with serial reconciliation.
Native loader threading remains its existing default. There are no host or
percentage-win gates. Exclusive TSV/JSONL/manifest creation preserves evidence.
"""

import argparse
import csv
import gc
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
from datetime import datetime, timezone

from benchmark_loaders import build_identity, file_sha256, measure, source_identity
from compare_loaders import ComparisonError, Graph, compare


def load_dump(command):
    process = subprocess.run([*command, "--dump"], capture_output=True, text=True, check=False)
    if process.returncode:
        raise RuntimeError(f"validation failed ({process.returncode}): {' '.join(command)}\n{process.stderr}")
    return Graph(process.stdout)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--larch2", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--operation", choices=("load", "merge"), default="merge")
    parser.add_argument("--format", required=True, choices=("native", "usher"))
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--workers", default="1", help="comma-separated importer worker counts")
    parser.add_argument("--storage", default="chain,cdra")
    parser.add_argument("--genomes", default="copied,shared")
    parser.add_argument("--snapshot-each", action="store_true")
    parser.add_argument("--rounds", default=3, type=int)
    parser.add_argument("--warmups", default=1, type=int)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("inputs", type=Path, nargs="+")
    args = parser.parse_args()
    try:
        workers = [int(value) for value in args.workers.split(",")]
        storages, genomes = args.storage.split(","), args.genomes.split(",")
        if args.rounds < 1 or args.warmups < 0 or not workers or any(value < 1 or value > 64 for value in workers):
            raise ValueError("invalid rounds/warmups/workers")
        if not storages or any(value not in ("chain", "cdra") for value in storages):
            raise ValueError("invalid storage policies")
        if not genomes or any(value not in ("copied", "shared") for value in genomes):
            raise ValueError("invalid genome policies")
        if args.operation == "load" and (len(args.inputs) != 1 or args.snapshot_each):
            raise ValueError("load measurements need exactly one input and no intermediate snapshots")
        ogi, larch2 = args.ogi.resolve(), args.larch2.resolve()
        runner = args.runner.resolve() if args.runner else ogi.parent / "ogi_phylo_measure"
        reference = args.reference.resolve() if args.reference else None
        inputs = [path.resolve() for path in args.inputs]
        output = args.output.resolve()
        manifest_path = Path(str(output) + ".manifest.json")
        raw_path = Path(str(output) + ".runs.jsonl")
        if any(path.exists() for path in (output, manifest_path, raw_path)):
            raise ValueError("measurement output, raw runs or manifest already exists")
        if not output.parent.is_dir() or not runner.is_file():
            raise ValueError("output directory or native measurement helper is missing")

        def command_for(executable, extra):
            command = [str(executable), "--format", args.format, *extra]
            if args.operation == "merge":
                command.append("--merge")
            if args.snapshot_each:
                command.append("--snapshot-each")
            if reference:
                command.extend(("--reference", str(reference)))
            return command + list(map(str, inputs))

        configurations = [{"loader": "larch2", "storage": "reference", "genomes": "copied",
                           "workers": "default", "options": [], "executable": larch2}]
        for storage in storages:
            for genome in genomes:
                for worker in workers:
                    configurations.append({"loader": "ogi-phylo", "storage": storage,
                        "genomes": genome, "workers": str(worker), "executable": ogi,
                        "options": ["--storage", storage, "--genomes", genome, "--workers", str(worker)]})
        oracle = load_dump(command_for(larch2, []))
        validation = []
        for config in configurations[1:]:
            candidate = load_dump(command_for(config["executable"], config["options"]))
            checked = compare(candidate, oracle)
            validation.append({key: config[key] for key in ("storage", "genomes", "workers")} | checked)
            print(f"validated {config['storage']}/{config['genomes']}/{config['workers']}: {checked}", file=sys.stderr)
            del candidate
        del oracle
        gc.collect()
        hashes = {path: file_sha256(path) for path in (ogi, larch2, runner)}
        input_identities = [{"path": str(path), "bytes": path.stat().st_size,
                             "sha256": file_sha256(path)} for path in inputs]
        manifest = {"schema": "ogi-phylo-shared-merge-measurement-v1",
            "started_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(),
            "python": sys.version, "cpu_affinity": sorted(os.sched_getaffinity(0)),
            "operation": args.operation, "format": args.format, "snapshot_each": args.snapshot_each,
            "rounds": args.rounds, "warmups_per_configuration": args.warmups,
            "order": "listed on odd rounds, reversed on even rounds",
            "cache_policy": "warm process-independent file cache; no cache flushing",
            "rss_policy": "native helper fork/exec wait4, excluding Python driver RSS history",
            "input_identities": input_identities,
            "reference": {"path": str(reference), "sha256": file_sha256(reference)} if reference else None,
            "sources": {"ogi_phylo": source_identity(args.source), "libogi": source_identity(args.libogi_source),
                        "larch2": source_identity(args.larch2_source)},
            "executables": {str(path): {"sha256": value, "build": build_identity(path)}
                            for path, value in hashes.items()},
            "validation": validation,
            "configurations": [{key: value for key, value in config.items() if key != "executable"}
                | {"executable": str(config["executable"]),
                   "command": command_for(config["executable"], config["options"])} for config in configurations]}
        with manifest_path.open("x") as destination:
            json.dump(manifest, destination, indent=2, sort_keys=True)
            destination.write("\n")
        rows = []
        # JSONL is flushed after every observation, retaining partial acquisition
        # if a later process fails. TSV adds a union of ALL reported metric keys.
        with raw_path.open("x") as raw:
            for config in configurations:
                command = command_for(config["executable"], config["options"])
                for warmup in range(args.warmups):
                    wall, usage, metrics = measure(command, runner)
                    raw.write(json.dumps({"phase": "warmup", "number": warmup + 1,
                        "command": command, "process_wall_seconds": wall,
                        "peak_rss_kib": usage.ru_maxrss, "metrics": metrics}, sort_keys=True) + "\n")
                    raw.flush()
            for number in range(1, args.rounds + 1):
                ordered = configurations if number % 2 else list(reversed(configurations))
                for order, config in enumerate(ordered, 1):
                    command = command_for(config["executable"], config["options"])
                    wall, usage, metrics = measure(command, runner)
                    row = {"round": number, "order": order, "operation": args.operation,
                        **{key: config[key] for key in ("loader", "storage", "genomes", "workers")},
                        "format": args.format, "input_count": len(inputs),
                        "input_identities_json": json.dumps(input_identities, sort_keys=True, separators=(",", ":")),
                        "executable_sha256": hashes[config["executable"]],
                        "process_wall_seconds": f"{wall:.9f}", "peak_rss_kib": usage.ru_maxrss,
                        "user_seconds": f"{usage.ru_utime:.9f}", "system_seconds": f"{usage.ru_stime:.9f}"}
                    for key, value in metrics.items():
                        if key not in row:
                            row[key] = value
                    rows.append(row)
                    raw.write(json.dumps({"phase": "measured", "command": command, "row": row}, sort_keys=True) + "\n")
                    raw.flush()
                    print(f"round {number}: {config['loader']}/{config['storage']}/{config['genomes']}/{config['workers']}: "
                          f"{wall:.6f}s {usage.ru_maxrss} KiB", file=sys.stderr)
        leading = ["round", "order", "operation", "loader", "storage", "genomes", "workers", "format",
                   "input_count", "input_identities_json", "executable_sha256", "process_wall_seconds",
                   "load_seconds", "merge_seconds", "snapshot_seconds", "total_seconds", "peak_rss_kib",
                   "user_seconds", "system_seconds", "nodes", "edges"]
        fields = leading + sorted(set().union(*(row.keys() for row in rows)) - set(leading))
        with output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, fields, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        return 0
    except (ComparisonError, OSError, RuntimeError, ValueError) as failure:
        print(f"benchmark failed: {failure}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
