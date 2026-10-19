#!/usr/bin/env python3
"""Actual sample/map equality across persistent and fresh lifetimes."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_sampling_session import (check_observation, command_for, digest_signature,
                                        observation, prove_tiny)
from test_sampling_campaign import metrics, native_fixture, read_map


def recipe(genomes="shared", start=0):
    return {"waves": 4, "width": 4, "count": 16, "start": start, "seed": 1979, "genomes": genomes,
            "job_bytes": 16 << 20, "aggregate_bytes": 128 << 20}


class SamplingSessionCampaign(unittest.TestCase):
    def invoke(self, command, ok=True):
        process = subprocess.run(command, capture_output=True, text=True, timeout=45)
        self.assertEqual(process.returncode == 0, ok, process.stderr)
        return process

    def test_actual_samples_match_fresh_batches_and_independent_source(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-session-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"
                original = native_fixture(reordered)[0]
                source.write_bytes(original)
                canonical = None
                for storage in ("chain", "cdra"):
                    for genomes in ("copied", "shared"):
                        for workers in (1, 4):
                            config = {"mode": "session", "storage": storage, "workers": workers}
                            run = recipe(genomes, start=13)
                            prefix = directory / f"session-{reordered}-{storage}-{genomes}-{workers}"
                            process = self.invoke(command_for(OPTIONS.ogi, source, config, run, prefix))
                            values = metrics(process.stdout)
                            # The production helper additionally validates native
                            # wait4 records. Unit invocations supply finite dummy
                            # measurements only for that separate shape check.
                            record = {"returncode": 0, "timed_out": False, "stdout": process.stdout,
                                "metrics": values, "native_measurements": {"process_wall_seconds": "0", "user_seconds": "0",
                                                                         "system_seconds": "0", "peak_rss_kib": "0"}}
                            signature = check_observation([record], config, run, {"nodes": 9, "edges": 13, "leaves": 3}, exported=True)
                            actual = []
                            for logical in range(13, 29):
                                candidate, mapping = Path(f"{prefix}.sample-{logical}.pb"), Path(f"{prefix}.sample-{logical}.map")
                                prove_tiny(source, candidate, mapping, 1979, logical)
                                actual.append((candidate.read_bytes(), mapping.read_bytes()))
                                if canonical is None:
                                    checked = self.invoke([str(OPTIONS.verifier), "--source", str(source), "--candidate", str(candidate),
                                        "--map", str(mapping), "--seed", "1979", "--id", str(logical)])
                                    self.assertEqual(metrics(checked.stdout)["verified"], "exact")
                            if canonical is None:
                                canonical = actual
                            self.assertEqual(actual, canonical)
                            fresh = {**config, "mode": "fresh_batches"}
                            fresh_prefix = directory / f"fresh-{reordered}-{storage}-{genomes}-{workers}"
                            fresh_records = []
                            for wave in range(4):
                                child = self.invoke(command_for(OPTIONS.ogi, source, fresh, run, fresh_prefix, wave))
                                fresh_records.append({**record, "stdout": child.stdout, "metrics": metrics(child.stdout)})
                            self.assertEqual(check_observation(fresh_records, fresh, run, {"nodes": 9, "edges": 13, "leaves": 3}, exported=True), signature)
                            for logical, pair in zip(range(13, 29), actual):
                                self.assertEqual((Path(f"{fresh_prefix}.sample-{logical}.pb").read_bytes(),
                                                  Path(f"{fresh_prefix}.sample-{logical}.map").read_bytes()), pair)
                            # Every old proof survives a rejected exclusive rerun.
                            self.invoke(command_for(OPTIONS.ogi, source, config, run, prefix), False)
                            self.assertEqual([(Path(f"{prefix}.sample-{i}.pb").read_bytes(), Path(f"{prefix}.sample-{i}.map").read_bytes())
                                              for i in range(13, 29)], actual)
                            self.assertEqual(source.read_bytes(), original)
                            self.assertEqual(len(digest_signature(signature)), 64)
                # A valid source map paired with the wrong seed is rejected by
                # the independent tiny choice check, not just by a fingerprint.
                good_map = Path(f"{prefix}.sample-13.map")
                damaged = directory / f"wrong-id-{reordered}.map"
                data = bytearray(good_map.read_bytes())
                struct.pack_into("<Q", data, 16, 14)
                damaged.write_bytes(data)
                with self.assertRaises((AssertionError, ValueError)):
                    prove_tiny(source, Path(f"{prefix}.sample-13.pb"), damaged, 1979, 13)

    def test_shape_range_and_preflight_rejection(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-session-invalid-") as temporary:
            directory = Path(temporary)
            missing = directory / "must-not-be-opened.pb"
            for number, extra in enumerate((
                    ["--sample-waves", "0"], ["--sample-waves", "65"],
                    ["--sample-waves", "2", "--sample-trees", "0"],
                    ["--sample-waves", "2", "--sample-trees", "65"],
                    ["--sample-waves", "4", "--sample-trees", "4", "--sample-start", str((1 << 64) - 15)],
                    ["--sample-waves", "1", "--sample-trees", "1", "--sample-workers", "0"],
                    ["--sample-waves", "1", "--sample-trees", "1", "--sample-job-bytes", "0"],
                    ["--sample-waves", "2", "--sample-trees", "1", "--dump"])):
                prefix = directory / f"rejected-{number}"
                rejected = self.invoke([str(OPTIONS.ogi), "--format", "native", *extra,
                    "--sample-save-prefix", str(prefix), str(missing)], False)
                self.assertNotIn("cannot open input", rejected.stderr)
                self.assertFalse(list(directory.glob(prefix.name + ".*")))
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            prefix = directory / "short-quota"
            bad = recipe(); bad["job_bytes"] = 1
            self.invoke(command_for(OPTIONS.ogi, source, {"mode": "session", "storage": "chain", "workers": 4}, bad, prefix), False)
            self.assertFalse(list(directory.glob(prefix.name + ".*")))


class SamplingSessionEvidence(unittest.TestCase):
    def test_sequential_resource_envelopes_are_not_summed(self):
        common = {key: "10" for key in ("total_seconds", "input_seconds", "load_seconds", "sampling_source_prepare_seconds",
            "sampling_executor_prepare_seconds", "sampling_batch_seconds", "sampling_dispatch_seconds", "export_seconds", "allocation_count",
            "tracked_copy_bytes", "source_payload_copied_bytes", "planned_bytes", "reserved_bytes", "metadata_bytes", "nodes", "edges", "leaves",
            "owned_live_bytes", "owned_peak_upper_bound_bytes", "scratch_peak_upper_bound_bytes", "aggregate_reserved_bytes", "virtual_arena_bytes", "index_bytes")}
        records = [{"metrics": {**common, "owned_live_bytes": str(10 + wave)}, "native_measurements": {
            "process_wall_seconds": "11", "user_seconds": "8", "system_seconds": "1", "peak_rss_kib": str(20 + wave)}} for wave in range(4)]
        actual = observation(records, {"mode": "fresh_batches"}, recipe())
        self.assertEqual((actual["native_children"], actual["produced_jobs"]), (4, 16))
        self.assertEqual((actual["total_seconds"], actual["process_wall_seconds"], actual["tracked_copy_bytes"]), (40, 44, 40))
        self.assertEqual((actual["owned_live_bytes"], actual["virtual_arena_bytes"], actual["index_bytes"], actual["peak_rss_kib"]), (13, 10, 10, 23))
        self.assertEqual((actual["acquired_virtual_arena_bytes"], actual["acquired_index_bytes"]), (40, 40))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
