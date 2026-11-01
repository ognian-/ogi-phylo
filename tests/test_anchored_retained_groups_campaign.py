#!/usr/bin/env python3
"""Actual grouped sparse-clade proofs and finite lossless acquisition grammar."""
import argparse
import copy
from contextlib import redirect_stderr
import gzip
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark_anchored_retained_groups as campaign
from anchored_retained_groups_evidence import AssignmentCache, root_geometry, steps, trajectory_ids
from anchored_retained_session_evidence import sample_prefix
from benchmark_spr import identity
from test_anchored_campaign import write_fixture
from test_sampling_export_campaign import record

parser = argparse.ArgumentParser()
parser.add_argument("--anchored-retained-groups", type=Path)
OPTIONS, REMAINING = parser.parse_known_args()


def recipe(genomes="shared", tile=16):
    result = campaign.fixed_recipe()
    result.update(genomes=genomes, tile_sites=tile, source_bytes=32 << 20, controller_bytes=32 << 20,
        seed_bytes=16 << 20, working_bytes=32 << 20, score_bytes=64 << 20,
        merge_bytes=64 << 20, output_bytes=64 << 20, aggregate_bytes=768 << 20)
    return result


def rescalar(packet):
    packet["stdout"] = "".join(f"{key}\t{value}\n" for key, value in packet["metrics"].items())
    return packet


class AnchoredRetainedGroupsCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        child = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=120)
        self.assertEqual(child.returncode == 0, okay, child.stderr)
        return child

    @unittest.skipUnless(OPTIONS.anchored_retained_groups, "native executable not supplied")
    def test_actual_sixteen_trajectories_four_physical_owners_all_boundaries(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            original = source.read_bytes(); roots = [1, 2] * 8
            binding = {"source": identity(source), "nodes": 10, "edges": 9, "leaves": 5, "roots": roots}
            clades = campaign.source_clades(source, roots); canonical = common_canonical = None
            configurations = [(config, "shared", 16) for config in campaign.CONFIGURATIONS]
            configurations += [({**config, "leaf_access": "point"}, "copied", 2)
                for config in campaign.CONFIGURATIONS if config["workers"] == 4]
            for config, genomes, tile in configurations:
                run = recipe(genomes, tile)
                prefix = directory / f"{genomes}-{config['storage']}-{config['workers']}-{config['leaf_access']}"
                command = campaign.command_for(OPTIONS.anchored_retained_groups, source, config, run, roots, prefix)
                packet = record(self.invoke(command), command)
                common, stable = campaign.check_observation(packet, config, run, binding)
                self.assertTrue(stable)
                if common_canonical is None:
                    common_canonical = common
                self.assertEqual(common, common_canonical)
                artifacts, checks = campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, clades, tiny=True)
                self.assertEqual((len(artifacts), len(checks), sum(item["trials"] for item in checks)), (179, 64, 512))
                self.assertTrue(all(item["assignment"]["status"].startswith("independent_") for item in checks))
                for index, logical in enumerate(trajectory_ids(run)):
                    first = sample_prefix(0, (index // 4) * 4, logical)
                    last = sample_prefix(0, (index // 4) * 4 + 3, logical)
                    self.assertEqual(int(packet["metrics"][last + "node_slots"]) - int(packet["metrics"][first + "initial_node_slots"]), 32)
                    self.assertNotEqual(packet["metrics"][first + "initial_rng_state"], packet["metrics"][last + "initial_rng_state"])
                actual = {(item["kind"], item.get("logical_id"), item.get("wave")): Path(item["path"]).read_bytes() for item in artifacts}
                if canonical is None:
                    canonical = actual
                self.assertEqual(actual, canonical)
                self.assertEqual(source.read_bytes(), original)

    @unittest.skipUnless(OPTIONS.anchored_retained_groups, "native executable not supplied")
    def test_counterfactual_owner_resets_rng_ids_geometry_maps_and_journals(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-corrupt-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            roots = [1, 2] * 8; run = recipe(tile=2); config = campaign.CONFIGURATIONS[1]
            binding = {"source": identity(source), "nodes": 10, "edges": 9, "leaves": 5, "roots": roots}
            clades = campaign.source_clades(source, roots); prefix = directory / "proof"
            command = campaign.command_for(OPTIONS.anchored_retained_groups, source, config, run, roots, prefix)
            packet = record(self.invoke(command), command); values = packet["metrics"]
            campaign.check_observation(packet, config, run, binding)
            campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)
            current = sample_prefix(0, 4, 16)
            for key, value in ((campaign.P + "publication_policy", "strict"),
                    (campaign.P + "executed_valid_trials", "128"), (campaign.P + "peak_live_working_owners", "16"),
                    (campaign.P + "retired_working_owners", "0"), ("epoch_0_merge_anchored_calls", "16"),
                    ("epoch_0_physical_slot_0_working_budget_allocation_count", "0"),
                    (current + "working_budget_allocation_delta", "999999999"),
                    (current + "initial_rng_state", "0"), (current + "physical_slot", "4"),
                    (current + "trajectory_wave", "4"), (current + "trial_begin", "0"),
                    (current + "trial_1_query_leaf_point_lookups", "1"),
                    (campaign.P + "acquired_working_index_bytes", "0"),
                    ("epoch_0_phase_accounted_seconds", "0"), (campaign.P + "total_seconds", "nan")):
                damaged = copy.deepcopy(packet); damaged["metrics"][key] = value
                with self.assertRaises((ValueError, KeyError), msg=key):
                    campaign.check_observation(rescalar(damaged), config, run, binding)
            invented = copy.deepcopy(packet)
            for wave, group, _ in steps(run):
                for logical in trajectory_ids(run, group):
                    for query in campaign._query_prefixes(sample_prefix(0, wave, logical), run):
                        for suffix in ("leaf_cursor_entries", "leaf_cursor_advances", "leaf_projection_genome_leaf_visits", "leaf_projection_genome_branch_visits", "genome_leaf_visits", "genome_branch_visits"):
                            invented["metrics"][query + suffix] = str(int(values[query + suffix]) + 1)
            campaign.check_observation(rescalar(invented), config, run, binding)
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, invented["metrics"], binding, clades, tiny=True)
            for path, corrupt in ((Path(f"{prefix}.17.boundary.tsv"), b"position\tbase\n"),
                    (Path(str(prefix) + ".trials.tsv"), b"corruption\n")):
                saved = path.read_bytes(); path.write_bytes(corrupt)
                with self.assertRaises(ValueError):
                    campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)
                path.write_bytes(saved)
            mapping = Path(f"{prefix}.17.anchor.map"); saved = mapping.read_bytes()
            changed = bytearray(saved); changed[48] ^= 1; mapping.write_bytes(changed)
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)
            mapping.write_bytes(saved)
            self.invoke(command, okay=False)
            self.assertEqual(mapping.read_bytes(), saved)

    @unittest.skipUnless(OPTIONS.anchored_retained_groups, "native executable not supplied")
    def test_cli_bounds_reject_before_input_open(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-cli-") as temporary:
            absent = Path(temporary) / "must-not-open.pb"
            for flags in (("--execution", "fresh-prefix"), ("--initialization", "bad"),
                    ("--roots", "1,2,1,2"), ("--waves", "0"), ("--waves", "18446744073709551615"), ("--workers", "2")):
                child = self.invoke([OPTIONS.anchored_retained_groups, *flags, absent], okay=False)
                self.assertNotIn("cannot open input", child.stderr)

    @unittest.skipUnless(OPTIONS.anchored_retained_groups, "native executable not supplied")
    def test_strict_decimal_options_with_valid_roots_and_absent_input(self):
        cases = (
            ("zero_seed", "--spr-seed", "0", True),
            ("maximum_seed", "--spr-seed", "18446744073709551615", True),
            ("leading_zero_worker_one", "--workers", "01", True),
            ("leading_zero_worker_four", "--workers", "04", True),
            ("leading_zero_maximum_trials", "--trials", "064", True),
            ("empty", "--spr-seed", "", False),
            ("plus", "--spr-seed", "+1", False),
            ("minus", "--spr-seed", "-1", False),
            ("leading_space", "--spr-seed", " 1", False),
            ("trailing_space", "--spr-seed", "1 ", False),
            ("late_nondigit", "--spr-seed", "1x", False),
            ("overflow", "--spr-seed", "18446744073709551616", False),
            ("nonzero_attempts", "--attempts", "0", False),
            ("nonzero_workers", "--workers", "0", False),
            ("worker_domain", "--workers", "2", False),
            ("nonzero_trials", "--trials", "0", False),
            ("trial_domain", "--trials", "65", False),
        )
        children, completed = 0, False
        try:
            with tempfile.TemporaryDirectory(prefix="ogi-groups-decimal-") as temporary:
                absent = Path(temporary) / "nonexistent-input.pb"
                self.assertFalse(absent.exists())
                roots = "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16"
                for name, flag, value, accepted in cases:
                    children += 1
                    child = self.invoke([OPTIONS.anchored_retained_groups, "--roots", roots,
                                         flag, value, absent], okay=False)
                    self.assertEqual(child.stdout, "", name)
                    if accepted:
                        self.assertEqual(child.returncode, 1, (name, child.stderr))
                        self.assertIn("cannot open input", child.stderr, name)
                        self.assertNotIn("usage:", child.stderr, name)
                    else:
                        self.assertEqual(child.returncode, 2, (name, child.stderr))
                        self.assertTrue(child.stderr.startswith("usage:"), (name, child.stderr))
                        self.assertNotIn("cannot open input", child.stderr, name)
                self.assertFalse(absent.exists())
                completed = True
        finally:
            print(json.dumps({"case": "groups-strict-decimal-new-cases", "cli_invocations": children,
                              "expected_cli_invocations": len(cases), "completed": completed}))
            if completed:
                self.assertEqual(children, len(cases))

    def test_immediate_c31_binding_no_history_and_union_not_sum_coverage(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-bind-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            prior = directory / "prior.json"; roots = [1, 2] * 8
            old = {"proof_manifest": {"path": "/must/not/read/history.json"}, "datasets": {
                "tiny": {"source": identity(source), "roots": campaign.session.ROOTS["tiny"], "nodes": 10, "edges": 9, "leaves": 5}}}
            prior.write_text(json.dumps({"schema": campaign.session.SCHEMA, "status": "complete", "input_binding": old}))
            with patch.object(campaign, "ROOTS", {"tiny": roots}):
                actual = campaign.immediate_binding(prior)
                geometry = actual["datasets"]["tiny"]["root_geometry"]
                self.assertEqual(geometry["unique_roots"], 2)
                self.assertEqual(geometry["unique_clade_leaves"], 5)
                self.assertLess(geometry["unique_clade_leaves"], sum(item["leaves"] for item in geometry["roots"]))
                self.assertEqual(actual["datasets"]["tiny"]["source"], identity(source))
                source.write_bytes(source.read_bytes() + b"changed")
                with self.assertRaises(ValueError):
                    campaign.immediate_binding(prior)
        for label in ("real10k", "full20b"):
            self.assertEqual(campaign.ROOTS[label][:4], campaign.session.ROOTS[label])
            self.assertEqual(len(set(campaign.ROOTS[label])), 16)

    def test_standalone_isolated_oracle_bootstrap_before_exclusive_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-bootstrap-") as temporary:
            directory = Path(temporary); fixture = directory / "fixture.pb"; write_fixture(fixture)
            source = Path(campaign.__file__).resolve().parents[1]
            script = """
import importlib.util
from pathlib import Path
import sys
source, fixture = map(Path, sys.argv[1:])
sys.path.insert(0, str(source / 'tools'))
import benchmark_anchored_retained_groups as campaign
assert importlib.util.find_spec('test_sampling_campaign') is None
campaign.configure_oracles(source)
actual = campaign.parse_sparse_tree(fixture)
assert len(actual['nodes']) == 10 and len(actual['edges']) == 9
"""
            child = subprocess.run([sys.executable, "-I", "-c", script, str(source), str(fixture)], cwd=directory,
                capture_output=True, text=True, timeout=30)
            self.assertEqual(child.returncode, 0, child.stderr)
            output, evidence = directory / "rows.tsv", directory / "proof"
            flags = ["campaign", "--workload", str(directory / "must-not-run"), "--input-proof-manifest", str(directory / "must-not-read"),
                "--source", str(directory), "--output", str(output), "--evidence-directory", str(evidence), "--phase", "prepare"]
            with patch.object(sys, "argv", flags), patch.object(campaign, "run_command") as native, redirect_stderr(io.StringIO()):
                self.assertEqual(campaign.main(), 1)
            native.assert_not_called(); self.assertFalse(evidence.exists()); self.assertFalse(any(directory.glob("rows.tsv*")))

    def test_exact_content_cache_includes_both_bytes_boundary_scores_and_tiny(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-cache-") as temporary:
            directory = Path(temporary); working, assigned = directory / "w", directory / "a"
            working.write_bytes(b"working"); assigned.write_bytes(b"assigned")
            cache = AssignmentCache(); calls = []
            def checker(*arguments):
                calls.append(arguments); return {"nested": {"proof": True}}
            first, reused = cache.check(working, assigned, {1: 2}, 3, 1, False, checker)
            self.assertFalse(reused); first["nested"]["proof"] = False
            again, reused = cache.check(working, assigned, {1: 2}, 3, 1, False, checker)
            self.assertTrue(reused); self.assertTrue(again["nested"]["proof"])
            for boundary, score, ua, tiny in (({1: 3}, 3, 1, False), ({1: 2}, 4, 1, False),
                    ({1: 2}, 3, 2, False), ({1: 2}, 3, 1, True)):
                self.assertFalse(cache.check(working, assigned, boundary, score, ua, tiny, checker)[1])
            working.write_bytes(b"different"); self.assertFalse(cache.check(working, assigned, {1: 2}, 3, 1, False, checker)[1])
            assigned.write_bytes(b"different"); self.assertFalse(cache.check(working, assigned, {1: 2}, 3, 1, False, checker)[1])
            self.assertEqual((cache.obligations, cache.executions, cache.reuses, len(calls)), (8, 7, 1, 7))

    def fake_context(self, directory, commands):
        program = directory / "native"; program.write_bytes(b"executable")
        source = directory / "source"; source.write_bytes(b"source")
        prior = directory / "prior.json"; prior.write_text("{}")
        binding = {"proof_manifest": identity(prior), "datasets": {label: {"source": identity(source), "roots": roots,
            "nodes": 10, "edges": 9, "leaves": 5} for label, roots in campaign.ROOTS.items()}}
        def fake_run(command, runner, timeout, address_space):
            commands.append(command)
            if "--save-prefix" in command:
                prefix = Path(command[command.index("--save-prefix") + 1])
                for suffix in ("trials.tsv", "waves.tsv", "merged.pb"):
                    Path(str(prefix) + "." + suffix).write_bytes(suffix.encode())
                for index, logical in enumerate(trajectory_ids(campaign.fixed_recipe())):
                    for suffix in ("initial.pb", "anchor.map", "boundary.tsv"):
                        Path(f"{prefix}.{logical}.{suffix}").write_bytes(suffix.encode() + bytes([logical]))
                    for wave in range((index // 4) * 4, (index // 4) * 4 + 4):
                        for suffix in ("working.pb", "fitch.pb"):
                            Path(f"{prefix}.wave-{wave}.{logical}.{suffix}").write_bytes(suffix.encode() + bytes([wave, logical]))
            values = {campaign.P + "total_seconds": "0.01"}
            return {"command": command, "returncode": 0, "timed_out": False,
                "stdout": "".join(f"{key}\t{value}\n" for key, value in values.items()), "stderr": "", "metrics": values,
                "native_measurements": {"process_wall_seconds": "0.02", "user_seconds": "0.01", "system_seconds": "0", "peak_rss_kib": "1"}}
        def fake_audit(prefix, *_):
            return [{"kind": path.name[len(prefix.name):], **identity(path)} for path in sorted(prefix.parent.glob(prefix.name + ".*"))], []
        return program, prior, binding, fake_run, fake_audit

    def test_finite_preparation_reversed_measurement_compressed_raw_exclusive_epochs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-epoch-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, fake_run, fake_audit = self.fake_context(directory, commands)
            output, evidence = directory / "rows.tsv", directory / "proof"
            flags = ["campaign", "--workload", str(program), "--runner", str(program), "--input-proof-manifest", str(prior),
                "--output", str(output), "--evidence-directory", str(evidence)]
            with patch.object(campaign, "run_command", side_effect=fake_run), patch.object(campaign, "immediate_binding", return_value=binding), \
                    patch.object(campaign, "build_identity", return_value={}), patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                    patch.object(campaign, "source_clades", return_value={}), patch.object(campaign, "check_observation", side_effect=lambda packet, *_: ({}, packet["metrics"])), \
                    patch.object(campaign, "audit_artifacts", side_effect=fake_audit), redirect_stderr(io.StringIO()):
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertFalse(commands)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 0)
                path = Path(str(output) + ".manifest.json"); prepared = json.loads(path.read_text())
                self.assertEqual((prepared["status"], prepared["raw_records"], prepared["proof_artifacts"], prepared["generated_input_artifacts"]), ("prepared", 12, 2148, 0))
                self.assertEqual(sum(command[command.index("--workers") + 1] == "1" for command in commands), 6)
                self.assertFalse(output.exists()); self.assertTrue(all("--save-prefix" in command for command in commands))
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(json.loads(path.read_text()), prepared)
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 0)
                self.assertEqual(len(commands), 24); self.assertTrue(all("--save-prefix" not in command for command in commands[12:]))
                self.assertEqual(len(list(evidence.iterdir())), 2148)
                manifest = json.loads(path.read_text())
                self.assertEqual((manifest["status"], manifest["raw_records"], manifest["measured_rows"]), ("complete", 24, 8))
                with gzip.open(str(output) + ".runs.jsonl.gz", "rt") as stream:
                    raw = [json.loads(line) for line in stream]
                self.assertEqual([row["raw_sequence"] for row in raw], list(range(1, 25)))
                self.assertEqual([row["configuration"] for row in raw[20:]], list(reversed(campaign.CONFIGURATIONS)))
                self.assertTrue(all(row["dataset"] == "full20b" for row in raw[12:]))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(len(commands), 24)

    def test_failed_terminal_packets_preserved_in_closed_readable_gzip(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-groups-fail-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, _, _ = self.fake_context(directory, commands)
            for timed_out in (False, True):
                output, evidence = directory / f"{timed_out}.tsv", directory / f"proof-{timed_out}"
                packet = {"command": ["failed"], "returncode": -15 if timed_out else 127, "timed_out": timed_out,
                    "stdout": "", "stderr": "retained failure", "metrics": {}, "native_measurements": {}}
                flags = ["campaign", "--workload", str(program), "--runner", str(program), "--input-proof-manifest", str(prior),
                    "--output", str(output), "--evidence-directory", str(evidence), "--phase", "prepare"]
                with patch.object(campaign, "run_command", return_value=packet), patch.object(campaign, "immediate_binding", return_value=binding), \
                        patch.object(campaign, "build_identity", return_value={}), patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                        patch.object(campaign, "source_clades", return_value={}), \
                        patch.object(sys, "argv", flags), redirect_stderr(io.StringIO()):
                    self.assertEqual(campaign.main(), 1)
                with gzip.open(str(output) + ".runs.jsonl.gz", "rt") as stream:
                    raw = [json.loads(line) for line in stream]
                self.assertEqual(len(raw), 1); self.assertEqual(raw[0]["timed_out"], timed_out)
                self.assertEqual(raw[0]["stderr"], "retained failure")
                failure = json.loads(Path(str(output) + ".failure.json").read_text())
                self.assertEqual((failure["status"], failure["raw_records"]), ("failed", 1))
                self.assertEqual(failure["raw_failure_identity"], identity(Path(str(output) + ".runs.jsonl.gz")))


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], *REMAINING])
