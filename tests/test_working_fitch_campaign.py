#!/usr/bin/env python3
"""Bounded real CLI checks plus finite, mocked acquisition bookkeeping."""
import argparse
import copy
from contextlib import redirect_stderr
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark_working_fitch as campaign
from benchmark_sampling_spr import logical_ids, tiny_fixture
from benchmark_spr import identity
from test_sampling_export_campaign import record


def recipe(genomes="shared", moves=4):
    result = campaign.fixed_recipe()
    result.update(genomes=genomes, moves=moves, source_bytes=32 << 20,
                  working_bytes=32 << 20, score_bytes=64 << 20,
                  controller_bytes=8 << 20, aggregate_bytes=512 << 20)
    return result


class WorkingFitchCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        child = subprocess.run(list(map(str, command)), text=True, capture_output=True, timeout=60)
        self.assertEqual(child.returncode == 0, okay, child.stderr)
        return child

    def test_strict_decimal_boundaries_before_input(self):
        cases = (
            ("empty", ["--spr-seed", ""], False),
            ("plus", ["--spr-seed", "+1"], False),
            ("minus", ["--spr-seed", "-1"], False),
            ("leading_space", ["--spr-seed", " 1"], False),
            ("trailing_space", ["--spr-seed", "1 "], False),
            ("late_nondigit", ["--spr-seed", "1x"], False),
            ("overflow", ["--spr-seed", "18446744073709551616"], False),
            ("radix_prefix", ["--spr-seed", "0x1"], False),
            ("seed_zero", ["--spr-seed", "0"], True),
            ("seed_maximum", ["--spr-seed", "18446744073709551615"], True),
            ("leading_zero_worker", ["--workers", "01"], True),
            ("worker_maximum", ["--workers", "64"], True),
            ("worker_zero", ["--workers", "0"], False),
            ("worker_over_maximum", ["--workers", "65"], False),
            ("local_domain_zero", ["--moves", "0"], True),
            ("local_domain_over_maximum", ["--moves", "65"], False),
            ("last_sample_exact", ["--sample-start", "18446744073709551615", "--samples", "1"], True),
            ("last_sample_overflow", ["--sample-start", "18446744073709551615"], False),
        )
        children, completed = 0, False
        try:
            with tempfile.TemporaryDirectory(prefix="ogi-working-fitch-decimal-") as temporary:
                absent = Path(temporary) / "nonexistent-input.pb"
                self.assertFalse(absent.exists())
                for name, flags, accepted in cases:
                    children += 1
                    child = self.invoke([OPTIONS.working_fitch, *flags, absent], okay=False)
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
            print(json.dumps({"case": "working-fitch-strict-decimal-new-cases", "cli_invocations": children,
                              "expected_cli_invocations": len(cases), "completed": completed}))
            if completed:
                self.assertEqual(children, len(cases))

    def test_all_modes_backings_genomes_workers_and_source_orders(self):
        with tempfile.TemporaryDirectory(prefix="ogi-working-fitch-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"; source.write_bytes(tiny_fixture(reordered))
                before = source.read_bytes(); canonical = common_canonical = output_canonical = None
                binding = {"nodes": 8, "edges": 12, "leaves": 3}
                for genomes in ("shared", "copied"):
                    run = recipe(genomes)
                    for config in campaign.CONFIGURATIONS:
                        prefix = directory / f"{reordered}-{genomes}-{config['storage']}-{config['workers']}-{config['mode']}"
                        command = campaign.command_for(OPTIONS.working_fitch, source, config, run, prefix)
                        packet = record(self.invoke(command), command)
                        common, stable = campaign.check_observation(packet, config, run, binding)
                        self.assertTrue(stable)
                        if common_canonical is None:
                            common_canonical = common
                        self.assertEqual(common, common_canonical)
                        artifacts, checks = campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, tiny=True)
                        self.assertEqual(len(artifacts), 9 if config["mode"] == "snapshot" else 5)
                        self.assertEqual(len(checks), 8 if config["mode"] == "snapshot" else 4)
                        actual = {item["logical_id"]: Path(item["path"]).read_bytes()
                                  for item in artifacts if item["kind"] == "working"}
                        if canonical is None:
                            canonical = actual
                        self.assertEqual(actual, canonical)
                        if config["mode"] == "snapshot":
                            outputs = {item["logical_id"]: Path(item["path"]).read_bytes()
                                       for item in artifacts if item["kind"] == "fitch"}
                            if output_canonical is None:
                                output_canonical = outputs
                            self.assertEqual(outputs, output_canonical)
                        self.assertEqual(source.read_bytes(), before)
                        self.assertGreaterEqual(campaign.observation(packet)["total_seconds"], 0)

    def test_zero_moves_corrupt_science_and_exclusive_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-working-fitch-audit-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(tiny_fixture())
            run = recipe(moves=0); binding = {"nodes": 8, "edges": 12, "leaves": 3}
            for mode in ("snapshot", "direct"):
                config = {"mode": mode, "storage": "chain", "workers": 4}; prefix = directory / mode
                command = campaign.command_for(OPTIONS.working_fitch, source, config, run, prefix)
                packet = record(self.invoke(command), command)
                campaign.check_observation(packet, config, run, binding)
                campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, tiny=True)
                for key, value in (("sample_12_fitch_score", "999"), ("sample_12_fitch_ua_score", "999"),
                                   ("sample_12_fitch_dp_passes", "3"), ("sample_12_spr_initial_rng_state", "0"),
                                   ("working_fitch_total_seconds", "nan")):
                    damaged = copy.deepcopy(packet); damaged["metrics"][key] = value
                    damaged["stdout"] = "".join(f"{name}\t{item}\n" for name, item in damaged["metrics"].items())
                    with self.assertRaises((ValueError, KeyError), msg=key):
                        campaign.check_observation(damaged, config, run, binding)
                duplicate = copy.deepcopy(packet); duplicate["stdout"] += "working_fitch_total_seconds\t0\n"
                with self.assertRaises(ValueError):
                    campaign.check_observation(duplicate, config, run, binding)
                protected = Path(f"{prefix}.12.working.pb"); good = protected.read_bytes()
                self.invoke(command, False)
                self.assertEqual(protected.read_bytes(), good)
                wrong = directory / f"wrong-score-{mode}.pb"; wrong.write_bytes(good)
                with self.assertRaises(ValueError):
                    campaign.tiny_sankoff(wrong, 999, 0)
                if mode == "snapshot":
                    output = Path(f"{prefix}.12.fitch.pb"); original = output.read_bytes()
                    tree = campaign.parse_sparse_tree(output); weight = tree["edges"][0][6]
                    broken = directory / "broken-weight.pb"
                    broken.write_bytes(original.replace(b"\x35" + weight, b"\x35" + struct.pack("<f", 42.0), 1))
                    self.assertNotEqual(broken.read_bytes(), original)
                    with self.assertRaises(ValueError):
                        campaign.check_fitch_output(protected, broken, packet["metrics"]["sample_12_fitch_score"],
                                                    packet["metrics"]["sample_12_fitch_ua_score"])

    def test_literal_paths_reload_and_late_transcript_collision(self):
        with tempfile.TemporaryDirectory(prefix="ogi-working % {paths}-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            original = tiny_fixture()
            source.write_bytes(original)
            run = recipe(moves=0)
            run.update(count=1, start=12)
            config = {"mode": "snapshot", "storage": "chain", "workers": 1}
            binding = {"nodes": 8, "edges": 12, "leaves": 3}
            prefix = directory / "Working prefix % {success}"
            command = campaign.command_for(OPTIONS.working_fitch, source, config, run, prefix)
            packet = record(self.invoke(command), command)
            campaign.check_observation(packet, config, run, binding)
            artifacts, checks = campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, tiny=True)
            working, fitted, transcript = (Path(f"{prefix}.12.working.pb"),
                                           Path(f"{prefix}.12.fitch.pb"), Path(f"{prefix}.moves.tsv"))
            self.assertEqual({Path(item["path"]) for item in artifacts}, {working, fitted, transcript})
            self.assertEqual(len(checks), 2)
            retained = {path: path.read_bytes() for path in (working, fitted, transcript)}
            for path in (working, fitted):
                tree = campaign.parse_sparse_tree(path)
                reload_binding = {"nodes": len(tree["nodes"]), "edges": len(tree["edges"]), "leaves": 3}
                reload_command = campaign.command_for(OPTIONS.working_fitch, path, config, run)
                reloaded = record(self.invoke(reload_command), reload_command)
                campaign.check_observation(reloaded, config, run, reload_binding)
            self.assertEqual({path: path.read_bytes() for path in retained}, retained)
            self.assertEqual(source.read_bytes(), original)

            blocked = directory / "Working prefix % {late collision}"
            earlier = (Path(f"{blocked}.12.working.pb"), Path(f"{blocked}.12.fitch.pb"))
            sentinel_path = Path(f"{blocked}.moves.tsv")
            sentinel = b"old transcript\x00 % {held}\xff"
            sentinel_path.write_bytes(sentinel)
            failed = self.invoke(campaign.command_for(OPTIONS.working_fitch, source, config, run, blocked), False)
            self.assertEqual(failed.returncode, 1)
            self.assertTrue(failed.stderr.startswith(
                "ogi_phylo_working_fitch: cannot exclusively create working Fitch transcript (code "), failed.stderr)
            self.assertEqual(set(directory.glob(blocked.name + ".*")), {*earlier, sentinel_path})
            self.assertEqual(earlier[0].read_bytes(), retained[working])
            self.assertEqual(earlier[1].read_bytes(), retained[fitted])
            self.assertEqual(sentinel_path.read_bytes(), sentinel)
            self.assertEqual(source.read_bytes(), original)

    def test_invalid_flags_and_scoring_caps(self):
        with tempfile.TemporaryDirectory(prefix="ogi-working-fitch-invalid-") as temporary:
            directory = Path(temporary); absent = directory / "must-not-open.pb"
            for flags in (["--mode", "bad"], ["--workers", "0"], ["--samples", "0"], ["--moves", "65"],
                          ["--attempts", "0"], ["--score-bytes", "0"], ["--max-nodes", "0"],
                          ["--max-leaves", "0"], ["--tile-sites", "0"]):
                child = self.invoke([OPTIONS.working_fitch, *flags, absent], False)
                self.assertNotIn("cannot open input", child.stderr)
            source = directory / "source.pb"; source.write_bytes(tiny_fixture())
            for mode in ("direct", "snapshot"):
                config = {"mode": mode, "storage": "chain", "workers": 4}
                for caps in ({"max_nodes": 2}, {"max_leaves": 2}, {"max_active_sites": 0}, {"max_node_site_work": 1}):
                    run = recipe(); run.update(caps)
                    self.invoke(campaign.command_for(OPTIONS.working_fitch, source, config, run), False)

    def test_separate_finite_prepare_measure_journals_and_no_timed_exports(self):
        # Bookkeeping uses synthetic children only; science is tested above on
        # actual CLI bytes. No mock packet is ever published as native evidence.
        with tempfile.TemporaryDirectory(prefix="ogi-working-fitch-driver-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(b"fixture")
            output, evidence = directory / "rows.tsv", directory / "proof"
            executable = directory / "program"; executable.write_bytes(b"fixture executable")
            retained = directory / "retained.json"; retained.write_text("{}")
            binding = {"proof_manifest": identity(retained), "datasets": {
                label: {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3} for label in ("tiny", "real10k")}}
            commands = []

            def fake_run(command, runner, timeout, address_space):
                commands.append(command)
                if "--save-prefix" in command:
                    prefix = Path(command[command.index("--save-prefix") + 1])
                    for logical in logical_ids(campaign.fixed_recipe()):
                        Path(f"{prefix}.{logical}.working.pb").write_bytes(b"working" + bytes([logical]))
                        if command[command.index("--mode") + 1] == "snapshot":
                            Path(f"{prefix}.{logical}.fitch.pb").write_bytes(b"fitch" + bytes([logical]))
                    Path(str(prefix) + ".moves.tsv").write_text("moves\n")
                values = {"working_fitch_total_seconds": "0.01", "frozen_mode": command[command.index("--mode") + 1]}
                return {"command": command, "returncode": 0, "timed_out": False,
                    "stdout": "".join(f"{key}\t{value}\n" for key, value in values.items()), "stderr": "", "metrics": values,
                    "native_measurements": {"process_wall_seconds": "0.02", "user_seconds": "0.01", "system_seconds": "0", "peak_rss_kib": "1"}}

            def fake_audit(prefix, config, run, values, inherited, tiny):
                artifacts = []
                for path in sorted(prefix.parent.glob(prefix.name + ".*")):
                    kind = "moves" if path.name.endswith(".moves.tsv") else "working" if path.name.endswith(".working.pb") else "fitch"
                    artifacts.append({"kind": kind, **identity(path),
                        **({"logical_id": int(path.name.rsplit(".", 3)[1])} if kind != "moves" else {})})
                return artifacts, []

            flags = ["campaign", "--workload", str(executable), "--runner", str(executable),
                "--input-proof-manifest", str(retained), "--output", str(output), "--evidence-directory", str(evidence)]
            with patch.object(campaign, "run_command", side_effect=fake_run), \
                    patch.object(campaign, "immediate_binding", return_value=binding), \
                    patch.object(campaign, "build_identity", return_value={}), \
                    patch.object(campaign, "source_identity", side_effect=lambda path: {"directory": str(path), "commit": "fixture", "source_sha256": {}}), \
                    patch.object(campaign, "check_observation", side_effect=lambda packet, *_: ({}, packet["metrics"])), \
                    patch.object(campaign, "audit_artifacts", side_effect=fake_audit), redirect_stderr(io.StringIO()):
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertFalse(commands)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 0)
                manifest = json.loads(Path(str(output) + ".manifest.json").read_text())
                self.assertEqual((manifest["status"], manifest["raw_records"], manifest["proof_artifacts"]), ("prepared", 16, 112))
                self.assertFalse(output.exists())
                self.assertTrue(all("--save-prefix" in command for command in commands))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 0)
                self.assertEqual(len(commands), 48)
                self.assertTrue(all("--save-prefix" not in command for command in commands[16:]))
                manifest = json.loads(Path(str(output) + ".manifest.json").read_text())
                self.assertEqual((manifest["status"], manifest["measured_rows"], manifest["raw_records"]), ("complete", 24, 48))
                raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                self.assertEqual([row["raw_sequence"] for row in raw], list(range(1, 49)))
                self.assertEqual([row["configuration"] for row in raw[32:40]], list(reversed(campaign.CONFIGURATIONS)))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(len(commands), 48)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--working-fitch", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
