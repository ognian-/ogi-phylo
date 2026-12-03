"""Larch3 subprocesses for private SPR jobs and checked TREE artifacts."""

from hashlib import file_digest
import json
import math
import os
from pathlib import Path
import signal
import subprocess
from time import monotonic_ns

from .geometry import contracted_profile


MIB = 1 << 20
GIB = 1 << 30
COMMON = {
    "storage": "chain", "memory-bytes": 512 * MIB, "aggregate-bytes": 8 * GIB,
    "merge-bytes": 2 * GIB, "controller-bytes": 512 * MIB,
    "working-bytes": 256 * MIB, "score-bytes": GIB, "output-bytes": 512 * MIB,
    "max-search-nodes": 200_000, "max-search-leaves": 100_000,
    "max-active-sites": 30_000, "max-node-site-work": 60_000_000_000,
    "fitch-genome-access": "stream-events", "fitch-emission": "journal",
    "max-fitch-journal-entries": 10_000_000,
}
CHART = {
    "controller-bytes": 2 * GIB, "fitch-genome-access": "stream-bulk",
    "max-node-site-work": 600_000_000_000, "chart-work": 150_000_000_000,
    "chart-combinations": 1_000_000, "chart-states": 1_000_000,
    "chart-patterns": 1_000_000, "chart-max-nodes": 120_000,
    "chart-max-edges": 240_000, "chart-relaxation": "off",
}
_SPR_LIMITS = {
    "spr-optimizer-passes", "spr-optimizer-commits", "spr-pairs", "spr-source-visits",
    "spr-progress-every",
    "spr-neutral-pulses", "spr-neutral-steps", "spr-neutral-pairs", "spr-publication-work",
    "spr-numeric-work", "spr-numeric-records", "spr-numeric-bytes", "max-node-site-work",
    "memory-bytes", "aggregate-bytes", "controller-bytes", "working-bytes", "score-bytes", "output-bytes",
}


def pin(path):
    path = Path(path).resolve(strict=True)
    with path.open("rb") as stream:
        digest = file_digest(stream, "sha256").hexdigest()
        size = os.fstat(stream.fileno()).st_size
    return {"path": str(path), "sha256": digest, "bytes": size}


def validate_pin(reference):
    checked = pin(reference["path"])
    if any(reference[key] != checked[key] for key in ("sha256", "bytes")):
        raise ValueError(f"artifact changed: {reference['path']}")
    return Path(checked["path"])


def quote(path):
    value = os.fspath(path)
    if any(c in value for c in ('"', '\\', '\r', '\n', '\x00')):
        raise ValueError("path contains an unsupported Larch3 quoting character")
    return f'"{value}"'


def fields(line):
    row = {}
    for token in line.split():
        if "=" not in token:
            continue
        key, value = token.split("=", 1)
        try:
            row[key] = int(value)
        except ValueError:
            row[key] = value
    return row


def tagged(output, tag):
    rows = [fields(line) for line in output.splitlines() if line.startswith(tag + " ")]
    return rows[-1] if rows else {}


def write(path, value):
    with Path(path).open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2, allow_nan=False)
        stream.write("\n")


