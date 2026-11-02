#!/usr/bin/env python3
"""Independent literal source/map-only CLI originals; not run by the author."""
import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

SEED = 1979
PREFIX = b"map-%-\x80\xff"
SUFFIXES = (b".sample-0.map", b".sample-1.map", b".sample-2.map", b".sample-3.map",
            b".sample-4.map", b".sample-5.map", b".sample-6.map", b".sample-7.map")
SENTINEL = b"held map sentinel\n"
DIAGNOSTIC = (b"ogi-phylo sampling session: cannot exclusively create sampling provenance map "
              b"(code 1, offset 0)\n")
ALLOWED = {((0, 1, 4), (0, 3)), ((0, 2, 4), (1, 4)), ((0, 3, 4), (2, 5))}


def varint(value):
    out = bytearray()
    while value >= 128:
        out.append((value & 127) | 128)
        value >>= 7
    out.append(value)
    return bytes(out)


def integer(field, value):
    return varint(field << 3) + varint(value)


def message(field, value):
    return varint((field << 3) | 2) + varint(len(value)) + value


def literal_source():
    """Three UA alternatives each take one unary path to the SAME leaf."""
    legacy_ids = (41, 107, 211, 307, 503)
    edges = ((0, 1), (0, 2), (0, 3), (1, 4), (2, 4), (3, 4))
    out = bytearray()
    for index, (parent, child) in enumerate(edges):
        edge = (integer(1, 7007 + 10 * index) + integer(2, legacy_ids[parent])
                + integer(3, 0) + integer(4, legacy_ids[child]))
        out.extend(message(1, edge))
    for index, legacy in enumerate(legacy_ids):
        node = integer(1, legacy)
        if index == 4:
            node += message(2, b"leaf")
        out.extend(message(2, node))
    out.extend(message(3, b"literal-ref") + message(4, b"A"))
    return bytes(out)


def metrics(raw):
    values = {}
    for line in raw.decode("ascii").splitlines():
        assert "\t" in line, line
        key, value = line.split("\t", 1)
        assert key not in values, key
        values[key] = value
    assert values.pop("metric") == "value"
    return values


def require(values, expected):
    for key, value in expected.items():
        assert int(values[key]) == value, (key, values.get(key), value)


def read_file(directory, name):
    with open(os.path.join(os.fsencode(directory), name), "rb") as stream:
        return stream.read()


def write_file(directory, name, data):
    with open(os.path.join(os.fsencode(directory), name), "xb") as stream:
        stream.write(data)


def decode_map(raw, logical_id):
    # Literal OGISMAP1 wire:4 header u64s +3 selected nodes +2 selected edges.
    assert len(raw) == 80 and raw[:8] == b"OGISMAP1", raw
    seed, actual_id, nodes, edges, n0, n1, n2, e0, e1 = struct.unpack("<9Q", raw[8:])
    assert (seed, actual_id, nodes, edges) == (SEED, logical_id, 3, 2)
    assert ((n0, n1, n2), (e0, e1)) in ALLOWED
    return raw


def command(ogi, source, storage, workers):
    return [os.fsencode(ogi), b"--format", b"native", b"--storage", storage.encode("ascii"),
            b"--genomes", b"shared", b"--workers", b"1", b"--memory-bytes", b"134217728",
            b"--sample-view", b"--sample-consume", b"--sample-trees", b"4", b"--sample-waves", b"2",
            b"--sample-seed", b"1979", b"--sample-start", b"0", b"--sample-workers", str(workers).encode("ascii"),
            b"--sample-export-workers", b"1", b"--sample-job-bytes", b"16777216",
            b"--sample-view-map-prefix", PREFIX, os.fsencode(source)]


def job_history(values, logical_id):
    p = f"sample_{logical_id}_"
    assert values[p + "status"] == "succeeded"
    require(values, {p + "wave": logical_id // 4, p + "slot": logical_id % 4,
                    p + "error_code": 0, p + "error_offset": 0,
                    p + "selected_nodes": 3, p + "selected_edges": 2,
                    p + "selected_mutations": 0, p + "selected_alleles": 0,
                    p + "validation_nodes": 3, p + "validation_edges": 2, p + "validation_leaves": 1,
                    p + "projection_validation_nodes": 3, p + "projection_validation_edges": 2,
                    p + "projection_validation_leaves": 1,
                    p + "consumer_nodes": 3, p + "consumer_edges": 2, p + "consumer_leaves": 1,
                    p + "payload_copied_bytes": 0, p + "materialization_selected_nodes": 0,
                    p + "materialization_selected_edges": 0, p + "materialization_payload_copied_bytes": 0,
                    p + "export_allocation_delta": 2, p + "export_tracked_copy_delta_bytes": 0})
    # The permanent joined kernel record predates this export interval.
    assert int(values[p + "allocation_count"]) == int(values[p + "kernel_allocation_count"]) + 2
    assert values[p + "tracked_copy_bytes"] == values[p + "kernel_tracked_copy_bytes"]
    assert values[p + "owned_live_bytes"] == values[p + "kernel_owned_live_bytes"]


