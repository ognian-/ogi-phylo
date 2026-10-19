#!/usr/bin/env python3
"""Real sparse-byte projection proofs and separate synthetic epoch bookkeeping."""
import argparse
import copy
from contextlib import redirect_stderr
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark_streaming_fitch as campaign
from benchmark_sampling_spr import tiny_fixture
from benchmark_spr import identity
from generate_workloads import integer, message, varint
from test_sampling_campaign import fields
from test_sampling_export_campaign import record


def recipe(genomes="shared", tile_sites=16):
    result = campaign.fixed_recipe()
    result.update(genomes=genomes, tile_sites=tile_sites, source_bytes=32 << 20,
        working_bytes=32 << 20, score_bytes=64 << 20, controller_bytes=8 << 20,
        merge_bytes=64 << 20, output_bytes=64 << 20, aggregate_bytes=768 << 20)
    return result


def zero_fixture():
    result = bytearray()
    for key, value in fields(tiny_fixture()):
        if key == 1:
            edge = bytearray()
            for field, item in fields(value):
                if field == 5:
                    continue
                edge += integer(field, item) if isinstance(item, int) else varint(field << 3 | 5) + item
            value = bytes(edge)
        result += message(key, value)
    return bytes(result)


def rescalar(packet):
    packet["stdout"] = "".join(f"{key}\t{value}\n" for key, value in packet["metrics"].items())
    return packet


class StreamingFitchCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        child = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=60)
        self.assertEqual(child.returncode == 0, okay, child.stderr)
        return child

    def test_actual_paths_backings_workers_genomes_orders_and_tail_tiles(self):
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-fitch-") as temporary:
            directory = Path(temporary); index = 0
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"; source.write_bytes(tiny_fixture(reordered))
                original = source.read_bytes(); canonical = common_canonical = None
                binding = {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3}
                for genomes in ("shared", "copied"):
                    for config in campaign.TINY_CONFIGURATIONS:
                        tile = (1, 3, 16)[index % 3]; index += 1
                        run = recipe(genomes, tile)
                        prefix = directory / f"{reordered}-{genomes}-{config['storage']}-{config['workers']}-{config['leaf_access']}"
                        command = campaign.command_for(OPTIONS.retained_spr, source, config, run, prefix)
                        packet = record(self.invoke(command), command)
                        common, stable = campaign.check_observation(packet, config, run, binding)
                        self.assertTrue(stable)
                        self.assertFalse(any(key.endswith("_seconds") for key in common))
                        if common_canonical is None:
                            common_canonical = common
                        self.assertEqual(common, common_canonical)
                        artifacts, checks = campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, tiny=True)
                        self.assertEqual(len(artifacts), 14); self.assertEqual(len(checks), 4)
                        self.assertEqual(sum(item["trials"] for item in checks), 32)
                        for check in checks:
                            self.assertEqual(check["leaf_projection"]["leaves"], 3)
                            self.assertEqual(check["leaf_projection"]["active_sites"], 4)
                            self.assertGreater(check["leaf_projection"]["sparse_entries"], 0)
                            self.assertGreater(check["leaf_projection"]["nonempty_leaf_genomes"], 0)
                        actual = {(item["kind"], item.get("logical_id")): Path(item["path"]).read_bytes() for item in artifacts}
                        if canonical is None:
                            canonical = actual
                        self.assertEqual(actual, canonical)
                        self.assertEqual(source.read_bytes(), original)
                        self.assertGreaterEqual(campaign.observation(packet)["total_seconds"], 0)

    def test_zero_sites_no_cursors_or_point_work(self):
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-zero-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(zero_fixture())
            binding = {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3}; canonical = None
            for config in campaign.CONFIGURATIONS:
                prefix = directory / f"{config['storage']}-{config['leaf_access']}"; run = recipe(tile_sites=3)
                command = campaign.command_for(OPTIONS.retained_spr, source, config, run, prefix)
                packet = record(self.invoke(command), command)
                campaign.check_observation(packet, config, run, binding)
                artifacts, checks = campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, tiny=True)
                for checked in checks:
                    self.assertEqual(checked["leaf_projection"]["active_sites"], 0)
                    self.assertEqual(checked["leaf_projection"]["sparse_entries"], 0)
                    self.assertEqual(checked["leaf_projection"]["nonempty_leaf_genomes"], 0)
                    self.assertEqual((checked["accepted"], checked["ties"], checked["worse"]), (0, 8, 0))
                actual = [Path(item["path"]).read_bytes() for item in artifacts]
                if canonical is None:
                    canonical = actual
                self.assertEqual(actual, canonical)

    def test_counterfactual_probes_cursor_eof_memory_phases_and_independent_entries(self):
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-corrupt-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(tiny_fixture())
            run = recipe(tile_sites=3); binding = {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3}
            config = dict(mode="direct", leaf_access="stream", storage="chain", workers=4); prefix = directory / "proof"
            command = campaign.command_for(OPTIONS.retained_spr, source, config, run, prefix)
            packet = record(self.invoke(command), command); values = packet["metrics"]
            campaign.check_observation(packet, config, run, binding)
            campaign.audit_artifacts(prefix, config, run, values, binding, tiny=True)
            query = "sample_12_initial_query_"
            for key, value in (("retained_spr_leaf_access", "point"),
                (query + "leaf_point_lookups", "1"), (query + "leaf_cursor_advances", "999"),
                (query + "leaf_cursor_capacity", "999"), (query + "leaf_cursor_record_bytes", "0"),
                (query + "leaf_cursor_workspace_bytes", "1"), (query + "leaf_lookups", "0"),
                (query + "leaf_projection_genome_leaf_visits", "0"),
                (query + "leaf_projection_genome_shared_entries_skipped", "1"),
                (query + "leaf_projection_seconds", str(float(values[query + "direct_dp_seconds"]) + 1)),
                ("retained_spr_total_seconds", "nan")):
                damaged = copy.deepcopy(packet); damaged["metrics"][key] = value
                with self.assertRaises((ValueError, KeyError), msg=key):
                    campaign.check_observation(rescalar(damaged), config, run, binding)
            # A coordinated invented E, E+L and corresponding visit count can
            # satisfy internal counters. Actual sparse leaf states still reject
            # it for every scored topology, including rejected candidates.
            invented = copy.deepcopy(packet)
            for logical in campaign.retained.logical_ids(run):
                for current in campaign.query_prefixes(logical, run):
                    for suffix in ("leaf_cursor_entries", "leaf_cursor_advances", "leaf_projection_genome_leaf_visits"):
                        key = current + suffix; invented["metrics"][key] = str(int(values[key]) + 1)
            campaign.check_observation(rescalar(invented), config, run, binding)
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, invented["metrics"], binding, tiny=True)
            # Zero or coordinated invented shared branch counts also satisfy a
            # weak projection<=total bound. Native-derived nonempty-root counts
            # must prove the exact E-nonempty child-link traversal instead.
            self.assertGreater(int(values[query + "leaf_projection_genome_branch_visits"]), 0)
            for delta in (None, 1):
                damaged = copy.deepcopy(packet)
                for logical in campaign.retained.logical_ids(run):
                    for current in campaign.query_prefixes(logical, run):
                        key = current + "leaf_projection_genome_branch_visits"
                        damaged["metrics"][key] = "0" if delta is None else str(int(values[key]) + delta)
                campaign.check_observation(rescalar(damaged), config, run, binding)
                with self.assertRaises(ValueError):
                    campaign.audit_artifacts(prefix, config, run, damaged["metrics"], binding, tiny=True)
            rows = [row for row in campaign.retained.trial_rows(values, run) if row["id"] == 12]
            for field, value in (("candidate_score", 999), ("state_after", 0), ("new_parent", 999),
                                 ("accepted", 1 - rows[0]["accepted"])):
                damaged = copy.deepcopy(rows); damaged[0][field] = value
                with self.assertRaises(ValueError, msg=field):
                    campaign.retained.replay(Path(f"{prefix}.12.initial.pb"), damaged, values, 12, run, tiny=True)
            protected = Path(str(prefix) + ".trials.tsv"); original = protected.read_bytes()
            self.invoke(command, False); self.assertEqual(protected.read_bytes(), original)
            protected.write_bytes(original + b"corruption\n")
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, values, binding, tiny=True)
            duplicate = copy.deepcopy(packet); duplicate["stdout"] += "retained_spr_leaf_access\tstream\n"
            with self.assertRaises(ValueError):
                campaign.check_observation(duplicate, config, run, binding)

    def test_invalid_selector_and_snapshot_stream_reject_before_input(self):
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-cli-") as temporary:
            absent = Path(temporary) / "must-not-open.pb"
            for flags in (("--leaf-access", "bad"), ("--mode", "snapshot", "--leaf-access", "stream")):
                child = self.invoke([OPTIONS.retained_spr, *flags, absent], False)
                self.assertNotIn("cannot open input", child.stderr)

    def test_immediate_source_binding_does_not_walk_history(self):
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-binding-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(b"actual-source")
            previous = directory / "c28.json"
            prior = {"schema": campaign.retained.SCHEMA, "status": "complete", "input_binding": {
                "proof_manifest": {"path": str(directory / "nonexistent-old-history.json")}, "datasets": {
                    label: {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3,
                            "common_signature": {"sample_12_selection_signature": "1", "unrelated_old_data": "2"}}
                    for label in ("tiny", "real10k")}}}
            previous.write_text(json.dumps(prior)); actual = campaign.immediate_binding(previous)
            self.assertEqual(actual["datasets"]["tiny"]["source"], identity(source))
            self.assertNotIn("unrelated_old_data", actual["datasets"]["tiny"]["common_signature"])
            source.write_bytes(b"changed")
            with self.assertRaises(ValueError):
                campaign.immediate_binding(previous)
            prior["schema"] = "old-schema"; previous.write_text(json.dumps(prior))
            with self.assertRaises(ValueError):
                campaign.immediate_binding(previous)

    def fake_context(self, directory, commands):
        program = directory / "program"; program.write_bytes(b"program")
        source = directory / "source"; source.write_bytes(b"source")
        prior = directory / "prior.json"; prior.write_text("{}")
        binding = {"proof_manifest": identity(prior), "datasets": {
            label: {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3} for label in ("tiny", "real10k")}}

        def fake_run(command, runner, timeout, address_space):
            commands.append(command)
            if "--save-prefix" in command:
                prefix = Path(command[command.index("--save-prefix") + 1])
                Path(str(prefix) + ".trials.tsv").write_bytes(b"trials\n")
                Path(str(prefix) + ".merged.pb").write_bytes(b"merged")
                for logical in campaign.retained.logical_ids(campaign.fixed_recipe()):
                    for kind in ("initial", "working", "fitch"):
                        Path(f"{prefix}.{logical}.{kind}.pb").write_bytes(kind.encode() + bytes([logical]))
            values = {"retained_spr_total_seconds": "0.01", "frozen_leaf_access": command[command.index("--leaf-access") + 1]}
            return {"command": command, "returncode": 0, "timed_out": False,
                "stdout": "".join(f"{key}\t{value}\n" for key, value in values.items()), "stderr": "", "metrics": values,
                "native_measurements": {"process_wall_seconds": "0.02", "user_seconds": "0.01", "system_seconds": "0", "peak_rss_kib": "1"}}

        def fake_audit(prefix, *_):
            artifacts = []
            for path in sorted(prefix.parent.glob(prefix.name + ".*")):
                if path.name.endswith(".trials.tsv"):
                    kind, logical = "trials", None
                elif path.name.endswith(".merged.pb"):
                    kind, logical = "merged", None
                else:
                    logical, kind, _ = path.name.rsplit(".", 3)[1:]; logical = int(logical)
                artifacts.append({"kind": kind, **identity(path), **({"logical_id": logical} if logical is not None else {})})
            return artifacts, []

        return program, prior, binding, fake_run, fake_audit

    def test_separate_finite_epochs_reverse_order_and_no_timed_exports(self):
        # Mock native packets prove only orchestration. Real science and all
        # projection counters are checked above using actual native children.
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-epoch-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, fake_run, fake_audit = self.fake_context(directory, commands)
            output, evidence = directory / "rows.tsv", directory / "proof"
            flags = ["campaign", "--workload", str(program), "--runner", str(program), "--input-proof-manifest", str(prior),
                     "--output", str(output), "--evidence-directory", str(evidence)]
            with patch.object(campaign, "run_command", side_effect=fake_run), \
                    patch.object(campaign, "immediate_binding", return_value=binding), \
                    patch.object(campaign, "build_identity", return_value={}), \
                    patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                    patch.object(campaign, "check_observation", side_effect=lambda packet, *_: ({}, packet["metrics"])), \
                    patch.object(campaign, "audit_artifacts", side_effect=fake_audit), redirect_stderr(io.StringIO()):
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertFalse(commands)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 0)
                manifest_path = Path(str(output) + ".manifest.json")
                prepared = json.loads(manifest_path.read_text())
                self.assertEqual((prepared["status"], prepared["raw_records"], prepared["proof_artifacts"]), ("prepared", 12, 168))
                self.assertFalse(output.exists()); self.assertTrue(all("--save-prefix" in command for command in commands))
                self.assertEqual(sum(command[command.index("--workers") + 1] == "1" for command in commands), 4)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(json.loads(manifest_path.read_text()), prepared)
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 0)
                self.assertEqual(len(commands), 24)
                self.assertTrue(all("--save-prefix" not in command for command in commands[12:]))
                manifest = json.loads(manifest_path.read_text())
                self.assertEqual((manifest["status"], manifest["measured_rows"], manifest["raw_records"]), ("complete", 8, 24))
                raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                self.assertEqual([item["raw_sequence"] for item in raw], list(range(1, 25)))
                self.assertEqual([item["configuration"] for item in raw[20:24]], list(reversed(campaign.CONFIGURATIONS)))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(len(commands), 24)

    def test_failed_native_child_retained_before_validation(self):
        with tempfile.TemporaryDirectory(prefix="ogi-streaming-failure-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, _, _ = self.fake_context(directory, commands)
            for timed_out in (False, True):
                output, evidence = directory / f"{timed_out}.tsv", directory / f"proof-{timed_out}"
                packet = {"command": ["failed"], "returncode": -15 if timed_out else 127, "timed_out": timed_out,
                    "stdout": "", "stderr": "retained failure", "metrics": {}, "native_measurements": {}}
                flags = ["campaign", "--workload", str(program), "--runner", str(program), "--input-proof-manifest", str(prior),
                    "--output", str(output), "--evidence-directory", str(evidence), "--phase", "prepare"]
                with patch.object(campaign, "run_command", return_value=packet), \
                        patch.object(campaign, "immediate_binding", return_value=binding), \
                        patch.object(campaign, "build_identity", return_value={}), \
                        patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                        patch.object(sys, "argv", flags), redirect_stderr(io.StringIO()):
                    self.assertEqual(campaign.main(), 1)
                raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                self.assertEqual(len(raw), 1); self.assertEqual(raw[0]["timed_out"], timed_out)
                failure = json.loads(Path(str(output) + ".failure.json").read_text())
                self.assertEqual((failure["status"], failure["raw_records"]), ("failed", 1))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--retained-spr", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