def _run(binary, source, directory, *, cpus, seconds, commands, options, kind, output, memory_bytes=None):
    if (not math.isfinite(seconds) or seconds <= 0 or len(cpus) not in (1, 4) or
            len(set(cpus)) != len(cpus) or not set(cpus) <= os.sched_getaffinity(0)):
        raise ValueError("a private native job needs one or four assigned CPUs and a positive deadline")
    address_space = 24 * GIB if memory_bytes is None else memory_bytes
    if type(address_space) is not int or not 0 < address_space < (1 << 64) - 1:
        raise ValueError("native job address-space limit must be a positive finite byte count")
    binary, source = pin(binary), pin(source)
    path = Path(directory).resolve()
    path.mkdir(parents=True)
    program = path / "program.l3"
    with program.open("x", encoding="utf-8") as stream:
        stream.write("\n".join(commands) + "\n")
    options = COMMON | options | {"workers": len(cpus)}
    affinity = ",".join(map(str, cpus))
    command = ["/usr/bin/taskset", "-c", affinity, "/usr/bin/timeout", "--signal=TERM",
               "--kill-after=2s", f"{seconds:.6f}s", "/usr/bin/prlimit", f"--as={address_space}", "--",
               binary["path"], "--script-mode", "submission", "--script", str(program)]
    for key, value in options.items():
        command.extend((f"--{key}", str(value)))
    plan = path / "PLAN.json"
    write(plan, {"kind": kind, "binary": binary, "source": source, "program": pin(program),
                 "native_options": options, "argv": command, "cpus": cpus, "host_seconds": seconds,
                 "host_memory_bytes": address_space})
    started = monotonic_ns()
    stdout, stderr = path / "stdout", path / "stderr"
    with stdout.open("xb") as out, stderr.open("xb") as err:
        child = subprocess.Popen(command, cwd=path, stdout=out, stderr=err, start_new_session=True)
        try:
            _, result, usage = os.wait4(child.pid, 0)
        except BaseException:
            try:
                os.killpg(child.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            _, result, _ = os.wait4(child.pid, 0)
            child.returncode = os.waitstatus_to_exitcode(result)
            raise
        child.returncode = os.waitstatus_to_exitcode(result)
    ended = monotonic_ns()
    out = path / output
    if child.returncode == 0 and out.is_file():
        status = "complete"
    elif child.returncode in (124, 137, -signal.SIGKILL, -signal.SIGTERM):
        status = "censored"
    else:
        status = "failed"
    process = {"returncode": child.returncode, "start_monotonic_ns": started, "end_monotonic_ns": ended,
               "wall_s": (ended - started) / 1e9, "user_s": usage.ru_utime, "system_s": usage.ru_stime,
               "peak_rss_kib": usage.ru_maxrss}
    return ({"kind": kind, "status": status, "plan": pin(plan), "process": process, "stdout": pin(stdout),
             "stderr": pin(stderr), "witness": pin(out) if status == "complete" else None, "score": None},
            stdout.read_text(errors="replace"))


def _score(total, ua):
    if type(total) is not int or type(ua) is not int or not 0 <= ua <= total:
        raise ValueError("native report lacks a legal checked TOTAL and actual UA")
    return {"TOTAL": total, "actual_UA": ua}


def _save_result(directory, result):
    write(Path(directory) / "RESULT.json", result)
    return {**result, "receipt": pin(Path(directory) / "RESULT.json")}


def search(binary, tree, directory, *, cpus, seed, seconds, radius=2, max_radius=16, min_radius=0,
           source_batch=512, tail=9, limits=None, memory_bytes=None):
    """Return a checked owned endpoint, including when native search hit a soft cap."""
    if (not math.isfinite(seconds) or not math.isfinite(tail) or seconds <= 0 or tail <= 0 or
            not 0 <= min_radius <= radius <= max_radius or radius < 1 or source_batch < 1):
        raise ValueError("invalid private SPR geometry or deadline")
    tree = Path(tree).resolve(strict=True)
    millis = max(1, round(1000 * seconds))
    options = {
        "spr-engine": "grammar", "spr-optimizer-passes": 16, "spr-optimizer-commits": 256,
        "spr-optimizer-time-ms": millis, "spr-source-batch": source_batch, "spr-source-visits": 1_000_000,
        "spr-pairs": 1_000_000_000, "spr-numeric-work": 1_000_000_000_000,
        "spr-publication-work": 1_000_000_000_000, "spr-max-radius": max_radius,
        "spr-neutral-pulses": 4, "spr-neutral-steps": 64, "spr-neutral-pairs": 100_000_000,
        "spr-neutral-seed": seed, "spr-neutral-cohort-reuse": "on", "spr-wide-regions": "on",
        "spr-ancestor-targets": "on", "spr-new-graft-tail": "on", "spr-optimizer-baseline": "events",
        "spr-optimizer-neighborhood": "changed", "spr-normalize-zero": "on",
    }
    if limits is not None:
        for key, value in limits.items():
            smallest = 0 if key == "spr-neutral-pulses" else 1
            if key not in _SPR_LIMITS or type(value) is not int or not smallest <= value < (1 << 64) - 1:
                raise ValueError(f"invalid finite SPR limit {key!r}")
        options.update(limits)
    if min_radius:
        options["spr-min-radius"] = min_radius
    pairs, commits = options["spr-pairs"], options["spr-optimizer-commits"]
    commands = [f"load(input,{quote(tree)});", f"spr_checkpoint(owner,input,scan({radius},{pairs},256,1),"
                f"retain({commits},0,{millis}));", 'save(owner,"witness.pb");']
    result, output = _run(binary, tree, directory, cpus=cpus, seconds=seconds + tail, commands=commands,
                          options=options, kind="spr", output="witness.pb", memory_bytes=memory_bytes)
    row = tagged(output, "spr_checkpoint owner")
    result["optimizer"] = row
    if result["status"] == "complete":
        if (row.get("published") == row.get("verified") == row.get("score_known") == 1 and
                row.get("score") == row.get("verified_score") and row.get("ua_score") == row.get("verified_ua_score") and
                (not min_radius or row.get("optimizer_min_radius") == min_radius)):
            result["score"] = _score(row.get("score"), row.get("ua_score"))
        else:
            result.update(status="unverified", witness=None)
    return _save_result(directory, result)


def verify(binary, tree, directory, *, cpus, seconds, memory_bytes=None, aggregate_bytes=None):
    """Reassign and verify a single TREE, returning its checked assigned output."""
    tree = Path(tree).resolve(strict=True)
    commands = [f"load(input,{quote(tree)});", "fitch(checked,input);", 'save(checked_0,"witness.pb");']
    options = {"fitch-genome-access": "stream-bulk", "max-node-site-work": 600_000_000_000}
    if aggregate_bytes is not None:
        if type(aggregate_bytes) is not int or not 0 < aggregate_bytes < (1 << 64) - 1:
            raise ValueError("verification aggregate limit must be a positive finite byte count")
        options["aggregate-bytes"] = aggregate_bytes
    result, output = _run(binary, tree, directory, cpus=cpus, seconds=seconds, commands=commands,
                          options=options, kind="verify", output="witness.pb", memory_bytes=memory_bytes)
    row = tagged(output, "fitch_job checked_0")
    result["assignment"] = row
    if result["status"] == "complete":
        if (row.get("status") == 2 and row.get("score") == row.get("validation_score") and
                row.get("ua_score") == row.get("validation_ua_score")):
            result["score"] = _score(row.get("score"), row.get("ua_score"))
        else:
            result.update(status="unverified", witness=None)
    return _save_result(directory, result)


def draw_checked(binary, source, directory, *, cpus, seconds, seed, domain, memory_bytes):
    """Draw from an immutable Source in a cancellable private process."""
    if domain not in ('minimum', 'all') or not 0 <= seed < 1 << 64:
        raise ValueError('unsupported private sampling request')
    sampler, label = ('sample_min_many', 'sample_min_job') if domain == 'minimum' else ('sample_batch', 'sample_job')
    commands = [f'load(family,{quote(source)});', f'{sampler}(draw,family,{seed},0,1);',
                'fitch(checked,draw_0);', 'save(checked_0,"witness.pb");']
    allowance = memory_bytes - 48 * MIB
    options = {'aggregate-bytes': allowance, 'memory-bytes': min(512 * MIB, allowance // 7),
               'controller-bytes': min(512 * MIB, allowance // 6),
               'output-bytes': min(512 * MIB, allowance // 6), 'score-bytes': min(GIB, allowance // 4),
               'working-bytes': min(256 * MIB, allowance // 8), 'fitch-genome-access': 'stream-bulk',
               'max-node-site-work': 600_000_000_000}
    result, output = _run(binary, source, directory, cpus=cpus, seconds=seconds, commands=commands,
                          options=options, kind='private_source_draw', output='witness.pb', memory_bytes=memory_bytes)
    sample = tagged(output, f'{label} draw_0')
    assignment = tagged(output, 'fitch_job checked_0')
    loaded = tagged(output, 'loaded family')
    summary = tagged(output, f'{sampler} draw')
    result.update(selection=sample, assignment=assignment)
    if result['status'] == 'complete':
        if (sample.get('status') == assignment.get('status') == 2 and sample.get('validation_leaves', 0) > 0
                and summary.get('source') == loaded.get('handle') and summary.get('published') == 1
                and sample.get('handle') == assignment.get('source')
                and assignment.get('score') == assignment.get('validation_score')
                and assignment.get('ua_score') == assignment.get('validation_ua_score')):
            result['score'] = _score(assignment['score'], assignment['ua_score'])
        else:
            result.update(status='unverified', witness=None)
    return _save_result(directory, result)


def cold_chart(binary, source, directory, *, cpus, seconds):
    """Independent cold exact comparison for the same saved Source."""
    source = Path(source).resolve(strict=True)
    commands = [f"load(family,{quote(source)});", "chart_free(best,family);", 'save(best,"witness.pb");',
                "validate(best);"]
    result, output = _run(binary, source, directory, cpus=cpus, seconds=seconds, commands=commands,
                          options=CHART, kind="cold_chart", output="witness.pb")
    row = tagged(output, "chart_free best")
    result["chart"] = row
    flags = ("exact", "chart_completed", "chart_optimal", "terminal", "source_verified",
             "native_witness_available", "reassigned", "verified", "published", "whole_total_available")
    result["exact"] = (result["status"] == "complete" and row.get("outcome") == "exact_witness" and
                       all(row.get(key) == 1 for key in flags) and row.get("stop") == "none" and
                       row.get("materialization_stop") == "none" and row.get("total") == row.get("chart_score"))
    if result["exact"]:
        result["score"] = _score(row.get("total"), row.get("actual_ua"))
    return _save_result(directory, result)
