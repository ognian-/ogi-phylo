#!/usr/bin/env python3
"""Actual bounded trajectory proofs plus finite mocked acquisition bookkeeping."""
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
import benchmark_retained_spr as campaign
from benchmark_sampling_spr import tiny_fixture
from benchmark_spr import identity
from test_sampling_export_campaign import record


def recipe(genomes="shared", trials=8):
    result = campaign.fixed_recipe()
    result.update(genomes=genomes, trials=trials, source_bytes=32 << 20,
        working_bytes=32 << 20, score_bytes=64 << 20, controller_bytes=8 << 20,
        merge_bytes=64 << 20, output_bytes=64 << 20, aggregate_bytes=768 << 20)
    return result


class RetainedSprCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        child = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=60)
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
            ("local_domain_zero", ["--trials", "0"], False),
            ("local_domain_over_maximum", ["--trials", "65"], False),
            ("last_sample_exact", ["--sample-start", "18446744073709551615", "--samples", "1"], True),
            ("last_sample_overflow", ["--sample-start", "18446744073709551615"], False),
        )
        children, completed = 0, False
        try:
            with tempfile.TemporaryDirectory(prefix="ogi-retained-spr-decimal-") as temporary:
                absent = Path(temporary) / "nonexistent-input.pb"
                self.assertFalse(absent.exists())
                for name, flags, accepted in cases:
                    children += 1
                    child = self.invoke([OPTIONS.retained_spr, *flags, absent], okay=False)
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
            print(json.dumps({"case": "retained-spr-strict-decimal-new-cases", "cli_invocations": children,
                              "expected_cli_invocations": len(cases), "completed": completed}))
            if completed:
                self.assertEqual(children, len(cases))

    def test_actual_all_modes_backings_genomes_workers_and_source_orders(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-spr-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                source = directory / f"source-{reordered}.pb"; source.write_bytes(tiny_fixture(reordered))
                original = source.read_bytes(); canonical = common_canonical = None
                binding = {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3}
                for genomes in ("shared", "copied"):
                    run = recipe(genomes)
                    for config in campaign.TINY_CONFIGURATIONS:
                        prefix = directory / f"{reordered}-{genomes}-{config['storage']}-{config['workers']}-{config['mode']}"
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
                        self.assertEqual(sum(item["accepted"] + item["ties"] + item["worse"] for item in checks), 32)
                        actual = {(item["kind"], item.get("logical_id")): Path(item["path"]).read_bytes() for item in artifacts}
                        if canonical is None:
                            canonical = actual
                        self.assertEqual(actual, canonical)
                        self.assertEqual(source.read_bytes(), original)
                        self.assertGreaterEqual(campaign.observation(packet)["total_seconds"], 0)

    def test_corrupt_journal_scores_rng_decisions_weights_and_exclusive_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-audit-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(tiny_fixture())
            run = recipe(); binding = {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3}
            for mode in ("direct", "snapshot"):
                config = {"mode": mode, "storage": "chain", "workers": 4}; prefix = directory / mode
                command = campaign.command_for(OPTIONS.retained_spr, source, config, run, prefix)
                packet = record(self.invoke(command), command); values = packet["metrics"]
                campaign.check_observation(packet, config, run, binding)
                campaign.audit_artifacts(prefix, config, run, values, binding, tiny=True)
                common, stable = campaign.check_observation(packet, config, run, binding)
                different_time = copy.deepcopy(packet)
                different_time["metrics"]["retained_spr_consumer_seconds"] = str(float(values["retained_spr_consumer_seconds"]) + 1)
                different_time["metrics"]["retained_spr_total_seconds"] = str(float(values["retained_spr_total_seconds"]) + 1)
                different_time["stdout"] = "".join(f"{key}\t{value}\n" for key, value in different_time["metrics"].items())
                self.assertEqual(campaign.check_observation(different_time, config, run, binding), (common, stable))
                rows = campaign.trial_rows(values, run); initial = Path(f"{prefix}.12.initial.pb")
                sample = [row for row in rows if row["id"] == 12]
                for field, change in (("candidate_score", 999), ("state_after", 0), ("new_parent", 999),
                                      ("node_slots", 999), ("accepted", 1 - sample[0]["accepted"]),
                                      ("removed_edge_0", 999)):
                    damaged = copy.deepcopy(sample); damaged[0][field] = change
                    with self.assertRaises(ValueError, msg=field):
                        campaign.replay(initial, damaged, values, 12, run, tiny=True)
                bad = copy.deepcopy(packet); bad["metrics"]["retained_spr_total_seconds"] = "nan"
                bad["stdout"] = "".join(f"{name}\t{value}\n" for name, value in bad["metrics"].items())
                with self.assertRaises(ValueError):
                    campaign.check_observation(bad, config, run, binding)
                duplicate = copy.deepcopy(packet); duplicate["stdout"] += "retained_spr_total_seconds\t0\n"
                with self.assertRaises(ValueError):
                    campaign.check_observation(duplicate, config, run, binding)
                protected = Path(str(prefix) + ".trials.tsv"); good = protected.read_bytes()
                self.invoke(command, False); self.assertEqual(protected.read_bytes(), good)
                protected.write_bytes(good + b"corruption\n")
                with self.assertRaises(ValueError):
                    campaign.audit_artifacts(prefix, config, run, values, binding, tiny=True)
                protected.write_bytes(good)
                state, _ = campaign.replay(initial, sample, values, 12, run, tiny=True)
                working = Path(f"{prefix}.12.working.pb"); original = working.read_bytes()
                tree = campaign.parse_sparse_tree(working); weight = tree["edges"][0][6]
                damaged = directory / f"weight-{mode}.pb"
                damaged.write_bytes(original.replace(b"\x35" + weight, b"\x35" + struct.pack("<f", 42.0), 1))
                self.assertNotEqual(original, damaged.read_bytes())
                with self.assertRaises(ValueError):
                    campaign.check_final_working(state, damaged)

    def test_invalid_flags_and_work_caps(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-caps-") as temporary:
            directory = Path(temporary); absent = directory / "must-not-open.pb"
            for flags in (["--mode", "bad"], ["--workers", "0"], ["--samples", "0"], ["--trials", "65"],
                          ["--attempts", "0"], ["--score-bytes", "0"], ["--merge-bytes", "0"],
                          ["--output-bytes", "0"], ["--max-nodes", "0"], ["--tile-sites", "0"]):
                child = self.invoke([OPTIONS.retained_spr, *flags, absent], False)
                self.assertNotIn("cannot open input", child.stderr)
            source = directory / "source.pb"; source.write_bytes(tiny_fixture())
            for mode in ("direct", "snapshot"):
                config = {"mode": mode, "storage": "chain", "workers": 4}
                for caps in ({"max_nodes": 2}, {"max_leaves": 2}, {"max_active_sites": 0},
                             {"max_node_site_work": 1}, {"aggregate_bytes": 1}):
                    run = recipe(); run.update(caps)
                    self.invoke(campaign.command_for(OPTIONS.retained_spr, source, config, run), False)

    def test_separate_finite_epochs_reverse_order_and_no_timed_exports(self):
        # Synthetic children exercise bookkeeping only; no mock record becomes
        # retained native benchmark evidence. Actual science is exercised above.
        with tempfile.TemporaryDirectory(prefix="ogi-retained-driver-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; source.write_bytes(b"source")
            executable = directory / "program"; executable.write_bytes(b"program")
            prior = directory / "prior.json"; prior.write_text("{}")
            output, evidence = directory / "rows.tsv", directory / "proof"
            binding = {"proof_manifest": identity(prior), "datasets": {
                label: {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3} for label in ("tiny", "real10k")}}
            commands = []

            def fake_run(command, runner, timeout, address_space):
                commands.append(command)
                if "--save-prefix" in command:
                    prefix = Path(command[command.index("--save-prefix") + 1])
                    Path(str(prefix) + ".trials.tsv").write_bytes(b"trials\n")
                    Path(str(prefix) + ".merged.pb").write_bytes(b"merged")
                    for logical in campaign.logical_ids(campaign.fixed_recipe()):
                        for kind in ("initial", "working", "fitch"):
                            Path(f"{prefix}.{logical}.{kind}.pb").write_bytes(kind.encode() + bytes([logical]))
                values = {"retained_spr_total_seconds": "0.01", "frozen_mode": command[command.index("--mode") + 1]}
                return {"command": command, "returncode": 0, "timed_out": False,
                    "stdout": "".join(f"{key}\t{value}\n" for key, value in values.items()), "stderr": "", "metrics": values,
                    "native_measurements": {"process_wall_seconds": "0.02", "user_seconds": "0.01", "system_seconds": "0", "peak_rss_kib": "1"}}

            def fake_audit(prefix, config, run, values, inherited, tiny):
                artifacts = []
                for path in sorted(prefix.parent.glob(prefix.name + ".*")):
                    if path.name.endswith(".trials.tsv"):
                        kind, logical = "trials", None
                    elif path.name.endswith(".merged.pb"):
                        kind, logical = "merged", None
                    else:
                        logical, kind, _ = path.name.rsplit(".", 3)[1:]
                        logical = int(logical)
                    artifacts.append({"kind": kind, **identity(path), **({"logical_id": logical} if logical is not None else {})})
                return artifacts, []

            flags = ["campaign", "--workload", str(executable), "--runner", str(executable), "--input-proof-manifest", str(prior),
                     "--output", str(output), "--evidence-directory", str(evidence)]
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
                self.assertEqual((manifest["status"], manifest["raw_records"], manifest["proof_artifacts"]), ("prepared", 12, 168))
                self.assertFalse(output.exists()); self.assertTrue(all("--save-prefix" in command for command in commands))
                self.assertEqual(sum(command[command.index("--workers") + 1] == "1" for command in commands), 4)
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 0)
                self.assertEqual(len(commands), 24)
                self.assertTrue(all("--save-prefix" not in command for command in commands[12:]))
                manifest = json.loads(Path(str(output) + ".manifest.json").read_text())
                self.assertEqual((manifest["status"], manifest["measured_rows"], manifest["raw_records"]), ("complete", 8, 24))
                raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                self.assertEqual([item["raw_sequence"] for item in raw], list(range(1, 25)))
                self.assertEqual([item["configuration"] for item in raw[20:24]], list(reversed(campaign.CONFIGURATIONS)))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(len(commands), 24)

    def test_failed_native_child_is_retained_before_validation(self):
        with tempfile.TemporaryDirectory(prefix="ogi-retained-failure-") as temporary:
            directory = Path(temporary); program = directory / "program"; program.write_bytes(b"program")
            source = directory / "source"; source.write_bytes(b"source")
            prior = directory / "prior.json"; prior.write_text("{}")
            binding = {"proof_manifest": identity(prior), "datasets": {
                label: {"source": identity(source), "nodes": 8, "edges": 12, "leaves": 3} for label in ("tiny", "real10k")}}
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
