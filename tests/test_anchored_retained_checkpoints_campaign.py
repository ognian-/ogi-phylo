#!/usr/bin/env python3
"""Campaign33 actual checkpoint outputs and finite acquisition protocol."""
import argparse
import copy
from contextlib import redirect_stderr
import gzip
import io
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark_anchored_retained_checkpoints as campaign
from anchored_retained_groups_evidence import all_waves, publication_requested, publications, trajectory_ids
from benchmark_spr import identity
from test_anchored_campaign import write_fixture
from test_anchored_retained_groups_campaign import recipe, rescalar
from test_sampling_export_campaign import record

parser = argparse.ArgumentParser()
parser.add_argument("--anchored-retained-groups", type=Path)
parser.add_argument("--ogi", type=Path)
OPTIONS, REMAINING = parser.parse_known_args()


class CheckpointsCampaign(unittest.TestCase):
    def test_frozen_recipe_same_search_different_publications_and_nondivisible_final(self):
        run = campaign.fixed_recipe()
        self.assertEqual((run["valid_trials_per_child"], run["queries_per_child"]), (512, 576))
        self.assertEqual((run["proof_children"], run["tiny_control_children"], run["total_native_children"]), (24, 4, 52))
        for stride, expected in ((1, [True] * 4), (2, [False, True, False, True]),
                (3, [False, False, True, True]), (4, [False, False, False, True])):
            planned = {**run, "publication_stride": stride}
            self.assertEqual([publication_requested(planned, wave) for wave in range(4)], expected)
            self.assertEqual(publications(planned), 16 * sum(expected))
            command = campaign.groups.command_for("workload", "source.pb", {**campaign.CONFIGURATIONS[0], "publication_stride": stride}, run, [1, 2] * 8)
            self.assertEqual(command[command.index("--publication-stride") + 1], str(stride))
        for stride in (0, 5, -1):
            with self.assertRaises(ValueError):
                publication_requested({**run, "publication_stride": stride}, 0)

    @unittest.skipUnless(OPTIONS.anchored_retained_groups, "native executable not supplied")
    def test_actual_all_final_checkpoint_proofs_and_ordinary_tiny_union(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoints-actual-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            roots = [1, 2] * 8; run = recipe(tile=2)
            binding = {"source": identity(source), "nodes": 10, "edges": 9, "leaves": 5, "roots": roots}
            clades = campaign.groups.source_clades(source, roots)
            final = science = None; merged = {}; canonical = {}
            for config in campaign.CONFIGURATIONS:
                stride = config["publication_stride"]
                prefix = directory / f"stride-{stride}-{config['storage']}-{config['workers']}"
                command = campaign.groups.command_for(OPTIONS.anchored_retained_groups, source, config, run, roots, prefix)
                child = subprocess.run(command, capture_output=True, text=True, timeout=120)
                self.assertEqual(child.returncode, 0, child.stderr)
                packet = record(child, command); common, _ = campaign.groups.check_observation(packet, config, run, binding)
                if science is not None:
                    self.assertEqual(common["trajectories"], science)
                science = common["trajectories"]
                artifacts, checks = campaign.groups.audit_artifacts(prefix, config, run, packet["metrics"], binding, clades, tiny=True)
                self.assertEqual((len(artifacts), len(checks)), (179 if stride == 1 else 83, 64))
                self.assertEqual(sum("assignment" in check for check in checks), 64 if stride == 1 else 16)
                current = campaign.final_artifacts(artifacts, run)
                self.assertEqual(len(current), 32)
                if final is not None:
                    campaign.require_same_files(current, final, "final choices differ")
                final = current
                actual = {(item["kind"], item.get("logical_id"), item.get("wave")): Path(item["path"]) for item in artifacts}
                if stride in canonical:
                    campaign.require_same_files(actual, canonical[stride], "same-cadence byte mismatch")
                canonical[stride] = actual
                if config["storage"] == "chain" and config["workers"] == 1:
                    merged[stride] = (prefix, config)
                for key, value in ((campaign.P + "requested_publications", "0"),
                        (campaign.P + "publication_stride", "3"),
                        ("epoch_0_wave_0_sample_12_publication_status", "pending")):
                    damaged = copy.deepcopy(packet); damaged["metrics"][key] = value
                    with self.assertRaises((ValueError, KeyError), msg=key):
                        campaign.groups.check_observation(rescalar(damaged), config, run, binding)
                if stride == 4:
                    damaged = copy.deepcopy(packet)
                    damaged["metrics"]["epoch_0_wave_0_sample_12_publication_score_seconds"] = "0.001"
                    with self.assertRaises(ValueError):
                        campaign.groups.check_observation(rescalar(damaged), config, run, binding)
                    unexpected = Path(f"{prefix}.wave-0.12.working.pb"); unexpected.write_bytes(b"invented")
                    with self.assertRaises(ValueError):
                        campaign.groups.audit_artifacts(prefix, config, run, packet["metrics"], binding, clades, tiny=True)
                    unexpected.unlink()
            if OPTIONS.ogi:
                from test_merge_campaign import dump
                for stride, (prefix, config) in merged.items():
                    variants_dir = directory / f"variants-{stride}"; variants_dir.mkdir()
                    variants = campaign.tiny_variants(prefix, source, config, run, roots, variants_dir)
                    actual, _ = dump(OPTIONS.ogi, [Path(str(prefix) + ".merged.pb")], merge=False)
                    ordinary, _ = dump(OPTIONS.ogi, [source, *variants])
                    campaign.compare(actual, ordinary)

    @unittest.skipUnless(OPTIONS.anchored_retained_groups, "native executable not supplied")
    def test_cli_stride_bounds_precede_input_open(self):
        for stride in ("0", "5", "18446744073709551615", "nonsense"):
            child = subprocess.run([str(OPTIONS.anchored_retained_groups), "--roots", ",".join(map(str, [1, 2] * 8)),
                "--publication-stride", stride, "/must/not/open.pb"], capture_output=True, text=True, timeout=5)
            self.assertEqual(child.returncode, 2)
            self.assertNotIn("cannot open", child.stderr)

    def fake_context(self, directory, commands):
        program = directory / "native"; program.write_bytes(b"executable")
        source = directory / "source.pb"; write_fixture(source)
        prior = directory / "prior.json"; prior.write_text("{}")
        binding = {"proof_manifest": identity(prior), "datasets": {label: {"source": identity(source), "roots": roots,
            "nodes": 10, "edges": 9, "leaves": 5} for label, roots in campaign.groups.ROOTS.items()}}
        def fake_run(command, runner, timeout, address_space):
            commands.append(command)
            if "--save-prefix" in command:
                prefix = Path(command[command.index("--save-prefix") + 1]); stride = int(command[command.index("--publication-stride") + 1])
                for suffix in ("trials.tsv", "waves.tsv", "merged.pb"):
                    Path(str(prefix) + "." + suffix).write_bytes(suffix.encode() + bytes([stride]))
                for index, logical in enumerate(trajectory_ids(campaign.fixed_recipe())):
                    for suffix in ("initial.pb", "anchor.map", "boundary.tsv"):
                        Path(f"{prefix}.{logical}.{suffix}").write_bytes(suffix.encode() + bytes([logical]))
                    for local in range(4):
                        if not publication_requested({**campaign.fixed_recipe(), "publication_stride": stride}, local):
                            continue
                        wave = index // 4 * 4 + local
                        for suffix in ("working.pb", "fitch.pb"):
                            Path(f"{prefix}.wave-{wave}.{logical}.{suffix}").write_bytes(suffix.encode() + bytes([wave, logical]))
            metrics = {campaign.P + "total_seconds": "0.01"}
            return {"command": command, "returncode": 0, "timed_out": False, "stderr": "",
                "stdout": "".join(f"{key}\t{value}\n" for key, value in metrics.items()), "metrics": metrics,
                "native_measurements": {"process_wall_seconds": "0.02", "user_seconds": "0.01", "system_seconds": "0", "peak_rss_kib": "1"}}
        def fake_audit(prefix, *_):
            result = []
            for path in sorted(prefix.parent.glob(prefix.name + ".*")):
                suffix = path.name[len(prefix.name) + 1:]; fields = {}
                match = re.fullmatch(r"wave-(\d+)\.(\d+)\.(working|fitch)\.pb", suffix)
                if match:
                    fields = {"kind": "working" if match[3] == "working" else "assigned", "wave": int(match[1]), "logical_id": int(match[2])}
                else:
                    fields = {"kind": suffix}
                result.append({**fields, **identity(path)})
            return result, []
        def fake_variants(prefix, source_path, config, recipe, roots, destination):
            paths = []
            for index in range(publications({**recipe, "publication_stride": config["publication_stride"]})):
                path = destination / f"stride-{config['publication_stride']}-{index}.pb"; path.write_bytes(b"variant"); paths.append(path)
            return paths
        return program, prior, binding, fake_run, fake_audit, fake_variants

    def test_finite_preparation_measurement_all_cadences_and_exclusive_epochs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoints-protocol-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, fake_run, fake_audit, fake_variants = self.fake_context(directory, commands)
            output, evidence = directory / "rows.tsv", directory / "proof"
            flags = ["campaign", "--workload", str(program), "--runner", str(program), "--ogi", str(program),
                "--input-proof-manifest", str(prior), "--output", str(output), "--evidence-directory", str(evidence)]
            with patch.object(campaign, "run_command", side_effect=fake_run), patch.object(campaign, "immediate_binding", return_value=binding), \
                    patch.object(campaign, "build_identity", return_value={}), patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                    patch.object(campaign.groups, "source_clades", return_value={}), patch.object(campaign.groups, "check_observation", side_effect=lambda packet, *_: ({"trajectories": []}, packet["metrics"])), \
                    patch.object(campaign.groups, "audit_artifacts", side_effect=fake_audit), patch.object(campaign, "tiny_variants", side_effect=fake_variants), \
                    patch.object(campaign, "Graph"), patch.object(campaign, "compare") as comparison, redirect_stderr(io.StringIO()):
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertFalse(commands)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 0)
                manifest_path = Path(str(output) + ".manifest.json"); prepared = json.loads(manifest_path.read_text())
                self.assertEqual((prepared["status"], prepared["raw_records"], prepared["proof_artifacts"], prepared["generated_input_artifacts"]), ("prepared", 28, 3144, 80))
                self.assertEqual(comparison.call_count, 2)
                self.assertFalse(output.exists())
                self.assertEqual(len(commands), 28)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(json.loads(manifest_path.read_text()), prepared)
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 0)
                complete = json.loads(manifest_path.read_text())
                self.assertEqual((complete["status"], complete["raw_records"], complete["measured_rows"]), ("complete", 52, 16))
                with gzip.open(str(output) + ".runs.jsonl.gz", "rt") as stream:
                    raw = [json.loads(line) for line in stream]
                self.assertEqual([packet["raw_sequence"] for packet in raw], list(range(1, 53)))
                self.assertEqual([packet["configuration"] for packet in raw[-8:]], list(reversed(campaign.CONFIGURATIONS)))
                self.assertTrue(all("--save-prefix" not in command for command in commands[28:]))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(len(commands), 52)

    def test_failed_terminal_packet_is_retained_and_epoch_cannot_restart(self):
        with tempfile.TemporaryDirectory(prefix="ogi-checkpoints-failure-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, *_ = self.fake_context(directory, commands)
            output, evidence = directory / "rows.tsv", directory / "proof"
            flags = ["campaign", "--workload", str(program), "--runner", str(program), "--ogi", str(program),
                "--input-proof-manifest", str(prior), "--output", str(output), "--evidence-directory", str(evidence), "--phase", "prepare"]
            packet = {"command": ["failed"], "returncode": -15, "timed_out": True, "stdout": "", "stderr": "retained failure", "metrics": {}, "native_measurements": {}}
            with patch.object(campaign, "run_command", return_value=packet), patch.object(campaign, "immediate_binding", return_value=binding), \
                    patch.object(campaign, "build_identity", return_value={}), patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                    patch.object(campaign.groups, "source_clades", return_value={}), patch.object(sys, "argv", flags), redirect_stderr(io.StringIO()):
                self.assertEqual(campaign.main(), 1)
            with gzip.open(str(output) + ".runs.jsonl.gz", "rt") as stream:
                raw = [json.loads(line) for line in stream]
            self.assertEqual(len(raw), 1); self.assertEqual(raw[0]["stderr"], "retained failure"); self.assertTrue(raw[0]["timed_out"])
            failure = json.loads(Path(str(output) + ".failure.json").read_text())
            self.assertEqual((failure["status"], failure["raw_records"]), ("failed", 1))
            self.assertEqual(failure["raw_failure_identity"], identity(Path(str(output) + ".runs.jsonl.gz")))


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], *REMAINING])
