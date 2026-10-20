#!/usr/bin/env python3
"""Independent nonreference clade proofs and finite epoch bookkeeping."""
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
import benchmark_anchored_retained_spr as campaign
from anchored_retained_evidence import boundary_rows, check_compact_final_working, source_clades
from anchor_evidence import encode_tree
from benchmark_spr import identity
from benchmark_working_fitch import parse_sparse_tree
from test_anchored_campaign import write_fixture
from test_sampling_export_campaign import record

parser = argparse.ArgumentParser()
parser.add_argument("--anchored-retained", type=Path)
OPTIONS, REMAINING = parser.parse_known_args()


def recipe(genomes="shared", tile=16):
    result = campaign.fixed_recipe()
    result.update(genomes=genomes, tile_sites=tile, source_bytes=32 << 20, controller_bytes=16 << 20,
        seed_bytes=16 << 20, working_bytes=32 << 20, score_bytes=64 << 20, merge_bytes=64 << 20,
        output_bytes=64 << 20, aggregate_bytes=768 << 20)
    return result


def rescalar(packet):
    packet["stdout"] = "".join(f"{key}\t{value}\n" for key, value in packet["metrics"].items())
    return packet


class AnchoredRetainedCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        child = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=90)
        self.assertEqual(child.returncode == 0, okay, child.stderr)
        return child

    @unittest.skipUnless(OPTIONS.anchored_retained, "native executable not supplied")
    def test_actual_bytes_nonreference_backings_workers_genomes_point_stream(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchored-retained-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            original = source.read_bytes(); roots = [1, 2, 1, 2]
            clades = source_clades(source, roots); self.assertTrue(clades[2]["boundary"])
            binding = {"source": identity(source), "nodes": 10, "edges": 9, "leaves": 5, "roots": roots}
            canonical = common_canonical = None
            for genomes in ("shared", "copied"):
                for base in campaign.TINY_CONFIGURATIONS:
                    for access in ("point", "stream"):
                        config = {**base, "leaf_access": access}; run = recipe(genomes, 2 if access == "point" else 16)
                        prefix = directory / f"{genomes}-{config['storage']}-{config['workers']}-{config['initialization']}-{access}"
                        command = campaign.command_for(OPTIONS.anchored_retained, source, config, run, roots, prefix)
                        packet = record(self.invoke(command), command)
                        common, stable = campaign.check_observation(packet, config, run, binding)
                        self.assertTrue(stable)
                        if common_canonical is None:
                            common_canonical = common
                        self.assertEqual(common, common_canonical)
                        artifacts, checks = campaign.audit_artifacts(prefix, config, run, packet["metrics"], binding, clades, tiny=True)
                        self.assertEqual(len(artifacts), 22); self.assertEqual(len(checks), 4)
                        self.assertEqual(sum(item["trials"] for item in checks), 32)
                        self.assertEqual([item["boundary_entries"] for item in checks], [0, 3, 0, 3])
                        self.assertTrue(all(item["assignment"]["status"].startswith("independent_") for item in checks))
                        actual = {(item["kind"], item.get("logical_id")): Path(item["path"]).read_bytes() for item in artifacts}
                        if canonical is None:
                            canonical = actual
                        self.assertEqual(actual, canonical)
                        self.assertEqual(source.read_bytes(), original)

    @unittest.skipUnless(OPTIONS.anchored_retained, "native executable not supplied")
    def test_counterfactual_trials_boundary_maps_cursors_and_exclusive_exports(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-retained-corrupt-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            roots = [1, 2, 1, 2]; run = recipe(tile=2); config = campaign.CONFIGURATIONS[1]
            binding = {"source": identity(source), "nodes": 10, "edges": 9, "leaves": 5, "roots": roots}
            clades = source_clades(source, roots); prefix = directory / "proof"
            command = campaign.command_for(OPTIONS.anchored_retained, source, config, run, roots, prefix)
            packet = record(self.invoke(command), command); values = packet["metrics"]
            campaign.check_observation(packet, config, run, binding)
            campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)
            query = "sample_13_initial_query_"
            for key, value in ((campaign.P + "initialization", "owned"),
                    (campaign.P + "publication_policy", "strict"),
                    (campaign.P + "merge_anchored_calls", "0"),
                    (campaign.P + "merge_anchored_outside_node_scans", "0"),
                    (query + "leaf_point_lookups", "1"), (query + "leaf_cursor_advances", "999"),
                    (query + "node_site_cells", "0"), ("sample_13_source_node", "1"),
                    ("sample_13_trial_1_accepted", "2"), (campaign.P + "total_seconds", "nan")):
                damaged = copy.deepcopy(packet); damaged["metrics"][key] = value
                with self.assertRaises((ValueError, KeyError), msg=key):
                    campaign.check_observation(rescalar(damaged), config, run, binding)
            invented = copy.deepcopy(packet)
            for logical in campaign.retained.logical_ids(run):
                for current in campaign.query_prefixes(logical, run):
                    for suffix in ("leaf_cursor_entries", "leaf_cursor_advances", "leaf_projection_genome_leaf_visits"):
                        key = current + suffix; invented["metrics"][key] = str(int(values[key]) + 1)
            campaign.check_observation(rescalar(invented), config, run, binding)
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, invented["metrics"], binding, clades, tiny=True)
            boundary_path = Path(f"{prefix}.13.boundary.tsv"); before = boundary_path.read_bytes()
            boundary_path.write_text("position\tbase\n")
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)
            boundary_path.write_bytes(before)
            map_path = Path(f"{prefix}.13.anchor.map"); old = map_path.read_bytes()
            changed = bytearray(old); changed[48] ^= 1; map_path.write_bytes(changed)
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)
            map_path.write_bytes(old)
            protected = Path(str(prefix) + ".trials.tsv"); before = protected.read_bytes()
            self.invoke(command, okay=False); self.assertEqual(protected.read_bytes(), before)
            protected.write_bytes(before + b"corruption\n")
            with self.assertRaises(ValueError):
                campaign.audit_artifacts(prefix, config, run, values, binding, clades, tiny=True)

    @unittest.skipUnless(OPTIONS.anchored_retained, "native executable not supplied")
    def test_invalid_policy_rejects_before_open(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchored-retained-cli-") as temporary:
            absent = Path(temporary) / "must-not-open.pb"
            for flags in (("--initialization", "bad"), ("--leaf-access", "bad"), ("--roots", "1,2,3")):
                child = self.invoke([OPTIONS.anchored_retained, *flags, absent], okay=False)
                self.assertNotIn("cannot open input", child.stderr)

    def test_compact_source_oracle_and_explicit_nonreference_seed(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchored-source-oracle-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            clades = source_clades(source, [1, 2, 1, 2]); self.assertEqual(set(clades), {1, 2})
            self.assertEqual(clades[1]["node_map"], (0, 1, 2, 3, 5, 6, 4, 7, 8, 9))
            self.assertEqual(clades[2]["node_map"], (1, 2, 3, 5, 6, 4, 7, 8))
            self.assertEqual(clades[2]["boundary"], {1: 2, 2: 1, 3: 3})
            with self.assertRaises(ValueError):
                source_clades(source, [0])
            with self.assertRaises(ValueError):
                source_clades(source, [1], max_nodes=3)
            with self.assertRaises(ValueError):
                source_clades(source, [1], max_local_nodes=3)
            boundary = directory / "boundary.tsv"; boundary.write_text("position\tbase\n1\t2\n2\t1\n3\t3\n")
            self.assertEqual(boundary_rows(boundary), clades[2]["boundary"])
            boundary.write_text("position\tbase\n1\t2\n1\t1\n")
            with self.assertRaises(ValueError):
                boundary_rows(boundary)
            with self.assertRaises(ValueError):
                parse_sparse_tree(source, {0: 1})

    def test_immediate_tree_binding_does_not_walk_history(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchored-binding-") as temporary:
            directory = Path(temporary); source = directory / "tree.pb"; write_fixture(source)
            old = {"nodes": 10, "edges": 9, "leaves": 5, "identity": identity(source),
                "proof_manifest": {"path": "/must/not/read/history.json"}}
            prior = directory / "prior.json"; prior.write_text(json.dumps({"schema": "ogi-phylo-anchored-schedule-measurement-v1",
                "status": "complete", "input_binding": old, "control_binding": {**old, "input_identity": identity(source)}}))
            result = campaign.immediate_binding(prior, source)
            self.assertEqual(list(result["datasets"]), ["tiny", "real10k", "full20b"])
            self.assertEqual(result["datasets"]["full20b"]["source"], identity(source))
            source.write_bytes(source.read_bytes() + b"changed")
            with self.assertRaises(ValueError):
                campaign.immediate_binding(prior, source)

    def test_compact_dense_projection_preserves_holes_edge_order_and_weights(self):
        with tempfile.TemporaryDirectory(prefix="ogi-compact-proof-") as temporary:
            directory = Path(temporary); source = directory / "source.pb"; write_fixture(source)
            state = campaign.retained.initial_state(source)
            self.assertFalse(campaign.retained.rejection(state, 5, 9))
            campaign.retained.apply_trial(state, 5, 9)
            self.assertNotIn(3, state["active"]); self.assertIn(10, state["active"])
            ordered = sorted(state["active"]); remap = {node: index for index, node in enumerate(ordered)}
            edges = []
            for parent in ordered:
                for clade, edge_id in enumerate(state["children"][parent]):
                    before, after, weight = state["edges"][edge_id]
                    a, b = state["genomes"][before], state["genomes"][after]
                    refs = state["tree"]["refs"]
                    mutations = [(p, a.get(p, refs[p - 1]), (b.get(p, refs[p - 1]),), b"")
                        for p in sorted(a.keys() | b.keys()) if a.get(p, refs[p - 1]) != b.get(p, refs[p - 1])]
                    edges.append({2: remap[before], 4: remap[after], 3: clade, "weight": weight, "mutations": mutations})
            graph = {"nodes": {remap[node]: state["nodes"][node] for node in ordered}, "edges": edges,
                "reference": state["tree"]["reference"], "reference_id": state["tree"]["reference_id"]}
            output = directory / "chosen.pb"; encode_tree(graph, output)
            check_compact_final_working(state, output, {})
            # A dense, endpoint-equivalent graph with changed order/weight must
            # not pass merely because it represents the same unordered tree.
            edges[1]["weight"] = b"\0\0\0\0"; encode_tree(graph, output)
            with self.assertRaises(ValueError):
                check_compact_final_working(state, output, {})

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
                Path(str(prefix) + ".trials.tsv").write_bytes(b"trials\n")
                Path(str(prefix) + ".merged.pb").write_bytes(b"merged")
                for logical in campaign.retained.logical_ids(campaign.fixed_recipe()):
                    for suffix in ("initial.pb", "working.pb", "fitch.pb", "anchor.map", "boundary.tsv"):
                        Path(f"{prefix}.{logical}.{suffix}").write_bytes(suffix.encode() + bytes([logical]))
            values = {campaign.P + "total_seconds": "0.01", "frozen_initialization": command[command.index("--initialization") + 1]}
            return {"command": command, "returncode": 0, "timed_out": False,
                "stdout": "".join(f"{key}\t{value}\n" for key, value in values.items()), "stderr": "", "metrics": values,
                "native_measurements": {"process_wall_seconds": "0.02", "user_seconds": "0.01", "system_seconds": "0", "peak_rss_kib": "1"}}

        def fake_audit(prefix, *_):
            return [{"kind": path.name.rsplit(".", 1)[-1], **identity(path)}
                for path in sorted(prefix.parent.glob(prefix.name + ".*"))], []

        return program, prior, binding, fake_run, fake_audit

    def test_separate_finite_epochs_reverse_order_and_no_timed_exports(self):
        # Synthetic packets exercise lifecycle only, never replace native proofs.
        with tempfile.TemporaryDirectory(prefix="ogi-anchored-retained-epoch-") as temporary:
            directory = Path(temporary); commands = []
            program, prior, binding, fake_run, fake_audit = self.fake_context(directory, commands)
            output, evidence = directory / "rows.tsv", directory / "proof"
            flags = ["campaign", "--workload", str(program), "--runner", str(program), "--input-proof-manifest", str(prior),
                "--output", str(output), "--evidence-directory", str(evidence)]
            with patch.object(campaign, "run_command", side_effect=fake_run), \
                    patch.object(campaign, "immediate_binding", return_value=binding), \
                    patch.object(campaign, "build_identity", return_value={}), \
                    patch.object(campaign, "source_identity", return_value={"commit": "fixture", "source_sha256": {}}), \
                    patch.object(campaign, "source_clades", return_value={}), \
                    patch.object(campaign, "check_observation", side_effect=lambda packet, *_: ({}, packet["metrics"])), \
                    patch.object(campaign, "audit_artifacts", side_effect=fake_audit), redirect_stderr(io.StringIO()):
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertFalse(commands)
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 0)
                manifest_path = Path(str(output) + ".manifest.json"); prepared = json.loads(manifest_path.read_text())
                self.assertEqual((prepared["status"], prepared["raw_records"], prepared["proof_artifacts"]), ("prepared", 16, 352))
                self.assertEqual(sum(command[command.index("--workers") + 1] == "1" for command in commands), 4)
                self.assertTrue(all("--save-prefix" in command for command in commands)); self.assertFalse(output.exists())
                with patch.object(sys, "argv", [*flags, "--phase", "prepare"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(json.loads(manifest_path.read_text()), prepared)
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 0)
                self.assertEqual(len(commands), 28); self.assertTrue(all("--save-prefix" not in command for command in commands[16:]))
                manifest = json.loads(manifest_path.read_text())
                self.assertEqual((manifest["status"], manifest["raw_records"], manifest["measured_rows"]), ("complete", 28, 8))
                raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                self.assertEqual([row["raw_sequence"] for row in raw], list(range(1, 29)))
                self.assertEqual([row["configuration"] for row in raw[24:]], list(reversed(campaign.CONFIGURATIONS)))
                self.assertTrue(all(row["dataset"] == "full20b" for row in raw[16:]))
                with patch.object(sys, "argv", [*flags, "--phase", "measure"]):
                    self.assertEqual(campaign.main(), 1)
                self.assertEqual(len(commands), 28)

    def test_failure_and_timeout_packets_preserved_before_validation(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchored-retained-failure-") as temporary:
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
                        patch.object(campaign, "source_clades", return_value={}), \
                        patch.object(sys, "argv", flags), redirect_stderr(io.StringIO()):
                    self.assertEqual(campaign.main(), 1)
                raw = [json.loads(line) for line in Path(str(output) + ".runs.jsonl").read_text().splitlines()]
                self.assertEqual(len(raw), 1); self.assertEqual(raw[0]["timed_out"], timed_out)
                failure = json.loads(Path(str(output) + ".failure.json").read_text())
                self.assertEqual((failure["status"], failure["raw_records"]), ("failed", 1))


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], *REMAINING])
