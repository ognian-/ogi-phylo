#!/usr/bin/env python3
"""Direct view exports: exact native/map bytes, ownership and honest metrics."""
import argparse
import copy
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_sampling_export import MODES, artifacts_for, audit_artifacts, check_observation, command_for, observation
from benchmark_sampling_session import prove_tiny
from test_sampling_campaign import metrics, native_fixture


def recipe(genomes="shared", start=13):
    return {"waves": 4, "width": 4, "count": 16, "start": start, "seed": 1979, "genomes": genomes,
        "job_bytes": 16 << 20, "aggregate_bytes": 128 << 20}


def record(process, command):
    return {"command": list(map(str, command)), "returncode": process.returncode, "timed_out": False,
        "stdout": process.stdout, "stderr": process.stderr, "metrics": metrics(process.stdout),
        # These dummy finite values exercise native measurement SHAPE only;
        # subprocess fixtures are never claimed to be wait4 acquisitions.
        "native_measurements": {"process_wall_seconds": "0", "user_seconds": "0", "system_seconds": "0", "peak_rss_kib": "0"}}


class SamplingExportCampaign(unittest.TestCase):
    def invoke(self, command, ok=True):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode == 0, ok, result.stderr)
        return result

    def test_all_modes_exact_native_maps_and_complete_consumer(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-export-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"
                source.write_bytes(native_fixture(reordered)[0])
                source_before = source.read_bytes()
                canonical = expected_science = expected_consumer = None
                binding = {"source": {"path": str(source)}, "nodes": 9, "edges": 13, "leaves": 3}
                for storage in ("chain", "cdra"):
                    for genomes in ("shared", "copied"):
                        for workers in (1, 4):
                            for mode in MODES:
                                run = recipe(genomes)
                                config = {"mode": mode, "storage": storage, "workers": workers}
                                prefix = directory / f"{reordered}-{storage}-{genomes}-{workers}-{mode}"
                                command = command_for(OPTIONS.ogi, source, config, run, prefix)
                                packet = record(self.invoke(command), command)
                                science, consumer = check_observation(packet, config, run, binding)
                                if canonical is None:
                                    canonical, samples, genome_entries = {}, [], {}
                                    from benchmark_spr import identity
                                    for logical in range(run["start"], run["start"] + run["count"]):
                                        native, mapping = Path(f"{prefix}.sample-{logical}.pb"), Path(f"{prefix}.sample-{logical}.map")
                                        checked = self.invoke([OPTIONS.verifier, "--source", source, "--candidate", native, "--map", mapping,
                                            "--seed", str(run["seed"]), "--id", str(logical), "--memory-bytes", str(run["aggregate_bytes"])])
                                        verified = metrics(checked.stdout)
                                        self.assertEqual(verified["verified"], "exact")
                                        genome_entries[str(logical)] = int(verified["genome_entries"])
                                        canonical[logical] = (native.read_bytes(), mapping.read_bytes())
                                        samples.append({"logical_id": logical, "native": identity(native), "map": identity(mapping)})
                                    binding.update(genome_entries=genome_entries, samples=samples)
                                    expected_science, expected_consumer = science, consumer
                                self.assertEqual(science, expected_science)
                                self.assertEqual(consumer, expected_consumer)
                                check_observation(packet, config, run, binding)
                                artifacts = audit_artifacts(prefix, config, run, binding, tiny=True)
                                self.assertEqual(len(artifacts), 32)
                                for logical, kind, path in artifacts_for(prefix, config, run):
                                    self.assertEqual(path.read_bytes(), canonical[logical][kind == "map"])
                                values = packet["metrics"]
                                self.assertEqual(int(values["sampling_native_export_bytes"]), sum(s["native"]["bytes"] for s in binding["samples"]))
                                self.assertEqual(int(values["sampling_map_export_bytes"]), sum(s["map"]["bytes"] for s in binding["samples"]))
                                if mode != "owned":
                                    self.assertEqual(values["sample_13_payload_copied_bytes"], "0")
                                if mode == "source_view":
                                    self.assertEqual(values["sample_13_materialization_selected_nodes"], "0")
                                    self.assertEqual(values["sample_13_materialized_graph_planned_bytes"], "0")
                                self.assertEqual(source.read_bytes(), source_before)
                                observed = observation(packet, config, run)
                                self.assertEqual(observed["native_children"], 1)
                                self.assertEqual(observed["sampling_native_exported_jobs"], 16)

    def test_metrics_corruption_and_actual_bytes_are_rejected(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-export-audit-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            run = recipe()
            binding = {"source": {"path": str(source)}, "nodes": 9, "edges": 13, "leaves": 3}
            for mode in MODES:
                config = {"mode": mode, "storage": "chain", "workers": 4}
                prefix = directory / mode
                command = command_for(OPTIONS.ogi, source, config, run, prefix)
                packet = record(self.invoke(command), command)
                check_observation(packet, config, run, binding)
                changes = [("sampling_native_exported_jobs", "0"), ("sampling_exported_jobs", "0"),
                    ("sample_13_export_complete", "0"), ("sample_13_native_export_complete", "0"),
                    ("sample_13_map_export_complete", "0"),
                    ("sampling_view_maps_exported", "16"), ("sampling_native_export_bytes", "0"), ("sampling_map_export_bytes", "0"),
                    ("sample_13_native_export_nodes", "0"), ("sample_13_native_export_encoded_bytes", "0"),
                    ("sample_13_native_export_bytes_written", "0"), ("sample_13_native_export_write_calls", "0"),
                    ("sample_13_native_export_buffer_bytes", "1"), ("sample_13_native_export_scratch_charge_bytes", "1"),
                    ("sample_13_native_export_allocations", "2"), ("sample_13_native_export_tracked_copy_bytes", "1"),
                    ("sample_13_map_export_encoded_bytes", "1"), ("sample_13_map_export_encoded_bytes", "-1"),
                    ("sample_13_map_export_bytes_written", "1"), ("sample_13_map_export_write_calls", "0"),
                    ("sample_13_map_export_buffer_bytes", "1"), ("sample_13_map_export_scratch_charge_bytes", "1"),
                    ("sample_13_map_export_allocations", "2"), ("sample_13_map_export_tracked_copy_bytes", "1"),
                    ("sample_13_native_export_seconds", "nan"), ("sample_13_map_export_seconds", "-1"),
                    ("sample_13_export_seconds", "0"), ("native_export_seconds", "12345"),
                    ("map_export_seconds", "12345"), ("sample_17_slot", "1")]
                for key, value in changes:
                    bad = copy.deepcopy(packet)
                    if bad["metrics"].get(key) == value:
                        value = str(int(value) + 1)
                    bad["metrics"][key] = value
                    bad["stdout"] = "".join(f"{k}\t{v}\n" for k, v in bad["metrics"].items())
                    with self.assertRaises((ValueError, KeyError), msg=key):
                        check_observation(bad, config, run, binding)
                bad = copy.deepcopy(packet)
                del bad["metrics"]["sample_13_map_export_encoded_bytes"]
                bad["stdout"] = "".join(f"{k}\t{v}\n" for k, v in bad["metrics"].items())
                with self.assertRaises((ValueError, KeyError), msg="missing map encoded_bytes"):
                    check_observation(bad, config, run, binding)
            # The file audit compares actual bytes independently of CLI metrics.
            from benchmark_spr import identity
            first = directory / "owned"
            binding["samples"] = [{"native": identity(Path(f"{first}.sample-{i}.pb")), "map": identity(Path(f"{first}.sample-{i}.map"))}
                for i in range(run["start"], run["start"] + run["count"])]
            config = {"mode": "source_view", "storage": "chain", "workers": 4}
            prefix = directory / "source_view"
            path = Path(f"{prefix}.sample-13.pb")
            before = path.read_bytes()
            path.write_bytes(before[:-1] + bytes([before[-1] ^ 1]))
            with self.assertRaises(ValueError):
                audit_artifacts(prefix, config, run, binding)

    def test_explicit_mode_errors_quota_and_existing_files(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-export-invalid-") as temporary:
            directory = Path(temporary)
            missing = directory / "must-not-be-opened.pb"
            prefix = directory / "forbidden"
            for extra in (["--sample-view-save-prefix", str(prefix)],
                    ["--sample-view", "--sample-materialize", "--sample-view-save-prefix", str(prefix)],
                    ["--sample-view", "--sample-view-save-prefix", str(prefix), "--sample-save-prefix", str(prefix)],
                    ["--sample-view", "--sample-view-save-prefix", str(prefix), "--dump"],
                    ["--sample-view", "--sample-save-prefix", str(prefix)]):
                failed = self.invoke([OPTIONS.ogi, "--format", "native", *extra, missing], False)
                self.assertNotIn("cannot open input", failed.stderr)
                self.assertFalse(list(directory.glob(prefix.name + ".*")))
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            config = {"mode": "source_view", "storage": "chain", "workers": 4}
            run = recipe()
            no_export = command_for(OPTIONS.ogi, source, config, run)
            check_observation(record(self.invoke(no_export), no_export), config, run, {"nodes": 9, "edges": 13, "leaves": 3}, exported=False)
            short = recipe(); short["job_bytes"] = 1
            self.invoke(command_for(OPTIONS.ogi, source, config, short, prefix), False)
            self.assertFalse(list(directory.glob(prefix.name + ".*")))
            existing = Path(f"{prefix}.sample-{run['start']}.pb")
            existing.write_bytes(b"existing output must survive")
            failed = self.invoke(command_for(OPTIONS.ogi, source, config, run, prefix), False)
            self.assertEqual(existing.read_bytes(), b"existing output must survive")
            self.assertFalse(Path(f"{prefix}.sample-{run['start']}.map").exists())
            partial = metrics(failed.stdout)
            p = f"sample_{run['start']}_"
            self.assertEqual(partial["sampling_export_failed"], "1")
            self.assertEqual(int(partial["sampling_export_failed_job"]), run["start"])
            self.assertEqual(partial[p + "export_complete"], "0")
            self.assertEqual(partial[p + "native_export_complete"], "0")
            self.assertEqual(partial[p + "map_export_complete"], "0")
            self.assertEqual(partial[p + "native_export_bytes_written"], "0")
            self.assertEqual(partial[p + "native_export_encoded_bytes"], "0")
            self.assertEqual(partial[p + "native_export_buffer_bytes"], "65536")
            self.assertEqual(partial[p + "native_export_scratch_charge_bytes"], "65552")
            self.assertEqual(partial[p + "map_export_bytes_written"], "0")
            self.assertGreater(float(partial[p + "export_seconds"]), 0)
            self.assertGreater(int(partial[p + "export_error_code"]), 0)
            self.assertIn(p + "export_error_offset", partial)
            self.assertGreater(int(partial[p + "export_allocation_delta"]), 0)

            # A completed native file is deliberately retained if its paired
            # map cannot be created. Test both the persistent view session and
            # the existing ordinary (non-session) owned path.
            for ordinary in (False, True):
                target = directory / ("blocked-owned-map" if ordinary else "blocked-view-map")
                mapping = Path(f"{target}.sample-{run['start']}.map")
                mapping.write_bytes(b"existing map must survive")
                if ordinary:
                    command = [OPTIONS.ogi, "--format", "native", "--storage", "chain", "--genomes", "shared",
                        "--memory-bytes", str(run["aggregate_bytes"]), "--sample-trees", "1",
                        "--sample-start", str(run["start"]), "--sample-job-bytes", str(run["job_bytes"]),
                        "--sample-save-prefix", target, source]
                else:
                    command = command_for(OPTIONS.ogi, source, config, run, target)
                failed = self.invoke(command, False)
                partial = metrics(failed.stdout)
                native = Path(f"{target}.sample-{run['start']}.pb")
                self.assertGreater(native.stat().st_size, 0)
                self.assertEqual(mapping.read_bytes(), b"existing map must survive")
                self.assertEqual(partial["sampling_export_failed"], "1")
                self.assertEqual(int(partial["sampling_export_failed_job"]), run["start"])
                self.assertEqual(partial[p + "export_complete"], "0")
                self.assertEqual(partial[p + "native_export_complete"], "1")
                self.assertEqual(partial[p + "map_export_complete"], "0")
                self.assertEqual(int(partial[p + "native_export_bytes_written"]), native.stat().st_size)
                self.assertEqual(int(partial[p + "native_export_encoded_bytes"]), native.stat().st_size)
                self.assertEqual(partial[p + "map_export_bytes_written"], "0")
                self.assertEqual(partial[p + "map_export_encoded_bytes"], "0")
                self.assertEqual(partial[p + "map_export_buffer_bytes"], "65536")
                self.assertEqual(partial[p + "map_export_scratch_charge_bytes"], "65552")
                self.assertGreater(float(partial[p + "native_export_seconds"]), 0)
                self.assertGreater(float(partial[p + "map_export_seconds"]), 0)
                self.assertGreater(float(partial[p + "export_seconds"]), 0)
                self.assertGreater(int(partial[p + "export_error_code"]), 0)
                self.assertIn(p + "export_error_offset", partial)
                self.assertGreater(int(partial[p + "export_allocation_delta"]), 0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
