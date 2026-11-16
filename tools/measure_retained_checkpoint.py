#!/usr/bin/env python3
"""Measure one resident checkpoint; export/reload only a published owner.

Host Python only. Process wall/CPU/RSS includes loading, MAIN initialization,
verification and export. Reload is inline by default; --reload-mode separate
runs a fresh read-only reload outside the primary child timing window.
Every run requires a new results directory and preserves raw failure evidence.
"""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import resource
import selectors
import subprocess
import sys
import time

U64 = (1 << 64) - 1
GIB, MIB = 1 << 30, 1 << 20


def unsigned(value):
    if not value.isdecimal() or int(value) > U64:
        raise argparse.ArgumentTypeError("expected a decimal uint64")
    return int(value)


def positive(value):
    number = unsigned(value)
    if not number:
        raise argparse.ArgumentTypeError("expected a positive integer")
    return number


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(8 * MIB), b""):
            result.update(chunk)
    return result.hexdigest()


def quoted(path):
    value = str(path)
    if any(ord(char) < 32 or ord(char) == 127 for char in value):
        raise ValueError("paths must not contain ASCII control characters")
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def record(line):
    result = {}
    for token in line.split()[2:]:
        if "=" not in token:
            continue
        key, value = token.split("=", 1)
        if key in result:
            raise ValueError("duplicate report field: " + key)
        result[key] = int(value) if value.isdecimal() else value
    return result


def require(condition, message):
    if not condition:
        raise ValueError(message)


def publication_record(line):
    require(line.isascii(), "publication metadata must be ASCII")
    head, separator, tail = line.partition(" path=")
    require(separator and head.startswith("spr_publication "), "invalid publication record")
    path, end = json.JSONDecoder().raw_decode(tail)
    require(isinstance(path, str) and tail[end:] == " scope=owned_checkpoint_not_private_move",
            "invalid publication path/scope")
    row = {}
    for token in head.split()[1:]:
        require("=" in token, "invalid publication field")
        key, value = token.split("=", 1)
        require(key not in row, "duplicate publication field: " + key)
        row[key] = int(value) if value.isdecimal() else value
    numbers = ("ordinal", "score", "ua_score", "okay", "bytes", "writer_peak_bytes",
               "writer_allocations", "writer_copy_bytes", "capture_ns")
    require(set(row) == set(numbers) | {"source", "result"}, "unexpected publication fields")
    for key in numbers:
        require(isinstance(row[key], int) and 0 <= row[key] <= U64, "invalid publication " + key)
    for key in ("source", "result"):
        parts = str(row[key]).split(":")
        require(len(parts) == 2 and all(part.isdecimal() and int(part) <= U64 for part in parts),
                "invalid publication handle " + key)
    require(row["okay"] in (0, 1) and row["ua_score"] <= row["score"], "invalid publication flags/score")
    # The native path quotes bytes >=127 as \u00xx, rather than decoding UTF-8.
    # Keep those actual bytes for the generated-path comparison below.
    path_bytes = path.encode("latin-1")
    row["path"] = os.fsdecode(path_bytes)
    row["path_bytes_hex"] = path_bytes.hex()
    row["scope"] = "owned_checkpoint_not_private_move"
    return row


def pin_publication(path, expected_bytes):
    require(path.is_file() and not path.is_symlink(), "publication PB missing or not a regular owned file")
    before = path.stat()
    require(before.st_size == expected_bytes and expected_bytes > 0, "publication byte count disagrees")
    checksum = digest(path)
    after = path.stat()
    identity = lambda value: (value.st_dev, value.st_ino, value.st_size, value.st_mtime_ns)
    require(identity(before) == identity(after), "publication PB changed while hashing")
    return {"path": str(path), "bytes": after.st_size, "sha256": checksum,
            "device": after.st_dev, "inode": after.st_ino, "mtime_ns": after.st_mtime_ns}


