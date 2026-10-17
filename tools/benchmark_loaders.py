#!/usr/bin/env python3
"""Measure complete validated graph loads in independent child processes.

The reference and ogi-phylo both reconstruct compact genomes. Differential
validation runs before measurements, outside their timing windows. Rows retain
every run; process wall time includes startup, while load_seconds is reported
by each executable. A small native launcher forks after replacing the Python
driver; Linux wait4 then supplies RSS and CPU time without a Python RSS floor.
"""

import argparse
import csv
import gc
import hashlib
import json
import os
import platform
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from datetime import datetime, timezone
from types import SimpleNamespace

from compare_loaders import ComparisonError, Graph, compare, loader_dump


def file_sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while block := source.read(1024 * 1024):
            digest.update(block)
    return digest.hexdigest()


def command_text(command):
    result = subprocess.run(command, text=True, capture_output=True, check=False)
    if result.returncode:
        raise RuntimeError(f"identity command failed: {' '.join(map(str, command))}: {result.stderr}")
    return result.stdout.strip()


def source_identity(directory):
    directory = directory.resolve()
    status = command_text(["git", "-C", str(directory), "status", "--porcelain=v1"])
    names = subprocess.run(["git", "-C", str(directory), "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
                           capture_output=True, check=True).stdout.decode().split("\0")
    files = {}
    for name in sorted(set(names)):
        path = directory / name
        if path.is_file() and (path.suffix in (".cpp", ".hpp", ".c", ".h", ".S", ".cmake", ".py", ".sh")
                               or path.name == "CMakeLists.txt"):
            files[name] = file_sha256(path)
    return {"directory": str(directory),
            "commit": command_text(["git", "-C", str(directory), "rev-parse", "HEAD"]),
            "status_porcelain": status, "source_sha256": files}


def build_identity(executable):
    result = {}
    directory = executable.parent
    for _ in range(3):
        cache = directory / "CMakeCache.txt"
        if cache.is_file():
            values = {}
            for line in cache.read_text().splitlines():
                if line.startswith("CMAKE_") and "=" in line:
                    key, value = line.split("=", 1)
                    values[key.split(":", 1)[0]] = value
            compiler = values.get("CMAKE_CXX_COMPILER")
            result = {"cmake_cache_sha256": file_sha256(cache),
                      "cmake_cache": str(cache),
                      "build_type": values.get("CMAKE_BUILD_TYPE", ""),
                      "compiler": compiler,
                      "cxx_flags": {key: value for key, value in values.items() if key.startswith("CMAKE_CXX_FLAGS")}}
            if compiler:
                result["compiler_version"] = command_text([compiler, "--version"])
                result["compiler_sha256"] = file_sha256(Path(compiler).resolve())
            commands = directory / "compile_commands.json"
            if commands.is_file():
                result["compile_commands_sha256"] = file_sha256(commands)
            break
        directory = directory.parent
    return result


def measure(command, runner):
    with tempfile.TemporaryFile(mode="w+t") as output, tempfile.TemporaryFile(mode="w+t") as errors, \
            tempfile.TemporaryFile(mode="w+t") as measurements:
        start = time.monotonic()
        process = subprocess.Popen([str(runner), "--metrics-fd", str(measurements.fileno()), *command],
                                   stdout=output, stderr=errors, text=True, pass_fds=(measurements.fileno(),))
        process.wait()
        driver_elapsed = time.monotonic() - start
        output.seek(0)
        errors.seek(0)
        stdout, stderr = output.read(), errors.read()
        if process.returncode:
            raise RuntimeError(f"benchmark failed ({process.returncode}): {' '.join(command)}\n{stderr}")
        metrics = {}
        for line in stdout.splitlines():
            fields = line.split("\t")
            if len(fields) == 2:
                metrics[fields[0]] = fields[1]
        if "load_seconds" not in metrics or "nodes" not in metrics or "edges" not in metrics:
            raise RuntimeError(f"loader did not report required metrics: {stdout}")
        measurements.seek(0)
        measured = dict(line.rstrip("\n").split("\t", 1) for line in measurements)
        elapsed = float(measured["process_wall_seconds"])
        usage = SimpleNamespace(ru_maxrss=int(measured["peak_rss_kib"]),
                                ru_utime=float(measured["user_seconds"]), ru_stime=float(measured["system_seconds"]))
        metrics["driver_wall_seconds"] = f"{driver_elapsed:.9f}"
        return elapsed, usage, metrics


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--larch2", required=True, type=Path)
    parser.add_argument("--runner", type=Path, help="native measurement helper (default beside --ogi)")
    parser.add_argument("--format", required=True, choices=("native", "usher"))
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--workers", default="1", help="comma-separated ogi-phylo worker counts")
    parser.add_argument("--storage", default="chain,cdra", help="comma-separated storage policies")
    parser.add_argument("--rounds", default=3, type=int)
    parser.add_argument("--warmups", default=1, type=int, help="complete untimed loads per configuration")
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    try:
        if args.rounds < 1 or args.warmups < 0:
            raise ValueError("rounds must be positive and warmups nonnegative")
        workers = [int(value) for value in args.workers.split(",")]
        storages = args.storage.split(",")
        if any(value < 1 for value in workers) or any(value not in ("chain", "cdra") for value in storages):
            raise ValueError("invalid workers/storage list")
        ogi, larch2, input_path = args.ogi.resolve(), args.larch2.resolve(), args.input.resolve()
        runner = args.runner.resolve() if args.runner else ogi.parent / "ogi_phylo_measure"
        if not runner.is_file():
            raise ValueError(f"native measurement helper missing: {runner}")
        reference = args.reference.resolve() if args.reference else None
        def command_for(executable, extra):
            command = [str(executable), "--format", args.format, *extra]
            if reference:
                command += ["--reference", str(reference)]
            return command + [str(input_path)]
        oracle = Graph(loader_dump(larch2, args.format, input_path, reference))
        configurations = [("larch2", larch2, "reference", "default", [])]
        for storage in storages:
            for count in workers:
                extra = ["--storage", storage, "--workers", str(count)]
                result = compare(Graph(loader_dump(ogi, args.format, input_path, reference, extra)), oracle)
                print(f"validated {storage}/{count}: {result['nodes']} nodes, {result['edges']} edges", file=sys.stderr)
                configurations.append(("ogi-phylo", ogi, storage, str(count), extra))
        # The Python validation graph must not compete with a measured loader
        # for RAM. Comparison is deliberately outside the measured process.
        del oracle
        gc.collect()
        hashes = {executable: file_sha256(executable) for executable in (ogi, larch2, runner)}
        input_hash = file_sha256(input_path)
        reference_hash = file_sha256(reference) if reference else ""
        manifest_path = Path(str(args.output) + ".manifest.json")
        manifest = {"schema": "ogi-phylo-loader-measurement-v1",
                    "started_utc": datetime.now(timezone.utc).isoformat(),
                    "platform": platform.platform(), "python": sys.version,
                    "cpu_affinity": sorted(os.sched_getaffinity(0)),
                    "rounds": args.rounds, "warmups_per_configuration": args.warmups,
                    "order": "listed on odd rounds, reverse on even rounds",
                    "cache_policy": "warm process-independent file cache; no cache flushing",
                    "rss_policy": "wait4 of loader forked by native helper after exec, excluding Python driver RSS history",
                    "format": args.format, "input": str(input_path), "input_sha256": input_hash,
                    "reference": str(reference) if reference else None, "reference_sha256": reference_hash,
                    "sources": {"ogi_phylo": source_identity(args.source),
                                "libogi": source_identity(args.libogi_source),
                                "larch2": source_identity(args.larch2_source)},
                    "executables": {str(path): {"sha256": digest, "build": build_identity(path)}
                                    for path, digest in hashes.items()},
                    "configurations": [{"loader": item[0], "storage": item[2], "workers": item[3],
                                        "options": item[4], "command": command_for(item[1], item[4])}
                                       for item in configurations]}
        if args.output.exists() or manifest_path.exists():
            raise ValueError("measurement output or identity manifest already exists")
        with manifest_path.open("x") as destination:
            json.dump(manifest, destination, indent=2, sort_keys=True)
            destination.write("\n")
        for _, executable, _, _, extra in configurations:
            command = command_for(executable, extra)
            for _ in range(args.warmups):
                measure(command, runner)
        fields = ["round", "order", "loader", "storage", "workers", "format", "input", "input_sha256",
                  "input_bytes", "reference_sha256", "executable_sha256", "process_wall_seconds",
                  "load_seconds", "driver_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds", "nodes", "edges",
                  "owned_peak_bytes", "allocation_count", "string_payload_copied_bytes", "tracked_copy_bytes", "source_bytes", "decoded_bytes",
                  "spool_bytes", "codec_peak_bytes", "workers_requested", "workers_used", "worker_stack_bytes",
                  "input_seconds", "scan_seconds", "materialize_seconds", "structural_validation_seconds",
                  "genome_seconds", "semantic_validation_seconds", "semantic_validation",
                  "planned_bytes", "reserved_bytes", "metadata_bytes", "virtual_arena_bytes", "owned_live_bytes",
                  "mapped_input_bytes", "leaves", "mutations", "alleles", "strings_bytes"]
        # Exclusive creation protects existing measurements from accidental overwrite.
        with args.output.open("x", newline="") as destination:
            writer = csv.DictWriter(destination, fields, delimiter="\t", lineterminator="\n")
            writer.writeheader()
            for round_number in range(1, args.rounds + 1):
                ordered = configurations if round_number % 2 else list(reversed(configurations))
                for order, (loader, executable, storage, count, extra) in enumerate(ordered, 1):
                    command = command_for(executable, extra)
                    wall, usage, metrics = measure(command, runner)
                    row = dict(round=round_number, order=order, loader=loader, storage=storage,
                               workers=count, format=args.format, input=str(input_path), input_sha256=input_hash,
                               input_bytes=input_path.stat().st_size, reference_sha256=reference_hash,
                               executable_sha256=hashes[executable], process_wall_seconds=f"{wall:.9f}",
                               peak_rss_kib=usage.ru_maxrss, user_seconds=f"{usage.ru_utime:.9f}",
                               system_seconds=f"{usage.ru_stime:.9f}")
                    for field in fields:
                        if field in metrics and field not in row:
                            row[field] = metrics[field]
                    writer.writerow(row)
                    destination.flush()
                    print(f"round {round_number} {loader}/{storage}/{count}: {wall:.6f}s {usage.ru_maxrss} KiB", file=sys.stderr)
    except (ComparisonError, OSError, RuntimeError, ValueError) as failure:
        print(f"benchmark failed: {failure}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
