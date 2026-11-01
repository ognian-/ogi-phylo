#!/usr/bin/env python3
"""Small exact campaign for working-tree ingestion, never a real dense DAG."""
import argparse
import copy
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_sampling_session import prove_tiny
from benchmark_sampling_spr import (audit_artifacts as audit_spr_artifacts,
    check_observation as check_spr_observation, command_for as spr_command,
    logical_ids, tiny_fixture, transcript)
from benchmark_sampling_view import command_for as sample_command, scientific_signature
from benchmark_spr_merge import (CONFIGURATIONS, audit_artifacts, check_observation,
    command_for, observation, ordinary_command, prove_tiny_merge, tiny_projection)
from scored_spr_evidence import keyed_seed
from test_sampling_campaign import metrics
from test_sampling_export_campaign import record
from test_sampling_spr_campaign import independent_replay


def recipe(genomes="shared", moves=4):
    return {"waves": 1, "width": 4, "count": 4, "start": 12, "seed": 1979,
            "genomes": genomes, "moves": moves, "spr_moves": moves, "spr_seed": 2718,
            "attempts": 1000, "spr_attempts": 1000, "source_bytes": 32 << 20,
            "job_bytes": 32 << 20, "merge_bytes": 64 << 20, "output_bytes": 64 << 20,
            "controller_bytes": 8 << 20, "aggregate_bytes": 512 << 20}


class SprMergeCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode == 0, okay, result.stderr)
        return result

    def prepare(self, directory, run, reordered=False):
        source = directory / "source.pb"
        source.write_bytes(tiny_fixture(reordered))
        config = {"mode": "owned", "storage": "chain", "workers": 1}
        initial = directory / "initial"
        packet = record(self.invoke(sample_command(OPTIONS.ogi, source, config, run, initial)), [])
        binding = {"nodes": 8, "edges": 12, "leaves": 3,
                   "scientific_signature": scientific_signature(packet["metrics"], run), "variants": []}
        for logical in logical_ids(run):
            prove_tiny(source, Path(f"{initial}.sample-{logical}.pb"),
                       Path(f"{initial}.sample-{logical}.map"), run["seed"], logical)
        prefix = directory / "variant"
        packet = record(self.invoke(spr_command(OPTIONS.ogi, source, config, run, prefix)), [])
        common, _ = check_spr_observation(packet, config, run, binding, exported=True)
        binding["common_signature"] = common
        artifacts = audit_spr_artifacts(prefix, run, packet["metrics"], write_logs=True)
        for logical in logical_ids(run):
            final = Path(f"{prefix}.sample-{logical}.spr.pb")
            moves = transcript(packet["metrics"], logical, run["moves"])
            independent_replay(Path(f"{initial}.sample-{logical}.pb"), final, moves,
                               keyed_seed(run["spr_seed"], logical), run["attempts"])
            binding["variants"].append({"logical_id": logical, "transcript": moves,
                "native": next(item for item in artifacts if item["logical_id"] == logical and item["kind"] == "snapshot")})
        canonical = directory / "ordinary.pb"
        self.invoke(ordinary_command(OPTIONS.ogi, binding, run, canonical))
        proof = prove_tiny_merge([Path(item["native"]["path"]) for item in binding["variants"]], canonical)
        self.assertEqual(proof["source_node_occurrences"], sum(int(common[f"sample_{i}_spr_working_live_nodes"]) for i in logical_ids(run)))
        return source, binding, canonical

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
            with tempfile.TemporaryDirectory(prefix="ogi-spr-merge-decimal-") as temporary:
                absent = Path(temporary) / "nonexistent-input.pb"
                self.assertFalse(absent.exists())
                for name, flags, accepted in cases:
                    children += 1
                    child = self.invoke([OPTIONS.spr_merge, *flags, absent], okay=False)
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
            print(json.dumps({"case": "spr-merge-strict-decimal-new-cases", "cli_invocations": children,
                              "expected_cli_invocations": len(cases), "completed": completed}))
            if completed:
                self.assertEqual(children, len(cases))

    def test_two_source_orders_genome_backings_workers_and_ingestion_modes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-merge-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                target = directory / str(reordered); target.mkdir()
                source, binding, canonical = self.prepare(target, recipe(), reordered)
                before = source.read_bytes()
                common_canonical = None
                for genomes in ("shared", "copied"):
                    run = recipe(genomes)
                    for config in CONFIGURATIONS:
                        prefix = target / f"{genomes}-{config['storage']}-{config['workers']}-{config['mode']}"
                        command = command_for(OPTIONS.spr_merge, source, config, run, prefix)
                        packet = record(self.invoke(command), command)
                        common, _ = check_observation(packet, config, run, binding, exported=True)
                        if common_canonical is None:
                            common_canonical = common
                        self.assertEqual(common, common_canonical)
                        self.assertEqual(len(audit_artifacts(prefix, run, packet["metrics"], canonical)), 2)
                        prove_tiny_merge([Path(item["native"]["path"]) for item in binding["variants"]],
                                         Path(str(prefix) + ".merged.pb"))
                        self.assertIn("spr_merge_total_seconds", observation(packet, config, run))
                        self.assertEqual(source.read_bytes(), before)

    def test_zero_moves_preserves_float_ties_and_exact_projection(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-merge-zero-") as temporary:
            directory = Path(temporary)
            run = recipe(moves=0)
            source, binding, canonical = self.prepare(directory, run)
            for mode in ("direct", "snapshot"):
                config = {"mode": mode, "storage": "chain", "workers": 4}
                prefix = directory / mode
                packet = record(self.invoke(command_for(OPTIONS.spr_merge, source, config, run, prefix)), [])
                check_observation(packet, config, run, binding, exported=True)
                audit_artifacts(prefix, run, packet["metrics"], canonical)
            # No equal-float normalization: minima must preserve the first
            # encoded sign of zero, exactly as the serial merge contract does.
            projected = tiny_projection([Path(item["native"]["path"]) for item in binding["variants"]])
            weights = list(projected["owner_edges"].values())
            self.assertIn(struct.pack("<f", -0.0), weights)

    def test_checker_requires_full_science_transcripts_counts_and_resources(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-merge-checker-") as temporary:
            directory = Path(temporary)
            run = recipe()
            source, binding, _ = self.prepare(directory, run)
            config = {"mode": "direct", "storage": "chain", "workers": 4}
            packet = record(self.invoke(command_for(OPTIONS.spr_merge, source, config, run)), [])
            check_observation(packet, config, run, binding)
            # A missing, different, duplicate, or non-finite scalar is not a
            # successful proof merely because a diagnostic digest still agrees.
            changes = [("sample_12_selection_signature", "0"), ("sample_12_spr_completed_moves", "3"),
                       ("sample_12_spr_move_1_src", "999"), ("sample_12_spr_working_inventory_growths", "1"),
                       ("sample_12_spr_initial_rng_state", "0"), ("spr_merge_total_seconds", "nan")]
            for key, value in changes:
                broken = copy.deepcopy(packet); broken["metrics"][key] = value
                broken["stdout"] = "".join(f"{name}\t{item}\n" for name, item in broken["metrics"].items())
                with self.assertRaises((ValueError, KeyError), msg=key):
                    check_observation(broken, config, run, binding)
            for key in ("sample_12_spr_move_1_src", "sample_12_spr_final_rng_state", "spr_merge_total_seconds"):
                broken = copy.deepcopy(packet); del broken["metrics"][key]
                broken["stdout"] = "".join(f"{name}\t{item}\n" for name, item in broken["metrics"].items())
                with self.assertRaises((ValueError, KeyError), msg=key):
                    check_observation(broken, config, run, binding)
            duplicate = copy.deepcopy(packet); duplicate["stdout"] += "spr_merge_total_seconds\t0\n"
            with self.assertRaises(ValueError):
                check_observation(duplicate, config, run, binding)

    def test_actual_tiny_weight_and_sample_corruption_are_rejected(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-merge-oracle-") as temporary:
            directory = Path(temporary)
            _, binding, canonical = self.prepare(directory, recipe())
            inputs = [Path(item["native"]["path"]) for item in binding["variants"]]
            good = canonical.read_bytes()
            from test_sampling_campaign import parse_native
            first_weight = parse_native(canonical)["edges"][0][6]
            variants = (good.replace(b"\x35" + first_weight, b"\x35" + struct.pack("<f", 42.0), 1),
                        good.replace(b"leafA", b"other", 1))
            for index, contents in enumerate(variants):
                self.assertNotEqual(contents, good)
                damaged = directory / f"bad-{index}.pb"; damaged.write_bytes(contents)
                with self.assertRaises(ValueError):
                    prove_tiny_merge(inputs, damaged)

    def test_invalid_flags_and_exclusive_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-merge-errors-") as temporary:
            directory = Path(temporary)
            missing = directory / "must-not-open.pb"
            for flags in (["--mode", "invalid"], ["--workers", "0"], ["--samples", "0"],
                          ["--moves", "65"], ["--attempts", "0"], ["--source-bytes", "0"]):
                failed = self.invoke([OPTIONS.spr_merge, *flags, missing], False)
                self.assertNotIn("cannot open input", failed.stderr)
            for flags in (["--merge-save", directory / "invalid.pb"],
                          ["--merge", "--merge-save", directory / "invalid.pb", "--dump"]):
                failed = self.invoke([OPTIONS.ogi, "--format", "native", *flags, missing], False)
                self.assertNotIn("cannot open input", failed.stderr)
            run = recipe()
            source, binding, canonical = self.prepare(directory, run)
            prefix = directory / "blocked"
            protected = Path(str(prefix) + ".merged.pb"); protected.write_bytes(b"preexisting")
            config = {"mode": "direct", "storage": "chain", "workers": 4}
            failed = self.invoke(command_for(OPTIONS.spr_merge, source, config, run, prefix), False)
            self.assertEqual(protected.read_bytes(), b"preexisting")
            values = metrics(failed.stdout)
            self.assertEqual(values["spr_merge_graphs_added"], "4")
            for logical in logical_ids(run):
                self.assertEqual(values[f"sample_{logical}_spr_status"], "succeeded")
            old = canonical.read_bytes()
            self.invoke(ordinary_command(OPTIONS.ogi, binding, run, canonical), False)
            self.assertEqual(canonical.read_bytes(), old)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--spr-merge", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
