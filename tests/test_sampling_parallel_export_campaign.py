#!/usr/bin/env python3
"""Bounded parallel native/map export: same bytes, private owners, joined errors."""
import argparse
import copy
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_sampling_export import (MODES, artifacts_for, audit_artifacts,
    check_observation as check_serial_observation)
from benchmark_sampling_parallel_export import check_observation, command_for, observation
from benchmark_spr import identity
from test_sampling_campaign import metrics, native_fixture
from test_sampling_export_campaign import recipe, record


class SamplingParallelExportCampaign(unittest.TestCase):
    def invoke(self, command, ok=True):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode == 0, ok, result.stderr)
        return result

    def test_owned_view_bridge_same_bytes_all_backings_genomes_workers(self):
        with tempfile.TemporaryDirectory(prefix="ogi-parallel-export-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"
                source.write_bytes(native_fixture(reordered)[0])
                original = source.read_bytes()
                binding = {"source": {"path": str(source)}, "nodes": 9, "edges": 13, "leaves": 3}
                expected_science = expected_consumer = None
                for storage in ("chain", "cdra"):
                    for genomes in ("shared", "copied"):
                        for workers, export_workers in ((1, 1), (4, 1), (4, 4)):
                            for mode in MODES:
                                run = recipe(genomes)
                                config = {"mode": mode, "storage": storage, "workers": workers, "export_workers": export_workers}
                                prefix = directory / f"{reordered}-{storage}-{genomes}-{workers}-{export_workers}-{mode}"
                                command = command_for(OPTIONS.ogi, source, config, run, prefix)
                                packet = record(self.invoke(command), command)
                                science, consumer = check_observation(packet, config, run, binding)
                                if expected_science is None:
                                    expected_science, expected_consumer = science, consumer
                                    samples, entries = [], {}
                                    for logical in range(run["start"], run["start"] + run["count"]):
                                        native = Path(f"{prefix}.sample-{logical}.pb")
                                        mapping = Path(f"{prefix}.sample-{logical}.map")
                                        checked = self.invoke([OPTIONS.verifier, "--source", source, "--candidate", native,
                                            "--map", mapping, "--seed", str(run["seed"]), "--id", str(logical),
                                            "--memory-bytes", str(run["aggregate_bytes"])])
                                        verified = metrics(checked.stdout)
                                        self.assertEqual(verified["verified"], "exact")
                                        entries[str(logical)] = int(verified["genome_entries"])
                                        samples.append({"logical_id": logical, "native": identity(native), "map": identity(mapping)})
                                    binding.update(samples=samples, genome_entries=entries)
                                self.assertEqual(science, expected_science)
                                self.assertEqual(consumer, expected_consumer)
                                check_observation(packet, config, run, binding)
                                self.assertEqual(len(audit_artifacts(prefix, config, run, binding, tiny=True)), 32)
                                self.assertEqual(source.read_bytes(), original)
                                observed = observation(packet, config, run)
                                self.assertEqual(observed["native_children"], 1)
                                self.assertEqual(observed["sampling_native_exported_jobs"], 16)
                                if export_workers > 1:
                                    self.assertEqual(observed["sampling_export_succeeded_jobs"], 16)
                                if mode == "source_view":
                                    self.assertEqual(packet["metrics"]["sample_13_materialization_selected_nodes"], "0")

    def test_parallel_work_is_not_wall_and_corrupt_journals_fail(self):
        with tempfile.TemporaryDirectory(prefix="ogi-parallel-export-checker-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            run = recipe()
            config = {"mode": "source_view", "storage": "chain", "workers": 4, "export_workers": 4}
            prefix = directory / "parallel"
            command = command_for(OPTIONS.ogi, source, config, run, prefix)
            packet = record(self.invoke(command), command)
            binding = {"nodes": 9, "edges": 13, "leaves": 3}
            check_observation(packet, config, run, binding)
            self.assertEqual(packet["metrics"]["sample_13_export_allocation_delta"], "3")

            def refresh(value):
                value["stdout"] = "".join(f"{key}\t{item}\n" for key, item in value["metrics"].items())
                return value

            # Synthetic CHECKER-only times: all four jobs run for 1s within a
            # 2s wave. Sum work=16s exceeds 8s wall; this is valid concurrency,
            # not a wait4 acquisition or a claim about these tiny fixtures.
            synthetic = copy.deepcopy(packet)
            values = synthetic["metrics"]
            for logical in range(run["start"], run["start"] + run["count"]):
                for field in ("native_export_seconds", "map_export_seconds"):
                    values[f"sample_{logical}_{field}"] = "0"
                values[f"sample_{logical}_export_seconds"] = "1"
            for wave in range(run["waves"]):
                values[f"session_wave_{wave}_export_work_seconds"] = "4"
                values[f"session_wave_{wave}_export_seconds"] = "2"
            values.update(native_export_seconds="0", map_export_seconds="0", export_seconds="8", sampling_export_work_seconds="16")
            values["total_seconds"] = str(sum(float(values[key]) for key in
                ("source_stage_seconds", "session_waves_seconds", "export_seconds", "controller_seconds")))
            refresh(synthetic)
            check_observation(synthetic, config, run, binding)
            with self.assertRaises(ValueError):
                check_serial_observation(synthetic, config, run, binding)

            changes = [("sampling_export_parallel", "0"), ("sampling_export_times_are_summed", "0"),
                ("sampling_export_workers_requested", "1"), ("sampling_export_workers_used", "1"),
                ("sampling_export_submitted", "4"), ("sampling_export_succeeded_jobs", "0"),
                ("sampling_export_failed_jobs", "1"), ("sampling_export_cancelled_jobs", "1"),
                ("sampling_export_work_seconds", "0"), ("sample_13_export_status", "failed"),
                ("sample_13_export_error_code", "1"), ("sample_13_export_error_offset", "1"),
                ("sample_13_export_allocation_delta", "2"), ("sample_13_export_tracked_copy_delta_bytes", "1"),
                ("sample_13_native_export_bytes_written", "0"), ("sample_13_map_export_bytes_written", "0"),
                ("sample_13_native_export_seconds", "nan"), ("session_wave_0_export_work_seconds", "0"),
                ("session_wave_0_export_started", "0"),
                ("session_wave_0_export_workers_requested", "1"), ("session_wave_0_export_workers_used", "1"),
                ("session_wave_0_export_submitted", "1"), ("session_wave_0_export_succeeded", "1"),
                ("session_wave_0_export_failed", "1"), ("session_wave_0_export_cancelled", "1"),
                ("session_wave_0_export_aggregate_reserved_bytes", str(run["aggregate_bytes"] + 1))]
            for key, value in changes:
                bad = copy.deepcopy(packet)
                bad["metrics"][key] = value
                with self.assertRaises((ValueError, KeyError), msg=key):
                    check_observation(refresh(bad), config, run, binding)
            for key in ("sampling_export_work_seconds", "sample_13_export_status", "session_wave_0_export_seconds"):
                bad = copy.deepcopy(packet)
                del bad["metrics"][key]
                with self.assertRaises((ValueError, KeyError), msg=key):
                    check_observation(refresh(bad), config, run, binding)

    def test_reject_invalid_parallel_modes_before_input_and_preserve_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-parallel-export-errors-") as temporary:
            directory = Path(temporary)
            missing, prefix = directory / "must-not-open.pb", directory / "forbidden"
            base = [OPTIONS.ogi, "--format", "native", "--sample-trees", "4", "--sample-workers", "4"]
            valid = ["--sample-waves", "4", "--sample-view", "--sample-view-save-prefix", prefix]
            extras = [["--sample-export-workers", "0", *valid], ["--sample-export-workers", "2", *valid],
                ["--sample-export-workers", "4", "--sample-save-prefix", prefix],
                ["--sample-export-workers", "4", "--sample-waves", "4", "--sample-view"],
                ["--sample-export-workers", "4", *valid, "--sample-view-map-prefix", directory / "extra"],
                ["--sample-export-workers", "99999999999999999999999999999", *valid]]
            for extra in extras:
                failed = self.invoke([*base, *extra, missing], False)
                self.assertNotIn("cannot open input", failed.stderr)
                self.assertFalse(list(directory.glob(prefix.name + ".*")))
            source = directory / "source.pb"
            source.write_bytes(native_fixture()[0])
            run = recipe()
            config = {"mode": "source_view", "storage": "chain", "workers": 4, "export_workers": 4}
            for blocked_kind in ("native", "map"):
                target = directory / f"blocked-{blocked_kind}"
                logical = run["start"]
                blocked = Path(f"{target}.sample-{logical}.{'pb' if blocked_kind == 'native' else 'map'}")
                blocked.write_bytes(b"preexisting bytes must survive")
                failed = self.invoke(command_for(OPTIONS.ogi, source, config, run, target), False)
                values = metrics(failed.stdout)
                self.assertEqual(blocked.read_bytes(), b"preexisting bytes must survive")
                self.assertEqual(values["sampling_export_failed"], "1")
                self.assertEqual(int(values["sampling_export_failed_job"]), logical)
                self.assertEqual(values["sampling_export_submitted"], "4")
                self.assertEqual(values["sampling_export_succeeded_jobs"], "3")
                self.assertEqual(values["sampling_export_failed_jobs"], "1")
                self.assertEqual(values["sampling_export_cancelled_jobs"], "0")
                for offset in range(run["width"]):
                    p = f"sample_{logical + offset}_"
                    self.assertEqual(values[p + "status"], "succeeded")
                    self.assertEqual(values[p + "export_status"], "failed" if offset == 0 else "succeeded")
                    self.assertEqual(values[p + "export_complete"], "0" if offset == 0 else "1")
                    self.assertEqual(values[p + "native_export_complete"], "0" if offset == 0 and blocked_kind == "native" else "1")
                    self.assertEqual(values[p + "map_export_complete"], "0" if offset == 0 else "1")
                    if offset:
                        self.assertEqual(values[p + "export_error_code"], "0")
                    else:
                        self.assertGreater(int(values[p + "export_error_code"]), 0)
                # All accepted siblings are joined before failure is returned;
                # later waves cannot retire their views or create new outputs.
                self.assertFalse(Path(f"{target}.sample-{logical + run['width']}.pb").exists())
                if blocked_kind == "map":
                    self.assertGreater(Path(f"{target}.sample-{logical}.pb").stat().st_size, 0)
                else:
                    self.assertFalse(Path(f"{target}.sample-{logical}.map").exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
