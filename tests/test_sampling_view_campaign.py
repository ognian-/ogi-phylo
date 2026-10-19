#!/usr/bin/env python3
"""Complete sampled-view provenance and explicit materialization evidence."""
import argparse
import copy
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_sampling_view import MODES, artifacts_for, check_observation, command_for, observation
from benchmark_sampling_session import prove_tiny
from test_sampling_campaign import metrics, native_fixture


def recipe(genomes="shared", start=13):
    return {"waves": 4, "width": 4, "count": 16, "start": start, "seed": 1979, "genomes": genomes,
            "job_bytes": 16 << 20, "aggregate_bytes": 128 << 20}


def record(process, command):
    return {"command": list(map(str, command)), "returncode": process.returncode, "timed_out": False,
        "stdout": process.stdout, "stderr": process.stderr, "metrics": metrics(process.stdout),
        # Unit subprocesses are not wait4 acquisitions. These finite dummy
        # fields exercise the independent native-record SHAPE check only.
        "native_measurements": {"process_wall_seconds": "0", "user_seconds": "0", "system_seconds": "0", "peak_rss_kib": "0"}}


class SamplingViewCampaign(unittest.TestCase):
    def invoke(self, command, ok=True):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=45)
        self.assertEqual(result.returncode == 0, ok, result.stderr)
        return result

    def test_exact_views_materialization_consumer_and_modes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-view-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"
                source.write_bytes(native_fixture(reordered)[0])
                source_before = source.read_bytes()
                canonical, expected_science, expected_consumer = None, None, None
                source_binding = {"nodes": 9, "edges": 13, "leaves": 3}
                for storage in ("chain", "cdra"):
                    for genomes in ("shared", "copied"):
                        for workers in (1, 4):
                            for mode in MODES:
                                config = {"mode": mode, "storage": storage, "workers": workers}
                                run = recipe(genomes)
                                prefix = directory / f"{reordered}-{storage}-{genomes}-{workers}-{mode}"
                                command = command_for(OPTIONS.ogi, source, config, run, prefix)
                                packet = record(self.invoke(command), command)
                                science, consumer = check_observation(packet, config, run, source_binding, exported=True)
                                if canonical is None:
                                    canonical = {}
                                    genome_entries = {}
                                    for logical in range(run["start"], run["start"] + run["count"]):
                                        candidate, mapping = Path(f"{prefix}.sample-{logical}.pb"), Path(f"{prefix}.sample-{logical}.map")
                                        checked = self.invoke([OPTIONS.verifier, "--source", source, "--candidate", candidate, "--map", mapping,
                                            "--seed", str(run["seed"]), "--id", str(logical), "--memory-bytes", str(run["aggregate_bytes"])])
                                        verified = metrics(checked.stdout)
                                        self.assertEqual(verified["verified"], "exact")
                                        genome_entries[str(logical)] = int(verified["genome_entries"])
                                        canonical[logical] = (candidate.read_bytes(), mapping.read_bytes(), candidate)
                                    source_binding["genome_entries"] = genome_entries
                                    expected_science, expected_consumer = science, consumer
                                    check_observation(packet, config, run, source_binding, exported=True)
                                self.assertEqual(science, expected_science)
                                self.assertEqual(consumer, expected_consumer)
                                for logical, kind, artifact in artifacts_for(prefix, config, run):
                                    expected = canonical[logical][0 if kind == "native" else 1]
                                    self.assertEqual(artifact.read_bytes(), expected)
                                    if kind != "native":
                                        actual_candidate = Path(f"{prefix}.sample-{logical}.pb") if mode != "source_view" else canonical[logical][2]
                                        prove_tiny(source, actual_candidate, artifact, run["seed"], logical)
                                expected_paths = {p for _, _, p in artifacts_for(prefix, config, run)}
                                self.assertEqual(set(prefix.parent.glob(prefix.name + ".*")), expected_paths)
                                self.assertEqual(source.read_bytes(), source_before)
                                if mode != "owned":
                                    self.assertEqual(packet["metrics"]["sample_13_payload_copied_bytes"], "0")
                                if mode == "source_view":
                                    self.assertFalse(list(prefix.parent.glob(prefix.name + ".sample-*.pb")))

    def test_no_export_and_corrupt_evidence_rejected(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-view-evidence-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            run = recipe()
            binding = {"nodes": 9, "edges": 13, "leaves": 3}
            for mode in MODES:
                config = {"mode": mode, "storage": "chain", "workers": 4}
                command = command_for(OPTIONS.ogi, source, config, run)
                packet = record(self.invoke(command), command)
                check_observation(packet, config, run, binding)
                self.assertEqual(packet["metrics"]["sampling_exported_jobs"], "0")
                self.assertEqual(packet["metrics"]["sampling_view_maps_exported"], "0")
                observed = observation(packet, config, run)
                self.assertEqual(observed["native_children"], 1)
                self.assertEqual(observed["produced_jobs"], 16)
                changes = [("sampling_output_mode", "not_the_requested_mode"), ("sampling_consumer_enabled", "0"),
                    ("sample_17_slot", "1"), ("sample_13_consumer_nodes", "0"), ("session_slot_0_tracked_copy_bytes", "0"),
                    ("acquired_virtual_arena_bytes", "1"), ("sampling_exported_jobs", "16"),
                    ("sample_13_consumer_seconds", "nan"), ("session_wave_0_retirement_seconds", "1")]
                if mode != "owned":
                    changes += [("sample_13_payload_copied_bytes", "1"), ("sample_13_view_planned_bytes", "1"),
                                ("sample_13_projection_validation_nodes", "0")]
                if mode == "source_view":
                    changes += [("sample_13_materialization_selected_nodes", "1")]
                for key, value in changes:
                    bad = copy.deepcopy(packet)
                    if bad["metrics"].get(key) == value:
                        value = str(int(value) + 1)
                    bad["metrics"][key] = value
                    bad["stdout"] = "".join(f"{k}\t{v}\n" for k, v in bad["metrics"].items())
                    with self.assertRaises((ValueError, KeyError), msg=key):
                        check_observation(bad, config, run, binding)

    def test_bad_modes_fail_before_loading_and_no_partial_exports(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-view-invalid-") as temporary:
            directory = Path(temporary)
            missing = directory / "must-not-be-opened.pb"
            prefix = directory / "forbidden"
            for extra in (["--sample-materialize"], ["--sample-view-map-prefix", str(prefix)],
                    ["--sample-view", "--dump"], ["--sample-view", "--sample-save-prefix", str(prefix)],
                    ["--sample-view", "--sample-waves", "0"],
                    ["--sample-view", "--sample-trees", "4", "--sample-waves", "4", "--sample-start", str((1 << 64) - 15)],
                    ["--sample-view", "--sample-job-bytes", "0"], ["--sample-view", "--sample-workers", "0"]):
                failed = self.invoke([OPTIONS.ogi, "--format", "native", *extra, missing], False)
                self.assertNotIn("cannot open input", failed.stderr)
                self.assertFalse(list(directory.glob(prefix.name + ".*")))
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            for mode in ("source_view", "view_materialized"):
                bad = recipe(); bad["job_bytes"] = 1
                output = directory / ("short-" + mode)
                self.invoke(command_for(OPTIONS.ogi, source, {"mode": mode, "storage": "chain", "workers": 4}, bad, output), False)
                self.assertFalse(list(directory.glob(output.name + ".*")))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
