#!/usr/bin/env python3
"""Independent exact SPR replay and actual-larch merge integration evidence."""

import argparse
import csv
from io import BytesIO
import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from benchmark_spr import OUTPUT_SIGNATURE_KEYS, check_spr, emission_steps, files_equal, run_command
from compare_loaders import compare
from generate_workloads import reference_sequence, write_native
from test_conversion import mat_fixture
from test_merge_campaign import assert_merge_add_metrics, dump, tree_count_and_validate


def metrics(stdout):
    return dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)


class SprCampaign(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-phylo-spr-evidence-")
        cls.directory = Path(cls.temporary.name)
        cls.native = cls.directory / "base.pb"
        value = BytesIO()
        write_native(value, 16, "balanced", reference_sequence(64), 1979)
        cls.native.write_bytes(value.getvalue())

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def run_spr(self, name, storage="chain", genomes="shared", moves=8, every=4, merge=True):
        prefix = self.directory / name
        log = self.directory / (name + ".moves.tsv")
        command = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes,
            "--spr-moves", str(moves), "--spr-seed", "1979", "--spr-attempts", "1000",
            "--spr-snapshot-every", str(every), "--spr-validate-every", "2",
            "--spr-save-prefix", str(prefix), "--spr-move-log", str(log)]
        if merge:
            command.append("--spr-merge")
        process = subprocess.run([*command, str(self.native)], capture_output=True, text=True, timeout=60)
        self.assertEqual(process.returncode, 0, process.stderr)
        values = metrics(process.stdout)
        self.assertEqual(values["spr_moves_accepted"], str(moves))
        self.assertEqual(values["spr_variants_emitted"], str(len(emission_steps(moves, every))))
        self.assertEqual(values["semantic_validation"], "pass")
        self.assertEqual(values["exact_snapshot_verification"], "pass")
        transfer_fields = ("calls", "failures", "roots", "source_branches", "map_slots", "map_bytes",
                           "zeroed_bytes", "branches", "memo_hits", "intern_attempts", "intern_hits", "new_branches")
        transfer = {field: int(values[f"snapshot_transfer_{field}"]) for field in transfer_fields}
        retained = [int(values[f"snapshot_output_genome_{field}"]) for field in ("branches", "branch_bytes", "index_bytes")]
        times = {field: float(values[field]) for field in
                 ("snapshot_transfer_seconds", "snapshot_transfer_plan_seconds", "snapshot_seed_check_seconds")}
        self.assertTrue(all(value >= 0 for value in (*transfer.values(), *retained)))
        self.assertTrue(all(math.isfinite(value) and value >= 0 for value in times.values()))
        self.assertLessEqual(times["snapshot_transfer_plan_seconds"], times["snapshot_transfer_seconds"])
        self.assertEqual(transfer["failures"], 0)
        if merge and genomes == "shared":
            self.assertEqual(float(values["merge_snapshot_genome_seconds"]), 0)
            self.assertEqual(int(values["snapshot_calls"]), 1)
            self.assertEqual(transfer["calls"], 1)
            self.assertEqual(transfer["roots"], int(values["nodes"]))
            self.assertEqual(transfer["map_bytes"], transfer["map_slots"] * 8)
            self.assertLessEqual(transfer["map_slots"], transfer["source_branches"])
            self.assertEqual(transfer["zeroed_bytes"], transfer["map_bytes"])
            self.assertLessEqual(transfer["branches"], transfer["map_slots"])
            self.assertEqual(transfer["branches"], transfer["intern_attempts"])
            self.assertEqual(transfer["intern_attempts"], transfer["new_branches"] + transfer["intern_hits"])
            self.assertEqual(retained[0], transfer["new_branches"])
            self.assertEqual(retained[0] == 0, retained[1] == 0)
        else:
            self.assertTrue(all(value == 0 for value in (*transfer.values(), *times.values(), *retained)))
        self.assert_working_snapshot_metrics(values, genomes, len(emission_steps(moves, every)))
        additions = len(emission_steps(moves, every)) + 1 if merge else 0
        leaves = int(values["baseline_leaves"])
        assert_merge_add_metrics(self, values, additions, genomes,
                                 source_leaves=additions * leaves,
                                 leaf_reuse=((additions - 1) * leaves, leaves) if merge else (0, 0),
                                 unique_samples=leaves if merge else 0)
        self.assertEqual(values["merge_add_alternative_checks"], "0")
        if merge:
            self.assertEqual(int(values["merge_add_samples"]), additions * int(values["baseline_leaves"]))
        if not merge:
            self.assertEqual(values["merge_graphs_added"], "0")
            self.assertEqual(values["snapshot_calls"], "0")
        return prefix, log, values

    def assert_working_snapshot_metrics(self, values, genomes, calls):
        self.assertEqual(int(values["spr_snapshot_calls"]), calls)
        self.assertEqual(int(values["spr_snapshot_failures"]), 0)
        phases = ("attempt", "mutation_count", "emit", "mutation_write", "finalize", "genome", "structure",
                  "transfer", "transfer_plan", "seed_check")
        times = {phase: float(values[f"spr_snapshot_{phase}_seconds"]) for phase in phases}
        self.assertTrue(all(math.isfinite(value) and value >= 0 for value in times.values()))
        # Printed seconds round independently. Planning is a transfer subset,
        # while seed/common/reconstruction work belongs inside finalization.
        tolerance = 1e-6
        self.assertLessEqual(times["transfer_plan"], times["transfer"] + tolerance)
        self.assertLessEqual(times["genome"] + times["structure"] + times["seed_check"], times["finalize"] + tolerance)
        disjoint = sum(times[phase] for phase in ("mutation_count", "emit", "mutation_write", "finalize", "transfer"))
        self.assertLessEqual(disjoint, times["attempt"] + tolerance)
        self.assertLessEqual(times["attempt"], float(values["spr_variant_snapshot_seconds"]) + tolerance)
        self.assertGreater(int(values["spr_snapshot_plan_bytes"]), 0)
        for suffix in ("edges", ""):
            field = "spr_snapshot_mutation_count" + ("_" + suffix if suffix else "")
            other = "spr_snapshot_mutation_write" + ("_" + suffix if suffix else "")
            self.assertGreaterEqual(int(values[field]), 0)
            self.assertEqual(values[field], values[other])
        for field in ("branch_visits", "leaf_visits", "shared_subtrees_skipped", "shared_entries_skipped"):
            work = [int(values[f"spr_snapshot_mutation_{phase}_genome_{field}"]) for phase in ("count", "write")]
            self.assertTrue(all(value >= 0 for value in work))
            if field in ("leaf_visits", "shared_entries_skipped"):
                self.assertEqual(sum(work), int(values[f"spr_snapshot_genome_{field}"]))
        transfer = {field: int(values[f"spr_snapshot_transfer_{field}"]) for field in
                    ("calls", "failures", "roots", "source_branches", "map_slots", "map_bytes", "zeroed_bytes",
                     "branches", "memo_hits", "intern_attempts", "intern_hits", "new_branches")}
        retained = [int(values[f"spr_snapshot_output_genome_{field}"]) for field in ("branches", "branch_bytes", "index_bytes")]
        self.assertTrue(all(value >= 0 for value in (*transfer.values(), *retained)))
        self.assertEqual(transfer["failures"], 0)
        if genomes == "shared":
            self.assertEqual(transfer["calls"], calls)
            self.assertGreaterEqual(transfer["roots"], calls * (int(values["baseline_leaves"]) + 1))
            self.assertLessEqual(transfer["roots"], calls * int(values["spr_node_slots"]))
            self.assertLessEqual(transfer["map_slots"], transfer["source_branches"])
            self.assertEqual(transfer["map_bytes"], transfer["map_slots"] * 8)
            self.assertEqual(transfer["zeroed_bytes"], calls * transfer["map_bytes"])
            self.assertLessEqual(transfer["branches"], transfer["zeroed_bytes"] // 8)
            self.assertEqual(transfer["branches"], transfer["intern_attempts"])
            self.assertEqual(transfer["intern_attempts"], transfer["new_branches"] + transfer["intern_hits"])
            self.assertLessEqual(retained[0], transfer["new_branches"])
            self.assertEqual(retained[0] == 0, retained[1] == 0)
            self.assertEqual(times["genome"], 0)
        else:
            self.assertTrue(all(value == 0 for value in (*transfer.values(), *retained)))
            self.assertTrue(all(times[phase] == 0 for phase in ("transfer", "transfer_plan", "seed_check")))

    def replay(self, log, step, variant, storage="chain", genomes="shared", okay=True):
        process = subprocess.run([str(OPTIONS.verifier), "--storage", storage, "--genomes", genomes,
            "--replay-log", str(log), "--replay-step", str(step), str(self.native), str(variant)],
            capture_output=True, text=True, timeout=60)
        if okay:
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertEqual(metrics(process.stdout)["verified"], "exact_spr_replay")
            self.assertEqual(metrics(process.stdout)["replayed_moves"], str(step))
        else:
            self.assertNotEqual(process.returncode, 0)
            self.assertTrue(process.stderr)
        return process

    def prepare_harness_input(self, name):
        source, reference = self.directory / (name + ".mat.pb"), self.directory / (name + ".ref")
        source.write_bytes(mat_fixture())
        reference.write_text("ACGT")
        preparation = self.directory / (name + ".preparation.json")
        driver = Path(__file__).resolve().parents[1] / "tools"
        prepared = self.directory / (name + ".prepared")
        command = [sys.executable, str(driver / "convert_20b.py"), "--converter", str(OPTIONS.converter),
            "--verifier", str(OPTIONS.verifier), "--input", str(source), "--reference", str(reference),
            "--directory", str(prepared), "--prefix", "small", "--manifest", str(preparation)]
        process = subprocess.run(command, capture_output=True, text=True, timeout=60)
        self.assertEqual(process.returncode, 0, process.stderr)
        return preparation, prepared / "small.native.pb"

    def test_every_variant_exact_replay_actual_merge_and_policy_determinism(self):
        first = None
        original = self.native.read_bytes()
        for storage in ("chain", "cdra"):
            for genomes in ("shared", "copied"):
                with self.subTest(storage=storage, genomes=genomes):
                    prefix, log, values = self.run_spr(f"exact-{storage}-{genomes}", storage, genomes)
                    variants = [Path(f"{prefix}.step-{step}.pb") for step in (4, 8)]
                    snapshots = []
                    for step, variant in zip((4, 8), variants):
                        self.replay(log, step, variant, storage, genomes)
                        graph, _ = dump(OPTIONS.ogi, [variant], merge=False, extra=("--validate",))
                        self.assertEqual(tree_count_and_validate(graph), 1)
                        snapshots.append(graph)
                    self.assertEqual(int(values["spr_snapshot_mutation_count_edges"]),
                                     sum(graph.original_edges for graph in snapshots))
                    self.assertEqual(int(values["merge_add_alternative_scanned_edges"]),
                                     int(values["baseline_edges"]) + sum(graph.original_edges for graph in snapshots))
                    self.assertEqual(int(values["merge_add_canonical_nodes"]),
                                     int(values["baseline_nodes"]) + sum(graph.original_nodes for graph in snapshots))
                    if genomes == "shared":
                        self.assertEqual(int(values["spr_snapshot_transfer_roots"]),
                                         sum(graph.original_nodes for graph in snapshots))
                    merged = Path(f"{prefix}.merged.pb")
                    self.assertEqual(values["merge_graphs_added"], "3")
                    oracle, _ = dump(OPTIONS.larch2, [self.native, *variants])
                    candidate, _ = dump(OPTIONS.ogi, [merged], merge=False, extra=("--validate",))
                    compare(candidate, oracle)
                    self.assertGreater(tree_count_and_validate(candidate), 1)
                    files = [log, *variants, merged]
                    if first is None:
                        first = files
                    else:
                        self.assertTrue(all(files_equal(a, b) for a, b in zip(files, first)))
        self.assertEqual(self.native.read_bytes(), original)

    def test_replay_rejects_wrong_move_history_sample_and_weight(self):
        prefix, log, _ = self.run_spr("corruption")
        variant = Path(f"{prefix}.step-8.pb")
        with log.open() as source:
            rows = list(csv.reader(source, delimiter="\t"))
        rows[1][3] = str(int(rows[1][3]) + 1000)
        bad_log = self.directory / "wrong.moves.tsv"
        with bad_log.open("w", newline="") as output:
            csv.writer(output, delimiter="\t", lineterminator="\n").writerows(rows)
        self.replay(bad_log, 8, variant, okay=False)
        self.replay(log, 9, variant, okay=False)
        encoded = variant.read_bytes()
        for name, old, new in (("sample", b"sample_000000000", b"sample_00000000Z"),
                               ("reference-id", b"synthetic-reference", b"synthetic-referencZ"),
                               ("weight", b"\x35\x00\x00\x80\x3f", b"\x35\x00\x00\x00\x40")):
            self.assertIn(old, encoded)
            changed = self.directory / f"wrong-{name}.pb"
            changed.write_bytes(encoded.replace(old, new, 1))
            self.replay(log, 8, changed, okay=False)

    def test_zero_move_and_final_only_edit_control(self):
        self.assertEqual(emission_steps(0, 4), [0])
        self.assertEqual(emission_steps(8, 4), [4, 8])
        self.assertEqual(emission_steps(9, 4), [4, 8, 9])
        for storage in ("chain", "cdra"):
            for genomes in ("shared", "copied"):
                for moves in (0, 5):
                    with self.subTest(storage=storage, genomes=genomes, moves=moves):
                        prefix, log, values = self.run_spr(f"control-{storage}-{genomes}-{moves}",
                            storage=storage, genomes=genomes, moves=moves, every=0, merge=False)
                        self.replay(log, moves, Path(f"{prefix}.step-{moves}.pb"), storage, genomes)
                        self.assertFalse(Path(f"{prefix}.merged.pb").exists())
                        self.assertEqual(values["merge_graphs_added"], "0")

    def test_every_output_signature_is_required_and_nonblank(self):
        values = {key: "0" for key in OUTPUT_SIGNATURE_KEYS}
        values.update(spr_variants_emitted="1", merge_graphs_added="2",
                      semantic_validation="pass", exact_snapshot_verification="pass")
        record = {"returncode": 0, "timed_out": False, "command": ["fixture"], "stderr": "", "metrics": values}
        check_spr(record, 0, 1, True)
        for key in OUTPUT_SIGNATURE_KEYS:
            for blank in (None, "", " \t"):
                changed = values.copy()
                if blank is None:
                    changed.pop(key)
                else:
                    changed[key] = blank
                with self.subTest(key=key, blank=blank), self.assertRaisesRegex(RuntimeError, key):
                    check_spr(record | {"metrics": changed}, 0, 1, True)

    def test_exclusive_logs_and_variant_exports_preserve_previous_bytes(self):
        prefix, log, _ = self.run_spr("exclusive")
        old_log, old_variant = log.read_bytes(), Path(f"{prefix}.step-8.pb").read_bytes()
        process = subprocess.run([str(OPTIONS.ogi), "--format", "native", "--spr-moves", "8",
            "--spr-seed", "1979", "--spr-move-log", str(log), "--spr-save-prefix", str(prefix), str(self.native)],
            capture_output=True, text=True, timeout=60)
        self.assertNotEqual(process.returncode, 0)
        self.assertEqual(log.read_bytes(), old_log)
        self.assertEqual(Path(f"{prefix}.step-8.pb").read_bytes(), old_variant)

    def test_harness_retains_exact_proof_raw_observations_and_failure(self):
        preparation, native = self.prepare_harness_input("single-harness")
        driver = Path(__file__).resolve().parents[1] / "tools"
        output = self.directory / "observations.tsv"
        base = [sys.executable, str(driver / "benchmark_spr.py"), "--ogi", str(OPTIONS.ogi),
            "--verifier", str(OPTIONS.verifier), "--larch2", str(OPTIONS.larch2),
            "--conversion-manifest", str(preparation), "--storage", "chain", "--genomes", "shared",
            "--seeds", "1979", "--moves", "0", "--rounds", "1", "--warmups", "1"]
        process = subprocess.run([*base, "--evidence-directory", str(self.directory / "proof"),
            "--output", str(output), str(native)], capture_output=True, text=True, timeout=60)
        self.assertEqual(process.returncode, 0, process.stderr)
        manifest = json.loads(Path(str(output) + ".manifest.json").read_text())
        self.assertEqual(manifest["status"], "complete")
        self.assertEqual((manifest["timed_rows"], manifest["warmup_rows"]), (1, 1))
        self.assertEqual(len(manifest["current_source_inventory_verification"]), 1)
        self.assertEqual(manifest["current_source_inventory_verification"][0]["run"]["metrics"]["verified"], "exact")
        self.assertIn("independent_larch2_comparison", manifest["prevalidation"][0])
        records = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
        self.assertEqual(sum(row["phase"] == "warmup" for row in records), 1)
        self.assertEqual(sum(row["phase"] == "measured" for row in records), 1)
        measured, = [row for row in records if row["phase"] == "measured"]
        self.assertEqual((measured["round"], measured["order"]), (1, 1))
        with output.open() as source:
            row, = list(csv.DictReader(source, delimiter="\t"))
        self.assertGreater(float(row["process_wall_seconds"]), 0)
        self.assertGreater(int(row["peak_rss_kib"]), 0)
        self.assertIn("spr_edit_seconds", row)
        failed = self.directory / "failed.tsv"
        process = subprocess.run([*base, "--memory-bytes", "1024", "--evidence-directory", str(self.directory / "failed-proof"),
            "--output", str(failed), str(native)], capture_output=True, text=True, timeout=60)
        self.assertNotEqual(process.returncode, 0)
        failure = json.loads(Path(str(failed) + ".failure.json").read_text())
        self.assertEqual(failure["status"], "failed")
        raw = [json.loads(line) for line in Path(str(failed) + ".runs.jsonl").read_text().splitlines()]
        self.assertEqual(len(raw), 1)
        self.assertNotEqual(raw[0]["returncode"], 0)
        self.assertFalse(failed.exists())
        full_base = base.copy()
        index = full_base.index("--larch2")
        del full_base[index:index + 2]
        full = self.directory / "explicit-full-control.tsv"
        process = subprocess.run([*full_base, "--full-scale", "--no-merge",
            "--evidence-directory", str(self.directory / "full-control-proof"),
            "--output", str(full), str(native)], capture_output=True, text=True, timeout=60)
        self.assertEqual(process.returncode, 0, process.stderr)
        checked = json.loads(Path(str(full) + ".manifest.json").read_text())
        self.assertTrue(checked["full_scale"])
        self.assertFalse(checked["merge"])
        self.assertNotIn("independent_larch2_comparison", checked["prevalidation"][0])
        self.assertIn("independent full-size", checked["not_claimed"])
        missing = run_command(["unused"], self.directory / "no-such-launcher", 1, 32 << 30)
        self.assertEqual(missing["returncode"], 127)
        self.assertTrue(missing["startup_error"])

    def test_paired_harness_interleaves_exact_proofs_preserves_missing_metrics_and_rejects_byte_drift(self):
        preparation, native = self.prepare_harness_input("paired-harness")
        driver = Path(__file__).resolve().parents[1] / "tools"
        current = self.directory / "current-metric-wrapper"
        altered = self.directory / "altered-export-wrapper"
        baseline = self.directory / "baseline-missing-rank-sort"
        missing_fields = tuple("merge_add_rank_sort_" + field for field in
                               ("calls", "failures", "passes", "comparisons", "primary_writes",
                                "auxiliary_writes", "copyback_writes", "workspace_bytes"))
        baseline.write_text("#!/usr/bin/env python3\nimport subprocess\nimport sys\n"
            f"process = subprocess.run([{str(OPTIONS.ogi)!r}, *sys.argv[1:]], capture_output=True, text=True)\n"
            "sys.stderr.write(process.stderr)\n"
            "for line in process.stdout.splitlines(keepends=True):\n"
            f"    if line.split('\\t', 1)[0] not in {missing_fields!r}:\n"
            "        sys.stdout.write(line)\n"
            "sys.exit(process.returncode)\n")
        baseline.chmod(0o700)
        for path, tamper in ((current, False), (altered, True)):
            path.write_text("#!/usr/bin/env python3\n"
                "from pathlib import Path\nimport subprocess\nimport sys\n"
                f"process = subprocess.run([{str(OPTIONS.ogi)!r}, *sys.argv[1:]], capture_output=True, text=True)\n"
                "sys.stdout.write(process.stdout)\nsys.stderr.write(process.stderr)\n"
                "if process.returncode:\n    sys.exit(process.returncode)\n"
                "if '--spr-moves' in sys.argv:\n    print('test_current_only_work\\t17')\n"
                f"if {tamper!r} and '--spr-save-prefix' in sys.argv:\n"
                "    prefix = Path(sys.argv[sys.argv.index('--spr-save-prefix') + 1])\n"
                "    for variant in prefix.parent.glob(prefix.name + '.step-*.pb'):\n"
                "        with variant.open('ab') as output:\n"
                "            output.write(b'\\x98\\x06\\x01')\n")
            path.chmod(0o700)
        output, evidence = self.directory / "paired.tsv", self.directory / "paired-proof"
        base = [sys.executable, str(driver / "benchmark_spr.py"), "--ogi", str(current),
            "--baseline", str(baseline), "--baseline-source", str(driver.parent),
            "--runner", str(OPTIONS.ogi.parent / "ogi_phylo_measure"), "--verifier", str(OPTIONS.verifier),
            "--larch2", str(OPTIONS.larch2), "--conversion-manifest", str(preparation),
            "--storage", "chain,cdra", "--genomes", "shared", "--seeds", "1979", "--moves", "4",
            "--snapshot-every", "2", "--validate-every", "2", "--rounds", "2", "--warmups", "1"]
        process = subprocess.run([*base, "--evidence-directory", str(evidence), "--output", str(output), str(native)],
            capture_output=True, text=True, timeout=90)
        self.assertEqual(process.returncode, 0, process.stderr)
        manifest = json.loads(Path(str(output) + ".manifest.json").read_text())
        self.assertEqual(manifest["status"], "complete")
        self.assertTrue(manifest["paired_baseline"])
        self.assertIn("baseline", manifest["sources"])
        self.assertEqual(manifest["implementations"], {"baseline": str(baseline), "current": str(current)})
        self.assertEqual((manifest["timed_rows"], manifest["warmup_rows"]), (8, 4))
        self.assertEqual(len(manifest["current_source_inventory_verification"]), 2)
        self.assertEqual(len(manifest["prevalidation"]), 4)
        self.assertEqual(sum("independent_larch2_comparison" in proof for proof in manifest["prevalidation"]), 1)
        for proof in manifest["prevalidation"]:
            self.assertEqual(proof["status"], "exact")
            self.assertEqual(len(proof["independent_replay"]), 2)
            self.assertEqual(proof["output_signature"]["spr_moves_accepted"], "4")
            if proof["configuration"]["implementation"] == "current":
                self.assertTrue(proof["byte_identical_frozen_baseline"])
        raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
        observed = [row for row in raw if row["phase"] == "measured"]
        expected = [("baseline", "chain"), ("current", "chain"), ("baseline", "cdra"), ("current", "cdra")]
        self.assertEqual([(row["configuration"]["implementation"], row["configuration"]["storage"])
                          for row in observed], expected + list(reversed(expected)))
        self.assertEqual([(row["round"], row["order"]) for row in observed],
                         [(number, order) for number in (1, 2) for order in range(1, 5)])
        with output.open() as source:
            rows = list(csv.DictReader(source, delimiter="\t"))
        for row in rows:
            implementation = row["implementation"]
            self.assertEqual(row["test_current_only_work"], "17" if implementation == "current" else "")
            ingestion = {key: value for key, value in row.items() if key.startswith("merge_add_")}
            self.assertEqual(len(ingestion), 47)
            for field, value in ingestion.items():
                if field not in missing_fields:
                    self.assertNotEqual(value, "", field)
                    self.assertTrue(math.isfinite(float(value)), field)
            for field in missing_fields:
                if implementation == "current":
                    self.assertTrue(math.isfinite(float(row[field])))
                else:
                    self.assertEqual(row[field], "")
            binary = current if implementation == "current" else baseline
            self.assertEqual(row["executable_sha256"], manifest["executables"][str(binary)]["sha256"])
        full = self.directory / "paired-full-control.tsv"
        process = subprocess.run([*base, "--full-scale", "--no-merge", "--storage", "chain",
            "--rounds", "1", "--warmups", "0", "--evidence-directory", str(self.directory / "paired-full-proof"),
            "--output", str(full), str(native)], capture_output=True, text=True, timeout=90)
        self.assertEqual(process.returncode, 0, process.stderr)
        full_manifest = json.loads(Path(str(full) + ".manifest.json").read_text())
        self.assertTrue(full_manifest["full_scale"])
        self.assertEqual(len(full_manifest["prevalidation"]), 2)
        self.assertTrue(full_manifest["prevalidation"][1]["byte_identical_frozen_baseline"])
        full_raw = [json.loads(line) for line in Path(str(full) + ".runs.jsonl").read_text().splitlines()]
        self.assertFalse(any(run["phase"] in ("prevalidation_actual_larch2_merge", "prevalidation_merged_dump")
                             for run in full_raw))
        self.assertEqual(sum(run["phase"] == "prevalidation_replay" for run in full_raw), 4)
        failed = self.directory / "paired-drift.tsv"
        changed = base.copy()
        changed[changed.index("--ogi") + 1] = str(altered)
        process = subprocess.run([*changed, "--evidence-directory", str(self.directory / "paired-drift-proof"),
            "--output", str(failed), str(native)], capture_output=True, text=True, timeout=90)
        self.assertNotEqual(process.returncode, 0)
        self.assertIn("outputs differ byte-for-byte", process.stderr)
        failure = json.loads(Path(str(failed) + ".failure.json").read_text())
        self.assertEqual(failure["status"], "failed")
        self.assertEqual(len(failure["prevalidation"]), 2)
        rejected = failure["prevalidation"][-1]
        self.assertEqual(rejected["status"], "checking")
        self.assertEqual(len(rejected["independent_replay"]), 2)
        self.assertTrue(all(run["metrics"]["verified"] == "exact_spr_replay" for run in rejected["independent_replay"]))
        failed_raw = [json.loads(line) for line in Path(str(failed) + ".runs.jsonl").read_text().splitlines()]
        self.assertFalse(any(run["phase"] in ("warmup", "measured") for run in failed_raw))
        self.assertFalse(failed.exists())

    def test_harness_rejects_signatures_missing_on_both_programs_and_retains_failed_phase(self):
        preparation, native = self.prepare_harness_input("missing-signature")
        driver = Path(__file__).resolve().parents[1] / "tools"
        for phase in ("prevalidation", "warmup", "measured"):
            with self.subTest(phase=phase):
                wrapper = self.directory / ("missing-signature-" + phase)
                wrapper.write_text("#!/usr/bin/env python3\nimport subprocess\nimport sys\n"
                    f"process = subprocess.run([{str(OPTIONS.ogi)!r}, *sys.argv[1:]], capture_output=True, text=True)\n"
                    "sys.stderr.write(process.stderr)\n"
                    f"drop = '--spr-moves' in sys.argv and ({phase == 'prevalidation'!r} or '--spr-save-prefix' not in sys.argv)\n"
                    "for line in process.stdout.splitlines(keepends=True):\n"
                    "    if not drop or line.split('\\t', 1)[0] not in ('nodes', 'spr_node_slots'):\n"
                    "        sys.stdout.write(line)\n"
                    "sys.exit(process.returncode)\n")
                wrapper.chmod(0o700)
                output = self.directory / ("missing-" + phase + ".tsv")
                command = [sys.executable, str(driver / "benchmark_spr.py"), "--ogi", str(wrapper),
                    "--baseline", str(wrapper), "--baseline-source", str(driver.parent),
                    "--runner", str(OPTIONS.ogi.parent / "ogi_phylo_measure"), "--verifier", str(OPTIONS.verifier),
                    "--conversion-manifest", str(preparation), "--full-scale", "--storage", "chain",
                    "--genomes", "shared", "--seeds", "1979", "--moves", "0", "--rounds", "1",
                    "--warmups", "1" if phase == "warmup" else "0", "--evidence-directory",
                    str(self.directory / ("missing-" + phase + "-proof")), "--output", str(output), str(native)]
                process = subprocess.run(command, capture_output=True, text=True, timeout=60)
                self.assertNotEqual(process.returncode, 0)
                self.assertIn("missing required output signature: nodes", process.stderr)
                failure = json.loads(Path(str(output) + ".failure.json").read_text())
                self.assertEqual(failure["status"], "failed")
                self.assertFalse(output.exists())
                records = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                rejected = records[-1]
                self.assertEqual(rejected["phase"], "prevalidation_spr" if phase == "prevalidation" else phase)
                self.assertEqual(rejected["returncode"], 0)
                self.assertNotIn("nodes", rejected["metrics"])
                self.assertNotIn("spr_node_slots", rejected["metrics"])
                if phase == "prevalidation":
                    self.assertEqual(len(failure["prevalidation"]), 1)
                    proof = failure["prevalidation"][0]
                    self.assertEqual(proof["status"], "checking")
                    self.assertNotIn("nodes", proof["output_signature"])
                    self.assertEqual(len(proof["exports"]), 2)
                else:
                    self.assertEqual(len(failure["prevalidation"]), 2)
                    self.assertTrue(all(proof["status"] == "exact" for proof in failure["prevalidation"]))

    def test_failed_spr_child_diagnostic_precedes_missing_artifacts(self):
        preparation, native = self.prepare_harness_input("failed-child")
        driver = Path(__file__).resolve().parents[1] / "tools"
        # invoke() records/raises the original child failure before any code
        # tries to identify absent exports. Do not mask its stderr/exit status.
        failing = self.directory / "failed-spr-no-exports"
        failing.write_text("#!/usr/bin/env python3\nimport sys\n"
                           "sys.stderr.write('intentional SPR child failure\\n')\nsys.exit(42)\n")
        failing.chmod(0o700)
        output = self.directory / "failed-spr-no-exports.tsv"
        process = subprocess.run([sys.executable, str(driver / "benchmark_spr.py"), "--ogi", str(failing),
            "--runner", str(OPTIONS.ogi.parent / "ogi_phylo_measure"), "--verifier", str(OPTIONS.verifier),
            "--conversion-manifest", str(preparation), "--full-scale", "--storage", "chain", "--genomes", "shared",
            "--seeds", "1979", "--moves", "0", "--rounds", "1", "--warmups", "0", "--evidence-directory",
            str(self.directory / "failed-spr-no-exports-proof"), "--output", str(output), str(native)],
            capture_output=True, text=True, timeout=60)
        self.assertNotEqual(process.returncode, 0)
        self.assertIn("prevalidation_spr child failed (42)", process.stderr)
        self.assertIn("intentional SPR child failure", process.stderr)
        failure = json.loads(Path(str(output) + ".failure.json").read_text())
        self.assertNotIn("FileNotFoundError", failure["error"])
        self.assertEqual(failure["prevalidation"], [])
        records = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
        self.assertEqual(records[-1]["phase"], "prevalidation_spr")
        self.assertEqual(records[-1]["returncode"], 42)
        self.assertIn("intentional SPR child failure", records[-1]["stderr"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", type=Path, required=True)
    parser.add_argument("--verifier", type=Path, required=True)
    parser.add_argument("--converter", type=Path, required=True)
    parser.add_argument("--larch2", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    OPTIONS.ogi, OPTIONS.verifier = OPTIONS.ogi.resolve(), OPTIONS.verifier.resolve()
    OPTIONS.converter, OPTIONS.larch2 = OPTIONS.converter.resolve(), OPTIONS.larch2.resolve()
    unittest.main(argv=[sys.argv[0], *remaining])