def invoke(ogi, source, original, directory, storage, workers, collision):
    directory.mkdir()
    if collision:
        write_file(directory, PREFIX + SUFFIXES[2], SENTINEL)
    argv = command(ogi, source, storage, workers)
    result = subprocess.run(argv, cwd=directory, capture_output=True, timeout=60)
    assert result.returncode == (1 if collision else 0), (argv, result.returncode, result.stderr, result.stdout)
    assert result.stderr == (DIAGNOSTIC if collision else b""), result.stderr
    assert source.read_bytes() == original
    values = metrics(result.stdout)
    assert values["operation"] == "sampling_session"
    assert values["storage"] == storage and values["genomes"] == "shared"
    assert values["sampling_output_mode"] == "source_view"
    require(values, {"sampling_consumer_enabled": 1})
    reported = range(3) if collision else range(8)
    for logical_id in reported:
        job_history(values, logical_id)
    if collision:
        # Wave0 joined all4 kernels BEFORE serial map export stopped at slot2.
        require(values, {"session_wave_0_first_job": 0, "session_wave_0_job_count": 4,
                        "session_wave_0_completed": 1, "session_wave_0_error_code": 0,
                        "session_wave_0_error_offset": 0, "session_wave_0_submitted": 4,
                        "session_wave_0_succeeded": 4, "session_wave_0_failed": 0,
                        "session_wave_0_cancelled": 0, "session_wave_0_workers_requested": workers,
                        "session_wave_0_workers_used": workers, "sampling_export_failed": 1,
                        "sampling_export_failed_job": 2, "sample_2_export_error_code": 1,
                        "sample_2_export_error_offset": 0})
        assert "sample_3_status" not in values and "session_wave_1_completed" not in values
        assert "session_completed_waves" not in values and "sampling_view_maps_exported" not in values
        assert read_file(directory, PREFIX + SUFFIXES[2]) == SENTINEL
        ids = range(2)
        expected_names = {PREFIX + suffix for suffix in SUFFIXES[:3]}
    else:
        require(values, {"sampling_seed": SEED, "sampling_start": 0, "sampling_count": 8,
                        "sample_workers_requested": workers, "sample_workers_used": workers,
                        "sampling_submitted": 8, "sampling_succeeded": 8, "sampling_failed": 0,
                        "sampling_cancelled": 0, "baseline_nodes": 5, "baseline_edges": 6,
                        "baseline_leaves": 1, "sampling_exported_jobs": 0, "sampling_view_maps_exported": 8,
                        "session_width": 4, "session_waves": 2, "session_jobs": 8,
                        "session_attempted_waves": 2, "session_completed_waves": 2,
                        "session_evaluated_jobs": 8, "session_failed": 0, "session_cancelled": 0,
                        "session_source_preparations": 1, "session_executor_preparations": 1,
                        "session_job_journal_precedes_exports": 1})
        assert "sampling_export_failed" not in values
        ids = range(8)
        expected_names = {PREFIX + suffix for suffix in SUFFIXES}
    # Raw filenames bind high-bit/% bytes; exact directory equality excludes PBs.
    assert set(os.listdir(os.fsencode(directory))) == expected_names
    return {logical_id: decode_map(read_file(directory, PREFIX + SUFFIXES[logical_id]), logical_id)
            for logical_id in ids}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    args = parser.parse_args()
    ogi = args.ogi.resolve()
    calls = 0
    with tempfile.TemporaryDirectory(prefix="ogi-map-only-paths-") as temporary:
        directory = Path(temporary)
        source = directory / "literal-source.pb"
        original = literal_source()
        source.write_bytes(original)
        canonical = None
        for storage in ("chain", "cdra"):
            for workers in (1, 4):
                positive = invoke(ogi, source, original, directory / f"{storage}-{workers}-positive", storage, workers, False)
                calls += 1
                # Literal stored-selection tuples were checked before comparison.
                if canonical is None:
                    canonical = positive
                assert positive == canonical
                partial = invoke(ogi, source, original, directory / f"{storage}-{workers}-collision", storage, workers, True)
                calls += 1
                assert partial == {i: positive[i] for i in range(2)}
        assert source.read_bytes() == original and calls == 8
    print("map-only paths:8 CLI children; literal selections, raw filename bytes, joined collision prefix: PASS")


if __name__ == "__main__":
    main()
