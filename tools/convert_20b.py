#!/usr/bin/env python3
"""Create an exclusively owned native MAT conversion and exact source evidence.

This is an explicit preparation step, never part of measured SPR execution.
The original MAT/reference remain unchanged. A full conversion does not merge,
trim, binarize or prune. Optional subsets retain one complete existing clade
and anchor its existing compact genome to a new UA/reference edge.
"""

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
from datetime import datetime, timezone

from benchmark_loaders import build_identity, file_sha256, source_identity


def decoded_identity(path, maximum):
    digest = hashlib.sha256()
    with path.open("rb") as raw:
        compressed = raw.read(2) == b"\x1f\x8b"
        raw.seek(0)
        source = gzip.GzipFile(fileobj=raw) if compressed else raw
        count = 0
        while block := source.read(65536):
            count += len(block)
            if count > maximum:
                raise ValueError("decoded preparation input cap exceeded")
            digest.update(block)
    return {"bytes": count, "sha256": digest.hexdigest(), "gzip": compressed}


def prepare_reference(path, destination):
    with path.open("rb") as raw:
        compressed = raw.read(2) == b"\x1f\x8b"
        raw.seek(0)
        source = gzip.GzipFile(fileobj=raw) if compressed else raw
        value = source.read(1_048_577)
        if len(value) > 1_048_576:
            raise ValueError("raw reference preparation cap exceeded")
    if not value or any(base not in b"ACGT" for base in value):
        raise ValueError("reference must decode to raw uppercase A/C/G/T bytes")
    if destination.exists():
        if destination.stat().st_size != len(value) or destination.read_bytes() != value:
            raise ValueError("existing raw reference does not exactly match the supplied source")
    else:
        with destination.open("xb") as output:
            output.write(value)
    return {"path": str(destination), "bytes": len(value), "sha256": hashlib.sha256(value).hexdigest()}