def validate_report(row, args):
    for key in ("published", "score_known", "verified", "improved", "budget_exhausted"):
        require(row.get(key) in (0, 1), "missing/invalid flag " + key)
    for key, expected in (("max_commits", args.commits), ("packet_pairs", args.packet_pairs),
                          ("max_completed_packets", args.packets_per_scan),
                          ("max_scan_ns", args.budget_ms * 1000000),
                          ("support_cache_rows_requested", args.rows)):
        require(row.get(key) == expected, "request/report mismatch: " + key)
    for key in ("score", "ua_score", "baseline_score", "baseline_ua_score", "committed_moves"):
        require(isinstance(row.get(key), int) and 0 <= row[key] <= U64, "invalid score/count " + key)
    require(row["ua_score"] <= row["score"] and row["baseline_ua_score"] <= row["baseline_score"], "UA exceeds total")
    require(not row.get("cancelled"), "native checkpoint cancelled")
    if args.spr_optimizer == "productive":
        require(row.get("productive") == 1 and row.get("optimizer_stop") in range(1, 7),
                "productive optimizer lacks a normal bounded stop")
        plateau = row["optimizer_stop"] == 1
        require(row.get("optimizer_completed") == int(plateau) and row.get("converged") == int(plateau),
                "productive completion is not a full no-gain pass")
        require(row["published"] and row["score_known"] and row["verified"], "productive owner lacks verification")
        require(row["score"] <= row["baseline_score"], "productive owner worsened TOTAL")
        gained = row["score"] < row["baseline_score"]
        require(bool(row["improved"]) == gained and bool(row["committed_moves"]) == gained,
                "productive acceptance/score disagreement")
        for key, expected in (("assigned_score", row["score"]), ("verified_score", row["score"]),
                              ("assigned_ua_score", row["ua_score"]), ("verified_ua_score", row["ua_score"])):
            require(row.get(key) == expected, "productive score disagreement: " + key)
        require(isinstance(row.get("output_mutation_records"), int), "productive output record count missing")
        if args.spr_normalize_zero is not None:
            require(row.get("optimizer_normalize_zero_edges") == int(args.spr_normalize_zero == "on"), "normalization policy disagrees")
        if "optimizer_normalize_zero_edges" in row:
            fields = ("normalization_attempts", "normalization_completed", "normalization_planned_edges",
                      "normalization_contractions", "normalization_initial_contractions", "normalization_reparented_edges",
                      "normalization_work", "materialization_work", "normalization_reprepare_attempts", "normalization_reprepares")
            require(all(isinstance(row.get(key), int) and 0 <= row[key] <= U64 for key in fields), "invalid normalization counts")
            require(row["normalization_completed"] <= row["normalization_attempts"] and
                    row["normalization_contractions"] <= row["normalization_planned_edges"] and
                    row["normalization_initial_contractions"] <= row["normalization_contractions"] and
                    row["normalization_reprepares"] <= row["normalization_reprepare_attempts"] and
                    row["normalization_work"] + row["materialization_work"] <= row["optimizer_publication_work_limit"],
                    "normalization counts or disjoint work exceed their bounds")
            if not row["optimizer_normalize_zero_edges"]:
                require(not any(row[key] for key in fields if key != "materialization_work"), "disabled normalization reports work")
        if args.spr_ancestor_targets is not None:
            require(row.get("optimizer_include_ancestors") == int(args.spr_ancestor_targets == "on"), "ancestor policy disagrees")
        if "optimizer_include_ancestors" in row:
            for key in ("ancestor_revalidated", "ancestor_accepted_moves"):
                require(isinstance(row.get(key), int) and 0 <= row[key] <= U64, "invalid ancestor count")
            require(row["ancestor_revalidated"] <= row["candidates_revalidated"] and
                    row["ancestor_accepted_moves"] <= row["committed_moves"], "ancestor counts exceed inclusive totals")
            if not row["optimizer_include_ancestors"]:
                require(not row["ancestor_revalidated"] and not row["ancestor_accepted_moves"], "disabled ancestor reports work")
        if args.spr_new_graft_tail is not None:
            require(row.get("optimizer_new_graft_tail") == int(args.spr_new_graft_tail == "on"), "graft-tail policy disagrees")
        if "optimizer_new_graft_tail" in row:
            fields = ("graft_tail_snapshots", "graft_tail_sources", "graft_tail_sources_visited",
                      "graft_tail_pairs", "graft_tail_accepted_moves", "graft_tail_completed")
            require(all(isinstance(row.get(key), int) and 0 <= row[key] <= U64 for key in fields), "invalid graft-tail counts")
            require(row["graft_tail_completed"] <= row["graft_tail_snapshots"] and
                    row["graft_tail_sources_visited"] <= row["sources_visited"] and
                    row["graft_tail_pairs"] <= row["pairs_considered"] and
                    row["graft_tail_accepted_moves"] <= row["committed_moves"], "graft-tail counts exceed inclusive totals")
            if not row["optimizer_new_graft_tail"]:
                require(not any(row[key] for key in fields), "disabled graft tail reports work")
        return
    require(not (row.get("converged") and (row.get("prefix_no_improvement") or row["budget_exhausted"])), "inconsistent stop reasons")
    require(any(row.get(key) for key in ("converged", "prefix_no_improvement", "commit_limit_reached", "budget_exhausted")), "missing stop reason")
    if row["published"]:
        require(row["score_known"] and row["verified"] and row["improved"] and row["committed_moves"] > 0, "owner lacks verification")
        require(row["score"] < row["baseline_score"], "owner is not strictly improving")
        for key, expected in (("assigned_score", row["score"]), ("verified_score", row["score"]),
                              ("assigned_ua_score", row["ua_score"]), ("verified_ua_score", row["ua_score"])):
            require(row.get(key) == expected, "independent score disagreement: " + key)
    else:
        require(not row["verified"] and not row["improved"] and not row["committed_moves"], "unpublished success has a winner")
        if row["score_known"]:
            require(row["score"] == row["baseline_score"] and row["ua_score"] == row["baseline_ua_score"], "no-owner score disagreement")
        else:
            require(row["budget_exhausted"] and not row.get("retained_scans"), "unknown baseline without early stop")


def arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--results-dir", type=Path, required=True)
    parser.add_argument("--workers", type=int, choices=(1, 4), default=4)
    parser.add_argument("--budget-ms", type=unsigned, default=60000)
    parser.add_argument("--packet-pairs", type=positive, default=256)
    parser.add_argument("--packets-per-scan", type=unsigned, default=0)
    parser.add_argument("--commits", type=positive, default=4)
    parser.add_argument("--rows", type=unsigned, default=16)
    parser.add_argument("--radius", type=positive, default=2)
    parser.add_argument("--pair-cap", type=positive, default=20191614)
    parser.add_argument("--reload-mode", choices=("inline", "separate"), default="inline")
    parser.add_argument("--spr-optimizer", choices=("prefix", "productive"), default=None)
    parser.add_argument("--spr-optimizer-baseline", choices=("events", "tiled"), default=None)
    parser.add_argument("--spr-optimizer-neighborhood", choices=("changed", "full"), default=None)
    parser.add_argument("--spr-new-graft-tail", choices=("on", "off"), default=None)
    parser.add_argument("--spr-ancestor-targets", choices=("on", "off"), default=None)
    parser.add_argument("--spr-normalize-zero", choices=("on", "off"), default=None)
    for flag in ("spr-optimizer-passes", "spr-source-batch", "spr-source-visits", "spr-pairs", "spr-publication-work"):
        parser.add_argument("--" + flag, type=positive, default=None)
    parser.add_argument("--spr-source-removal", choices=("on", "off"), default=None)
    parser.add_argument("--spr-sparse-build", choices=("direct", "dense"), default=None)
    parser.add_argument("--spr-numeric-source", choices=("on", "off"), default=None)
    for flag in ("spr-numeric-records", "spr-numeric-bytes", "spr-numeric-work"):
        parser.add_argument("--" + flag, type=positive, default=None)
    parser.add_argument("--spr-publication-bytes", type=positive, default=None,
                        help="with --spr-publication-count, capture under the new results directory")
    parser.add_argument("--spr-publication-count", type=positive, default=None)
    parser.add_argument("--timeout-seconds", type=float)
    parser.add_argument("--cpus", default="0,2,4,6", help="CPU list, or inherit")
    defaults = {"address-space-bytes": 48 * GIB, "aggregate-bytes": 48 * GIB,
                "memory-bytes": 2 * GIB, "controller-bytes": 256 * MIB,
                "working-bytes": 256 * MIB, "score-bytes": 4 * GIB, "output-bytes": 2 * GIB,
                "tile-sites": 64, "max-search-nodes": 200000, "max-search-leaves": 100000,
                "max-active-sites": 30000, "max-node-site-work": 20000000000}
    for flag, default in defaults.items():
        parser.add_argument("--" + flag, type=positive, default=default)
    args = parser.parse_args(argv)
    if args.rows > 16 or args.budget_ms > U64 // 1000000 or args.commits == U64:
        parser.error("ROWS must be 0..16; MS/COMMITS must fit checked native plans")
    if not args.packets_per_scan and not args.budget_ms:
        parser.error("a packet limit or positive scan budget is required")
    if (args.spr_publication_bytes is None) != (args.spr_publication_count is None):
        parser.error("publication bytes and count must be supplied together")
    if args.spr_publication_bytes == U64 or args.spr_publication_count == U64:
        parser.error("publication bytes/count must be finite native values below UINT64_MAX")
    for flag in ("spr_numeric_records", "spr_numeric_bytes", "spr_numeric_work", "spr_optimizer_passes",
                 "spr_source_batch", "spr_source_visits", "spr_pairs", "spr_publication_work"):
        if getattr(args, flag) == U64:
            parser.error("numeric source limits must be finite values below UINT64_MAX")
    if args.spr_numeric_source == "on" and args.spr_source_removal == "off":
        parser.error("numeric source reuse requires structural source removal")
    if args.spr_optimizer == "productive" and (args.spr_numeric_source != "on" or
            args.spr_source_removal == "off" or
            (args.spr_sparse_build == "dense" and args.spr_optimizer_baseline != "tiled")):
        parser.error("productive optimization needs numeric-source on and compatible source/baseline controls")
    if args.timeout_seconds is None:
        args.timeout_seconds = args.budget_ms / 1000 + 600
    if not math.isfinite(args.timeout_seconds) or args.timeout_seconds <= 0:
        parser.error("timeout must be finite and positive")
    if os.path.lexists(args.results_dir):
        parser.error("results directory must be new")
    args.binary, args.input, args.results_dir = (path.resolve() for path in (args.binary, args.input, args.results_dir))
    if os.path.lexists(args.results_dir):
        parser.error("results directory must be new")
    if args.spr_publication_bytes is not None:
        prefix = args.results_dir / "publications" / "checkpoint"
        if len(os.fsencode(prefix)) + max(6, len(str(args.spr_publication_count))) + 4 >= 4096:
            parser.error("generated publication path exceeds the native path bound")
    repository = Path(__file__).resolve().parent.parent
    if (repository / ".git").exists() and args.results_dir.is_relative_to(repository):
        parser.error("results directory must be outside the repository")
    if not args.binary.is_file() or not os.access(args.binary, os.X_OK) or not args.input.is_file():
        parser.error("binary must be executable and input must be a regular file")
    if args.cpus == "inherit":
        args.cpu_set = None
    else:
        parts = args.cpus.split(",")
        if not parts or any(not part.isdecimal() for part in parts):
            parser.error("CPUs must be a numeric list, or inherit")
        args.cpu_set = {int(part) for part in parts}
        if len(args.cpu_set) != len(parts) or not args.cpu_set <= os.sched_getaffinity(0):
            parser.error("duplicate or unavailable CPUs")
    hard = resource.getrlimit(resource.RLIMIT_AS)[1]
    if hard != resource.RLIM_INFINITY and args.address_space_bytes > hard:
        parser.error("address-space limit exceeds inherited hard limit")
    return args, defaults