def capped_run(command, runner, timeout):
    with tempfile.TemporaryFile(mode="w+t") as measurements:
        start = time.monotonic()
        process = subprocess.Popen([str(runner), "--metrics-fd", str(measurements.fileno()), *command],
            text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            pass_fds=(measurements.fileno(),), start_new_session=True)
        try:
            stdout, stderr = process.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGTERM)
            try:
                stdout, stderr = process.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                stdout, stderr = process.communicate()
            raise RuntimeError(f"preparation process timed out after {timeout}s: {' '.join(command)}\n{stderr}")
        measured = {}
        measurements.seek(0)
        for line in measurements:
            fields = line.rstrip("\n").split("\t", 1)
            if len(fields) == 2:
                measured[fields[0]] = fields[1]
        record = {"command": command, "returncode": process.returncode, "stdout": stdout,
                  "stderr": stderr, "native_measurements": measured,
                  "driver_seconds": time.monotonic() - start}
        if process.returncode:
            raise RuntimeError(json.dumps(record, sort_keys=True))
        record["metrics"] = dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)
        return record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--converter", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--input", required=True, type=Path)
    parser.add_argument("--reference", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--prefix", default="20b")
    parser.add_argument("--subtree-leaves", type=int)
    parser.add_argument("--address-space-bytes", type=int, default=8 << 30)
    parser.add_argument("--memory-bytes", type=int, default=2 << 30)
    parser.add_argument("--max-decoded-bytes", type=int, default=512 << 20)
    parser.add_argument("--max-inventory-bytes", type=int, default=4 << 30)
    parser.add_argument("--verify-storage", default="chain,cdra")
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source", type=Path, default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--larch2-source", type=Path, default=Path("/home/ogi-agent/matsen/larch2-vcf-bug"))
    parser.add_argument("--manifest", required=True, type=Path)
    args = parser.parse_args()
    manifest, owned_manifest = None, False
    try:
        if not args.prefix or Path(args.prefix).name != args.prefix or args.prefix in (".", ".."):
            raise ValueError("prefix must be one nonempty filename component")
        if any(value < 1 for value in (args.address_space_bytes, args.memory_bytes, args.max_decoded_bytes,
                                       args.max_inventory_bytes, args.timeout)):
            raise ValueError("resource caps must be positive")
        if args.subtree_leaves is not None and args.subtree_leaves < 2:
            raise ValueError("subtree leaf cap must be at least two")
        storages = args.verify_storage.split(",")
        if not storages or any(value not in ("chain", "cdra") for value in storages):
            raise ValueError("invalid verification storage list")
        directory = args.directory.resolve()
        directory.mkdir(parents=True, exist_ok=True)
        native = directory / f"{args.prefix}.native.pb"
        inventory = directory / f"{args.prefix}.scientific.bin"
        reference = directory / "20b.reference.txt"
        manifest_path = args.manifest.resolve()
        if any(path.exists() for path in (native, inventory, manifest_path)):
            raise ValueError("conversion output, inventory or manifest already exists")
        converter, verifier = args.converter.resolve(), args.verifier.resolve()
        runner = args.runner.resolve() if args.runner else converter.parent / "ogi_phylo_measure"
        source_input, source_reference = args.input.resolve(), args.reference.resolve()
        executables = (converter, verifier, runner)
        manifest = {"schema": "ogi-phylo-neutral-mat-conversion-v1", "status": "preparing",
            "started_utc": datetime.now(timezone.utc).isoformat(),
            "policy": {"source": "actual larch2 MAT loader", "scientific_projection": "existing first-allele compatibility",
                "implicit_merge": False, "trim": False, "binarize": False,
                "subtree_leaf_cap": args.subtree_leaves,
                "subtree_policy": "largest complete existing clade under cap; reference-to-original-CG anchor" if args.subtree_leaves else None},
            "resource_caps": {"address_space_bytes": args.address_space_bytes, "owned_bytes": args.memory_bytes,
                "decoded_bytes": args.max_decoded_bytes, "inventory_bytes": args.max_inventory_bytes,
                "process_timeout_seconds": args.timeout},
            "original_inputs": {"mat": {"path": str(source_input), "bytes": source_input.stat().st_size,
                "sha256": file_sha256(source_input)}, "reference": {"path": str(source_reference),
                "bytes": source_reference.stat().st_size, "sha256": file_sha256(source_reference)}},
            "sources": {"ogi_phylo": source_identity(args.source), "libogi": source_identity(args.libogi_source),
                        "larch2": source_identity(args.larch2_source)},
            "executables": {str(path): {"sha256": file_sha256(path), "build": build_identity(path)} for path in executables},
            "artifacts": {"native": str(native), "inventory": str(inventory), "reference": str(reference)}, "verification": []}
        with manifest_path.open("x") as output:
            json.dump(manifest, output, indent=2, sort_keys=True)
            output.write("\n")
        owned_manifest = True
        manifest["original_inputs"]["mat"]["decoded"] = decoded_identity(source_input, args.max_decoded_bytes)
        manifest["raw_reference"] = prepare_reference(source_reference, reference)
        command = [str(converter), "--reference", str(reference), "--output", str(native),
                   "--inventory", str(inventory), "--address-space-bytes", str(args.address_space_bytes)]
        if args.subtree_leaves:
            command.extend(("--subtree-leaves", str(args.subtree_leaves)))
        command.append(str(source_input))
        manifest["conversion"] = capped_run(command, runner, args.timeout)
        for storage in storages:
            command = [str(verifier), "--storage", storage, "--genomes", "shared", "--memory-bytes", str(args.memory_bytes),
                       "--max-inventory-bytes", str(args.max_inventory_bytes), str(native), str(inventory)]
            checked = capped_run(command, runner, args.timeout)
            if checked["metrics"].get("verified") != "exact":
                raise RuntimeError("verifier did not establish exact scientific equality")
            manifest["verification"].append(checked)
        manifest["output_identities"] = {label: {"path": str(path), "bytes": path.stat().st_size, "sha256": file_sha256(path)}
            for label, path in (("native", native), ("inventory", inventory))}
        manifest["status"] = "verified"
        manifest["finished_utc"] = datetime.now(timezone.utc).isoformat()
        with manifest_path.open("w") as output:
            json.dump(manifest, output, indent=2, sort_keys=True)
            output.write("\n")
        print(json.dumps({"status": manifest["status"], "manifest": str(manifest_path), "native": str(native),
                          "inventory": str(inventory), "counts": manifest["conversion"]["metrics"]}, sort_keys=True))
        return 0
    except (OSError, RuntimeError, ValueError) as failure:
        if owned_manifest:
            manifest["status"] = "failed"
            manifest["error"] = str(failure)
            manifest["failed_utc"] = datetime.now(timezone.utc).isoformat()
            with args.manifest.resolve().open("w") as output:
                json.dump(manifest, output, indent=2, sort_keys=True)
                output.write("\n")
        print(f"MAT preparation failed: {failure}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