def wait_child(process, deadline):
    while True:
        pid, status, usage = os.wait4(process.pid, os.WNOHANG)
        if pid:
            process.returncode = os.waitstatus_to_exitcode(status)
            return usage
        if time.monotonic() >= deadline:
            raise TimeoutError("native process exceeded host timeout")
        time.sleep(0.01)


def measure(args, defaults):
    root = args.results_dir
    source_text = quoted(args.input)
    owned = root / "checkpoint.pb"
    owned_text = quoted(owned)
    binary_hash, input_hash = digest(args.binary), digest(args.input)
    root.mkdir(parents=True, exist_ok=False)
    publication_prefix = None
    if args.spr_publication_bytes is not None:
        publication_directory = root / "publications"
        publication_directory.mkdir(exist_ok=False)
        publication_prefix = publication_directory / "checkpoint"
    setup = (f"load(source,{source_text});\n"
             f"spr_checkpoint(checkpoint,source,scan({args.radius},{args.pair_cap},"
             f"{args.packet_pairs},{args.packets_per_scan}),retain({args.commits},{args.rows},{args.budget_ms}));\n")
    (root / "setup.l3").write_text(setup, encoding="utf-8")
    argv = [str(args.binary), "--script", str(root / "setup.l3"), "--script-mode", "submission", "--stay",
            "--storage", "chain", "--workers", str(args.workers), "--spr-scoring", "index",
            "--fitch-genome-access", "stream-events", "--fitch-emission", "journal"]
    plan = {flag: getattr(args, flag.replace("-", "_")) for flag in defaults}
    for flag, value in plan.items():
        if flag != "address-space-bytes":
            argv.extend(("--" + flag, str(value)))
    for flag in ("spr-source-removal", "spr-sparse-build", "spr-numeric-source",
                 "spr-numeric-records", "spr-numeric-bytes", "spr-numeric-work", "spr-optimizer",
                 "spr-optimizer-baseline", "spr-optimizer-neighborhood", "spr-new-graft-tail", "spr-ancestor-targets", "spr-normalize-zero", "spr-optimizer-passes",
                 "spr-source-batch", "spr-source-visits", "spr-pairs", "spr-publication-work"):
        value = getattr(args, flag.replace("-", "_"))
        if value is not None:
            argv.extend(("--" + flag, str(value)))
    if publication_prefix is not None:
        argv.extend(("--spr-publication-prefix", str(publication_prefix),
                     "--spr-publication-bytes", str(args.spr_publication_bytes),
                     "--spr-publication-count", str(args.spr_publication_count)))
    (root / "argv.json").write_text(json.dumps(argv, indent=2) + "\n")
    result = {"schema_version": 1, "pass": False, "native_processes": 0,
              "started_utc": datetime.now(timezone.utc).isoformat(),
              "binary": str(args.binary), "binary_sha256": binary_hash,
              "input": str(args.input), "input_sha256": input_hash, "argv": argv,
              "configuration": {"workers": args.workers, "budget_ms": args.budget_ms,
                  "packet_pairs": args.packet_pairs, "packets_per_scan": args.packets_per_scan,
                  "commits": args.commits, "rows": args.rows, "radius": args.radius,
                  "pair_cap": args.pair_cap, "timeout_seconds": args.timeout_seconds,
                  "spr_source_removal": args.spr_source_removal, "spr_sparse_build": args.spr_sparse_build,
                  "spr_numeric_source": args.spr_numeric_source, "spr_numeric_records": args.spr_numeric_records,
                  "spr_numeric_bytes": args.spr_numeric_bytes, "spr_numeric_work": args.spr_numeric_work,
                  "spr_optimizer": args.spr_optimizer, "spr_optimizer_baseline": args.spr_optimizer_baseline,
                  "spr_optimizer_neighborhood": args.spr_optimizer_neighborhood, "spr_new_graft_tail": args.spr_new_graft_tail, "spr_ancestor_targets": args.spr_ancestor_targets, "spr_normalize_zero": args.spr_normalize_zero,
                  "spr_optimizer_passes": args.spr_optimizer_passes, "spr_source_batch": args.spr_source_batch,
                  "spr_source_visits": args.spr_source_visits, "spr_pairs": args.spr_pairs,
                  "spr_publication_work": args.spr_publication_work, "reload_mode": args.reload_mode,
                  "cpus": sorted(args.cpu_set if args.cpu_set is not None else os.sched_getaffinity(0)),
                  "resource_plan": plan},
              "report": None, "published": False, "stats": {}, "artifact": None, "reload": None,
              "primary_timing_scope": "load-optimize-save-exit" if args.reload_mode == "separate" else "load-optimize-save-reload-exit",
              "publication_capture": {"prefix": str(publication_prefix) if publication_prefix is not None else None,
                  "writer_bytes_limit": args.spr_publication_bytes, "count_limit": args.spr_publication_count,
                  "scope": "owned_checkpoint_not_private_move",
                  "counter_scope": "bytes/capture_ns per file; writer peak/allocations/copies cumulative, not extra debits"},
              "publications": [],
              "source_dropped_before_save": False, "errors": []}

    def child_setup():
        resource.setrlimit(resource.RLIMIT_AS, (args.address_space_bytes, args.address_space_bytes))
        if args.cpu_set is not None:
            os.sched_setaffinity(0, args.cpu_set)

    def fresh_reload():
        script = root / "reload.l3"
        script.write_text(f"load(reloaded,{owned_text});\nstats(reloaded);\nquit;\n", encoding="utf-8")
        reload_argv = list(argv)
        reload_argv[reload_argv.index("--script") + 1] = str(script)
        reload_argv.remove("--stay")
        info = {"argv": reload_argv, "scope": "fresh-read-only-outside-primary-timer", "stats": None}
        result["reload"] = info
        (root / "reload-argv.json").write_text(json.dumps(reload_argv, indent=2) + "\n")
        reloaded, reload_usage, ended = None, None, None
        began = time.monotonic()
        try:
            with (root / "reload-stdout.log").open("xb") as out, (root / "reload-stderr.log").open("xb") as err:
                reloaded = subprocess.Popen(reload_argv, stdin=subprocess.DEVNULL, stdout=out,
                                            stderr=err, preexec_fn=child_setup)
                result["native_processes"] += 1
                reload_usage = wait_child(reloaded, began + args.timeout_seconds)
                ended = time.monotonic()
        finally:
            if reloaded is not None and reloaded.returncode is None:
                try:
                    reloaded.kill()
                except ProcessLookupError:
                    pass
                _, status, reload_usage = os.wait4(reloaded.pid, 0)
                reloaded.returncode = os.waitstatus_to_exitcode(status)
                ended = time.monotonic()
            info["wall_seconds"] = (ended if ended is not None else time.monotonic()) - began
            info["exit_code"] = reloaded.returncode if reloaded is not None else None
            info["user_seconds"] = reload_usage.ru_utime if reload_usage is not None else None
            info["system_seconds"] = reload_usage.ru_stime if reload_usage is not None else None
            info["peak_rss_kib"] = ((int(reload_usage.ru_maxrss / 1024) if sys.platform == "darwin" else reload_usage.ru_maxrss)
                                    if reload_usage is not None else None)
        require(info["exit_code"] == 0, "fresh reload exit code " + str(info["exit_code"]))
        require((root / "reload-stdout.log").stat().st_size <= MIB, "fresh reload output exceeds 1 MiB")
        diagnostics = (root / "reload-stderr.log").read_text(encoding="utf-8", errors="replace")
        require(not diagnostics, "fresh reload diagnostics: " + diagnostics[:4096])
        for line in (root / "reload-stdout.log").read_text(encoding="utf-8").splitlines():
            if line.startswith("stats reloaded "):
                require(info["stats"] is None, "duplicate fresh reload stats")
                info["stats"] = record(line)
        require(info["stats"] is not None, "fresh reload stats missing")
        require("reloaded" not in result["stats"], "unexpected inline reload stats")
        result["stats"]["reloaded"] = info["stats"]

    process, usage, process_finished = None, None, None
    started = time.monotonic()
    deadline = started + args.timeout_seconds

    def receive(line):
        if line.startswith("spr_publication "):
            observed = {"raw": line, "record": None, "artifact": None}
            result["publications"].append(observed)
            row = publication_record(line)
            observed["record"] = row
            require(publication_prefix is not None, "unexpected publication without capture opt-in")
            require(result["report"] is None, "publication appeared after checkpoint response")
            require(row["okay"] == 1, "native publication capture refused")
            ordinal = len(result["publications"])
            require(row["ordinal"] == ordinal and ordinal <= args.spr_publication_count,
                    "publication ordinal/count disagrees")
            require(row["writer_peak_bytes"] <= args.spr_publication_bytes, "publication writer exceeds its limit")
            expected = Path(str(publication_prefix) + f".{ordinal:06d}.pb")
            require(bytes.fromhex(row["path_bytes_hex"]) == os.fsencode(expected), "publication path differs from owned prefix")
            began = time.monotonic()
            observed["artifact"] = pin_publication(expected, row["bytes"])
            observed["pin_seconds"] = time.monotonic() - began
        elif line.startswith("spr_checkpoint checkpoint "):
            require(result["report"] is None, "duplicate checkpoint report")
            row = record(line)
            validate_report(row, args)
            result["report"] = row
            result["published"] = bool(row["published"])
            result["report_wall_seconds"] = time.monotonic() - started
            if publication_prefix is not None:
                # One command publishes at most one owned checkpoint. Private
                # retained committed_moves do not count as whole publications.
                require(len(result["publications"]) == int(result["published"]), "owned publication count disagrees")
                if result["published"]:
                    published = result["publications"][0]["record"]
                    require(published["score"] == row["score"] and published["ua_score"] == row["ua_score"],
                            "owned publication disagrees with final checkpoint score")
                else:
                    require(not any(publication_prefix.parent.iterdir()), "no-owner run created publication files")
            if result["published"]:
                suffix = f"drop(source);\nsave(checkpoint,{owned_text});\nstats(checkpoint);\n"
                if args.reload_mode == "inline":
                    suffix += f"load(reloaded,{owned_text});\nstats(reloaded);\n"
                suffix += "quit;\n"
            else:
                suffix = "quit;\n"
            (root / "continuation.l3").write_text(suffix, encoding="utf-8")
            process.stdin.write(suffix.encode("utf-8"))
            process.stdin.flush()
            process.stdin.close()
        elif line.startswith("stats checkpoint ") or line.startswith("stats reloaded "):
            name = line.split()[1]
            require(name not in result["stats"], "duplicate stats row")
            result["stats"][name] = record(line)
        elif line.startswith("dropped source "):
            result["source_dropped_before_save"] = True

    try:
        with (root / "stdout.log").open("xb") as stdout, (root / "stderr.log").open("xb") as stderr:
            process = subprocess.Popen(argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                       stderr=stderr, preexec_fn=child_setup)
            result["native_processes"] = 1
            pending = bytearray()
            with selectors.DefaultSelector() as selector:
                selector.register(process.stdout, selectors.EVENT_READ)
                reading = True
                while reading:
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        raise TimeoutError("native output exceeded host timeout")
                    for key, _ in selector.select(min(remaining, 1.0)):
                        chunk = os.read(key.fd, 65536)
                        if not chunk:
                            reading = False
                            break
                        stdout.write(chunk)
                        stdout.flush()
                        pending.extend(chunk)
                        while b"\n" in pending:
                            line, _, pending = pending.partition(b"\n")
                            receive(line.decode("utf-8"))
                        require(len(pending) <= MIB, "native output line exceeds 1 MiB")
                if pending:
                    receive(pending.decode("utf-8"))
            usage = wait_child(process, deadline)
            process_finished = time.monotonic()
        require(process.returncode == 0, "native exit code " + str(process.returncode))
        diagnostics = (root / "stderr.log").read_text(encoding="utf-8", errors="replace")
        require(not diagnostics, "native diagnostics: " + diagnostics[:4096])
        require(result["report"] is not None, "checkpoint report missing")
        if result["published"]:
            require(result["source_dropped_before_save"], "SOURCE was not retired before export")
            require(owned.is_file() and owned.stat().st_size > 0, "owned PB missing or empty")
            result["artifact"] = {"path": str(owned), "bytes": owned.stat().st_size, "sha256": digest(owned)}
            if args.reload_mode == "separate":
                require(set(result["stats"]) == {"checkpoint"}, "primary child unexpectedly reloaded output")
                fresh_reload()
                require(digest(owned) == result["artifact"]["sha256"], "owned PB changed during fresh reload")
            require(set(result["stats"]) == {"checkpoint", "reloaded"}, "owned/reloaded stats missing")
            first, second = result["stats"]["checkpoint"], result["stats"]["reloaded"]
            for key in ("nodes", "edges", "mutations"):
                require(first.get(key) == second.get(key), "reload stats disagree: " + key)
            require(first.get("kind") == 3 and second.get("kind") == 0, "unexpected graph owner role")
            expected_records = (result["report"]["output_mutation_records"] if args.spr_optimizer == "productive"
                                else result["report"]["score"])
            require(first.get("mutations") == expected_records, "PB record count disagrees with assigned records")
            require(isinstance(first.get("nodes"), int) and first.get("edges", -2) + 1 == first["nodes"], "export is not TREE-shaped")
        else:
            require(not owned.exists() and not result["stats"] and not result["source_dropped_before_save"], "no-owner run created an artifact")
        result["pass"] = True
    except BaseException as failure:
        result["pass"] = False
        result["errors"].append(type(failure).__name__ + ": " + str(failure))
    finally:
        if process is not None:
            if process.returncode is None:
                try:
                    process.kill()
                except ProcessLookupError:
                    pass
                _, status, usage = os.wait4(process.pid, 0)
                process.returncode = os.waitstatus_to_exitcode(status)
                process_finished = time.monotonic()
            for stream in (process.stdin, process.stdout):
                if stream is not None:
                    try:
                        stream.close()
                    except OSError:
                        pass
        result["wall_seconds"] = (process_finished if process_finished is not None else time.monotonic()) - started
        result["exit_code"] = process.returncode if process is not None else None
        result["user_seconds"] = usage.ru_utime if usage is not None else None
        result["system_seconds"] = usage.ru_stime if usage is not None else None
        result["peak_rss_kib"] = (int(usage.ru_maxrss / 1024) if sys.platform == "darwin" else usage.ru_maxrss) if usage is not None else None
        result["finished_utc"] = datetime.now(timezone.utc).isoformat()
        try:
            result["input_sha256_after"] = digest(args.input)
            result["binary_sha256_after"] = digest(args.binary)
            require(result["input_sha256_after"] == input_hash, "input changed during measurement")
            require(result["binary_sha256_after"] == binary_hash, "binary changed during measurement")
        except (OSError, ValueError) as failure:
            result["pass"] = False
            result["errors"].append(str(failure))
        for observed in result["publications"]:
            if observed["artifact"] is None:
                continue
            try:
                began = time.monotonic()
                after = pin_publication(Path(observed["artifact"]["path"]), observed["record"]["bytes"])
                observed["artifact_after_drain"] = after
                observed["drain_recheck_seconds"] = time.monotonic() - began
                require(after == observed["artifact"], "publication PB changed before child drain")
            except (OSError, ValueError) as failure:
                result["pass"] = False
                result["errors"].append(str(failure))
        (root / "measurement.json").write_text(json.dumps(result, indent=2) + "\n")
    return result


def main(argv=None):
    args, defaults = arguments(argv)
    try:
        result = measure(args, defaults)
    except (OSError, ValueError) as failure:
        print("measurement failed: " + str(failure), file=sys.stderr)
        return 1
    summary = {key: result[key] for key in ("pass", "published", "wall_seconds", "peak_rss_kib", "errors")}
    summary["results_dir"] = str(args.results_dir)
    summary["score"] = result["report"]["score"] if result["report"] and result["report"]["score_known"] else None
    print(json.dumps(summary, sort_keys=True))
    return 0 if result["pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
